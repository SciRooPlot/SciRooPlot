"""A quick look into ROOT files without a plotting program. srp plot <file>[:<path>] <pattern> shows every histogram, graph and function
whose path below the file (or folder) matches the pattern, one by one in the order of the file, matched as plot matches the names of
plots (srp matchmode, srp matchcase); an object named exactly like the pattern is shown whatever the pattern means as a regular
expression; trees and folders are not among the matches; 2d data is drawn as a map of colours. srp plot <file>:<object> ...
draws the objects named into one frame, with a legend telling them apart by what differs between the words (the file, the object, or
both); one object alone gets no legend. srp compare <file> <file> [<pattern>] prints which histograms of the same name differ (contents,
errors, binning or bin labels) and which only one file has, then shows the 1d ones of both files in one frame with the ratio second / first below,
those that differ first. What cannot be shown is refused with exit status 1 and one error before any window opens, a command line srp
cannot take (too few or too many words, no object named, no telling the objects from a pattern) with exit status 2.
The plots are followed in the messages of the programs (verbosity debug: the data and legend rows of each plot), browsing with s typed
in the terminal on a virtual display; these checks are left out without one.
Covers: pattern as regular expression and as exact name, match mode and case, objects in folders and lists, labels from files, objects
and both, same file names in different folders, histograms differing only in errors, 2d histograms in a comparison."""

import os
import pty
import re
import select
import subprocess
import sys
import time

from srptest import Output, ROOT, SRP, check, config_folder, display, finish, left_out, own, run

folder = config_folder("files")
os.makedirs(os.path.join(folder, "old"))
os.makedirs(os.path.join(folder, "new"))


def hist(name, contents, error=None):
    h = own(ROOT.TH1D(name, "", len(contents), 0.0, 1.0))
    for i, content in enumerate(contents):
        h.SetBinContent(i + 1, content)
        h.SetBinError(i + 1, error if error else content**0.5)
    return h


def write(path, objects, inFolder=(), inList=()):
    f = ROOT.TFile(path, "RECREATE")
    for obj in objects:
        obj.Write(obj.GetName())
    f.mkdir("dir").cd()
    for obj in inFolder:
        obj.Write(obj.GetName())
    f.cd()
    if inList:
        lst = ROOT.TList()
        for obj in inList:
            lst.Add(obj)
        lst.Write("list", ROOT.TObject.kSingleKey)
    f.Close()


map2d = own(ROOT.TH2D("map", "", 2, 0.0, 1.0, 2, 0.0, 1.0))
map2d.Fill(0.2, 0.2)
map2dOther = own(map2d.Clone("map"))
map2dOther.Fill(0.7, 0.7)
graph = own(ROOT.TGraphErrors(3))
graph.SetName("g")
for i in range(3):
    graph.SetPoint(i, i, i + 1.0)
func = own(ROOT.TF1("func", "x", 0.0, 1.0))
tree = own(ROOT.TTree("tree", ""))
one = os.path.join(folder, "one.root")
two = os.path.join(folder, "two.root")
# one.root: in this order (the order the objects are shown in)
write(one, [hist("hA", [4, 9, 16]), hist("hB", [1, 2, 3]), hist("hAB", [5, 5, 5]), hist("h(1)", [2, 2, 2]), map2d, graph, func, tree], inFolder=[hist("hC", [3, 3, 3], error=1.0)], inList=[hist("hL", [1, 1, 1])])
# two.root: hA with other contents, hC with other errors only, the map with other contents, hB as in one.root
write(two, [hist("hNew", [1, 1, 1]), hist("hB", [1, 2, 3]), hist("hA", [4, 9, 25]), map2dOther, graph], inFolder=[hist("hC", [3, 3, 3], error=2.0)])
write(os.path.join(folder, "old", "out.root"), [hist("hA", [4, 9, 16])])
write(os.path.join(folder, "new", "out.root"), [hist("hA", [4, 9, 16])])
# the histograms of a list, the same in a folder: the second one differs
for sub, second in (("old", 4), ("new", 5)):
    threeHists = [hist("h0", [1, 2, 3]), hist("h1", [4, second, 6]), hist("h2", [7, 8, 9])]
    write(os.path.join(folder, sub, "lists.root"), [], inFolder=threeHists, inList=threeHists)
# the same contents under bin labels in another order
for sub, binLabels in (("labelled", "abc"), ("relabelled", "acb")):
    os.makedirs(os.path.join(folder, sub))
    labelled = hist("hLabels", [4, 9, 16])
    for k, label in enumerate(binLabels):
        labelled.GetXaxis().SetBinLabel(k + 1, label)
    write(os.path.join(folder, sub, "out.root"), [labelled])
text = os.path.join(folder, "notes.txt")
with open(text, "w") as fh:
    fh.write("no ROOT file\n")
missing = os.path.join(folder, "nosuch.root")

# refused before any window opens: exit 1 and one error saying why
noDisplay = {"DISPLAY": None, "WAYLAND_DISPLAY": None}
refused = (
    (("plot",), "Not enough arguments for srp plot"),
    (("plot", one), "Name the object"),
    (("plot", one, "x*"), "did you mean 'x.*'"),
    (("plot", one, "h("), "is not a valid pattern"),
    (("plot", one, "nosuch.+"), "No histogram, graph or function"),
    (("plot", one, "hA", "hB"), "Cannot tell the objects to show"),
    (("plot", one + ":map", two + ":hA"), "2d data, which is shown alone"),
    (("plot", one + ":dir", two + ":hA"), "srp print"),
    (("plot", one + ":tree", two + ":hA"), "srp print"),
    (("plot", missing + ":hA", one + ":hA"), "Could not find file"),
    (("plot", one + ":dir"), f"srp plot {one}:dir '.+' shows them one by one"),  # a command that works as it is written
    (("plot", one, "dir"), f"srp plot {one} 'dir/.+' shows them one by one"),
    (("plot", one + ":hA", "hB"), "hA is no folder of"),  # an object where a folder is expected
    (("compare", one), "Not enough arguments for srp compare"),
    (("compare", one, missing), "Could not find file"),
    (("compare", one, text), "Could not read"),
    (("compare", one, two, "h("), "is not a valid pattern"),
    (("compare", one, two, "zz.*"), "no histogram of the same name matching 'zz.*'"),
    (("compare", one, two, "zz*"), "did you mean 'zz.*'"),
    (("compare", one, two + ":tree"), "is no folder"),
    (("compare", one, two, "hA", "hB"), "Too many arguments"),
)
for args, reason in refused:
    out = run(SRP, *args, env=noDisplay, timeout=60)
    shownArgs = " ".join(os.path.basename(a) for a in args)
    # a command line srp cannot take (too few or too many words, no object named, no telling objects from a pattern): exit status 2
    status = 2 if any(word in reason for word in ("arguments", "Name the object", "Cannot tell")) else 1
    check(f"srp {shownArgs}: exit {status}, one error ({reason})", out.rc == status and len(out.errors()) == 1 and reason in out.errors()[0], out.tail())

# the summary of srp compare: the histograms both have (by their paths, those of lists too), which differ, which only one has
summary = [
    "4 histograms in both one and two: 3 differ",
    "- differs: hA",
    "- differs: map (not 1d: not shown)",
    "- differs: dir/hC",
    "- only in one: hAB",
    "- only in one: h(1)",
    "- only in one: list/hL",
    "- only in two: hNew",
]
cases = (
    ("all histograms", (one, two), summary),
    ("a pattern", (one, two, "h[AB]+"), ["2 histograms in both one and two: 1 differs", "- differs: hA", "- only in one: hAB"]),
    ("folders of the files", (one + ":dir", two + ":dir"), ["1 histogram in both one and two: 1 differs", "- differs: hC"]),
    ("lists of the files", (os.path.join(folder, "old", "lists.root") + ":list", os.path.join(folder, "new", "lists.root") + ":list"), ["3 histograms in both old and new: 1 differs", "- differs: h1"]),
    ("a list and a folder with the same histograms", (os.path.join(folder, "old", "lists.root") + ":list", os.path.join(folder, "new", "lists.root") + ":dir"), ["3 histograms in both old/lists: list and new/lists: dir: 1 differs", "- differs: h1"]),
    ("files of the same name", (os.path.join(folder, "old", "out.root"), os.path.join(folder, "new", "out.root")), ["1 histogram in both old and new: none differs"]),
    ("bin labels in another order", (os.path.join(folder, "labelled", "out.root"), os.path.join(folder, "relabelled", "out.root")), ["1 histogram in both labelled and relabelled: 1 differs", "- differs: hLabels"]),
)
if sys.platform.startswith("linux"):  # X11: without DISPLAY there is no display, the summary comes before the window
    for why, args, want in cases:
        out = run(SRP, "compare", *args, env=noDisplay, timeout=60)
        check(f"srp compare, {why}: the summary, then the error of the missing display", out.stdout.splitlines() == want and out.rc == 1 and len(out.errors()) == 1 and "graphical display" in out.errors()[0], out.tail(800))
out = run(SRP, "compare", one, two, "map", env=noDisplay, timeout=60)
check("srp compare of 2d histograms only: the summary, no window", out.rc == 0 and out.stdout.splitlines() == ["1 histogram in both one and two: 1 differs", "- differs: map (not 1d: not shown)"], out.tail())

if not display():
    left_out("display", "the plots shown in the terminal")
    finish()


def browse(*args, config=None):
    """srp with these arguments in a terminal: s typed after every plot shown until none is new, then x; its output (verbosity debug)"""
    env = dict(os.environ, SCIROOPLOT_VERBOSITY="debug")
    if config:
        env["SCIROOPLOT_CONFIG_PATH"] = config
    pid, fd = pty.fork()
    if pid == 0:
        os.execvpe(SRP, [SRP, *args], env)
    output = b""

    def pump(until, seconds):
        nonlocal output
        end = time.time() + seconds
        while time.time() < end and not until():
            if select.select([fd], [], [], 0.1)[0]:
                try:
                    output += os.read(fd, 65536)
                except OSError:
                    return False
        return until()

    shown = 0
    while pump(lambda: output.count(b"Created plot") > shown, 60 if shown == 0 else 5):
        shown = output.count(b"Created plot")
        os.write(fd, b"s")
    os.write(fd, b"x")
    pump(lambda: False, 2)
    try:
        os.close(fd)
        os.waitpid(pid, 0)
    except OSError:
        pass
    return Output(subprocess.CompletedProcess(args, 0, output.decode(errors="replace").replace("\r", ""), ""))


def plots(out):
    """the plots shown, in their order, as name:group"""
    return [f"{name}:{group}" for name, group in re.findall(r"Created plot (\S+) from group (\S+)\.", out.text)]


def rows(out, plot, pad=1):
    """the legend rows of a plot"""
    return re.findall(rf'Plot {re.escape(plot)} from group \S+: Pad {pad}, legend 1, row \d+: "([^"]*)"', out.text)


def data(out, plot, pad=1):
    """the data of a pad as (name:source, class)"""
    return re.findall(rf"Plot {re.escape(plot)} from group \S+: Pad {pad}, data \d+ \((.+?)\): (\w+) drawn", out.text)


# a pattern: the matching objects one by one in the order of the file; trees and folders are no matches
every = ["hA", "hB", "hAB", "h_1_", "map", "g", "func", "dir_hC", "list_hL"]
insensitive = config_folder("config_insensitive")
contains = config_folder("config_contains")
run(SRP, "matchcase", "insensitive", config=insensitive)
run(SRP, "matchmode", "contains", config=contains)
patterns = (
    ("every object", (one, ".+"), None, every),
    ("a pattern matches whole paths", (one, "h[AB]"), None, ["hA", "hB"]),
    ("a plain name is the object alone", (one, "hA"), None, ["hA"]),
    ("a name that is no pattern for itself is shown", (one, "h(1)"), None, ["h_1_"]),
    ("the objects of a folder by their paths", (one, "dir/.+"), None, ["dir_hC"]),
    ("below a folder given with the file", (one + ":dir", ".+"), None, ["hC"]),
    ("matchcase insensitive", (one, "ha"), insensitive, ["hA"]),
    ("matchmode contains", (one, "hA"), contains, ["hA", "hAB"]),
)
for why, args, config, want in patterns:
    out = browse("plot", *args, config=config)
    got = plots(out)
    check(f"srp plot {os.path.basename(args[0])} '{args[1]}' ({why}): {want}", got == [f"{name}:srp" for name in want] and not out.errors(), f"{got} {out.tail()}")
    if why == "every object":
        kinds = {name: data(out, name) for name in every}
        want = {"hA": [("hA:file", "TH1D")], "map": [("map:file", "TH2D")], "g": [("g:file", "TGraphErrors")], "func": [("func:file", "TF1")], "dir_hC": [("dir/hC:file", "TH1D")], "list_hL": [("list/hL:file", "TH1D")]}
        check("each plot holds the object it is named after, read by its path", all(kinds[name] == item for name, item in want.items()), f"{kinds}")
        check("2d data is drawn as a map of colours", 'TH2D drawn "COL' in " ".join(out.lines("Plot map ")), " | ".join(out.lines("Plot map ")))

# objects in one frame: one plot, a legend row per object, telling them apart by what differs
old = os.path.join(folder, "old", "out.root")
new = os.path.join(folder, "new", "out.root")
together = (
    ("the same object of two files: the files", (one + ":hA", two + ":hA"), "hA", ["one", "two"], ["hA:file1", "hA:file2"]),
    ("objects of one file: the objects", (one + ":hA", one + ":hB", one + ":dir/hC"), "hA_hB_dir_hC", ["hA", "hB", "dir/hC"], ["hA:file", "hB:file", "dir/hC:file"]),
    ("other objects of other files: both", (one + ":hA", two + ":hB", one + ":g"), "hA_hB_g", ["one: hA", "two: hB", "one: g"], ["hA:file1", "hB:file2", "g:file1"]),
    ("files of the same name: their folders", (old + ":hA", new + ":hA"), "hA", ["old", "new"], ["hA:file1", "hA:file2"]),
    ("one object: no legend", (one + ":dir/hC",), "dir_hC", [], ["dir/hC:file"]),
)
for why, args, name, labels, items in together:
    out = browse("plot", *args)
    got = (plots(out), rows(out, name), [item for item, cls in data(out, name)])
    check(f"srp plot {' '.join(os.path.basename(a) for a in args)} ({why}): one plot of {items}, legend {labels}", got == ([f"{name}:srp"], labels, items) and not out.errors(), f"{got} {out.tail()}")

# srp compare: the 1d histograms both have, those that differ first (group differs), then the others (group identical); both in the
# upper pad, the ratio second / first below
out = browse("compare", one, two)
got = plots(out)
check("srp compare shows the histograms that differ first, in the order of the first file", got == ["hA:differs", "dir_hC:differs", "hB:identical"], f"{got} {out.tail()}")
check("srp compare prints the summary before the plots", out.stdout.splitlines()[: len(summary)] == summary, out.tail(800))
got = (data(out, "dir_hC"), rows(out, "dir_hC"), data(out, "dir_hC", pad=2))
want = ([("dir/hC:first", "TH1D"), ("dir/hC:second", "TH1D")], ["one", "two"], [("dir/hC:second / dir/hC:first", "TH1D")])
check("each plot: both histograms with the files as legend, below them the ratio second / first", got == want, f"{got}")
colours = [re.search(r"marker \d+ (#\w+)", line).group(1) for line in out.lines("Plot hA from group differs") if ": TH1D drawn" in line]
check("the ratio has the colour of the second histogram", len(colours) == 3 and colours[2] == colours[1] != colours[0], f"{colours}")
finish()

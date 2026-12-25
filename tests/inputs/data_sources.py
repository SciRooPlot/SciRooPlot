"""Every form of input of a data source gives the documented data (skill, Data sources): a file (the ending .root in any case), a folder
in a file (file.root:folder, slashes around it ignored, also with wildcards: every matching folder), a directory (every ROOT and table file below it, alphabetically), wildcards in file names
(alphabetically: run10.root before run2.root), environment variables, paths with spaces, unicode and parentheses, symlinked files and
directories. Within a data source the first input holding a name wins, unless its inputs are combined (combined.py; here: which files and folders the
inputs are, by a tree chained over them); the same file
reached by several paths (a symlink, a hard link, ./ in the path) is read once, with a warning naming the skipped spelling. An input that
cannot be read (a broken symlink, a corrupt file, an unset environment variable, an empty path, no file or folder matching a wildcard,
a file with ? or # in its path, which ROOT reads as a URL: with that reason)
is reported and the other inputs are still read (a variable unset only when the plots are made: once, with the input and its data source); a symlinked directory inside a directory input is skipped with a warning, hidden files and directories without one. Of several
cycles of a key the latest counts; a directory hidden by a newer key of its name is still reached by a path, the search and wildcards. Tables of a directory are read only when they are requested, and a restricted data source
(src:folder) leaves tables out. A name starting with '/' is read from the top of its data source, with a warning where the data is
added. Data of an unknown data source is reported missing with the reason, and a data source with an
illegal name is refused. Inputs added after GeneratePlots (appended or replaced) and input files rewritten since are read by the next
GeneratePlots, also the input of a data source a tree is joined from; without a change the data is not read again.
Covers: the same file through a symlink in a directory source, or ./, chained once, tables read only when requested;
the same table name in two inputs: the first wins, a file added
before a second GeneratePlots: the tree read again over both, an input file rewritten between two GeneratePlots giving the old data, inputs below a directory with ':' in its name, a data source joined from rewritten (also one whose tree had no rows at first).
"""

import os
import re

import numpy as np
from srptest import ROOT, Project, S, captured, check, finish, missing, one_bin, python

p = Project("data_sources")


def write(path, contents, trees=(), folders=None):
    """a file with histograms {name: content}, trees {name: entries} (x from 0.5) and folders {folder: {name: content}}"""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    f = ROOT.TFile(path, "RECREATE")
    for name, content in contents.items():
        one_bin(name, content).Write(name)
    for name, entries in dict(trees).items():
        tree = ROOT.TTree(name, name)
        x = np.zeros(1)
        tree.Branch("x", x, "x/D")
        for i in range(entries):
            x[0] = i + 0.5
            tree.Fill()
        tree.Write()
    for folder, items in (folders or {}).items():
        f.mkdir(folder)
        directory = f.GetDirectory(folder)
        directory.cd()
        for name, content in items.items():
            if name == "tree":
                tree = ROOT.TTree("t", "t")
                x = np.zeros(1)
                tree.Branch("x", x, "x/D")
                for i in range(content):
                    x[0] = i + 0.5
                    tree.Fill()
                tree.Write()
            else:
                one_bin(name, content).Write(name)
        f.cd()
    f.Close()


a, b = p.path("in", "a.root"), p.path("in", "b.root")
write(a, {"h": 1, "only_a": 11}, {"t": 10})
write(b, {"h": 2, "only_b": 12}, {"t": 10})
write(p.path("in", "tree_h.root"), {}, {"h": 7})  # a tree of the name of the histograms
runs = p.path("runs")
for run, content in ((2, 102), (10, 110)):
    write(os.path.join(runs, f"run{run}.root"), {"h": content}, {"t": 10})
with open(os.path.join(runs, "README.txt"), "w") as f:
    f.write("This folder holds the analysis output.\nRun the macro first:\n   root -l make.C\n")
with open(os.path.join(runs, "table.csv"), "w") as f:
    f.write("x,y\n1,2\n2,3\n")
for sub, y in (("ta", 5), ("tb", 7)):
    os.makedirs(p.path(sub))
    with open(p.path(sub, "tab.csv"), "w") as f:
        f.write(f"x,y\n1,{y}\n")
folders = p.path("folders.root")
write(folders, {"h": 0}, folders={"DF_1": {"h": 201, "tree": 10}, "DF_2": {"h": 202, "tree": 10}, "other": {"h": 203}})
odd = p.path("dir with spaces", "ünïcødé (1)", "my file (2).root")
write(odd, {"hist with space": 301, "h-minus+plus": 302}, folders={"folder with space": {"inner": 303}})
colon = p.path("2026-11-06T03:00", "in.root")
write(colon, {"h": 401}, folders={"sub": {"h": 402}})
upper = p.path("upper", "RUN.ROOT")
write(upper, {"h": 601}, folders={"sub": {"h": 602}})
os.symlink(a, p.path("link.root"))
os.symlink(p.path("does-not-exist.root"), p.path("broken.root"))
with open(p.path("corrupt.root"), "wb") as f:
    f.write(b"root\x00\x00 not really a root file" * 10)
os.link(a, p.path("hardlink.root"))
marked = {"question_mark": p.path("marks", "run?3", "m.root"), "hash": p.path("marks", "run#3", "m.root")}  # ROOT ends a file name there
for path in marked.values():  # written under a plain name and moved there
    write(p.path("marks", "m.root"), {"h": 701})
    os.makedirs(os.path.dirname(path))
    os.rename(p.path("marks", "m.root"), path)
linkdir = p.path("linkdir")
os.makedirs(linkdir)
os.symlink(p.path("in"), os.path.join(linkdir, "sub"))  # a symlinked directory inside a directory input
os.symlink("run2.root", os.path.join(runs, "z_latest.root"))  # a symlink beside the file it points to
write(os.path.join(runs, ".run0.root"), {"h": 999}, {"t": 10})  # hidden files and directories of a directory input are left out
write(os.path.join(runs, ".checkpoints", "run0.root"), {"h": 998}, {"t": 10})
fileLinks = p.path("filelinks")  # a directory of symlinks to files elsewhere
os.makedirs(fileLinks)
for target in (a, b, os.path.join(runs, "run2.root")):
    os.symlink(target, os.path.join(fileLinks, os.path.basename(target)))
os.symlink(runs, p.path("current"))
os.environ["SRP_TEST_INPUTS"] = p.path("in")
cycles = p.path("cycles.root")
f = ROOT.TFile(cycles, "RECREATE")
one_bin("hc", 501).Write()
one_bin("hc", 502).Write()
graph = ROOT.TGraph(2)  # ROOT's default name: Graph
for i, y in enumerate((503, 503)):
    graph.SetPoint(i, i, y)
graph.Write()
graph.SetPoint(0, 0, 504)
graph.Write()
inner = f.mkdir("x")
inner.cd()
one_bin("inside", 505).Write()
deeper = inner.mkdir("y")
deeper.cd()
stack = ROOT.THStack("s", "")
stack.Add(one_bin("instack", 507))
stack.Write("s", ROOT.TObject.kSingleKey)
f.cd()
one_bin("x", 506).Write()  # a newer key of the directory's name
f.Close()

sources = {
    "file": [a],
    "two": [a, b],
    "reversed": [b, a],
    "tree_first": [p.path("in", "tree_h.root"), a],
    "dir": [runs + "/"],
    "wildcard": [os.path.join(runs, "run*.root")],
    "wildcard_one": [os.path.join(runs, "run?.root")],
    "folder": [folders + ":other"],
    "folders": [folders + ":DF_*"],
    "folder_slashes": [folders + ":/other/"],
    "odd": [odd],
    "odd_wildcard": [p.path("dir with spaces") + "/*/my file *.root"],
    "env": ["${SRP_TEST_INPUTS}/a.root"],
    "symlink": [p.path("link.root")],
    "hardlink": [a, p.path("hardlink.root")],
    "dotted": [a, p.path("in") + "/./a.root"],
    "linked_twice": [a, p.path("link.root")],
    "linkdir": [linkdir + "/", b],
    "filelinks": [fileLinks + "/"],
    "dir_and_linked_file": [runs + "/", p.path("current", "run2.root")],
    "cycles_wildcard": [cycles + ":x*"],
    "tables_and_folders": [folders, os.path.join(runs, "table.csv")],
    "broken": [p.path("broken.root"), b],
    "corrupt": [p.path("corrupt.root"), b],
    "question_mark": [marked["question_mark"], b],
    "hash": [marked["hash"], b],
    "no_match": [p.path("in", "nothing*.root"), b],
    "no_folder": [folders + ":XX_*", b],
    "corrupt_folders": [p.path("corrupt.root") + ":XX_*", b],
    "missing_folder": [folders + ":XX", b],
    "colon": [colon],
    "colon_folder": [colon + ":sub"],
    "upper": [upper],
    "upper_folder": [upper + ":sub"],
    "upper_dir": [p.path("upper") + "/"],
    "upper_wildcard": [p.path("upper", "*.ROOT")],
    "cycles": [cycles],
    "tables": [p.path("ta", "tab.csv"), p.path("tb", "tab.csv")],
    "mixed": [runs + "/", a],
}
for name, inputs in sources.items():
    p.pm.AddDataSource(name, inputs)
for name in ("two", "dir", "wildcard", "folders", "filelinks", "hardlink", "dotted", "linked_twice", "dir_and_linked_file"):
    p.pm.AddDataSource(f"{name}_all", sources[name]).CombineInputs()

expected = {}  # plot: (what, [(data name, data source, value or entries; None: missing)], kind of value)


def case(what, items, value="content"):
    name = f"d{len(expected)}"
    plot = S.Plot(name, "sources", "1d")
    for dataName, source, _ in items:
        data = plot[1].AddData(dataName, source)
        if value == "entries":
            data.Project1D(("x", 10, [0.0, 10.0]))
        elif value == "points":
            data.Scatter("x", "y")
    p.pm.AddPlot(plot)
    expected[name] = (what, items, value)


case("a file", [("h", "file", 1)])
case("two files: the first holding a name wins", [("h", "two", 1), ("only_b", "two", 12)])
case("two files in the other order", [("h", "reversed", 2), ("only_a", "reversed", 11)])
case("two files: a tree combined, chained over both", [("t", "two_all", 20)], "entries")
case("a tree in the first file whose name is a histogram in the second: its requests are read from the tree", [("h", "tree_first", 7)], "entries")
case("a directory: its files alphabetically without the hidden ones, the first holding a name wins", [("h", "dir", 110)])
case("a directory: a tree combined, chained over its files, a symlink beside its file read once, hidden files left out", [("t", "dir_all", 20)], "entries")
case("wildcards in file names: alphabetically", [("h", "wildcard", 110)])
case("wildcards in file names: a tree combined, chained over the matches", [("t", "wildcard_all", 20)], "entries")
case("a wildcard for one character", [("h", "wildcard_one", 102)])
case("a folder in a file", [("h", "folder", 203)])
case("a folder in a file with slashes before and after it", [("h", "folder_slashes", 203)])
case("a wildcard for folders: the first matching folder wins", [("h", "folders", 201)])
case("a wildcard for folders: a tree combined, chained over the matching folders", [("t", "folders_all", 20)], "entries")
case("spaces, unicode and parentheses in paths and names", [("hist with space", "odd", 301), ("h-minus+plus", "odd", 302), ("folder with space/inner", "odd", 303)])
case("a wildcard in a path with spaces", [("hist with space", "odd_wildcard", 301)])
case("an environment variable", [("h", "env", 1)])
case("a symlinked file", [("h", "symlink", 1)])
for source, how in (("hardlink", "a hard link"), ("dotted", "./ in the path"), ("linked_twice", "a symlink")):
    case(f"the same file through {how}: read once", [("t", source + "_all", 10)], "entries")
case("a symlinked directory inside a directory input: skipped, the other inputs are read", [("h", "linkdir", 2)])
case("a directory of symlinks to files elsewhere: every file", [("t", "filelinks_all", 30)], "entries")
case("a directory and one of its files through a symlinked directory: read once", [("t", "dir_and_linked_file_all", 20)], "entries")
case("a broken symlink: the other inputs are read", [("h", "broken", 2)])
case("a corrupt file: the other inputs are read", [("h", "corrupt", 2)])
for source in marked:
    case(f"a file ROOT cannot open for the {source.replace('_', ' ')} in its path: the other inputs are read", [("h", source, 2)])
case("no file matching a wildcard: the other inputs are read", [("h", "no_match", 2)])
case("no folder matching a wildcard: the other inputs are read", [("h", "no_folder", 2)])
case("a corrupt file with a wildcard for folders: the other inputs are read", [("h", "corrupt_folders", 2)])
case("a folder missing in a file: the other inputs are read", [("h", "missing_folder", 2)])
case("a directory with ':' in its name", [("h", "colon", 401), ("sub/h", "colon", 402), ("h", "colon:sub", 402)])
case("a folder of a file in a directory with ':' in its name", [("h", "colon_folder", 402)])
case(
    "the ending .ROOT in capitals: a file, a folder in it, a directory and a wildcard",
    [("h", "upper", 601), ("h", "upper_folder", 602), ("h", "upper_dir", 601), ("h", "upper_wildcard", 601)],
)
# a name starting with '/' (the top of its data source): read without it, said where the data is added
_, said = captured(lambda: case("a name starting with '/': read from the top of its data source", [("/h", "colon", 401), ("//sub/h", "colon", 402)]))
check("a name starting with '/': a warning where the data is added, for each", said.count("starts with '/'") == 2, said)
case("the latest cycle of a key", [("hc", "cycles", 502), ("Graph", "cycles", 504)])
case(
    "a directory hidden by a newer key of its name: the key by name, the directory by a path and by the search",
    [("x", "cycles", 506), ("x/inside", "cycles", 505), ("inside", "cycles", 505), ("inside", "cycles:x", 505), ("x/y/s/instack", "cycles", 507), ("instack", "cycles:x/y", 507), ("instack", "cycles", 507)],
)
case("a directory hidden by a newer key of its name: matched by a wildcard for folders", [("inside", "cycles_wildcard", 505)])
case("tables of a directory: read when requested", [("table", "dir", 2)], "points")
case("the same table name in two inputs: the first wins", [("tab", "tables", 5)], "points")
case("a restricted data source: its folder in the ROOT files", [("h", "tables_and_folders:DF_1", 201)])
case("a restricted data source leaves tables out", [("table", "tables_and_folders:DF_1", None)], "points")
case("data of a data source not defined is reported missing", [("h", "undefined", None)])

# only what is requested is read: a directory with a table and a text file, a plot of a histogram only
plot = S.Plot("only_hist", "lazy", "1d")
plot[1].AddData("h", "dir")
p.pm.AddPlot(plot)
run = p.plot("sources")
reported = missing(run)
warnings = run.lines("WARN") + run.errors()
for name, (what, items, value) in expected.items():
    drawn = run.objects(name, "sources")
    gone = [f"{s}/{n}" if ":" in s else f"{s}:{n}" for n, s, v in items if v is None]
    if gone:
        check(f"{what}: reported missing", not drawn and all(g in reported for g in gone), f"drawn {len(drawn)}, reported {sorted(reported)[:5]}")
        continue
    if len(drawn) != len(items):
        check(what, False, f"{len(drawn)} of {len(items)} drawn; missing {[m for m in reported if any(m.endswith(':' + n) for n, _, _ in items)]}")
        continue

    def got(obj):
        if value == "entries":
            return obj.GetEntries()
        if value == "points":
            return obj.GetPointY(0)
        return obj.GetBinContent(1) if obj.InheritsFrom("TH1") else obj.GetPointY(0)

    wrong = [f"{s}:{n} gives {got(o):g}, expected {v}" for o, (n, s, v) in zip(drawn, items) if got(o) != v]
    check(what, not wrong, "; ".join(wrong))


def reported_once(text):
    lines = [line for line in warnings if text in line]
    return len(lines) == 1, lines


for what, text in (
    ("a skipped spelling of the same file is named", f"Skipping input {p.path('in')}/./a.root of data source dotted_all: same file as input {a}"),
    ("a skipped hard link of the same file is named", f"Skipping input {p.path('hardlink.root')} of data source hardlink_all"),
    ("a broken symlink is reported", f"Input file {p.path('broken.root')} not found"),
    ("a corrupt file is reported", f"Could not open input file {p.path('corrupt.root')} (data source corrupt)"),
    *((f"a file with a {source.replace('_', ' ')} in its path is reported with the reason", f"Could not open input file {path} (data source {source}): ROOT reads ? and # in the path of a file as") for source, path in marked.items()),
    ("a symlink beside the file it points to: the skipped spelling is named", f"Skipping input {os.path.join(runs, 'z_latest.root')} of data source dir: same file as input {os.path.join(runs, 'run2.root')}"),
    ("a symlinked directory inside a directory input is reported", f"Skipping symlinked directory {os.path.join(linkdir, 'sub')} (data source linkdir)"),
    ("no file matching a wildcard is reported", f"No files match {p.path('in', 'nothing*.root')} (data source no_match)"),
    ("no folder matching a wildcard is reported", "No folders match XX_*"),
    ("a corrupt file with a wildcard for folders is reported", f"Could not open input file {p.path('corrupt.root')} (data source corrupt_folders)"),
    ("a folder missing in a file is reported with its data source", f"Subdirectory XX not found in file {folders} (data source missing_folder)"),
):
    once, lines = reported_once(text)
    check(f"{what}, once", once, f"{len(lines)} lines: {lines[:2]}")
check("a corrupt file with a wildcard for folders: not searched for folders", not [line for line in warnings if "No folders match" in line and "corrupt.root" in line], "")
check("data of an undefined data source: the reason is given", "missing undefined:h (data source not defined)" in run.log, "")
expectedErrors = ("cannot be created", "could not be created")
errors = [line for line in run.errors() if not any(e in line for e in expectedErrors) and "Subdirectory XX not found" not in line]
check("no other errors (ROOT's own on a corrupt file are left out: SciRooPlot reports it)", not errors, " | ".join(errors[:5]))
lazy = p.plot("lazy")
check("tables and text files not requested are not read", lazy.objects("only_hist", "lazy") and not [line for line in lazy.lines("WARN") + lazy.errors() if re.search("table|README|csv", line, re.I)], " | ".join(lazy.lines("WARN") + lazy.errors()))
check("only the requested data is read: the reading summary", "Reading 1 data item from" in lazy.log, " | ".join(lazy.lines("INFO")))

# a name alone that several folders of a file hold: the first is taken, said once; not for a name asked for with its folder, one in the folder
# searched itself or one a single folder holds
several = p.path("several.root")
write(several, {"top": 0}, folders={"data": {"h": 701, "top": 702, "only": 703}, "mc": {"h": 704, "top": 705}, "third": {"h": 706}, "a/x": {"deep": 707}, "b/x": {"deep": 708}, "c/x": {"beside": 709}, "c/y": {"beside": 710}})
p.pm.AddDataSource("several", several)
p.pm.AddDataSource("several_folder", several + ":mc")
for name, items in {"alone": [("h", "several")], "chosen": [("mc/h", "several"), ("h", "several:mc"), ("h", "several_folder")], "deep": [("deep", "several")], "beside": [("beside", "several"), ("deep", "several")], "single": [("top", "several"), ("only", "several")]}.items():
    plot = S.Plot(name, f"several_{name}", "1d")
    for dataName, source in items:
        plot[1].AddData(dataName, source)
    p.pm.AddPlot(plot)
p.pm.SaveProject()
for name, expectedLines in (("alone", 1), ("deep", 1), ("beside", 1), ("chosen", 0), ("single", 0)):
    ran = p.plot(f"^several_{name}$")
    said = [line for line in ran.warnings() if "is in several folders" in line]
    check(f"a name in several folders, {name}: {expectedLines} warnings", ran.objects(name, f"several_{name}") and len(said) == expectedLines, " | ".join(ran.warnings()))
    if name == "deep":
        check("a name at the same place in several folders: named with its paths", said and "deep of data source several is in several folders: a/x/deep, b/x/deep." in said[0], " | ".join(said))
    if name == "beside":
        check("several names in several folders: one warning counting them", said and "beside of data source several is in several folders: c/x/beside, c/y/beside. The first is taken (likewise 1 other name)" in said[0], " | ".join(said))
    if name == "alone":
        check("a name in several folders: the warning names the folders and the one taken", said and "h of data source several is in several folders: data/h, mc/h, third/h. The first is taken; ask for the one meant by its path." in said[0], " | ".join(said))
        check("a name in several folders: the first is drawn", ran.objects(name, "several_alone")[0].GetBinContent(1) == 701, "")

# data source names, and inputs changed between two GeneratePlots in one process
out = python(f"""
import ROOT, shutil
ROOT.TH1.AddDirectory(False)
import SciRooPlot as S
pm = S.PlotManager("regenerate")
pm.AddDataSource("", {a!r})
pm.AddDataSource("bad/name", {a!r})
pm.AddDataSource("unset", ["${{SRP_TESTS_NOT_SET_ANYWHERE}}/a.root", {b!r}])
pm.AddDataSource("relative", ["in/a.root", {b!r}])
pm.AddDataSource("empty", "")
pm.AddDataSource("oneSlash", "root:/some.host/a.root")
pm.AddDataSource("subfolder", "in/a.root:/folder")
import os
os.environ["SRP_TESTS_SET_EMPTY"] = ""
pm.AddDataSource("emptied", "$SRP_TESTS_SET_EMPTY")
pm.AddBasePlot(S.PlotManager.MakeBasePlot("1d"))
pm.AddDataSource("s", {a!r})
pm.AddDataSource("r", {a!r})
for name, data, source in (("t", "t", "s"), ("h", "h", "r"), ("b", "only_b", "s")):
    plot = S.Plot(name, "g", "1d")
    d = plot[1].AddData(data, source)
    if name == "t":
        d.Project1D(("x", 10, [0.0, 10.0]))
    pm.AddPlot(plot)
pm.SetOutputDirectory({p.path("regenerate")!r})
def report(step):
    pm.GeneratePlots("root+")
    f = ROOT.TFile.Open({p.path("regenerate", "g.root")!r})
    for name in ("t", "h", "b"):
        key = next((k for k in f.Get("g").GetListOfKeys() if k.GetName().split(":")[0] == name), None) if f.Get("g") else None
        pad = key.ReadObj().GetPrimitive("Pad_1") if key else None
        data = [o for o in pad.GetListOfPrimitives() if o.GetName().startswith("1:")] if pad else []
        value = (data[0].GetEntries() if name == "t" else data[0].GetBinContent(1)) if data else None
        print("VALUE", step, name, value)
    f.Close()
report("first")
shutil.copy({b!r}, {a!r} + ".new")
report("unchanged")
pm.AddDataSource("s", {b!r}).CombineInputs()
pm.AddDataSource("r", {b!r}, True)
report("added")
shutil.copy({a!r}, {b!r})
report("rewritten")
""")
values = {(step, name): value for step, name, value in re.findall(r"^VALUE (\w+) (\w) (\S+)$", out.stdout, re.M)}
check("a data source without a name is refused", "Specify a name for the data source." in out.text, out.tail())
check("a data source with an illegal character is refused", "Data source 'bad/name' contains illegal character '/'." in out.text, out.tail())
check("an unset environment variable in a data source no plot needs: nothing said", "SRP_TESTS_NOT_SET_ANYWHERE" not in out.text, out.tail())
check("the scheme of a remote input with one slash is reported as a path below the current directory", "Input 'root:/some.host/a.root' (data source oneSlash) is taken as a path below the current directory: a remote input has two slashes after its scheme (root://)." in out.text, out.tail())
check("a folder of a file given with a slash is no such scheme", "data source subfolder" not in out.text, out.tail())
check("a relative path is taken relative to the current directory, without a message", "in/a.root" not in out.text and "relative" not in out.text, out.tail())
check("an empty path is reported as such, naming the data source", "Skipping input '' (data source empty): the path is empty." in out.text, out.tail())
check("a path that is a variable set to nothing is reported as empty", "Skipping input '$SRP_TESTS_SET_EMPTY' (data source emptied): the path is empty." in out.text, out.tail())
check("the first GeneratePlots", values.get(("first", "t")) == "10.0" and values.get(("first", "h")) == "1.0" and values.get(("first", "b")) == "None", str(values))
check("a second GeneratePlots without changes gives the same", all(values.get(("unchanged", n)) == values.get(("first", n)) for n in "thb"), str(values))
check("a file appended: the tree chained over both by the next GeneratePlots", values.get(("added", "t")) == "20.0", str(values))
check("a file appended: its data found by the next GeneratePlots", values.get(("added", "b")) == "12.0", str(values))
check("the inputs replaced: the next GeneratePlots reads the new one", values.get(("added", "h")) == "2.0", str(values))
check("an input file rewritten: the next GeneratePlots reads it again", values.get(("rewritten", "h")) == "1.0", str(values))
check("an input file rewritten: said once", out.text.count("Inputs of data source r changed since they were read") == 1, out.tail())

# a variable set when the input is added and no longer when the plots are made (another shell): said once, with the input and its data
# source, and the data is reported missing in the inputs of the data source
out = python(f"""
import os
import SciRooPlot as S
os.environ["SRP_TESTS_SET_THEN_UNSET"] = {os.path.dirname(a)!r}
pm = S.PlotManager("unset_later")
pm.AddBasePlot(S.PlotManager.MakeBasePlot("1d"))
pm.AddDataSource("later", "${{SRP_TESTS_SET_THEN_UNSET}}/{os.path.basename(a)}")
plot = S.Plot("p", "g", "1d")
plot[1].AddData("h", "later")
pm.AddPlot(plot)
pm.SetOutputDirectory({p.path("unset_later")!r})
del os.environ["SRP_TESTS_SET_THEN_UNSET"]
pm.GeneratePlots("png")
""")
said = out.lines("SRP_TESTS_SET_THEN_UNSET")
want = f"Skipping input '${{SRP_TESTS_SET_THEN_UNSET}}/{os.path.basename(a)}' (data source later): the environment variable SRP_TESTS_SET_THEN_UNSET is not set."
check("a variable of an input no longer set when the plots are made: said once, with the input and its data source", len(said) == 1 and want in said[0], out.tail())
check("a variable of an input no longer set when the plots are made: the data is missing in the inputs of its data source", "missing later:h (not found in the inputs of later)" in out.text, out.tail())

# a variable that was never set: the data source is defined all the same, and the input is reported once, for the data source a plot needs
out = python(f"""
import SciRooPlot as S
pm = S.PlotManager("unset_always")
pm.AddBasePlot(S.PlotManager.MakeBasePlot("1d"))
for source in ("needed", "other"):
    pm.AddDataSource(source, "${{SRP_TESTS_NOT_SET_ANYWHERE}}/a.root")
plot = S.Plot("p", "g", "1d")
plot[1].AddData("h", "needed")
pm.AddPlot(plot)
pm.SetOutputDirectory({p.path("unset_always")!r})
pm.GeneratePlots("png")
""")
said = out.lines("SRP_TESTS_NOT_SET_ANYWHERE")
want = "Skipping input '${SRP_TESTS_NOT_SET_ANYWHERE}/a.root' (data source needed): the environment variable SRP_TESTS_NOT_SET_ANYWHERE is not set."
check("a variable of an input that was never set: said once, for the data source a plot needs", len(said) == 1 and want in said[0], out.tail())
check("a variable of an input that was never set: the data source is defined, its data missing in its inputs", "missing needed:h (not found in the inputs of needed)" in out.text, out.tail())

# a data source used only to join a tree from: its input rewritten between two GeneratePlots
out = python(f"""
import ROOT
import SciRooPlot as S
main, joined = {p.path("joinsrc", "main.root")!r}, {p.path("joinsrc", "joined.root")!r}
import os
os.makedirs(os.path.dirname(main), exist_ok=True)
ROOT.RDataFrame(10).Define("x", "1.0").Snapshot("t", main)
ROOT.RDataFrame(10).Define("v", "1.0").Snapshot("u", joined)
pm = S.PlotManager("rejoin")
pm.AddBasePlot(S.PlotManager.MakeBasePlot("1d"))
pm.AddDataSource("m", main)
pm.AddDataSource("j", joined)
plot = S.Plot("joined", "g", "1d")
plot[1].AddData("t", "m").Join(["u", "j"]).Project1D(("v", 4, [0.0, 4.0]))
pm.AddPlot(plot)
pm.SetOutputDirectory({p.path("rejoin")!r})
def report(step):
    pm.GeneratePlots("root+")
    f = ROOT.TFile.Open({p.path("rejoin", "g.root")!r})
    key = next(k for k in f.Get("g").GetListOfKeys() if k.GetName().split(":")[0] == "joined")
    data = [o for o in key.ReadObj().GetPrimitive("Pad_1").GetListOfPrimitives() if o.GetName().startswith("1:")]
    print("MEAN", step, data[0].GetMean() if data else None)
    f.Close()
report("first")
ROOT.RDataFrame(10).Define("v", "2.0").Snapshot("u", joined)
report("rewritten")
""")
means = dict(re.findall(r"^MEAN (\w+) (\S+)$", out.stdout, re.M))
check("a data source joined from rewritten: the next GeneratePlots reads the joined data again", means.get("first") == "1.0" and means.get("rewritten") == "2.0", str(means) + " " + out.tail())
check("a data source joined from rewritten: said naming the data source of the tree", "Inputs of data source m changed since they were read" in out.text, out.tail())

# the same with a joined tree without rows at first, keeping the rows without a match (no tree is joined then)
out = python(f"""
import ROOT
import SciRooPlot as S
main, joined = {p.path("joinempty", "main.root")!r}, {p.path("joinempty", "joined.root")!r}
import os
os.makedirs(os.path.dirname(main), exist_ok=True)
ROOT.RDataFrame(4).Define("k", "int(rdfentry_)").Snapshot("t", main)
ROOT.RDataFrame(4).Define("k", "int(rdfentry_)").Filter("k < 0").Snapshot("u", joined)
pm = S.PlotManager("rejoinempty")
pm.AddBasePlot(S.PlotManager.MakeBasePlot("1d"))
pm.AddDataSource("m", main)
pm.AddDataSource("j", joined)
plot = S.Plot("joined", "g", "1d")
plot[1].AddData("t", "m").Join(["u", "j"], ["k"], "e", True).Project1D(("e.matched", 2, [-0.5, 1.5]))
pm.AddPlot(plot)
pm.SetOutputDirectory({p.path("rejoinempty")!r})
def report(step):
    pm.GeneratePlots("root+")
    f = ROOT.TFile.Open({p.path("rejoinempty", "g.root")!r})
    data = [o for o in f.Get("g/joined").GetPrimitive("Pad_1").GetListOfPrimitives() if o.GetName().startswith("1:")]
    print("MATCHED", step, data[0].GetBinContent(2) if data else None)
    f.Close()
report("first")
ROOT.RDataFrame(4).Define("k", "int(rdfentry_)").Snapshot("u", joined)
report("rewritten")
""")
matched = dict(re.findall(r"^MATCHED (\w+) (\S+)$", out.stdout, re.M))
check("a data source joined from without rows at first, then rewritten with rows: the next GeneratePlots reads it again", matched.get("first") == "0.0" and matched.get("rewritten") == "4.0", str(matched) + " " + out.tail())
finish()

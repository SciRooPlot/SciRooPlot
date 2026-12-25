"""The modes that join the selected plots into one file (pdf+, gif+, root+) name it by one rule and say where it is: the file is named
after the deepest group all its plots are in and lies next to the folder of that group, plots without a common group make
<project>.<ending> in the output directory; the run ends with the line "Saved <n> plots to <file>." naming it by its path within the output directory, and
writes no other file. The ROOT file of root+ holds the canvases in the folders of their groups, whatever its name.
The modes writing a file per plot add no such line. A joined file that cannot be written is an error and the run fails; a run ended meanwhile leaves the earlier file as it was. A joined file at the path of the file of a plot is said; the file of mode data is never
replaced (a group named like it in other case gets its own file). An input file of a data source is never written over (modes root+, root and data).
Cases: the three modes × plots of one group, of nested groups, of groups with a common parent, of unrelated groups, a single plot."""

import os
import signal
import subprocess
import time

from srptest import PLOT, ROOT, Project, S, add_data, check, finish, saved_file, write_objects

p = Project("joined_files")
p.inputs()
# groups of the plots -> the file (without ending)
GROUPS = {
    "deep": (["docs/rot", "docs/rot", "docs/rot"], "docs/rot"),
    "common": (["docs/a", "docs/b/c"], "docs"),
    "nested": (["docs/x", "docs/x/y"], "docs/x"),
    "none": (["first", "second"], "joined_files"),
    "single": (["solo"], "solo"),
}
for scenario, (groups, _) in GROUPS.items():
    for i, group in enumerate(groups):
        plot = S.Plot(f"{scenario}{i}", group, "1d")
        add_data(plot[1], "hist")
        p.pm.AddPlot(plot)

for mode, ending in (("pdf+", ".pdf"), ("gif+", ".gif"), ("root+", ".root")):
    for scenario, (groups, stem) in GROUPS.items():
        run = p.plot(".+", f"{scenario}[0-9]", mode)
        written = sorted(os.path.relpath(os.path.join(folder, name), p.path("out")) for folder, _, names in os.walk(p.path("out")) for name in names)
        said = saved_file(run.log, ending)
        line = f"Saved {len(groups)} plot{'s' if len(groups) > 1 else ''} to {stem + ending}."
        check(f"{mode}, plots of groups {', '.join(groups)}: {stem}{ending} and no other file", written == [stem + ending] and not run.errors(), f"{written}, {run.errors()[:1]}")
        check(f"{mode}, plots of groups {', '.join(groups)}: the run names the file by its path within the output directory", said == stem + ending and line in run.log, f"{said}: {run.log[-200:]}")
        if mode == "root+":
            file = ROOT.TFile.Open(p.path("out", stem + ending)) if os.path.isfile(p.path("out", stem + ending)) else None
            kept = file and all(file.Get(f"{group}/{scenario}{i}") for i, group in enumerate(groups))
            check(f"root+, plots of groups {', '.join(groups)}: every canvas in the folder of its group", bool(kept), f"{[f'{group}/{scenario}{i}' for i, group in enumerate(groups)]}")
            if file:
                file.Close()

# the modes writing a file per plot add no such line: their files are where the groups say
for mode in ("png", "png,pdf"):
    run = p.plot("docs/rot", "deep[0-9]", mode)
    check(f"{mode}: no line on where the files went", "Saved " not in run.log and "The files are in" not in run.log and not run.errors(), run.log[-300:])
# a joined file at the path of the file of a plot is said: a plot named like the common group in its parent group; the file of mode data (Data.root) is
# never replaced, also not by a group named like it in other case (the same file on a case-insensitive file system)
c = Project("joined_clashes")
c.inputs()
for name, group in (("sub", "g"), ("a", "g/sub"), ("b", "g/sub"), ("c", "joined_clashes"), ("d", "other"), ("e", "data")):
    plot = S.Plot(name, group, "1d")
    add_data(plot[1], "hist")
    c.pm.AddPlot(plot)
for group, name, mode, said in (
    ("g/sub", "a|b", "pdf+", "g/sub.pdf is also the file of plot sub from group g in mode pdf"),
    ("joined_clashes|other", "c|d", "pdf+", None),  # other plots joined into one file under the same name: as a run of another selection
    ("other", "d", "pdf+", None),
    ("data", "e", "root+", "The plots are saved to data_plots.root: Data.root is the file of mode data"),
):
    run = c.plot(group, name, mode)
    clashes = [line for line in run.warnings() if "is also the file of" in line or "is the file of mode data" in line]
    check(f"{mode} of {group}: {'said: ' + said if said else 'no clash said'}", (len(clashes) == 1 and said in clashes[0]) if said else not clashes, " | ".join(run.warnings()))
# a joined file that cannot be written (a folder at its path): an error naming it, no line saying it was saved, the run fails
blocked = c.path("blocked")
for ending in ("pdf", "gif"):
    os.makedirs(os.path.join(blocked, f"other.{ending}", "kept"))
    run = c.plot("other", "d", ending + "+", env={"SCIROOPLOT_OUTDIR": blocked})
    check(f"{ending}+ whose file cannot be written: an error naming it, nothing said to be saved, the run fails", run.rc != 0 and any(f"Could not write {os.path.join(blocked, 'other.' + ending)}" in line for line in run.errors()) and "Saved " not in run.log, run.log[-400:])
# a run ended while a joined file is written (Ctrl-C and the like): the file of the run before stays as it was, nothing else is left
e = Project("joined_ended")
e.inputs()
for i in range(150):
    plot = S.Plot(f"p{i}", "long", "1d")
    add_data(plot[1], "hist")
    e.pm.AddPlot(plot)


def usual_signals():
    """the signals end the program, whatever the test runner set for its background jobs"""
    for number in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP):
        signal.signal(number, signal.SIG_DFL)


for mode, ending in (("pdf+", ".pdf"), ("gif+", ".gif")):
    e.plot("long", "p[0-2]", mode)
    path = e.path("out", "long" + ending)
    before = open(path, "rb").read()
    for number in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP):
        process = subprocess.Popen([PLOT, "long", ".+", mode], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, preexec_fn=usual_signals)
        begun = False
        while process.poll() is None and not begun:
            begun = len(os.listdir(e.path("out"))) > 1  # the file being written, beside the one of the run before
            time.sleep(0.001)
        process.send_signal(number)
        status = process.wait(60)
        left = os.listdir(e.path("out"))
        check(f"{mode} ended by {number.name}: the earlier file stays, nothing else is left", begun and status == -number and left == ["long" + ending] and open(path, "rb").read() == before, f"begun {begun}, status {status}, {left}")
    run = e.plot("long", "p[0-2]", mode)
    check(f"{mode} after that: written as before", os.listdir(e.path("out")) == ["long" + ending] and not run.errors(), run.log[-300:])
# an input file at the path of an output file is not written over: the output folder set to the one of the data
i = Project("over_input")
data = i.path("data")
os.makedirs(os.path.join(data, "ana"))
for source, path in (("joined", "ana.root"), ("single", "ana/pt.root"), ("buffer", "Data.root")):
    write_objects(os.path.join(data, path), {"h": ROOT.TH1D(f"h_{source}", "", 5, 0, 1)})
    i.pm.AddDataSource(source, os.path.join(data, path))
plot = S.Plot("pt", "ana", "1d")
for source in ("joined", "single", "buffer"):
    plot[1].AddData("h", source)
i.pm.AddPlot(plot)
for mode, path in (("root+", "ana.root"), ("root", "ana/pt.root"), ("data", "Data.root")):
    path = os.path.join(data, path)
    before = open(path, "rb").read()
    run = i.plot(mode=mode, env={"SCIROOPLOT_OUTDIR": data})
    check(f"{mode}: an input file is not written over, the error names it", open(path, "rb").read() == before and run.rc != 0 and any(f"Nothing is written to {path}: it is an input of data source" in line for line in run.errors()), run.log[-400:])
run = i.plot(mode="pdf", env={"SCIROOPLOT_OUTDIR": data})
check("pdf: other files are written beside the inputs", run.rc == 0 and os.path.isfile(os.path.join(data, "ana", "pt.pdf")), run.log[-400:])
finish()

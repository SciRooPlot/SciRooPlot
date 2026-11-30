"""The modes that join the selected plots into one file (pdf+, gif+, root+) name it by one rule and say where it is: the file is named
after the deepest group all its plots are in and lies next to the folder of that group, plots without a common group make
<project>.<ending> in the output directory; the run ends with the line "Saved <n> plots to <file>." naming it by its path within the output directory, and
writes no other file. The ROOT file of root+ holds the canvases in the folders of their groups, whatever its name.
The modes writing a file per plot add no such line.
Cases: the three modes × plots of one group, of nested groups, of groups with a common parent, of unrelated groups, a single plot."""

import os

from srptest import ROOT, Project, S, add_data, check, finish, saved_file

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
finish()

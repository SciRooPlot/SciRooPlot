"""Plots made again and again in one process leave no ROOT objects behind: a program generates the same plots several times in a row
(every data kind read from a file and handed over in memory in a list, data in every collection class in a file by path and by search, a ratio, a multi-panel plot with a colour-scale cell, legends,
texts and shapes), clearing the data buffer and the canvases after each run, in the modes root+, pdf+, gif+, data and png; from the
second run on the number of objects of every ROOT class stays the same (ROOT's object table, Root.ObjectStat).
Not counted: what ROOT keeps of every directory written to a file (one identifier string and list entry per directory at most). Not
covered: trees (ROOT's multi-threaded event loops over chains keep objects of every loop, about two of four classes per thread).
The memory of the process stays the same too for a plot made 60 times (the commands run when a canvas is painted are compiled once).
"""

import json
import os
import sys

from srptest import DATA_KINDS, Project, ROOT, check, collection, data_objects, finish, formula, own, put, python, write_objects

RUNS = 4
MODES = ("root+", "pdf+", "gif+", "data", "png")  # data paints nothing
p = Project("repeated")  # the folder and the inputs; the program runs in a process of its own
inputs = p.path("inputs.root")
write_objects(inputs, data_objects())
containers = ROOT.TFile(p.path("containers.root"), "RECREATE")  # data in every collection class in a directory, by path and by search (from the top of the file, another data source)
folder = containers.mkdir("dir")
for kind in ("TList", "THashList", "TObjArray", "TOrdCollection", "TSortedList", "THashTable", "TFolder", "TMap"):
    outer, inner = collection(kind, kind), collection("TList", "inner")
    put(inner, own(data_objects()["hist"].Clone(f"in_{kind}")))
    put(outer, inner)
    folder.cd()
    outer.Write(kind, ROOT.TObject.kSingleKey)
containers.Close()
with open(p.path(".rootrc"), "w") as f:
    f.write("Root.ObjectStat: 1\n")  # read from the working directory when ROOT starts

lines = []
for kind, (dim, _, props) in DATA_KINDS.items():
    base = "1d" if dim == 1 else "2d"
    if "formula" in props:
        add = f"AddFunction({formula(kind)!r}).SetRangeX(1., 10.)" + (".SetRangeY(1., 10.)" if dim == 2 else "")
        lines.append(f'p = Plot("{kind}", "g", "{base}")\np[1].{add}\npm.AddPlot(p)')
        continue
    project = (".Project([0])" if dim == 1 else ".Project([0, 1])") if "projected" in props else ""
    lines.append(f'p = Plot("{kind}", "g", "{base}")\np[1].AddData("{kind}", "inputs"){project}.SetLegendLabel("<name>")\np[1].AddLegend()\npm.AddPlot(p)')
    lines.append(f'p = Plot("{kind}_memory", "g", "{base}")\np[1].AddData("{kind}", "memory"){project}\npm.AddPlot(p)')
lines.append('p = Plot("containers", "g", "1d")\n' + "\n".join(f'p[1].AddData("dir/{k}/inner/in_{k}", "containers")\np[1].AddData("in_{k}", "searched")' for k in ("TList", "THashList", "TObjArray", "TOrdCollection", "TSortedList", "THashTable", "TFolder", "TMap")) + "\npm.AddPlot(p)")
lines.append('p = Plot("ratio", "g", "1d_ratio")\np[1].AddData("hist", "inputs")\np[1].AddData("graph", "inputs")\np[2].AddRatio(Data("hist", "inputs"), Data("graph", "inputs"))\npm.AddPlot(p)')
lines.append('p = Plot("grid", "g", "2d_2x2")\nfor pad in (1, 2, 4, 5):\n    p[pad].AddData("hist2d", "inputs")\np[1].AddText("text")\np[2].AddLine((2., 2.), (5., 5.))\np[4].AddRegionX(3., 4.)\npm.AddPlot(p)')
program = f"""import json
import os
import shutil

import ROOT
from SciRooPlot import *

ROOT.gROOT.SetBatch(True)
ROOT.TH1.AddDirectory(False)  # the histograms read stay when the file is closed
assert ROOT.TObject.GetObjectStat(), "object statistics not on"
source = ROOT.TFile.Open({inputs!r})
memory = ROOT.TList()
memory.SetName("memory")
for key in source.GetListOfKeys():
    obj = key.ReadObj()
    ROOT.SetOwnership(obj, False)
    memory.Add(obj)
source.Close()
pm = PlotManager("repeated")
for base in ("1d", "1d_ratio", "2d", "2d_2x2"):
    pm.AddBasePlot(PlotManager.MakeBasePlot(base))
pm.AddDataSource("inputs", {inputs!r})
pm.AddDataSource("memory", memory)
pm.AddDataSource("containers", {p.path("containers.root")!r})
pm.AddDataSource("searched", {p.path("containers.root")!r})
{chr(10).join(lines)}
pm.SetOutputDirectory({p.path("out")!r})
def directories():  # the directories written to the output files of the run
    def count(directory):
        subs = [directory.GetDirectory(key.GetName()) for key in directory.GetListOfKeys() if key.GetClassName() == "TDirectoryFile"]
        return len(subs) + sum(count(sub) for sub in subs)
    n = 0
    for name in (os.listdir({p.path("out")!r}) if os.path.isdir({p.path("out")!r}) else []):  # the file of mode root+ or of mode data
        path = {p.path("out")!r} + "/" + name
        f = ROOT.TFile.Open(path) if name.endswith(".root") else None
        if f:
            n += count(f) + 1
            f.Close()
    return n


counts = {{}}
MODES = {MODES!r}
for mode in MODES:
    counts[mode] = []
    for run in range({RUNS}):
        shutil.rmtree({p.path("out")!r}, ignore_errors=True)
        pm.GeneratePlots(mode)
        pm.ClearDataBuffer()
        pm.ClearCanvasRegistry()
        ROOT.gObjectTable.UpdateInstCount()
        found = {{c.GetName(): c.GetInstanceCount() for c in ROOT.gROOT.GetListOfClasses() if c.GetInstanceCount()}}
        found["directories written"] = directories()
        counts[mode].append(found)
print("COUNTS " + json.dumps(counts), flush=True)
"""
out = python(program, cwd=p.dir, timeout=3600)
found = [line[7:] for line in out.text.splitlines() if line.startswith("COUNTS ")]
check("the program runs", out.rc == 0 and found, out.tail(1500))
if found:
    counts = json.loads(found[0])
    for mode, runs in counts.items():
        runs[1].pop("directories written")
        for n in range(2, RUNS):
            written = runs[n].pop("directories written")
            grown = {cls: runs[n].get(cls, 0) - runs[n - 1].get(cls, 0) for cls in set(runs[n]) | set(runs[n - 1]) if runs[n].get(cls, 0) != runs[n - 1].get(cls, 0)}
            # ROOT keeps the identifier of every directory it writes (a TObjString in a TList), whatever is deleted
            kept = {cls: k for cls, k in grown.items() if not (cls in ("TObjString", "TList") and 0 < k <= written)}
            check(f"mode {mode}: run {n + 1} leaves as many objects of every class as run {n}", not kept, f"{str(kept)[:600]} ({written} directories written)")
made = sum(line.count("pm.AddPlot") for line in lines) * RUNS * (len(MODES) - 1)  # mode data paints nothing
check("every plot made in every mode but data in every run", out.text.count("Created plot") == made, f"{out.text.count('Created plot')} of {made}")
errors = [line for line in out.text.splitlines() if "[ ERR" in line or "Error in <" in line]
check("no errors", not errors, " | ".join(errors[:5]))
# the memory after giving free memory back to the system; ROOT's interpreter keeps about 30 kB of everything it compiles (Linux: read from /proc)
MEMORY = """
import ctypes
import os
import ROOT
import SciRooPlot as S
ROOT.gROOT.SetBatch(True)
hist = ROOT.TH1D("hist", "", 10, 0.0, 1.0)
hist.Fill(0.5)
pm = S.PlotManager()
pm.SetOutputDirectory(os.getcwd())
pm.AddBasePlot(S.PlotManager.MakeBasePlot("1d"))
pm.AddDataSource("inputs", [hist])
plot = S.Plot("same", "memory", "1d")
plot[1].AddData("hist", "inputs", "a histogram").SetColor("#123456")
plot[1].AddLegend()
pm.AddPlot(plot)


def resident(times, mode):
    for _ in range(times):
        pm.GeneratePlots(mode)
    ctypes.CDLL(None).malloc_trim(0)
    return int(next(line for line in open("/proc/self/status") if line.startswith("VmRSS")).split()[1])


for mode in ("root+", "pdf"):
    before = resident(10, mode)
    print("GROWN", mode, (resident(60, mode) - before) / 60)
"""
if sys.platform.startswith("linux") and "ASAN_OPTIONS" not in os.environ:  # a sanitizer keeps freed memory
    grown = python(MEMORY, cwd=p.dir)
    kept = {line.split()[1]: float(line.split()[2]) for line in grown.stdout.splitlines() if line.startswith("GROWN")}
    for mode in ("root+", "pdf"):
        check(f"mode {mode}: a plot made again and again keeps less than 20 kB each time", kept.get(mode, 1e9) < 20.0, f"{kept.get(mode)} kB" if kept else grown.tail())
finish()

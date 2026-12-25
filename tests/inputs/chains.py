"""A tree or RNTuple found in several inputs of a data source is read as one chain where the inputs are combined (CombineInputs), its rows in the documented order (skill, Data sources):
the inputs in the order given, the files of a directory and of a wildcard alphabetically (also a wildcard in a directory of the path; by
the bytes of their names, whatever locale the program set),
the folders of a wildcard in a file (file.root:DF_*) in the order of the file, also in every file of a directory (dir/:DF_*, also of a
wildcard in the directory); the first whole file holding the tree contributes its first match of the name (the search: its folder first, then its sub-folders;
other folders beside the one found that hold the tree too are reported, once), the files after it the tree at the same path in them, a data source restricted to a folder (src:DF_1, src:DF_[45]) that folder of every file
holding it; inputs without the tree (also with a histogram of its name) and trees without rows add nothing; in-memory trees join the chain where they were added. Entries(n)
and Entries(a, b) count the rows of the whole chain, across the boundaries of its inputs. RNTuples are chained when they have the same
path in every input (also given as a path in the name). Inputs that cannot be chained are reported, the plot is lost: a column of another
type or missing in one input (the error names what the tree is chained from and the reason ROOT's tree reader gives), RNTuples under different paths, a TTree in some inputs and
an RNTuple in others. The reading summary names the inputs a chain is made of. A tree in a file whose folders have * [ ] in their
names (run[1]/) is read like any other, also by requests that are read on several threads.
Covers: chained trees (AO2D-like folders in the order of the file, wildcards in directories, ordering by
Entries, the first match in the first file and the same path in the others, schema problems), RNTuple chains, an RNTuple without rows,
a damaged column.
"""

import os

import numpy as np
from srptest import ROOT, Project, S, check, finish, left_out, missing, python, write_tree

p = Project("chains")
blocks = {}  # block number: its row ids


def tree(path, block, n, folder="", name="t", ntuple=False, v_type=np.float64, columns=("idx", "v")):
    """a tree of n rows with the ids block*100 + row (idx) and v = idx / 2, written into a file (a folder of it)"""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    ids = np.arange(block * 100, block * 100 + n, dtype=np.int64)
    blocks[block] = ids
    data = {"idx": ids, "v": (ids * 0.5).astype(v_type), "w": ids * 0.25}
    write_tree(path, {c: data[c] for c in columns}, name=name, folder=folder, ntuple=ntuple)
    return path


def hist_only(path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    f = ROOT.TFile(path, "RECREATE")
    ROOT.TH1D("h", "", 1, 0.0, 1.0).Write()
    f.Close()
    return path


def hist_named_as_tree(path):
    f = ROOT.TFile(path, "UPDATE")
    ROOT.TH1D("t", "", 1, 0.0, 1.0).Write()
    f.Close()
    return path


def key_order(path, prefix=""):
    """the folders of a file in the order ROOT lists its keys"""
    f = ROOT.TFile(path)
    names = list(dict.fromkeys(k.GetName() for k in f.GetListOfKeys() if k.GetName().startswith(prefix)))
    f.Close()
    return names


A = tree(p.path("a.root"), 1, 30)
B = tree(p.path("b.root"), 2, 40)
for block, run in ((3, 2), (4, 10), (5, 3)):
    tree(p.path("parts", f"part{run}.root"), block, 15 + block)
for block, sub in ((6, "a/x.root"), (7, "b/c/y.root")):
    tree(p.path("dir", sub), block, 10 + block)
tree(p.path("dir", "b", "w.root"), 8, 14, folder="nested")  # the tree only in a sub-folder of the file
hist_only(p.path("dir", "d", "z.root"))
with open(p.path("dir", "a", "table.csv"), "w") as f:
    f.write("idx,v\n1,2\n")
for block, run in ((9, 2), (10, 11), (11, 3)):
    tree(p.path("runs", f"run{run}", "AO2D.root"), block, 10 + block)
AO2D = {"AO2D_1.root": (("DF_3", 12), ("DF_1", 13)), "AO2D_10.root": (("DF_2", 14),), "AO2D_2.root": (("DF_5", 15), ("DF_4", 16), ("other", 17))}
folderBlocks = {}
for fileName, folders in AO2D.items():
    for folder, block in folders:
        tree(p.path("ao", fileName), block, block - 5, folder=folder, name="O2track")
        folderBlocks[(fileName, folder)] = block
tree(p.path("ao2", "AO2D_1.root"), 32, 9, folder="DF_3", name="O2track")
E = p.path("empty.root")
write_tree(E, {"idx": np.zeros(0, dtype=np.int64), "v": np.zeros(0)})
H = hist_only(p.path("histonly.root"))
C = tree(p.path("c.root"), 18, 5)
F = tree(p.path("f.root"), 19, 3, folder="DF_1")
tree(F, 20, 4, folder="DF_2")
HT = hist_named_as_tree(hist_only(p.path("histt.root")))
HF = hist_named_as_tree(tree(p.path("histabove.root"), 31, 9, folder="nested"))
memoryFile = ROOT.TFile.Open(tree(p.path("memory", "m.root"), 21, 6))
memoryTree = memoryFile.Get("t")
# RNTuples
RA = tree(p.path("rn", "a.root"), 22, 10, name="nt", ntuple=True)
RB = tree(p.path("rn", "b.root"), 23, 11, name="nt", ntuple=True)
tree(RA, 24, 7, folder="sub", name="nt", ntuple=True)
tree(RB, 25, 8, folder="sub", name="nt", ntuple=True)
RC = tree(p.path("rn", "c.root"), 26, 5, folder="other", name="nt", ntuple=True)
TNT = tree(p.path("rn", "tree_nt.root"), 27, 5, name="nt")  # a TTree of the RNTuple's name
# inputs that cannot be chained
S0 = tree(p.path("schema", "s0.root"), 28, 10)
S1 = tree(p.path("schema", "s1.root"), 29, 10, v_type=np.float32)
S2 = tree(p.path("schema", "s2.root"), 30, 10, columns=("idx", "w"))

aoOrder = [(f, folder) for f in sorted(AO2D) for folder in key_order(p.path("ao", f), "DF_")]
sources = {  # data source: (inputs, data name, the blocks of the chain in order, what the reading summary names)
    "files": ([B, A], "t", [2, 1], "2 files"),
    "wildcard": ([p.path("parts", "part*.root")], "t", [4, 3, 5], "3 files"),
    "directory": ([p.path("dir") + "/"], "t", [6, 7], "2 files"),
    "directory_wildcard": ([p.path("runs", "run*", "AO2D.root")], "t", [10, 9, 11], "3 files"),
    "folders": ([p.path("ao", "AO2D_*.root") + ":DF_*"], "O2track", [folderBlocks[k] for k in aoOrder], f"{len(aoOrder)} folders in 3 files"),
    "folders_some": ([p.path("ao", "AO2D_?.root") + ":DF_[13]"], "O2track", [folderBlocks[k] for k in aoOrder if k[0] == "AO2D_1.root" and k[1] in ("DF_1", "DF_3")], "2 folders in 1 file"),
    "directory_folders": ([p.path("ao") + "/:DF_*"], "O2track", [folderBlocks[k] for k in aoOrder], f"{len(aoOrder)} folders in 3 files"),
    "directory_pattern_folders": ([p.path("a?") + "/:DF_*"], "O2track", [folderBlocks[k] for k in aoOrder], f"{len(aoOrder)} folders in 3 files"),
    "whole_files": ([p.path("ao", "AO2D_*.root")], "O2track", [12], ""),
    "whole_files_same_folder": ([p.path("ao", "AO2D_1.root"), p.path("ao2", "AO2D_1.root"), p.path("ao", "AO2D_2.root")], "O2track", [12, 32], "2 files"),
    "whole_files:DF_1": (None, "O2track", [13], ""),
    "whole_files:DF_[45]": (None, "O2track", [folderBlocks[k] for k in aoOrder if k[1] in ("DF_4", "DF_5")], "2 folders in 1 file"),
    "with_empty": ([E, A], "t", [1], "2 files"),
    "without_tree": ([A, H, B], "t", [1, 2], "2 files"),
    "histogram_of_the_name": ([HT, A, B], "t", [1, 2], "2 files"),
    "histogram_above": ([HF], "t", [31], ""),
    "files_and_folders": ([C, F + ":DF_*"], "t", [18, 19, 20], "1 file and 2 folders in 1 file"),
    "file_and_memory": ([A], "t", [1, 21], "1 file and 1 folder in 1 file"),
    "rntuples": ([RB, RA], "nt", [23, 22], "2 files"),
    "rntuple_folders": ([RA + ":sub", RB + ":sub"], "nt", [24, 25], "2 folders in 2 files"),
    "rntuple_files": ([RA, RB], "sub/nt", [24, 25], "2 files"),
}
for source, (inputs, _, _, _) in sources.items():
    if inputs:
        p.pm.AddDataSource(source, inputs).CombineInputs()
p.pm.AddDataSource("file_and_memory", memoryTree)
failing = {  # data source: (inputs, data name, the error)
    "column_type": ([S0, S1], "t", ("contains data of type float", "the tree is chained from 2 files: do all inputs of the data source have the same columns?")),
    "column_missing": ([S0, S2], "t", ("does not have a branch called v", "the tree is chained from 2 files: do all inputs of the data source have the same columns?")),
    "histogram_only": ([HT, H], "t", "it is a TH1D, Project1D(), Profile1D(), Scatter() and Efficiency1D() apply to trees and tables only (it is drawn without them)."),
    "rntuple_paths": ([RA + ":sub", RC + ":other"], "nt", f"ROOT chains RNTuples only under the same path, but it is sub/nt in {RA} and other/nt in {RC}"),
    "tree_and_rntuple": ([RA, TNT], "nt", "it is a TTree in some inputs and an RNTuple in others"),
}
for source, (inputs, _, _) in failing.items():
    p.pm.AddDataSource(source, inputs).CombineInputs()
# folders with the characters of a wildcard in their names (a path that exists as written is taken as it is)
special = {"brackets": "run[1]", "bracket_open": "run[1", "bracket_close": "run1]", "star": "run*1"}
for block, (source, folderName) in enumerate(special.items(), start=40):
    p.pm.AddDataSource(source, tree(p.path("special", folderName, "s.root"), block, 20 + block))


def rows(order):
    return np.concatenate([blocks[b] for b in order]) if order else np.zeros(0, dtype=np.int64)


expected = {}  # plot: (what, expected ids)
for source, (_, name, order, _) in sources.items():
    for entries in (None, (7,), (5, 35)):
        plotName = f"c{len(expected)}"
        plot = S.Plot(plotName, "chains", "1d")
        data = plot[1].AddData(name, source).Scatter("idx", "v")
        ids = rows(order)
        if entries:
            data.Entries(*entries)
            ids = ids[: entries[0]] if len(entries) == 1 else ids[entries[0] : entries[1]]
        p.pm.AddPlot(plot)
        expected[plotName] = (f"{source}{f': Entries{entries}' if entries else ''}", ids)
for source, (_, name, _) in failing.items():
    plot = S.Plot(source, "failing", "1d")
    plot[1].AddData(name, source).Project1D(("v", 10, [0.0, 100.0]))
    p.pm.AddPlot(plot)
for block, source in enumerate(special, start=40):  # projections are read on several threads (the scatter plots above on one)
    plot = S.Plot(source, "special", "1d")
    plot[1].AddData("t", source).Project1D(("idx", 100, [block * 100.0, block * 100.0 + 100.0]))
    p.pm.AddPlot(plot)

run = p.plot("chains")
for plotName, (what, ids) in expected.items():
    obs = run.objects(plotName, "chains")
    got = [int(obs[0].GetPointX(i)) for i in range(obs[0].GetN())] if obs else None
    ok = got == list(ids) and all(obs[0].GetPointY(i) == ids[i] * 0.5 for i in range(len(ids)))
    check(f"{what}: the rows of the chain in the documented order", ok, f"ids {got[:12] if got is not None else None}..., expected {list(ids)[:12]}...")
log = run.log
for source, (_, name, order, inputs) in sources.items():
    location = f"tree {name} of data source {source}:"  # a restricted data source as <source>:<folder>
    summary = [line for line in log.splitlines() if f"] {location} " in line]
    n = len(rows(order))
    want = f"] {location} {n} rows" + (f" from {inputs}," if inputs else ",")
    check(f"{source}: the reading summary names the inputs of the chain", summary and all(want in line for line in summary), f"{summary[:2]}, expected '{want}'")
# a whole file with the tree in several folders: the folders not read are named once per file, with the data source to give instead
hidden = [w for w in run.warnings() if "only the one in" in w]
for f, prefix in (("AO2D_1.root", "DF_"),):
    folders = [folder for folder in key_order(p.path("ao", f)) if (f, folder) in folderBlocks]
    want = f"Tree O2track is in {len(folders)} folders of {p.path('ao', f)} ({folders[0]}, {folders[1]}{', ...' if len(folders) > 2 else ''}): only the one in {folders[0]} is read (data source whole_files). To read all of them, give the folders in the data source, e.g. {p.path('ao', f)}:{prefix}*."
    check(f"a whole file with the tree in several folders ({f}) is reported once, naming the folders and what to give instead", sum(want in w for w in hidden) == 1, " | ".join(hidden))
check("a file with the tree in one folder only is not reported", not [w for w in hidden if "AO2D_10.root" in w], " | ".join(hidden))
expectedWarnings = [f"No folders match DF_[13] in {p.path('ao', 'AO2D_2.root')} (data source folders_some)", "labels of the X axis", "only the one in"]  # the look of long index labels
other = [w for w in run.warnings() if not any(e in w for e in expectedWarnings)]
check("the chains give no other warnings", not other, " | ".join(other[:5]))
check("the chains give no errors", not run.errors(), " | ".join(run.errors()[:5]))

failed = p.plot("failing")
for source, (_, name, text) in failing.items():
    lost = not failed.canvas(source, "failing")
    reported = [line for line in failed.errors() if all(t in line for t in ((text,) if isinstance(text, str) else text)) and f"{source}:{name}" in line]
    check(f"{source}: inputs that cannot be chained are reported, the plot is lost", lost and reported, f"plot {'lost' if lost else 'made'}; errors {failed.errors()[:3]}")
    check(f"{source}: reported as missing", f"{source}:{name}" in missing(failed), str(sorted(missing(failed))))
check("the reason of ROOT's tree reader is in the error, not a line of its own", not [line for line in failed.log.splitlines() if "Error in <TTreeReader" in line], failed.log[-400:])

# a run of its own: ROOT reading such a file on several threads ends the program
read = p.plot("special")
for block, (source, folderName) in enumerate(special.items(), start=40):
    obs = read.objects(source, "special")
    got = [obs[0].GetBinContent(i) for i in range(1, 101)] if obs else None
    check(f"a tree in a file of the folder {folderName}/: every row read by a projection", got == [1.0] * (20 + block) + [0.0] * (80 - block), f"{got[:30] if got else got}; {read.errors()[:2]} {read.log[-200:] if not obs else ''}")
check("the trees in folders with wildcard characters give no warnings or errors", not read.errors() and not read.warnings(), " | ".join((read.errors() + read.warnings())[:5]))

# a program that set a locale (Python's locale.setlocale): the files of a wildcard stay in the order of their bytes, as those of a directory
for name in ("a_1", "B_2", "c_3"):
    tree(p.path("cases", f"{name}.root"), 31, 3)
code = f"""import locale
try:
    locale.setlocale(locale.LC_ALL, "en_US.UTF-8")
except locale.Error:
    print("NO_LOCALE")
    raise SystemExit
import os
from SciRooPlot import *
pm = PlotManager("")
pm.AddDataSource("wildcard", {p.path("cases", "*.root")!r})
pm.AddDataSource("directory", {p.path("cases")!r})
for source in ("wildcard", "directory"):
    print(source.upper(), " ".join(os.path.basename(str(path)) for path in pm.ExpandInputs(source)))
"""
out = python(code)
if "NO_LOCALE" in out.text:
    left_out("locales", "the order of a wildcard under a locale")
else:
    for source in ("WILDCARD", "DIRECTORY"):
        got = next((line.split()[1:] for line in out.text.splitlines() if line.startswith(source)), None)
        check(f"a program with a locale, {source.lower()} input: the files in the order of their bytes", got == ["B_2.root", "a_1.root", "c_3.root"], f"{got}")

# an RNTuple without rows (ROOT crashes reading it on one thread, as scatter plots and entry ranges are): as a tree without rows
emptyInputs = Project("no_rows")
N0 = p.path("rn", "without_rows.root")
write_tree(N0, {"idx": np.zeros(0, dtype=np.int64), "v": np.zeros(0)}, name="nt", ntuple=True)
emptyInputs.pm.AddDataSource("no_rows", N0)
emptyInputs.pm.AddDataSource("no_rows_first", [N0, RA]).CombineInputs()
REQUESTS = {
    "scatter": lambda data: data.Scatter("idx", "v"),
    "range": lambda data: data.Project1D(("idx", 10, [0.0, 10000.0])).Entries(0, 5),
    "projection": lambda data: data.Project1D(("idx", 10, [0.0, 10000.0])),
}
for source in ("no_rows", "no_rows_first"):
    for what, request in REQUESTS.items():
        plot = S.Plot(f"{source}_{what}", "no_rows", "1d")
        request(plot[1].AddData("nt", source))
        emptyInputs.pm.AddPlot(plot)
read = emptyInputs.plot("no_rows")
said = read.warnings("No entries selected in tree no_rows:nt")
check("an RNTuple without rows: warned about for each request, no crash", read.rc == 0 and len(said) == len(REQUESTS), f"exit status {read.rc} | {read.log[-300:]}")
counts = [read.drawn(f"no_rows_first_{what}", "no_rows")[0][0] if read.drawn(f"no_rows_first_{what}", "no_rows") else None for what in REQUESTS]
got = [None if obj is None else obj.GetN() if obj.InheritsFrom("TGraph") else obj.GetEntries() for obj in counts]
check("an RNTuple without rows chained with one that has some: their rows are read", got == [10, 5, 10], str(got))

# values of a tree whose bytes in the file are damaged: the column and the file as reason, not a mistake in the request
damaged = Project("damaged")
D = p.path("damaged.root")
write_tree(D, {"idx": np.arange(5000, dtype=np.int64), "v": np.random.default_rng(1).normal(size=5000)})
f = ROOT.TFile(D)
begin = f.Get("t").GetBranch("v").GetBasketSeek(0)
f.Close()
with open(D, "r+b") as f:
    f.seek(begin + 100)
    f.write(bytes(range(200)))
damaged.pm.AddDataSource("damaged", D)
for column in ("idx", "v"):
    plot = S.Plot(column, "damaged", "1d")
    plot[1].AddData("t", "damaged").Project1D(column)
    damaged.pm.AddPlot(plot)
read = damaged.plot("damaged")
said = read.errors("the file is probably damaged (copy it again)")
check("a column whose values are damaged in the file: the reason, only its plot lost", len(said) == 1 and "column v in row 0" in said[0] and bool(read.drawn("idx", "damaged")) and not read.drawn("v", "damaged"), " | ".join(read.errors()[:4]))
finish()

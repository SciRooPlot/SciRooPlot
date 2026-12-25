"""Data is read from the first input of a data source that holds it, whatever it is; combined (AddDataSource(...).CombineInputs()) it is read
from all inputs holding it at the path of the first: trees and RNTuples are chained, the rows of tables appended, histograms of any
dimension and content type, profiles, polygon and sparse histograms and efficiencies added, compared with ROOT's hadd or the contents
known. Graphs and functions stay those of the first input. The setting belongs to the data source: inputs appended before or after are
covered, replacing the inputs resets it, it is saved with the project and applies to its folders (src:folder), and the folders of a
wildcard are inputs like files. Sums of small integers do not overflow, statistics and errors are those of the sum, also where an axis
range is stored. Messages: one line where data is in several inputs but not in all, an error naming the input where the same path holds
another kind or binning (the plot is lost), a line once that only the first of several inputs is read, unless CombineInputs(False) says so;
nothing where every input holds its own data. Covers: histograms read from one input while trees were chained, without a word.
"""

import os

import numpy as np
from srptest import ROOT, Project, S, check, finish, missing, one_bin, write_tree

p = Project("combined")
ROOT.TH1.AddDirectory(False)
FILLS = {"a": (1.5, 1.5, 2.5), "b": (2.5, 3.5), "c": (0.5,)}
KINDS = {
    "th1d": lambda: ROOT.TH1D("th1d", "", 4, 0, 4),
    "th1c": lambda: ROOT.TH1C("th1c", "", 4, 0, 4),
    "th1f": lambda: ROOT.TH1F("th1f", "", 4, np.array([0.0, 1.0, 2.0, 3.5, 4.0])),
    "th2s": lambda: ROOT.TH2S("th2s", "", 4, 0, 4, 2, 0, 2),
    "th3i": lambda: ROOT.TH3I("th3i", "", 4, 0, 4, 2, 0, 2, 2, 0, 2),
    "profile": lambda: ROOT.TProfile("profile", "", 4, 0, 4),
    "sparse": lambda: ROOT.THnSparseS("sparse", "", 2, np.array([4, 2], dtype=np.int32), np.array([0.0, 0.0]), np.array([4.0, 2.0]), 1024 * 16),
    "dense": lambda: ROOT.THnF("dense", "", 2, np.array([4, 2], dtype=np.int32), np.array([0.0, 0.0]), np.array([4.0, 2.0])),
    "efficiency": lambda: ROOT.TEfficiency("efficiency", "", 4, 0, 4),
    "poly": lambda: poly(),
}


def poly():
    h = ROOT.TH2Poly("poly", "", 0, 4, 0, 2)
    for i in range(4):
        h._AddBin(float(i), 0.0, i + 1.0, 2.0)  # AddBin with numbers fails in a pythonization of ROOT
    return h


def filled(kind, name, times=1):
    h = KINDS[kind]()
    if kind not in ("efficiency", "sparse", "dense", "poly"):
        h.Sumw2()
    for x in FILLS[name]:
        for _ in range(times):
            if kind == "efficiency":
                h.Fill(x > 2, x)
            elif kind in ("sparse", "dense"):
                h.Fill(np.array([x, 0.5]))
            elif kind == "th3i":
                h.Fill(x, 0.5, 0.5)
            elif kind in ("th1d", "th1c", "th1f"):
                h.Fill(x)
            else:
                h.Fill(x, 0.5)
    return h


def write(path, objects, folder=""):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    f = ROOT.TFile(path, "UPDATE")
    if folder:
        f.mkdir(folder, "", True).cd()
    for obj in objects:
        obj.Write()
    f.Close()
    return path


files = [write(p.path("in", f"{name}.root"), [filled(kind, name) for kind in KINDS], "all/kinds") for name in FILLS]
for i, (name, path) in enumerate(zip(FILLS, files)):
    write_tree(path, {"x": np.full(10 + i, 0.5 + i)}, name="t", folder="all/kinds")
    write(path, [one_bin("only_" + name, 5 + i)])
    os.makedirs(p.path("tables", name))
    with open(p.path("tables", name, "tab.csv"), "w") as f:
        f.write({"a": "# from a\nx,y\n1,2\n3,4\n", "b": "x,y\n5,6.5\n", "c": "# x,y\n7,8\n\n"}[name])
# histograms of small integers whose sum does not fit them, an axis range stored with the first, a fit stored with it
big = []
for name in FILLS:
    h = filled("th1c", name, 50)
    h.GetXaxis().SetRange(2, 2)
    if name == "a":
        h.GetListOfFunctions().Add(ROOT.TF1("fit", "x", 0, 4))
    big.append(write(p.path("big", f"{name}.root"), [h]))
# two in three inputs hold it; at another path in the third (not the same data)
some = [write(p.path("some", "0.root"), [one_bin("other", 1)]), write(p.path("some", "1.root"), [one_bin("h", 2)], "d"), write(p.path("some", "2.root"), [one_bin("h", 40)], "d"), write(p.path("some", "3.root"), [one_bin("h", 800)], "e")]
folders = p.path("folders.root")
for i in range(3):
    write(folders, [one_bin("h", 10**i)], f"DF_{i}")
graphs = []
for i in range(2):
    g = ROOT.TGraph(1, np.array([1.0]), np.array([0.5 + i]))
    g.SetName("g")
    graphs.append(write(p.path("graphs", f"{i}.root"), [g, ROOT.TF1("f", f"{i + 1}*x", 0, 1)]))
labels = []
for i, name in enumerate(("cut", "other cut")):
    h = ROOT.TH1D("h", "", 2, 0, 2)
    h.GetXaxis().SetBinLabel(1, name)
    labels.append(write(p.path("labels", f"{i}.root"), [h]))
bins, kinds = [], []
for i, h in enumerate((ROOT.TH1D("h", "", 2, 0, 2), ROOT.TH1D("h", "", 4, 0, 2))):
    bins.append(write(p.path("bins", f"{i}.root"), [h]))
for i, h in enumerate((ROOT.TH1D("h", "", 2, 0, 2), ROOT.TH2D("h", "", 2, 0, 2, 2, 0, 2))):
    kinds.append(write(p.path("kinds", f"{i}.root"), [h]))
treeKind = [bins[0], p.path("kinds", "tree.root")]
write_tree(treeKind[1], {"x": np.ones(3)}, name="h")
tablesOther = [p.path("tables", "a", "tab.csv"), p.path("tables", "other", "tab.csv")]
os.makedirs(os.path.dirname(tablesOther[1]))
with open(tablesOther[1], "w") as f:
    f.write("x,z\n1,2\n")

tables = [p.path("tables", name, "tab.csv") for name in FILLS]
p.pm.AddDataSource("first", files + tables)
p.pm.AddDataSource("all", files + tables).CombineInputs()
p.pm.AddDataSource("switched", files).CombineInputs().CombineInputs(False)
p.pm.AddDataSource("big", big).CombineInputs()
p.pm.AddDataSource("some", some).CombineInputs()
p.pm.AddDataSource("folders", folders + ":DF_*").CombineInputs()
p.pm.AddDataSource("folders_first", folders + ":DF_*")
p.pm.AddDataSource("whole", folders).CombineInputs()
p.pm.AddDataSource("graphs", graphs).CombineInputs()
p.pm.AddDataSource("appended", files[0]).CombineInputs()
p.pm.AddDataSource("appended", files[1])
p.pm.AddDataSource("appended", files[2])
p.pm.AddDataSource("before", files[0])
p.pm.AddDataSource("before", files[1:]).CombineInputs()
p.pm.AddDataSource("replaced", files).CombineInputs()
p.pm.AddDataSource("replaced", files[1:], True)
failing = {
    "labels": (labels, "its x axis has other labels ('other cut' instead of 'cut' at bin 1)"),
    "bins": (bins, "its x axis has 4 bins from 0 to 2 instead of 2 bins from 0 to 2"),
    "kinds": (kinds, "it is a TH2D instead of a TH1D"),
    "tree_kind": (treeKind, "it is a TTree instead of a TH1D"),
}
for source, (inputs, _) in failing.items():
    p.pm.AddDataSource(source, inputs).CombineInputs()
p.pm.AddDataSource("other_columns", tablesOther).CombineInputs()


def add(name, group, items, base="1d", request=None):
    plot = S.Plot(name, group, base)
    for data, source in items:
        d = plot[1].AddData(data, source)
        if request:
            request(d)
    p.pm.AddPlot(plot)


for kind in ("th1d", "th1c", "th1f", "profile", "efficiency"):
    add(kind, "sums", [(kind, "all"), (kind, "first")])
for kind in ("th2s", "poly"):
    add(kind, "sums", [(kind, "all")], "2d")
add("th3i", "sums", [("th3i", "all")], request=lambda d: d.ProjectX())
for kind in ("sparse", "dense"):
    add(kind, "sums", [(kind, "all")], request=lambda d: d.Project([0]))
add("tree", "sums", [("t", "all"), ("t", "first")], request=lambda d: d.Project1D(("x", 4, [0.0, 4.0])))
add("table", "sums", [("tab", "all"), ("tab", "first")], request=lambda d: d.Scatter("x", "y"))
add("big", "sums", [("th1c", "big")])
add("some", "sums", [("h", "some")])
add("folders", "sums", [("h", "folders"), ("h", "whole:DF_*"), ("h", "whole"), ("h", "folders_first"), ("h", "whole:DF_1")])
add("graphs", "sums", [("g", "graphs"), ("f", "graphs")])
add("setting", "sums", [("th1d", source) for source in ("appended", "before", "replaced", "switched")])
add("own", "sums", [(f"only_{name}", "all") for name in FILLS])
for source in failing:
    add(source, "failing", [("h", source)])
add("other_columns", "failing", [("tab", "other_columns")], request=lambda d: d.Scatter("x", "y"))
add("quiet", "notes", [(f"only_{name}", "first") for name in FILLS])
add("note", "notes_first", [("th1d", "first"), ("t", "first")][:1])
add("switched", "notes_off", [("th1d", "switched")])
add("quiet_all", "notes_all", [(f"only_{name}", "all") for name in FILLS] + [("g", "graphs")])

run = p.plot("sums")


def contents(h):
    return [h.GetBinContent(i) for i in range(h.GetNcells())]


def total(kind, names=tuple(FILLS)):
    """the histograms filled in one go"""
    h = KINDS[kind]()
    if kind in ("th1c", "th2s", "th3i"):
        h = {"th1c": ROOT.TH1D("s", "", 4, 0, 4), "th2s": ROOT.TH2D("s", "", 4, 0, 4, 2, 0, 2), "th3i": ROOT.TH1D("s", "", 4, 0, 4)}[kind]
    for x in (x for name in names for x in FILLS[name]):
        if kind in ("th1d", "th1c", "th1f", "th3i"):
            h.Fill(x)
        elif kind == "efficiency":
            h.Fill(x > 2, x)
        else:
            h.Fill(x, 0.5)
    return h


for kind in ("th1d", "th1c", "th1f", "profile", "th3i", "th2s", "poly"):
    drawn, want = run.objects(kind, "sums"), total(kind)
    ok = bool(drawn) and contents(drawn[0]) == contents(want)
    check(f"{kind}: the sum of all inputs", ok, f"{contents(drawn[0]) if drawn else None}, expected {contents(want)}")
    if drawn and kind in ("th1d", "profile"):
        same = np.allclose([drawn[0].GetBinError(i) for i in range(6)], [want.GetBinError(i) for i in range(6)]) and drawn[0].GetEntries() == want.GetEntries() and np.isclose(drawn[0].GetMean(), want.GetMean())
        check(f"{kind}: errors, entries and mean of the sum", same, f"{drawn[0].GetEntries()} {drawn[0].GetMean()}")
        check(f"{kind}: not combined, that of the first input", contents(drawn[1]) == contents(total(kind, "a")), str(contents(drawn[1])))
for kind in ("sparse", "dense"):
    drawn = run.objects(kind, "sums")
    check(f"{kind}: the sum of all inputs", bool(drawn) and contents(drawn[0]) == contents(total("th1d")), str(contents(drawn[0]) if drawn else missing(run)))
drawn, want = run.objects("efficiency", "sums"), total("efficiency")
got = [(round(g.GetPointX(i), 6), round(g.GetPointY(i), 6)) for g in drawn[:1] for i in range(g.GetN())] if drawn and drawn[0].InheritsFrom("TGraph") else None
wanted = [(b - 0.5, round(want.GetEfficiency(b), 6)) for b in range(1, 5)]
check("efficiency: passed and total counts added", got == wanted, f"{got}, expected {wanted}")
drawn = run.objects("tree", "sums")
check("tree: chained over all inputs, else the first only", [d.GetEntries() for d in drawn] == [33, 10], str([d.GetEntries() for d in drawn]))
drawn = run.objects("table", "sums")
got = [[(g.GetPointX(i), g.GetPointY(i)) for i in range(g.GetN())] for g in drawn]
check("table: the rows of all inputs one after the other (names of the columns above them or in a comment), else the first only", got == [[(1, 2), (3, 4), (5, 6.5), (7, 8)], [(1, 2), (3, 4)]], str(got))
drawn = run.objects("big", "sums")
check("small integers: the sum does not overflow", bool(drawn) and contents(drawn[0]) == [50 * c for c in contents(total("th1c"))], str(contents(drawn[0]) if drawn else None))
check("an axis range stored with the first input: the statistics are those of all bins", bool(drawn) and drawn[0].GetEntries() == 300, str(drawn[0].GetEntries() if drawn else None))
drawn = run.objects("some", "sums")
check("only the path of the first input counts in the others", bool(drawn) and drawn[0].GetBinContent(1) == 42, str(drawn[0].GetBinContent(1) if drawn else None))
notes = [line for line in run.lines("INFO") if "found" in line]
check("data in some inputs only: one line naming how many and one without it", len([n for n in notes if f"Data source some: found h in 2 of 4 inputs (not in {some[0]}, ...)." in n]) == 1, str(notes))
check("data in one input only: no line", not [n for n in notes if "only_" in n or "source all" in n], str(notes))
drawn = [d.GetBinContent(1) for d in run.objects("folders", "sums")]
check("the folders of a wildcard are inputs, in the data source or restricting it; a whole file is one", drawn == [111, 111, 1, 1, 10], str(drawn))
drawn = run.objects("graphs", "sums")
check("graphs and functions: those of the first input", len(drawn) == 2 and drawn[0].GetPointY(0) == 0.5 and drawn[1].Eval(1) == 1, str(drawn))
drawn = [d.GetEntries() for d in run.objects("setting", "sums")]
check("inputs appended to a combined data source are combined", drawn[:1] == [6], str(drawn))
check("inputs added before CombineInputs are combined", drawn[1:2] == [6], str(drawn))
check("replacing the inputs resets CombineInputs: the first of the new ones", drawn[2:3] == [2], str(drawn))
check("CombineInputs(False): the first input", drawn[3:4] == [3], str(drawn))
check("nothing is reported as wrong", not run.errors() and not [w for w in run.warnings() if "in several folders" not in w and "folders of" not in w], " | ".join((run.errors() + run.warnings())[:5]))

run = p.plot("failing")
for source, (inputs, text) in failing.items():
    want = f"Cannot combine {source}:h from all inputs: in {inputs[1]} {text} (first found in {inputs[0]})."
    check(f"{source}: an error naming the input and what differs, the plot is lost", not run.canvas(source, "failing") and [want in e for e in run.errors()].count(True) == 1, " | ".join(run.errors()[:6]))
want = f"Cannot combine table {tablesOther[1]} with {tablesOther[0]}: its columns are x, z instead of x, y."
check("tables with other columns: an error, the plot is lost", not run.canvas("other_columns", "failing") and any(want in e for e in run.errors()), " | ".join(run.errors()[:6]))

NOTE = "each name is read from the first one that holds it"
said = {group: [line for line in p.plot(group).lines("INFO") if NOTE in line] for group in ("notes_first", "notes", "notes_off", "notes_all")}
check("only the first of several inputs is read: said once, with what combines them", len(said["notes_first"]) == 1 and 'Data source first has 6 inputs' in said["notes_first"][0] and 'AddDataSource("first", ...).CombineInputs()' in said["notes_first"][0], str(said["notes_first"]))
check("every input holds its own data: not said", not said["notes"], str(said["notes"]))
check("CombineInputs(False): not said", not said["notes_off"], str(said["notes_off"]))
check("combined, with data in one input only and a graph in two: not said", not said["notes_all"], str(said["notes_all"]))
finish()

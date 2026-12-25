"""Objects handed over in memory (AddDataSource with a PyROOT object or a list of them) are drawn as the same objects read from a file:
every data kind in every variant, given directly, inside a named list (a folder of the data source: addressed by its path and found by
the search), inside a nameless list or an open file (their contents added directly) and inside a directory (a folder). They are copied
when they are added: deleting them afterwards (also by Python's garbage collection), changing them or filling the list they came in
leaves the data source as it was, and the caller's lists and files are left unchanged. The same object can be added to two data sources.
A second AddDataSource with the same name adds to the data source (an object of a name already there replaces it with a warning), with
replace only the new inputs are left; objects and files can be mixed in one data source. A nameless object is skipped with a warning; an object whose name holds slashes is stored in those folders (an object named like such a folder is not stored, with a warning)
(found by its name as a path, as objects in files).
Trees in lists, from memory or read from a file, are copied with all their entries. Two PlotManagers of one project keep the objects of
both (in UserData.root of the project once one of them saves it). The objects reach the plot program through the project (UserData.root); GeneratePlots in the defining process draws the same
(without an output directory, or with one that cannot be created, one error for every mode that writes files, before painting; a missing
one is created with the folders above it; print, which writes no files, shows the definitions; list, a mode of the plot command, is refused naming ListPlots).
A PlotManager without project keeps them only while the program runs: its file is removed at the end of the process and SaveDataSources leaves them out, with a warning.
Covers: a missing base plot reported by every GeneratePlots call of a program; lists, directories and files handed over; trees in lists copied; same-name folders merged; the replace warning also across
calls; the caller's lists and files unchanged, two PlotManagers of one project keep both in-memory sources; an object whose name has a
line break, drawn with settings ROOT gets through the interpreter (the contour levels of a 2d graph); several threads of Python adding
their first data sources.
"""

import gc
import os
import re

from srptest import DATA_KINDS, ROOT, Project, S, add_data, base_of, cases, check, data_objects, describe, drawn_diff, finish, has_variant, missing, one_bin, own, python, source_of

VARIANTS = ("normal", "negative", "nan", "empty", "single", "unsorted", "overflow")
HOLDERS = ("object", "list", "nameless_list", "directory", "file")


def named_list(name, items, cls="TList"):
    lst = own(getattr(ROOT, cls)())
    if name:
        lst.SetName(name)
    for item in items:
        lst.Add(item)
    return lst


p = Project("memory_objects")
p.inputs(VARIANTS)
todo = cases(
    {"kind": [k for k in DATA_KINDS if "formula" not in DATA_KINDS[k][2]], "holder": list(HOLDERS), "variant": list(VARIANTS)},
    valid=lambda c: has_variant(c["kind"], c["variant"]),
)
memfiles = {}


def holder_file(variant):
    """an open file for the variant (its objects only in memory, nothing written), and a directory in it"""
    if variant not in memfiles:
        memfiles[variant] = own(ROOT.TMemFile(f"m_{variant}.root", "RECREATE"))
        memfiles[variant].mkdir("dir")
    return memfiles[variant]


given = {}  # (holder, variant): objects to hand over once all of the holder are collected
for i, case in enumerate(todo):
    given.setdefault((case["holder"], case["variant"]), set()).add(case["kind"])
for (holder, variant), kinds in given.items():
    objects = {kind: obj for kind, obj in data_objects(variant).items() if kind in kinds}
    source = f"{holder}_{variant}"
    if holder == "object":
        p.pm.AddDataSource(source, list(objects.values()))
    elif holder in ("list", "nameless_list"):
        p.pm.AddDataSource(source, named_list("folder" if holder == "list" else None, list(objects.values())))
    else:
        f = holder_file(variant)
        target = f.GetDirectory("dir") if holder == "directory" else f
        for obj in objects.values():
            # a directory holds an object by its name: functions and graphs are added by hand, histograms move there themselves
            target.Append(obj) if not obj.InheritsFrom("TH1") else obj.SetDirectory(target)
for holder, variant in given:
    if holder in ("directory", "file"):
        f = holder_file(variant)
        p.pm.AddDataSource(f"{holder}_{variant}", f.GetDirectory("dir") if holder == "directory" else f)
for i, case in enumerate(todo):
    kind, holder, variant = case["kind"], case["holder"], case["variant"]
    paths = {"object": [kind], "list": [f"folder/{kind}", kind], "nameless_list": [kind], "directory": [f"dir/{kind}", kind], "file": [kind]}[holder]
    for j, name in enumerate(paths):
        plot = S.Plot(f"c{i}_{j}", "kinds", base_of(kind))
        data = plot[1].AddData(name, f"{holder}_{variant}")
        if "projected" in DATA_KINDS[kind][2]:
            data.Project([0] if DATA_KINDS[kind][0] == 1 else [0, 1])
        p.pm.AddPlot(plot)
for variant in VARIANTS:
    for kind in data_objects(variant):
        if "formula" in DATA_KINDS[kind][2]:
            continue
        plot = S.Plot(f"ref_{kind}_{variant}", "kinds", base_of(kind))
        add_data(plot[1], kind, source_of(variant), variant)
        p.pm.AddPlot(plot)

# lifetimes: what is drawn is the object as it was when it was added
lifetimes = {}  # what: (data name, data source, content of the first bin; None: reported missing)
deleted = ROOT.TH1D("deleted", "", 4, 0.0, 4.0)  # owned by Python
deleted.SetBinContent(1, 11)
p.pm.AddDataSource("deleted", deleted)
del deleted
gc.collect()
lifetimes["deleted by Python after adding it"] = ("deleted", "deleted", 11)
changed = one_bin("changed", 12)
p.pm.AddDataSource("changed", changed)
changed.SetBinContent(1, 99)
lifetimes["changed after adding it"] = ("changed", "changed", 12)
grown = named_list("grown", [one_bin("first", 13)])
p.pm.AddDataSource("grown", grown)
grown.Add(one_bin("late", 14))
lifetimes["its list filled after adding it: the item added before"] = ("grown/first", "grown", 13)
lifetimes["its list filled after adding it: the item added later is not there"] = ("grown/late", "grown", None)
twice = one_bin("twice", 15)
p.pm.AddDataSource("two_a", twice)
p.pm.AddDataSource("two_b", twice)
lifetimes["one object in two data sources: the first"] = ("twice", "two_a", 15)
lifetimes["one object in two data sources: the second"] = ("twice", "two_b", 15)
p.pm.AddDataSource("appended", one_bin("one", 16))
p.pm.AddDataSource("appended", [one_bin("two", 17), one_bin("one", 18)])
lifetimes["a second call adds to the data source"] = ("two", "appended", 17)
lifetimes["a second call: an object of the same name replaces the first"] = ("one", "appended", 18)
p.pm.AddDataSource("replaced", [one_bin("old", 19), one_bin("both", 20)])
p.pm.AddDataSource("replaced", one_bin("both", 21), True)
lifetimes["replace: the new object"] = ("both", "replaced", 21)
lifetimes["replace: the earlier objects are gone"] = ("old", "replaced", None)
p.pm.AddDataSource("merged", [named_list("out", [one_bin("h1", 22), one_bin("h", 23)]), named_list("out", [one_bin("h2", 24), one_bin("h", 25)])])
lifetimes["lists of the same name merged: the first"] = ("out/h1", "merged", 22)
lifetimes["lists of the same name merged: the second"] = ("out/h2", "merged", 24)
lifetimes["lists of the same name merged: the same name replaced"] = ("out/h", "merged", 25)
p.pm.AddDataSource("lists", [named_list("la", [one_bin("h", 26)]), named_list("lb", [one_bin("h", 27)])])
lifetimes["two lists, the same name in each: the first by path"] = ("la/h", "lists", 26)
lifetimes["two lists, the same name in each: the second by path"] = ("lb/h", "lists", 27)
lifetimes["two lists, the same name in each: the search finds the first"] = ("h", "lists", 26)
p.pm.AddDataSource("nameless", [named_list(None, [one_bin("k1", 28)]), named_list(None, [one_bin("k2", 29)], "TObjArray")])
lifetimes["two nameless lists: the first"] = ("k1", "nameless", 28)
lifetimes["two nameless lists: the second"] = ("k2", "nameless", 29)
nested = named_list("outer", [one_bin("ho", 30), named_list("inner", [one_bin("hi", 31)], "THashList")])
p.pm.AddDataSource("nested", nested)
lifetimes["a list in a list: by path"] = ("outer/inner/hi", "nested", 31)
lifetimes["a list in a list: by the search"] = ("hi", "nested", 31)
withFile = p.path("mixed.root")
f = ROOT.TFile(withFile, "RECREATE")
one_bin("onfile", 32, owned=False).Write()
one_bin("mixed", 33, owned=False).Write()
f.Close()
p.pm.AddDataSource("mixed", one_bin("mixed", 34))
p.pm.AddDataSource("mixed", withFile)
lifetimes["objects and a file in one data source: the file's object"] = ("onfile", "mixed", 32)
lifetimes["objects and a file in one data source: the first input wins"] = ("mixed", "mixed", 34)

# the caller's lists and files stay as they were
callerFile = own(ROOT.TFile(p.path("caller.root"), "RECREATE"))
one_bin("ondisk", 35, owned=False).Write()
callerSub = callerFile.mkdir("sub")
callerSub.cd()
one_bin("insub", 36, owned=False).Write()
callerFile.cd()
inMemory = one_bin("inmemory", 37)
inMemory.SetDirectory(callerFile)  # newer than anything written: only in memory
ROOT.gROOT.cd()
keysBefore = sorted(k.GetName() for k in callerFile.GetListOfKeys())
memoryBefore = sorted(o.GetName() for o in callerFile.GetList())
p.pm.AddDataSource("callerfile", callerFile)
p.pm.AddDataSource("callerdir", callerSub)
lifetimes["an open file: written objects"] = ("ondisk", "callerfile", 35)
lifetimes["an open file: objects only in memory"] = ("inmemory", "callerfile", 37)
lifetimes["an open file: its directories as folders"] = ("sub/insub", "callerfile", 36)
lifetimes["a directory of a file: a folder"] = ("sub/insub", "callerdir", 36)
check("the caller's file keeps its keys and objects", sorted(k.GetName() for k in callerFile.GetListOfKeys()) == keysBefore and sorted(o.GetName() for o in callerFile.GetList()) == memoryBefore and callerFile.IsOpen(), "changed")
check("the caller's lists keep their items", nested.GetSize() == 2 and nested.At(1).GetSize() == 1, f"sizes {nested.GetSize()}")
callerFile.Close()

# trees in lists: copied with all their entries (10 each, x from 0.5 to 9.5)
ROOT.gInterpreter.Declare(r"""
TTree* srptest_file_tree(const char* path, const char* name) {
  auto* f = new TFile(path, "RECREATE");
  auto* t = new TTree(name, name);
  double x;
  t->Branch("x", &x, "x/D");
  for (int i = 0; i < 10; ++i) { x = i + 0.5; t->Fill(); }
  t->Write();
  delete f;
  return TFile::Open(path)->Get<TTree>(name);
}
TTree* srptest_memory_tree(const char* name) {
  auto* t = new TTree(name, name);
  t->SetDirectory(nullptr);
  double x;
  t->Branch("x", &x, "x/D");
  for (int i = 0; i < 10; ++i) { x = i + 0.5; t->Fill(); }
  return t;
}
""")
trees = {
    "a tree in memory": ("mt", "trees", lambda: own(ROOT.srptest_memory_tree("mt"))),
    "a tree read from a file": ("ft", "trees", lambda: own(ROOT.srptest_file_tree(p.path("ft.root"), "ft"))),
    "a tree read from a file, in a list": ("lst/lt", "trees", lambda: named_list("lst", [own(ROOT.srptest_file_tree(p.path("lt.root"), "lt"))])),
    "a tree read from a file, in a nameless list": ("nt", "trees", lambda: named_list(None, [own(ROOT.srptest_file_tree(p.path("nt.root"), "nt"))])),
    "a tree in memory, in a list": ("lst2/mt2", "trees", lambda: named_list("lst2", [own(ROOT.srptest_memory_tree("mt2"))])),
}
for what, (name, source, make) in trees.items():
    p.pm.AddDataSource(source, make())
    plot = S.Plot(f"tree_{name.replace('/', '_')}", "trees", "1d")
    plot[1].AddData(name, source).Project1D(("x", 10, [0.0, 10.0]))
    p.pm.AddPlot(plot)

for j, (what, (name, source, _)) in enumerate(lifetimes.items()):
    plot = S.Plot(f"l{j}", "lifetimes", "1d")
    plot[1].AddData(name, source)
    p.pm.AddPlot(plot)

run = p.plot()
for i, case in enumerate(todo):
    kind, holder, variant = case["kind"], case["holder"], case["variant"]
    ref = run.objects(f"ref_{kind}_{variant}", "kinds")
    for j, how in enumerate({"list": ("path", "search"), "directory": ("path", "search")}.get(holder, ("search",))):
        found = run.objects(f"c{i}_{j}", "kinds")
        if variant == "empty" and DATA_KINDS[kind][1].startswith(("TGraph", "TEfficiency")) and not ref:
            check(f"not drawn as from a file: {describe(case)} {how}", not found, "drawn")  # an empty graph is not drawn at all
            continue
        check(f"drawn as from a file: {describe(case)} {how}", not drawn_diff(ref, found), drawn_diff(ref, found))
reported = missing(run)
for j, (what, (name, source, content)) in enumerate(lifetimes.items()):
    drawn = run.objects(f"l{j}", "lifetimes")
    if content is None:
        check(f"{what}: reported missing", not drawn and f"{source}:{name}" in reported, f"drawn {len(drawn)}")
    else:
        got = drawn[0].GetBinContent(1) if drawn else None
        check(what, got == content, f"{got}, expected {content}")
for what, (name, _, _) in trees.items():
    drawn = run.objects(f"tree_{name.replace('/', '_')}", "trees")
    entries = drawn[0].GetEntries() if drawn else None
    check(f"{what}: all entries", entries == 10, f"{entries} entries")
expectedErrors = ("cannot be created", "could not be created")
errors = [line for line in run.errors() if not any(e in line for e in expectedErrors)]
check("no errors but the missing data", not errors, " | ".join(errors[:5]))

# messages while defining, a second PlotManager of the project and GeneratePlots in the defining process: in a process of their own
out = python(f"""
import ROOT
ROOT.TH1.AddDirectory(False)
import SciRooPlot as S
def hist(name, content):
    h = ROOT.TH1D(name, "", 4, 0.0, 4.0)
    h.SetBinContent(1, content)
    ROOT.SetOwnership(h, False)
    return h
pm = S.PlotManager("defining")
pm.AddDataSource("nameless", [hist("", 1), hist("named", 2)])
pm.AddDataSource("twice", hist("h", 3))
pm.AddDataSource("twice", hist("h", 4))
lst = ROOT.TList(); lst.SetName("l"); lst.Add(hist("x", 5))
ROOT.SetOwnership(lst, False)
pm.AddDataSource("lists", [lst, lst])
clash = ROOT.TList(); clash.SetName("clash"); clash.Add(hist("x", 7))
inner = ROOT.TList(); inner.SetName("x"); inner.Add(hist("y", 8)); clash.Add(inner)
ROOT.SetOwnership(clash, False)
ROOT.SetOwnership(inner, False)
pm.AddDataSource("clashing", clash)
pm.AddDataSource("slashed", [hist("pt/central", 9), hist("pt", 10)])  # then an object named like the folder
second = S.PlotManager("defining")
second.AddDataSource("other", hist("o", 6))
pm.AddBasePlot(S.PlotManager.MakeBasePlot("1d"))
for name, data, source in (("a", "named", "nameless"), ("b", "h", "twice"), ("c", "pt/central", "slashed")):
    plot = S.Plot(name, "g", "1d")
    plot[1].AddData(data, source)
    pm.AddPlot(plot)
print("PRINTED", pm.GeneratePlots("print"))  # no output directory needed
pm.GeneratePlots("root+")  # no output directory yet: said once for all plots
open({p.path("no_folder")!r}, "w").close()
pm.SetOutputDirectory({p.path("no_folder", "out")!r})
pm.GeneratePlots("png")  # a file in place of a folder above the output directory: said once, before painting
pm.SetOutputDirectory({p.path("new_folder", "deep", "out")!r})
pm.GeneratePlots("png", "a")  # the folders above the output directory missing: created
print("LIST", pm.GeneratePlots("list"))  # a mode of the plot command
pm.SetOutputDirectory({p.path("defining")!r})
pm.GeneratePlots("root+")
f = ROOT.TFile.Open({p.path("defining", "g.root")!r})
for name in ("a", "b", "c"):
    key = next((k for k in f.Get("g").GetListOfKeys() if k.GetName().split(":")[0] == name), None)
    pad = key.ReadObj().GetPrimitive("Pad_1") if key else None
    data = [o for o in pad.GetListOfPrimitives() if o.GetName().startswith("1:")] if pad else []
    print("DRAWN", name, data[0].GetBinContent(1) if data else None)
second.SaveProject()
""")
drawnHere = dict(re.findall(r"^DRAWN (\w) (\S+)$", out.stdout, re.M))
check("a nameless object is skipped with a warning", "Cannot add nameless object of type TH1D to data source nameless" in out.text, out.tail())
check("an object beside a nameless one is added", drawnHere.get("a") == "2.0", out.tail())
check("an object whose name is a path (pt/central) is found by it", drawnHere.get("c") == "9.0", out.tail())
check("an object named like a folder of slashed names (pt beside pt/central): not stored, with a warning, the folder kept", "Data source slashed: pt cannot be stored, a folder of that name is stored there already" in out.text and "receives a second object named pt" not in out.text, out.tail())
check("a second object of the same name replaces the first, with a warning", drawnHere.get("b") == "4.0" and "Data source twice receives a second object named h" in out.text, out.tail())
check("GeneratePlots without an output directory: one error for all plots, naming SetOutputDirectory", out.text.count("No output directory was specified") == 1 and "SetOutputDirectory" in out.text, out.tail())
check("GeneratePlots with an output directory that cannot be created: one error for all plots, before painting", out.text.count("Could not create output directory") == 1 and "could not be created" not in out.text, out.tail())
check("GeneratePlots with the folders above the output directory missing: they are created", os.path.exists(p.path("new_folder", "deep", "out", "g", "a.png")), out.tail())
check("GeneratePlots list in a program: refused, naming ListPlots", "LIST False" in out.stdout and "Mode 'list' exists only for the plot command: in a program, ListPlots() lists the plots" in out.text, out.tail())
check("GeneratePlots print without an output directory shows the definitions", "PRINTED True" in out.stdout and "Settings of plot" in out.text, out.tail())
check("a sub-list named like an object beside it: one warning in SciRooPlot's words, no ROOT error", "the list clash/x cannot be stored beside the object of the same name" in out.text and "mkdir" not in out.text and "Could not create folder" not in out.text, out.tail())
check("the replace warning names the path in the data source", "Data source lists receives a second object named l/x" in out.text, out.tail())
userData = os.path.join(os.environ["SCIROOPLOT_CONFIG_PATH"], "defining", "UserData.root")
stored = ROOT.TFile.Open(userData) if os.path.exists(userData) else None
check("two PlotManagers of one project: the objects of both are kept in the project", bool(stored and stored.Get("nameless/named") and stored.Get("other/o")), userData)
# a name with a line break: the commands that reach the object by its name at paint time still compile
out = python(f"""
import ROOT
import SciRooPlot as S
ROOT.gROOT.SetBatch(True)
g = ROOT.TGraph2D()
g.SetName("a\\nb")
for i, (x, y, z) in enumerate([(0, 0, 1), (1, 0, 2), (0, 1, 3), (1, 1, 4), (0.5, 0.5, 5)]):
    g.SetPoint(i, x, y, z)
pm = S.PlotManager("")
pm.AddBasePlot(S.PlotManager.MakeBasePlot("2d"))
pm.AddDataSource("s", g)
plot = S.Plot("a", "g", "2d")
plot[1].AddData("a\\nb", "s").SetDrawOption(S.colz).SetContours(5)
pm.AddPlot(plot)
pm.SetOutputDirectory({p.path("line_break")!r})
pm.GeneratePlots("png")
""")
check("an object whose name has a line break: drawn with its contour levels, no interpreter error", out.rc == 0 and "error:" not in out.text and "Created plot" in out.text, out.text[-500:])
# a plot on a base plot the program does not add: reported by every GeneratePlots call of the program
out = python(f"""
import SciRooPlot as S
pm = S.PlotManager("")
pm.SetOutputDirectory({p.path("no_base")!r})
plot = S.Plot("p", "g", "nosuch")
plot[1].AddFunction("x")
pm.AddPlot(plot)
for call in range(3):
    print("CALL", call, pm.GeneratePlots("png"))
""")
check("a missing base plot is reported by every GeneratePlots call of a program", out.text.count("Could not find base plot nosuch") == 3 and out.stdout.count("CALL") == 3, out.tail())
out = python(
    f"""
import SciRooPlot as S
pm = S.PlotManager("")
pm.SetOutputDirectory({p.path("no_base")!r})
plot = S.Plot("p", "g", "1d_wide")
plot[1].AddFunction("x")
pm.AddPlot(plot)
pm.GeneratePlots("png")
"""
)
check("a missing base plot SciRooPlot can make: a call valid in Python and C++", 'pm.AddBasePlot(pm.MakeBasePlot("1d_wide"))' in out.text and callable(S.PlotManager("").MakeBasePlot), out.tail())
# a manager without project keeps the objects in a file of its own, gone with it: they are not saved with its data sources (said), and the
# file is removed when the process ends, also where Python does not destroy the manager (kept by a module)
out = python(f"""
import os
import ROOT
import SciRooPlot as S
ROOT.gROOT.SetBatch(True)
h = ROOT.TH1D("h", "", 2, 0.0, 2.0)
pm = S.PlotManager("")
pm.AddDataSource("mem", h)
pm.AddDataSource("mem", "/somewhere/file.root")
pm.AddDataSource("files", "/somewhere/other.root")
pm.SaveDataSources({p.path("sources.info")!r})
print("STORED", " ".join(open({p.path("sources.info")!r}).read().split()))
print("FILES", os.getpid(), len([f for f in os.listdir(os.environ["SCIROOPLOT_CONFIG_PATH"]) if f"_{{os.getpid()}}_" in f]))
ROOT.kept = pm
""")
stored = next((line for line in out.stdout.splitlines() if line.startswith("STORED")), "")
warned = [line for line in out.text.splitlines() if "The objects given in memory for data source" in line]
check(
    "a manager without project: its objects in memory are not saved with the data sources, said once for the data source",
    len(warned) == 1 and "data source mem are not saved" in warned[0] and "UserData" not in stored and "/somewhere/file.root" in stored and "/somewhere/other.root" in stored,
    out.text[-500:],
)
files = re.search(r"^FILES (\d+) (\d+)$", out.stdout, re.M)
left = [f for f in os.listdir(os.environ["SCIROOPLOT_CONFIG_PATH"]) if files and f"_{files.group(1)}_" in f]
check("a manager without project that Python does not destroy: its file is removed when the process ends", bool(files) and files.group(2) == "1" and not left, f"{left} {out.tail()}")
# threads of Python adding their first data sources at the same time: the process ends (a lock held while importing ROOT blocked it forever)
out = python("""
import faulthandler, sys, threading
from SciRooPlot import PlotManager
faulthandler.dump_traceback_later(60, exit=True)  # ends a process whose threads block each other
sys.setswitchinterval(1e-6)
start = threading.Barrier(8)
managers = [PlotManager() for _ in range(8)]
def add(pm):
    start.wait()
    for i in range(20):
        pm.AddDataSource(f"src{i}", "/somewhere/file.root")
threads = [threading.Thread(target=add, args=(pm,)) for pm in managers]
for thread in threads: thread.start()
for thread in threads: thread.join()
print("ADDED")
""")
check("threads of Python add their data sources at the same time", "ADDED" in out.stdout, out.tail())
finish()

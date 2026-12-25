"""Every route to the same histogram gives the one plain ROOT gives: one sample of weighted events (x, y, z, with entries below and above
every axis) is stored as TH3D, THnD, THnSparseD, as the TH2D (x, y) and TProfile2D (mean of z) ROOT makes of it, and as a tree; each is
projected onto x, y, (x, y) and (y, x), or profiled (the averaged axis named, or the only one left), with the same selection of the other axes (none, bin numbers (isUserCoord false), bin numbers including
under- and overflow, ranges on bin edges, inside bins and reaching beyond the axis in axis units), as a projection of the stored histogram or as a tree request
with a filter, and must give the contents and errors of the histogram filled directly with the selected events. A selection by bin
numbers (0, -1: ROOT's whole axis, flows included) and in axis units (the bins the range reaches into) selects the same events in
every route (an open end, 5, -1: from bin 5 on, overflow included; bins reversed or beyond the axis select nothing: an error): a range in axis units reaching beyond the axis ends with its first or last bin, the flows are selected by bin numbers only; a THn (also sparse) and a tree are projected onto all three axes as well (a TH3D, in the order given). A profile of a histogram averages the centres of the bins of the profiled axis (a tree the values), its under- and overflow
only when a selection names them by number: ROOT's ProfileX leaves them out for 0, -1, where ProjectionX counts them. Entries are not compared: ROOT counts them differently per class (a THn all fills, a TH3 projection the effective entries).
Covers: projected axes named by the axis titles of the input, the projections (ProjectX by bins and in user coordinates, a single bin, the last bin, ProfileX,
THnSparse with a range), profiles of a THn and THnSparse and of a TH3 onto one axis, the axis titles of projections and profiles of TProfile2D and TProfile3D, and the errors for a profile whose averaged axis is not clear, a dimension the input does not have and a type without projections (the reason, said once).
"""

import math

import numpy as np
from srptest import ROOT, Project, S, cases, check, describe, finish, first_five, hist_diff, match_messages

NBINS, LOW, HIGH = 9, 1.0, 10.0  # every axis
rng = np.random.default_rng(11)
N = 6000
EVENTS = {axis: rng.uniform(LOW - 2, HIGH + 2, N) for axis in "xyz"}  # beyond both ends: under- and overflow on every axis
EVENTS["w"] = rng.uniform(0.5, 1.5, N)
AXES = "xyz"

# selections of the axes not kept, (axis, start, end, in axis units): the bins of each are given by bins() below
SELECTIONS = {
    "none": [],
    "bins": [(1, 3, 5, False)],
    "single_bin": [(1, 4, 4, False)],
    "last_bin": [(1, NBINS, NBINS, False)],
    "with_flows": [(1, 0, NBINS + 1, False)],
    "whole_axis": [(1, 0, -1, False)],
    "whole_and_values": [(1, 0, -1, False), (2, 2.0, 8.0, True)],  # 0, -1 is the whole axis also beside a range of axis values
    "open_end": [(1, 5, -1, False)],  # ROOT's way to say from bin 5 on, with the overflow
    "below_zero": [(1, -3, 4, False)],  # from the underflow
    "edges": [(1, 3.0, 6.0, True), (2, 2.0, 8.0, True)],
    "inside": [(1, 2.5, 6.5, True), (2, 4.2, 4.3, True)],
    "edges_y": [(1, 3.0, 6.0, True)],  # y alone: what a 2d histogram can select
    "inside_y": [(1, 2.5, 6.5, True)],
    "beyond": [(1, -100.0, 4.0, True), (2, 6.5, 1000.0, True)],  # reaching beyond the axis: its first and last bin, not the flows
    "beyond_y": [(1, -100.0, 4.0, True)],
    "from_value": [(1, 5.0, math.inf, True)],  # one side left open: as a range reaching beyond the axis
    "up_to_value": [(1, -math.inf, 4.0, True)],
    "all_values": [(1, -math.inf, math.inf, True)],  # every bin without the flows
}
TARGETS = {"x": [0], "y": [1], "xy": [0, 1], "yx": [1, 0], "xyz": [0, 1, 2], "zxy": [2, 0, 1], "profile_x": [0], "profile_xy": [0, 1]}  # profiles: the mean of the next axis (named for x, the only one left for xy)
INPUTS = ("TH3D", "THnD", "THnSparseD", "TH2D", "tree")


def bins(sel):
    """the bins (0 underflow to NBINS + 1 overflow) a selection keeps on its axis"""
    _, start, end, user = sel
    if not user:
        return range(max(start, 0), (NBINS + 1 if end < 0 else end) + 1)
    width = (HIGH - LOW) / NBINS
    return [b for b in range(1, NBINS + 1) if LOW + (b - 1) * width < end and LOW + b * width > start] or [round((start - LOW) / width) + 1]


def cuts_bins(sel):
    """whether an end of a range of axis values lies within a bin of the axis"""
    width = (HIGH - LOW) / NBINS
    return any(LOW < end < HIGH and (end - LOW) % width for end in sel[1:3])


def bin_of(values):
    return np.clip(np.floor((values - LOW) / (HIGH - LOW) * NBINS).astype(int) + 1, 0, NBINS + 1)


def reference(target, selection, binned):
    """the histogram filled directly with the events the selection keeps (an axis without selection: all of its bins, flows included);
    a profile of the mean of the next axis, at the centres of its bins for a histogram (binned), the values themselves for a tree"""
    keep = np.ones(N, dtype=bool)
    for sel in SELECTIONS[selection]:
        keep &= np.isin(bin_of(EVENTS[AXES[sel[0]]]), list(bins(sel)))
    dims = TARGETS[target]
    profile = target.startswith("profile")
    if len(dims) == 1:
        h = ROOT.TProfile("ref", "", NBINS, LOW, HIGH) if profile else ROOT.TH1D("ref", "", NBINS, LOW, HIGH)
    elif len(dims) == 3:
        h = ROOT.TH3D("ref", "", NBINS, LOW, HIGH, NBINS, LOW, HIGH, NBINS, LOW, HIGH)
    else:
        h = ROOT.TProfile2D("ref", "", NBINS, LOW, HIGH, NBINS, LOW, HIGH) if profile else ROOT.TH2D("ref", "", NBINS, LOW, HIGH, NBINS, LOW, HIGH)
    h.Sumw2()
    width = (HIGH - LOW) / NBINS
    named = [sel for sel in SELECTIONS[selection] if sel[0] == len(dims) and not sel[3] and (sel[1], sel[2]) != (0, -1)]
    profiled = set(bins(named[0])) if named else set(range(1, NBINS + 1))
    if named and named[0][2] < 0:
        profiled.discard(NBINS + 1)  # an open end does not name it
    for i in np.nonzero(keep)[0]:
        coords = [EVENTS[AXES[d]][i] for d in dims]
        if profile:
            value = EVENTS[AXES[len(dims)]][i]
            if binned:  # the centre of its bin; its flows only when the selection names them by number (ROOT's ProfileX)
                b = bin_of(np.array([value]))[0]
                if b not in profiled:
                    continue
                value = LOW + (b - 0.5) * width
            coords.append(value)
        h.Fill(*coords, EVENTS["w"][i])
    h.ClearUnderflowAndOverflow()  # not drawn
    return h


def possible(c):
    """routes that can express the case: a TH2D has no z (its selections and targets only use x and y), a tree selects with a filter;
    a profile is of the next axis"""
    sels, target = SELECTIONS[c["selection"]], c["target"]
    if c["input"] == "TH2D":
        return all(s[0] < 2 for s in sels) and target in ("x", "profile_x")
    if len(TARGETS[target]) == 3 and c["input"] == "TH3D":  # it is the histogram already
        return False
    return all(s[0] not in TARGETS[target] for s in sels)


p = Project("routes")
f = ROOT.TFile(p.path("in.root"), "RECREATE")
h3 = ROOT.TH3D("TH3D", ";x;y;z", NBINS, LOW, HIGH, NBINS, LOW, HIGH, NBINS, LOW, HIGH)
axes = np.array([NBINS] * 3, dtype=np.int32)
lows, highs = np.array([LOW] * 3), np.array([HIGH] * 3)
hn = ROOT.THnD("THnD", "", 3, axes, lows, highs)
hs = ROOT.THnSparseD("THnSparseD", "", 3, axes, lows, highs, 16384)
for h in (h3, hn, hs):
    h.Sumw2()
for h in (hn, hs):
    for d, title in enumerate(AXES):
        h.GetAxis(d).SetTitle(title)
for i in range(N):
    point = np.array([EVENTS[a][i] for a in AXES])
    h3.Fill(*point, EVENTS["w"][i])
    hn.Fill(point, EVENTS["w"][i])
    hs.Fill(point, EVENTS["w"][i])
h2 = h3.Project3D("yx")  # all z, flows included (TH3 projections include the flows of the axes integrated out)
h2.SetName("TH2D")
hp = h3.Project3DProfile("yx")
hp.SetName("TProfile2D")
hn2 = ROOT.THnD("THn2D", "", 2, axes[:2], lows[:2], highs[:2])
hp3 = ROOT.TProfile3D("TProfile3D", ";x;y;z", NBINS, LOW, HIGH, NBINS, LOW, HIGH, NBINS, LOW, HIGH)
for i in range(N):
    hp3.Fill(EVENTS["x"][i], EVENTS["y"][i], EVENTS["z"][i], EVENTS["w"][i])
counts = ROOT.TH2D("counts", "", 2, 0.0, 2.0, 12, -0.5, 11.5)  # bins around whole numbers, and four of them in a bin
counts4 = ROOT.TH2D("counts4", "", 2, 0.0, 2.0, 3, -0.5, 11.5)
for h in (counts, counts4):
    for number in range(12):
        h.Fill(0.5, number, number + 1)
graph = ROOT.TGraph(2)  # a type without projections
graph.SetName("TGraph")
for obj in (h3, hn, hs, h2, hp, hn2, hp3, counts, counts4, graph):
    f.WriteObject(obj, obj.GetName())
f.Close()
ROOT.RDF.FromNumpy({k: np.ascontiguousarray(v) for k, v in EVENTS.items()}).Snapshot("tree", p.path("tree.root"))
p.pm.AddDataSource("hists", p.path("in.root"))
p.pm.AddDataSource("trees", p.path("tree.root"))

todo = cases(
    {"input": list(INPUTS), "target": list(TARGETS), "selection": list(SELECTIONS)},
    valid=possible,
    always=lambda c: True,  # all of it is fast
    named=[
        {"input": "TH2D", "target": "x", "selection": "single_bin", "why": "a single bin"},
        {"input": "TH2D", "target": "x", "selection": "last_bin", "why": "the last bin, by its number"},
        {"input": "TH2D", "target": "x", "selection": "inside_y", "why": "a 2d histogram projected over a range of axis values"},
        {"input": "THnSparseD", "target": "x", "selection": "edges", "why": "a THnSparse with a range"},
        {"input": "TH2D", "target": "x", "selection": "beyond_y", "why": "a range of axis values reaching beyond the axis adds no underflow"},
        {"input": "TH3D", "target": "x", "selection": "beyond", "why": "ranges of axis values beyond both ends of the axes add no flows"},
        {"input": "THnD", "target": "profile_x", "selection": "with_flows", "why": "a THn profile with the flows of the averaged axis"},
        {"input": "THnD", "target": "zxy", "selection": "none", "why": "a THn onto three axes in another order"},
    ],
)


def tree_filter(selection):
    """the filter selecting the events of the bins of a selection (an edge bin open to the flow side)"""
    width = (HIGH - LOW) / NBINS
    terms = []
    for sel in SELECTIONS[selection]:
        chosen = list(bins(sel))
        var = AXES[sel[0]]
        lo, hi = min(chosen), max(chosen)
        if lo > 0:
            terms.append(f"{var} >= {LOW + (lo - 1) * width!r}")
        if hi <= NBINS:
            terms.append(f"{var} < {LOW + hi * width!r}")
    return " && ".join(terms)


for i, case in enumerate(todo):
    dims = TARGETS[case["target"]]
    plot = S.Plot(f"r{i}", "routes", "1d" if len(dims) == 1 else "2d")
    if case["input"] == "tree":
        data = plot[1].AddData("tree", "trees")
        filter_ = tree_filter(case["selection"])
        if filter_:
            data.Filter(filter_)
        dimsSpec = [(AXES[d], NBINS, [LOW, HIGH]) for d in dims]
        if case["target"].startswith("profile"):
            data.Profile(dimsSpec, AXES[len(dims)], "w")
        elif len(dims) == 1:
            data.Project1D(dimsSpec[0], "w")
        elif len(dims) == 3:
            data.Project(dimsSpec, "w")
        else:
            data.Project2D(dimsSpec[0], dimsSpec[1], "w")
    else:
        data = plot[1].AddData(case["input"], "hists")
        ranges = [(s[0], s[1], s[2]) for s in SELECTIONS[case["selection"]]]
        users = {s[3] for s in SELECTIONS[case["selection"]]} if case["selection"] != "whole_and_values" else set()
        user = users.pop() if users else None
        if user and i % 2:
            user = None  # axis values need no argument
        profile = case["target"].startswith("profile")
        if case["input"] == "TH2D":
            select = data.ProfileX if profile else data.ProjectX
            if ranges:
                select(ranges[0][1], ranges[0][2], user)
            else:
                select()
        else:
            select = data.Profile if profile else data.Project
            args = [len(dims), dims] if profile and len(dims) == 1 else [dims]  # one axis kept: two are left, the averaged one is named
            select(*args, ranges, user) if user is not None else select(*args, ranges)
    if len(dims) < 3:
        data.SetDrawOption("hist" if len(dims) == 1 else "colz")
    p.pm.AddPlot(plot)
# a profile whose averaged axis is not clear: two axes left (THn) or none, a named axis that is kept or missing, a profile input
UNCLEAR = [
    ("THnD", lambda d: d.Profile([0]), "Cannot profile THnD:hists: 2 axes besides the kept ones are left, name the one to average with Profile(averagedAxis, dims)"),
    ("THn2D", lambda d: d.Profile([0, 1]), "Cannot profile THn2D:hists along all of its axes: none is left to average"),
    ("THnD", lambda d: d.Profile(3, [0]), "Cannot average axis 3 of THnD:hists: it only has 3 dimensions"),
    ("TH3D", lambda d: d.Profile([0]), "Cannot profile 3d histogram TH3D:hists onto one axis without the axis to average: name it with Profile(averagedAxis, dims), or give two axes (the mean of the third)"),
    ("TProfile2D", lambda d: d.Profile(1, [0]), "Cannot average axis 1 of TProfile2D:hists: it is a profile already, Profile(dims) gives the mean of its values"),
    ("TH3D", lambda d: d.Project([0, 1, 2]), "Cannot project TH3D:hists onto three axes: it is a 3d histogram (draw it without Project)"),
    ("THnD", lambda d: d.Profile([0, 1, 2]), "Cannot profile THnD:hists onto 3 axes: a profile keeps one or two axes"),
    ("THnD", lambda d: d.Project([3]), "Cannot project THnD:hists onto dimension 3: it only has 3 dimensions"),
    ("TGraph", lambda d: d.Project([0]), "Cannot do projections for type TGraph (TGraph:hists)"),
    ("TH2D", lambda d: d.ProjectX(5, 3, False), "The projection range [5, 3] of TH2D:hists selects no bins of an axis with 9 bins from 1 to 10"),
    ("THnSparseD", lambda d: d.Project([0], [(1, 20, 30)], False), "The projection range [20, 30] of THnSparseD:hists selects no bins of an axis with 9 bins from 1 to 10"),
    ("TH3D", lambda d: d.Project([0], [(1, 12, -1)], False), "The projection range [12, -1] of TH3D:hists selects no bins of an axis with 9 bins from 1 to 10"),
    ("TH2D", lambda d: d.ProjectX(20, 30), "The projection range [20, 30] of TH2D:hists selects no bins of an axis with 9 bins from 1 to 10 (these are axis values; for bin numbers give false as the last argument)"),
    ("TH2D", lambda d: d.ProfileX(4, 0, False), "The projection range [4, 0] of TH2D:hists selects no bins of an axis with 9 bins from 1 to 10"),
]
for i, (name, select, _) in enumerate(UNCLEAR):
    plot = S.Plot(f"u{i}", "routes", "2d" if "TH3D" in name else "1d")
    select(plot[1].AddData(name, "hists"))
    p.pm.AddPlot(plot)
# the axis titles of projections and profiles of profiles (ROOT's TProfile2D::ProfileX and TProfile3D::Project3DProfile drop them): (input, selection, axes kept)
TITLED = [
    ("TProfile2D", lambda d: d.Profile([0]), "x"),
    ("TProfile2D", lambda d: d.Project([1]), "y"),
    ("TProfile3D", lambda d: d.Project([0, 1]), "xy"),
    ("TProfile3D", lambda d: d.Project([2]), "z"),
    ("TProfile3D", lambda d: d.Profile([1, 2]), "yz"),
]
for i, (name, select, _) in enumerate(TITLED):
    plot = S.Plot(f"t{i}", "routes", "1d" if len(TITLED[i][2]) == 1 else "2d")
    select(plot[1].AddData(name, "hists"))
    p.pm.AddPlot(plot)
# ranges of whole numbers: (input, first, last number), the sum of the numbers taken, whether numbers not asked for are among them
NUMBERS = [(("counts", 3, 5), 15, False), (("counts", 0, 2), 6, False), (("counts", 3.2, 5), 15, True), (("counts4", 4, 7), 26, False), (("counts4", 5, 7), 26, True), (("counts4", 4, 9), 68, True)]
for i, ((name, first, last), _, _) in enumerate(NUMBERS):
    plot = S.Plot(f"n{i}", "routes", "1d")
    plot[1].AddData(name, "hists").ProjectX(first, last)
    p.pm.AddPlot(plot)
run = p.plot("routes")

expectedErrors = []
for i, case in enumerate(todo):
    objs = run.drawn(f"r{i}", "routes")
    rel = 1e-6 if case["target"].startswith("profile") else 1e-9  # the spread of a profile bin with one value is rounding noise
    diff = hist_diff(reference(case["target"], case["selection"], case["input"] != "tree"), objs[0][0] if objs else None, rel)
    check(f"as the selected events: {describe(case)}", not diff, diff or "")
for i, (name, _, kept) in enumerate(TITLED):
    objs = run.drawn(f"t{i}", "routes")
    titles = [objs[0][0].GetXaxis().GetTitle(), objs[0][0].GetYaxis().GetTitle()][: len(kept)] if objs else None
    check(f"the axis titles of the input: {name} onto {kept}", titles == list(kept), str(titles))
for i, (name, _, message) in enumerate(UNCLEAR):
    expectedErrors += [message, f"Plot u{i} from group routes could not be created"]  # the reason once, no second line repeating it
    check(f"reported as not possible: {message}", not run.drawn(f"u{i}", "routes"), "drawn")
try:
    S.Plot("k", "routes")[1].AddData("THnD", "hists").Profile(0, [0])
    refused = ""
except ValueError as e:
    refused = str(e)
check("a named axis that is kept is refused", "Profile cannot average axis 0, which it profiles along" in refused, refused)
# a range ending within bins takes them as a whole: a message says so, once per input and range of a plot
cutting = {f"r{i}": [s for s in SELECTIONS[case["selection"]] if s[3] and cuts_bins(s)] for i, case in enumerate(todo) if case["input"] != "tree"}
cutting = {name: sels for name, sels in cutting.items() if sels}
ofNumbers = [line for line in run.warnings() if "of counts" in line]
for i, (chosen, total, isCut) in enumerate(NUMBERS):
    objs = run.drawn(f"n{i}", "routes")
    said = [line for line in ofNumbers if f"Plot n{i} " in line]
    check(f"a range of whole numbers takes their bins, those not asked for are said: {chosen}", bool(objs) and objs[0][0].GetBinContent(1) == total and len(said) == int(isCut), f"{objs and objs[0][0].GetBinContent(1)}, {said}")
told = [line for line in run.warnings() if "ends within bins" in line and line not in ofNumbers]
wanted = [f"The range [{lo:g}, {hi:g}] on axis {axis} of the " for sels in cutting.values() for axis, lo, hi, _ in sels]
unmatched, unexpected = match_messages(told, wanted, False)
check("every range ending within bins is reported once, no other", cutting and not unmatched and not unexpected, first_five(unmatched + unexpected))
check("the range the bins cover is given", any(line.endswith("ends within bins, which are taken as a whole: it is [2, 7].") for line in told), first_five(told))
others = [line for line in run.warnings() if line not in told and line not in ofNumbers]
check("no other warnings", not others, first_five(others))
of_root = [line for line in run.log.splitlines() if "Warning in <" in line]  # several profiles of one tree: booked under the same name
check("no warnings of ROOT", not of_root, first_five(of_root))
unmatched, unexpected = match_messages(run.errors(), expectedErrors, False)
check("every error expected", not unexpected, first_five(unexpected))
check("every expected error given", not unmatched, first_five(unmatched))
finish()

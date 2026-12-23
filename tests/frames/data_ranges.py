"""A range set on data (Data::SetRangeX, SetRangeY) limits what of it is drawn: the bins holding the range and those between them, the
points inside it (and their y inside a y range), a 2d graph's map inside it, a function over exactly the range; the y range of a 1d
histogram is its minimum and maximum. It leaves the frame alone: data drawn first gives the frame of all of it (the pad's axis ranges are
there for the frame), but a function, whose range is where it is drawn at all. A range without any bin or point of the data is warned
about and the whole data is drawn; a range beyond a function of compiled code (stored as values sampled over its range) is warned about
once and the function drawn over its range. A 2d function in a 3d view is drawn over the range of the frame's axes, in every coordinate system of the view
(the view holds the coordinates it paints in: -1 to 1 for polar, cylindrical, spherical and pseudo-rapidity systems, log10 on a log axis).
Cases: every data kind of a flat frame × a range on x or y (2d data, graphs) inside the data × the data first in its pad or after a
wider histogram that gives the frame, and the named cases.
Reference: the input objects (bins holding the range ends, points inside it).
Covers: a data range without bins or points (also with the clipped aliases), the range of a 2d graph (y ignored, x lost in the saved canvas), the range of functions in 3d
views (cut to the coordinates of the view), a range beyond a function sampled over its range (warned once), a range of data drawn into a
3d view it does not give the frame of (does not apply: warned once), smooth contours of data covering another range than the frame
(ROOT stretches them over it: warned once, with the alias that keeps its place; a 2d graph covers the range of its points, also where
the frame is narrower), the arrows of ARR of such data (ROOT spreads them over the frame: warned once), and the named cases.
"""

import re

from srptest import DATA_1D, DATA_2D, DATA_KINDS, ROOT, Project, S, add_data, axis_range, base_of, cases, check, close, data_objects, describe, finish, points_of

RANGES = {"X": (3.3, 6.6), "Y": (3.4, 6.7)}
EFFICIENCY_Y = (0.3, 0.6)  # the values of an efficiency are between 0 and 1
KINDS = tuple(k for k in DATA_1D + DATA_2D)


def valid(case):
    kind, axis = case["kind"], case["axis"]
    dim, cls, props = DATA_KINDS[kind]
    if axis == "Y":
        return dim == 2 or (cls.startswith("TGraph") or cls == "TEfficiency") or cls in ("TH1D", "TProfile") and "projected" not in props
    return True


todo = cases({"kind": list(KINDS), "axis": ["X", "Y"], "place": ["first", "after"]}, valid, always=lambda c: c["place"] == "first")

p = Project("data_ranges")
p.inputs()
inputs = data_objects()
wide = ROOT.TH1D("wide", "", 40, -20.0, 40.0)
wide2 = ROOT.TH2D("wide2", "", 30, -20.0, 40.0, 30, -20.0, 40.0)
for b in range(1, 41):
    wide.SetBinContent(b, 1.0)
for b in range(1, 31):
    for c in range(1, 31):
        wide2.SetBinContent(b, c, 1.0)
p.source("other", {"wide": wide, "wide2": wide2})


def range_of(case):
    return EFFICIENCY_Y if case["axis"] == "Y" and DATA_KINDS[case["kind"]][1] == "TEfficiency" and DATA_KINDS[case["kind"]][0] == 1 else RANGES[case["axis"]]


for kind in KINDS:
    plot = S.Plot(f"alone_{kind}", "ranges", base_of(kind))
    add_data(plot[1], kind)
    p.pm.AddPlot(plot)
for i, case in enumerate(todo):
    kind = case["kind"]
    plot = S.Plot(f"r{i}", "ranges", base_of(kind))
    if case["place"] == "after":
        plot[1].AddData("wide" if DATA_KINDS[kind][0] == 1 else "wide2", "other")
    data = add_data(plot[1], kind)
    (data.SetRangeX if case["axis"] == "X" else data.SetRangeY)(*range_of(case))
    p.pm.AddPlot(plot)
VIEWS = {"surf_col": S.surf_col, "surf_col_polar": S.surf_col_polar, "lego_polar": S.lego_polar, "cyl": "SURF1 CYL", "sph": "SURF1 SPH", "psr": "LEGO1 PSR"}
VIEW_RANGES = {"none": None, "x": ("X", 3.0, 7.0), "y": ("Y", 2.0, 6.0), "logx": ("logx",)}
viewCases = cases(
    {"kind": [k for k in DATA_2D if DATA_KINDS[k][1] == "TF2"], "view": list(VIEWS), "range": list(VIEW_RANGES)},
    named=[{"kind": "function2d", "view": "sph", "range": "x", "why": "a spherical view over a narrow x range paints without ROOT errors"}],
)
for i, case in enumerate(viewCases):
    plot = S.Plot(f"v{i}", "views", "2d")
    add_data(plot[1], case["kind"]).SetDrawOption(VIEWS[case["view"]])
    setting = VIEW_RANGES[case["range"]]
    if setting and setting[0] == "logx":
        plot[1]["X"].SetLog()
    elif setting:
        plot[1][setting[0]].SetRange(*setting[1:])
    p.pm.AddPlot(plot)
plot = S.Plot("no_bins", "named", "1d")
plot[1].AddData("hist", "inputs").SetRangeX(20.0, 30.0)
p.pm.AddPlot(plot)
# the same after other data giving the frame, with each kind of drawing a histogram has (the clipped aliases draw a graph of the steps)
NO_BINS_ALIASES = ("points", "hist", "hist_clipped", "hist_open_clipped", "curve_clipped", "points_line")
for alias in NO_BINS_ALIASES:
    plot = S.Plot(f"no_bins_{alias}", "named", "1d")
    plot[1].AddData("hist", "inputs")
    plot[1].AddData("hist", "inputs").SetRangeX(20.0, 30.0).SetDrawOption(getattr(S, alias))
    p.pm.AddPlot(plot)
plot = S.Plot("no_points", "named", "1d")
plot[1].AddData("graph", "inputs").SetRangeX(20.0, 30.0)
p.pm.AddPlot(plot)
SAMPLED = ("tf1_cpp", "tf2_cpp")  # functions of compiled code: stored as values sampled over their range
for kind in SAMPLED:
    plot = S.Plot(f"beyond_{kind}", "named", base_of(kind))
    add_data(plot[1], kind).SetRangeX(0.0, 12.0)
    p.pm.AddPlot(plot)
plot = S.Plot("range_in_view", "named", "2d")  # a range of data drawn into a 3d view it does not give the frame of: said
plot[1].AddData("hist2d", "inputs").SetDrawOption(S.lego)
plot[1].AddData("hist2d", "inputs").SetDrawOption(S.lego).SetRangeX(2.0, 3.0)
p.pm.AddPlot(plot)
# smooth contours (ROOT's CONT4) fill the frame whatever range the data covers: said where the two differ, not where the data spans the frame
SMOOTH = {  # setup of the pad: warns
    "plain": (lambda pad: add_data(pad, "hist2d").SetDrawOption(S.cont_smoothz), False),
    "plain_function": (lambda pad: add_data(pad, "tf2").SetDrawOption(S.cont_smooth), False),
    "plain_graph": (lambda pad: add_data(pad, "graph2d").SetDrawOption(S.cont_smoothz), False),
    "pad_range": (lambda pad: (add_data(pad, "hist2d").SetDrawOption(S.cont_smoothz), pad["X"].SetRange(-5.0, 15.0)), True),
    "pad_range_inside": (lambda pad: (add_data(pad, "hist2d").SetDrawOption(S.cont_smoothz), pad["Y"].SetRange(3.0, 7.0)), False),  # the frame cuts the data
    "data_range": (lambda pad: add_data(pad, "hist2d").SetDrawOption(S.cont_smooth).SetRangeX(3.0, 7.0), True),
    "second": (lambda pad: (add_data(pad, "hist2d").SetDrawOption(S.colz), add_data(pad, "hist2d").SetDrawOption(S.cont_smooth).SetRangeY(3.0, 7.0)), True),
    "second_whole": (lambda pad: (add_data(pad, "hist2d").SetDrawOption(S.colz), add_data(pad, "hist2d").SetDrawOption(S.cont_smooth)), False),
    "filled": (lambda pad: (add_data(pad, "hist2d").SetDrawOption(S.cont_fillz), pad["X"].SetRange(-5.0, 15.0)), False),  # drawn in its place
    # a 2d graph covers the range of its points (those in its own range), which the frame does not cut
    "graph_pad_range": (lambda pad: (add_data(pad, "graph2d").SetDrawOption(S.cont_smoothz), pad["X"].SetRange(-5.0, 15.0)), True),
    "graph_pad_range_inside": (lambda pad: (add_data(pad, "graph2d").SetDrawOption(S.cont_smoothz), pad["Y"].SetRange(3.0, 7.0)), True),
    "graph_data_range": (lambda pad: add_data(pad, "graph2d").SetDrawOption(S.cont_smooth).SetRangeX(3.0, 7.0), True),
    "graph_second": (lambda pad: (add_data(pad, "hist2d").SetDrawOption(S.colz), add_data(pad, "graph2d").SetDrawOption(S.cont_smooth).SetRangeY(3.0, 7.0)), True),
}
SMOOTH_GRAPHS = ("plain_graph", "graph_pad_range", "graph_pad_range_inside", "graph_data_range", "graph_second")
# the arrows of ARR are put where the bins would be if they shared the frame among them: said likewise
ARROWS = {
    "plain": (lambda pad: add_data(pad, "hist2d").SetDrawOption("ARR"), False),
    "over_map": (lambda pad: (add_data(pad, "hist2d").SetDrawOption(S.colz), add_data(pad, "hist2d").SetDrawOption("ARR")), False),
    "pad_range": (lambda pad: (add_data(pad, "hist2d").SetDrawOption("ARR COLZ"), pad["X"].SetRange(-5.0, 15.0)), True),
    "pad_range_inside": (lambda pad: (add_data(pad, "hist2d").SetDrawOption("ARR"), pad["Y"].SetRange(3.0, 7.0)), False),  # the frame cuts the data
    "data_range": (lambda pad: (add_data(pad, "hist2d").SetDrawOption(S.colz), add_data(pad, "hist2d").SetDrawOption("ARR").SetRangeX(3.0, 7.0)), True),
}
for name, (setup, _) in ARROWS.items():
    plot = S.Plot(f"arrows_{name}", "named", "2d")
    setup(plot[1])
    p.pm.AddPlot(plot)
for name, (setup, _) in SMOOTH.items():
    plot = S.Plot(f"smooth_{name}", "named", "2d")
    setup(plot[1])
    p.pm.AddPlot(plot)

# a range of a histogram reaching beyond its axis in a frame wider than the axis: the bins of the axis, not its under- or overflow bin
# (ROOT would draw them as bins beside the first and last one)
plot = S.Plot("beyond", "beyond", "1d")
plot[1].AddData("hist", "inputs").SetRangeX(-1e3, 1e3).SetDrawOption(S.hist)
plot[1]["X"].SetRange(-1e3, 1e3)
p.pm.AddPlot(plot)
run = p.plot()
check("the plots are made without errors", not run.errors(), " | ".join(run.errors()[:3]))


for i, case in enumerate(todo):
    kind, axis = case["kind"], case["axis"]
    what = describe(case)
    lo, hi = range_of(case)
    drawn = run.objects(f"r{i}", "ranges")
    obj = drawn[-1] if drawn else None
    if not obj:
        check(f"{what}: drawn", False, " | ".join(run.messages(f"r{i}", "ranges")))
        continue
    frame = run.frame(f"r{i}", "ranges")
    if case["place"] == "first" and not obj.InheritsFrom("TF1"):
        alone = run.frame(f"alone_{kind}", "ranges")
        check(f"{what}: the frame of all of the data", alone is not None and all(close(a, b, 1e-9) for ax_ in ("X", "Y") for a, b in zip(frame[ax_], alone[ax_])), f"{frame} instead of {alone}")
    if obj.InheritsFrom("TH2Poly"):
        kept = [b for b in obj.GetBins()]
        ok = all(lo <= 0.5 * ((b.GetXMin() + b.GetXMax()) if axis == "X" else (b.GetYMin() + b.GetYMax())) <= hi for b in kept) and len(kept) > 0
        check(f"{what}: only the polygons with their centre inside drawn", ok, f"{len(kept)} polygons")
    elif obj.InheritsFrom("TH1") and (axis == "X" or obj.GetDimension() > 1):
        ax = obj.GetXaxis() if axis == "X" else obj.GetYaxis()
        source = inputs[kind] if kind in inputs else None
        ref = source.GetXaxis() if source and source.InheritsFrom("TH1") and axis == "X" else (source.GetYaxis() if source and source.InheritsFrom("TH1") else ax)
        first, last = ref.FindFixBin(lo), ref.FindFixBin(hi)
        shown = (ax.GetBinLowEdge(ax.GetFirst()), ax.GetBinUpEdge(ax.GetLast()))
        want = (ref.GetBinLowEdge(first), ref.GetBinUpEdge(last))
        check(f"{what}: the bins holding the range and those between drawn", close(shown[0], want[0], 1e-9) and close(shown[1], want[1], 1e-9), f"{shown} instead of {want}")
    elif obj.InheritsFrom("TH1"):
        check(f"{what}: the minimum and maximum of a 1d histogram", close(obj.GetMinimum(), lo, 1e-9) and close(obj.GetMaximum(), hi, 1e-9), f"{obj.GetMinimum()}, {obj.GetMaximum()}")
    elif obj.InheritsFrom("TGraph2D"):
        coord = obj.GetX() if axis == "X" else obj.GetY()
        found = sorted(coord[k] for k in range(obj.GetN()))
        source = inputs[kind]
        sourceCoord = source.GetX() if axis == "X" else source.GetY()
        want = sorted(v for v in (sourceCoord[k] for k in range(source.GetN())) if lo <= v <= hi)
        check(f"{what}: the points inside drawn (the map of their interpolation, also in the saved canvas)", found == want, f"{len(found)} points instead of {len(want)}")
    elif obj.InheritsFrom("TGraph"):
        coord = 0 if axis == "X" else 1
        found = points_of(obj)
        source = inputs.get(kind)
        if source is not None and source.InheritsFrom("TGraph"):
            want = sorted(pt for pt in points_of(source) if lo <= pt[coord] <= hi)
            check(f"{what}: the points inside drawn", sorted(found) == want, f"{len(found)} points instead of {len(want)}")
        else:  # a TEfficiency: the graph ROOT makes of it
            check(f"{what}: only the points inside drawn", found and all(lo <= pt[coord] <= hi for pt in found), f"{found[:3]}")
    elif obj.InheritsFrom("TF1"):
        rng = (obj.GetXmin(), obj.GetXmax()) if axis == "X" else (obj.GetYmin(), obj.GetYmax())
        check(f"{what}: the function drawn over exactly the range", close(rng[0], lo, 1e-9) and close(rng[1], hi, 1e-9), f"{rng}")
        if case["place"] == "first":
            fx = frame[axis]
            check(f"{what}: the frame of the function's range", close(fx[0], lo, 1e-9) and close(fx[1], hi, 1e-9), f"{fx}")
    else:
        check(f"{what}: drawn as data of a known kind", False, obj.ClassName())

for i, case in enumerate(viewCases):
    what = describe(case)
    drawn = [o for o in run.objects(f"v{i}", "views") if o.InheritsFrom("TF2")]
    if not drawn:
        check(f"{what}: drawn", False, " | ".join(run.messages(f"v{i}", "views")))
        continue
    lo, hi = axis_range()
    want = [lo, hi, lo, hi]
    setting = VIEW_RANGES[case["range"]]
    if setting and setting[0] in ("X", "Y"):
        want[(0 if setting[0] == "X" else 2) : (2 if setting[0] == "X" else 4)] = setting[1:]
    found = [drawn[0].GetXmin(), drawn[0].GetXmax(), drawn[0].GetYmin(), drawn[0].GetYmax()]
    check(f"{what}: drawn over the range of the frame's axes", all(close(a, b, 1e-6) for a, b in zip(found, want)), f"{found} instead of {want}")

warned = [m for m in run.messages("no_bins", "named") if "contains none of its bins" in m]
drawn = run.objects("no_bins", "named")
ax = drawn[0].GetXaxis() if drawn else None
check("a range without any bin of the data: warned, the whole data drawn", len(warned) == 1 and ax is not None and (ax.GetFirst(), ax.GetLast()) in ((1, ax.GetNbins()), (0, 0)), f"{warned} {(ax.GetFirst(), ax.GetLast()) if ax else None}")
for alias in NO_BINS_ALIASES:
    warned = [m for m in run.messages(f"no_bins_{alias}", "named") if "contains none of its" in m]  # its bins, or its points as a graph
    check(f"a range without any bin of data after the frame data, drawn as {alias}: warned once", len(warned) == 1, warned)
warned = [m for m in run.messages("no_points", "named") if "contains none of its points" in m]
drawn = [o for o in run.objects("no_points", "named") if o.InheritsFrom("TGraph")]
check("a range without any point of a graph: warned, all points drawn", len(warned) == 1 and drawn and drawn[0].GetN() == inputs["graph"].GetN(), f"{warned} {drawn[0].GetN() if drawn else None}")
for kind in SAMPLED:
    warned = [m for m in run.messages(f"beyond_{kind}", "named") if "has no values outside of" in m]
    drawn = [o for o in run.objects(f"beyond_{kind}", "named") if o.InheritsFrom("TF1")]
    lo, hi = axis_range()
    check(f"a range beyond a sampled function ({kind}): warned once, drawn over its range", len(warned) == 1 and drawn and close(drawn[0].GetXmin(), lo) and close(drawn[0].GetXmax(), hi), f"{warned} {(drawn[0].GetXmin(), drawn[0].GetXmax()) if drawn else None}")
said = [m for m in run.messages("range_in_view", "named") if "does not apply in a 3d view" in m]
check("a range of data drawn into a 3d view it does not give the frame of: one warning", len(said) == 1, " | ".join(run.messages("range_in_view", "named")))
for name, (_, warns) in SMOOTH.items():
    said = [m for m in run.messages(f"smooth_{name}", "named") if "stretches data drawn with CONT4" in m]
    named = all("cont_fill keeps its place" in m and re.search(rf"\b{'graph2d' if name in SMOOTH_GRAPHS else 'hist2d'}:", m) for m in said)
    check(f"smooth contours of data covering another range than the frame are said to be stretched over it, once, naming the data and cont_fill{'' if warns else '; not here'}: {name}", len(said) == int(warns) and named, " | ".join(run.messages(f"smooth_{name}", "named")))
for name, (_, warns) in ARROWS.items():
    said = [m for m in run.messages(f"arrows_{name}", "named") if "spreads the arrows of data drawn with ARR over the whole frame" in m]
    check(f"arrows of data covering another range than the frame are said to be spread over it, once, naming the data{'' if warns else '; not here'}: {name}", len(said) == int(warns) and all(re.search(r"\bhist2d:", m) for m in said), " | ".join(run.messages(f"arrows_{name}", "named")))
shown = [(obj.GetXaxis().GetFirst(), obj.GetXaxis().GetLast(), obj.GetNbinsX()) for obj, _ in run.drawn("beyond", "beyond") if obj.InheritsFrom("TH1")]
check("a data range beyond the axis of a histogram shows its bins without under- and overflow", bool(shown) and all(first == 1 and last == n for first, last, n in shown), str(shown))
finish()

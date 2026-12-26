"""A log axis shows the data the way ROOT shows it, for every data kind, on every log axis it has, with values crossing zero, a single
value and coordinates at and below zero (variant crossing), without a range and with ranges inside, beyond and below the data:
- an automatic frame is ROOT's frame of the same data drawn alone, except where ROOT cannot show the data: bins (of a histogram, or of
  the frame histogram of 2d data) below zero are left out from the first bin edge above zero on (ROOT starts at 0.001 x the maximum and
  draws the bins with negative edges left of the frame), a graph never hides a positive point (where ROOT starts a log x axis at
  0.001 x the maximum, it starts at 0.9 x the smallest positive point), and a graph with values at or below zero on log y starts at half
  its smallest positive value inside the frame (ROOT: 0.001 x the maximum)
- the y range of a histogram comes from the bins shown in the frame, as ROOT does for the same bins drawn alone, that of a graph with
  an x range or on log x from the points drawn (their x error bars reaching into the range, on log x above zero), as ROOT does for
  those points alone; that of a function contains every value shown, at most a decade beyond it (on log y only its maximum where it crosses zero);
  a log z axis colours every positive value shown, or starts at ROOT's floor min(1, 0.001 x maximum) where there are values at or below
  zero (2d functions as drawn, sampled as the frame), and is off with a warning where 2d data shows no positive value
- a positive lower range below the data widens the frame to exactly that value, also below bins that end at or cross zero; a lower range
  at or below zero is reported and ignored: the frame is the one with only the upper end of the range set (where the log scale is off for
  data or bins without positive values, the whole range applies to the linear axis, as without log: the frame widened to it, a range
  then empty warned about as without log, and only then)
- a range beyond the bins of an axis with bin labels is ignored at both ends with a warning (the bins cannot be widened);
- on a log axis with bin labels ROOT writes the numbers of the scale in place of the labels: warned about once, naming the axis and the pad;
- a log x or y axis of a flat frame with SetMoreLogLabelsIfFew (x of the base plots) whose range holds fewer than three powers of ten is
  labelled between the powers of ten too, with no hint; a plot without base plot keeps ROOT's labels; Axis::SetMoreLogLabels reaches the drawn x, y and z axis, and with SetMoreLogLabels(false) on an
  axis holding no power of ten, the hint names it
- 2d data without a bin starting above zero on a log axis: the log scale is off with a warning (ROOT draws nothing, or crashes)
- the log scale of an axis of 3d data (histograms, functions) is off with a warning: ROOT writes a log axis beside data drawn at linear
  positions
Covers: lowest bins of log z not drawn, log y minimum from bins and points outside the frame, graph on log x
lost its small-x points, widening below the first positive bin edge, log x frame below zero ends at the last bin,
lower range at or below zero warns, the y range of a graph from the points shown, the z range of a 2d graph read before it is
deleted, the positive TH2Poly bins of a widened frame, a function drawn with the samples of the frame, bin labels lost on a log axis without a word.
"""

import math

import numpy as np

from srptest import DATA_KINDS, ROOT, Project, S, add_data, axis_range, base_of, cases, check, close, describe, finish, has_variant, pixels, source_of

KINDS = tuple(k for k, (_, _, props) in DATA_KINDS.items() if "polar" not in props)
VARIANTS = ("normal", "negative", "single", "crossing")
LOGS = {1: ("X", "Y", "XY"), 2: ("X", "Y", "Z", "XYZ"), 3: ("X", "Y", "Z")}
# ranges of the X axis, from the range (lo, hi) the data covers
RANGES = {
    "none": None,
    "inside": lambda lo, hi: (lo + 1.3, lo + 6.7),
    "wide": lambda lo, hi: (1e-4, hi + 30.0),  # positive, below all data, and beyond it
    "nonpositive_inside": lambda lo, hi: (lo - 6.0, lo + 6.7),
    "nonpositive_end": lambda lo, hi: (lo - 6.0, hi),
    "nonpositive_wide": lambda lo, hi: (lo - 6.0, hi + 30.0),
    "zero": lambda lo, hi: (0.0, lo + 6.7),
}
IGNORED_MIN = ("nonpositive_inside", "nonpositive_end", "nonpositive_wide", "zero")  # lower ends a log x axis cannot show


def dim(kind):
    return DATA_KINDS[kind][0]


def valid(c):
    if not has_variant(c["kind"], c["variant"]) or c["log"] not in LOGS[dim(c["kind"])]:
        return False
    if dim(c["kind"]) == 3:  # 3d views: the log flags only
        return c["range"] == "none"
    return c["range"] not in IGNORED_MIN or "X" in c["log"]


p = Project("log_axes")
p.inputs(VARIANTS)
# rows of ones next to a maximum of 2e4 on log z
ones = ROOT.TH2D("ones", "", 20, 0.0, 1.0, 20, 0.0, 1.0)
for i in range(1, 21):
    ones.SetBinContent(i, 10, 2e4 * i / 20)
    ones.SetBinContent(i, 3, 1.0)
    ones.SetBinContent(i, 5, 2.0)
signs = ROOT.TH2D("signs", "", 4, 0.0, 4.0, 1, 0.0, 1.0)  # negative cells in the first and the last column
for i, value in enumerate((-5.0, 1.0, 100.0, -1.0)):
    signs.SetBinContent(i + 1, 1, value)
p.source("ones", {"ones": ones, "signs": signs})
# name -> (log z, range on x, drawn as map), the message about its negative cells
SIGNS = {"both": (True, None, True, "2 bins"), "last": (True, (1.0, 4.0), True, "1 bin"), "none": (True, (1.0, 3.0), True, None), "linear": (False, None, True, None), "boxes": (True, None, False, None)}
for name, (log, xRange, isMap, _) in SIGNS.items():
    plot = S.Plot(f"signs_{name}", "log", "2d")
    data = plot[1].AddData("signs", "ones")
    if not isMap:
        data.SetDrawOption("box")
    if log:
        plot[1]["Z"].SetLog()
    if xRange:
        plot[1]["X"].SetRange(*xRange)
    p.pm.AddPlot(plot)
plot = S.Plot("ones", "log", "2d")
plot[1].AddData("ones", "ones")
plot[1]["Z"].SetLog()
p.pm.AddPlot(plot)
# log axes without a power of ten, labelled between the powers of ten
plot = S.Plot("more_labels", "log", "2d")
plot[1].AddData("ones", "ones")
for axis in "XYZ":
    plot[1][axis].SetLog().SetMoreLogLabels()
plot[1]["X"].SetRange(0.2, 0.8)
plot[1]["Y"].SetRange(0.2, 0.8)
p.pm.AddPlot(plot)
# SetMoreLogLabelsIfFew: set on x by the base plots, on y by hand; a plot without base plot keeps ROOT's labels
plot = S.Plot("plain_short", "log")
plot[1].AddData("ones", "ones").SetDrawOption("colz")
plot[1]["X"].SetLog().SetNoExponent().SetRange(0.2, 5)
p.pm.AddPlot(plot)
plot = S.Plot("if_few_y", "log", "2d")
plot[1].AddData("ones", "ones")
plot[1]["Y"].SetLog().SetMoreLogLabelsIfFew().SetRange(0.2, 5)
p.pm.AddPlot(plot)
plot = S.Plot("fewer_labels", "log", "2d")
plot[1].AddData("ones", "ones")
plot[1]["X"].SetLog().SetMoreLogLabels(False).SetRange(0.2, 0.8)
p.pm.AddPlot(plot)
# negative data with a range whose lower end is at or below zero: the log scale is off, the axis shows the whole range as without log
# (also a range below the data, an upper end alone below it (empty, warned about with and without log), and bins at or below zero with
# a lower range beyond them, or bins on both sides of zero with a range below zero reaching beyond them, or an upper range beyond the
# last bin edge at or below zero)
negatives = {"neg1": ROOT.TH1D("neg1", "", 10, 0.0, 10.0), "neg2": ROOT.TH2D("neg2", "", 10, 0.0, 10.0, 10, 0.0, 10.0)}
for h in negatives.values():
    for c in range(h.GetNcells()):
        if not (h.IsBinUnderflow(c) or h.IsBinOverflow(c)):
            h.SetBinContent(c, -1.0 - c % 10)
negatives["negx"] = ROOT.TH1D("negx", "", 10, -10.0, 0.0)
negatives["crossx"] = ROOT.TH1D("crossx", "", 20, -10.0, 10.0)
negatives["coarsex"] = ROOT.TH1D("coarsex", "", 3, -10.0, -1.0)
negatives["finex"] = ROOT.TH1D("finex", "", 11, -15.0, 0.0)
for b in range(1, 11):
    negatives["negx"].SetBinContent(b, b)
for b in range(1, 21):
    negatives["crossx"].SetBinContent(b, b)
for b in range(1, 4):
    negatives["coarsex"].SetBinContent(b, b)
for b in range(1, 12):
    negatives["finex"].SetBinContent(b, b)
p.source("negatives", negatives)
NEGATIVE_RANGES = [
    ("neg1", "Y", (-30.0, 5.0)),
    ("neg2", "Z", (-30.0, 5.0)),
    ("neg1", "Y", (-20.0, -12.0)),
    ("neg1", "Y", (None, -12.0)),
    ("negx", "X", (-20.0, -2.0)),
    ("crossx", "X", (-20.0, -2.0)),
    ("coarsex", "X", (-20.0, -0.5)),
    ("finex", "X", (-20.0, 0.0)),
]
for k, (name, axis, (low, high)) in enumerate(NEGATIVE_RANGES):
    for log in (True, False):
        plot = S.Plot(f"neg{k}_{'log' if log else 'linear'}", "log", "2d" if name == "neg2" else "1d")
        plot[1].AddData(name, "negatives")
        if low is None:
            plot[1][axis].SetMaxRange(high)
        else:
            plot[1][axis].SetRange(low, high)
        if log:
            plot[1][axis].SetLog()
        p.pm.AddPlot(plot)
# 2d data whose only bin above zero on an axis starts at or below it
lonely = {"lonely2": ROOT.TH2D("lonely2", "", 2, -3.0, 1.0, 1, 0.0, 1.0)}
lonely["lonely2"].Fill(0.5, 0.5)
p.source("lonely", lonely)
LONELY = [(name, axis, option) for name, axes, options in (("lonely2", "XY", ("colz", "lego")),) for axis in axes for option in options]
for name, axis, option in LONELY:
    plot = S.Plot(f"{name}_{axis}_{option}", "log", "2d")
    plot[1].AddData(name, "lonely").SetDrawOption(getattr(S, option))
    plot[1][axis].SetLog()
    p.pm.AddPlot(plot)

todo = cases(
    {"kind": list(KINDS), "variant": list(VARIANTS), "log": ["X", "Y", "Z", "XY", "XYZ"], "range": list(RANGES)},
    valid=valid,
    named=[
        {"kind": "hist", "variant": "normal", "log": "Y", "range": "inside", "why": "log y minimum from the bins inside the frame"},
        {"kind": "graph", "variant": "negative", "log": "Y", "range": "inside", "why": "log y minimum from the points inside the frame"},
        {"kind": "graph_errors", "variant": "crossing", "log": "X", "range": "none", "why": "a graph on log x keeps its points at small x"},
        {"kind": "hist_var", "variant": "crossing", "log": "X", "range": "wide", "why": "frame widened below the first positive bin edge"},
        {"kind": "hist", "variant": "crossing", "log": "X", "range": "wide", "why": "frame widened below the first positive bin edge"},
        {"kind": "hist", "variant": "normal", "log": "X", "range": "nonpositive_end", "why": "a range ending at or below zero: the frame ends at the last bin"},
        {"kind": "hist", "variant": "crossing", "log": "X", "range": "zero", "why": "a lower range at or below zero is warned about"},
        {"kind": "graph_multi", "variant": "normal", "log": "X", "range": "inside", "why": "y range of a graph from the points shown"},
        {"kind": "graph_asymm", "variant": "crossing", "log": "XY", "range": "inside", "why": "y range of a graph from the points shown"},
        {"kind": "graph", "variant": "crossing", "log": "X", "range": "none", "why": "y range of a graph from the points shown"},
        {"kind": "graph2d_errors", "variant": "normal", "log": "Z", "range": "wide", "why": "z range of a 2d graph read before it is deleted"},
        {"kind": "hist2poly", "variant": "single", "log": "Z", "range": "wide", "why": "positive TH2Poly bins of a widened frame"},
        {"kind": "hist2poly", "variant": "single", "log": "Z", "range": "inside", "why": "positive TH2Poly bins of a widened frame"},
        {"kind": "tf2", "variant": "crossing", "log": "XYZ", "range": "none", "why": "function drawn with the samples of the frame"},
        {"kind": "function2d", "variant": "normal", "log": "Z", "range": "inside", "why": "function drawn with the samples of the frame"},
    ],
    always=lambda c: c["range"] == "none" or (c["range"] in IGNORED_MIN and c["variant"] == "crossing" and c["log"] == "X"),
)


def define(name, case, rangeX):
    plot = S.Plot(name, "log", base_of(case["kind"]))
    add_data(plot[1], case["kind"], source_of(case["variant"]), case["variant"])
    for axis in case["log"]:
        plot[1][axis].SetLog()
    if rangeX:
        low, high = rangeX
        (plot[1]["X"].SetRange(low, high) if low is not None else plot[1]["X"].SetMaxRange(high))
    p.pm.AddPlot(plot)


for i, case in enumerate(todo):
    rangeX = RANGES[case["range"]](*axis_range(case["variant"])) if RANGES[case["range"]] else None
    define(f"c{i}", case, rangeX)
    if case["range"] in IGNORED_MIN:  # the reference: only the upper end
        define(f"c{i}_max", case, (None, rangeX[1]))
run = p.plot("log")

canvas = ROOT.TCanvas("reference", "", 800, 600)


def root_frame(obj, opt, logs, shown=None):
    """the frame ROOT draws for obj alone with option opt on the log axes (a histogram with only the bins inside shown, a pair of x values)"""
    canvas.Clear()
    canvas.SetLogx("X" in logs)
    canvas.SetLogy("Y" in logs and dim_of(obj) == 1)
    canvas.SetLogz("Z" in logs)
    ref = obj.Clone(f"{obj.GetName()}_ref")
    if ref.InheritsFrom("TH1"):
        axis = ref.GetXaxis()
        if shown:
            eps = 1e-9 * (axis.GetXmax() - axis.GetXmin())
            first = max(1, axis.FindFixBin(max(shown[0], axis.GetXmin()) + eps))
            last = min(axis.GetNbins(), axis.FindFixBin(min(shown[1], axis.GetXmax()) - eps))
            axis.SetRange(first, last)
        else:
            axis.SetRange()
    elif ref.InheritsFrom("TGraph"):
        opt = "A " + opt
    ref.Draw(opt)
    canvas.Print(p.path("reference.svg"))
    x = (canvas.GetUxmin(), canvas.GetUxmax())
    y = (canvas.GetUymin(), canvas.GetUymax())
    return {"X": tuple(10**v for v in x) if canvas.GetLogx() else x, "Y": tuple(10**v for v in y) if canvas.GetLogy() else y}


def dim_of(obj):
    if obj.InheritsFrom("TH3") or obj.InheritsFrom("TF3"):
        return 3
    if obj.InheritsFrom("TH2") or obj.InheritsFrom("TGraph2D") or obj.InheritsFrom("TF2"):
        return 2
    return 1


def shown_values(obj, frame):
    """the values of obj shown in the frame (central values; histograms: the bins with their centre inside, polygons reaching into it)"""
    (x0, x1), (y0, y1) = frame["X"], frame["Y"]

    def inX(x):
        return x0 <= x <= x1

    def inY(y):
        return y0 <= y <= y1

    if obj.InheritsFrom("TH2Poly"):
        return [b.GetContent() for b in obj.GetBins() if b.GetXMax() >= x0 and b.GetXMin() <= x1 and b.GetYMax() >= y0 and b.GetYMin() <= y1]
    if obj.InheritsFrom("TH2"):
        ax, ay = obj.GetXaxis(), obj.GetYaxis()
        return [obj.GetBinContent(i, j) for i in range(1, ax.GetNbins() + 1) for j in range(1, ay.GetNbins() + 1) if inX(ax.GetBinCenter(i)) and inY(ay.GetBinCenter(j))]
    if obj.InheritsFrom("TH1"):
        ax = obj.GetXaxis()
        return [obj.GetBinContent(i) for i in range(1, ax.GetNbins() + 1) if inX(ax.GetBinCenter(i))]
    if obj.InheritsFrom("TGraph2D"):
        return [obj.GetZ()[i] for i in range(obj.GetN()) if inX(obj.GetX()[i]) and inY(obj.GetY()[i])]
    if obj.InheritsFrom("TGraph"):
        return [obj.GetPointY(i) for i in shown_points(obj, frame["X"])]
    n = 60 if obj.InheritsFrom("TF2") else 200
    xs = [max(x0, obj.GetXmin()) + (min(x1, obj.GetXmax()) - max(x0, obj.GetXmin())) * (k + 0.5) / n for k in range(n)]
    if obj.InheritsFrom("TF2"):
        ys = [max(y0, obj.GetYmin()) + (min(y1, obj.GetYmax()) - max(y0, obj.GetYmin())) * (k + 0.5) / n for k in range(n)]
        return [obj.Eval(x, y) for x in xs for y in ys]
    return [obj.Eval(x) for x in xs]


def shown_points(graph, rangeX, logX=False):
    """the points of a graph drawn into an x range: those whose x error bar reaches into it (on a log axis above zero)"""
    shown = []
    for i in range(graph.GetN()):
        x = graph.GetPointX(i)
        low, high = x - max(graph.GetErrorXlow(i), 0.0), x + max(graph.GetErrorXhigh(i), 0.0)
        beyond = max(rangeX[0] - high, low - rangeX[1])  # one that ends at the edge of the range shows nothing of the point
        if (rangeX[0] <= x <= rangeX[1] or beyond < -1e-9 * (high - low)) and not (logX and high <= 0):
            shown.append(i)
    return shown


def points_alone(graph, keep):
    """a copy of a graph with only the points keep (a TGraphMultiErrors made anew: ROOT's RemovePoint leaves its y errors in place)"""
    if graph.InheritsFrom("TGraphMultiErrors"):
        copy = ROOT.TGraphMultiErrors(len(keep), graph.GetNYErrors())
        for n, i in enumerate(keep):
            copy.SetPoint(n, graph.GetPointX(i), graph.GetPointY(i))
            copy.SetPointEX(n, graph.GetErrorXlow(i), graph.GetErrorXhigh(i))
            for e in range(graph.GetNYErrors()):
                copy.SetPointEY(n, e, graph.GetEYlow(e)[i], graph.GetEYhigh(e)[i])
        return copy
    copy = graph.Clone(f"{graph.GetName()}_shown")
    for i in reversed(range(graph.GetN())):
        if i not in keep:
            copy.RemovePoint(i)
    return copy


def positive_x_low(graph):
    """the smallest positive lower end of the points of a graph: x minus its error, or x where that is not positive"""
    lows = []
    for i in range(graph.GetN()):
        x = graph.GetPointX(i)
        low = x - max(graph.GetErrorXlow(i), 0.0)
        if low > 0:
            lows.append(low)
        elif x > 0:
            lows.append(x)
    return min(lows) if lows else None


def first_positive_edge(axis):
    """the first bin edge above zero of an axis whose bins start below zero, else None"""
    if axis.GetXmin() >= 0:
        return None
    return next((axis.GetBinLowEdge(b) for b in range(1, axis.GetNbins() + 1) if axis.GetBinLowEdge(b) > 0), None)


def same(a, b, rel=1e-6):
    return close(a[0], b[0], rel) and close(a[1], b[1], rel)


def fmt(r):
    return f"{r[0]:.6g} to {r[1]:.6g}"


nIgnored = 0
for i, case in enumerate(todo):
    what = describe(case)
    pad = run.pad(f"c{i}", "log")
    if pad is None:
        check(f"plot made: {what}", False, " | ".join(run.errors()[:2]))
        continue
    logs = case["log"]
    flags = {"X": pad.GetLogx(), "Y": pad.GetLogy(), "Z": pad.GetLogz()}
    if dim(case["kind"]) == 3:
        warned = [any(f"The log scale of the {a} axis of pad 1 is ignored: ROOT draws 3d data at its positions on a linear axis" in m for m in run.messages(f"c{i}", "log")) for a in logs]
        check(f"no log scale for 3d data, with a warning: {what}", not any(flags.values()) and all(warned), f"{flags}, warned {warned}")
        continue
    frame = run.frame(f"c{i}", "log")
    obj, opt = run.drawn(f"c{i}", "log")[0]
    lo, hi = axis_range(case["variant"])
    rangeX = RANGES[case["range"]](lo, hi) if RANGES[case["range"]] else None
    # the values shown (2d functions: coloured cell by cell from ROOT's samples)
    values = [v for v in shown_values(obj.GetHistogram() if obj.InheritsFrom("TF2") else obj, frame) if math.isfinite(v)]
    positive = [v for v in values if v > 0]
    if dim_of(obj) == 2 and "Z" in logs and not positive:  # nothing to show on log z: off, with a warning
        warned = any("The log scale of the Z axis of pad 1 is ignored: the data has no positive values." in m for m in run.messages(f"c{i}", "log"))
        check(f"log z of 2d data without positive values shown is off with a warning: {what}", not flags["Z"] and warned, f"log z {flags['Z']}, warned {warned}")
        logs = logs.replace("Z", "")
    check(f"log scale kept: {what}", all(flags[a] for a in logs), str(flags))
    for a in logs:
        if a in frame:
            check(f"positive {a} range on the log axis: {what}", 0 < frame[a][0] < frame[a][1], fmt(frame[a]))

    # a log axis with bin labels: ROOT writes the numbers of the scale, not the labels, which is said once (of that axis, in no other plot)
    lost = [m for m in run.messages(f"c{i}", "log") if "has bin labels and a log scale" in m]
    labelled = "X" in logs and "labels" in DATA_KINDS[case["kind"]][2]
    check(f"bin labels lost on a log x axis are warned about once, naming axis and pad{'' if labelled else ' (not here)'}: {what}", len(lost) == int(labelled) and all("The X axis of pad 1 has" in m for m in lost), " | ".join(lost))
    # the x axis (and y of 2d data)
    if rangeX and rangeX[0] <= 0 and "X" in logs:  # (also a range inside data crossing zero)
        nIgnored += 1
    if case["range"] in IGNORED_MIN:
        reference = run.frame(f"c{i}_max", "log")
        check(
            f"a lower range at or below zero on log x is ignored: {what}",
            reference is not None and same(frame["X"], reference["X"]) and same(frame["Y"], reference["Y"]),
            f"x {fmt(frame['X'])}, y {fmt(frame['Y'])}; with only the upper end: x {fmt(reference['X'])}, y {fmt(reference['Y'])}" if reference else "no reference",
        )
    elif case["range"] == "wide" and "X" in logs and "labels" in DATA_KINDS[case["kind"]][2]:
        # bins with labels keep their axis: neither end is widened, with a warning
        warned = any("The range of the X axis of pad 1 beyond its bins is ignored: an axis with bin labels cannot be widened" in m for m in run.messages(f"c{i}", "log"))
        inside = obj.GetXaxis().GetXmin() <= frame["X"][0] and frame["X"][1] <= obj.GetXaxis().GetXmax() * (1 + 1e-9)
        check(f"a range beyond bins with labels is ignored with a warning: {what}", inside and warned, f"{fmt(frame['X'])}, warned {warned}")
    elif case["range"] == "wide" and "X" in logs:
        check(f"a positive lower range below the data widens log x to it: {what}", same(frame["X"], rangeX), fmt(frame["X"]))
    elif case["range"] == "none":
        ref = root_frame(obj, opt, logs)
        fh = run.frame_hist(f"c{i}", "log")
        for a in ("X", "Y") if dim_of(obj) == 2 else ("X",):
            want, rule = ref[a], "as ROOT draws it"
            if a in logs and obj.InheritsFrom("TGraph"):
                if close(ref[a][0], 0.001 * ref[a][1], 1e-6) and positive_x_low(obj):  # ROOT's fallback hides the small points
                    want, rule = (0.9 * positive_x_low(obj), ref[a][1]), "from 0.9 x the smallest positive point"
            elif a in logs:
                edge = first_positive_edge(fh.GetXaxis() if a == "X" else fh.GetYaxis())
                if edge:
                    want, rule = (edge, frame[a][1]), "from the first bin edge above zero"
            check(f"{a} frame {rule}: {what}", same(frame[a], want), f"{fmt(frame[a])}, ROOT {fmt(ref[a])}")

    # the value axis
    if dim_of(obj) == 1:
        y = frame["Y"]
        if obj.InheritsFrom("TH1"):
            ref = root_frame(obj, opt, logs, frame["X"])
            check(f"y range from the bins shown, as ROOT draws them: {what}", same(y, ref["Y"]), f"{fmt(y)}, ROOT {fmt(ref['Y'])}")
        elif obj.InheritsFrom("TGraph"):
            # the y frame of the points drawn (into the x range, on log x above zero), as ROOT draws them alone (without a range on a
            # linear x axis all points, as ROOT draws the graph); where ROOT starts log y at 0.001 x the maximum (values at or below zero),
            # half the smallest positive value shown
            shown = shown_points(obj, rangeX or (-math.inf, math.inf), "X" in logs) if rangeX or "X" in logs else []
            ref = root_frame(points_alone(obj, shown) if shown else obj, opt, logs)
            fallback = "Y" in logs and close(ref["Y"][0], 0.001 * ref["Y"][1], 1e-6)
            if case["range"] not in IGNORED_MIN and not fallback:
                check(f"y frame of the points shown as ROOT draws them: {what}", same(y, ref["Y"]), f"{fmt(y)}, ROOT {fmt(ref['Y'])}")
            if fallback and positive:
                check(f"log y of a graph with values at or below zero starts at half its smallest positive value shown: {what}", close(y[0], 0.5 * min(positive), 1e-6), f"{fmt(y)}, smallest positive {min(positive):.6g}")
            if values:
                shownValues = positive if "Y" in logs else values
                check(f"every point shown is inside the y range: {what}", not shownValues or (y[0] <= min(shownValues) and y[1] >= max(shownValues)), f"{fmt(y)}, values {min(shownValues):.6g} to {max(shownValues):.6g}")
        elif positive or ("Y" not in logs and values):
            vmin, vmax = min(values), max(values)
            if "Y" not in logs:
                inside = y[0] <= vmin + 1e-3 * (vmax - vmin) and y[1] >= vmax - 1e-3 * (vmax - vmin)
            elif vmin > 0:
                inside = y[0] <= vmin * (1 + 1e-3) and y[0] >= 0.1 * vmin and vmax * (1 - 1e-3) <= y[1] <= 10 * vmax
            else:  # a curve crossing zero has no smallest positive value
                inside = vmax * (1 - 1e-3) <= y[1] <= 10 * vmax
            check(f"y range of a function holds every value shown, at most a decade beyond it: {what}", inside, f"{fmt(y)}, values {vmin:.6g} to {vmax:.6g}")
    elif "Z" in logs:
        fh = run.frame_hist(f"c{i}", "log")
        z = (fh.GetMinimum(), fh.GetMaximum())
        floor = min(1.0, 0.001 * z[1])
        if min(values) > 0:
            check(f"log z colours every value shown: {what}", z[0] <= min(values) * (1 + 1e-9) and z[1] >= max(values) * (1 - 1e-9), f"z {fmt(z)}, values {min(values):.6g} to {max(values):.6g}")
        else:
            check(f"log z of values at or below zero starts at ROOT's floor: {what}", close(z[0], floor, 1e-6) and z[1] >= max(values) * (1 - 1e-9), f"z {fmt(z)}, values up to {max(values):.6g}, floor {floor:.6g}")

for i, case in enumerate(todo):
    frame = run.frame(f"c{i}", "log")
    if dim(case["kind"]) == 3 or not frame or "LEGO" in (run.frame_option(f"c{i}", "log") or "") or "SURF" in (run.frame_option(f"c{i}", "log") or ""):
        continue
    for axis in "XY":
        if axis not in case["log"]:
            continue
        lo, hi = frame[axis]
        powers = math.floor(math.log10(hi) + 1e-9) - math.ceil(math.log10(lo) - 1e-9) + 1
        fh = run.frame_hist(f"c{i}", "log")
        hbar = "HBAR" in (run.frame_option(f"c{i}", "log") or "")
        drawn = getattr(fh, f"Get{'XY'[('XY'.index(axis) + hbar) % 2]}axis")() if fh else None
        between = bool(drawn) and powers < 3 and drawn.GetNoExponent()  # the base plots set SetMoreLogLabelsIfFew on x, with SetNoExponent
        check(f"log {axis} axis holding {powers} powers of ten: {'labelled between them' if between else 'labelled as ROOT does'}: {describe(case)}", bool(drawn) and drawn.GetMoreLogLabels() == between, f"{lo:.6g} to {hi:.6g}")
        said = [m for m in run.messages(f"c{i}", "log") if f"The log {axis} axis of pad 1 (" in m and "power of ten" in m]
        hinted = powers <= 1 and not between  # no label or a single one
        check(f"log {axis} axis holding {powers} powers of ten: {'a hint' if hinted else 'no hint'}: {describe(case)}", len(said) == hinted, f"{lo:.6g} to {hi:.6g}; " + " | ".join(said))

fh = run.frame_hist("more_labels", "log")
bits = {axis: bool(fh) and getattr(fh, f"Get{axis}axis")().GetMoreLogLabels() for axis in "XYZ"}
check("SetMoreLogLabels reaches the drawn x, y and z axis", all(bits.values()), f"{bits}")
said = [m for m in run.messages("more_labels", "log") if "holds no power of ten" in m]
check("log axes without a power of ten, labelled between the powers of ten: no hint", not said, " | ".join(said))
fh = run.frame_hist("plain_short", "log")
check("SetMoreLogLabelsIfFew: a plot without base plot keeps ROOT's labels", bool(fh) and not fh.GetXaxis().GetMoreLogLabels(), f"{fh and fh.GetXaxis().GetMoreLogLabels()}")
fh = run.frame_hist("if_few_y", "log")
check("SetMoreLogLabelsIfFew on y: labelled between the powers of ten", bool(fh) and fh.GetYaxis().GetMoreLogLabels(), f"{fh and fh.GetYaxis().GetMoreLogLabels()}")
said = [m for m in run.messages("fewer_labels", "log") if "holds no power of ten" in m]
check("log axis without a power of ten and SetMoreLogLabels(false): a hint", len(said) == 1, " | ".join(said))
fh = run.frame_hist("ones", "log")
check("log z colours the ones next to a maximum of 2e4", bool(fh) and 0 < fh.GetMinimum() <= 1.0, f"z from {fh.GetMinimum()}" if fh else "plot not made")
for k, (name, axis, rangeSet) in enumerate(NEGATIVE_RANGES):
    plots = [f"neg{k}_log", f"neg{k}_linear"]
    ranges = [run.frame(plot, "log") for plot in plots]
    if axis == "Z":
        ranges = [{"Z": (h.GetMinimum(), h.GetMaximum())} if h else None for h in (run.frame_hist(plot, "log") for plot in plots)]
    same = None not in ranges and all(close(ranges[0][axis][e], ranges[1][axis][e]) for e in (0, 1))
    what = f"{name}, range {rangeSet[0]} to {rangeSet[1]} on {axis}"
    check(f"a log {axis} axis off for data without positive values keeps the range set: {what}", same, f"{ranges[0] and ranges[0][axis]}, without log {ranges[1] and ranges[1][axis]}")
    empty = [[m for m in run.messages(plot, "log") if "is empty" in m or "contains no bins" in m] for plot in plots]
    check(f"a range empty on the linear axis is warned about as without log, and only then: {what}", len(empty[0]) == len(empty[1]), f"with log {empty[0]}, without {empty[1]}")
for name, axis, option in LONELY:
    plot = f"{name}_{axis}_{option}"
    pad = run.canvas(plot, "log").GetPrimitive("Pad_1")
    said = [m for m in run.messages(plot, "log") if f"The log scale of the {axis} axis of pad 1" in m and "none of the bins shown starts above zero" in m]
    check(f"no bin starting above zero on log {axis}: the log scale is off with a warning: {name}, {option}", not getattr(pad, f"GetLog{axis.lower()}")() and len(said) == 1, " | ".join(said))
for name, (_, _, _, count) in SIGNS.items():
    said = [m for m in run.messages(f"signs_{name}", "log") if "the colour of the smallest values" in m]
    check(f"negative cells of a map on a log colour scale are said, those shown only: {name}", (len(said) == 1 and f"{count} of data signs" in said[0]) if count else not said, " | ".join(said))
warned = run.warnings("is ignored: a log scale shows only positive values")
check("each lower range at or below zero on log x is reported", len(warned) == nIgnored, f"{len(warned)} warnings for {nIgnored} cases")
errors = run.errors()
check("no errors from the run", not errors, " | ".join(errors[:3]))

# functions much narrower than the range on a log x axis, or falling over decades of it: sampled in steps of the axis, as ROOT paints them, so the
# y range (also with room above the maximum) holds their maximum, for the function giving the frame and for one drawn into it
narrow = Project("log_functions")
PEAK = "exp(-0.5*pow((log10(x)+1)/0.3,2))"  # maximum 1 at 0.1
FALLING = "1/(1+x*x)"  # maximum 1 at the lower end
flat = ROOT.TGraph(2)
flat.SetName("flat")
flat.SetPoint(0, 1e-3, 0.1)
flat.SetPoint(1, 1e4, 0.1)
narrow.source("flat", {"flat": flat})
for name, formulaText, onTop, room in (("peak", PEAK, False, None), ("falling", FALLING, False, None), ("peak_room", PEAK, False, 0.1), ("peak_on_graph", PEAK, True, 0.1)):
    plot = S.Plot(name, "functions", "1d")
    if onTop:
        plot[1].AddData("flat", "flat")
        plot[1].AddFunction(formulaText)
    else:
        plot[1].AddFunction(formulaText).SetRangeX(1e-3, 1e4)
    plot[1]["X"].SetLog()
    if room:
        plot[1]["Y"].SetRoomAboveMax(room)
    narrow.pm.AddPlot(plot)
functions = narrow.plot("functions")
for name, low, high in (("peak", 1.0, 1.2), ("falling", 1.0, 1.2), ("peak_room", 1.0 / 0.9 - 0.01, 1.0 / 0.9 + 0.01), ("peak_on_graph", 1.0 / 0.9 - 0.01, 1.0 / 0.9 + 0.01)):
    frame = functions.frame(name, "functions")
    check(f"the y range of a function on a log x axis holds its maximum: {name}", bool(frame) and low <= frame["Y"][1] <= high, f"y {frame and frame['Y']}, maximum 1")

# a function drawn as curve that falls out of a log frame ends at the frame, as one drawn as line (ROOT's smooth curve goes on along the edge)
leaving = Project("leaving_functions")
for alias in ("line", "curve", "area_smooth"):
    for side, limits in (("below", (0.01, 20.0)), ("both", (0.01, 2.0)), ("inside", (1e-5, 100.0))):
        plot = S.Plot(f"{alias}_{side}", "leaving", "1d")
        plot[1].AddFunction("20*exp(-1.2*x)").SetRangeX(0.0, 10.0).SetDrawOption(getattr(S, alias))
        plot[1]["Y"].SetLog().SetRange(*limits)
        leaving.pm.AddPlot(plot)
leavingRun = leaving.plot("leaving")
for side in ("below", "both"):
    line = pixels(leavingRun.canvas(f"line_{side}", "leaving"), lambda obj: True)[0]
    for alias in ("curve", "area_smooth"):
        differ = int((pixels(leavingRun.canvas(f"{alias}_{side}", "leaving"), lambda obj: True)[0] != line).sum())
        check(f"a function drawn as {alias} that leaves a log frame looks as one drawn as line ({side})", differ == 0, f"{differ} pixels differ")
for alias in ("curve", "area_smooth"):
    options = [option.upper() for obj, option in leavingRun.links(f"{alias}_inside", "leaving") if obj.InheritsFrom("TF1")]
    check(f"a function drawn as {alias} inside a log frame stays smooth", options and all("C" in option for option in options), f"{options}")

# powers of ten that ROOT writes as 0 without exponent (six decimals): a warning with the remedy, none where every label can be read
small = Project("small_decades")
for name, low, high in (("tiny", 1e-12, 1e-7), ("some", 1e-8, 1e-1), ("readable", 1e-6, 1.0)):
    edges = np.logspace(np.log10(low), np.log10(high), 31)
    hist = ROOT.TH1D(name, "", 30, edges)
    for b in range(1, 31):
        hist.SetBinContent(b, b)
    small.source(name, {name: hist})
    for exponent in (False, True):
        plot = S.Plot(f"{name}_{exponent}", "small", "1d")
        plot[1].AddData(name, name)
        plot[1]["X"].SetLog()
        if exponent:
            plot[1]["X"].SetNoExponent(False)
        small.pm.AddPlot(plot)
smallRun = small.plot("small")
for name, want in (("tiny", "shows all of"), ("some", "shows the smallest of"), ("readable", None)):
    for exponent in (False, True):
        said = [m for m in smallRun.messages(f"{name}_{exponent}", "small") if "powers of ten as 0" in m]
        good = len(said) == 1 and want in said[0] and "SetNoExponent(false)" in said[0] if want and not exponent else not said
        check(f"labels of a log axis that read 0 are warned about ({name}{', with exponent' * exponent})", good, " | ".join(said))
finish()

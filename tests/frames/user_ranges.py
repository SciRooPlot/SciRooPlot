"""A range set on a pad axis gives a frame that ends at the requested values, for every data kind, linear and log axes, ranges
inside the data, beyond it (the frame is widened: SciRooPlot's rule, unlike ROOT's clamping; not an axis with bin labels: the range
is ignored with a warning) and set on one side only. Inside the
bins of a histogram the frame shows whole bins (ROOT): it ends at the edges of the bins holding the requested values. Graphs and
functions have no bins: their frame ends exactly at the values.
Also: no histogram bin outside the frame is drawn, and widening x around all the data leaves the automatic y range as it is. Values of 1d
histograms (bins that are not empty) and graphs (points) within the x range of the frame but above or below it are cut off: a hint says how
many of how many (below a log y axis they are a tail cut on purpose: not counted), and no hint is given where none are (values at a range end are on the frame, also on a log axis: no hint, and no
warning that a graph of such values lies entirely beyond the frame). A histogram drawn as points whose bins within the x range of the
frame are all empty shows nothing: warned about (as steps its line at zero is drawn), as are 2d data and functions beyond the frame. A formula of
the plot definition without a range of its own that gives the frame spans the pad range (it has no range but ROOT's default 0 to 1): it is
drawn across the whole frame, and the automatic y range (colour scale) is that of the drawn function, also of a function drawn
with many samples (SetNpx).
1d data filling less than a tenth of the height of a linear y axis (a range set far too wide) gets a hint that it looks flat; not with the
automatic range, a range a little wider, a log axis or a map in the pad.
A map of values crossing zero is painted on an empty frame: the frame stays white around the data (a pad range wider than the data, a
range of the data inside the frame) and in the cells the z range or the lowest colour level leave out (the polygons of a TH2Poly are
coloured over the z range of the pad as well); colz_clamped paints the cells of the data below the z minimum in the lowest colour, not the
frame around them.
The frame of 3d data is widened along x, y and z alike, a 3d function drawn across it; the colours of a 3d histogram keep their range.
Covers: range beyond the axis, exact ends on graph frames, log y headroom, bins outside the frame, formulas spanning the pad range,
the automatic y range taking in the bin beside the x range (graphs with x errors),
the empty frame of a map of values crossing zero, z ranges of 3d data beyond its axis ignored without a message."""

import math
import re
from array import array

from srptest import BINNED_AXES, DATA_1D, DATA_2D, DATA_3D, DATA_KINDS, ROOT, Project, S, add_data, cases, check, close, describe, finish, formula, has_variant, in_chunks, is_data, own, pixels, source_of

X_RANGES = {"inside": (2.3, 7.7), "beyond": (0.5, 14.0), "above": (1.0, 13.7), "below": (0.5, 10.0), "exact": (1.0, 10.0), "min_only": (3.0, None), "max_only": (None, 7.0)}
Y_RANGES = {"inside": (2.0, 6.0), "beyond": (0.5, 20.0), "min_only": (2.0, None), "max_only": (None, 30.0)}
SCALES = {"lin": (), "logx": ("X",), "logy": ("Y",), "logxy": ("X", "Y")}
CONTAINS_DATA = ("beyond", "above", "below", "exact")  # x ranges around all the data

p = Project("user_ranges")
p.inputs(variants=("normal", "negative"))
todo = cases(
    {"kind": DATA_1D + DATA_2D, "scale": list(SCALES), "axis": ["X", "Y"], "range": list(X_RANGES)},
    # a lower end above all values (efficiencies end below 1) is an empty range: whole axis with a warning, see robust_frames.py
    valid=lambda c: c["range"] in (X_RANGES if c["axis"] == "X" else Y_RANGES) and not (c["kind"] in DATA_2D and "y" in c["scale"]) and not (DATA_KINDS[c["kind"]][1] == "TEfficiency" and c["axis"] == "Y" and c["range"] == "min_only"),
    named=[
        {"kind": "hist", "scale": "lin", "axis": "X", "range": "above", "why": "a range ending at the axis edge does not overshoot"},
        {"kind": "graph", "scale": "logxy", "axis": "X", "range": "inside", "why": "graph frame on log x and y"},
        {"kind": "graph", "scale": "lin", "axis": "X", "range": "min_only", "why": "graph frame with only a lower range"},
        {"kind": "hist", "scale": "logy", "axis": "X", "range": "beyond", "why": "log y headroom"},
        {"kind": "hist_var", "scale": "logx", "axis": "X", "range": "inside", "why": "lines stay inside the frame"},
        {"kind": "hist2d", "scale": "lin", "axis": "Y", "range": "beyond", "why": "a range ending at the axis edge does not overshoot"},
        {"kind": "function", "scale": "lin", "axis": "X", "range": "inside", "why": "frame ended on the sampling grid"},
        {"kind": "function2d", "scale": "lin", "axis": "Y", "range": "inside", "why": "frame ended on the sampling grid"},
    ],
)


def define(name, case, withRange=True):
    plot = S.Plot(name, "ranges", "2d" if case["kind"] in DATA_2D else "1d")
    add_data(plot[1], case["kind"])
    for axis in SCALES[case["scale"]]:
        plot[1][axis].SetLog()
    if withRange:
        low, high = (X_RANGES if case["axis"] == "X" else Y_RANGES)[case["range"]]
        axis = plot[1][case["axis"]]
        if low is not None and high is not None:
            axis.SetRange(low, high)
        elif low is not None:
            axis.SetMinRange(low)
        else:
            axis.SetMaxRange(high)
    p.pm.AddPlot(plot)


references = set()
for i, case in enumerate(todo):
    define(f"c{i}", case)
    references.add((case["kind"], case["scale"]))
for kind, scale in references:
    define(f"ref_{kind}_{scale}", {"kind": kind, "scale": scale}, withRange=False)
# formulas without a range of their own, pad ranges beyond and inside ROOT's default range 0 to 1, on linear and log axes
FORMULA_CASES = [(kind, x, log) for kind in ("function", "function2d") for x in ((2.3, 13.7), (0.2, 0.7)) for log in (False, True)]
for i, (kind, x, log) in enumerate(FORMULA_CASES):
    plot = S.Plot(f"formula{i}", "ranges", "2d" if kind in DATA_2D else "1d")
    plot[1].AddFunction(formula(kind))
    plot[1]["X"].SetRange(*x).SetLog(log)
    if kind in DATA_2D:
        plot[1]["Y"].SetRange(*x)
    p.pm.AddPlot(plot)
# a narrow peak drawn with many samples (SetNpx): the frame comes from the samples it is drawn with
plot = S.Plot("narrow_peak", "ranges", "1d")
plot[1].AddFunction("TMath::Gaus(x, 0.5003, 0.0002)").SetNpx(10000)
p.pm.AddPlot(plot)
# contents 1 to 10, a y range ending at two of them: on log y, 10^log10(8) comes back below 8
steps = own(ROOT.TH1D("steps", "", 10, 0, 10))
for b in range(1, 11):
    steps.SetBinContent(b, b)
p.pm.AddDataSource("steps", steps)
EDGE_RANGES = [(log, r) for log in (False, True) for r in ((1, 8), (5, 10))]
# graphs whose points all lie at one end of the y range: drawn on the frame edge, so not entirely beyond the frame
for i, (log, r) in enumerate(EDGE_RANGES):
    for end, value in (("low", r[0]), ("high", r[1])):
        graph = own(ROOT.TGraph(3))
        graph.SetName(f"{end}{i}")
        for k in range(3):
            graph.SetPoint(k, 2 + 3 * k, value)
        p.pm.AddDataSource("steps", graph)
for i, (log, r) in enumerate(EDGE_RANGES):
    plot = S.Plot(f"edge{i}", "ranges", "1d")
    plot[1].AddData("steps", "steps")
    plot[1].AddData(f"low{i}", "steps")
    plot[1].AddData(f"high{i}", "steps")
    plot[1]["Y"].SetLog(log).SetRange(*r)
    p.pm.AddPlot(plot)
# the automatic y range is that of the points inside the x range, not of those whose x errors only end at it (the bin beside a range that
# ends between two bins): data: drawing option, against the points inside alone
TOUCHING = {"graph": S.points_xerr, "hist": S.brackets}
steep, steepInside = own(ROOT.TGraphErrors(10)), own(ROOT.TGraphErrors(4))
steepHist = own(ROOT.TH1D("touching_hist", "", 10, 0.0, 10.0))
for k in range(10):
    steep.SetPoint(k, k + 0.5, 100.0 / (k + 1) ** 2)
    steep.SetPointError(k, 0.5, 1.0 / (k + 1))
    steepHist.SetBinContent(k + 1, steep.GetPointY(k))
    steepHist.SetBinError(k + 1, steep.GetErrorY(k))
for k in range(4):
    steepInside.SetPoint(k, steep.GetPointX(k + 3), steep.GetPointY(k + 3))
    steepInside.SetPointError(k, 0.5, steep.GetErrorY(k + 3))
for name, obj in (("touching_graph", steep), ("touching_inside", steepInside), ("touching_hist", steepHist)):
    obj.SetName(name)
    p.pm.AddDataSource("steps", obj)
for name, alias in (*TOUCHING.items(), ("inside", S.points_xerr)):
    plot = S.Plot(f"touching_{name}", "ranges", "1d")
    plot[1].AddData(f"touching_{name}", "steps").SetDrawOption(alias)
    plot[1]["X"].SetRange(3.0, 7.0)
    p.pm.AddPlot(plot)
# data squeezed by a y range set far too wide (under a tenth of its height: a hint); the automatic range, a range a little wider, a pad
# with a map and a log axis none, nor data without spread (a constant without errors) or a function filling the range beside the data
SQUEEZED = {"squeezed": True, "snug": False, "automatic": False, "squeezed_log": False, "squeezed_map": False, "constant": False, "with_function": False}
for name, yRange, log, overMap in (("squeezed", (0, 200), False, False), ("snug", (0, 14), False, False), ("automatic", None, False, False), ("squeezed_log", (1, 1e6), True, False), ("squeezed_map", (0, 200), False, True), ("constant", None, False, False), ("with_function", (0, 200), False, False)):
    plot = S.Plot(name, "ranges", "1d")
    if overMap:
        plot[1].AddData("disc_map", "steps").SetDrawOption(S.colz)
    plot[1].AddData("constant" if name == "constant" else "steps", "steps")
    if name == "with_function":
        plot[1].AddFunction("2*x*x").SetRangeX(0, 10)
    if yRange:
        plot[1]["Y"].SetRange(*yRange).SetLog(log)
    p.pm.AddPlot(plot)
discMap = own(ROOT.TH2D("disc_map", "", 10, 0, 10, 10, 0, 200))
for b in range(1, 101):
    discMap.SetBinContent(b, 1.0)
p.pm.AddDataSource("steps", discMap)
constant = own(ROOT.TH1D("constant", "", 10, 0, 10))
for b in range(1, 11):
    constant.SetBinContent(b, 1.0)
    constant.SetBinError(b, 0.0)
p.pm.AddDataSource("steps", constant)
# the area filled below a graph reaches from its points to zero: with it the data is not flat at the automatic range (which starts at
# zero), it is visible in a range the points lie above, and beyond a range between zero and the points only without the fill; a
# histogram with a fill style but no fill colour is not filled; an area without a fill is the line through its points, its frame that of
# the line
high = own(ROOT.TGraph(6))
high.SetName("high_graph")
highHist = own(ROOT.TH1D("high_hist", "", 6, 0, 6))
for i in range(6):
    high.SetPoint(i, i + 0.5, 100.0 + i)
    highHist.SetBinContent(i + 1, 100.0 + i)
    highHist.SetBinError(i + 1, 0.0)
p.pm.AddDataSource("steps", high)
p.pm.AddDataSource("steps", highHist)
# name: (data, filled, y range, whether it looks flat, whether it lies entirely beyond the frame)
FILLS = {
    "area_automatic": ("high_graph", True, None, False, False),
    "area_points_above": ("high_graph", True, (-50, 50), False, False),
    "area_beyond": ("high_graph", True, (200, 300), False, True),
    "line_points_above": ("high_graph", False, (-50, 50), False, True),
    "area_unfilled_automatic": ("high_graph", False, None, False, False),
    "steps_filled_above": ("high_hist", True, (-50, 50), False, False),
    "steps_fill_style_only": ("high_hist", None, (-50, 50), False, True),
}
for name, (dataName, filled, yRange, _, _) in FILLS.items():
    plot = S.Plot(name, "ranges", "1d")
    data = plot[1].AddData(dataName, "steps").SetDrawOption(S.area if dataName == "high_graph" else S.hist)
    if filled is not False:
        data.SetFillStyle(1001)
    if filled is not False:
        data.SetFillColor(ROOT.kRed if filled else 0)
    if yRange:
        plot[1]["Y"].SetRange(*yRange)
    p.pm.AddPlot(plot)
# error bars the drawing option does not draw (a graph as line, a histogram as steps) reach into no frame: the line above a range
# is beyond it, though its errors reach down into it
barred = own(ROOT.TGraphErrors(6))
barred.SetName("barred_graph")
barredHist = own(ROOT.TH1D("barred_hist", "", 6, 0, 6))
for i in range(6):
    barred.SetPoint(i, i + 0.5, 100.0 + i)
    barred.SetPointError(i, 0.0, 80.0)
    barredHist.SetBinContent(i + 1, 100.0 + i)
    barredHist.SetBinError(i + 1, 80.0)
p.pm.AddDataSource("steps", barred)
p.pm.AddDataSource("steps", barredHist)
# name: (data, alias, whether it lies entirely beyond a y range from -50 to 50)
UNDRAWN_ERRORS = {"bars_drawn": ("barred_graph", "points", False), "bars_of_line": ("barred_graph", "line", True), "bars_of_curve": ("barred_graph", "curve", True), "bars_of_steps": ("barred_hist", "hist", True), "bars_of_bins": ("barred_hist", "points", False)}
for name, (dataName, alias, _) in UNDRAWN_ERRORS.items():
    plot = S.Plot(name, "ranges", "1d")
    plot[1].AddData(dataName, "steps").SetDrawOption(getattr(S, alias))
    plot[1]["Y"].SetRange(-50, 50)
    p.pm.AddPlot(plot)
# bars without a fill are outlines drawn from zero: a fifth of the frame high, they are not flat as the line through their tops is
low = own(ROOT.TGraph(11))
low.SetName("low_graph")
for i in range(11):
    low.SetPoint(i, i, 1.0 + 0.1 * i)
p.pm.AddDataSource("steps", low)
HOLLOW = {"hollow_bars": ("bars", False), "line_of_tops": ("line", True)}  # name: (alias, whether it looks flat)
for name, (alias, _) in HOLLOW.items():
    plot = S.Plot(name, "ranges", "1d")
    plot[1].AddData("low_graph", "steps").SetDrawOption(getattr(S, alias))
    plot[1]["Y"].SetRange(0, 10)
    p.pm.AddPlot(plot)
# an x range hiding bins at one end and reaching beyond the axis at the other: the automatic y range is the one of the bins shown,
# as for the same range ending inside the axis
tail = own(ROOT.TH1D("tail", "", 10, 0, 10))
for b in range(1, 11):
    tail.SetBinContent(b, 1000.0 * 0.4**b + 1.0)
    tail.SetBinError(b, 0.0)
p.pm.AddDataSource("steps", tail)
# (also with the other end of the y range set: it takes part in ROOT's margin of the automatic end; and widened at both ends)
TAIL_Y = {"": lambda axis: axis, "_ymax": lambda axis: axis.SetMaxRange(5.0), "_ymin": lambda axis: axis.SetMinRange(0.0)}
TAIL_X = {"inside": (5, 9.9), "beyond": (5, 20), "all_inside": (0, 10), "all_beyond": (-5, 20)}
for suffix, yRange in TAIL_Y.items():
    for where, xRange in TAIL_X.items():
        plot = S.Plot(f"tail_{where}{suffix}", "ranges", "1d")
        plot[1].AddData("tail", "steps").SetDrawOption(S.hist)
        plot[1]["X"].SetRange(*xRange)
        yRange(plot[1]["Y"])
        p.pm.AddPlot(plot)
# a histogram filled only beyond the x range of the frame: as points its bins inside show nothing (empty bins are not drawn), whatever
# the y range; as steps its line at zero is drawn
far = own(ROOT.TH1D("far", "", 10, 0, 10))
for b in range(7, 11):
    far.SetBinContent(b, 8.0)
    far.SetBinError(b, 1.0)
p.pm.AddDataSource("steps", far)
# name: (drawing option, y range, whether the warning that nothing of it is in the x range is given)
EMPTY_INSIDE = {"empty_points": (S.points, (0, 12), True), "empty_points_above_zero": (S.points, (5, 12), True), "empty_steps": (S.hist, (0, 12), False)}
for name, (option, yRange, _) in EMPTY_INSIDE.items():
    plot = S.Plot(name, "ranges", "1d")
    plot[1].AddData("constant", "steps")
    plot[1].AddData("far", "steps").SetDrawOption(option)
    plot[1]["X"].SetRange(0, 5)
    plot[1]["Y"].SetRange(*yRange)
    p.pm.AddPlot(plot)
# a map whose only bin with content ends where the frame begins, or begins where it ends
for i, content in enumerate((1, 4)):
    lone = own(ROOT.TH2D(f"lone{i}", "", 4, 0, 4, 1, 0, 1))
    lone.SetBinContent(content, 1, 5.0)
    p.pm.AddDataSource("steps", lone)
    plot = S.Plot(f"lone{i}", "ranges", "2d")
    plot[1].AddData(f"lone{i}", "steps")
    plot[1]["X"].SetRange(*((1, 4), (0, 3))[i])
    p.pm.AddPlot(plot)
# 2d data and functions drawn flat: ranges that leave nothing of them in the frame, and one that leaves a part: (name, message)
UNSEEN = {
    "X": ((20, 30), "lies entirely left of the frame|has no bin with content within the frame"),
    "Y": ((-30, -20), "lies entirely above the frame|has no bin with content within the frame"),
    "Z": ((500, 600), "in the frame of its pad all lie below its Z axis or colour levels"),
    "part": ((9.2, 30), None),
}
unseen = [(kind, axis) for kind in ("hist2d", "profile2d", "hist2poly", "graph2d", "tf1", "tf2") for axis in UNSEEN if axis != "Z" or kind in ("hist2d", "profile2d")]
for kind, axis in unseen:
    plot = S.Plot(f"unseen_{kind}_{axis}", "ranges", "1d" if kind == "tf1" else "2d")
    add_data(plot[1], kind)
    plot[1]["X" if axis == "part" else axis].SetRange(*UNSEEN[axis][0])
    p.pm.AddPlot(plot)
# levels stored with a histogram that all lie above its contents: no cell is coloured
levels = own(ROOT.TH2D("levels", "", 4, 0, 4, 4, 0, 4))
for b in range(16):
    levels.SetBinContent(b % 4 + 1, b // 4 + 1, b + 1.0)
levels.SetContour(3, array("d", [100.0, 200.0, 300.0]))
p.pm.AddDataSource("levels", levels)
plot = S.Plot("levels_above", "ranges", "2d")
plot[1].AddData("levels", "levels")
p.pm.AddPlot(plot)
# maps of values crossing zero (-24 to 75 over 1 to 10 in x and y), where ROOT paints empty cells in the colour of zero: a z range and
# colour levels starting above the lowest values, a pad range wider than the data and a range of the data inside the frame
MAP_FRAMES = {
    "z_range": lambda pad, data: pad["Z"].SetRange(-10, 50),
    "levels": lambda pad, data: data.SetContours([-10, 0, 20, 40]),
    "pad_range": lambda pad, data: (pad["X"].SetRange(-2, 13), pad["Y"].SetRange(-2, 13)),
    "data_range": lambda pad, data: data.SetRangeX(3, 7).SetRangeY(3, 7),
}
MAP_ALIASES = ("col", "colz_text", "colz_clamped")  # besides the default of the kind
mapFrames = [(kind, None, frame) for kind in DATA_2D if has_variant(kind, "negative") for frame in MAP_FRAMES if not (kind == "function2d" and frame == "data_range")]
mapFrames += [("hist2d", alias, frame) for alias in MAP_ALIASES for frame in MAP_FRAMES]
for kind, alias, frame in mapFrames:
    plot = S.Plot(f"map_{kind}_{alias}_{frame}", "ranges", "2d")
    data = add_data(plot[1], kind, source_of("negative"), "negative")
    if alias:
        data.SetDrawOption(getattr(S, alias))
    MAP_FRAMES[frame](plot[1], data)
    p.pm.AddPlot(plot)
# ranges beyond the axes of 3d data (1 to 10), which make the same frame along x, y and z, and those of a 3d formula
VIEW_RANGES = {"beyond": (-2.0, 14.0), "above": (1.0, 14.0), "below": (-2.0, 10.0)}
for kind in (*DATA_3D, "formula3d"):
    for axis in ("", *"XYZ"):
        for where, limits in VIEW_RANGES.items():
            plot = S.Plot(f"view_{kind}_{axis}_{where}", "ranges", "2d")
            if kind == "formula3d":
                plot[1].AddFunction(formula("tf3"))
            else:
                add_data(plot[1], kind)
            for label in axis:
                plot[1][label].SetRange(*limits)
            if axis or where == "beyond":
                p.pm.AddPlot(plot)
run = p.plot("ranges")
for kind in (*DATA_3D, "formula3d"):
    plain = run.frame_hist(f"view_{kind}__beyond", "ranges")
    for axis in "XYZ":
        for where, limits in VIEW_RANGES.items():
            name, what = f"view_{kind}_{axis}_{where}", f"{kind}, {axis} range {where} the data"
            frame = run.frame_hist(name, "ranges")
            if not frame or not plain:
                check(f"plot made: {what}", False, " | ".join(run.errors()[:2]))
                continue
            shown = {label: (a.GetBinLowEdge(a.GetFirst()), a.GetBinUpEdge(a.GetLast())) for label, a in zip("XYZ", (frame.GetXaxis(), frame.GetYaxis(), frame.GetZaxis()))}
            check(f"3d frame ends at the requested range: {what}", all(close(a, b) for a, b in zip(shown[axis], limits)), f"{shown[axis]} instead of {limits}")
            check(f"colours of a widened 3d frame unchanged: {what}", close(frame.GetMinimum(), plain.GetMinimum()) and close(frame.GetMaximum(), plain.GetMaximum()), f"{frame.GetMinimum()} to {frame.GetMaximum()}, without range {plain.GetMinimum()} to {plain.GetMaximum()}")
            for func in (obj for obj in run.objects(name, "ranges") if obj.InheritsFrom("TF3")):
                spans = ((func.GetXmin(), func.GetXmax()), (func.GetYmin(), func.GetYmax()), (func.GetZmin(), func.GetZmax()))
                check(f"3d function drawn across the frame: {what}", all(close(a, b) for got, label in zip(spans, "XYZ") for a, b in zip(got, shown[label])), f"function over {spans}, frame {shown}")
for suffix in TAIL_Y:
    for inName, outName, what in (("inside", "beyond", "at one end of an x range"), ("all_inside", "all_beyond", "at both ends")):
        inside, beyond = (run.frame(f"tail_{name}{suffix}", "ranges") for name in (inName, outName))
        same = inside and beyond and all(abs(a - b) <= 1e-9 * abs(a) for a, b in zip(inside["Y"], beyond["Y"]))
        check(f"a frame widened {what} takes its automatic y range from the bins shown{', with the y end set' if suffix else ''} ({suffix or 'automatic'})", same and beyond["X"][1] == 20, f"inside {inside and inside['Y']}, beyond {beyond and (beyond['X'], beyond['Y'])}")

for i, case in enumerate(todo):
    what = describe(case)
    frame = run.frame(f"c{i}", "ranges")
    if frame is None:
        check(f"plot made: {what}", False, " | ".join(run.errors()[:2]))
        continue
    low, high = (X_RANGES if case["axis"] == "X" else Y_RANGES)[case["range"]]
    got = frame[case["axis"]]
    frameHist = run.pad(f"c{i}", "ranges").GetPrimitive("axis_hist_pad_1")
    binnedAxis = case["axis"] == "X" or case["kind"] in DATA_2D
    if binnedAxis and "labels" in DATA_KINDS[case["kind"]][2]:  # bins with labels are not widened: a range beyond them is ignored, warned
        axis = frameHist.GetXaxis() if case["axis"] == "X" else frameHist.GetYaxis()
        beyond = (low is not None and low < axis.GetXmin() and not close(low, axis.GetXmin(), 1e-9)) or (high is not None and high > axis.GetXmax() and not close(high, axis.GetXmax(), 1e-9))
        warned = any(f"The range of the {case['axis']} axis of pad 1 beyond its bins is ignored: an axis with bin labels cannot be widened" in m for m in run.messages(f"c{i}", "ranges"))
        check(f"a range beyond bins with labels is ignored with a warning, and only then: {what}", warned == beyond, f"beyond {beyond}, warned {warned}")
        if beyond:
            low, high = axis.GetXmin(), axis.GetXmax()
    if binnedAxis and case["kind"] in BINNED_AXES:
        axis = frameHist.GetXaxis() if case["axis"] == "X" else frameHist.GetYaxis()
        if low is not None and axis.GetXmin() < low < axis.GetXmax():
            low = axis.GetBinLowEdge(axis.FindFixBin(low))
        if high is not None and axis.GetXmin() < high < axis.GetXmax() and not close(axis.GetBinLowEdge(axis.FindFixBin(high)), high, 1e-6):
            high = axis.GetBinUpEdge(axis.FindFixBin(high))
    wanted = [(end, value) for end, value in ((0, low), (1, high)) if value is not None]
    check(f"frame ends at the requested range: {what}", all(close(got[end], value) for end, value in wanted), f"frame {got[0]:.6g} to {got[1]:.6g}")

    if case["kind"] in BINNED_AXES:  # polygons are clipped to the frame by ROOT
        x0, x1 = frame["X"]
        for obj in run.objects(f"c{i}", "ranges"):
            if obj.InheritsFrom("TH1"):
                axis = obj.GetXaxis()
                first, last = axis.GetBinLowEdge(axis.GetFirst()), axis.GetBinUpEdge(axis.GetLast())
                check(f"no bin drawn outside the frame: {what}", first >= x0 * (1 - 1e-9) - 1e-12 and last <= x1 * (1 + 1e-9) + 1e-12, f"bins {first:.6g} to {last:.6g}, frame {x0:.6g} to {x1:.6g}")

    if case["kind"] not in DATA_2D:
        (x0, x1), (y0, y1) = frame["X"], frame["Y"]
        logY = "Y" in SCALES[case["scale"]]
        values = []
        for obj in run.objects(f"c{i}", "ranges"):
            if obj.InheritsFrom("TH1") and obj.GetDimension() == 1:
                values += [(obj.GetBinCenter(b), obj.GetBinContent(b)) for b in range(1, obj.GetNbinsX() + 1) if obj.GetBinContent(b) != 0]
            elif obj.InheritsFrom("TGraph") and not obj.InheritsFrom("TGraph2D") and obj.GetFillStyle() == 0:
                values += [(obj.GetPointX(k), obj.GetPointY(k)) for k in range(obj.GetN())]
        values = [y for x, y in values if x0 <= x <= x1 and math.isfinite(y) and not (logY and y <= 0)]
        cut = sum(y > y1 or (y < y0 and not logY) for y in values)  # below a log axis: a tail cut on purpose, not hinted at
        said = [m for m in run.messages(f"c{i}", "ranges") if "within the x range of the frame of pad 1 lie" in m]
        counts = [tuple(int(n) for n in re.search(r": (\d+) of the (\d+) ", m).groups()) for m in said]
        entirely = [m for m in run.messages(f"c{i}", "ranges") if "lies entirely" in m and "nothing of it is visible" in m]
        if cut:  # data wholly on one side of the frame gets a warning instead
            check(f"values cut off at the frame: a hint with their number: {what}", counts == [(cut, len(values))] or (cut == len(values) and not said and len(entirely) == 1), f"{cut} of {len(values)}; " + " | ".join(said + entirely))
        else:
            check(f"no value cut off at the frame: no hint: {what}", not said, " | ".join(said))

    if case["axis"] == "X" and case["range"] in CONTAINS_DATA and case["kind"] not in DATA_2D:
        reference = run.frame(f"ref_{case['kind']}_{case['scale']}", "ranges")
        if reference:
            same = close(frame["Y"][0], reference["Y"][0], 1e-6) and close(frame["Y"][1], reference["Y"][1], 1e-6)
            check(f"automatic y range unchanged by an x range around all data: {what}", same, f"y {frame['Y'][0]:.6g} to {frame['Y'][1]:.6g}, without x range {reference['Y'][0]:.6g} to {reference['Y'][1]:.6g}")

for i, (kind, x, log) in enumerate(FORMULA_CASES):
    what = f"{kind} without range, pad range {x[0]:g} to {x[1]:g}" + " on log x" * log
    frame = run.frame(f"formula{i}", "ranges")
    funcs = [obj for obj in run.objects(f"formula{i}", "ranges") if obj.InheritsFrom("TF1")]
    if frame is None or not funcs:
        check(f"plot made: {what}", False, " | ".join(run.errors()[:2]))
        continue
    func = funcs[0]
    check(f"frame ends at the pad range: {what}", close(frame["X"][0], x[0]) and close(frame["X"][1], x[1]), f"frame {frame['X'][0]:.6g} to {frame['X'][1]:.6g}")
    spans = close(func.GetXmin(), x[0]) and close(func.GetXmax(), x[1])
    if kind in DATA_2D:
        spans = spans and close(func.GetYmin(), x[0]) and close(func.GetYmax(), x[1])
    check(f"function drawn across the frame: {what}", spans, f"function x {func.GetXmin():.6g} to {func.GetXmax():.6g}")
    # the automatic value range is that of the function within the frame (y axis for 1d, colour scale for 2d)
    steps = [x[0] + (x[1] - x[0]) * k / 200 for k in range(201)]
    if kind in DATA_2D:
        reference = ROOT.TF2(f"v{i}", formula(kind))
        values = [reference.Eval(a, b) for a in steps[::10] for b in steps[::10]]
        frameHist = run.frame_hist(f"formula{i}", "ranges")
        low, high = frameHist.GetMinimum(), frameHist.GetMaximum()
    else:
        reference = ROOT.TF1(f"v{i}", formula(kind))
        values = [reference.Eval(a) for a in steps]
        low, high = frame["Y"]
    span = max(values) - min(values)
    if kind in DATA_2D:  # the colour scale is that of the cell centres: inside the values, close to their span
        covered = low >= min(values) - 1e-6 * span and high <= max(values) + 1e-6 * span and high - low > 0.9 * span
    else:
        covered = low <= min(values) + 1e-6 * span and high >= max(values) - 1e-6 * span
    check(f"automatic value range is that of the drawn function: {what}", covered, f"range {low:.6g} to {high:.6g}, function {min(values):.6g} to {max(values):.6g}")

for i, (log, r) in enumerate(EDGE_RANGES):
    said = [m for m in run.messages(f"edge{i}", "ranges") if "within the x range of the frame of pad 1 lie" in m]
    want = "2 of the 10 bins" if r == (1, 8) else "4 of the 10 bins"
    if log and r == (5, 10):  # the four bins below a log axis are a tail cut on purpose: no hint
        check("values at the ends of a y range 5 to 10 are not cut off, those below it not hinted at (log y)", not said, " | ".join(said))
    else:
        check(f"values at the ends of a y range {r[0]} to {r[1]} are not cut off" + " (log y)" * log, len(said) == 1 and want in said[0], " | ".join(said))
    beyond = [m for m in run.messages(f"edge{i}", "ranges") if "lies entirely" in m]
    check(f"graphs at the ends of a y range {r[0]} to {r[1]} are not beyond the frame" + " (log y)" * log, not beyond, " | ".join(beyond))

inside = run.frame("touching_inside", "ranges")
for name in TOUCHING:
    found = run.frame(f"touching_{name}", "ranges")
    check(f"the automatic y range leaves out points whose x errors only end at the x range: {name}", found and inside and close(found["Y"][0], inside["Y"][0]) and close(found["Y"][1], inside["Y"][1]), f"{found and found['Y']}, the points inside alone {inside and inside['Y']}")
frame = run.frame("narrow_peak", "ranges")
funcs = [obj for obj in run.objects("narrow_peak", "ranges") if obj.InheritsFrom("TF1")]
peak = 0.99 * funcs[0].GetMaximum() if funcs else None  # (the frame of 1000 samples reached 0.64)
check("a function sampled at SetNpx points gives the frame: its peak inside", bool(frame) and peak is not None and frame["Y"][1] >= peak, f"frame up to {frame['Y'][1] if frame else None}, peak {peak}")
for name, want in SQUEEZED.items():
    said = [m for m in run.messages(name, "ranges") if "look flat" in m]
    check(f"data under a tenth of the height of a linear y axis of 1d data gets a hint, other data none: {name}", len(said) == int(want), " | ".join(said))
for name, (_, _, _, flat, beyond) in FILLS.items():
    said = run.messages(name, "ranges")
    check(f"the fill below a graph counts down to zero, a fill style without colour does not: {name}", [any("look flat" in m for m in said), any("lies entirely" in m for m in said)] == [flat, beyond], " | ".join(said))
for name, (_, alias, beyond) in UNDRAWN_ERRORS.items():
    said = [m for m in run.messages(name, "ranges") if "lies entirely above the frame" in m]
    check(f"data above the frame is beyond it unless error bars that are drawn reach into it: {name} ({alias})", len(said) == int(beyond), " | ".join(run.messages(name, "ranges")))
for name, (alias, flat) in HOLLOW.items():
    said = [m for m in run.messages(name, "ranges") if "look flat" in m]
    check(f"bars without a fill count down to zero: {name}", len(said) == int(flat), " | ".join(said))
for i in range(2):
    said = [m for m in run.messages(f"lone{i}", "ranges") if "has no bin with content within the frame" in m]
    check(f"a map whose only bin with content touches the {('lower', 'upper')[i]} end of the frame is empty: said", len(said) == 1, " | ".join(run.messages(f"lone{i}", "ranges")))
for name, (_, yRange, warned) in EMPTY_INSIDE.items():
    said = [m for m in run.messages(name, "ranges") if "far:steps" in m and "nothing of it is visible" in m]
    nothing = [m for m in said if "has no bin with content within the x range of the frame" in m]
    check(f"a histogram filled only beyond the x range, y from {yRange[0]}: {'warned that it has nothing in the x range' if warned else 'no warning, its line at zero is drawn'}: {name}", len(said) == len(nothing) == int(warned), " | ".join(said))
for kind, axis in unseen:
    said = [m for m in run.messages(f"unseen_{kind}_{axis}", "ranges") if "nothing of it is visible" in m]
    want = UNSEEN[axis][1]
    check(f"{kind} with a range {'holding a part of it: no warning' if want is None else 'on ' + axis + ' beyond it: warned that nothing of it is visible'}", len(said) == int(want is not None) and all(re.search(want, m) for m in said), " | ".join(said))
said = [m for m in run.messages("levels_above", "ranges") if "colour levels" in m]
check("a map whose stored levels all lie above its contents: warned that nothing of it is visible", len(said) == 1, " | ".join(said))


def empty_frame(_, item):
    """the frame of a map of values crossing zero paints nothing inside itself, and with the data the plot is white where no data is
    drawn: beside the data, and in the cells of a histogram below the z minimum or the lowest level (colz_clamped paints those)"""
    kind, alias, frame = item
    name = f"map_{kind}_{alias}_{frame}"
    what = f"{kind} drawn {alias or 'by default'}, {frame}"
    pad = run.pad(name, "ranges")
    if not pad:
        return [(f"plot made: {what}", False, " | ".join(run.errors()[:2]))]
    (x0, x1), (y0, y1) = run.frame(name, "ranges")["X"], run.frame(name, "ranges")["Y"]
    left, right, bottom, top = pad.GetLeftMargin(), 1 - pad.GetRightMargin(), pad.GetBottomMargin(), 1 - pad.GetTopMargin()
    background, toPixel = pixels(run.canvas(name, "ranges"), lambda obj: not is_data(obj))

    def white(pixel):
        return pixel & 0xFEFEFE == 0xFEFEFE  # (the fill of the frame is ROOT's colour 10, a white of 254)

    (c0, r0), (c1, r1) = toPixel(left + 0.04, top - 0.04), toPixel(right - 0.04, bottom + 0.04)  # inside the ticks
    inside = background[int(r0) : int(r1), int(c0) : int(c1)]
    checks = [(f"the frame of a map of values crossing zero paints no cells: {what}", bool(white(inside).all()), f"{int((~white(inside)).sum())} of {inside.size} pixels inside the frame painted")]
    painted, _ = pixels(run.canvas(name, "ranges"), lambda obj: True)

    def at(x, y):
        column, row = toPixel(left + (x - x0) / (x1 - x0) * (right - left), bottom + (y - y0) / (y1 - y0) * (top - bottom))
        return painted[int(row), int(column)]

    if frame == "pad_range":
        checks.append((f"the frame beside the data is white: {what}", white(at(0, 0)) and white(at(11.5, 11.5)) and not white(at(5.3, 5.3)), f"beside {at(0, 0):#x} and {at(11.5, 11.5):#x}, on the data {at(5.3, 5.3):#x}"))
    if frame == "data_range" and kind in BINNED_AXES:
        checks.append((f"the frame around the range of the data is white: {what}", white(at(1.7, 1.7)) and white(at(9.2, 9.2)) and not white(at(5.3, 5.3)), f"around {at(1.7, 1.7):#x} and {at(9.2, 9.2):#x}, on the data {at(5.3, 5.3):#x}"))
    if frame in ("z_range", "levels") and (kind in BINNED_AXES or kind == "hist2poly"):
        hist = next(obj for obj in run.objects(name, "ranges") if obj.InheritsFrom("TH2") and is_data(obj))
        xAxis, yAxis = hist.GetXaxis(), hist.GetYaxis()  # a point of each cell below its centre, where colz_text writes the content
        if kind == "hist2poly":  # polygons take the z range of the pad as the cells of a histogram do
            cells = [(0.5 * (b.GetXMin() + b.GetXMax()), b.GetYMin() + 0.2 * (b.GetYMax() - b.GetYMin()), b.GetContent()) for b in hist.GetBins()]
        else:
            cells = [(xAxis.GetBinCenter(i), yAxis.GetBinLowEdge(j) + 0.2 * yAxis.GetBinWidth(j), hist.GetBinContent(i, j)) for i in range(1, hist.GetNbinsX() + 1) for j in range(1, hist.GetNbinsY() + 1)]
        cells = [(x, y, z) for x, y, z in cells if 0.06 < (x - x0) / (x1 - x0) < 0.94 and 0.06 < (y - y0) / (y1 - y0) < 0.94]  # inside the ticks
        below = [at(x, y) for x, y, z in cells if z < -11]
        above = [at(x, y) for x, y, z in cells if z > -9]
        clamped = alias == "colz_clamped" and frame == "z_range"  # the levels of a map are its own: below the lowest one nothing is painted
        title = "cells below the z minimum are painted in one colour, the lowest" if clamped else "cells below the z minimum or the lowest level are white"
        passed = bool(below) and bool(above) and not any(white(v) for v in above)
        passed = passed and (len(set(below)) == 1 and not white(below[0]) if clamped else all(white(v) for v in below))
        checks.append((f"{title}: {what}", passed, f"{sum(white(v) for v in below)} of {len(below)} cells below white, {sum(white(v) for v in above)} of {len(above)} above"))
    return checks


in_chunks(mapFrames, empty_frame, size=150)  # two paints per plot
check("no errors from the run", not run.errors(), " | ".join(run.errors()[:3]))

# a graph with one end of its y axis set on the wrong side of its points: the range is empty, the automatic one is used as without it
oneEnd = Project("one_end")
line = ROOT.TGraph(5)
line.SetName("line")
for i in range(5):
    line.SetPoint(i, 1 + 2.5 * i, 100 * (i + 1))
steps = ROOT.TH1D("steps", "", 5, 0.0, 10.0)
for i in range(1, 6):
    steps.SetBinContent(i, 100 * i)
oneEnd.source("s", {"line": line, "steps": steps})
for name in ("line", "steps"):
    for log in (False, True):
        for end in ("none", "max", "min"):
            plot = S.Plot(f"{name}_{log}_{end}", "ends", "1d")
            plot[1].AddData(name, "s")
            plot[1]["Y"].SetLog(log)
            if end == "max":
                plot[1]["Y"].SetMaxRange(20.0)
            elif end == "min":
                plot[1]["Y"].SetMinRange(5000.0)
            oneEnd.pm.AddPlot(plot)
ends = oneEnd.plot("ends")
for name in ("line", "steps"):
    for log in (False, True):
        automatic = ends.frame(f"{name}_{log}_none", "ends")["Y"]
        for end in ("max", "min"):
            if end == "max" and name == "steps" and not log:
                continue  # its automatic range starts at zero: not empty
            got = ends.frame(f"{name}_{log}_{end}", "ends")["Y"]
            said = [m for m in ends.messages(f"{name}_{log}_{end}", "ends") if "is empty: the automatic range is used" in m]
            check(f"one end of the y axis beyond all values: the automatic range, as the warning says: {name}{' (log y)' * log}, {end}", close(got[0], automatic[0], 1e-6) and close(got[1], automatic[1], 1e-6) and len(said) == 1, f"{got}, automatic {automatic}, {said}")

# a map in a frame wider than it along one axis and cut along the other: coloured over the bins shown, as with the cut alone
cut = Project("cut_map")
product = ROOT.TH2D("product", "", 10, 0.0, 10.0, 10, 0.0, 10.0)
for i in range(1, 11):
    for j in range(1, 11):
        product.SetBinContent(i, j, i * j)
cut.source("s", {"product": product})
for wide, narrow in (("X", "Y"), ("Y", "X")):
    for widened in (False, True):
        plot = S.Plot(f"cut{narrow}_{widened}", "cut", "2d")
        plot[1].AddData("product", "s")
        plot[1][narrow].SetRange(0.0, 2.0)
        if widened:
            plot[1][wide].SetRange(0.0, 12.0)
        cut.pm.AddPlot(plot)
cutRun = cut.plot("cut")
for axis in "XY":
    z = [(h.GetMinimum(), h.GetMaximum()) for h in (cutRun.frame_hist(f"cut{axis}_{widened}", "cut") for widened in (False, True))]
    check(f"a map widened along one axis is coloured over the bins shown along {axis}", close(z[0][0], z[1][0], 1e-9) and close(z[0][1], z[1][1], 1e-9), f"z {z[1]}, not widened {z[0]}")

# a map of polygons has no bins along its axes: a range is shown as given at both ends, also where one lies beyond the polygons
honeycomb = Project("polygon_ranges")
cells = ROOT.TH2Poly()
cells.SetName("cells")
cells.Honeycomb(0.0, 0.0, 0.5, 8, 8)
for i in range(8):
    for j in range(8):
        cells.Fill(0.5 + 0.8 * i, 0.5 + 0.7 * j, 1.0 + i + j)
honeycomb.source("s", {"cells": cells})
WINDOWS = {"inside": (1.23, 5.55), "below": (-2.0, 5.55), "above": (1.23, 20.0), "around": (-2.0, 20.0)}
for name, (low, high) in WINDOWS.items():
    plot = S.Plot(name, "polygons", "2d")
    plot[1].AddData("cells", "s")
    plot[1]["X"].SetRange(low, high)
    plot[1]["Y"].SetRange(low, high)
    honeycomb.pm.AddPlot(plot)
polygonRun = honeycomb.plot("polygons")
colours = None
for name, want in WINDOWS.items():
    got = polygonRun.frame(name, "polygons")
    check(f"the range of a map of polygons as given at both ends: {name}", all(close(g, w, 1e-6) for axis in "XY" for g, w in zip(got[axis], want)), f"{got}, set {want}")
    hist = polygonRun.frame_hist(name, "polygons")
    colours = colours or (hist.GetMinimum(), hist.GetMaximum())
    check(f"its colours over all polygons, whatever the range: {name}", close(hist.GetMinimum(), colours[0], 1e-9) and close(hist.GetMaximum(), colours[1], 1e-9), f"{hist.GetMinimum(), hist.GetMaximum()}, expected {colours}")
finish()

"""Automatically placed boxes (legends, texts, statistics boxes, images) lie inside the frame (in a pad with polar graphs, which has no
frame: inside the pad; in a 3d view: inside the margins of the pad), do not overlap each other, and do not cover anything drawn for
the data, the polar grid or shapes unless the plot warns that there is not enough space (then they go on top of the data, still apart).
2d and 3d data count as a map: a box may cover it when there is no room beside it (the convex hull of what is drawn for the data, for a
3d view of its box), which in a 3d view is the rule (ROOT fits the box of the view into the frame).
Cases: every data kind of srptest with the drawing options of what it is drawn as that fill the frame differently (points, lines,
fills, bars, bands, error boxes, maps, 3d views; ROOT's option F of a graph, its points as a filled polygon), values crossing zero and
unsorted graphs; one legend, a legend and a text, a legend and three texts, a legend of two columns and a text; at the best corner and at
each corner; with a statistics box, a shape (a region over the height of the frame, or over the whole frame), an image placed before them,
other viewing angles of 3d views, or the boxes in the ratio pad below the data (the data divided by itself); on a frame ending at the
data or twice as wide; linear and log y.
Reference: the pixels painted for the data (the canvas painted with and without the data) inside each box, in the PNG of the plot.
Covers: functions drawn with a fill, histograms with an error option but no errors drawn as
steps, lines and bands of histograms through the bin centres, graphs without errors drawn with error boxes or bands, multi-error graphs
by their largest errors, the edges of bands between the cells of the placement, 2d graphs and functions drawn as maps, the frame of 3d
views of functions, boxes on top of each other when there is no room, a box asked for a corner placed before one taking the best corner, the
hint for a box placed by hand on the data or on another box (covering more than half of the smaller one; neighbours touching get none),
the same room on both sides of a contour line, the distance from long ticks in a frame of horizontal bars, the same with ticks pointing out of the frame, a statistics box on an axis of tiny numbers, room beside the angle labels of a polar grid, turned along the radius (O) and as values of an angle range (the label ink from the grid
painted with and without labels), the line down from the end of steps ending inside the frame, an ellipse on a log axis, the thick outlines of hollow bars and error boxes, and the named cases.
"""

import math
import os
import re
import subprocess

import numpy as np

from srptest import DATA_KINDS, ROOT, WORK, Project, S, add_data, axis_range, base_of, cases, check, describe, drawn_type, finish, has_variant, in_chunks, is_box, is_data, pixels, python, ratio_input, source_of

OPTIONS = {
    "hist1d": ["default", "hist", "area", "area_smooth", "bars", "hbars", "band", "boxes", "line"],
    "graph": ["default", "line", "curve", "area", "bars", "band", "boxes", "raw_F"],  # raw_F: ROOT's option F, the points as a filled polygon
    "function": ["default", "area"],
    "hist2d": ["default", "box", "cont", "lego"],
    "graph2d": ["default", "points", "lego"],
    "function2d": ["default", "cont", "surf"],
    "hist3d": ["default", "iso"],
    "function3d": ["default"],
}
BOXES = {  # the number of boxes; legend_columns: a legend of two columns with three more rows, and a text
    "legend": 1,
    "legend_text": 2,
    "legend_texts": 4,
    "legend_columns": 2,
}
EXTRAS = ("none", "stats", "region", "image", "full", "view", "ratio")  # full: a region over the whole frame, no room beside the data; view: other viewing angles; ratio: the boxes in the ratio pad below
PLACEMENTS = ("best_corner", "top_left", "top_right", "bottom_right", "bottom_left")
NO_SPACE = ("no free space for the", "is larger than the space inside the frame")


VARIANTS = ("normal", "negative", "unsorted")


def polar(kind):
    return "polar" in DATA_KINDS[kind][2]


def plain(case, *keep):
    """whether a case has the plain values in every dimension but those in keep"""
    plainValues = {"boxes": "legend_text", "placement": "best_corner", "extra": "none", "range": "data", "log": False, "variant": "normal"}
    return all(case[k] == v for k, v in plainValues.items() if k not in keep)


def valid(case):
    """every option of every kind with each dimension varied on its own, the box sets also on wide frames and log y"""
    kind = case["kind"]
    if case["option"] not in OPTIONS[drawn_type(kind)] or not has_variant(kind, case["variant"]):
        return False
    if polar(kind) and (case["range"] != "data" or case["extra"] in ("region", "stats", "full")):  # shapes need a cartesian frame
        return False
    if case["extra"] == "view" and DATA_KINDS[kind][0] == 1:
        return False
    if case["extra"] == "ratio" and (DATA_KINDS[kind][0] > 1 or polar(kind) or case["option"] == "hbars"):
        return False
    if case["log"] and (DATA_KINDS[kind][0] > 1 or polar(kind)):
        return False
    return plain(case, "boxes", "range", "log") or plain(case, "placement", "range") or plain(case, "extra", "range") or plain(case, "variant")


def named(kind, option, what, **values):
    case = {"kind": kind, "option": option, "boxes": "legend_text", "placement": "best_corner", "extra": "none", "range": "data", "log": False, "variant": "normal"}
    return {**case, **values, "why": what}


todo = cases(
    {
        "kind": list(DATA_KINDS),
        "option": sorted({o for options in OPTIONS.values() for o in options}),
        "boxes": list(BOXES),
        "placement": list(PLACEMENTS),
        "extra": list(EXTRAS),
        "range": ["data", "wide"],
        "log": [False, True],
        "variant": list(VARIANTS),
    },
    valid=valid,
    always=lambda c: plain(c, "range"),
    named=[
        named("hist", "hist", "filled steps, also on a frame below zero (the fill starts at zero)", variant="negative"),
        named("hist", "area_smooth", "filled smooth curve"),
        named("graph", "bars", "bar chart of a graph"),
        named("hist", "hbars", "horizontal bar chart"),
        named("graph_polar", "default", "four boxes around the polar grid", boxes="legend_texts"),
        named("hist_counts", "default", "error bars of a histogram without Sumw2"),
        named("graph", "default", "markers only: any point order", variant="unsorted"),
        named("hist", "default", "a region", extra="region"),
        named("hist", "default", "no room: on top of the data, apart", boxes="legend_texts", extra="full"),
        named("hist_var", "line", "a line through the centres of wide bins", placement="top_right"),
        named("hist", "band", "a band through the bin centres", placement="bottom_left"),
        named("graph_multi", "band", "the larger of two sets of errors", placement="top_right"),
        named("graph_multi", "boxes", "the larger of two sets of errors", placement="top_right"),
        named("hist2d", "lego", "3d view at other angles", boxes="legend", extra="view"),
        named("function2d", "cont", "an image beside contour lines, in a corner they leave free", extra="image"),
        named("hist3d", "default", "3d view at other angles", boxes="legend", extra="view"),
        named("tf2", "surf", "3d view at other angles", extra="view"),
        named("hist", "default", "boxes in the pad of a ratio", boxes="legend_texts", extra="ratio"),
    ],
)

# an image to place: a small filled square
image = f"{WORK}/logo.png"
logo = ROOT.TCanvas("logo", "", 100, 60)
logo.SetFillColor(ROOT.kAzure + 1)
level, ROOT.gErrorIgnoreLevel = ROOT.gErrorIgnoreLevel, ROOT.kWarning
logo.Print(image)
ROOT.gErrorIgnoreLevel = level

p = Project("auto_placement", bases=("1d", "1d_ratio", "2d"))
p.inputs(VARIANTS)
for i, case in enumerate(todo):
    kind, placement = case["kind"], getattr(S, case["placement"])
    plot = S.Plot(f"c{i}", "boxes", "1d_ratio" if case["extra"] == "ratio" else base_of(kind))
    pad = plot[1]
    data = add_data(pad, kind, source_of(case["variant"]), case["variant"]).SetLegendLabel("data of a kind").SetFill(1001, S.kOrange + 7)
    if case["extra"] == "ratio":  # the kind by itself in the ratio pad, which holds the boxes
        pad = plot[2]
        data = pad.AddRatio(ratio_input(kind, source_of(case["variant"]), case["variant"]), ratio_input(kind, source_of(case["variant"]), case["variant"]))
        data.SetLegendLabel("ratio").SetFill(1001, S.kOrange + 7)
        if "formula" in DATA_KINDS[kind][2]:
            data.SetRangeX(*axis_range(case["variant"]))
    if case["option"].startswith("raw_"):
        data.SetDrawOption(case["option"][4:])
    elif case["option"] != "default":
        data.SetDrawOption(getattr(S, case["option"]))
    if case["extra"] == "stats":
        data.SetShowStats()
    elif case["extra"] == "region":
        pad.AddRegionX(6.0, 7.0)
    elif case["extra"] == "full":
        pad.AddRegionX(0.0, 20.0)
    elif case["extra"] == "view":
        pad.SetView(60.0, 10.0)
    elif case["extra"] == "image":
        pad.AddImage(placement, image).SetWidth(0.13)
    legend = pad.AddLegend(placement)
    if case["boxes"] == "legend_columns":
        legend.SetNumColumns(2)
        for row in ("second row", "third row", "fourth row"):
            legend.AddEntry(row)
    for n in range(1, BOXES[case["boxes"]]):
        pad.AddText(placement, ["text", "with two lines"] if n == 1 else f"text {n}")
    if case["range"] == "wide":
        pad["X"].SetRange(1.0, 19.0)
    if case["log"]:
        pad["Y"].SetLog()
    p.pm.AddPlot(plot)
# room left by the drawing as ROOT draws it: markers only (P, or E P without errors) draw no steps and no fill, although the histogram
# has a fill colour and style; its contents alternate between the bottom and the top of the frame, so steps would block every column
room = ROOT.TH1D("room", "", 20, 0.0, 20.0)
room.Sumw2()
for b in range(1, 21):
    room.SetBinContent(b, 1.0 if b % 2 else 9.5)
    room.SetBinError(b, 0.0)
p.source("room", {"room": room})
ROOM = {"markers": "P", "error_markers": "E P"}
for name, option in ROOM.items():
    plot = S.Plot(f"room_{name}", "boxes", "1d")
    plot[1].AddData("room", "room").SetDrawOption(option).SetFill(1001, S.kOrange + 7).SetMarkerSize(0.6)
    plot[1]["Y"].SetRange(0.0, 10.0)
    plot[1].AddLegend()
    plot[1].AddText(["text", "with two lines"])
    p.pm.AddPlot(plot)
# steps ending inside the frame: ROOT draws a line from their last bin down to the base (not for hist_open), which a text wider than
# the steps keeps off, and one too wide for the room beside it lies on with a hint; an ellipse on a log axis is where ROOT draws it (the
# radii added in axis values)
ends = ROOT.TH1D("ends", "", 40, 0.0, 10.0)
for b in range(1, 41):
    ends.SetBinContent(b, 90.0 + b % 3)
p.source("ends", {"ends": ends})
# name: (end of the steps, log y, with an ellipse, the text, whether it has room)
ENDS = {
    "ends_room": (4.0, False, False, "a text wider than steps", True),
    "ends_no_room": (4.0, False, False, "a text needing more than the right part", False),
    "ends_no_room_log": (4.0, True, False, "a text needing more than the right part", False),
    "ellipse_log": (1.0, True, True, "a text about this wide", True),
}
for name, (end, log, ellipse, text, _) in ENDS.items():
    plot = S.Plot(name, "boxes", "1d")
    plot[1].AddData("ends", "ends").SetRangeX(0.0, end).SetDrawOption(S.hist)
    plot[1]["X"].SetRange(0.0, 10.0)
    plot[1]["Y"].SetRange(0.5 if log else 0.0, 100.0).SetLog(log)
    if ellipse:
        plot[1].AddEllipse((5.0, 5.0), 4.0, 4.4)
    plot[1].AddText(S.bottom_right if ellipse else S.top_left, [text])
    p.pm.AddPlot(plot)
# hollow bars and error boxes are outlined with the line width, half of which lies outside of them: a text of more and more lines
# beside thick outlines stays off them, until it has no room and lies on the data with the hint
stairs = ROOT.TH1D("stairs", "", 10, 0.0, 10.0)
for b in range(1, 11):
    stairs.SetBinContent(b, 9.0 if b <= 5 else 3.0)
    stairs.SetBinError(b, 1.0)
p.source("stairs", {"stairs": stairs})
OUTLINES = [(option, lines) for option in ("boxes_nomarkers", "bars", "hbars") for lines in (4, 5, 6, 7)]
for option, lines in OUTLINES:
    plot = S.Plot(f"outline_{option}_{lines}", "boxes", "1d")
    plot[1].AddData("stairs", "stairs").SetDrawOption(getattr(S, option)).SetLineWidth(30).SetFillStyle(0)
    if option != "hbars":
        plot[1]["Y"].SetRange(0.0, 10.0)
    plot[1].AddText(["a text of some width"] * lines)
    p.pm.AddPlot(plot)
run = p.plot("boxes")
for name, option in ROOM.items():
    warned = [line for line in run.messages(f"room_{name}", "boxes") if any(text in line for text in NO_SPACE)]
    check(f"markers only ({option}) leave room between them: no warning of too little space", run.pad(f"room_{name}", "boxes") is not None and not warned, " | ".join(warned))


def rect(obj):
    """the box in NDC of its pad: (x1, y1, x2, y2)"""
    if obj.InheritsFrom("TPad"):
        return obj.GetXlowNDC(), obj.GetYlowNDC(), obj.GetXlowNDC() + obj.GetWNDC(), obj.GetYlowNDC() + obj.GetHNDC()
    return obj.GetX1NDC(), obj.GetY1NDC(), obj.GetX2NDC(), obj.GetY2NDC()


def compare(i, case):
    what = f"c{i} " + describe(case)
    canvas = run.canvas(f"c{i}", "boxes")
    if not canvas:
        return [(f"plot made: {what}", False, " | ".join(run.errors()[:3]))]
    padID = 2 if case["extra"] == "ratio" else 1
    pad = canvas.GetPrimitive(f"Pad_{padID}")
    W, H = canvas.GetWw(), canvas.GetWh()
    tol = (2.0 / (W * pad.GetAbsWNDC()), 2.0 / (H * pad.GetAbsHNDC()))  # two pixels in NDC of the pad
    boxes = [(obj.GetName(), rect(obj)) for obj in pad.GetListOfPrimitives() if is_box(obj)]
    if polar(case["kind"]):
        area = (0.0, 0.0, 1.0, 1.0)
    else:
        area = (pad.GetLeftMargin(), pad.GetBottomMargin(), 1.0 - pad.GetRightMargin(), 1.0 - pad.GetTopMargin())
    warned = any(text in line for line in run.messages(f"c{i}", "boxes") for text in NO_SPACE)
    results = []
    outside = [n for n, (x1, y1, x2, y2) in boxes if x1 < area[0] - tol[0] or y1 < area[1] - tol[1] or x2 > area[2] + tol[0] or y2 > area[3] + tol[1]]
    results.append((f"boxes inside the frame: {what}", not outside, ", ".join(f"{n} {rect_text(r)}" for n, r in boxes if n in outside) + f" frame {rect_text(area)}"))
    overlaps = [f"{a[0]} and {b[0]}" for k, a in enumerate(boxes) for b in boxes[k + 1 :] if overlap(a[1], b[1], tol)]
    results.append((f"boxes apart: {what}", not overlaps, ", ".join(overlaps)))
    frame, _ = pixels(run.canvas(f"c{i}", "boxes"), lambda o: not is_box(o) and not is_data(o), padID)
    drawn, toPixel = pixels(run.canvas(f"c{i}", "boxes"), lambda o: not is_box(o), padID)
    data = drawn != frame
    # a 3d view: what may be covered when there is no room beside it is the outline of its box (painted with the frame)
    frameHist = run.frame_hist(f"c{i}", "boxes", padID)
    if frameHist and (frameHist.GetDimension() == 3 or re.search("LEGO|SURF", run.frame_option(f"c{i}", "boxes", padID) or "")):
        left, top = toPixel(area[0], area[3])
        right, bottom = toPixel(area[2], area[1])
        inside = np.zeros_like(data)
        inside[int(top) : int(bottom), int(left) : int(right)] = True
        outline = (frame != frame[int(top) + 5, int(left) + 5]) & inside
    else:
        outline = data
    inPixels = {}
    for name, (x1, y1, x2, y2) in boxes:
        c1, r1 = toPixel(x1, y2)
        c2, r2 = toPixel(x2, y1)
        inPixels[name] = (int(c1), int(r1), int(c2), int(r2))
    covering = []
    for name, (c1, r1, c2, r2) in inPixels.items():
        covered = int(data[r1 + 2 : r2 - 1, c1 + 2 : c2 - 1].sum())
        if covered and not (DATA_KINDS[case["kind"]][0] > 1 and not room_beside(outline, name, inPixels, toPixel, area)):
            covering.append(f"{name} covers {covered} pixels")
    results.append((f"boxes off the data unless warned: {what}", warned or not covering, "; ".join(covering)))
    if case.get("why") == "four boxes around the polar grid":
        results.append((f"room for four boxes around the polar grid: {what}", not warned, " | ".join(run.messages(f"c{i}", "boxes"))))
    return results


def covered_pixels(name, hidden):
    """the pixels painted for the primitives hidden(obj) is true for inside the boxes of a plot (None if it was not made)"""
    canvas = run.canvas(name, "boxes")
    if not canvas:
        return None
    boxes = [rect(obj) for obj in canvas.GetPrimitive("Pad_1").GetListOfPrimitives() if is_box(obj)]
    without, _ = pixels(run.canvas(name, "boxes"), lambda o: not is_box(o) and not hidden(o))
    drawn, toPixel = pixels(run.canvas(name, "boxes"), lambda o: not is_box(o))
    painted = drawn != without
    count = 0
    for x1, y1, x2, y2 in boxes:
        (c1, r1), (c2, r2) = toPixel(x1, y2), toPixel(x2, y1)
        count += int(painted[int(r1) + 2 : int(r2) - 1, int(c1) + 2 : int(c2) - 1].sum())
    return count


def room_beside(outline, name, inPixels, toPixel, area):
    """Whether a box would fit beside 2d or 3d data (a map, a 3d view) and the other boxes: somewhere in the frame (without a margin for
    the ticks) a box larger by a cell of the placement grid (10 pixels) on each side touches neither them nor the convex hull of the
    pixels drawn for the data (for a 3d view: of its box)."""
    blocked = hull(outline)
    for other, (c1, r1, c2, r2) in inPixels.items():
        if other != name:
            blocked[max(r1, 0) : r2 + 1, max(c1, 0) : c2 + 1] = True
    c1, r1, c2, r2 = inPixels[name]
    width, height = c2 - c1 + 20, r2 - r1 + 20
    left, top = toPixel(area[0], area[3])
    right, bottom = toPixel(area[2], area[1])
    margin = int(0.03 * (right - left))
    region = blocked[int(top) + margin : int(bottom) - margin, int(left) + margin : int(right) - margin]
    if region.shape[0] < height or region.shape[1] < width:
        return False
    table = np.zeros((region.shape[0] + 1, region.shape[1] + 1), dtype=np.int64)
    table[1:, 1:] = region.cumsum(0).cumsum(1)
    counts = table[height:, width:] - table[:-height, width:] - table[height:, :-width] + table[:-height, :-width]
    return bool((counts == 0).any())


def hull(mask):
    """the convex hull of the set pixels of a mask, filled"""
    rows = np.nonzero(mask.any(axis=1))[0]
    filled = np.zeros_like(mask, dtype=bool)
    if len(rows) == 0:
        return filled
    points = sorted({(int(np.nonzero(mask[r])[0][k]), int(r)) for r in rows for k in (0, -1)})
    chain = []
    for sequence in (points, points[::-1]):
        start = len(chain)
        for pt in sequence:
            while len(chain) >= start + 2 and (chain[-1][0] - chain[-2][0]) * (pt[1] - chain[-2][1]) - (chain[-1][1] - chain[-2][1]) * (pt[0] - chain[-2][0]) <= 0:
                chain.pop()
            chain.append(pt)
        chain.pop()
    for r in range(rows[0], rows[-1] + 1):
        xs = []
        for (xa, ya), (xb, yb) in zip(chain, chain[1:] + chain[:1]):
            if min(ya, yb) <= r <= max(ya, yb):
                xs += [xa, xb] if ya == yb else [xa + (r - ya) * (xb - xa) / (yb - ya)]
        if xs:
            filled[r, int(min(xs)) : int(max(xs)) + 1] = True
    return filled


def rect_text(r):
    return "(" + ", ".join(f"{v:.3f}" for v in r) + ")"


def overlap(a, b, tol):
    return a[0] < b[2] - tol[0] and b[0] < a[2] - tol[0] and a[1] < b[3] - tol[1] and b[1] < a[3] - tol[1]


check("no errors", not run.errors(), " | ".join(run.errors()[:5]))
for name, (end, log, ellipse, _, room) in ENDS.items():
    warned = any(text in line for line in run.messages(name, "boxes") for text in NO_SPACE)
    covered = covered_pixels(name, (lambda o: o.InheritsFrom("TEllipse")) if ellipse else is_data)
    what = "an ellipse on a log axis" if ellipse else f"the line down from the end of steps ending inside the frame ({'log' if log else 'linear'} y)"
    if room:
        check(f"a text is placed off {what}: {name}", covered == 0 and not warned, f"covers {covered} pixels" + ", warned of too little space" * warned)
    else:
        check(f"a text without room beside {what} gets the hint: {name}", covered and warned, f"covers {covered} pixels" + ", no hint" * (not warned))
for option, lines in OUTLINES:
    name = f"outline_{option}_{lines}"
    warned = any(text in line for line in run.messages(name, "boxes") for text in NO_SPACE)
    covered = covered_pixels(name, is_data)
    check(f"a text is placed off the thick outlines of hollow {option}, or gets the hint: {lines} lines", covered is not None and (covered == 0 or warned), f"covers {covered} pixels, no hint")
in_chunks(todo, compare)

# a box asked for a corner gets it before a box free to take any corner: with a rising graph the best corner is the top left, which the
# text asks for, so the legend added before it goes elsewhere; a box at a position set for it that lies on the data gets a hint (verbosity
# hint), one in free space, beside the frame, above data clipped at the frame, on the empty part of a polar grid, beside a polar map or on
# the filled bins of a map (where labels are put on purpose) none
rising = ROOT.TGraph(20)
for i in range(20):
    rising.SetPoint(i, i + 0.5, 1.0 + i)
rising.SetName("rising")
q = Project("box_order")
q.source("rising", {"rising": rising})
plot = S.Plot("corner_first", "order", "1d")
plot[1].AddData("rising", "rising").SetLegendLabel("rising data")
plot[1].AddLegend()
plot[1].AddText(S.top_left, "text asked for the top left")
q.pm.AddPlot(plot)
plot = S.Plot("by_hand", "order", "1d")
plot[1].AddData("rising", "rising").SetLegendLabel("rising data")
plot[1].AddText(0.55, 0.75, "a text on the points").SetFrameCoordinates()
plot[1].AddText(0.05, 0.95, "a text in free space").SetFrameCoordinates()
plot[1].AddLegend(0.55, 0.25).SetFrameCoordinates()
q.pm.AddPlot(plot)
# boxes placed by hand on each other (a hint for the later one) and next to each other, touching (none)
plot = S.Plot("on_each_other", "order", "1d")
plot[1].AddData("rising", "rising")
plot[1].AddText(0.05, 0.95, "first text").SetFrameCoordinates()
plot[1].AddText(0.06, 0.94, "second text").SetFrameCoordinates()
plot[1].AddText(0.05, 0.45, "upper").SetFrameCoordinates()
plot[1].AddText(0.05, 0.4, "lower").SetFrameCoordinates()
q.pm.AddPlot(plot)
# boxes placed by hand next to data that is not drawn there: a step histogram beyond the frame (ROOT clips it) under a text in the top margin,
# the empty part of a polar grid, the corner beside the disc of a polar map
steep = ROOT.TH1D("steep", "", 20, 0.0, 10.0)
for b in range(1, 21):
    steep.SetBinContent(b, steep.GetBinCenter(b) ** 2)
polarGraph = ROOT.TGraphPolar(20)
for i in range(20):
    polarGraph.SetPoint(i, 0.04 * i, 0.5 + 0.02 * i)
polarGraph.SetName("polar")
disc = ROOT.TH2D("disc", "", 36, -math.pi, math.pi, 10, 0.0, 4.0)
for i in range(1, 37):
    for j in range(1, 11):
        disc.SetBinContent(i, j, 1.0 + 0.3 * math.cos(2 * disc.GetXaxis().GetBinCenter(i)))
limit = ROOT.TGraph(2)
limit.SetPoint(0, 0.0, 1.0)
limit.SetPoint(1, 10.0, 1.0)
limit.SetName("limit")
q.source("clear", {"steep": steep, "polar": polarGraph, "disc": disc, "limit": limit})
plot = S.Plot("beyond_frame", "order", "1d")
plot[1].AddData("steep", "clear").SetDrawOption("hist")
plot[1]["Y"].SetRange(0.0, 45.0)
plot[1].AddText(0.6, 0.99, "a text above the frame").SetPadCoordinates()
q.pm.AddPlot(plot)
plot = S.Plot("polar_grid", "order", "1d")
plot[1].AddData("polar", "clear", "polar graph").SetDrawOption(S.points_line)
plot[1].AddLegend(0.55, 0.8).SetPadCoordinates()
q.pm.AddPlot(plot)
plot = S.Plot("polar_map", "order", "2d")
plot[1].AddData("disc", "clear").SetDrawOption(S.colz_polar)
plot[1].AddText(0.02, 0.98, "corner text").SetPadCoordinates()
q.pm.AddPlot(plot)
plot = S.Plot("on_map", "order", "2d")
plot[1].AddData("disc", "clear")
plot[1].AddText(0.3, 0.6, "label on the map").SetFrameCoordinates()
q.pm.AddPlot(plot)
plot = S.Plot("hatched", "order", "1d")
plot[1].AddData("limit", "clear").SetDrawOption(S.line).SetLine(S.kSolid, 803.0, S.kBlack).SetFill(3354, S.kBlack)
plot[1]["Y"].SetRange(0.0, 10.0)
plot[1].AddText(0.1, 0.5, "far from the line")
q.pm.AddPlot(plot)
# error bars that are not drawn take no room: those of a graph drawn as line, those along x of a histogram drawn as points
barred = ROOT.TGraphErrors(11)
barred.SetName("barred")
for i in range(11):
    barred.SetPoint(i, i, 1.0 + 0.1 * i)
    barred.SetPointError(i, 0.0, 8.0)
wide = ROOT.TH1D("wide", "", 4, 0.0, 8.0)
for i, value in enumerate((2.0, 6.0, 3.0, 8.0)):
    wide.SetBinContent(i + 1, value)
    wide.SetBinError(i + 1, 0.1)
q.source("barred", {"barred": barred, "wide": wide})
# name: (data, alias, where the text is put in user coordinates, whether it lies on drawn data)
UNDRAWN = {"bars_of_line": ("barred", "line", (3.0, 8.0), False), "bars_of_points": ("barred", "points", (3.0, 8.0), True), "no_x_bars": ("wide", "points", (2.1, 6.4), False), "x_bars": ("wide", "points_xerr", (2.1, 6.4), True)}
for name, (dataName, alias, position, _) in UNDRAWN.items():
    plot = S.Plot(name, "order", "1d")
    plot[1].AddData(dataName, "barred").SetDrawOption(getattr(S, alias))
    plot[1]["Y"].SetRange(0.0, 10.0)
    plot[1].AddText(*position, "ab").SetUserCoordinates()
    q.pm.AddPlot(plot)
q.pm.AddColorOverview("tiles", "order")
order = q.plot("order")
with order.held():
    pad = order.pad("corner_first", "order")
    legend = pad.GetPrimitive("LegendBox_1") if pad else None
    text = pad.GetPrimitive("TextBox_1") if pad else None
    placed = (rect(legend), rect(text)) if legend and text else None
check("a box asked for a corner is placed before a box free to take the best corner: the text gets the top left", placed is not None and placed[1][0] < placed[0][0] and placed[1][3] > placed[0][3], f"{placed}")
hints = order.hints("lies on drawn data")
check("a text placed by hand on the data gets a hint", any("text 1 of pad 1" in h for h in hints), " | ".join(hints))
said = [m for m in order.messages("on_each_other", "order") if "lies on another box" in m]
check("a box placed by hand on another box gets a hint, neighbours touching none", len(said) == 1 and "text 2 of pad 1" in said[0], " | ".join(said))
check("a text and a legend placed by hand in free space get none", not any("text 2 of pad 1" in h or "legend 1 of pad 1" in h for h in order.messages("by_hand", "order")), " | ".join(hints))
for name, what in (
    ("beyond_frame", "above data ROOT clips at the frame"),
    ("polar_grid", "on the empty part of a polar grid"),
    ("polar_map", "beside the disc of a polar map"),
    ("on_map", "on the filled bins of a map"),
    ("hatched", "far from a line with the hatches of an exclusion (line width 803)"),
):
    said = [m for m in order.messages(name, "order") if "lies on drawn data" in m]
    check(f"a box placed by hand {what} gets no hint", not said, " | ".join(said))
for name, (_, alias, _, onData) in UNDRAWN.items():
    said = [m for m in order.messages(name, "order") if "lies on drawn data" in m]
    check(f"a box on error bars gets a hint where they are drawn only: {name} ({alias})", len(said) == int(onData), " | ".join(said))
# a pad without axes has no ticks a box could lie on: the corner beside the disc of a polar map, a pad of boxes only
for name, what in (("polar_map", "in the corner of a polar map"), ("tiles", "in a pad without data")):
    said = [m for m in order.messages(name, "order") if "ticks" in m]
    check(f"a box placed by hand {what} gets no hint about ticks", not said, " | ".join(said[:2]))
quiet = q.plot("order", env={"SCIROOPLOT_VERBOSITY": None})
check("at the default verbosity the look at boxes placed by hand gives nothing", quiet.file and not quiet.hints(), " | ".join(quiet.hints()))

# the angle labels of a polar grid as the placement sees them: automatically placed texts find room beside the labels turned along the
# radius (option O: marked as a square of their length around their middle) and beside the numbers of an angle range that is no full turn
# in radians (as written, not as fractions of pi), and none lies on them; where the labels are is taken from the painted grid (with labels
# and without, option N; a few pixels of anti-aliasing at the edge of a text are allowed)
polarGraph = ROOT.TGraphPolar(20)
for i in range(20):
    polarGraph.SetPoint(i, 0.3 * i, 0.2 + 0.01 * i)
polarGraph.SetName("polar")
r = Project("polar_labels")
r.source("polar", {"polar": polarGraph})
# (option, angle range, label size, divisions, texts, placement): cases where marks of another shape put a text on the labels, or leave
# no room for it beside them
POLAR_LABELS = {
    "ortho": ("P O", None, 0.1, 8, 1, "bottom_right"),
    "values": ("P", (0.0, 360.0), 0.06, 8, 2, "bottom_right"),
    "values_room": ("P", (0.0, 360.0), 0.04, 16, 1, "top_right"),
}
for name, (option, angleRange, size, divisions, nTexts, placement) in POLAR_LABELS.items():
    for suffix, extra in (("", ""), ("_unlabelled", " N")):
        plot = S.Plot(name + suffix, "labels", "1d")
        plot[1].AddData("polar", "polar", "data").SetDrawOption(option + extra)
        plot[1]["X"].SetLabelSize(size).SetNumDivisions(divisions)
        if angleRange:
            plot[1]["X"].SetRange(*angleRange)
        for k in range(nTexts):
            plot[1].AddText(f"a text of some width {k}").SetAutoPlacement(getattr(S.box_placement_t, placement))
        r.pm.AddPlot(plot)
labelled = r.plot("labels")
for name in POLAR_LABELS:
    canvas = labelled.canvas(name, "labels")
    pad = canvas.GetPrimitive("Pad_1")
    texts = [(o.GetX1NDC(), o.GetY1NDC(), o.GetX2NDC(), o.GetY2NDC()) for o in pad.GetListOfPrimitives() if is_box(o) and o.InheritsFrom("TPaveText")]
    withLabels, toPixel = pixels(canvas, lambda o: not is_box(o))
    without, _ = pixels(labelled.canvas(f"{name}_unlabelled", "labels"), lambda o: not is_box(o))
    ink = withLabels != without
    crowded = re.findall(r"no free space for the text", " ".join(labelled.messages(name, "labels")))
    onLabels = 0
    for x1, y1, x2, y2 in texts:
        (c1, r2), (c2, r1) = toPixel(x1, y1), toPixel(x2, y2)
        onLabels += int(ink[int(r1) + 1 : int(r2) - 1, int(c1) + 1 : int(c2) - 1].sum())
    option, _, _, _, nTexts, placement = POLAR_LABELS[name]
    check(
        f"automatically placed texts find room beside the angle labels of a polar grid ({name}: {option}, {nTexts} texts at {placement})",
        ink.any() and len(texts) == nTexts and not crowded and onLabels <= 10,
        f"{len(texts)} texts, {len(crowded)} without room, {onLabels} label pixels under them, {int(ink.sum())} label pixels",
    )
# a box finds the same room on either side of a contour line: a text too wide for the room left of a vertical line, asked for the bottom
# left corner, and its mirror image (the line as far from the right edge, the bottom right corner) are placed as mirror images, the line
# moved step by step over where the room beside it runs out
mirrored = Project("contour_sides", bases=("2d",))
LINES = [round(0.30 + 0.01 * i, 2) for i in range(21)]
for at in LINES:
    for side, formula, placement in (("left", "x+0*y", S.box_placement_t.bottom_left), ("right", "1-x+0*y", S.box_placement_t.bottom_right)):
        plot = S.Plot(f"{side}{round(100 * at)}", "sides", "2d")
        plot[1].AddFunction(formula).SetRangeX(0.0, 1.0).SetRangeY(0.0, 1.0).SetDrawOption(S.cont).SetContours([at])
        plot[1].AddText("a text of some width here").SetAutoPlacement(placement)
        mirrored.pm.AddPlot(plot)
sides = mirrored.plot("sides")


def in_frame(name):
    """the x range of the text in units of the frame"""
    pad = sides.canvas(name, "sides").GetPrimitive("Pad_1")
    text = next(o for o in pad.GetListOfPrimitives() if o.InheritsFrom("TPaveText"))
    x0, width = pad.GetLeftMargin(), 1.0 - pad.GetLeftMargin() - pad.GetRightMargin()
    return (text.GetX1NDC() - x0) / width, (text.GetX2NDC() - x0) / width


uneven = []
for at in LINES:
    (l1, l2), (r1, r2) = in_frame(f"left{round(100 * at)}"), in_frame(f"right{round(100 * at)}")
    if max(abs(l1 - (1.0 - r2)), abs(l2 - (1.0 - r1))) > 0.03:  # two cells of the placement
        uneven.append(f"line at {at}: {l1:.3f} to {l2:.3f}, mirrored {1.0 - r2:.3f} to {1.0 - r1:.3f}")
check("a box beside a contour line and its mirror image are placed as mirror images", not uneven, "; ".join(uneven))
# the distance a box keeps from the frame follows the ticks of the pad's axes: long ticks of the x axis (they stand at the bottom and top)
# move it down, those of the y axis sideways, in a frame of horizontal bars as in an upright one
t = Project("tick_distance")
bars = ROOT.TH1D("bars", "", 5, 0.0, 5.0)
for i in range(5):
    bars.SetBinContent(i + 1, 1.0 + i)
t.source("s", {"bars": bars})
for option, contents in (("bars", "Y"), ("hbars", "X")):
    for ticks in ("X", "Y", "none"):
        plot = S.Plot(f"{option}_{ticks}", "ticks", "1d")
        plot[1].AddData("bars", "s", "data").SetDrawOption(getattr(S, option))
        plot[1][contents].SetRange(0.0, 50.0)
        if ticks != "none":
            plot[1][ticks].SetTickLength(0.15)
        plot[1].AddLegend()
        t.pm.AddPlot(plot)
for name, length in (("inwards", 0.03), ("outwards", -0.03)):
    plot = S.Plot(name, "ticks", "1d")
    plot[1].AddData("bars", "s", "data").SetDrawOption(S.bars)
    plot[1]["Y"].SetRange(0.0, 50.0).SetTickLength(length)
    plot[1]["X"].SetTickLength(length)
    plot[1].AddLegend()
    t.pm.AddPlot(plot)
ticked = t.plot("ticks")


def corner(name):
    legend = next(o for o in ticked.canvas(name, "ticks").GetPrimitive("Pad_1").GetListOfPrimitives() if o.InheritsFrom("TLegend"))
    return round(legend.GetX2NDC(), 3), round(legend.GetY2NDC(), 3)


for option in ("bars", "hbars"):
    (x0, y0), (xX, yX), (xY, yY) = (corner(f"{option}_{ticks}") for ticks in ("none", "X", "Y"))
    check(f"long ticks of the x axis move an automatically placed box down, those of the y axis sideways ({option})", xX == x0 and yX < y0 - 0.05 and yY == y0 and abs(xY - x0) > 0.05, f"default {x0, y0}, long x ticks {xX, yX}, long y ticks {xY, yY}")
check("a box keeps the same distance to the frame from ticks pointing outwards as from those pointing inwards", corner("outwards") == corner("inwards"), f"inwards {corner('inwards')}, outwards {corner('outwards')}")

# the values written at points (points_text) are avoided by automatically placed boxes, upright and tilted ones
values = Project("point_values")
graph = ROOT.TGraph(5)
graph.SetName("graph")
for i, (x, y) in enumerate(((1.0, 1.0), (2.0, 1.0), (3.0, 1.0), (3.5, 5.0), (5.0, 1.0))):
    graph.SetPoint(i, x, y)
values.source("s", {"graph": graph})
for name, angle, lines in (("upright", 0.0, 9), ("tilted", 60.0, 6)):
    plot = S.Plot(name, "values", "1d")
    plot[1].AddData("graph", "s").SetDrawOption(S.points_text).SetTextFormat(".6f").SetTextAngle(angle)
    plot[1]["Y"].SetRange(0.0, 12.0)
    plot[1].AddText(S.top_right, ["wide text here"] * lines)
    values.pm.AddPlot(plot)
valuesRun = values.plot("values")
for name in ("upright", "tilted"):
    pad = valuesRun.pad(name, "values")
    box = next(o for o in pad.GetListOfPrimitives() if o.InheritsFrom("TPaveText"))
    corners = (box.GetX1NDC(), box.GetY1NDC(), box.GetX2NDC(), box.GetY2NDC())
    background = pixels(valuesRun.canvas(name, "values"), lambda obj: not obj.InheritsFrom("TPaveText") and not obj.InheritsFrom("TLatex"))[0]
    written, toPixel = pixels(valuesRun.canvas(name, "values"), lambda obj: not obj.InheritsFrom("TPaveText"))
    (c1, r2), (c2, r1) = toPixel(corners[0], corners[1]), toPixel(corners[2], corners[3])
    ink = written != background
    under = int(ink[int(r1) : int(r2), int(c1) : int(c2)].sum())
    check(f"an automatically placed text beside the values at the points ({name})", ink.any() and under == 0, f"{under} of {int(ink.sum())} pixels of the values under the text")

# automatic boxes in a pad with a box at a position that names data of another pad (its size is known once that pad is drawn): beside it,
# as beside one naming data of its own pad; several such boxes with rows left out and texts after them are all drawn
foreign = Project("foreign_boxes", bases=("1d_2x1",))
falling = ROOT.TH1D("falling", "", 40, 0.0, 4.0)
for b in range(1, 41):
    falling.SetBinContent(b, round(500 * math.exp(-0.1 * b)))
foreign.source("s", {"falling": falling})
FOREIGN = {  # plot: (the box at a position, number of boxes)
    "legend": (lambda pad: pad.AddLegend(0.6, 0.95).AddDataEntry(2, 1), 3),
    "text": (lambda pad: pad.AddText(0.6, 0.95, "N = <entries:1@2>"), 3),
    "legend_row_left_out": (lambda pad: pad.AddLegend(0.6, 0.95).AddDataEntry(2, 7), 3),
}
for name, (add, _) in FOREIGN.items():
    plot = S.Plot(name, "foreign", "1d_2x1")
    plot[1].AddData("falling", "s", "one")
    plot[2].AddData("falling", "s", "two")
    add(plot[1])
    plot[1].AddText(S.top_right, "automatic text")
    plot[1].AddText(S.best_corner, "text in the best corner")
    foreign.pm.AddPlot(plot)
foreignRun = foreign.plot("foreign")
for name, (_, nBoxes) in FOREIGN.items():
    drawn = [(str(o.GetName()), o.GetX1NDC(), o.GetY1NDC(), o.GetX2NDC(), o.GetY2NDC()) for o in foreignRun.pad(name, "foreign").GetListOfPrimitives() if is_box(o)]
    onto = [(a[0], b[0]) for i, a in enumerate(drawn) for b in drawn[:i] if min(a[3], b[3]) > max(a[1], b[1]) and min(a[4], b[4]) > max(a[2], b[2])]
    check(f"automatic boxes beside a {name.split('_')[0]} at a position naming data of another pad ({name})", len(drawn) == nBoxes and not onto, f"{len(drawn)} boxes, overlapping {onto}")
# on an axis too narrow for ROOT to convert to pixels a statistics box has no size to place it by: a program killed when it does not finish
program = f"""import ROOT
from SciRooPlot import *
pm = PlotManager()
pm.AddBasePlot(PlotManager.MakeBasePlot("2d"))
pm.SetOutputDirectory({os.path.join(WORK, "tiny")!r})
pm.AddDataSource("s", ROOT.TH2D("tiny", "", 4, 0.0, 1.0, 4, 1e-310, 2e-310))
plot = Plot("tiny", "g", "2d")
plot[1].AddData("tiny", "s").SetShowStats()
pm.AddPlot(plot)
pm.GeneratePlots("png")"""
try:
    python(program, timeout=60)
    problem = ""
except subprocess.TimeoutExpired:
    problem = "not finished after a minute"
check("a statistics box on an axis of tiny numbers: the placement comes to an end", not problem, problem)

# automatic statistics boxes and images too stay beside a box at a position that names data of another pad
images = Project("foreign_stats", bases=("1d_2x1",))
images.source("s", {"falling": falling})
for name in ("legend", "text"):
    for box in ("stats", "image"):
        plot = S.Plot(f"{name}_{box}", "foreign", "1d_2x1")
        data = plot[1].AddData("falling", "s", "one")
        plot[2].AddData("falling", "s", "two")
        if box == "stats":
            data.SetShowStats()
        else:
            plot[1].AddImage(S.top_right, image).SetWidth(0.13)
        for x in (0.1, 0.4, 0.8):  # along the top of the frame, where both would go
            if name == "legend":
                plot[1].AddLegend(x, 0.95).AddDataEntry(2, 1)
            else:
                plot[1].AddText(x, 0.95, "N = <entries:1@2>")
        images.pm.AddPlot(plot)
imagesRun = images.plot("foreign")
for name in ("legend_stats", "legend_image", "text_stats", "text_image"):
    drawn = [o for o in imagesRun.pad(name, "foreign").GetListOfPrimitives() if is_box(o)]
    corners = [(str(o.GetName()), *((o.GetXlowNDC(), o.GetYlowNDC(), o.GetXlowNDC() + o.GetWNDC(), o.GetYlowNDC() + o.GetHNDC()) if o.InheritsFrom("TPad") else (o.GetX1NDC(), o.GetY1NDC(), o.GetX2NDC(), o.GetY2NDC()))) for o in drawn]
    onto = [(a[0], b[0]) for i, a in enumerate(corners) for b in corners[:i] if min(a[3], b[3]) > max(a[1], b[1]) + 1e-3 and min(a[4], b[4]) > max(a[2], b[2]) + 1e-3]
    check(f"an automatic statistics box or image beside boxes at positions naming data of another pad ({name})", len(corners) == 4 and not onto, f"{corners}, overlapping {onto}")
finish()

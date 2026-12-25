"""Shapes (lines, arrows, vertical and horizontal lines, regions, ellipses, polygons) are drawn as ROOT's TLine, TArrow, TBox, TEllipse and
TPolyLine in their layer: behind the data (right after the frame), after the data (the default) or on top of the boxes. They are not data:
they leave the frame, the numbering, the default colours and the legend of the data as they are. Lines and regions over a whole axis span
the final frame, also a log one; regions and polygons are cut at the frame; positions at or below zero on a log axis are at the frame
edge, as ROOT puts them (warned, but for regions, which then span to the edge); a shape without its default look gets ROOT's line in black,
regions and polygons a translucent fill, ellipses no fill, arrows a head in the colour of their line; set styles are drawn as set (a
polygon with a set line gets its outline as a second TPolyLine right after its fill, a region with a set line option l, in every layer).
Cases: every kind × every layer × a histogram, a graph, a map and a log axis giving the frame × the default or a set look, and the named
cases (lines at the limits of a log axis, positions at or below zero on a log axis, shapes of a base plot and of pad 0, arrow heads, arcs).
In fractions of the pad a vertical or horizontal line beside the frame is drawn there, as a region (not wholly outside of the pad); an ellipse given only a fill alpha
is filled; an ellipse in fractions on a log pad, or rotated, is the ellipse asked for, drawn as the polygon of its perimeter (TEllipse adds its radii in
axis values and rotates in axis units).
Reference: the primitives of the pad and the same plot without the shape.
Covers: shapes in their layers, a line at the limit of a log axis, lines at the edges of the frame and the pad, and the named cases.
"""

import math

from srptest import ROOT, Project, S, captured, cases, check, close, describe, finish

KINDS = {  # kind: drawn class
    "line": "TLine",
    "arrow": "TArrow",
    "vertical_line": "TLine",
    "horizontal_line": "TLine",
    "region": "TBox",
    "region_x": "TBox",
    "region_y": "TBox",
    "ellipse": "TEllipse",
    "polygon": "TPolyLine",
}
LAYERS = ("behind", "default", "top")
FRAMES = ("hist", "graph", "map", "log")


def add_shape(pad, kind, frame):
    """the shape, inside the frame of every frame kind (x 2 to 8, y 2 to 8; a map: 0.2 to 0.8)"""
    s = 0.1 if frame == "map" else 1.0
    return {
        "line": lambda: pad.AddLine((2 * s, 3 * s), (7 * s, 6 * s)),
        "arrow": lambda: pad.AddArrow((6 * s, 7 * s), (4 * s, 5 * s)),
        "vertical_line": lambda: pad.AddVerticalLine(5 * s),
        "horizontal_line": lambda: pad.AddHorizontalLine(4 * s),
        "region": lambda: pad.AddRegion((-5 * s, 3 * s), (3 * s, 50 * s)),  # beyond the frame on the left and on top: cut
        "region_x": lambda: pad.AddRegionX(6 * s, 7 * s),
        "region_y": lambda: pad.AddRegionY(2 * s, 2.5 * s),
        "ellipse": lambda: pad.AddEllipse((5 * s, 5 * s), 1 * s, 0.5 * s),
        "polygon": lambda: pad.AddPolygon([(6 * s, 2 * s), (12 * s, 3 * s), (7 * s, 4 * s)]),  # beyond the frame on the right: cut
    }[kind]()


todo = cases(
    {"kind": list(KINDS), "layer": list(LAYERS), "frame": list(FRAMES), "look": ["default", "set"]},
    named=[{"kind": "region", "layer": "behind", "frame": "hist", "look": "set", "why": "a region behind the data inserted after the frame keeps the option of its outline"}],
)

p = Project("shapes")
h = ROOT.TH1D("h", "", 10, 0.0, 10.0)
m = ROOT.TH2D("m", "", 10, 0.0, 1.0, 10, 0.0, 1.0)
g = ROOT.TGraphErrors(9)
for b in range(1, 11):
    h.SetBinContent(b, b)
    h.SetBinError(b, 0.1)
    for c in range(1, 11):
        m.SetBinContent(b, c, b + c)
for k in range(9):
    g.SetPoint(k, k + 1.0, k + 1.0)
    g.SetPointError(k, 0.0, 0.1)
p.source("s", {"h": h, "m": m, "g": g})


def frame_plot(name, group, frame):
    plot = S.Plot(name, group, "2d" if frame == "map" else "1d")
    pad = plot[1]
    pad.AddData({"hist": "h", "log": "h", "graph": "g", "map": "m"}[frame], "s", "data")
    if frame == "map":
        pad["X"].SetRange(0.1, 0.9)
        pad["Y"].SetRange(0.1, 0.9)
    else:
        pad["X"].SetRange(1.0, 9.0)
        pad["Y"].SetRange(1.0, 9.0)
    if frame == "log":
        pad["Y"].SetLog()
    pad.AddLegend(0.05, 0.95).SetPadCoordinates()
    return plot


for frame in FRAMES:
    p.pm.AddPlot(frame_plot(f"plain_{frame}", "shapes", frame))
for i, case in enumerate(todo):
    plot = frame_plot(f"s{i}", "shapes", case["frame"])
    shape = add_shape(plot[1], case["kind"], case["frame"])
    if case["layer"] == "behind":
        shape.SetBehindData()
    elif case["layer"] == "top":
        shape.SetOnTop()
    if case["look"] == "set":
        shape.SetLine(ROOT.kDashed, 3.0, ROOT.kRed + 1).SetFill(3004, ROOT.kBlue + 1)
    p.pm.AddPlot(plot)

# named cases
plot = S.Plot("log_limits", "named", "1d")
plot[1].AddData("h", "s")
plot[1]["Y"].SetLog()
plot[1]["Y"].SetRange(0.2, 200.0)
plot[1].AddHorizontalLine(0.2)
plot[1].AddHorizontalLine(200.0)
p.pm.AddPlot(plot)
plot = S.Plot("flat_region", "named", "1d")
plot[1].AddData("h", "s")
plot[1].AddRegionX(5.0, 5.0)
p.pm.AddPlot(plot)
plot = S.Plot("log_not_positive", "named", "1d")
plot[1].AddData("h", "s")
plot[1]["Y"].SetLog()
plot[1].AddRegion((2.0, -5.0), (3.0, 5.0))  # below zero: starts at the frame
plot[1].AddHorizontalLine(-1.0)  # no position on the axis: at the frame edge, warned
plot[1].AddPolygon([(4.0, 0.01), (6.0, 0.01), (5.0, 5.0)])  # below the frame: cut at its lower edge
plot[1].AddPolygon([(7.0, -1.0), (8.0, -1.0), (7.5, 5.0)])  # points with no position on the axis: at the frame edge, warned
plot[1].AddRegion((3.0, 5.0), (2.0, -5.0))  # the corner below zero given second: the same region
plot[1].AddRegionY(5.0, -1.0)  # the end below zero given second: from the frame up to 5
p.pm.AddPlot(plot)
base = S.PlotManager.MakeBasePlot("1d")
base.SetName("1d_with_shape")
base[1].AddHorizontalLine(5.0)
p.pm.AddBasePlot(base)
plot = S.Plot("from_base", "named", "1d_with_shape")
plot[1].AddData("h", "s")
p.pm.AddPlot(plot)
plot = S.Plot("pad0", "named", "1d")
plot[1].AddData("h", "s")
plot[0].AddVerticalLine(5.0)
_, pad0Said = captured(lambda: p.pm.AddPlot(plot))
plot = S.Plot("styles", "named", "1d")
plot[1].AddData("h", "s")
plot[1].AddArrow((2.0, 2.0), (4.0, 4.0)).SetArrowHead("<|>").SetArrowSize(0.05).SetLine(ROOT.kSolid, 3.0, ROOT.kBlue + 1)
plot[1].AddEllipse((5.0, 5.0), 1.0, 2.0).SetArc(0.0, 180.0).SetRotation(30.0)
plot[1].AddRegionX(6.0, 7.0).SetLine(ROOT.kDashed, 1.0, ROOT.kBlack)
p.pm.AddPlot(plot)
plot = S.Plot("polygon_too_few", "named", "1d")
plot[1].AddData("h", "s")
_, tooFewSaid = captured(lambda: plot[1].AddPolygon([(2.0, 2.0), (3.0, 3.0)]))
p.pm.AddPlot(plot)

run = p.plot()
check("the plots are made without errors", not run.errors(), " | ".join(run.errors()[:3]))
SHAPE_CLASSES = ("TLine", "TArrow", "TBox", "TEllipse", "TPolyLine")


def shapes_of(prims, plain):
    """the shapes among the primitives of a pad: not the lines of the frame of a map, which the plain plot has too"""

    def key(o):
        return (o.ClassName(), *(round(getattr(o, f)(), 9) for f in ("GetX1", "GetY1", "GetX2", "GetY2"))) if o.ClassName() == "TLine" else None

    frameLines = {key(o) for o in plain if key(o)}
    return [k for k, o in enumerate(prims) if o.ClassName() in SHAPE_CLASSES and key(o) not in frameLines]


for i, case in enumerate(todo):
    name, kind, frame = f"s{i}", case["kind"], case["frame"]
    what = describe(case)
    padObj = run.pad(name, "shapes")
    plain = run.pad(f"plain_{frame}", "shapes")
    if not padObj or not plain:
        check(f"{what}: the plot is made", False, " | ".join(run.messages(name, "shapes")))
        continue
    prims = list(padObj.GetListOfPrimitives())
    links, lnk = [], padObj.GetListOfPrimitives().FirstLink()
    while lnk:
        links.append(str(lnk.GetOption()))
        lnk = lnk.Next()
    found = shapes_of(prims, list(plain.GetListOfPrimitives()))
    cls = KINDS[kind]
    drawn = [prims[k] for k in found]
    outlined = kind == "polygon" and case["look"] == "set"  # a polygon with a line set: its fill, right after it its outline
    check(f"{what}: drawn as {'a filled and an open' if outlined else 'one'} {cls}", [o.ClassName() for o in drawn] == [cls] * (1 + outlined), f"{[o.ClassName() for o in drawn]}")
    if len(drawn) != 1 + outlined:
        continue
    shape, where = drawn[0], found[0]
    outline = drawn[-1]
    if kind.startswith("region"):
        expected = "l" if case["look"] == "set" else ""
        check(f"{what}: {'outlined' if expected else 'not outlined'} (option {expected!r})", links[where] == expected, f"{links[where]!r}")
    if outlined:
        points = lambda o: [(o.GetX()[k], o.GetY()[k]) for k in range(o.GetN())]  # noqa: E731
        check(f"{what}: the outline right after the fill, on its points", found[1] == where + 1 and points(outline) == points(shape) and shape.GetOption() == "f" and outline.GetOption() == "", f"{found} {shape.GetOption()!r} {outline.GetOption()!r}")
    names = [o.GetName() for o in prims]
    frameHist = names.index("axis_hist_pad_1") if "axis_hist_pad_1" in names else -1
    data = [k for k, n in enumerate(names) if n[:1].isdigit()]
    boxes = [k for k, o in enumerate(prims) if o.InheritsFrom("TLegend")]
    layer = case["layer"]
    if layer == "behind":
        ok = bool(data) and frameHist < where < min(data)
    elif layer == "default":
        ok = bool(data and boxes) and max(data) < where < min(boxes)
    else:
        ok = bool(boxes) and where > max(boxes)
    check(f"{what}: drawn in its layer", ok and data and boxes, f"order {[(k, o.ClassName(), o.GetName()) for k, o in enumerate(prims)]}")
    frameOf = lambda q: (q.GetUxmin(), q.GetUxmax(), q.GetUymin(), q.GetUymax())  # noqa: E731
    check(f"{what}: the frame is that of the plot without the shape", all(close(a, b) for a, b in zip(frameOf(padObj), frameOf(plain))), f"{frameOf(padObj)} vs {frameOf(plain)}")
    dataHere, dataPlain = [prims[k] for k in data], [o for o in plain.GetListOfPrimitives() if o.GetName()[:1].isdigit()]
    same = len(dataHere) == 1 and dataHere[0].GetName().startswith("1:") and dataHere[0].GetLineColor() == dataPlain[0].GetLineColor()
    check(f"{what}: the data keeps its number and colour", same, f"{[o.GetName() for o in dataHere]}")
    legend = prims[boxes[0]] if boxes else None
    check(f"{what}: the legend has only the row of the data", legend is not None and legend.GetListOfPrimitives().GetSize() == 1)
    # spanning the final frame (pad coordinates: log10 on a log axis), cut at it
    x1, x2, y1, y2 = frameOf(padObj)
    toPad = lambda v, logAxis: math.log10(v) if logAxis and v > 0 else v  # noqa: E731
    logY = padObj.GetLogy()
    if kind in ("vertical_line", "region_x"):
        check(f"{what}: over the height of the frame", close(toPad(shape.GetY1(), logY), y1, 1e-6) and close(toPad(shape.GetY2(), logY), y2, 1e-6), f"{shape.GetY1()}, {shape.GetY2()} vs {y1}, {y2}")
    if kind in ("horizontal_line", "region_y"):
        check(f"{what}: over the width of the frame", close(shape.GetX1(), x1, 1e-6) and close(shape.GetX2(), x2, 1e-6), f"{shape.GetX1()}, {shape.GetX2()} vs {x1}, {x2}")
    if kind == "region":
        check(f"{what}: cut at the frame", close(shape.GetX1(), x1, 1e-6) and close(toPad(shape.GetY2(), logY), y2, 1e-6), f"x1 {shape.GetX1()} y2 {shape.GetY2()} vs {x1}, {y2}")
    if kind == "polygon":
        xs = [shape.GetX()[k] for k in range(shape.GetN())]
        check(f"{what}: cut at the frame and closed", max(xs) <= x2 + 1e-9 and any(close(x, x2, 1e-6) for x in xs) and xs[0] == xs[-1], f"{xs} frame up to {x2}")
    # the look
    if case["look"] == "set":
        line = (outline.GetLineStyle(), outline.GetLineWidth(), outline.GetLineColor()) == (ROOT.kDashed, 3, ROOT.kRed + 1)
        filled = kind in ("region", "region_x", "region_y", "polygon", "ellipse")
        fill = not filled or (shape.GetFillStyle(), shape.GetFillColor()) == (3004, ROOT.kBlue + 1)
        check(f"{what}: drawn with the line and fill set", line and fill, f"line {(outline.GetLineStyle(), outline.GetLineWidth(), outline.GetLineColor())}" + (f" fill {(shape.GetFillStyle(), shape.GetFillColor())}" if filled else ""))
    elif kind in ("region", "region_x", "region_y", "polygon"):
        alpha = ROOT.gROOT.GetColor(shape.GetFillColor()).GetAlpha()
        check(f"{what}: a translucent fill", shape.GetFillStyle() == 1001 and alpha < 0.5, f"style {shape.GetFillStyle()} alpha {alpha}")
    elif kind == "ellipse":
        check(f"{what}: open, a black line", shape.GetFillStyle() == 0 and shape.GetLineColor() == ROOT.kBlack, f"fill {shape.GetFillStyle()} line {shape.GetLineColor()}")
    elif kind == "arrow":
        check(f"{what}: a black line with a head in its colour", shape.GetLineColor() == ROOT.kBlack and shape.GetFillColor() == shape.GetLineColor() and shape.GetOption() == "|>", f"{shape.GetLineColor()} {shape.GetFillColor()} {shape.GetOption()!r}")
    else:
        check(f"{what}: a black line", shape.GetLineColor() == ROOT.kBlack, f"{shape.GetLineColor()}")

prims = lambda name: list(run.pad(name, "named").GetListOfPrimitives()) if run.pad(name, "named") else []  # noqa: E731
of = lambda name, cls: [o for o in prims(name) if o.ClassName() == cls]  # noqa: E731
said = [m for m in run.messages("flat_region", "named") if "is not drawn" in m]
check("a region between equal limits inside the frame is not drawn for having no width", len(said) == 1 and "it has no width or height" in said[0], " | ".join(said))
padObj = run.pad("log_limits", "named")
lines = of("log_limits", "TLine")
check("lines at both limits of a log axis are drawn", len(lines) == 2 and not any("outside of the frame" in m for m in run.messages("log_limits", "named")), f"{len(lines)} lines")
padObj = run.pad("log_not_positive", "named")
regions, polys = of("log_not_positive", "TBox"), of("log_not_positive", "TPolyLine")
y1 = 10 ** padObj.GetUymin() if padObj else None
check(
    "log y: a region below zero starts at the frame, whichever corner is below zero",
    len(regions) == 3 and all(close(b.GetY1(), y1, 1e-6) and close(b.GetY2(), 5.0) for b in regions) and close(regions[0].GetX1(), regions[1].GetX1()) and close(regions[0].GetX2(), regions[1].GetX2()),
    f"{[(b.GetX1(), b.GetX2(), b.GetY1(), b.GetY2()) for b in regions]} frame from {y1}",
)
check("log y: a polygon below zero is cut at the lower edge of the frame", len(polys) == 2 and close(min(polys[0].GetY()[k] for k in range(polys[0].GetN())), y1, 1e-6))
messages = run.messages("log_not_positive", "named")
edge = "is put at the edge of the frame where a position is at or below zero: a log axis has no position for it"
lines = of("log_not_positive", "TLine")
check("log y: a line at or below zero is at the lower edge of the frame, warned", len(lines) == 1 and close(lines[0].GetY1(), y1, 1e-6) and any(f"Plot log_not_positive from group named: The horizontal line 1 of pad 1 {edge}" in m for m in messages), " | ".join(messages))
corners = sorted(polys[1].GetY()[k] for k in range(polys[1].GetN())) if len(polys) == 2 else []
check("log y: polygon points at or below zero are at the lower edge of the frame, warned", corners[:2] and all(close(c, y1, 1e-6) for c in corners[:2]) and any(f"Plot log_not_positive from group named: The polygon 2 of pad 1 {edge}" in m for m in messages), " | ".join(messages))
check("log y: regions reaching below zero are not warned about", not any("region" in m and edge in m for m in messages), " | ".join(messages))
check("a shape of the base plot is drawn", len([o for o in of("from_base", "TLine") if close(o.GetY1(), 5.0)]) == 1)
check("shapes of pad 0 are not drawn, warned when the plot is added", not of("pad0", "TLine") and "shapes added to pad 0 are not drawn" in pad0Said, pad0Said)
arrows, ellipses, boxes = of("styles", "TArrow"), of("styles", "TEllipse"), of("styles", "TBox")
check("an arrow with its head, size and line", arrows and arrows[0].GetOption() == "<|>" and close(arrows[0].GetArrowSize(), 0.05, 1e-6) and arrows[0].GetLineColor() == ROOT.kBlue + 1 and arrows[0].GetLineWidth() == 3)
check("an ellipse with its arc and rotation", ellipses and (ellipses[0].GetPhimin(), ellipses[0].GetPhimax(), ellipses[0].GetTheta()) == (0.0, 180.0, 30.0))
lnk = run.pad("styles", "named").GetListOfPrimitives().FirstLink() if run.pad("styles", "named") else None
options = []
while lnk:
    if lnk.GetObject().ClassName() == "TBox":
        options.append(str(lnk.GetOption()))
    lnk = lnk.Next()
check("a region with a line set gets its outline", boxes and boxes[0].GetLineStyle() == ROOT.kDashed and options == ["l"], f"{options}")
check("a polygon of fewer than three points is not drawn, reported when it is added", not of("polygon_too_few", "TPolyLine") and "Polygon with 2 points: it needs at least three" in tooFewSaid, tooFewSaid)
# in fractions of the pad lines and regions may lie beside the frame; a fill alpha alone fills an ellipse
q = Project("shapes_beside")
q.source("s", {"h": h})
plot = S.Plot("beside", "beside", "1d")
plot[1].AddData("h", "s")
plot[1].AddVerticalLine(0.05).SetPadCoordinates()
plot[1].AddRegionX(0.0, 0.08).SetPadCoordinates()
plot[1].AddEllipse((5.0, 0.5), 1.0, 0.2).SetFillAlpha(0.5)
q.pm.AddPlot(plot)
# an ellipse in fractions of the frame on a log pad: the ellipse asked for, as the polygon of its perimeter (an arc as a sector)
plot = S.Plot("log_ellipse", "beside", "1d")
plot[1].AddData("h", "s")
plot[1]["X"].SetLog()
plot[1]["Y"].SetLog()
plot[1].AddEllipse((0.5, 0.5), 0.2, 0.1).SetFrameCoordinates()
plot[1].AddEllipse((0.5, 0.5), 0.2, 0.1).SetFrameCoordinates().SetArc(0.0, 90.0)
q.pm.AddPlot(plot)
# rotated ellipses in fractions of the frame, on a log and a linear pad: rotated in pixels, so they keep their shape (a quarter turn makes
# the radius along x of the frame width the one along y)
for name, log in (("rotated_log", True), ("rotated_linear", False)):
    plot = S.Plot(name, "beside", "1d")
    plot[1].AddData("h", "s")
    plot[1]["Y"].SetLog(log)
    plot[1].AddEllipse((0.5, 0.5), 0.2, 0.05).SetFrameCoordinates().SetRotation(90.0)
    q.pm.AddPlot(plot)
# wholly outside of the pad: not drawn, one warning each
plot = S.Plot("outside_pad", "beside", "1d")
plot[1].AddData("h", "s")
plot[1].AddVerticalLine(1.5).SetPadCoordinates()
plot[1].AddHorizontalLine(-0.3).SetPadCoordinates()
plot[1].AddRegionX(1.2, 1.4).SetPadCoordinates()
q.pm.AddPlot(plot)
besideRun = q.plot("beside")
lines = [o for o, _ in besideRun.links("beside", "beside") if o.ClassName() == "TLine"]
padObj = besideRun.pad("beside", "beside")
check("a vertical line in fractions of the pad beside the frame is drawn there", len(lines) == 1 and padObj and lines[0].GetX1() < padObj.GetUxmin(), " | ".join(besideRun.messages("beside", "beside")))
outside = [o for o, _ in besideRun.links("outside_pad", "beside") if o.ClassName() in ("TLine", "TBox")]
outsideSaid = [m for m in besideRun.messages("outside_pad", "beside") if "is not drawn" in m and "outside of the pad" in m]
check("lines and regions in fractions of the pad wholly outside of it are not drawn, one warning each", not outside and len(outsideSaid) == 3, " | ".join(besideRun.messages("outside_pad", "beside")))
ellipses = [o for o, _ in besideRun.links("beside", "beside") if o.ClassName() == "TEllipse"]
check("an ellipse given only a fill alpha is filled", len(ellipses) == 1 and ellipses[0].GetFillStyle() == 1001, f"{[e.GetFillStyle() for e in ellipses]}")
logPad = besideRun.pad("log_ellipse", "beside")
polygons = [o for o, _ in besideRun.links("log_ellipse", "beside") if o.ClassName() == "TPolyLine"]


def frame_extent(polygon):
    """the extent of a polygon in fractions of the frame (pad coordinates are log10 of the values)"""
    xs = [math.log10(polygon.GetX()[i]) for i in range(polygon.GetN())]
    ys = [math.log10(polygon.GetY()[i]) for i in range(polygon.GetN())]
    fx = [(x - logPad.GetUxmin()) / (logPad.GetUxmax() - logPad.GetUxmin()) for x in xs]
    fy = [(y - logPad.GetUymin()) / (logPad.GetUymax() - logPad.GetUymin()) for y in ys]
    return [round(v, 3) for v in (min(fx), max(fx), min(fy), max(fy))]


extents = [frame_extent(o) for o in polygons] if logPad else []
check(
    "an ellipse in fractions of the frame on a log pad: the ellipse asked for (fill and outline), an arc as a sector",
    len(polygons) == 4 and extents[0] == extents[1] == [0.3, 0.7, 0.4, 0.6] and extents[2] == extents[3] == [0.5, 0.7, 0.5, 0.6] and not [m for m in besideRun.messages("log_ellipse", "beside") if "distorted" in m],
    f"{extents} | {' | '.join(besideRun.messages('log_ellipse', 'beside'))}",
)
for name in ("rotated_log", "rotated_linear"):
    rotPad = besideRun.pad(name, "beside")
    rotated = [o for o, _ in besideRun.links(name, "beside") if o.ClassName() == "TPolyLine"]
    extent = []
    if rotPad and rotated:
        logY = rotPad.GetLogy()
        xs = [rotated[0].GetX()[i] for i in range(rotated[0].GetN())]
        ys = [math.log10(rotated[0].GetY()[i]) if logY else rotated[0].GetY()[i] for i in range(rotated[0].GetN())]
        # half the extent in pixels of the frame, from the pad's pixel size
        width = rotPad.GetAbsWNDC() * rotPad.GetWw() / (rotPad.GetX2() - rotPad.GetX1())
        height = rotPad.GetAbsHNDC() * rotPad.GetWh() / (rotPad.GetY2() - rotPad.GetY1())
        frameW = (rotPad.GetUxmax() - rotPad.GetUxmin()) * width
        frameH = (rotPad.GetUymax() - rotPad.GetUymin()) * height
        extent = [0.5 * (max(xs) - min(xs)) * width, 0.5 * (max(ys) - min(ys)) * height, 0.05 * frameH, 0.2 * frameW]
    check(
        f"a rotated ellipse in fractions of the frame ({'log' if 'log' in name else 'linear'} pad): rotated in pixels, its shape kept",
        len(extent) == 4 and abs(extent[0] - extent[2]) < 0.02 * extent[2] and abs(extent[1] - extent[3]) < 0.02 * extent[3],
        f"half extents in pixels {extent[:2]}, expected {extent[2:]}",
    )
# lines at the edges of the frame (frame coordinates 0 and 1) and of the pad (pad coordinates 0 and 1), over many axis ranges: drawn
edgeRanges = [(0.37 * i, 3.0 + 1.13 * i + 0.01 * i * i) for i in range(40)]
e = Project("shapes_edges")
e.source("s", {"h": h})
for i, (lo, hi) in enumerate(edgeRanges):
    plot = S.Plot(f"edges{i}", "edges", "1d")
    plot[1].AddData("h", "s")
    plot[1]["X"].SetRange(lo, hi)
    plot[1]["Y"].SetRange(0.1 * i, 2.0 + 0.7 * i)
    for edge in (0.0, 1.0):
        plot[1].AddVerticalLine(edge).SetFrameCoordinates()
        plot[1].AddHorizontalLine(edge).SetFrameCoordinates()
        plot[1].AddVerticalLine(edge).SetPadCoordinates()
        plot[1].AddHorizontalLine(edge).SetPadCoordinates()
    e.pm.AddPlot(plot)
edgesRun = e.plot("edges")
undrawn = [f"{lo:g}..{hi:g}" for i, (lo, hi) in enumerate(edgeRanges) if len([o for o, _ in edgesRun.links(f"edges{i}", "edges") if o.ClassName() == "TLine"]) != 8]
check("lines at the edges of the frame and of the pad are drawn, for every axis range", not undrawn, f"{len(undrawn)} ranges: {undrawn[:5]} " + " | ".join(edgesRun.warnings()[:2]))
finish()

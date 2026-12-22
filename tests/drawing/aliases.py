"""Every drawing option alias on every data kind is drawn with the ROOT option of the documented alias table (docs/skill: drawing-options.md),
without ROOT errors, and the drawn data paints something: the colour scale (the Z of COLZ, LEGO2Z, ...) is drawn by the frame, not by the data;
an alias marked as drawn as the other type converts histograms to graphs and graphs to histograms; an alias neither 1d type can draw gives one
warning and draws histograms and graphs as without a drawing option (other types with ROOT's default), as do a graph that cannot be made a
histogram (points at one x) and error bands, boxes and brackets of a graph without errors.
Documented adjustments: polar graphs draw the error bars of the points aliases with E and fill area with F on their grid, 2d graphs with errors add ERR, a TH2Poly is drawn
flat (col, colz) with a warning instead of lego, surf, polar, boxes, contours, candles and violins, and the frame of a 3d view is an empty lego plot
(no surface), keeping POL. area without a fill paints what line paints; area of a histogram with a fill paints what area of the graph
through its bin centres paints, also with bins below or above the frame (an empty bin on a log axis, a y range cutting the data).
The drawn data carries the name of the input.
Covers: colz_text, clamped maps, 3d histograms, functions, 2d functions, 2d graphs, TH2Poly drawn flat,
frame of 3d views, error bars of polar graphs, frame of 2d graphs drawn in 3d, and a TEfficiency drawn
under the name ROOT gives the graph or histogram it makes; data that painted nothing: a graph or a histogram without stored errors drawn
with a 2d alias, a graph with points at one x drawn as a histogram, error bands and brackets of a graph without errors, boxes, contours and
candles of a TH2Poly; lines down to zero at both ends of area of a graph; the steps of a histogram keeping its style with a fill colour
filled by every alias that fills them; area of a histogram without its fill once a bin lay beyond the frame.
Hostile data (no entries or points, a single one, a NaN value): every alias on every kind drawn as on plain data, without ROOT errors; where
the alias falls back to the drawing without option, that of the same data (the default rule decides by the data: an empty histogram has
no errors, a single point is drawn as a point); data without points, also a histogram drawn as a graph, is not drawn, but for the
clipped aliases of a histogram (the steps or curve ROOT draws, cut at the frame: an empty histogram has them at zero) and a histogram with
Poisson errors (ROOT draws the upper error of every empty bin).
"""

import re

from srptest import (
    ALIASES,
    DATA_KINDS,
    ROOT,
    Project,
    S,
    add_data,
    python,
    alias_table,
    base_of,
    cases,
    check,
    data_name,
    data_objects,
    describe,
    drawn_type,
    finish,
    has_variant,
    in_chunks,
    is_data,
    message_name,
    no_scale,
    per_error_set,
    pixels,
    rgba,
    source_of,
)

TABLE = alias_table()
REPRESENTATIVE = ("hist", "graph_errors", "hist2d", "graph2d_errors")  # every alias in the fast run
FLAT_ONLY = ("lego", "surf", "polar", "box", "cont", "candle", "violin")  # aliases a TH2Poly is drawn flat (and cartesian) for
NEED_ERRORS = ("band", "band_smooth", "boxes_nomarkers", "brackets")  # aliases that draw only the errors of a graph
NOT_POLAR = ("bars", "band", "band_smooth", "boxes", "boxes_nomarkers", "brackets")  # aliases ROOT does not draw on a polar grid
VARIANTS = ("empty", "single", "nan")  # hostile data: no entries or points, one, a NaN value


def without_errors(variant):
    """the graph kinds that have no errors in a variant"""
    return tuple(k for k, obj in data_objects(variant).items() if obj.InheritsFrom("TGraph") and not any(obj.GetErrorX(i) > 0 or obj.GetErrorY(i) > 0 for i in range(obj.GetN())))


WITHOUT_ERRORS = {variant: without_errors(variant) for variant in ("normal", *VARIANTS)}


def area_1d(case):
    """a case of area of cartesian 1d data, which is also drawn as area and as line in one frame (that of area spans zero, without the x errors);
    area of a polar graph is drawn on its polar grid"""
    return case["alias"] == "area" and DATA_KINDS[case["kind"]][0] == 1 and "polar" not in DATA_KINDS[case["kind"]][2]


def expected(kind, alias, variant="normal"):
    """(type the data is drawn as, None if the alias is not available, "default" if drawn as without a drawing option; option of the data;
    frame draws a colour scale; warnings)"""
    kindType = drawn_type(kind)
    entry = TABLE[alias][kindType]
    if entry == "-":
        return ("default" if kindType in ("hist1d", "graph") else None), "", False, 1
    if (kind in WITHOUT_ERRORS[variant] and alias in NEED_ERRORS) or (DATA_KINDS[kind][1] == "TGraphPolar" and alias in NOT_POLAR):
        return "default", "", False, 1
    drawnType = entry if entry in ("graph", "hist1d") else kindType
    opt = TABLE[alias][drawnType]
    warnings = 0
    if DATA_KINDS[kind][2] >= {"polygons"} and any(word in alias for word in FLAT_ONLY):
        opt, warnings = "COLZ" if "Z" in opt.split()[0] else "COL", 1
    data = no_scale(opt)
    if alias.startswith("points") and DATA_KINDS[kind][1] == "TGraphPolar":
        data += " E"
    if alias in ("points", "points_col", "points_colz") and DATA_KINDS[kind][1] in ("TGraph2DErrors", "TGraph2DAsymmErrors"):
        data += " ERR"
    if kind == "hist_poisson" and variant in ("empty", "zeros") and data in ("E5", "E6"):
        data = "E"  # bands without filled bins but with errors (Poisson errors of empty bins) fail in ROOT: drawn with E, also painting nothing
    return drawnType, data, opt != no_scale(opt), warnings


todo = cases(
    {"kind": list(DATA_KINDS), "alias": ALIASES},
    always=lambda c: c["kind"] in REPRESENTATIVE,
    named=[
        {"kind": "hist2d", "alias": "colz_text", "why": "colz with text"},
        {"kind": "hist3d", "alias": "iso", "why": "iso of a 3d histogram"},
        {"kind": "tf1", "alias": "area", "why": "area of a function"},
        {"kind": "graph2d_errors", "alias": "points_col", "why": "coloured points of a 2d graph with errors"},
        {"kind": "hist2poly", "alias": "lego_colz", "why": "a TH2Poly drawn flat for lego"},
        {"kind": "hist2d", "alias": "surf_col", "why": "the frame of a 3d view is an empty lego"},
        {"kind": "graph_polar", "alias": "points", "why": "polar legend rows show error bars only with e"},
        {"kind": "graph2d", "alias": "triangles", "why": "the frame of a 2d graph drawn as triangles is an empty lego"},
        {"kind": "efficiency", "alias": "points", "why": "drawn as eff_graph"},
        {"kind": "efficiency2d", "alias": "colz", "why": "drawn as eff_histo"},
        {"kind": "hist_counts", "alias": "col", "why": "a histogram without stored errors drawn with a 2d alias"},
        {"kind": "graph", "alias": "colz", "why": "a graph drawn with a 2d alias"},
        {"kind": "graph", "alias": "band", "why": "an error band of a graph without errors"},
        {"kind": "graph", "alias": "brackets", "why": "brackets of a graph without errors"},
        {"kind": "graph", "alias": "area", "why": "area of a graph without a fill"},
        {"kind": "hist2poly", "alias": "box", "why": "boxes of a TH2Poly drawn flat"},
        {"kind": "hist2poly", "alias": "candle", "why": "candles of a TH2Poly drawn flat"},
        {"kind": "hist2poly", "alias": "cont_colz", "why": "contours of a TH2Poly drawn flat"},
        {"kind": "graph_asymm", "alias": "text", "why": "a graph with asymmetric errors written as values (no errors shown)"},
        {"kind": "graph_polar", "alias": "band", "why": "a band of a polar graph, which ROOT does not draw on its grid"},
        {"kind": "graph_polar", "alias": "bars", "why": "bars of a polar graph, which ROOT draws cartesian"},
    ],
)
KEPT_FILL = ("hist", "hist_open", "hist_open_clipped")  # aliases filling the steps, drawn on a histogram keeping its input's style

p = Project("aliases")
p.inputs(("normal", *VARIANTS))
for i, case in enumerate(todo):
    plot = S.Plot(f"c{i}", "aliases", base_of(case["kind"]))
    add_data(plot[1], case["kind"]).SetDrawOption(getattr(S, case["alias"]))
    p.pm.AddPlot(plot)
    if area_1d(case):
        for alias in ("area", "line"):
            plot = S.Plot(f"c{i}_{alias}", "aliases", base_of(case["kind"]))
            add_data(plot[1], case["kind"]).SetDrawOption(getattr(S, alias))
            if "labels" not in DATA_KINDS[case["kind"]][2]:  # an axis with bin labels cannot be widened (warned)
                plot[1]["X"].SetRange(0.0, 11.0)
            plot[1]["Y"].SetRange(-1.0, 10.0)
            p.pm.AddPlot(plot)
for kind in {c["kind"] for c in todo if expected(c["kind"], c["alias"])[0] == "default"}:  # the data drawn without a drawing option
    plot = S.Plot(f"default_{kind}", "aliases", base_of(kind))
    add_data(plot[1], kind)
    p.pm.AddPlot(plot)
# a graph with two points at one x has no bins: drawn as without a drawing option, one warning naming why
repeated = ROOT.TGraph(3)
for i, x in enumerate((1.0, 1.0, 2.0)):
    repeated.SetPoint(i, x, 1.0 + i)
repeated.SetName("repeated")
p.source("repeated_x", {"repeated": repeated})
REPEATED = ("hist", "hist_clipped")
for alias in REPEATED:
    plot = S.Plot(f"repeated_{alias}", "aliases", "1d")
    plot[1].AddData("repeated", "repeated_x")
    plot[1].AddData("repeated", "repeated_x").SetDrawOption(getattr(S, alias))
    p.pm.AddPlot(plot)
# a histogram keeping its input's style (no fill) with a fill colour set but no fill style: every alias filling the steps fills them
for alias in KEPT_FILL:
    plot = S.Plot(f"kept_fill_{alias}", "aliases", "1d")
    add_data(plot[1], "hist").SetKeepInputStyle().SetFillColor(ROOT.kOrange).SetDrawOption(getattr(S, alias))
    p.pm.AddPlot(plot)
# area of a histogram with a fill in frames that cut it: name: (bin contents, y range, log y); the graph through the bin centres is the reference
CUT_AREAS = {
    "all_bins_inside": ((1, 2, 5, 50, 500, 20, 4, 3, 2, 1), (0.0, 600.0), False),
    "empty_bins_on_log": ((0, 0, 5, 50, 500, 20, 0, 3, 0, 0), (1.5, 1000.0), True),
    "bins_below_the_frame": ((1, 2, 5, 50, 500, 20, 4, 3, 2, 1), (10.0, 600.0), False),
    "bins_above_the_frame": ((1, 2, 5, 50, 500, 20, 4, 3, 2, 1), (0.0, 100.0), False),
    "bins_below_a_log_frame": ((1, 2, 5, 50, 500, 20, 4, 3, 2, 1), (3.0, 1000.0), True),
}
AREA_FILL = ROOT.kAzure - 9
cutAreas = {}
for name, (contents, _, _) in CUT_AREAS.items():
    cutAreas[f"hist_{name}"] = ROOT.TH1D(f"hist_{name}", "", len(contents), 0.0, float(len(contents)))
    cutAreas[f"graph_{name}"] = ROOT.TGraph(len(contents))
    cutAreas[f"graph_{name}"].SetName(f"graph_{name}")
    for i, content in enumerate(contents):
        cutAreas[f"hist_{name}"].SetBinContent(i + 1, content)
        cutAreas[f"graph_{name}"].SetPoint(i, i + 0.5, content)
p.source("cut_areas", cutAreas)
for name, (contents, rangeY, logY) in CUT_AREAS.items():
    for kind in ("hist", "graph"):
        plot = S.Plot(f"cut_area_{kind}_{name}", "aliases", "1d")
        plot[1].AddData(f"{kind}_{name}", "cut_areas").SetDrawOption(S.area).SetFill(1001, AREA_FILL)
        plot[1]["X"].SetRange(0.0, float(len(contents)))
        plot[1]["Y"].SetRange(*rangeY)
        if logY:
            plot[1]["Y"].SetLog()
        p.pm.AddPlot(plot)
# area of a polar graph with a fill: the polygon through its points, filled on the polar grid (ROOT's F)
plot = S.Plot("polar_area", "aliases", base_of("graph_polar"))
add_data(plot[1], "graph_polar").SetDrawOption(S.area).SetFill(1001, ROOT.kOrange)
p.pm.AddPlot(plot)
# a log axis of a pad with a polar graph: ignored with a warning
plot = S.Plot("polar_log", "aliases", base_of("graph_polar"))
add_data(plot[1], "graph_polar")
plot[1]["X"].SetLog()
p.pm.AddPlot(plot)
# hostile data: every alias on every kind with no entries or points, a single one, a NaN value
variantCases = cases({"kind": list(DATA_KINDS), "alias": ALIASES, "variant": list(VARIANTS)}, valid=lambda c: has_variant(c["kind"], c["variant"]))
for i, case in enumerate(variantCases):
    plot = S.Plot(f"v{i}", "variants", base_of(case["kind"]))
    add_data(plot[1], case["kind"], source_of(case["variant"]), case["variant"]).SetDrawOption(getattr(S, case["alias"]))
    p.pm.AddPlot(plot)
for kind, variant in {(c["kind"], c["variant"]) for c in variantCases if expected(c["kind"], c["alias"], c["variant"])[0] == "default"}:
    plot = S.Plot(f"default_{kind}_{variant}", "variants", base_of(kind))
    add_data(plot[1], kind, source_of(variant), variant)
    p.pm.AddPlot(plot)
run = p.plot("aliases")

warned = {}
for line in run.warnings() + run.hints("has no errors to draw"):  # a graph drawn without the errors it lacks: a hint, the plot shows it
    m = re.search(r"Drawing option (\w+) is not available for|has no errors to draw with drawing option (\w+)", line)
    if m:
        warned.setdefault(m.group(1) or m.group(2), []).append(line)
for i, case in enumerate(todo):
    what = describe(case)
    kind, alias = case["kind"], case["alias"]
    drawn = run.drawn(f"c{i}", "aliases")
    if not drawn:
        check(f"plot made: {what}", False, " | ".join(run.errors()[:2]))
        continue
    drawnType, data, scale, nWarnings = expected(kind, alias)
    obj, opt = drawn[0]
    if drawnType not in (None, "default") and obj.InheritsFrom("TGraphMultiErrors"):
        data = per_error_set(data)
    if drawnType is None:
        check(f"not available: drawn with the default of ROOT: {what}", opt == "", f"drawn with '{opt}'")
    elif drawnType == "default":
        refObj, refOpt = run.drawn(f"default_{kind}", "aliases")[0]
        check(f"not drawable: drawn as without a drawing option: {what}", (obj.ClassName(), opt) == (refObj.ClassName(), refOpt), f"drawn as {obj.ClassName()} with '{opt}', without an option as {refObj.ClassName()} with '{refOpt}'")
    else:
        check(f"drawn with the ROOT option of the table: {what}", opt == data, f"drawn with '{opt}', expected '{data}'")
    if drawnType not in (drawn_type(kind), None, "default"):
        converted = obj.InheritsFrom("TGraph") if drawnType == "graph" else obj.InheritsFrom("TH1")
        check(f"drawn as {drawnType}: {what}", converted, obj.ClassName())
    frame = run.frame_option(f"c{i}", "aliases")
    if DATA_KINDS[kind][0] > 1 and frame is not None:
        frameScale = re.search(r"(?<=[A-Z0-9])Z", frame.replace("AXIS", "").replace("AXIG", "")) is not None
        if drawn_type(kind) == "hist3d":  # the scale of a 3d histogram is a histogram of its own, with the look of its axis
            frameScale = frameScale or any(o.GetName() == "content_scale_pad_1" and "Z" in o2 for o, o2 in run.links(f"c{i}", "aliases"))
        check(f"colour scale drawn by the frame only if asked for: {what}", frameScale == scale, f"frame '{frame}'")
        if any(word in data for word in ("LEGO", "SURF", "TRI")):
            check(f"3d view on an empty lego frame: {what}", "LEGO" in frame and "SURF" not in frame and frame.split().count("0") == 1 and ("POL" in frame) == ("POL" in data), f"frame '{frame}'")
    name = message_name(kind) if "given" in DATA_KINDS[kind][2] else data_name(kind)  # points of the definition: named as in messages
    check(f"drawn under the name of the input: {what}", obj.GetName().split(":", 1)[1].startswith(name), obj.GetName())
    said = message_name(kind)
    found = [line for line in warned.get(alias, []) if f" {said}, drawing it as " in line or f" {said} (ROOT " in line or f"Graph {said} has no errors" in line or line.rstrip(".").endswith(f" {said}, using the default of ROOT")]
    check(f"{nWarnings} warning(s): {what}", len(found) == nWarnings, " | ".join(found))
for alias in REPEATED:
    drawn = run.drawn(f"repeated_{alias}", "aliases")
    check(f"a graph with points at one x drawn {alias}: drawn as without a drawing option", len(drawn) == 2 and drawn[1][1] == drawn[0][1] and drawn[1][1] != "", str([(o.ClassName(), opt) for o, opt in drawn]))
repeatedWarnings = run.warnings("graph repeated:repeated_x")
named = [m.group(1) for w in repeatedWarnings if (m := re.search(r"Drawing option (\w+) .* \(it needs points with distinct x values\), drawing it as ", w))]
check(
    "a graph with points at one x drawn as a histogram: one warning naming the option and why",
    len(repeatedWarnings) == len(REPEATED) and sorted(named) == sorted(REPEATED),
    " | ".join(repeatedWarnings),
)
fills = {alias: [(rgba(obj.GetFillColor()), obj.GetFillStyle()) for obj, _ in run.drawn(f"kept_fill_{alias}", "aliases")] for alias in KEPT_FILL}
check("a histogram keeping its style with a fill colour: filled alike by every alias filling the steps", fills["hist"] and fills["hist"][0][1] != 0 and all(f == fills["hist"] for f in fills.values()), str(fills))
drawn = run.drawn("polar_area", "aliases")
grids = [o for o in run.pad("polar_area", "aliases").GetListOfPrimitives() if o.InheritsFrom("TGraphPolargram")] if run.pad("polar_area", "aliases") else []
check("area of a polar graph with a fill: drawn on the polar grid, filled (F)", len(drawn) == 1 and drawn[0][0].InheritsFrom("TGraphPolar") and "F" in drawn[0][1].split() and len(grids) == 1, f"{[(o.ClassName(), opt) for o, opt in drawn]}, {len(grids)} grids")
expectedWarnings = sum(expected(c["kind"], c["alias"])[3] for c in todo) + len(REPEATED) + 1  # the log axis of a polar pad
check("a log axis of a pad with a polar graph: ignored with a warning", any("The log scale of the X axis of pad 1 is ignored: a polar grid has no x and y axes" in m for m in run.messages("polar_log", "aliases")), " | ".join(run.messages("polar_log", "aliases")))
check("no other warnings", len(run.warnings()) + len(run.hints("has no errors to draw")) == expectedWarnings, " | ".join(w for w in run.warnings() if "is not available" not in w)[:500])
check("no errors", not run.errors(), " | ".join(run.errors()[:5]))


def compare(_, item):
    """the data of a plot paints something (the plot differs from it painted without the data), and area without a fill paints what line
    paints; not checked where the plot cannot be painted here: a canvas read back with CONT4 (cont_smooth, drawn in projected coordinates)
    crashes when painted from Python"""
    name, what, case = item
    drawn = run.drawn(name, "aliases")
    if not drawn or any("CONT4" in opt for _, opt in drawn):
        return []
    painted, _ = pixels(run.canvas(name, "aliases"), lambda obj: True)
    background, _ = pixels(run.canvas(name, "aliases"), lambda obj: not is_data(obj))
    checks = [(f"the data paints: {what}", (painted != background).any(), "the plot looks the same without it")]
    if case and area_1d(case):
        area, _ = pixels(run.canvas(f"{name}_area", "aliases"), lambda obj: True)
        line, _ = pixels(run.canvas(f"{name}_line", "aliases"), lambda obj: True)
        checks.append((f"area without a fill paints what line paints: {what}", (area == line).all(), f"{int((area != line).sum())} pixels differ"))
    return checks


def compare_cut_area(_, name):
    """area of a histogram with a fill paints what area of the graph through its bin centres paints, and the fill colour"""
    if not run.drawn(f"cut_area_hist_{name}", "aliases") or not run.drawn(f"cut_area_graph_{name}", "aliases"):
        return [(f"plots made: area of a histogram, {name}", False, " | ".join(run.errors()[:2]))]
    hist, _ = pixels(run.canvas(f"cut_area_hist_{name}", "aliases"), lambda obj: True)
    graph, _ = pixels(run.canvas(f"cut_area_graph_{name}", "aliases"), lambda obj: True)
    r, g, b, _ = rgba(AREA_FILL)
    filled = int((hist == (0xFF000000 | r << 16 | g << 8 | b)).sum())
    return [
        (f"area of a histogram with a fill is filled: {name}", filled > 1000, f"{filled} pixels of the fill colour"),
        (f"area of a histogram with a fill paints what area of the graph through its bin centres paints: {name}", (hist == graph).all(), f"{int((hist != graph).sum())} pixels differ"),
    ]


in_chunks(list(CUT_AREAS), compare_cut_area)
plots = [(f"c{i}", describe(case), case) for i, case in enumerate(todo)] + [(f"repeated_{alias}", f"a graph with points at one x drawn {alias}", None) for alias in REPEATED]
in_chunks(plots, compare, size=150)  # up to four paints per plot

variantRun = p.plot("variants")
check("hostile data: no errors", not variantRun.errors(), " | ".join(variantRun.errors()[:5]))
for i, case in enumerate(variantCases):
    what = describe(case)
    kind, alias, variant = case["kind"], case["alias"], case["variant"]
    drawnType, data, _, _ = expected(kind, alias, variant)
    drawn = variantRun.drawn(f"v{i}", "variants")
    shownEmpty = drawn_type(kind) == "hist1d" and (alias.endswith("_clipped") or kind == "hist_poisson")  # see the docstring
    if variant == "empty" and not shownEmpty and (drawnType == "graph" or drawn_type(kind) in ("graph", "graph2d")):
        check(f"no points: not drawn: {what}", not drawn, str([(o.ClassName(), opt) for o, opt in drawn]))
        if drawn_type(kind) in ("graph", "graph2d"):
            said = [m for m in variantRun.messages(f"v{i}", "variants") if f" {message_name(kind, variant, source_of(variant))} " in m]
            check(f"no points: one warning saying it is not drawn: {what}", len(said) == 1 and "has no points: it is not drawn" in said[0], " | ".join(said))
    elif not drawn:
        check(f"plot made: {what}", False, " | ".join(variantRun.messages(f"v{i}", "variants")[:3]))
    elif drawnType == "default":
        ref = [(o.ClassName(), opt) for o, opt in variantRun.drawn(f"default_{kind}_{variant}", "variants")]
        check(f"not drawable: drawn as the same data without a drawing option: {what}", [(o.ClassName(), opt) for o, opt in drawn] == ref, f"{[(o.ClassName(), opt) for o, opt in drawn]}, without an option {ref}")
    else:
        obj, opt = drawn[0]
        want = per_error_set(data) if obj.InheritsFrom("TGraphMultiErrors") and drawnType is not None else data
        check(f"drawn with the ROOT option of the table: {what}", opt == want, f"drawn with '{opt}', expected '{want}'")

# a histogram with bin labels drawn as a graph (bars, points_line) with an x range: the frame keeps the labelled bins and shows those in range
out = python(
    f"""
import ROOT
import SciRooPlot as S
labelled = ROOT.TH1D("labelled", "", 4, 0, 4)
for i, label in enumerate("abcd"):
    labelled.GetXaxis().SetBinLabel(i + 1, label)
    labelled.SetBinContent(i + 1, i + 1)
pm = S.PlotManager()
pm.SetOutputDirectory({p.path("labelled")!r})
pm.AddBasePlot(S.PlotManager.MakeBasePlot("1d"))
pm.AddDataSource("src", [labelled])
for alias in ("bars", "points_line", "hist"):
    plot = S.Plot(alias, "g", "1d")
    plot[1].AddData("labelled", "src").SetDrawOption(getattr(S, alias))
    plot[1]["X"].SetRange(1, 2.5)
    pm.AddPlot(plot)
pm.GeneratePlots("root")
for alias in ("bars", "points_line", "hist"):
    file = ROOT.TFile.Open({p.path("labelled", "g")!r} + "/" + alias + ".root")
    canvas = file.GetListOfKeys().At(0).ReadObj()
    frame = next(obj for obj in canvas.GetListOfPrimitives().FindObject("Pad_1").GetListOfPrimitives() if obj.InheritsFrom("TH1"))
    axis = frame.GetXaxis()
    print("FRAME", alias, axis.GetBinLowEdge(axis.GetFirst()), axis.GetBinUpEdge(axis.GetLast()), "".join(axis.GetBinLabel(b) for b in range(axis.GetFirst(), axis.GetLast() + 1)))
""",
)
frames = {line.split()[1]: line.split()[2:] for line in out.text.splitlines() if line.startswith("FRAME")}
for alias in ("bars", "points_line", "hist"):
    check(f"bin labels with an x range: the frame of {alias} shows the bins in range under their labels", frames.get(alias) == ["1.0", "3.0", "bc"], f"{frames.get(alias)}: {out.tail()}")
finish()

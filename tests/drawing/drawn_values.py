"""What is drawn shows the values of the input, also when an alias draws it as the other type:
- a histogram drawn as a graph (points_line, bars, brackets, the clipped steps ...) has a point at the centre of each bin it draws (in its
  range, not empty) with the content, half the bin width as x error and the bin errors as y errors (asymmetric for Poisson errors), and keeps the statistics box and the
  placeholders of the histogram; its clipped steps have the frame of the steps they clip;
- a graph drawn as a histogram (hist, bars, text ...) has a bin per point holding its value and the mean of its y errors, the bins
  touching where the x errors of neighbouring points meet, an empty bin in a gap between them (for area_smooth, whose curve goes
  through every bin, the two bins meeting in its middle), the edge in the middle of an overlap (with a warning), else half way between the
  points (documented rule; with a warning when a point lies within the bin of the one before);
- points_text writes the value of every point that is drawn and of no other, above the end of its error bar: the bins and points inside the frame and the ranges of the
  data, polar graphs at their points on the polar grid; the automatic y range leaves the highest value its line of text below the top
  of the frame, for histograms and graphs, on linear and log axes; a maximum set for the axis is kept, and where the highest value
  crosses the top of the frame for it a warning says so, once, naming the data and the pad;
- the colours of the 2d data of a flat pad span the values of all of it: the colour axis covers the range each data item has alone (for
  2d graphs with errors the range of their values, which ROOT's frame of such a graph widens by the errors), at each end the user did not
  set (Z SetMinRange or SetMaxRange alone), also in a frame that a range on x makes wider than the maps;
- the under- and overflow of a histogram is not in what is drawn (ROOT counts it in candles and violins), while the statistics box shows it.
Covers: values written onto the upper bars of Poisson errors, the smooth curve of a graph with gaps between its x errors dipping to zero in each gap, graphs with overlapping x errors and with a point within the bin of the one before, converted histograms losing their statistics box and placeholders, points_text writing values of points outside the frame and
ranges, the highest value of a graph on a log axis written across the top of the frame, and a single value at the wrong place for polar graphs, 2d functions drawn after other data cut at the colour axis of the frame, the colour axis of two maps and of a map of one value under a range on x beyond their bins.
"""

import math
import re

from srptest import DATA_KINDS, ROOT, Project, S, add_data, alias_table, cases, check, close, data_objects, describe, drawn_type, finish, flows_diff, graph_values, has_variant, hist_diff, own, source_of, values_diff

TABLE = alias_table()
ONE_D = tuple(k for k, (dim, _, props) in DATA_KINDS.items() if dim == 1 and drawn_type(k) in ("hist1d", "graph") and "polar" not in props)
CONVERTING = {t: [a for a, row in TABLE.items() if row[t] in ("graph", "hist1d")] for t in ("hist1d", "graph")}
STEPS = ("hist_clipped", "hist_open_clipped", "curve_clipped")  # graphs of the steps or the bin centres (their values: clipped_steps.py)
VARIANTS = ("normal", "negative", "single", "unsorted", "overflow", "zeros")
LABEL = "N=<entries> mean=<mean> integral=<integral> max=<maximum> min=<minimum>"

p = Project("drawn_values")
p.inputs(VARIANTS)
INPUTS = {variant: data_objects(variant) for variant in VARIANTS}


def plot_of(name, group, kind, variant, alias, setup=lambda plot, data: None):
    plot = S.Plot(name, group, "1d")
    data = add_data(plot[1], kind, source_of(variant), variant).SetDrawOption(getattr(S, alias))
    setup(plot, data)
    p.pm.AddPlot(plot)


# converted data, beside the same data drawn as points (the reference: drawn as its own type)
converted = cases(
    {"kind": list(ONE_D), "alias": sorted({a for v in CONVERTING.values() for a in v}), "variant": list(VARIANTS)},
    valid=lambda c: c["alias"] in CONVERTING[drawn_type(c["kind"])] and has_variant(c["kind"], c["variant"]),
    always=lambda c: c["kind"] in ("hist", "graph_errors") and c["variant"] == "normal",
    named=[
        {"kind": "hist", "alias": "points_line", "variant": "normal", "why": "statistics box and placeholders of a histogram drawn as graph"},
        {"kind": "graph", "alias": "hist", "variant": "unsorted", "why": "a graph in no order of x drawn as a histogram"},
        {"kind": "graph_errors", "alias": "area_smooth", "variant": "normal", "why": "no empty bins in the gaps between x errors under a smooth curve"},
        {"kind": "graph_bent", "alias": "area_smooth", "variant": "normal", "why": "no empty bins in the gaps between asymmetric x errors under a smooth curve"},
        {"kind": "hist_poisson", "alias": "points_line", "variant": "normal", "why": "the asymmetric errors of a histogram with Poisson errors drawn as a graph"},
        {"kind": "hist_poisson", "alias": "brackets", "variant": "zeros", "why": "empty bins of a histogram with Poisson errors drawn as a graph keep their upper errors"},
    ],
)


for i, case in enumerate(converted):
    hist = drawn_type(case["kind"]) == "hist1d"

    def boxes(plot, data, hist=hist):
        data.SetLegendLabel(LABEL)
        if hist:
            data.SetShowStats("emri")
        plot[1].AddLegend()

    plot_of(f"c{i}", "converted", case["kind"], case["variant"], case["alias"], boxes)
    plot_of(f"c{i}_ref", "converted", case["kind"], case["variant"], "points", boxes)

# points_text
SETUPS = {  # setup of the plot and the data
    "none": lambda plot, data: None,
    "data_x": lambda plot, data: data.SetRangeX(3.0, 7.0),
    "data_y": lambda plot, data: data.SetRangeY(2.0, 6.0),
    "pad_x": lambda plot, data: plot[1]["X"].SetRange(2.0, 6.0),
    "pad_y": lambda plot, data: plot[1]["Y"].SetRange(2.5, 5.5),
    "log_y": lambda plot, data: plot[1]["Y"].SetLog().SetRange(2.5, 5.5),
    "log_auto": lambda plot, data: plot[1]["Y"].SetLog(),
}
AUTOMATIC_Y = ("none", "data_x", "pad_x", "log_auto")  # setups leaving the y range to the data
TEXT_KINDS = tuple(k for k, (dim, _, props) in DATA_KINDS.items() if dim == 1 and TABLE["points_text"][drawn_type(k)] != "-")
texts = cases(
    {"kind": list(TEXT_KINDS), "setup": list(SETUPS), "variant": ["normal", "negative"]},
    valid=lambda c: has_variant(c["kind"], c["variant"]) and not ("polar" in DATA_KINDS[c["kind"]][2] and c["setup"] != "none") and not (c["setup"] == "log_auto" and c["variant"] != "normal"),
    always=lambda c: c["kind"] in ("hist", "graph") or "polar" in DATA_KINDS[c["kind"]][2],
    named=[
        {"kind": "hist", "setup": "pad_y", "variant": "normal", "why": "values outside the frame not written"},
        {"kind": "graph_polar", "setup": "none", "variant": "normal", "why": "the values of a polar graph at its points"},
        {"kind": "graph_errors", "setup": "log_auto", "variant": "normal", "why": "room above the highest value of a graph on a log axis"},
    ],
)
for i, case in enumerate(texts):
    plot_of(f"t{i}", "texts", case["kind"], case["variant"], "points_text", SETUPS[case["setup"]])
# values up to 90000: a maximum right above them leaves the highest value no room, one far above does
decades = {"steep_hist": own(ROOT.TH1D("steep_hist", "", 5, 0.5, 5.5)), "steep_graph": own(ROOT.TGraphErrors(5))}
for j, value in enumerate((3.0, 40.0, 500.0, 7000.0, 90000.0)):
    decades["steep_hist"].SetBinContent(j + 1, value)
    decades["steep_hist"].SetBinError(j + 1, 0.1 * value)
    decades["steep_graph"].SetPoint(j, j + 1.0, value)
    decades["steep_graph"].SetPointError(j, 0.2, 0.1 * value)
p.source("decades", decades)
MAXIMA = {"tight": (1e5, True), "roomy": (1e7, False), "automatic": (None, False)}  # maximum of the y axis: warned about
for name in decades:
    for log in (False, True):
        for which, (maximum, _) in MAXIMA.items():
            plot = S.Plot(f"max_{name}_{'log' if log else 'lin'}_{which}", "maxima", "1d")
            plot[1].AddData(name, "decades").SetDrawOption(S.points_text)
            plot[1]["Y"].SetLog(log)
            if maximum:
                plot[1]["Y"].SetMaxRange(maximum)
            p.pm.AddPlot(plot)

# the frames of clipped steps
CLIPPED = {"hist_clipped": "hist", "hist_open_clipped": "hist_open", "curve_clipped": "curve"}
clipped = cases(
    {"kind": [k for k in ONE_D if drawn_type(k) == "hist1d"], "alias": list(CLIPPED), "variant": ["normal", "negative", "single"], "log": [False, True]},
    valid=lambda c: has_variant(c["kind"], c["variant"]),
    always=lambda c: c["kind"] == "hist",
)
for i, case in enumerate(clipped):
    for suffix, alias in (("", case["alias"]), ("_ref", CLIPPED[case["alias"]])):
        plot_of(f"s{i}{suffix}", "clipped", case["kind"], case["variant"], alias, lambda plot, data, log=case["log"]: plot[1]["Y"].SetLog(log))

# the colour axis of the 2d data of a pad: a pair of kinds (the second shifted to negative values) and each of them alone
FLAT_2D = tuple(k for k, (dim, _, _) in DATA_KINDS.items() if dim == 2)
USER_Z = {"none": (None, None), "min": (-1e6, None), "max": (None, 1e6)}  # one end of Z set by the user: the other spans all data
pairs = cases(
    {"first": list(FLAT_2D), "second": list(FLAT_2D), "user": list(USER_Z)},
    valid=lambda c: has_variant(c["second"], "negative"),
    always=lambda c: c["first"] == "hist2d" and c["user"] == "none",
    named=({"first": "hist2d", "second": "hist2d", "user": "max", "why": "the minimum spans all data when only the maximum is set"},),
)
for i, case in enumerate(pairs):
    for suffix, items in (("", ((case["first"], "normal"), (case["second"], "negative"))), ("_first", ((case["first"], "normal"),)), ("_second", ((case["second"], "negative"),))):
        plot = S.Plot(f"z{i}{suffix}", "colours", "2d")
        for kind, variant in items:
            add_data(plot[1], kind, source_of(variant), variant)
        userMin, userMax = USER_Z[case["user"]]
        if suffix == "" and userMin is not None:
            plot[1]["Z"].SetMinRange(userMin)
        if suffix == "" and userMax is not None:
            plot[1]["Z"].SetMaxRange(userMax)
        p.pm.AddPlot(plot)
# a range on x beyond the bins of the maps (the frame is wider than they are): the colour axis as without it
maps = {}
for name, contents in (("up", lambda i: 1.0 + i), ("down", lambda i: -20.0 + i), ("level", lambda i: 3.0)):
    maps[name] = own(ROOT.TH2D(name, "", 4, 0.0, 4.0, 4, 0.0, 4.0))
    for i in range(16):
        maps[name].SetBinContent(1 + i % 4, 1 + i // 4, contents(i))
p.source("maps", maps)
WIDER = {"two maps": ("up", "down"), "a map of one value": ("level",), "a map of one value and another": ("level", "up")}
for i, names in enumerate(WIDER.values()):
    for suffix in ("", "_ref"):
        plot = S.Plot(f"w{i}{suffix}", "wider", "2d")
        for name in names:
            plot[1].AddData(name, "maps")
        if not suffix:
            plot[1]["X"].SetRange(-2.0, 6.0)
        p.pm.AddPlot(plot)
# graphs whose x errors overlap (bins split in the middle) or put a point within the bin of the one before (bins half way between the points)
OVERLAPS = {"overlapping": ([1.0, 2.0, 3.0], [0.6, 0.6, 0.6]), "inside": ([1.0, 1.2, 3.0], [0.5, 0.1, 0.5])}
WARNED = {"overlapping": "The x errors of graph overlapping:overlaps overlap", "inside": "The x errors of graph inside:overlaps do not define bin edges"}
overlapGraphs = {}
for name, (xs, exs) in OVERLAPS.items():
    g = own(ROOT.TGraphErrors(len(xs)))
    g.SetName(name)
    for j, (x, e) in enumerate(zip(xs, exs)):
        g.SetPoint(j, x, j + 1.0)
        g.SetPointError(j, e, 0.1)
    overlapGraphs[name] = g
p.pm.AddDataSource("overlaps", list(overlapGraphs.values()))
for name in OVERLAPS:
    plot = S.Plot(name, "overlaps", "1d")
    plot[1].AddData(name, "overlaps").SetDrawOption(S.hist)
    p.pm.AddPlot(plot)
# a 2d histogram with and without entries beyond its axes, which ROOT counts in the boxes of candles and violins
FLOW_ALIASES = [a for a, row in TABLE.items() if row["hist2d"] == "hist2d"]
beyond = {}
for name in ("inside", "beyond"):
    h = own(ROOT.TH2D(name, "", 6, 0.0, 6.0, 6, 0.0, 6.0))
    for x in range(8):
        for y in range(8):
            flow = x in (0, 7) or y in (0, 7)
            h.SetBinContent(x, y, (900.0 if name == "beyond" else 0.0) if flow else x + 2.0 * y)
    h.SetEntries(1000)
    beyond[name] = h
p.source("flows", beyond)
for alias in FLOW_ALIASES:
    for name in beyond:
        plot = S.Plot(f"{alias}_{name}", "flows", "2d")
        plot[1].AddData(name, "flows").SetDrawOption(getattr(S, alias)).SetShowStats("uo")
        p.pm.AddPlot(plot)
run = p.plot()


def bins_drawn(h):
    """the bins of a drawn histogram ROOT shows a marker for: in its range, not empty"""
    axis = h.GetXaxis()
    return [b for b in range(axis.GetFirst(), axis.GetLast() + 1) if h.GetBinContent(b) != 0 or h.GetBinError(b) != 0 or h.GetBinErrorUp(b) != 0]


def as_graph(h, xErrors):
    """the points a histogram drawn as a graph must have (the x errors half the bin width, if the alias draws them)"""
    found = bins_drawn(h)
    half = [0.5 * h.GetBinWidth(b) if xErrors else 0.0 for b in found]
    low, high = ([h.GetBinErrorLow(b) for b in found], [h.GetBinErrorUp(b) for b in found]) if h.GetBinErrorOption() else ([h.GetBinError(b) for b in found],) * 2
    return {"x": [h.GetBinCenter(b) for b in found], "y": [h.GetBinContent(b) for b in found], "ErrorXlow": half, "ErrorXhigh": half, "ErrorYlow": low, "ErrorYhigh": high}


def as_hist(g, alias):
    """the bins a graph drawn as a histogram must have: (edges, contents, errors), by the documented rule"""
    points = sorted(zip(*(graph_values(g)[k] for k in ("x", "y")), range(g.GetN())))
    xs = [x for x, _, _ in points]
    ex = [(max(g.GetErrorXlow(i), 0.0), max(g.GetErrorXhigh(i), 0.0)) for _, _, i in points]
    ey = [0.5 * (max(g.GetErrorYlow(i), 0.0) + max(g.GetErrorYhigh(i), 0.0)) for _, _, i in points]
    edges, contents, errors = [], [], []
    binned = all(lo + hi > 0 for lo, hi in ex)
    for j, (x, (lo, hi)) in enumerate(zip(xs, ex) if binned else ()):
        low, high = x - lo, x + hi
        if not edges:
            edges.append(low)
        elif abs(low - edges[-1]) <= 1e-6 * (lo + hi):
            pass  # touching the bin before
        elif low > edges[-1] and alias == "area_smooth":
            edges[-1] = 0.5 * (edges[-1] + low)  # a gap: the bins meet in its middle
        elif low > edges[-1]:
            contents.append(0.0)  # a gap: an empty bin
            errors.append(0.0)
            edges.append(low)
        elif min(0.5 * (low + edges[-1]) - edges[-2], high - 0.5 * (low + edges[-1])) > 1e-6 * (lo + hi):
            edges[-1] = 0.5 * (low + edges[-1])  # an overlap: the edge in its middle
        else:
            binned = False  # within the bin before: no bins from the x errors
            break
        edges.append(high)
        contents.append(points[j][1])
        errors.append(ey[j])
    if not binned:
        n = len(xs)
        mids = [0.5 * (a + b) for a, b in zip(xs, xs[1:])]
        edges = [xs[0] - 0.5, xs[0] + 0.5] if n == 1 else [xs[0] - 0.5 * (xs[1] - xs[0]), *mids, xs[-1] + 0.5 * (xs[-1] - xs[-2])]
        contents, errors = [y for _, y, _ in points], ey
    return edges, contents, errors


def label_and_stats(name, group):
    pad = run.pad(name, group)
    legend = next((o for o in pad.GetListOfPrimitives() if o.InheritsFrom("TLegend")), None) if pad else None
    stats = next((o for o in pad.GetListOfPrimitives() if o.InheritsFrom("TPaveStats")), None) if pad else None
    rows = list(legend.GetListOfPrimitives()) if legend else []
    return rows[0].GetLabel() if rows else None, [line.GetTitle() for line in stats.GetListOfLines()] if stats else None


for i, case in enumerate(converted):
    what = describe(case)
    got, ref = run.drawn(f"c{i}", "converted"), run.drawn(f"c{i}_ref", "converted")
    if not ref:
        check(f"reference drawn: {what}", case["variant"] == "zeros" and drawn_type(case["kind"]) == "graph", " | ".join(run.errors()[:2]))
        continue
    reference = ref[0][0]
    if drawn_type(case["kind"]) == "hist1d":
        check(f"statistics box and placeholders of the histogram: {what}", label_and_stats(f"c{i}", "converted") == label_and_stats(f"c{i}_ref", "converted"), f"{label_and_stats(f'c{i}', 'converted')} vs {label_and_stats(f'c{i}_ref', 'converted')}")
        if case["alias"] in STEPS:
            continue
        expected = as_graph(reference, "xerr" in case["alias"] or case["alias"] in ("bars", "hbars", "brackets", "boxes", "boxes_nomarkers", "band", "band_smooth"))
        if not expected["x"]:
            check(f"a histogram without drawn bins draws nothing: {what}", not got, str([o.ClassName() for o, _ in got]))
            continue
        obj = got[0][0] if got else None
        check(f"drawn as a graph of the drawn bins: {what}", obj is not None and obj.InheritsFrom("TGraph") and not values_diff(expected, graph_values(obj)), values_diff(expected, graph_values(obj)) if obj and obj.InheritsFrom("TGraph") else str(obj))
    else:
        obj = got[0][0] if got else None
        if not obj or not obj.InheritsFrom("TH1"):
            check(f"drawn as a histogram: {what}", False, obj.ClassName() if obj else "not drawn")
            continue
        given = INPUTS[case["variant"]][case["kind"]]
        edges, contents, errors = as_hist(given.CreateGraph() if given.InheritsFrom("TEfficiency") else given, case["alias"])
        axis = obj.GetXaxis()
        found = ([axis.GetBinLowEdge(b) for b in range(1, axis.GetNbins() + 2)], [obj.GetBinContent(b) for b in range(1, axis.GetNbins() + 1)], [obj.GetBinError(b) for b in range(1, axis.GetNbins() + 1)])
        same = all(len(a) == len(b) and all(close(x, y, 1e-9) or abs(x - y) < 1e-12 for x, y in zip(a, b)) for a, b in zip((edges, contents, errors), found))
        check(f"drawn as the bins of the points: {what}", same, f"edges {found[0][:4]}..., contents {found[1][:4]}..., expected {edges[:4]}..., {contents[:4]}...")


def frame_of(name, group):
    frame = run.frame(name, group)
    return frame and (frame["X"], frame["Y"])


for i, case in enumerate(texts):
    what = describe(case)
    pad = run.pad(f"t{i}", "texts")
    drawn = run.drawn(f"t{i}", "texts")
    if not pad:
        check(f"plot made: {what}", False, " | ".join(run.errors()[:2]))
        continue
    if not drawn:  # no point in the ranges: the graph is not drawn
        check(f"no values without points: {what}", not [t for t in pad.GetListOfPrimitives() if t.IsA() == ROOT.TLatex.Class()])
        continue
    obj = drawn[0][0]
    labels = [(float(t.GetTitle()), t.GetX(), t.GetY()) for t in pad.GetListOfPrimitives() if t.IsA() == ROOT.TLatex.Class()]
    if obj.InheritsFrom("TGraphPolar"):
        grid = next(o for o in pad.GetListOfPrimitives() if o.InheritsFrom("TGraphPolargram"))
        radius = [(obj.GetPointY(j) - grid.GetRMin()) / (grid.GetRMax() - grid.GetRMin()) for j in range(obj.GetN())]
        turn = (grid.GetTMax() - grid.GetTMin()) / (2 * math.pi)
        points = [(obj.GetPointY(j), r * math.cos((obj.GetPointX(j) - grid.GetTMin()) / turn), r * math.sin((obj.GetPointX(j) - grid.GetTMin()) / turn)) for j, r in enumerate(radius) if 0 <= r <= 1]
    else:
        frame = run.frame(f"t{i}", "texts")
        (x0, x1), (y0, y1) = frame["X"], frame["Y"]
        if obj.InheritsFrom("TH1"):
            low = obj.GetMinimumStored() if obj.GetMinimumStored() != -1111 else -math.inf
            high = obj.GetMaximumStored() if obj.GetMaximumStored() != -1111 else math.inf
            values = [(obj.GetBinCenter(b), obj.GetBinContent(b)) for b in bins_drawn(obj) if low <= obj.GetBinContent(b) <= high]
        else:
            values = [(obj.GetPointX(j), obj.GetPointY(j)) for j in range(obj.GetN())]
        points = [(y, x, None) for x, y in values if x0 <= x <= x1 and y0 <= y <= y1]
    got = sorted((v, round(x, 6)) for v, x, _ in labels)
    want = sorted((float(f"{v:g}"), round(x, 6)) for v, x, _ in points)
    check(f"a value for every point drawn and no other: {what}", got == want, f"labels {got[:6]}, expected {want[:6]}")
    if obj.InheritsFrom("TH1") and labels:
        # above the end of the error bar that is drawn (Poisson errors reach further up than down)
        tops = {round(obj.GetBinCenter(b), 6): obj.GetBinContent(b) + obj.GetBinErrorUp(b) for b in bins_drawn(obj)}
        inside = [(x, y) for _, x, y in labels if y < tops[round(x, 6)]]
        check(f"the values are written above the error bars: {what}", not inside, f"at (x, y) {inside[:3]}")
    if not obj.InheritsFrom("TGraphPolar") and labels and case["setup"] in AUTOMATIC_Y:
        # the automatic y range leaves the highest value its line of text below the top of the frame (digits are 0.7 of the text size high)
        text = next(t for t in pad.GetListOfPrimitives() if t.IsA() == ROOT.TLatex.Class())
        padHeight = pad.GetWh() * pad.GetAbsHNDC()
        size = text.GetTextSize() if text.GetTextFont() % 10 == 3 else text.GetTextSize() * min(padHeight, pad.GetWw() * pad.GetAbsWNDC())
        needed = 0.7 * size / (padHeight * (1.0 - pad.GetTopMargin() - pad.GetBottomMargin()))
        along = math.log10 if pad.GetLogy() else float  # the place along the axis as drawn
        free = (along(y1) - max(along(y) for _, _, y in labels)) / (along(y1) - along(y0))
        check(f"the highest value is written below the top of the frame: {what}", free >= needed, f"{free:.4f} of the frame free above its base line, the text needs {needed:.4f}")
    if obj.InheritsFrom("TGraphPolar"):
        gap = 0.015 * (pad.GetUymax() - pad.GetUymin())
        at = sorted((round(x, 6), round(y, 6)) for _, x, y in labels)
        check(f"values of a polar graph just above its points: {what}", at == sorted((round(x, 6), round(y + gap, 6)) for _, x, y in points), f"{at[:3]}")
for name in decades:
    for log in (False, True):
        for which, (maximum, warned) in MAXIMA.items():
            plotName = f"max_{name}_{'log' if log else 'lin'}_{which}"
            said = [m for m in run.messages(plotName, "maxima") if "does not fit below the maximum set for the Y axis of pad 1" in m]
            frame = run.frame(plotName, "maxima")
            kept = bool(frame) and (maximum is None or close(frame["Y"][1], maximum))
            check(
                f"a maximum set for the y axis is kept, and the highest value crossing the top of the frame for it is warned about once, naming the data{'' if warned else ' (not here)'}: {plotName}",
                kept and len(said) == int(warned) and all(re.search(rf"\b{name}\b", m) for m in said),
                f"frame {frame} | " + " | ".join(run.messages(plotName, "maxima")),
            )

for i, case in enumerate(clipped):
    what = describe(case)
    got, ref = frame_of(f"s{i}", "clipped"), frame_of(f"s{i}_ref", "clipped")
    check(f"the frame of the steps clipped: {what}", got is not None and ref is not None and all(close(a, b, 1e-9) for g, r in zip(got, ref) for a, b in zip(g, r)), f"{got} vs {ref}")
for i, case in enumerate(pairs):
    what = describe(case)
    ranges = [run.frame_hist(f"z{i}{suffix}", "colours") for suffix in ("", "_first", "_second")]
    if not all(ranges):
        check(f"plots made: {what}", False, " | ".join(run.errors()[:2]))
        continue
    both, first, second = ((h.GetMinimum(), h.GetMaximum()) for h in ranges)
    if DATA_KINDS[case["second"]][1] in ("TGraph2DErrors", "TGraph2DAsymmErrors"):  # its values, not the z errors ROOT's frame of it covers
        graph = run.drawn(f"z{i}_second", "colours")[0][0]
        second = (graph.GetZmin(), graph.GetZmax())
    userMin, userMax = USER_Z[case["user"]]
    want = (min(first[0], second[0]) if userMin is None else userMin, max(first[1], second[1]) if userMax is None else userMax)
    check(f"the colour axis covers the values of all 2d data: {what}", close(both[0], want[0], 1e-9) and close(both[1], want[1], 1e-9), f"{both}, expected {want}")
for i, what in enumerate(WIDER):
    wide, ref = (run.frame_hist(f"w{i}{suffix}", "wider") for suffix in ("", "_ref"))
    got, want = ((h.GetMinimum(), h.GetMaximum()) if h else None for h in (wide, ref))
    check(f"the colour axis with a range on x beyond the bins is the one without it: {what}", got is not None and want is not None and close(got[0], want[0], 1e-9) and close(got[1], want[1], 1e-9), f"{got}, expected {want}")
for name, g in overlapGraphs.items():
    got = run.drawn(name, "overlaps")
    obj = got[0][0] if got else None
    edges, contents, errors = as_hist(g, "hist")
    axis = obj.GetXaxis() if obj and obj.InheritsFrom("TH1") else None
    found = ([axis.GetBinLowEdge(b) for b in range(1, axis.GetNbins() + 2)], [obj.GetBinContent(b) for b in range(1, axis.GetNbins() + 1)]) if axis else ([], [])
    check(f"drawn as the bins of the points: graph {name} drawn as hist", all(len(a) == len(b) and all(close(x, y, 1e-9) for x, y in zip(a, b)) for a, b in zip((edges, contents), found)), f"edges {found[0]}, expected {edges}")
    check(f"hinted at its x errors: graph {name} drawn as hist", run.hints(WARNED[name]), " | ".join(run.hints()[:3]))
for alias in FLOW_ALIASES:
    found = [run.objects(f"{alias}_{name}", "flows") for name in beyond]
    diff = hist_diff(found[0][0], found[1][0]) if all(found) else "not drawn"
    check(f"entries beyond the axes are not in what {alias} draws, also when the statistics box shows them", not diff, diff)
    diff = flows_diff(beyond["beyond"], run.stats_lines(f"{alias}_beyond", "flows"))
    check(f"the statistics box of {alias} shows them", not diff, diff)
check("no errors", not run.errors(), " | ".join(run.errors()[:5]))
finish()

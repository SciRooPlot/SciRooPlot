"""Data takes the colours it does not set itself from one entry of the default lists: the n-th data item of a pad that takes a colour gets
entry n of the marker, line and fill lists (repeating) of its pad, else of pad 0, else SciRooPlot's colours (DEFAULT_COLORS; fills only
where a fill style is set for the data, the pad or pad 0). Each colour setter sets only its own part (SetColor all three); data taking
any of the three moves the next data on to the next entry, data setting all three or keeping the style of its input (SetKeepInputStyle,
its colours as stored) does not, nor does the reference function of the pad. Alpha setters change only the transparency.
Data that is not drawn (a graph without points, data that does not fit the frame of its pad: drawn in 3d in a flat frame or flat in a
3d frame, a polar graph without polar grid, a TH2Poly in a 3d frame) takes its entry too, so the data after it gets the colours it would
get if it were drawn.
Every data kind, with lists of the pad, of pad 0 and of both, separate marker, line and fill lists of different lengths, and plots
without a base plot.
Data of a pad drawn alike (the same drawing option, colours, styles and sizes of lines, markers and fills; 1d data only) is named in a
hint, each item with the first one before it that it looks like, and no hint is given for data that differs. Data drawn invisible (every
part it draws with alpha 0, size or width 0, or the colour of the background) gets a hint; data with a part that can be seen, or lying on a
map, none.
A colour overview of a pad of a base plot (AddColorOverview) shows, in order, the marker colours the data of that pad gets when it sets
none (lists and gradients of the pad, of pad 0, SciRooPlot's); a base plot or pad that does not exist is refused with an error.
Covers: each colour setter sets only its own part, marker and line of one data item from the same entry.
"""

import re

from srptest import DATA_KINDS, DEFAULT_COLORS, ROOT, Chunks, Project, S, add_data, base_of, captured, cases, check, colour_diff, data_objects, describe, drawn_type, finish, has_variant, source_of

L3 = [ROOT.kRed + 1, "#00aa55", (0.2, 0.3, 0.9)]  # every colour form
L3_PAD0 = [ROOT.kOrange + 7, ROOT.kCyan + 2, ROOT.kMagenta + 3]
MARKERS = [ROOT.kRed + 1, ROOT.kRed + 2, ROOT.kRed + 3]
LINES = [ROOT.kGreen + 1, ROOT.kGreen + 2, ROOT.kGreen + 3, ROOT.kGreen + 4]
FILLS = [ROOT.kBlue - 7, ROOT.kBlue - 9]
SET = {"marker": ROOT.kViolet + 1, "line": ROOT.kSpring - 6, "fill": ROOT.kAzure + 7, "all": "#d06010"}
KEPT = {"marker": ROOT.kGreen + 3, "line": ROOT.kOrange + 7, "fill": ROOT.kCyan + 2}  # stored with the inputs of the source "styled"

# lists of the pads: (setup of the plot, base plot used, marker list, line list, fill list; None: not set)
PADS = {
    "srp": (lambda pl: None, True, None, None, None),
    "plain": (lambda pl: None, False, None, None, None),  # no base plot: no fill styles
    "pad": (lambda pl: pl[1].SetDefaultColors(L3), True, L3, L3, L3),
    "pad0": (lambda pl: pl[0].SetDefaultColors(L3), True, L3, L3, L3),
    "both": (lambda pl: (pl[0].SetDefaultColors(L3_PAD0), pl[1].SetDefaultColors(L3)), True, L3, L3, L3),
    "parts": (lambda pl: pl[1].SetDefaultMarkerColors(MARKERS).SetDefaultLineColors(LINES).SetDefaultFillColors(FILLS), True, MARKERS, LINES, FILLS),
    "marker_only": (lambda pl: pl[1].SetDefaultMarkerColors(MARKERS), True, MARKERS, None, None),
    "fill_pad0": (lambda pl: (pl[0].SetDefaultFillColors(FILLS), pl[1].SetDefaultLineColors(LINES)), True, None, LINES, FILLS),
    "ref_func": (lambda pl: pl[1].SetRefFunc("2"), True, None, None, None),
}
# setups of the data under test: (setup, parts it sets)
SETUPS = {
    "none": (lambda d: d, ()),
    "color": (lambda d: d.SetColor(SET["all"]), ("marker", "line", "fill")),
    "marker": (lambda d: d.SetMarkerColor(SET["marker"]), ("marker",)),
    "line": (lambda d: d.SetLineColor(SET["line"]), ("line",)),
    "fill": (lambda d: d.SetFillColor(SET["fill"]), ("fill",)),
    "marker_line": (lambda d: d.SetMarkerColor(SET["marker"]).SetLineColor(SET["line"]), ("marker", "line")),
    "all_parts": (lambda d: d.SetMarkerColor(SET["marker"]).SetLineColor(SET["line"]).SetFillColor(SET["fill"]), ("marker", "line", "fill")),
    "fill_style": (lambda d: d.SetFillStyle(3004), ()),
    "alpha": (lambda d: d.SetAlpha(0.5), ()),
    "keep": (lambda d: d.SetKeepInputStyle(), ()),
}


def from_lists(case, part, entry, stylish):
    """the colour of the lists for a part at an entry (None: no list gives one); stylish: a fill style is set"""
    _, _, *lists = PADS[case["pads"]]
    own = dict(zip(("marker", "line", "fill"), lists))[part]
    if own is not None:
        return own[entry % len(own)]
    if part != "fill" or stylish:
        return DEFAULT_COLORS[entry % len(DEFAULT_COLORS)]
    return None


def expected(case, part, entry, stylish):
    """the colour a part of a data item gets at a list entry (None: not set by SciRooPlot)"""
    if part == "fill" and DATA_KINDS[case["kind"]][1] == "TF3":
        return ROOT.kWhite  # the faces of a 3d function: white without a fill colour of its own, as by ROOT (see drawing tests)
    return from_lists(case, part, entry, stylish)


def takes(case, part, stylish):
    """whether the data under test takes a part from the lists"""
    setup = case["setup"]
    return setup != "keep" and part not in SETUPS[setup][1] and from_lists(case, part, 0, stylish) is not None


styled = {}
for kind, obj in data_objects().items():
    obj = obj.Clone()
    for part, color in KEPT.items():
        attr = {"marker": "Marker", "line": "Line", "fill": "Fill"}[part]
        if obj.InheritsFrom(f"TAtt{attr}"):
            getattr(obj, f"Set{attr}Color")(color)
    if obj.InheritsFrom("TAttFill"):
        obj.SetFillStyle(3004)
    ROOT.SetOwnership(obj, False)
    styled[kind] = obj
p = Project("data_colours")
chunks = Chunks("colours")  # the full list has tens of thousands of plots: too many for one plot run
p.inputs(("normal", "empty"))
p.source("styled", styled)

todo = cases(
    {"kind": list(DATA_KINDS), "pads": list(PADS), "setup": list(SETUPS), "before": [1, 8], "drawn": ["drawn", "undrawn"]},
    # undrawn data is a graph without points (points of the plot definition have at least one); points of the plot definition have no input style to keep
    valid=lambda c: (c["pads"] != "ref_func" or DATA_KINDS[c["kind"]][0] == 1) and (c["drawn"] == "drawn" or (drawn_type(c["kind"]) in ("graph", "graph2d") and has_variant(c["kind"], "empty"))) and not (c["setup"] == "keep" and "given" in DATA_KINDS[c["kind"]][2]),
    always=lambda c: c["kind"] in ("hist", "graph") and c["before"] == 1 and c["drawn"] == "drawn",
    named=[
        {"kind": "hist", "pads": "srp", "setup": "marker", "before": 1, "drawn": "drawn", "why": "a colour setter sets only its own part"},
        {"kind": "hist", "pads": "srp", "setup": "marker_line", "before": 1, "drawn": "drawn", "why": "a colour setter sets only its own part"},
        {"kind": "hist", "pads": "parts", "setup": "none", "before": 8, "drawn": "drawn", "why": "the default colours of a data item stay together"},
        {"kind": "tf3", "pads": "srp", "setup": "alpha", "before": 1, "drawn": "drawn", "why": "the faces of a 3d function transparent with the alpha"},
        {"kind": "graph", "pads": "srp", "setup": "none", "before": 1, "drawn": "undrawn", "why": "an empty graph before takes its colour"},
    ],
)
for i, case in enumerate(todo):
    setupPlot, withBase, *_ = PADS[case["pads"]]
    plot = S.Plot(f"c{i}", chunks.add(f"c{i}"), base_of(case["kind"])) if withBase else S.Plot(f"c{i}", chunks.add(f"c{i}"))
    setupPlot(plot)
    for _ in range(case["before"]):  # undrawn: graphs without points
        add_data(plot[1], case["kind"], *(("inputs", "normal") if case["drawn"] == "drawn" else (source_of("empty"), "empty")))
    source = "styled" if case["setup"] == "keep" else source_of("normal")
    SETUPS[case["setup"]][0](add_data(plot[1], case["kind"], source))
    add_data(plot[1], case["kind"])
    p.pm.AddPlot(plot)

# data that does not fit the frame of its pad is not drawn and takes its entry all the same: the data after it is the third
# name: (base plot, first data and the data after, the data that is not drawn, each as (kind, drawing option))
UNFIT = {
    "lego_in_flat_frame": ("1d", ("hist", S.points), ("hist2d", S.lego)),
    "polar_graph_in_cartesian_frame": ("1d", ("graph", S.points), ("graph_polar", S.points)),
    "flat_in_3d_frame": ("2d", ("hist2d", S.lego), ("hist2d", S.box)),
    "poly_in_3d_frame": ("2d", ("hist2d", S.lego), ("hist2poly", S.col)),
}
for name, (base, (kind, option), (unfitKind, unfitOption)) in UNFIT.items():
    plot = S.Plot(f"unfit_{name}", chunks.add(f"unfit_{name}"), base)
    add_data(plot[1], kind).SetDrawOption(option)
    add_data(plot[1], unfitKind).SetDrawOption(unfitOption)
    add_data(plot[1], kind).SetDrawOption(option)
    p.pm.AddPlot(plot)

# colour overview of a pad of a base plot: its boxes show, in order, the marker colours the data of that pad gets when it sets none
GRADIENT = [(ROOT.kRed + 1, 0.0), (ROOT.kBlue + 1, 1.0)]
OVERVIEWS = {  # base plot setup, pad, number of boxes
    "srp": (lambda b: None, 1, len(DEFAULT_COLORS)),
    "pad": (lambda b: b[1].SetDefaultMarkerColors(MARKERS).SetDefaultLineColors(LINES), 1, len(MARKERS)),
    "pad0": (lambda b: b[0].SetDefaultColors(L3), 1, len(L3)),
    "pad_over_pad0": (lambda b: (b[0].SetDefaultColors(L3_PAD0), b[1].SetDefaultColors(L3)), 1, len(L3)),
    "gradient": (lambda b: b[1].SetDefaultColors(GRADIENT, None, 5), 1, 5),
    "gradient_open": (lambda b: b[1].SetDefaultColors(GRADIENT), 1, 8),  # as many colours as data: shown with 8
    "ratio_pad": (lambda b: (b[1].SetDefaultColors(L3_PAD0), b[2].SetDefaultColors(L3)), 2, len(L3)),
}
for name, (setup, padID, n) in OVERVIEWS.items():
    base = S.PlotManager.MakeBasePlot("1d_ratio" if padID == 2 else "1d")
    base.SetName(f"ov_{name}")
    setup(base)
    p.pm.AddBasePlot(base)
    p.pm.AddColorOverview(f"overview_{name}", "overview", f"ov_{name}", padID)
    plot = S.Plot(f"data_{name}", "overview", f"ov_{name}")
    for _ in range(n):
        add_data(plot[padID], "hist")
    if padID == 2:
        add_data(plot[1], "hist")  # a pad above to draw
    p.pm.AddPlot(plot)
for args, said in ((("no_base", 1), "there is no base plot no_base"), (("ov_srp", 3), "base plot ov_srp has no pad 3"), (("ov_srp", 0), "base plot ov_srp has no pad 0")):
    _, text = captured(lambda args=args: p.pm.AddColorOverview("bad", "overview", *args))
    check(f"colour overview of a missing base plot or pad refused: {said}", said in text, text.strip())
# data drawn invisible (every part it draws: alpha 0, marker size 0 without a line, the colour of the background, which is the frame's
# fill if it has one that is not transparent; a line of width 0): a hint; data with one visible part, markers in the background colour on
# a map, hollow boxes (drawn as their outline in the line colour), hollow bands (in the fill colour) and data in the pad's colour on a
# frame filled in another colour none
INVISIBLE = {
    "alpha0": (lambda d: d.SetDrawOption(S.points).SetColor(ROOT.kBlue).SetAlpha(0.0), True),
    "no_marker": (lambda d: d.SetDrawOption("P").SetMarkerSize(0.0), True),
    "background": (lambda d: d.SetDrawOption(S.points).SetColor(ROOT.kWhite), True),
    "one_part_seen": (lambda d: d.SetDrawOption(S.points).SetMarkerColor(ROOT.kWhite).SetLineColor(ROOT.kRed), False),
    "on_map": (lambda d: d.SetDrawOption("P").SetMarkerColor(ROOT.kWhite).SetMarkerStyle(20), False),
    "hollow_boxes": (lambda d: d.SetDrawOption("2").SetFillStyle(0).SetLineColor(ROOT.kBlack), False),
    "on_frame_fill": (lambda d: d.SetDrawOption(S.points).SetColor(ROOT.kWhite), False),
    "frame_fill_colour": (lambda d: d.SetDrawOption(S.points).SetColor(ROOT.kBlack), True),
    "frame_fill_transparent": (lambda d: d.SetDrawOption(S.points).SetColor(ROOT.kWhite), True),
    "hollow_band": (lambda d: d.SetDrawOption("3").SetFillStyle(0).SetFillColor(ROOT.kRed).SetLineColor(ROOT.kWhite), False),
    "hollow_band_background": (lambda d: d.SetDrawOption("3").SetFillStyle(0).SetFillColor(ROOT.kWhite).SetLineColor(ROOT.kRed), True),
    "no_line_width": (lambda d: d.SetDrawOption("L").SetLineWidth(0), True),
    "hatched_other_side": (lambda d: d.SetDrawOption("L").SetLineWidth(-1204), False),
}
for name, (look, _) in INVISIBLE.items():
    plot = S.Plot(f"invisible_{name}", chunks.add(f"invisible_{name}"), "2d" if name == "on_map" else "1d")
    if name == "on_map":
        plot[1].AddData("hist2d", "styled").SetDrawOption(S.colz)
    if name.startswith(("on_frame", "frame_fill")):
        plot[1].SetFrameFill(1001, ROOT.kBlack)
    if name == "frame_fill_transparent":
        plot[1].SetFrameFillAlpha(0.0)
    look(plot[1].AddData("graph_errors" if name in ("one_part_seen", "hollow_boxes", "hollow_band", "hollow_band_background") else "graph", "styled"))  # error bars in the line colour
    p.pm.AddPlot(plot)
run = chunks.plot(p)
overviewRun = p.plot("overview")
for name, (_, want) in INVISIBLE.items():
    said = [m for m in run.messages(f"invisible_{name}") if "is drawn invisible" in m]
    check(f"data drawn invisible gets a hint, data with a part that can be seen none: {name}", len(said) == int(want), " | ".join(said) or " | ".join(run.errors()[:2]))

for i, case in enumerate(todo):
    what = describe(case)
    # by data number (data that is not drawn keeps its number); 0: the reference function
    drawn = {int(obj.GetName().split(":")[0]) - 1: obj for obj, _ in run.drawn(f"c{i}") if not obj.GetName().startswith("0:")}
    if sorted(drawn) != (list(range(case["before"] + 2)) if case["drawn"] == "drawn" else [case["before"], case["before"] + 1]):
        check(f"plot made: {what}", False, f"data {sorted(drawn)} drawn | " + " | ".join(run.errors()[:2]))
        continue
    _, withBase, *_ = PADS[case["pads"]]
    stylish = withBase  # the base plots set fill styles
    setup = case["setup"]
    entry = case["before"]
    for part in ("marker", "line", "fill"):
        attr = {"marker": "Marker", "line": "Line", "fill": "Fill"}[part]
        obj = drawn[entry]
        if not obj.InheritsFrom(f"TAtt{attr}"):
            continue
        index = getattr(obj, f"Get{attr}Color")()
        alpha = 0.5 if setup == "alpha" else None
        if setup == "keep":
            want = KEPT[part] if "formula" not in DATA_KINDS[case["kind"]][2] and "projected" not in DATA_KINDS[case["kind"]][2] else None
            if part == "fill" and DATA_KINDS[case["kind"]][1].startswith("TF3"):
                want = None  # ROOT's colour of the faces of a 3d function is kept with the style (see drawing tests)
        elif part in SETUPS[setup][1]:
            want = SET["all"] if setup == "color" else SET[part]
        else:
            want = expected(case, part, entry, stylish or setup == "fill_style")
        if want is not None:
            check(f"{part} colour of the data: {what}", not colour_diff(want, index, alpha), colour_diff(want, index, alpha))
    # the data before and after: entries 0, 1, ... and the next one, or the same if the data under test took none
    took = any(takes(case, part, stylish or setup == "fill_style") for part in ("marker", "line", "fill"))
    for position, entryUsed in ((0, 0), (entry + 1, entry + int(took))):
        if position not in drawn:
            continue
        obj = drawn[position]
        found = [colour_diff(expected(case, part, entryUsed, stylish), getattr(obj, f"Get{attr}Color")()) for part, attr in (("marker", "Marker"), ("line", "Line"), ("fill", "Fill")) if obj.InheritsFrom(f"TAtt{attr}") and expected(case, part, entryUsed, stylish) is not None]
        found = [f for f in found if f]
        check(f"data {position + 1} takes entry {entryUsed}: {what}", not found, " | ".join(found))
    # data drawn alike: hinted at, each with the first data before it that looks the same
    looks = {}
    for obj, opt in run.links(f"c{i}"):
        if not re.match(r"^[1-9]\d*:", obj.GetName()) or (obj.InheritsFrom("TH1") and obj.GetDimension() > 1) or obj.InheritsFrom("TGraph2D") or obj.InheritsFrom("TF2"):
            continue
        if not (obj.InheritsFrom("TAttLine") and obj.InheritsFrom("TAttMarker") and obj.InheritsFrom("TAttFill")):
            continue
        look = (str(opt).upper().replace("SAME", "").replace(" ", ""), obj.GetLineColor(), obj.GetLineStyle(), obj.GetLineWidth(), obj.GetMarkerColor(), obj.GetMarkerStyle(), round(obj.GetMarkerSize(), 6), obj.GetFillColor(), obj.GetFillStyle())
        looks.setdefault(int(obj.GetName().split(":")[0]), look)
    alike = {(next(m for m in sorted(looks) if looks[m] == looks[n]), n) for n in looks} - {(n, n) for n in looks}
    said = {tuple(int(v) for v in m.groups()) for line in run.messages(f"c{i}") if (m := re.search(r"[Dd]ata (\d+) and (\d+) of pad 1 look alike", line))}
    check(f"data drawn alike named in a hint, other data not: {what}", said == alike, f"alike {sorted(alike)}, hinted {sorted(said)}")
for name in UNFIT:
    drawn = {int(obj.GetName().split(":")[0]): obj for obj, _ in run.drawn(f"unfit_{name}")}
    notDrawn = [m for m in run.messages(f"unfit_{name}") if "It is not drawn." in m]
    found = colour_diff(DEFAULT_COLORS[2], drawn[3].GetLineColor()) if sorted(drawn) == [1, 3] else f"data {sorted(drawn)} drawn"
    check(f"data that does not fit its frame is not drawn (one warning) and takes its entry: the data after it gets the third colour: {name}", len(notDrawn) == 1 and not found, f"{found} | " + " | ".join(run.messages(f"unfit_{name}")[:3]))
for name, (_, padID, n) in OVERVIEWS.items():
    boxes = [obj for obj, _ in overviewRun.links(f"overview_{name}", "overview") if obj.InheritsFrom("TPave")]
    data = [obj for obj, _ in overviewRun.drawn(f"data_{name}", "overview", padID) if not obj.GetName().startswith("0:")]  # 0: reference function
    if len(boxes) != n or len(data) != n:
        check(f"colour overview of the pad of a base plot ({name}): plots made", False, f"{len(boxes)} boxes, {len(data)} data | " + " | ".join(overviewRun.errors()[:2]))
        continue
    found = [f"box {k + 1}: " + colour_diff(d.GetMarkerColor(), b.GetFillColor()) for k, (b, d) in enumerate(zip(boxes, data)) if colour_diff(d.GetMarkerColor(), b.GetFillColor())]
    check(f"colour overview of the pad of a base plot ({name}): the marker colours its data gets, in order", not found, " | ".join(found))
others = [line for line in run.warnings() + overviewRun.warnings() if "inputs_empty has no points: it is not drawn" not in line and "Plot unfit_" not in line]
check("no warnings but those of data that is not drawn", not others, " | ".join(others[:5]))
check("no errors", not run.errors() + overviewRun.errors(), " | ".join((run.errors() + overviewRun.errors())[:5]))
finish()

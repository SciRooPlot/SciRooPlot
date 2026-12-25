"""Pads sharing an axis (touching panels of a layout: x within a column, y within a row, z of a 2d grid with one colour scale; or groups
declared with Plot::ShareAxis) show it with one scale: without a range set, the union of the ranges the pads get on their own (with their
room), for every pair of data kinds and data variants, on linear and log scales; the colour-scale cell of a z group shows that range, the
panels show no scale of their own. The colour axis of a z group is z, for a 3d histogram its contents (C): it shares their range (a log
scale of the group does not reach it, with a warning); a TF3 has no colour scale.
A range that ends inside a bin is shown up to the edge of that bin in every pad (a graph alone would show it as given); where the bins of the
pads differ, a warning says that their ranges do. A range, log scale or time format set in one pad of the group or in pad 0 holds for all of them (a 3d histogram first in a group with
a log map: the cell shows the log scale of the map, a warning names the 3d histogram) (differing ranges: the first pad's,
with a warning). 3d views and polar drawings share no x and y axes, nor axes with bin labels narrower than the union (they cannot be widened): they and the flat pads beside them keep their own ranges (an explicit
group warns that it leaves them out; a flat panel right of one hints that its hidden y axis is not shared). ShareAxis regroups: an empty list undoes the groups of the axis (the layout's too, with a warning
that the layout shows the axis once), a single pad leaves its group (no warning for a group of ShareAxis), a pad listed twice or a pad the plot does not have is warned about,
an unknown axis and pad 0 are refused when defined. Panels spanning other columns share no x with the narrow ones, panels apart by a
panel spacing still share. The title of a row (x) or column (y) of touching panels showing the same title is drawn once, under or beside
all of them (centred if the axis says so); panels with titles of their own keep them, and SetCommonTitles(false) keeps all titles.
Covers: shared axes, common titles, colour-scale cells, undoing the axes of touching panels warns, a
colour-scale cell naming its panel, 3d histograms in z groups, flat panels
beside 3d views keeping their labels hidden; a plot painted again for the union of the ranges gives the errors of its first paint once, and
leaves a second mode of the run quiet for the plots after it; the hints for a pad touching panels of another size on two sides.
"""

import math

from srptest import ROOT, Chunks, DATA_1D, DATA_KINDS, DATA_2D, DATA_3D, DATA_POLAR, Project, S, add_data, cases, check, close, data_objects, describe, finish, has_variant, hist_diff, python, source_of

FLAT_2D = tuple(k for k in DATA_2D)  # drawn as flat maps (colz) by default
VARIANTS = ("normal", "negative", "single", "huge")

# x or y shared by two pads (by the layout or by ShareAxis), the second pad drawing another kind in another variant
# (each pair of kinds once; the explicit groups with the same kind in both pads; log with the variants that have positive values)
FLAT = DATA_1D + FLAT_2D
pairs = cases(
    {"first": list(FLAT), "second": list(FLAT), "variant": list(VARIANTS), "axis": ["X", "Y"], "log": [False, True], "group": ["layout", "explicit"]},
    valid=lambda c: has_variant(c["second"], c["variant"]) and FLAT.index(c["first"]) <= FLAT.index(c["second"]) and (c["group"] == "layout" or c["first"] == c["second"]) and (not c["log"] or c["variant"] in ("normal", "huge")),
    named=[{"first": "hist", "second": "graph_errors", "variant": "normal", "axis": "Y", "log": False, "group": "layout", "why": "touching panels share y"}],
)
# z shared by two 2d pads (one colour scale in a cell, or ShareAxis between panels with own scales)
COLOURED = tuple(k for k in FLAT_2D + DATA_3D if not k.startswith("tf3"))  # drawn with a colour scale
zpairs = cases(
    {"first": list(COLOURED), "second": list(COLOURED), "variant": ["normal", "negative", "huge"], "log": [False, True], "group": ["cell", "explicit"]},
    valid=lambda c: has_variant(c["second"], c["variant"]) and COLOURED.index(c["first"]) <= COLOURED.index(c["second"]) and (not c["log"] or c["variant"] != "negative"),
    named=[{"first": "hist2d", "second": "hist3d", "variant": "normal", "log": True, "group": "cell", "why": "3d histograms in z groups"}],
)
# drawings without flat frame beside a flat one: nothing shared in x and y
views = cases({"view": list(DATA_3D + DATA_POLAR) + ["lego"], "axis": ["X", "Y"], "group": ["layout", "explicit"]})
BASES = {("X", "layout"): "1d_1x2", ("Y", "layout"): "1d_2x1", ("X", "explicit"): "1d_1x2_gap", ("Y", "explicit"): "1d_2x1_gap", ("Z", "cell"): "2d_2x1", ("Z", "explicit"): "2d_2x1_gap"}

p = Project("shared_axes", bases=("1d_2x1", "1d_1x2", "1d_2x1_gap", "1d_1x2_gap", "2d", "2d_2x1", "2d_2x1_gap", "1d_3x1", "1d_2x2", "1d_2x1_ratio", "1d_ratio"))
p.inputs(VARIANTS)
chunks = Chunks("shared")


def pair_plot(name, base, first, second, variant, shared, explicit, axis, log):
    plot = S.Plot(name, chunks.add(name), base)
    add_data(plot[1], first, "inputs")
    add_data(plot[2], second, source_of(variant), variant)
    if explicit and shared:
        plot.ShareAxis(axis, [1, 2])
    if not explicit and not shared:
        plot.ShareAxis(axis, [])  # the reference: each pad on its own
    if log:
        plot[1][axis].SetLog()  # one pad of a group sets it for all; on their own both set it
        if not shared:
            plot[2][axis].SetLog()
    p.pm.AddPlot(plot)


for i, c in enumerate(pairs):
    for shared in (True, False):
        pair_plot(f"p{i}_{shared}", BASES[(c["axis"], c["group"])], c["first"], c["second"], c["variant"], shared, c["group"] == "explicit", c["axis"], c["log"])
for i, c in enumerate(zpairs):
    for shared in (True, False):
        pair_plot(f"z{i}_{shared}", BASES[("Z", c["group"])], c["first"], c["second"], c["variant"], shared, c["group"] == "explicit", "Z", c["log"])
for i, c in enumerate(views):
    for shared in (True, False):
        plot = S.Plot(f"v{i}_{shared}", chunks.add(f"v{i}_{shared}"), BASES[(c["axis"], c["group"])])
        if c["view"] == "lego":
            add_data(plot[1], "hist2d").SetDrawOption(S.lego)
        else:
            add_data(plot[1], c["view"])
        add_data(plot[2], "hist", "inputs_negative")
        if c["group"] == "explicit" and shared:
            plot.ShareAxis(c["axis"], [1, 2])
        if c["group"] == "layout" and not shared:
            plot.ShareAxis(c["axis"], [])
        p.pm.AddPlot(plot)

apart = {"whole": ROOT.TH1D("whole", "", 10, 0.0, 10.0), "shifted": ROOT.TH1D("shifted", "", 10, 0.35, 10.35), "low": ROOT.TH1D("low", "", 10, 0.0, 10.0), "high": ROOT.TH1D("high", "", 10, 0.0, 10.0)}
for b in range(1, 11):
    apart["low"].SetBinContent(b, 0.1 * b)
    apart["high"].SetBinContent(b, 2.0 * b)
p.source("apart", apart)

THREE = ("hist", "graph_errors", "hist")  # the second pad in the negative variant
SETTINGS = {  # name: (base plot, kinds of pads 1, 2, ..., setup)
    "range in one pad": ("1d_3x1", THREE, lambda pl: pl[2]["Y"].SetRange(0.5, 2000.0)),
    "range inside the bins of a histogram": ("1d_1x2", ("graph_errors", "hist"), lambda pl: pl[0]["X"].SetRange(1.3, 4.6)),
    "range inside the bins of a histogram, explicit group": ("1d_1x2_gap", ("graph_errors", "hist"), lambda pl: (pl.ShareAxis("X", [1, 2]), pl[1]["X"].SetRange(1.3, 4.6))),
    "range inside bins that differ": ("1d_1x2", (), lambda pl: (pl[1].AddData("whole", "apart"), pl[2].AddData("shifted", "apart"), pl[0]["X"].SetRange(1.3, 4.6))),
    "minimum above the data of one pad": ("1d_2x1", (), lambda pl: (pl[1].AddData("low", "apart"), pl[2].AddData("high", "apart"), pl[0]["Y"].SetMinRange(5.0))),
    "range in pad 0": ("1d_3x1", THREE, lambda pl: pl[0]["Y"].SetRange(-7.0, 30.0)),
    "differing ranges": ("1d_3x1", THREE, lambda pl: (pl[1]["Y"].SetRange(0.0, 10.0), pl[3]["Y"].SetRange(0.0, 20.0))),
    "log in one pad": ("1d_3x1", THREE, lambda pl: pl[3]["Y"].SetLog()),
    "log in pad 0": ("1d_3x1", THREE, lambda pl: pl[0]["Y"].SetLog()),
    "log with a range from zero": ("1d_3x1", THREE, lambda pl: [pl[pad]["Y"].SetLog().SetRange(0.0, 5000.0) for pad in (1, 2, 3)]),
    "room in pad 0": ("1d_3x1", THREE, lambda pl: pl[0]["Y"].SetRoomAboveMax(0.3)),
    "room in pad 0, each pad on its own": ("1d_3x1", THREE, lambda pl: (pl[0]["Y"].SetRoomAboveMax(0.3), pl.ShareAxis("Y", []))),
    "z range in a map": ("2d_2x1", ("hist2d", "hist3d"), lambda pl: pl[1]["Z"].SetRange(1.0, 30.0)),
    "C range in a 3d histogram": ("2d_2x1", ("hist2d", "hist3d"), lambda pl: pl[2]["C"].SetRange(1.0, 30.0)),
    "C title of 3d histograms": ("2d_2x1", ("hist3d", "hist3d"), lambda pl: pl[1]["C"].SetTitle("contents")),
    "time format in one pad": ("1d_1x2", ("hist", "hist"), lambda pl: pl[1]["X"].SetTimeFormat("%d.%m")),
    "undone": ("1d_3x1", THREE, lambda pl: pl.ShareAxis("Y", [])),
    "regrouped": ("1d_3x1", THREE, lambda pl: pl.ShareAxis("Y", [3])),
    "listed twice": ("1d_3x1", THREE, lambda pl: (pl.ShareAxis("X", [1, 2]), pl.ShareAxis("X", [2, 3]))),
    "given twice": ("1d_2x1_gap", ("hist", "graph_errors"), lambda pl: (pl.ShareAxis("Y", [1, 2]), pl.ShareAxis("Y", [2, 1]))),
    "left explicit group": ("1d_2x1_gap", ("hist", "graph_errors"), lambda pl: (pl.ShareAxis("Y", [1, 2]), pl.ShareAxis("Y", [2]))),
    "missing pad": ("1d_2x1_gap", ("hist", "graph_errors"), lambda pl: pl.ShareAxis("Y", [1, 7, 2])),
    "pad drawing nothing": ("1d_3x1", ("hist", "graph_errors"), lambda pl: (pl[3].AddText(0.5, 0.5, "text"), pl.ShareAxis("X", [1, 3]))),
    "spacing": (S.PanelLayout([[S.Panel(), S.Panel().SpacingLeft(20.0)]]), ("hist", "graph_errors"), lambda pl: None),
    "span": (S.PanelLayout([[S.Panel(2, 1).Span(2)], [S.Gap()], [S.Panel(), S.Panel()]]), THREE, lambda pl: None),
    "ratio": ("1d_ratio", ("hist",), lambda pl: pl[2].AddRatio(["hist", "inputs"], ["hist_counts", "inputs"])),
    "ratios of a grid": ("1d_2x1_ratio", ("hist", "graph_errors", "hist", "graph"), lambda pl: None),
    "grid": ("1d_2x2", ("hist", "graph_errors", "hist", "graph"), lambda pl: None),
}
for i, (what, (base, kinds, setup)) in enumerate(SETTINGS.items()):
    if isinstance(base, str):
        plot = S.Plot(f"s{i}", chunks.add(f"s{i}"), base)
    else:
        plot = S.Plot(f"s{i}", base)
        plot.SetGroup(chunks.add(f"s{i}"))
    for padID, kind in enumerate(kinds, 1):
        add_data(plot[padID], kind, source_of("negative" if padID == 2 else "normal"), "negative" if padID == 2 else "normal")
    setup(plot)
    p.pm.AddPlot(plot)

# colour-scale cells and z groups of own layouts
CELLS = {  # name: (rows of the layout, kind by pad (variant huge for the pads listed in huge), huge, z groups)
    "a cell per row": ([[S.Panel(), S.Panel(), S.ColorScale()], [S.Panel(), S.Panel(), S.ColorScale()]], {1: "hist2d", 2: "hist2d", 4: "hist2d", 5: "hist2d"}, (5,), ([1, 2], [4, 5])),
    "a cell in front naming its panel": ([[S.ColorScale(2), S.Panel(), S.Panel()]], {2: "hist2d", 3: "hist2d"}, (3,), ([2, 3],)),
    "a cell without z group": ([[S.Panel(), S.Panel(), S.ColorScale()]], {1: "hist2d", 2: "hist2d"}, (2,), ()),
    "z shared without a cell": ([[S.Panel().ColorScale(), S.Gap(), S.Panel().ColorScale()]], {1: "hist2d", 2: "hist2d"}, (2,), ([1, 2],)),
    "map with projections and a hole": ([[S.Panel(1, 0.37), S.Hole().Span(2)], [S.Panel(), S.Panel(0.37, 1), S.ColorScale(2)]], {1: "hist", 2: "hist2d", 3: "hist"}, (2,), ()),
    "map with a projection set off": ([[S.Panel(), S.Panel(0.37, 1).SpacingLeft(10), S.ColorScale(1)]], {1: "hist2d", 2: "hist"}, (1,), ()),
}
for name, variant in (("zref_normal", "normal"), ("zref_huge", "huge")):  # the z range of a map on its own
    plot = S.Plot(name, chunks.add(name), "2d")
    add_data(plot[1], "hist2d", source_of(variant), variant)
    p.pm.AddPlot(plot)
for i, (what, (rows, kinds, huge, groups)) in enumerate(CELLS.items()):
    plot = S.Plot(f"cell{i}", S.PanelLayout(rows))
    plot.SetGroup(chunks.add(f"cell{i}"))
    for padID, kind in kinds.items():
        variant = "huge" if padID in huge else "normal"
        data = add_data(plot[padID], kind, source_of(variant), variant)
        if kind == "hist" and padID == 3 and what.startswith("map with projections"):
            data.SetDrawOption(S.hbars)
    for group in groups:
        plot.ShareAxis("Z", group)
    p.pm.AddPlot(plot)

# titles drawn once
TITLES = {  # name: (base plot, number of pads, x titles of the pads (y titles all "counts"), setup, expected common x titles, common y titles)
    "same titles": ("1d_3x1", 3, ("pt", "pt", "pt"), lambda pl: None, ["pt"], []),
    "centred": ("1d_3x1", 3, ("pt", "pt", "pt"), lambda pl: pl[0]["X"].SetTitleCenter(), ["pt"], []),
    "own titles": ("1d_3x1", 3, ("a", "b", "c"), lambda pl: None, [], []),
    "no common titles": ("1d_3x1_own", 3, ("pt", "pt", "pt"), lambda pl: None, [], []),
    "with a gap": ("1d_2x1_gap", 2, ("pt", "pt"), lambda pl: None, [], []),
    "grid": ("1d_2x2", 4, ("pt",) * 4, lambda pl: None, ["pt"], ["counts"]),
    "grid with ratios": ("1d_2x1_ratio", 4, ("pt",) * 4, lambda pl: None, ["pt"], ["counts"]),
}
own = S.PlotManager.MakeBasePlot("1d_3x1", S.PanelLayout().SetCommonTitles(False))
own.SetName("1d_3x1_own")
p.pm.AddBasePlot(own)
for i, (what, (base, nPads, titles, setup, _, _)) in enumerate(TITLES.items()):
    plot = S.Plot(f"t{i}", chunks.add(f"t{i}"), base)
    for padID, title in enumerate(titles, 1):
        add_data(plot[padID], "hist")
        plot[padID]["X"].SetTitle(title)
        plot[padID]["Y"].SetTitle("counts")
    setup(plot)
    p.pm.AddPlot(plot)

refused = python("import SciRooPlot as S\nplot = S.Plot('a', 'b', '1d_2x1')\nplot.ShareAxis('W', [1, 2])\nplot.ShareAxis('Y', [0, 1])\n")
check("ShareAxis with an unknown axis warns when defined", any("ShareAxis needs the axis 'X', 'Y' or 'Z' (got 'W')" in line for line in refused.lines()), refused.tail())
check("ShareAxis with pad 0 warns when defined", any("pad 0" in line for line in refused.warnings()), refused.tail())

# a log z axis in a z group of a 3d histogram (first) and a map: the cell shows the map's log scale, the warning names the 3d histogram,
# also with the log scale set in pad 0
for name, setLog in (("th3_first_log", lambda pl: pl[2]["Z"].SetLog()), ("th3_first_log0", lambda pl: pl[0]["Z"].SetLog())):
    plot = S.Plot(name, chunks.add(name), "2d_2x1")
    add_data(plot[1], "hist3d")
    add_data(plot[2], "hist2d")
    setLog(plot)
    p.pm.AddPlot(plot)
# the colour scale of 3d histograms in a cell with fonts in pixels: labels and title in the sizes of the panels, as that of a map
for kind in ("hist3d", "hist2d"):
    plot = S.Plot(f"pixels_{kind}", chunks.add(f"pixels_{kind}"), "2d_2x1")
    plot[0].SetDefaultTextFont(43).SetDefaultTextSize(24)
    add_data(plot[1], kind)
    add_data(plot[2], kind)
    p.pm.AddPlot(plot)

run = chunks.plot(p)
check("the plot runs wrote their files", not run.unwritten(), " | ".join(run.unwritten()))
with run.held(colours=False):
    for name in ("th3_first_log", "th3_first_log0"):
        cell = run.pad(name, 3)
        said = [line for line in run.warnings("whose boxes ROOT colours linearly") if f"Plot {name} from group " in line]
        check(f"a 3d histogram first in a z group with a log map: the cell shows the log scale, one warning naming the 3d histogram ({name})", cell and cell.GetLogz() and len(said) == 1 and "Pad 1" in said[0], f"cell log {cell.GetLogz() if cell else None}, {said}")
    pixelSizes = {}
    for kind in ("hist3d", "hist2d"):
        cell = run.pad(f"pixels_{kind}", 3)
        scale = cell.GetPrimitive("color_scale_pad_3") if cell else None
        pixelSizes[kind] = (scale.GetZaxis().GetLabelSize(), scale.GetZaxis().GetTitleFont() % 10) if scale else None
check("the colour scale of 3d histograms in a cell with fonts in pixels: labels as large as for maps", pixelSizes["hist3d"] is not None and pixelSizes["hist3d"] == pixelSizes["hist2d"], str(pixelSizes))
errors = run.errors()
check("no errors", not errors, " | ".join(errors[:5]))


def axis_range(name, pad, axis):
    if axis == "Z":
        frame = run.frame_hist(name, pad)
        return (frame.GetMinimum(), frame.GetMaximum()) if frame else None
    frame = run.frame(name, pad)
    return frame[axis] if frame else None


def same(a, b):
    return a is not None and b is not None and close(a[0], b[0], 1e-6) and close(a[1], b[1], 1e-6)


def union(a, b):
    return (min(a[0], b[0]), max(a[1], b[1]))


def own_scale(name, padID):
    frame = run.frame_hist(name, padID)
    return bool(frame and frame.GetListOfFunctions().FindObject("palette"))


def compare_pair(prefix, i, c, axis):
    what = describe(c)
    alone = [axis_range(f"{prefix}{i}_False", pad, axis) for pad in (1, 2)]
    shared = [axis_range(f"{prefix}{i}_True", pad, axis) for pad in (1, 2)]
    if None in alone + shared:
        check(f"plots made: {what}", False, " | ".join(line for line in run.errors() if f"{prefix}{i}_" in line)[:300])
        return
    # an axis with bin labels cannot be widened: one narrower than the union is left out (with two pads: nothing is shared, both keep their
    # own ranges), it shows its labels where the layout hides them, and an explicit group says that it leaves it out
    members = [1, 2]
    while True:
        u = alone[members[0] - 1]
        for pad in members[1:]:
            u = union(u, alone[pad - 1])
        out = [pad for pad in members if prefix == "p" and axis == "X" and "labels" in DATA_KINDS[(c["first"], c["second"])[pad - 1]][2] and not same(alone[pad - 1], u)]
        if not out:
            break
        members.remove(out[0])
    labelled = [pad for pad in (1, 2) if pad not in members]
    if labelled:
        check(f"an axis with bin labels shares nothing: both pads keep their own {axis} ranges: {what}", all(same(a, b) for a, b in zip(shared, alone)), f"{shared}, alone {alone}")
        sizes = [run.frame_hist(f"{prefix}{i}_True", pad).GetXaxis().GetLabelSize() for pad in labelled]
        check(f"an axis with bin labels shows them: {what}", all(size > 0 for size in sizes), str(sizes))
        said = [w for w in run.warnings("its axis has bin labels, which cannot be widened to a common range") if f"Plot {prefix}{i}_True from group " in w]
        check(f"a warning says that the axis with bin labels is left out, for touching panels with the remedy: {what}", len(said) == len(labelled) and all(("Gap()" in w) == (c["group"] == "layout") for w in said), str(said))
        return
    want = union(*alone)
    check(f"both pads show the union of their own {axis} ranges: {what}", same(shared[0], want) and same(shared[1], want), f"{shared}, alone {alone}")
    if prefix == "z":
        polygons = [(obj.GetMinimum(), obj.GetMaximum()) for pad in (1, 2) for obj in run.objects(f"{prefix}{i}_True", pad) if obj.InheritsFrom("TH2Poly")]
        if polygons:
            check(f"polygons are coloured over the common range, as the scale shows it: {what}", all(same(own, want) for own in polygons), f"{polygons}, common {want}")
    if prefix == "z" and c["group"] == "cell":
        cell = run.pad(f"{prefix}{i}_True", 3)
        scale = cell.GetPrimitive("color_scale_pad_3") if cell else None
        check(f"the colour-scale cell shows the union: {what}", scale and same((scale.GetMinimum(), scale.GetMaximum()), want), f"{(scale.GetMinimum(), scale.GetMaximum()) if scale else 'no scale'}, expected {want}")
        check(f"the cell draws the scale of a flat map (no 3d view): {what}", scale and scale.GetDimension() == 2 and not cell.GetView(), f"dimension {scale.GetDimension()}, view {bool(cell.GetView())}" if scale else "no scale")
        check(f"the panels draw no colour scale of their own: {what}", not any(own_scale(f"{prefix}{i}_True", pad) for pad in (1, 2)), str([own_scale(f"{prefix}{i}_True", pad) for pad in (1, 2)]))


for prefix, todo, axisOf in (("p", pairs, lambda c: c["axis"]), ("z", zpairs, lambda c: "Z")):
    for i, c in enumerate(todo):
        with run.held(colours=False):  # thousands of canvases: each pair frees those it read
            compare_pair(prefix, i, c, axisOf(c))
# a log colour axis does not reach a 3d histogram of the group (ROOT colours its boxes linearly): said once
linear = run.warnings("whose boxes ROOT colours linearly")
for i, c in enumerate(zpairs):
    expected = c["log"] and c["first"] not in DATA_3D and c["second"] in DATA_3D
    warned = [line for line in linear if f"Plot z{i}_True from group " in line]
    check(f"a log scale not reaching the 3d histogram is warned about{'' if expected else ' only there'}: {describe(c)}", len(warned) == (1 if expected else 0) and (not expected or "Pad 2" in warned[0]), str(warned))
leftOut = run.warnings("is left out of the pads sharing")
besides = run.hints("are hidden beside pad")
for i, c in enumerate(views):
    what = describe(c)
    alone = [run.frame(f"v{i}_False", pad) for pad in (1, 2)]
    shared = [run.frame(f"v{i}_True", pad) for pad in (1, 2)]
    if None in alone + shared:
        check(f"plots made: {what}", False, " | ".join(line for line in run.errors() if f"v{i}_" in line)[:300])
        continue
    check(f"the flat pad keeps its own {c['axis']} range beside a drawing without flat frame: {what}", same(shared[1][c["axis"]], alone[1][c["axis"]]), f"{shared[1]}, alone {alone[1]}")
    warned = [line for line in leftOut if f"Plot v{i}_True from group " in line]
    if c["group"] == "explicit":
        check(f"an explicit group warns that it leaves out the pad without flat frame: {what}", len(warned) == 1 and "Pad 1" in warned[0], str(warned))
    else:
        check(f"the layout leaves it out silently: {what}", not warned, str(warned))
    # the flat pad right of the drawing keeps its y labels hidden (no room for them), with a hint; below it (x) the drawing shows its own
    for shared in (True, False):
        warned = [line for line in besides if f"Plot v{i}_{shared} from group " in line]
        expected = c["group"] == "layout" and c["axis"] == "Y"
        check(
            f"a flat pad beside the drawing hints that its hidden {c['axis'].lower()} axis is not shared{'' if expected else ' only where it touches'}: {what} shared={shared}",
            len(warned) == (1 if expected else 0) and (not expected or "The y labels and title of pad 2 are hidden beside pad 1" in warned[0]),
            str(warned),
        )

names = {what: f"s{i}" for i, what in enumerate(SETTINGS)}


def ranges(what, axis="Y", pads=(1, 2, 3)):
    return [axis_range(names[what], pad, axis) for pad in pads]


def warned(what, text):
    return [line for line in run.warnings(text) if f"Plot {names[what]} from group " in line]


check("a range set in one pad holds for the whole group", all(same(r, (0.5, 2000.0)) for r in ranges("range in one pad")), str(ranges("range in one pad")))
check("a range set in pad 0 holds for the whole group", all(same(r, (-7.0, 30.0)) for r in ranges("range in pad 0")), str(ranges("range in pad 0")))
for what in ("range inside the bins of a histogram", "range inside the bins of a histogram, explicit group"):
    got = ranges(what, "X", (1, 2))
    check(f"{what}: both pads show the whole bins of the histogram, without a warning", same(*got) and got[0][0] <= 1.3 and got[0][1] >= 4.6 and not warned(what, "show different ranges"), str(got))
got = ranges("minimum above the data of one pad", "Y", (1, 2))
check("a minimum above the data of one pad holds for both", same(*got) and close(got[0][0], 5.0, 1e-6) and got[0][1] > 20.0, str(got))
check("a range inside bins that differ between the pads (no common frame): one warning giving both ranges", len(warned("range inside bins that differ", "Pads 1 and 2 share the X axis but show different ranges")) == 1, str(ranges("range inside bins that differ", "X", (1, 2))))
check("differing ranges: the first pad's holds for all", all(same(r, (0.0, 10.0)) for r in ranges("differing ranges")), str(ranges("differing ranges")))
check("differing ranges are warned about", len(warned("differing ranges", "set different maxima")) == 1, str(run.warnings("set different")))
for what in ("z range in a map", "C range in a 3d histogram"):
    hists = [run.frame_hist(names[what], pad) for pad in (1, 2)]
    got = [(h.GetMinimum(), h.GetMaximum()) if h else None for h in hists]
    check(f"{what}: the colour axis of the map (z) and of the 3d histogram (its contents) has the range", all(g and same(g, (1.0, 30.0)) for g in got), str(got))
    zAxis = hists[1].GetZaxis() if hists[1] else None
    check(f"{what}: the binned z axis of the 3d histogram keeps its range", zAxis and zAxis.GetFirst() == 1 and zAxis.GetLast() == zAxis.GetNbins(), f"bins {zAxis.GetFirst()} to {zAxis.GetLast()} of {zAxis.GetNbins()}" if zAxis else "no frame")
cell = run.pad(names["C title of 3d histograms"], 3)
scale = cell.GetPrimitive("color_scale_pad_3") if cell else None
check("the cell of 3d histograms shows the title of their contents", scale and scale.GetZaxis().GetTitle() == "contents", scale.GetZaxis().GetTitle() if scale else "no scale")
for what in ("log in one pad", "log in pad 0"):
    pads = [run.pad(names[what], pad) for pad in (1, 2, 3)]
    check(f"{what}: log in every pad of the group", all(q and q.GetLogy() for q in pads), str([q.GetLogy() if q else None for q in pads]))
    check(f"{what}: one range", all(same(r, ranges(what)[0]) for r in ranges(what)), str(ranges(what)))
fromZero = ranges("log with a range from zero")
check("a range a log scale cannot start at: the pads start at one automatic minimum", all(same(r, fromZero[0]) for r in fromZero) and fromZero[0] and fromZero[0][0] > 0.0 and same((fromZero[0][1],) * 2, (5000.0,) * 2), str(fromZero))
check("a range a log scale cannot start at is warned about for each pad", len(run.warnings("a log scale shows only positive values")) == 3, str(run.warnings("a log scale shows")))
room, alone = ranges("room in pad 0"), ranges("room in pad 0, each pad on its own")
want = union(union(alone[0], alone[1]), alone[2])
check("room in pad 0: the union of the ranges the pads get with their room on their own", all(same(r, want) for r in room), f"{room}, expected {want}")
frames = [run.frame_hist(names["time format in one pad"], pad) for pad in (1, 2)]
check("a time format set in one pad holds for the whole group", all(f and f.GetXaxis().GetTimeDisplay() and f.GetXaxis().GetTimeFormat().startswith("%d.%m") for f in frames), str([(f.GetXaxis().GetTimeDisplay(), f.GetXaxis().GetTimeFormat()) if f else None for f in frames]))
undone = ranges("undone")
check("ShareAxis(axis, {}) undoes the axes of touching panels", not same(undone[0], undone[1]), str(undone))
check("undoing the axes of touching panels warns that the layout shows the axis once", len(warned("undone", "The layout shows the Y axis of pads 1, 2, 3 once")) == 1, str(run.warnings("layout shows")))
regrouped = ranges("regrouped")
check("a single pad leaves its group, the others keep sharing", same(regrouped[0], regrouped[1]) and not same(regrouped[2], regrouped[0]), str(regrouped))
check("regrouping touching panels warns that the layout shows the axis once", len(warned("regrouped", "The layout shows the Y axis of pads 1, 2, 3 once")) == 1, str(run.warnings("layout shows")))
twice = [axis_range(names["listed twice"], pad, "X") for pad in (2, 3)]
check("a pad listed in two groups: the later group holds", same(twice[0], twice[1]), str(twice))
check("a pad listed in two groups is warned about", len(warned("listed twice", "Pad 2 is listed in two groups")) == 1, str(run.warnings("listed")))
aboutGroups = run.warnings("listed in two groups") + run.warnings("ayout shows the")
check("the warnings about the groups of a plot name it once, in the line above them", aboutGroups and all(line.count(" from group ") == 1 for line in aboutGroups), " | ".join(aboutGroups[:2]))
again = ranges("given twice", pads=(1, 2))
check("the same group given twice shares, without a warning", same(again[0], again[1]) and not warned("given twice", "listed in two groups"), f"{again} {run.warnings('listed')}")
left = ranges("left explicit group", pads=(1, 2))
check("a single pad leaves a group of ShareAxis", not same(left[0], left[1]), str(left))
check("a single pad leaving a group of ShareAxis is not warned about", not warned("left explicit group", "listed in two groups"), str(run.warnings("listed")))
missing = ranges("missing pad", pads=(1, 2))
check("a pad the plot does not have is left out, the others share", same(missing[0], missing[1]), str(missing))
check("a pad the plot does not have is warned about", len(warned("missing pad", "the plot has no pad 7")) == 1, str(run.warnings("no pad 7")))
check("a pad drawing nothing is left out of an explicit group with a warning", len(warned("pad drawing nothing", "Pad 3 is left out of the pads sharing the X axis: it draws nothing")) == 1, str(run.warnings("left out")))
spaced = ranges("spacing", pads=(1, 2))
check("panels apart by a spacing still share y", same(spaced[0], spaced[1]), str(spaced))
spans = [axis_range(names["span"], pad, "X") for pad in (1, 2, 3)]
spansY = [axis_range(names["span"], pad, "Y") for pad in (2, 3)]
check("a panel spanning two columns shares no x with the narrow ones below the gap, these share y", not same(spans[0], spans[1]) and same(spansY[0], spansY[1]), f"x {spans}, y {spansY}")
ratio = [axis_range(names["ratio"], pad, "X") for pad in (1, 2)]
check("panel and ratio share x", same(ratio[0], ratio[1]), str(ratio))
inputs = data_objects()
reference = inputs["hist"].Clone("reference")
reference.Divide(inputs["hist_counts"])
drawn = run.objects(names["ratio"], 2)
check("the ratio pad of 1d_ratio draws the ratio (as TH1::Divide)", not hist_diff(reference, drawn[1] if len(drawn) > 1 else None), hist_diff(reference, drawn[1] if len(drawn) > 1 else None))
grid = {a: [axis_range(names["ratios of a grid"], pad, a) for pad in (1, 2, 3, 4)] for a in "XY"}
check("a grid with ratios: y per row, x per column", same(grid["Y"][0], grid["Y"][1]) and same(grid["Y"][2], grid["Y"][3]) and same(grid["X"][0], grid["X"][2]) and same(grid["X"][1], grid["X"][3]), str(grid))
grid = {a: [axis_range(names["grid"], pad, a) for pad in (1, 2, 3, 4)] for a in "XY"}
check("a 2x2 grid: y per row, x per column", same(grid["Y"][0], grid["Y"][1]) and same(grid["Y"][2], grid["Y"][3]) and same(grid["X"][0], grid["X"][2]) and same(grid["X"][1], grid["X"][3]), str(grid))
known = (
    "set different maxima",
    "a log scale shows only positive values",
    "The layout shows",
    "listed in two groups",
    "no pad 7",
    "is left out of the pads sharing",
    "but show different ranges of it",
    "The range 5 to 1 of the Y axis of pad 1 is empty",  # the minimum above the data of one pad
    "whose boxes ROOT colours linearly",
    "with a log z axis: ROOT then paints its colour scale without colours",
    "implies a text size in pixel",
    "is ignored: ROOT draws 3d data at its positions on a linear axis",  # log z set for pads with a map and a 3d histogram
    "its labels have no room",  # maps on the base plots for 1d data
    "has bin labels and a log scale",  # the random scales of the cases on an axis with bin labels
    "lie on one line or at one place",  # a 2d graph with one point
    "The power of ten of the",  # large values in panels touching the one above (ROOT writes the factor above the frame)
    "lies entirely below the frame",  # the minimum above the data of one pad: said of the picture with the common range
)  # ROOT on the pixel-font plots
extra = [line for line in run.lines("WARN") if not any(k in line for k in known)]
check("no other warnings", not extra, " | ".join(extra[:5]))

zalone = {v: axis_range(f"zref_{v}", 1, "Z") for v in ("normal", "huge")}


def cell_range(name, padID):
    cell = run.pad(name, padID)
    scale = cell.GetPrimitive(f"color_scale_pad_{padID}") if cell else None
    return (scale.GetMinimum(), scale.GetMaximum()) if scale else None


cells = {what: f"cell{i}" for i, what in enumerate(CELLS)}
both = union(zalone["normal"], zalone["huge"])
name = cells["a cell per row"]
check("a cell per row shows the z range of its row", same(cell_range(name, 3), zalone["normal"]) and same(cell_range(name, 6), both), f"{cell_range(name, 3)}, {cell_range(name, 6)}")
check("panels showing their scale in a cell draw none of their own", not any(own_scale(name, padID) for padID in (1, 2, 4, 5)))
name = cells["a cell in front naming its panel"]
check("a cell in front naming its panel shows the z range of its group", same(cell_range(name, 1), both), str(cell_range(name, 1)))
name = cells["a cell without z group"]
check("a cell without z group shows the scale of the panel on its left", same(cell_range(name, 3), zalone["huge"]) and same(axis_range(name, 1, "Z"), zalone["normal"]), f"cell {cell_range(name, 3)}, pad 1 {axis_range(name, 1, 'Z')}")
name = cells["z shared without a cell"]
check("z shared without a cell: both panels keep their scales, with the common range", own_scale(name, 1) and own_scale(name, 2) and same(axis_range(name, 1, "Z"), both) and same(axis_range(name, 2, "Z"), both), f"{axis_range(name, 1, 'Z')}, {axis_range(name, 2, 'Z')}")
for what in ("map with projections and a hole", "map with a projection set off"):
    name = cells[what]
    cell, mapPad = (4, 2) if "hole" in what else (3, 1)
    check(f"the cell shows the scale of the map it names: {what}", same(cell_range(name, cell), zalone["huge"]), str(cell_range(name, cell)))
    check(f"the map draws no scale of its own: {what}", not own_scale(name, mapPad))
name = cells["map with projections and a hole"]
check("map with projections and a hole: projection and map share x", same(axis_range(name, 1, "X"), axis_range(name, 2, "X")), f"{axis_range(name, 1, 'X')}, {axis_range(name, 2, 'X')}")

for i, (what, (base, nPads, titles, _, wantX, wantY)) in enumerate(TITLES.items()):
    canvas = run.canvas(f"t{i}")
    common = {a: [o for o in canvas.GetListOfPrimitives() if o.GetName().startswith(f"common_title_{a}")] if canvas else [] for a in "XY"}
    check(f"common x titles {wantX}: {what}", [o.GetTitle() for o in common["X"]] == wantX, str([o.GetTitle() for o in common["X"]]))
    check(f"common y titles {wantY}: {what}", [o.GetTitle() for o in common["Y"]] == wantY, str([o.GetTitle() for o in common["Y"]]))
    kept = [run.frame_hist(f"t{i}", pad).GetXaxis() for pad in range(1, nPads + 1)] if canvas else []
    if wantX:
        check(f"the panels lose their own x titles: {what}", all(not a.GetTitle() or a.GetTitleSize() == 0 for a in kept), str([(a.GetTitle(), a.GetTitleSize()) for a in kept]))
    else:
        check(f"the panels keep their own x titles: {what}", all(a.GetTitle() and a.GetTitleSize() > 0 for a in kept), str([(a.GetTitle(), a.GetTitleSize()) for a in kept]))
    if wantX and base == "1d_3x1":
        pads = [canvas.GetPrimitive(f"Pad_{pad}") for pad in (1, 3)]
        left = pads[0].GetAbsXlowNDC() + pads[0].GetLeftMargin() * pads[0].GetAbsWNDC()
        right = pads[1].GetAbsXlowNDC() + (1 - pads[1].GetRightMargin()) * pads[1].GetAbsWNDC()
        centred = what == "centred"
        x = common["X"][0].GetX()
        check(
            f"the common title {'centred under' if centred else 'at the right end of'} the row: {what}",
            abs(x - (0.5 * (left + right) if centred else right)) < 1e-3 and common["X"][0].GetTextAlign() == (22 if centred else 32),
            f"at {x:.4f} (row {left:.4f} to {right:.4f}), align {common['X'][0].GetTextAlign()}",
        )

# a plot painted again since its pads get other ranges on their own than their union: the errors of the first paint are given once (as
# for the same plot painted once), new ones of the second paint would still be given
painted = Project("shared_errors", bases=("1d_2x1",))
spectrum = ROOT.TH1D("spectrum", "", 10, 0.0, 10.0)
for b in range(1, 11):
    spectrum.SetBinContent(b, b)
painted.source("s", {"spectrum": spectrum})
for name, scale in (("once", 1.0), ("again", 2.0), ("later", 1.0)):  # later: made after the plot painted again
    plot = S.Plot(name, "errors", "1d_2x1")
    plot[1].AddData("spectrum", "s").Scale(scale)
    plot[2].AddData("spectrum", "s")
    plot[2].AddText(0.3, 0.5, "#frac{a}{")  # an unbalanced brace: ROOT's errors at every paint of the text
    plot[2].AddText(1.5, 1.5, "outside").SetPadCoordinates()  # a warning at every paint that is not muted
    painted.pm.AddPlot(plot)
paintedRun = painted.plot()
said = {name: [line for line in paintedRun.messages(name, "errors") if "Error in <" in line] for name in ("once", "again")}
check("the errors of the first paint are not repeated by the second", said["once"] and said["again"] == said["once"], f"{len(said['once'])} errors painted once, {len(said['again'])} painted again")
# with a second mode in the run, which repeats nothing the first one said: the second paint of a plot leaves the later mode as quiet as
# it was for the plots after it
severalModes = painted.plot(mode="root,png")
saidModes = {name: [line for line in severalModes.log.splitlines() if f"Plot {name} from group errors" in line and "lies wholly outside of its pad" in line] for name in ("once", "again", "later")}
check("a warning of each plot is given once in a run of two modes, also for the plot made after one painted again", [len(lines) for lines in saidModes.values()] == [1, 1, 1], str({name: len(lines) for name, lines in saidModes.items()}))
# touching panels of another size share no axis: hinted at for each side of a pad, the side and its axis named
LAYOUTS = {"both": "[[P().Span(1, 2), P(), P()], [P().Span(2, 1)]]", "grid": "[[P(), P()], [P(), P()]]"}
hinted = {}
for name, rows in LAYOUTS.items():
    out = python(f"import SciRooPlot as S\nP = S.Panel\nS.Plot({name!r}, S.PanelLayout({rows}))\n", env={"SCIROOPLOT_VERBOSITY": "hint"})
    hinted[name] = [line.split("Layout: ")[1].split(":")[0] for line in out.text.splitlines() if "touches a panel of another" in line]
wanted = ["pad 2 touches a panel of another height left of it", "pad 2 touches a panel of another width below it", "pad 3 touches a panel of another width below it", "pad 4 touches a panel of another height left of it"]
check("a pad touching panels of another size left of it and below it: a hint for each side; none in a plain grid", hinted == {"both": wanted, "grid": []}, str(hinted))
# a panel whose own range is a small part of the range it shares is hinted at; panels with alike ranges are not
out = python(
    f"""
import ROOT
import SciRooPlot as S
high, low = ROOT.TH1D("high", "", 10, 0, 10), ROOT.TH1D("low", "", 10, 0, 10)
for i in range(1, 11):
    high.SetBinContent(i, 200 * i)
    low.SetBinContent(i, 5 + 0.2 * i)
pm = S.PlotManager()
pm.SetOutputDirectory({p.path("squeezed")!r})
pm.AddBasePlot(S.PlotManager.MakeBasePlot("1d_2x1"))
pm.AddDataSource("src", [high, low])
for name, second in (("squeezed", "low"), ("alike", "high")):
    plot = S.Plot(name, "g", "1d_2x1")
    plot[1].AddData("high", "src")
    plot[2].AddData(second, "src")
    pm.AddPlot(plot)
pm.GeneratePlots("png")
""",
    env={"SCIROOPLOT_VERBOSITY": "hint"},
)
hinted = out.lines("its data are squeezed")
check("a panel squeezed by the y axis it shares is hinted at once, panels with alike ranges are not", len(hinted) == 1 and "squeezed" in hinted[0].split(":")[0] and "Pad 2" in hinted[0], " | ".join(hinted) or out.tail())
# a plot painted again with the common range of its panels gets the hints of the picture it ends with: data cut off by the frame of
# its own pad alone is not cut off in the common range (no hint); its looks are compared with those of the other plots of the run
out = python(
    f"""
import ROOT
import SciRooPlot as S
flat, reaching, far = ROOT.TH1D("flat", "", 10, 0, 10), ROOT.TH1D("reaching", "", 10, 0, 10), ROOT.TH1D("far", "", 10, 0, 10)
for i in range(1, 11):
    flat.SetBinContent(i, 5 + 0.5 * i)
    reaching.SetBinContent(i, 6 + 1.5 * i)
    far.SetBinContent(i, 20 + 2 * i)
pm = S.PlotManager()
pm.SetOutputDirectory({p.path("repainted")!r})
pm.AddBasePlot(S.PlotManager.MakeBasePlot("1d_2x1"))
pm.AddDataSource("src", [flat, reaching, far])
for name, color in (("first", S.kRed + 1), ("second", S.kBlue + 1)):
    plot = S.Plot(name, "g", "1d_2x1")
    plot[0]["X"].SetTitle("x")
    plot[0]["Y"].SetTitle("y")
    plot[1].AddData("flat", "src").SetColor(color)
    plot[1].AddData("reaching", "src").SetColor(S.kGreen + 2)
    plot[2].AddData("far", "src").SetColor(S.kBlack)
    plot[1].AddLegend()
    pm.AddPlot(plot)
pm.GeneratePlots("png")
""",
    env={"SCIROOPLOT_VERBOSITY": "hint"},
)
check("a plot painted again with a common range: no hint at data cut off by the range of the first paint", not out.lines("cut off"), " | ".join(out.lines("cut off")) or out.tail())
check("a plot painted again with a common range: its looks are compared across the plots of the run", len(out.lines("Input flat:src is drawn with another colour")) == 1, out.tail())

# a range ending inside a bin: the same range in both pads, in a histogram above a graph, on linear and log axes
inside = Project("shared_inside", bases=("1d_ratio",))
spectrum = ROOT.TH1D("spectrum", "", 19, 0.5, 10.0)
for b in range(1, 20):
    spectrum.SetBinContent(b, 1e4 * math.exp(-0.3 * b))
points = ROOT.TGraph(5)
points.SetName("points")
for b in range(5):
    points.SetPoint(b, 0.7 + 2.5 * b, 1.0 + 0.1 * b)
inside.source("s", {"spectrum": spectrum, "points": points})
for log in (False, True):
    for low, high in ((None, 7.3), (1.2, 7.3), (1.0, 7.5)):
        plot = S.Plot(f"log{log}_{low}_{high}".replace(".", "p"), "inside", "1d_ratio")
        plot[1].AddData("spectrum", "s")
        plot[2].AddData("points", "s")
        plot[0]["X"].SetLog(log)
        if low is None:
            plot[0]["X"].SetMaxRange(high)
        else:
            plot[0]["X"].SetRange(low, high)
        inside.pm.AddPlot(plot)
insideRun = inside.plot("inside")
for log in (False, True):
    for low, high in ((None, 7.3), (1.2, 7.3), (1.0, 7.5)):
        name = f"log{log}_{low}_{high}".replace(".", "p")
        upper, lower = (insideRun.frame(name, "inside", pad)["X"] for pad in (1, 2))
        check(f"a shared x range {low} to {high} ending inside a bin is the same in both pads{' (log x)' * log}", same(upper, lower) and close(upper[1], 7.5, 1e-6), f"{upper}, {lower}")
        check(f"no message about different ranges: {low} to {high}{' (log x)' * log}", not [m for m in insideRun.messages(name, "inside") if "show different ranges" in m], str(insideRun.messages(name, "inside")))

# a log scale for pads sharing an axis, one of them without positive data: it keeps the scale and takes the range of the others, whichever it is;
# without positive data in any pad the scale is ignored in all, with a warning for each
empty = Project("shared_empty", bases=("1d_3x1", "2d_2x1"))
filled = ROOT.TH1D("filled", "", 20, 0.0, 10.0)
for b in range(1, 21):
    filled.SetBinContent(b, 1000.0 * math.exp(-0.4 * b))
decades = ROOT.TH2D("decades", "", 10, 0.0, 10.0, 10, 0.0, 10.0)
for b in range(1, 11):
    for c in range(1, 11):
        decades.SetBinContent(b, c, 10.0 ** ((b + c - 2) / 4.0))
empty.source("s", {"filled": filled, "nothing": ROOT.TH1D("nothing", "", 20, 0.0, 10.0), "decades": decades, "blank": ROOT.TH2D("blank", "", 10, 0.0, 10.0, 10, 0.0, 10.0)})
ROWS = {"all": ("filled",) * 3, "first": ("nothing", "filled", "filled"), "second": ("filled", "nothing", "filled"), "two": ("nothing", "nothing", "filled"), "none": ("nothing",) * 3}
for name, row in ROWS.items():
    plot = S.Plot(name, "empty", "1d_3x1")
    for padID, data in enumerate(row, 1):
        plot[padID].AddData(data, "s")
    plot[0]["Y"].SetLog()
    empty.pm.AddPlot(plot)
MAPS = {"map_all": ("decades", "decades"), "map_first": ("blank", "decades"), "map_second": ("decades", "blank")}
for name, row in MAPS.items():
    plot = S.Plot(name, "empty", "2d_2x1")
    for padID, data in enumerate(row, 1):
        plot[padID].AddData(data, "s")
    plot[0]["Z"].SetLog()
    empty.pm.AddPlot(plot)
# a map whose last y bin alone reaches above zero, beside one with bins above zero: the log y axis they share shows the range of that one in both
for name, low, nBins in (("above", 1.0, 10), ("across", -50.0, 2)):
    bins = ROOT.TH2D(name, "", 4, 1.0, 5.0, nBins, low, low + 99.0 if name == "above" else 50.0)
    for b in range(1, 5):
        for c in range(1, nBins + 1):
            bins.SetBinContent(b, c, b + c)
    empty.source(name, {name: bins})
plot = S.Plot("map_across", "empty", "2d_2x1")
plot[1].AddData("above", "above")
plot[2].AddData("across", "across")
plot[0]["Y"].SetLog()
plot.ShareAxis("Y", [1, 2])
empty.pm.AddPlot(plot)
emptyRun = empty.plot("empty")
across = [emptyRun.pad("map_across", "empty", padID) for padID in (1, 2)]
acrossRanges = [emptyRun.frame("map_across", "empty", padID)["Y"] for padID in (1, 2)]
said = [m for m in emptyRun.messages("map_across", "empty") if "log scale of the Y axis of pad" in m and "is ignored" in m]
check("a map without a bin starting above zero keeps the log scale and the range of the map sharing its axis", all(pad.GetLogy() for pad in across) and same(*acrossRanges) and not said, f"log {[pad.GetLogy() for pad in across]}, {acrossRanges}, {said}")
want = emptyRun.frame("all", "empty", 1)["Y"]
for name in ROWS:
    pads = [emptyRun.pad(name, "empty", padID) for padID in (1, 2, 3)]
    ranges = [emptyRun.frame(name, "empty", padID)["Y"] for padID in (1, 2, 3)]
    said = [m for m in emptyRun.messages(name, "empty") if "log scale of the Y axis of pad" in m and "is ignored" in m]
    if name == "none":
        check("no pad of a row with positive data: no log scale, a warning for each", not any(pad.GetLogy() for pad in pads) and len(said) == 3, f"{[pad.GetLogy() for pad in pads]}, {said}")
    else:
        check(f"pads without positive data keep the log scale and the range of their row ({name})", all(pad.GetLogy() for pad in pads) and all(same(r, want) for r in ranges) and not said, f"log {[pad.GetLogy() for pad in pads]}, {ranges}, expected {want}, {said}")
wantScale = None
for name in MAPS:
    cell = emptyRun.pad(name, "empty", 3)
    scale = cell.GetPrimitive("color_scale_pad_3") if cell else None
    got = (cell.GetLogz(), scale.GetMinimum(), scale.GetMaximum()) if scale else None
    wantScale = wantScale or got
    check(f"the colour scale of maps with a log scale, one of them empty: that of the filled map ({name})", got and got[0] and same(got[1:], wantScale[1:]), f"{got}, both filled {wantScale}")

# one end of the range set for pads sharing an axis, beyond the data of some of them: it applies, without a word; beyond the data of all
# pads the common automatic range is drawn and each pad says so
beyond = Project("shared_beyond", bases=("1d_2x1", "1d_1x2"))
heights = {}
for name, height, first in (("low", 1.0, 0.0), ("high", 100.0, 0.0), ("higher", 200.0, 0.0), ("right", 1.0, 20.0)):
    heights[name] = ROOT.TH1D(name, "", 10, first, first + 10.0)
    for b in range(1, 11):
        heights[name].SetBinContent(b, height + 0.1 * b)
        heights[name].SetBinError(b, 0.01)
beyond.source("s", heights)
ENDS = {  # plot: (base plot, data, axis, upper end, applies)
    "one_pad": ("1d_2x1", ("low", "high"), "Y", 50.0, True),
    "all_pads": ("1d_2x1", ("high", "higher"), "Y", 50.0, False),
    "one_pad_x": ("1d_1x2", ("low", "right"), "X", 15.0, True),
}
for name, (base, row, axis, high, _) in ENDS.items():
    plot = S.Plot(name, "beyond", base)
    for padID, data in enumerate(row, 1):
        plot[padID].AddData(data, "s")
    plot[0][axis].SetMaxRange(high)
    beyond.pm.AddPlot(plot)
beyondRun = beyond.plot("beyond")
for name, (_, row, axis, high, applies) in ENDS.items():
    ranges = [beyondRun.frame(name, "beyond", padID)[axis] for padID in (1, 2)]
    said = [m for m in beyondRun.messages(name, "beyond") if "is empty" in m or "contains no bins" in m]
    if applies:
        check(f"an end beyond the data of one of the pads sharing the axis applies, without a warning ({name})", same(*ranges) and close(ranges[0][1], high, 1e-6) and not said, f"{ranges}, {said}")
    else:
        check(f"an end beyond the data of all pads sharing the axis: their common range and a warning for each ({name})", same(*ranges) and ranges[0][0] < 100.2 and ranges[0][1] > 200.9 and len(said) == 2, f"{ranges}, {said}")
finish()

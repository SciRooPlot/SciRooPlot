"""A box (legend, text, statistics box) is as large as what it shows, as painted in the image the plot is saved as: its rows lie inside
its outline, apart from it (also rows with drawn parts below or above the line, such as #frac), which leaves them no more room than
a margin; the outline of a box is a line (no shadow); a text of a font sized in pixels
(precision 3) has the same size in pixels in any canvas, and so has its box where the smaller side of the pad is the same; at bitmapscale s
everything of a box is s times as large in pixels (within the few % rendered text grows more) and at the same place; an automatic box wider than the frame is
reported as a hint, so is a box at a position set for it that reaches beyond its pad (drawn, cut off at the pad); the hints name the plot,
the box and its pad as show mode does (legend 1 of pad 1), and are printed only from verbosity hint on (not at the default verbosity); a box
wholly outside of its pad is reported as a warning (also at the default verbosity); a text size not fitting its font is warned about naming
the plot and the box or axis as show mode does (text 2, legend 1; the axis of an HBAR frame as the user set it), and a relative one above 2 is lowered to 2. A legend title growing past
the width of the rows widens the box step by step, with a margin on its right as on its left.
Cases: legends (one column, two columns, a title wider than the rows), texts and statistics boxes (also with the under- and overflow cells of a 2d histogram) × a font sized relative to the pad (42) or in pixels (43) × plain
text, TLatex with drawn parts (#sqrt, #frac), unicode, three rows × a wide, square and tall canvas × bitmapscale 1, 2 and 3; at every
bitmapscale a box is at the same place (scaled), also a legend placed by SciRooPlot.
Reference: the png of the plot: the box's outline (drawn red) and its rows (black) found by their colour.
Covers: a #sqrt row measured with a few pixels of garbage, shadows at bitmapscale 2, a legend row with #frac touching the bottom of the outline in a pad taller than wide, precision-3 texts in
tall pads, boxes at bitmapscale 2, and the named cases.
"""

import numpy as np

from srptest import ROOT, Project, S, bitmap, cases, check, describe, finish

CONTENTS = {
    "plain": ["plain text of some length"],
    "latex": ["#sqrt{#it{s}} = 13.6 TeV, #frac{1}{2} #it{p}_{T}^{2}"],
    "unicode": ["ünïcødé → ±∞ µ"],
    "mathtext": ["\\sqrt{s} = 13\\ \\mathrm{TeV}"],  # a backslash: drawn by TMathText
    "rows": ["first row", "a second, longer row", "third"],
}
CANVASES = {"wide": (1000, 600), "square": (600, 600), "tall": (600, 1000)}
FONTS = {42: 0.04, 43: 24.0}
BOXES = ("legend", "legend_columns", "legend_auto", "legend_title", "text", "stats", "stats_cells")  # legend_auto: placed by SciRooPlot; legend_title: a title wider than its rows; stats_cells: the under- and overflows of a 2d histogram ("a | b | c")
SCALES = (1, 2, 3)


def valid(case):
    if case["box"] == "legend_title":
        return case["content"] in ("plain", "rows") and case["canvas"] == "wide"  # rows narrower than the title, the box clear of the frame
    if case["box"] == "stats_cells":
        return case["content"] == "plain" and case["canvas"] == "wide"  # the wide box clear of the data and the frame
    return not case["box"].startswith("stats") or case["content"] == "plain"  # a statistics box shows its values


todo = cases({"box": list(BOXES), "font": list(FONTS), "content": list(CONTENTS), "canvas": list(CANVASES)}, valid, always=lambda c: c["content"] == "plain" or c["canvas"] == "tall")

p = Project("box_sizes")
h = ROOT.TH1D("h", "", 20, 0.0, 10.0)
for b in range(1, 21):
    h.SetBinContent(b, 0.05)
    h.SetBinError(b, 0.01)
h2 = ROOT.TH2D("h2", "", 10, 0.0, 10.0, 10, 0.0, 10.0)
for bx in (0, 9, 10, 11):  # drawn right of the box (BOX draws no fill under it); under- and overflows with long numbers: the cells are the widest lines
    for by in range(12):
        h2.SetBinContent(bx, by, 123456.7 * (bx + by))
p.source("s", {"h": h, "h2": h2})
for i, case in enumerate(todo):
    plot = S.Plot(f"b{i}", "sizes", "1d")
    plot.SetDimensions(*CANVASES[case["canvas"]])
    pad = plot[1]
    rows = CONTENTS[case["content"]]
    data = pad.AddData("h2", "s").SetDrawOption("BOX") if case["box"] == "stats_cells" else pad.AddData("h", "s", rows[0])  # the flows: long numbers in every cell
    data.SetColor(ROOT.kBlue)
    pad["Y"].SetRange(0.0, 1.0)
    font, size = case["font"], FONTS[case["font"]]
    if case["box"].startswith("stats"):
        box = S.StatsBox()
        box.SetPosition(0.2, 0.9)
        (data.SetShowStats("eou", "cells") if case["box"] == "stats_cells" else data.SetShowStats("emr")).SetStatsBox(box)  # with a title: five rows, no cell line (drawn in the border colour) through the middle one
    elif case["box"] == "text":
        box = pad.AddText(0.2, 0.9, rows)
    else:
        title = "a legend title much wider than all of its rows" if case["box"] == "legend_title" else None
        box = pad.AddLegend(title) if case["box"] == "legend_auto" else pad.AddLegend(0.2, 0.9, title)
        for row in rows[1:] + (["fourth", "fifth"] if case["box"] == "legend_columns" else []):
            box.AddEntry(row)
        if case["box"] == "legend_columns":
            box.SetNumColumns(2)
    box.SetPadCoordinates().SetText(font, size, ROOT.kBlack).SetBorder(ROOT.kSolid, 1, ROOT.kRed)
    if case["box"].startswith("stats"):
        data.SetStatsBox(box)
    p.pm.AddPlot(plot)

# a row wider than the frame: an automatic box says so, a box at a position set for it reaching beyond its pad too; a box wholly outside
# of its pad (a position in pixels, above, left of it) is not visible at all
for name, position in (("too_long", ()), ("too_long_fixed", (0.2, 0.9)), ("pixels", (500, 400)), ("above", (0.5, 1.3)), ("left", (-3, 0.5))):
    plot = S.Plot(name, "long", "1d")
    plot[1].AddData("h", "s", "#it{p}_{T} " * 30)
    plot[1].AddLegend(*position)
    plot[1].AddText(*position, "#it{p}_{T} " * 30)
    p.pm.AddPlot(plot)
# a box in user coordinates beyond the axes is told so, not that positions are fractions
plot = S.Plot("user_outside", "long", "1d")
plot[1].AddData("h", "s")
plot[1].AddText(5000.0, 5000.0, "far away").SetUserCoordinates()
p.pm.AddPlot(plot)
# a plot of a few pixels: its sizes are those of the base plot, nothing the user set is wrong
plot = S.Plot("tiny", "long", "1d")
plot.SetDimensions(20, 20)
plot[1].AddData("h", "s")
plot[1]["Y"].SetTitle("y")
p.pm.AddPlot(plot)

# texts with a backslash (drawn by TMathText) that are incomplete formulas, on which ROOT crashes: in every kind of text, and plots after it
FORMULAS = {
    "legend row": ("\\alpha {} row", "\\alpha {\\,} row"),
    "legend title": ("\\sqrt{} title", "\\sqrt{\\,} title"),
    "text": ("{{ }}\\beta text", "{{\\,}}\\beta text"),
    "axis title": ("{\\gamma axis", "{\\gamma axis}"),
    "stats title": ("\\delta stats \\mathrm", "\\delta stats \\mathrm{\\,}"),
    "text without argument": ("\\sqrt", "\\sqrt{\\,}"),
    "text of a fraction": ("\\frac{}{2}", "\\frac{\\,}{2}"),
    "text with an escaped brace": ("{\\alpha\\}", "{\\alpha\\}}"),
    "text ending with a backslash": ("{\\beta x\\", "{\\beta x}"),
    "text with an unmatched bracket": ("\\left( x", "( x"),
    "text starting with an index": ("{}^{14}\\mathrm{C}", "{\\,}^{14}\\mathrm{C}"),
    "text starting with a bare index": ("_\\alpha", "{\\,}_\\alpha"),
}
plot = S.Plot("incomplete", "formulas", "1d")
plot[1].AddData("h", "s", FORMULAS["legend row"][0]).SetShowStats("e", FORMULAS["stats title"][0])
plot[1].AddLegend(FORMULAS["legend title"][0])
for kind, (text, _) in FORMULAS.items():
    if kind.startswith("text"):
        plot[1].AddText(text)
plot[1]["X"].SetTitle(FORMULAS["axis title"][0])
p.pm.AddPlot(plot)
plot = S.Plot("after_formulas", "formulas", "1d")
plot[1].AddData("h", "s")
p.pm.AddPlot(plot)


def measure(img):
    """the outline (red) of the box: its bounding box and the thickness of each of its sides; the bounding box of what is drawn inside
    (anything not white or red); in pixels, rows from the top"""
    r, g, b = (img >> 16) & 0xFF, (img >> 8) & 0xFF, img & 0xFF
    red = (r > 180) & (g < 90) & (b < 90)
    rows, cols = np.nonzero(red)
    if not len(rows):
        return None
    top, bottom, left, right = rows.min(), rows.max(), cols.min(), cols.max()
    midRow, midCol = (top + bottom) // 2, left + 3

    def thickness(line):
        n = 0
        for v in line:
            if not v:
                break
            n += 1
        return n

    sides = (thickness(red[midRow, left:]), thickness(red[midRow, right::-1]), thickness(red[top:, midCol]), thickness(red[bottom::-1, midCol]))
    inner = (slice(top + sides[2], bottom - sides[3] + 1), slice(left + sides[0], right - sides[1] + 1))
    drawn = ((r < 200) | (g < 200) | (b < 200)) & ~red
    drawnRows, drawnCols = np.nonzero(drawn[inner])
    content = None
    if len(drawnRows):
        content = (drawnRows.min() + inner[0].start, drawnRows.max() + inner[0].start, drawnCols.min() + inner[1].start, drawnCols.max() + inner[1].start)
    # what is drawn in black just outside the outline, on its right and below it (a row running beyond the box)
    black = (r < 80) & (g < 80) & (b < 80)
    outsideBlack = black[top : bottom + 1, right + 1 : right + 25].sum() + black[bottom + 1 : bottom + 15, left : right + 1].sum()
    return {"box": (top, bottom, left, right), "sides": sides, "content": content, "outside": outsideBlack}


# a text size that does not fit its font (relative for 42, pixels for 43) is warned about naming the plot and what it is set on
# (named as in show mode: the second text of pad 1 is "text 2"; the axis of a frame drawn with HBAR as the user set it)
FONT_SIZES = {  # plot: (definition, what the warning names)
    "font_text": (lambda pad, data: (pad.AddText(0.2, 0.9, "a text"), pad.AddText(0.2, 0.7, "a second text").SetText(42, 30.0, ROOT.kBlack)), "text 2 of pad 1"),
    "font_legend": (lambda pad, data: (data.SetLegendLabel("row"), pad.AddLegend(0.2, 0.9).SetText(42, 30.0, ROOT.kBlack)), "legend 1 of pad 1"),
    "font_axis": (lambda pad, data: pad["X"].SetTitleFont(43).SetTitleSize(0.04), "the title of the X axis of pad 1"),
    "font_axis_hbar": (lambda pad, data: (data.SetDrawOption(S.hbars), pad["X"].SetTitleFont(43).SetTitleSize(0.04)), "the title of the X axis of pad 1"),
    "font_axis_relative": (lambda pad, data: pad["X"].SetTitle("a title").SetTitleFont(42).SetTitleSize(30.0), "the title of the X axis of pad 1"),
}
for name, (define, _) in FONT_SIZES.items():
    plot = S.Plot(name, "fonts", "1d")
    define(plot[1], plot[1].AddData("h", "s"))
    p.pm.AddPlot(plot)

# a legend title growing past the width of the rows: the box grows with it, always with a margin right of the title as on its left
TITLE_GROWTH = range(9)
for k in TITLE_GROWTH:
    plot = S.Plot(f"title{k}", "titles", "1d")
    plot.SetDimensions(1000, 600)
    plot[1].AddData("h", "s", "XXXXXXXX").SetColor(ROOT.kBlue)
    plot[1]["Y"].SetRange(0.0, 1.0)
    plot[1].AddLegend(0.2, 0.9, "X" * 10 + "i" * k).SetPadCoordinates().SetText(43, 24.0, ROOT.kBlack).SetBorder(ROOT.kSolid, 1, ROOT.kRed)
    p.pm.AddPlot(plot)

measured = {}  # (case, scale): the measures of the box in its png (the pictures themselves are not kept: hundreds of large arrays)
for scale in SCALES:
    p.srp("bitmapscale", str(scale))
    run = p.plot("sizes", mode="png")
    check(f"bitmapscale {scale}: the plots are saved without errors", not run.errors(), " | ".join(run.errors()[:3]))
    for i in range(len(todo)):
        img = bitmap(p.path("out", "sizes", f"b{i}.png"))
        measured[(i, scale)] = measure(img) if img is not None else None
p.srp("bitmapscale", "1")


found = {}
for i, case in enumerate(todo):
    what = describe(case)
    for scale in SCALES:
        m = measured[(i, scale)]
        found[(i, scale)] = m
        where = f"{what} bitmapscale={scale}"
        if not m or not m["content"]:
            check(f"{where}: the box and its rows are drawn", False, "no outline" if not m else "nothing inside the outline")
            continue
        top, bottom, left, right = m["box"]
        cTop, cBottom, cLeft, cRight = m["content"]
        sides = m["sides"]
        check(f"{where}: the outline is a line, no shadow", sides[0] == sides[1] and sides[2] == sides[3], f"left {sides[0]}, right {sides[1]}, top {sides[2]}, bottom {sides[3]} pixels")
        gaps = (cLeft - left - sides[0], right - sides[1] - cRight, cTop - top - sides[2], bottom - sides[3] - cBottom)
        # also rows with drawn parts below or above the line (#frac), which TLegend does not centre in pads taller than wide
        check(f"{where}: the rows lie inside the outline, apart from it", min(gaps) >= 1 and not m["outside"], f"gaps left, right, top, bottom {gaps}; {m['outside']} black pixels just outside")
        if case["box"] == "legend_title":  # a title wider than the rows: as much room on its right as on its left
            check(f"{where}: a title wider than the rows keeps a margin on its right", gaps[1] >= gaps[0], f"gaps left, right {gaps[:2]}")
        # no more room than a margin: on each side at most the height of a row (the content height divided by the rows)
        nRows = len(CONTENTS[case["content"]]) + (case["box"] == "legend_title") if case["box"] in ("text", "legend", "legend_auto", "legend_title") else 3 if case["box"] == "legend_columns" else 5 if case["box"] == "stats_cells" else 4
        rowHeight = (cBottom - cTop + 1) / nRows
        check(f"{where}: the box leaves no more room around its rows than a margin", max(gaps) <= 1.6 * rowHeight + 2 * scale, f"gaps left, right, top, bottom {gaps} for rows of {rowHeight:.0f} pixels")

for i, case in enumerate(todo):
    for scale in SCALES[1:]:
        one, other = found[(i, 1)], found[(i, scale)]
        if not one or not other or not one["content"] or not other["content"]:
            continue
        sizes = [(m["box"][1] - m["box"][0], m["box"][3] - m["box"][2], m["content"][1] - m["content"][0], m["content"][3] - m["content"][2]) for m in (one, other)]
        ok = all(abs(b - scale * a) <= max(3 * scale, 0.04 * scale * a) for a, b in zip(*sizes))  # rendered text grows by a few % more than its size (hinting)
        check(f"{describe(case)}: at bitmapscale {scale} the box and its rows are {scale} times as large", ok, f"height, width of box and rows at scale 1 {sizes[0]}, at {scale} {sizes[1]} pixels")
        # the place of the box: its upper left corner scaled (an automatic legend chooses the same place), within the rounding of a pixel
        corner = [(m["box"][0], m["box"][2]) for m in (one, other)]
        moved = [abs(b - scale * a) for a, b in zip(*corner)]
        check(f"{describe(case)}: at bitmapscale {scale} the box at the same place", max(moved) <= scale, f"upper left corner at scale 1 {corner[0]}, at {scale} {corner[1]} pixels")

long = p.plot("long")
for box in ("legend", "text"):
    check(
        f"an automatic {box} wider than the frame is reported as a hint, naming the plot, the box and its pad",
        any(f"Plot too_long from group long: The {box} 1 of pad 1 (" in m and "is larger than the space inside the frame" in m for m in long.messages("too_long", "long")),
        " | ".join(long.messages("too_long", "long")),
    )
    check(
        f"a {box} at a position reaching beyond its pad is reported as a hint, naming the plot, the box and its pad",
        any(f"Plot too_long_fixed from group long: The {box} 1 of pad 1 reaches beyond its pad" in m for m in long.messages("too_long_fixed", "long")),
        " | ".join(long.messages("too_long_fixed", "long")),
    )
check("boxes at positions inside their pad give no such hint", not any("reaches beyond its pad" in m for m in run.hints()), " | ".join(run.hints()[:3]))
quiet = p.plot("long", env={"SCIROOPLOT_VERBOSITY": None})
check("at the default verbosity the hints are not printed", quiet.file and not quiet.hints() and "is larger than the space" not in quiet.log, " | ".join(quiet.hints()))
for name in ("pixels", "above", "left"):
    for box in ("legend", "text"):
        check(
            f"a {box} wholly outside of its pad ({name}) is reported as a warning at the default verbosity, naming the plot, the box and its pad",
            len(quiet.warnings(f"Plot {name} from group long: The {box} 1 of pad 1 lies wholly outside of its pad")) == 1,
            " | ".join(quiet.warnings(name)),
        )
outside = {name: quiet.warnings(f"Plot {name} from group long: The text 1 of pad 1 lies wholly outside of its pad") for name in ("above", "user_outside")}
check(
    "a box wholly outside of its pad: fractions are named for pad and frame coordinates, the ranges of the axes for user coordinates",
    len(outside["above"]) == 1 and "are fractions from 0 to 1" in outside["above"][0] and len(outside["user_outside"]) == 1 and "fractions" not in outside["user_outside"][0] and "beyond the ranges of the axes" in outside["user_outside"][0],
    str(outside),
)
check("a plot of a few pixels gets no warning about the text sizes of its base plot", not quiet.warnings("implies a text size"), " | ".join(quiet.warnings("implies a text size")))
check("a box only reaching beyond its pad gives no such warning", not quiet.warnings("too_long_fixed"), " | ".join(quiet.warnings("too_long_fixed")))

formulas = p.plot("formulas")
check("incomplete formulas: the plot and the plots after it are made", formulas.canvas("incomplete", "formulas") and formulas.canvas("after_formulas", "formulas"), " | ".join(formulas.errors()[:3]))
formulaPad = formulas.pad("incomplete", "formulas")
drawnTexts = []
if formulaPad:
    for obj in formulaPad.GetListOfPrimitives():
        if obj.InheritsFrom("TLegend") or obj.InheritsFrom("TPaveText"):
            drawnTexts += [str(entry.GetLabel() if obj.InheritsFrom("TLegend") else entry.GetTitle()) for entry in (obj.GetListOfPrimitives() if obj.InheritsFrom("TLegend") else obj.GetListOfLines())]
            if obj.InheritsFrom("TLegend") and obj.GetHeader():
                drawnTexts.append(str(obj.GetHeader()))
        elif obj.InheritsFrom("TH1"):
            drawnTexts.append(str(obj.GetXaxis().GetTitle()))
formulaMessages = formulas.messages("incomplete", "formulas")
for kind, (text, shown) in FORMULAS.items():
    check(f"{kind} '{text}': drawn as '{shown}', warned once", shown in drawnTexts and sum(f"Text '{text}' is an incomplete formula" in m for m in formulaMessages) == 1, f"drawn {drawnTexts}; {' | '.join(formulaMessages)}")

fonts = p.plot("fonts")
for name, (_, what) in FONT_SIZES.items():
    said = fonts.warnings("Though text font")
    check(f"a text size not fitting its font is named with its plot and element: {name}", any(f"Plot {name} from group fonts:" in m and m.rstrip().endswith(f"for {what}.") for m in said), " | ".join(said))
# painting letters 30 times as high as the pad takes gigabytes of memory: they are lowered to twice its height
sizes = {}
for name in ("font_text", "font_legend", "font_axis_relative"):
    for obj in fonts.pad(name, "fonts").GetListOfPrimitives():
        if obj.InheritsFrom("TPaveText") or obj.InheritsFrom("TLegend"):
            sizes[f"{name}, box"] = max(float(o.GetTextSize()) for o in (obj, *(obj.GetListOfLines() if obj.InheritsFrom("TPaveText") else obj.GetListOfPrimitives())))
        elif obj.InheritsFrom("TH1") and str(obj.GetName()).startswith("axis_hist"):
            sizes[f"{name}, axis"] = float(obj.GetXaxis().GetTitleSize())
check("no text is higher than twice its pad", len(sizes) == 5 and sizes["font_axis_relative, axis"] == sizes["font_text, box"] == sizes["font_legend, box"] == 2.0, str(sizes))

titles = p.plot("titles", mode="png")
widths = []
for k in TITLE_GROWTH:
    img = bitmap(p.path("out", "titles", f"title{k}.png"))
    m = measure(img) if img is not None else None
    if not m or not m["content"]:
        check(f"a legend title of {10 + k} characters: the box is drawn", False, "no outline" if not m else "nothing inside")
        continue
    (top, bottom, left, right), (cTop, cBottom, cLeft, cRight), sides = m["box"], m["content"], m["sides"]
    gaps = (cLeft - left - sides[0], right - sides[1] - cRight)
    check(f"a legend title of {10 + k} characters next to a shorter row: a margin on its right as on its left", gaps[1] >= gaps[0], f"gaps left, right {gaps}")
    widths.append(right - left)
steps = [b - a for a, b in zip(widths, widths[1:])]
check("a growing legend title widens its box step by step, without a jump", widths and min(steps, default=0) >= 0 and max(steps, default=0) <= 8, f"box widths {widths} pixels")

# the same text in pads whose smaller side is the same: the same box in pixels
for i, case in enumerate(todo):
    if case["canvas"] != "square":
        continue
    j = next((k for k, c in enumerate(todo) if c == {**case, "canvas": "tall"}), None)
    if j is None or not found[(i, 1)] or not found[(j, 1)]:
        continue
    a, b = found[(i, 1)]["box"], found[(j, 1)]["box"]
    check(f"{describe(case)}: as large in a tall canvas as in a square one", abs((a[3] - a[2]) - (b[3] - b[2])) <= 2 and abs((a[1] - a[0]) - (b[1] - b[0])) <= 2, f"height, width square {(a[1] - a[0], a[3] - a[2])}, tall {(b[1] - b[0], b[3] - b[2])} pixels")

# a title with | in a statistics box: one line across the box, as without it (ROOT splits a line with | into three cells with lines between)
barred = Project("stats_title")
gauss = ROOT.TH1D("gauss", "", 40, -4.0, 4.0)
for b in range(1, 41):
    gauss.SetBinContent(b, round(400 * np.exp(-0.5 * (0.2 * b - 4.1) ** 2)))
barred.source("s", {"gauss": gauss})
for name, title in (("bar", "|#it{#eta}| < 0.8"), ("plain", "#it{#eta} < 0.8")):
    plot = S.Plot(name, "stats", "1d")
    plot[1].AddData("gauss", "s").SetShowStats("emr", title)
    barred.pm.AddPlot(plot)
statsRun = barred.plot("stats")


def stats_box(name):
    return next((o for o in statsRun.pad(name, "stats").GetListOfPrimitives() if o.InheritsFrom("TPaveStats")), None)


bar, plain = stats_box("bar"), stats_box("plain")
title = str(bar.GetListOfLines().First().GetTitle()) if bar else ""
check("a title with | is one text of the statistics box", bar and "|" not in title and "#eta" in title and "< 0.8" in title, title)
heights = [round(box.GetY2NDC() - box.GetY1NDC(), 4) for box in (bar, plain)] if bar and plain else None
check("a statistics box with | in its title is as high as without", heights and heights[0] == heights[1], str(heights))
finish()

"""Axis labels as painted:
- with Axis::SetHideClippedLabels (on in the base plots) no label is drawn cut at the edge of its pad: the labels at the edge shared by
  touching panels (the y labels of a ratio pad and its main pad, the x labels of panels side by side, a log decade, a label between the
  decades of a log axis with Axis::SetMoreLogLabels) are left out, a label that fits into the margin of its pad stays; with the flag off
  ROOT draws them cut
- the primary divisions ROOT paints on an x axis are the ones set, also in narrow panels (THistPainter scales them with the pad width
  where the setting has a max digits part; SciRooPlot raises them to give back the setting), in a side panel drawn with hbars and with
  divisions set by the user; single pads and 3d views keep the setting
- the bin labels of an alphanumeric x axis are painted as high as the numbers of a numeric axis (ROOT draws them at 2/3 of the label
  size, SciRooPlot compensates)
- Axis::SetLabelAngle turns the alphanumeric labels of an x axis by that angle as painted (ROOT's orientations or one per label); numeric
  axes, y axes and the labels of hbars warn and are left as they are; Data::SetTextAngle turns the values written by TEXT (0 to 90, with
  a warning beyond) and the labels of points_text, and warns for data that writes no values (Data::SetTextFormat likewise); x labels
  running into each other are said once for each pad
- bin labels in another order than those of the frame are drawn by position, as in ROOT, with a warning
- the power of ten ROOT takes out of the labels of a linear axis and writes beyond its end (right of an x axis, above a y axis or a colour
  scale) is warned about where the pad ends there and it is not drawn or cut (the lower of touching panels, an x axis without right
  margin, a scale reaching the top of the plot), with the remedy (for the cell of a colour scale in the panel it belongs to); none where it is drawn, or for labels without one
Cases: a ratio layout (linear and log main pad, log axes with the labels between the decades) and panels side by side with labels at the shared edges × the flag on or off; layouts of
one, two and three panels, an hbars side panel, 3d views × the divisions set or not; every angle of ROOT's orientations and others.
Reference: the pixels of each pad painted alone at its edges; ROOT's scaling of the divisions; ROOT's angles of its label orientations.
Covers: labels cut at the edge, divisions of narrow panels, label and text angles, the size of bin labels as painted, labels measured as written (the exponent taken out, log
decades as 10^{n} or as numbers without exponent).
"""

import numpy as np

from srptest import ROOT, WORK, Project, S, bitmap, cases, check, describe, finish, quiet

p = Project("axis_labels", bases=("1d", "1d_ratio", "1d_2x1", "1d_3x1", "2d", "2d_2x1"))
h = ROOT.TH1D("h", ";;", 50, 0.0, 10.0)
for b in range(1, 51):
    h.SetBinContent(b, 2500.0 + 30.0 * b)
    h.SetBinError(b, 10.0)
lab = ROOT.TH1D("lab", "", 4, 0.0, 4.0)
for b, name in enumerate(["a", "bb", "ccc", "dddd"], 1):
    lab.GetXaxis().SetBinLabel(b, name)
    lab.SetBinContent(b, b)
m = ROOT.TH2D("m", "", 10, -5.0, 5.0, 10, -5.0, 5.0)
for b in range(1, 11):
    for c in range(1, 11):
        m.SetBinContent(b, c, b + c)
# x ranges whose numbers are long (the shipped look writes x labels without exponent; four digits at ROOT's 510 divisions already touch),
# and short labels whose 0 the steps miss by rounding (-1 + 5 * 0.2, written as 0): (low, high, exponent wanted, labels run into each other)
WIDE = {
    "wide_1e12": (0.0, 1e12, False, True),
    "wide_ns": (0.0, 1e-9, False, True),
    "wide_offset": (1e6, 1e6 + 10.0, False, True),
    "wide_5000": (0.0, 5000.0, False, True),
    "wide_100": (0.0, 100.0, False, False),
    "signed_steps": (-1.0, 0.2, False, False),
    "wide_exponent": (0.0, 1e12, True, False),
    "time_day": (0.0, 86400.0, False, False),
}
# labels measured as TGaxis writes them (the exponent taken out, log decades as 10^{n}), not as the numbers they stand for: none of them
# is hidden as clipped or said to run into others: (low, high, exponent wanted, log x)
WRITTEN = {"exponent_2e6": (0.0, 2e6, True, False), "log_decades": (1.0, 1e6, True, True)}
wide = {}
for name, (low, high, _, _) in WIDE.items():
    wide[name] = ROOT.TH1D(name, "", 20, low, high)
    for b in range(1, 21):
        wide[name].SetBinContent(b, b)
for name, (low, high, _, log) in WRITTEN.items():
    edges = np.geomspace(low, high, 21) if log else np.linspace(low, high, 21)
    wide[name] = ROOT.TH1D(name, "", 20, edges)
    for b in range(1, 21):
        wide[name].SetBinContent(b, b)
# labels written as numbers on a labelled axis and on a numeric one: ROOT draws bin labels at 2/3 of the label size, SciRooPlot
# compensates (glyphs of the same height as the numbers of a numeric axis)
digits = ROOT.TH1D("digits", "", 4, 0.5, 4.5)
for b in range(1, 5):
    digits.GetXaxis().SetBinLabel(b, str(b))
    digits.SetBinContent(b, b)
numbers = ROOT.TH1D("numbers", "", 4, 0.5, 4.5)
for b in range(1, 5):
    numbers.SetBinContent(b, b)
wide["digits"], wide["numbers"] = digits, numbers
wide["time_day"].GetXaxis().SetTimeDisplay(1)  # a time axis stored with the input: hourly labels, no power of ten to advise
wide["time_day"].GetXaxis().SetTimeFormat("%H:%M")
p.source("s", {"h": h, "lab": lab, "m": m, **wide})
for name in ("digits", "numbers"):
    plot = S.Plot(name, "label_sizes", "1d")
    plot[1].AddData(name, "s").SetDrawOption(S.bars)
    plot[1]["X"].SetNumDivisions(4)
    p.pm.AddPlot(plot)

# ---- labels at the edges of touching panels
CLIP = {  # layout: (base plot, the edges checked: (pad, side, whether ROOT draws a label there))
    "ratio": ("1d_ratio", [(1, "bottom", True), (2, "top", True)]),
    "ratio_log": ("1d_ratio", [(1, "bottom", False), (2, "top", True)]),  # ROOT writes no decade at the lower end of this log axis
    "ratio_more_log": ("1d_ratio", [(1, "bottom", True), (2, "top", True)]),  # log axes with the labels between the decades (20, 2)
    "side_by_side": ("1d_2x1", [(1, "right", True), (2, "left", True)]),
}
clipCases = cases({"layout": list(CLIP), "flag": ["on", "off"]}, always=lambda c: True)
for i, case in enumerate(clipCases):
    base, _ = CLIP[case["layout"]]
    plot = S.Plot(f"clip{i}", "clip", base)
    if base == "1d_ratio":
        plot[1].AddData("h", "s")
        plot[2].AddRatio(["h", "s"], ["h", "s"]).Numer().Scale(1.05)
        plot[1]["Y"].SetRange(*{"ratio_log": (10.0, 10000.0), "ratio_more_log": (19.9, 6000.0)}.get(case["layout"], (500.0, 4500.0)))  # a label at the bottom edge, one in the top margin
        plot[2]["Y"].SetRange(*((0.9, 2.0) if case["layout"] == "ratio_more_log" else (0.9, 1.15)))  # labels at both edges
        plot[2]["Y"].SetTitle("")
        if case["layout"] in ("ratio_log", "ratio_more_log"):
            plot[1]["Y"].SetLog()
        if case["layout"] == "ratio_more_log":
            plot[2]["Y"].SetLog()
            for pad in (1, 2):
                plot[pad]["Y"].SetMoreLogLabels()
        axes = [(1, "Y"), (2, "Y")]
    else:
        for pad in (1, 2):
            plot[pad].AddData("h", "s")
            plot[pad]["X"].SetRange(0.0, 10.0)  # labels at both ends
        axes = [(1, "X"), (2, "X")]
    if case["flag"] == "off":
        for pad, axis in axes:
            plot[pad][axis].SetHideClippedLabels(False)
    p.pm.AddPlot(plot)

# ---- primary divisions of x axes
DIVISIONS = {  # name: (base plot or layout, pads with the expected primary divisions painted, settings)
    "single": ("1d", {1: 10}),
    "two": ("1d_2x1", {1: 10, 2: 10}),
    "three_505": ("1d_3x1", {1: 5, 2: 5, 3: 5}),
    "hbars_side": ("side", {2: 10}),
    "hbars_side_503": ("side", {2: 3}),
    "legos": ("2d_2x1", {1: None, 2: None}),  # 3d views: the setting as it is
}
for name, (base, _) in DIVISIONS.items():
    if base == "side":
        plot = S.Plot(name, S.PanelLayout([[S.Panel(), S.Panel(0.25, 1.0)]]))
        plot.SetGroup("divisions")
        plot[1].AddData("m", "s").SetDrawOption(S.col)
        plot[2].AddData("h", "s").SetDrawOption(S.hbars)
        if name.endswith("503"):
            plot[2]["X"].SetNumDivisions(503)
    else:
        plot = S.Plot(name, "divisions", base)
        for pad in DIVISIONS[name][1]:
            plot[pad].AddData("m" if base == "2d_2x1" else "h", "s").SetDrawOption(S.lego if base == "2d_2x1" else S.points)
        if name == "three_505":
            plot[0]["X"].SetNumDivisions(505)
    p.pm.AddPlot(plot)

# ---- label and text angles
ANGLES = {0.0: 0.0, 90.0: 90.0, 20.0: 20.0, -20.0: 340.0, 45.0: 45.0, -45.0: 315.0, 70.0: 70.0}  # angle set: angle painted
for k, angle in enumerate(ANGLES):
    plot = S.Plot(f"angle{k}", "angles", "1d")
    plot[1].AddData("lab", "s").SetDrawOption(S.bars)
    plot[1]["X"].SetLabelAngle(angle)
    p.pm.AddPlot(plot)
for name, setup in (("numeric", lambda pl: (pl[1].AddData("h", "s"), pl[1]["X"].SetLabelAngle(45.0))), ("y_axis", lambda pl: (pl[1].AddData("lab", "s"), pl[1]["Y"].SetLabelAngle(45.0))), ("hbars", lambda pl: (pl[1].AddData("lab", "s").SetDrawOption(S.hbars), pl[1]["X"].SetLabelAngle(-45.0)))):
    plot = S.Plot(name, "angles_left", "1d")
    setup(plot)
    p.pm.AddPlot(plot)
TEXTS = {  # name: (data, option, angle set, option part expected)
    "text_2d": ("m", S.text, 45.0, "TEXT45"),
    "text_1d": ("lab", S.text, 30.0, "TEXT30"),
    "text_beyond": ("m", S.text, 120.0, "TEXT90"),
    "text_raw": ("m", "TEXT60", 30.0, "TEXT60"),
}
for name, (data, option, angle, _) in TEXTS.items():
    plot = S.Plot(name, "texts", "2d" if data == "m" else "1d")
    plot[1].AddData(data, "s").SetDrawOption(option).SetTextAngle(angle)
    p.pm.AddPlot(plot)
plot = S.Plot("points_text", "texts", "1d")
plot[1].AddData("lab", "s").SetDrawOption(S.points_text).SetTextAngle(90.0)
p.pm.AddPlot(plot)
plot = S.Plot("no_text", "texts", "1d")
plot[1].AddData("lab", "s").SetTextAngle(30.0)
p.pm.AddPlot(plot)
plot = S.Plot("no_text_format", "texts", "1d")
plot[1].AddData("lab", "s").SetTextFormat(".2f")
p.pm.AddPlot(plot)
plot = S.Plot("wide_two_pads", "wide", "1d_2x1")  # labels running into each other in both pads: said for each
for padID in (1, 2):
    plot[padID].AddData("wide_1e12", "s")
p.pm.AddPlot(plot)
for name, (_, _, exponent, _) in WIDE.items():
    plot = S.Plot(name, "wide", "1d")
    plot[1].AddData(name, "s")
    if exponent:
        plot[1]["X"].SetNoExponent(False)
    p.pm.AddPlot(plot)
for name, (_, _, exponent, log) in WRITTEN.items():
    plot = S.Plot(name, "written", "1d")
    plot[1].AddData(name, "s")
    plot[1]["X"].SetNoExponent(not exponent)
    plot[1]["X"].SetLog(log)
    p.pm.AddPlot(plot)
plot = S.Plot("log_numbers", "written", "1d")  # log decades without exponent are written as numbers: 1000000 reaches beyond the pad
plot[1].AddData("log_decades", "s")
plot[1]["X"].SetLog()
p.pm.AddPlot(plot)

run = p.plot()
check("the plots are made without errors", not run.errors(), " | ".join(run.errors()[:3]))
sizes = p.plot("label_sizes", mode="png")


def label_height(name):
    """the height in pixels of the x labels in the png: the dark rows of the band below the x axis line, between the frame's sides"""
    img = bitmap(p.path("out", "label_sizes", f"{name}.png"))
    if img is None:
        return None
    dark = (((img >> 16) & 0xFF) < 100) & (((img >> 8) & 0xFF) < 100) & ((img & 0xFF) < 100)
    width = dark.shape[1]
    axisRow = max(r for r in range(dark.shape[0]) if dark[r, width // 4 : 3 * width // 4].mean() > 0.9)  # the x axis: a dark line across
    band = dark[axisRow + 3 : axisRow + 3 + dark.shape[0] // 8, width // 6 : 5 * width // 6]  # below the ticks, above the title
    rows = [r for r in range(band.shape[0]) if band[r].any()]
    first = rows[0] if rows else 0
    label = [r for r in rows if r - first < band.shape[0] // 2 and all(band[k].any() for k in range(first, r + 1))]
    return len(label)


heights = {name: label_height(name) for name in ("digits", "numbers")}
check("the labels of a labelled axis are as high as the numbers of a numeric axis (ROOT's 2/3 compensated)", None not in heights.values() and abs(heights["digits"] - heights["numbers"]) <= 1, f"{heights}")
for name, (low, high, exponent, overlap) in WIDE.items():
    said = [m for m in run.messages(name, "wide") if "run into each other" in m]
    check(f"x labels from {low:g} to {high:g}{' with exponent' if exponent else ''}: {'warned once that they run into each other' if overlap else 'no warning'}", len(said) == (1 if overlap else 0), " | ".join(said))
for name, (low, high, exponent, log) in WRITTEN.items():
    padObj = run.pad(name, "written")
    axis = padObj.GetPrimitive("axis_hist_pad_1").GetXaxis() if padObj else None
    hidden = [(m.GetLabNum(), m.GetLabValue()) for m in axis.GetModifiedLabels()] if axis and axis.GetModifiedLabels() else []
    said = [m for m in run.messages(name, "written") if "run into each other" in m]
    what = f"x labels from {low:g} to {high:g}{' with exponent' if exponent else ''}{' on a log axis' if log else ''}"
    check(f"{what}: measured as written, none hidden as clipped, no warning", axis is not None and not hidden and not said, f"hidden {hidden}; {' | '.join(said)}")
padObj = run.pad("log_numbers", "written")
axis = padObj.GetPrimitive("axis_hist_pad_1").GetXaxis() if padObj else None
hidden = [(m.GetLabNum(), m.GetLabValue()) for m in axis.GetModifiedLabels()] if axis and axis.GetModifiedLabels() else []
check("x labels from 1 to 1e+06 on a log axis without exponent: written as numbers, 1000000 at the right edge hidden as clipped", hidden == [(0, 1e6)], f"hidden {hidden}")


def edge_pixels(name, group, padID, side):
    """the dark pixels of the labels of a pad painted alone, near one of its edges (closer than a third of the label size): a label
    centred at the edge leaves a cut glyph there, the next label is far from it"""
    canvas = run.canvas(name, group)
    ROOT.SetOwnership(canvas, True)
    for obj in canvas.GetListOfPrimitives():
        if obj.InheritsFrom("TPad") and obj.GetName() != f"Pad_{padID}":
            obj.GetListOfPrimitives().Clear()
    pad = canvas.GetPrimitive(f"Pad_{padID}")
    with quiet():
        canvas.Print(f"{WORK}/edge.png")
    argb = bitmap(f"{WORK}/edge.png")
    H, W = argb.shape
    dark = (((argb >> 16) & 0xFF) < 128) & (((argb >> 8) & 0xFF) < 128) & ((argb & 0xFF) < 128)
    x0, x1 = int(round(pad.GetAbsXlowNDC() * W)), int(round((pad.GetAbsXlowNDC() + pad.GetAbsWNDC()) * W)) - 1
    y0, y1 = int(round((1.0 - pad.GetAbsYlowNDC() - pad.GetAbsHNDC()) * H)), int(round((1.0 - pad.GetAbsYlowNDC()) * H)) - 1
    frameLeft = x0 + int(pad.GetLeftMargin() * (x1 - x0)) - 8  # left of the ticks: where the y labels are
    frameBottom = y1 - int(pad.GetBottomMargin() * (y1 - y0)) + 8  # below the ticks: where the x labels are
    axis = pad.GetPrimitive(f"axis_hist_pad_{padID}")
    size = (axis.GetXaxis() if side in ("left", "right") else axis.GetYaxis()).GetLabelSize() * min(x1 - x0, y1 - y0)
    n = max(3, int(0.3 * size))
    band = {
        "top": dark[y0 : y0 + n, x0:frameLeft],
        "bottom": dark[y1 - n + 1 : y1 + 1, x0:frameLeft],
        "left": dark[frameBottom : y1 + 1, x0 : x0 + n],
        "right": dark[frameBottom : y1 + 1, x1 - n + 1 : x1 + 1],
    }[side]
    return int(band.sum())


for i, case in enumerate(clipCases):
    _, edges = CLIP[case["layout"]]
    if not run.canvas(f"clip{i}", "clip"):
        check(f"{describe(case)}: the plot is made", False)
        continue
    for padID, side, labelThere in edges:
        found = edge_pixels(f"clip{i}", "clip", padID, side)
        if case["flag"] == "on":
            check(f"{describe(case)}: no label is cut at the {side} edge of pad {padID}", found == 0, f"{found} pixels of a label at the edge")
        elif labelThere:
            check(f"{describe(case)}: the reference sees the label cut at the {side} edge of pad {padID} (ROOT without the flag)", found > 0, "no pixels at the edge")
for case in clipCases:
    if case["layout"] == "ratio" and case["flag"] == "on":
        i = clipCases.index(case)
        padObj = run.pad(f"clip{i}", "clip", 1)
        mods = padObj.GetPrimitive("axis_hist_pad_1").GetYaxis().GetModifiedLabels() if padObj else None
        check("ratio, main pad: the label in its top margin is kept (one label left out, at the bottom)", mods is not None and mods.GetSize() == 1, f"{[(m.GetLabNum(), m.GetLabValue()) for m in mods] if mods else mods}")


def horizontal_axis(name, padID):
    """the divisions setting of the axis painted horizontally (the histogram's y axis with HBAR) and the width of the pad"""
    padObj = run.pad(name, "divisions", padID)
    frame = padObj.GetPrimitive(f"axis_hist_pad_{padID}") if padObj else None
    if not frame:
        return None, None
    hbar = any(obj.GetName() == frame.GetName() and "HBAR" in opt.upper() for obj, opt in run.links(name, "divisions", padID))
    return (frame.GetYaxis() if hbar else frame.GetXaxis()).GetNdivisions(), padObj.GetAbsWNDC()


for name, (base, pads) in DIVISIONS.items():
    for padID, want in pads.items():
        nDiv, width = horizontal_axis(name, padID)
        if nDiv is None:
            check(f"{name} pad {padID}: drawn", False)
            continue
        if want is None:
            check(f"{name} pad {padID}: a 3d view keeps the setting", nDiv % 1000000 == 510, f"setting {nDiv}")
            continue
        painted = int(float(nDiv % 100) * width) if nDiv > 1000 else nDiv % 100  # THistPainter::PaintAxis
        check(f"{name} pad {padID}: {want} primary divisions painted", painted == want, f"setting {nDiv}, pad width {width:.3f}, painted {painted}")

for k, (angle, want) in enumerate(ANGLES.items()):
    padObj = run.pad(f"angle{k}", "angles")
    axis = padObj.GetPrimitive("axis_hist_pad_1").GetXaxis() if padObj else None
    if not axis:
        check(f"label angle {angle}: drawn", False)
        continue
    bits = {"kLabelsHori": 0.0, "kLabelsVert": 90.0, "kLabelsUp": 20.0, "kLabelsDown": 340.0}  # ROOT's orientations as TGaxis paints them
    fromBits = [a for b, a in bits.items() if axis.TestBit(getattr(ROOT.TAxis, b))]
    mods = axis.GetModifiedLabels()
    perLabel = sorted({round(mm.GetAngle() % 360.0, 6) for mm in mods}) if mods and mods.GetSize() else []
    painted = perLabel if perLabel else fromBits
    every = not perLabel or mods.GetSize() == lab.GetNbinsX()
    check(f"label angle {angle}: every label painted at {want}", painted == [want] and every, f"orientation bits {fromBits}, per label {perLabel}")
warnings = run.warnings()
for name, axis in (("numeric", "X"), ("y_axis", "Y"), ("hbars", "X")):
    check(f"label angle on {name}: warned, the labels left as they are", any(f"label angle of the {axis} axis" in w for w in run.messages(name, "angles_left")), " | ".join(run.messages(name, "angles_left")))
padObj = run.pad("hbars", "angles_left")
axis = padObj.GetPrimitive("axis_hist_pad_1").GetXaxis() if padObj else None
check("label angle on hbars: no label turned", axis is not None and not axis.GetModifiedLabels())

for name, (_, _, angle, want) in TEXTS.items():
    options = [option.upper() for obj, option in run.links(name, "texts") if obj.GetName().startswith("1:")]
    check(f"text angle {angle} ({name}): {want} in the drawing option", len(options) == 1 and want in options[0] and options[0].count("TEXT") == 1, f"{options}")
check("a text angle beyond 90: one warning", sum("text angle 120" in w for w in warnings) == 1, " | ".join(w for w in warnings if "text angle" in w))
padObj = run.pad("points_text", "texts")
latex = [t for t in padObj.GetListOfPrimitives() if t.IsA() == ROOT.TLatex.Class()] if padObj else []
check("points_text: the values turned by the text angle", latex and {t.GetTextAngle() for t in latex} == {90.0} and {t.GetTextAlign() for t in latex} == {12})
check("a text angle on data that writes no values: one warning", sum("has no effect" in w for w in run.messages("no_text", "texts")) == 1, " | ".join(run.messages("no_text", "texts")))
check("a text format on data that writes no values: one warning", sum("text format" in w and "has no effect" in w for w in run.messages("no_text_format", "texts")) == 1, " | ".join(run.messages("no_text_format", "texts")))
said = [w for w in run.messages("wide_two_pads", "wide") if "run into each other" in w]
check("labels running into each other in two pads: said once for each pad", len(said) == 2 and any("of pad 1 " in w for w in said) and any("of pad 2 " in w for w in said), " | ".join(said))

# the dates of a time axis, at the edges shared by touching panels: left out where they would be cut, as numbers are; with the flag off ROOT
# draws them cut (the reference). Exact divisions put one on the edge, the optimised ones fall on whole days or months of the calendar
DAY = 86400.0
START = 1735689600.0  # 2025-01-01 00:00 UTC
times = Project("time_labels", bases=("1d", "1d_3x1"))
days = ROOT.TH1D("days", "", 40, START, START + 40 * DAY)
months = ROOT.TH1D("months", "", 24, 0.0, 730 * DAY)  # counted from the start given by the format
for hist in (days, months):
    for b in range(1, hist.GetNbinsX() + 1):
        hist.SetBinContent(b, 5.0 + b % 3)
times.source("s", {"days": days, "months": months})
UTC = "%d %b%F1970-01-01 00:00:00s0 GMT"
DATES = {"exact": ("days", UTC, -404, None), "optimised": ("days", UTC, None, (START - 1 * DAY, START + 30 * DAY)), "offset": ("months", "%b %Y%F2025-01-01 00:00:00s0 GMT", -402, None)}
for name, (data, form, divisions, limits) in DATES.items():
    for flag in (True, False):
        plot = S.Plot(f"{name}_{flag}", "times", "1d_3x1")
        for padID in (1, 2, 3):
            plot[padID].AddData(data, "s")
        plot[0]["X"].SetTimeFormat(form).SetHideClippedLabels(flag)
        if divisions:
            plot[0]["X"].SetNumDivisions(divisions)
        if limits:
            plot[0]["X"].SetRange(*limits)
        times.pm.AddPlot(plot)
for name, divisions in (("hours_crowded", None), ("hours_apart", 505)):
    plot = S.Plot(name, "times", "1d")
    plot[1].AddPoints([0.0, 3600.0, 7200.0], [1.0, 2.0, 1.5])
    plot[1]["X"].SetTimeFormat("%H:%M")
    if divisions:
        plot[1]["X"].SetNumDivisions(divisions)
    times.pm.AddPlot(plot)
# an offset of the times beyond any date: the labels are of no use, but the plot is made
plot = S.Plot("no_date", "no_date", "1d_3x1")
plot[1].AddFunction("x").SetRangeX(0.0, 1e8)
plot[1]["X"].SetTimeFormat("%Y%F1970-01-01 00:00:00s1e300")
times.pm.AddPlot(plot)
run = times.plot("no_date")
check("a time axis with an offset beyond any date: the plot is made", run.canvas("no_date", "no_date") is not None, " | ".join(run.errors()[:3]))
run = times.plot("times", env={"SCIROOPLOT_VERBOSITY": "hint"})
for name in DATES:
    cut = {(padID, side): [edge_pixels(f"{name}_{flag}", "times", padID, side) for flag in (True, False)] for padID in (2, 3) for side in ("left", "right")}
    check(f"dates at the edges of touching panels are not drawn cut ({name})", all(hidden == 0 for hidden, _ in cut.values()), f"{cut}")
    if name != "optimised":
        check(f"the reference sees the dates cut at the edges ({name}, ROOT without the flag)", any(drawn > 0 for _, drawn in cut.values()), f"{cut}")
# times of day that run into each other get the hint that numbers get, with the remedy for times; fewer divisions leave it out
for name, divisions in (("hours_crowded", None), ("hours_apart", 505)):
    crowded = [line for line in run.messages(name, "times") if "run into each other" in line]
    check(
        f"times of day over two hours with {divisions or 'default'} divisions: {'a hint that they run into each other, naming fewer divisions' if divisions is None else 'no hint'}",
        len(crowded) == (1 if divisions is None else 0) and all("SetNumDivisions(505)" in line and "SetNoExponent" not in line for line in crowded),
        " | ".join(crowded),
    )

# labelled bins are drawn at their position: labels that are not those of the frame there are said, for bars, turned bars and maps
order = Project("label_order", bases=("1d", "2d"))


def labelled(name, xLabels, yLabels=None):
    n = len(xLabels)
    hist = ROOT.TH2D(name, "", n, 0.0, n, n, 0.0, n) if yLabels else ROOT.TH1D(name, "", n, 0.0, n)
    for b, label in enumerate(xLabels, 1):
        hist.GetXaxis().SetBinLabel(b, label)
        if yLabels:
            hist.GetYaxis().SetBinLabel(b, yLabels[b - 1])
        hist.SetBinContent(*((b, b, b) if yLabels else (b, b)))
    return hist


abc = ["a", "b", "c"]
order.source("s", {"abc": labelled("abc", abc), "bac": labelled("bac", ["b", "a", "c"]), "ab": labelled("ab", ["a", "b"]), "plain": ROOT.TH1D("plain", "", 3, 0.0, 3.0), "map": labelled("map", abc, abc), "map_y": labelled("map_y", abc, ["a", "c", "b"])})
said = "The bin labels of {}:s differ from those of the frame of pad 1 (bin {} of the {} axis: {}): the bins are drawn by position, not by label."
ORDERS = {  # plot: (base, frame, data beside it, draw option, the warning)
    "order": ("1d", "abc", "bac", None, said.format("bac", 1, "x", "b and a")),
    "order_hbar": ("1d", "abc", "bac", "HBAR", said.format("bac", 1, "x", "b and a")),
    "order_map": ("2d", "map", "map_y", None, said.format("map_y", 2, "y", "c and b")),
    "same": ("1d", "abc", "abc", None, None),
    "fewer": ("1d", "abc", "ab", None, None),
    "unlabelled": ("1d", "abc", "plain", None, None),
}
for name, (base, first, second, option, _) in ORDERS.items():
    plot = S.Plot(name, "orders", base)
    for data in (first, second):
        drawn = plot[1].AddData(data, "s")
        if option:
            drawn.SetDrawOption(option)
    order.pm.AddPlot(plot)
run = order.plot("orders")
for name, (*_, warning) in ORDERS.items():
    lines = [line for line in run.warnings("bin labels of") if f"Plot {name} " in line]
    check(f"bin labels beside a frame with labels, {name}: {'one warning that they differ' if warning else 'no warning'}", (len(lines) == 1 and warning in lines[0]) if warning else not lines, f"{lines}")
# the power of ten of the labels (ROOT writes it beyond the end of the axis) outside the pad: a warning, none where it is drawn
powers = Project("powers", bases=("1d", "1d_ratio", "1d_1x2", "2d", "2d_2x1"))
objects = {}
for name, height in (("large", 5e4), ("small", 5.0)):
    hist = ROOT.TH1D(name, "", 20, 0.0, 0.004)
    for b in range(1, 21):
        hist.SetBinContent(b, height * (1.0 + 0.04 * b))
    objects[name] = hist
    hist2 = ROOT.TH2D(f"{name}_map", "", 10, 0.0, 1.0, 10, 0.0, 1.0)
    for bx in range(1, 11):
        for by in range(1, 11):
            hist2.SetBinContent(bx, by, height * (bx + by) / 20.0)
    objects[f"{name}_map"] = hist2
powers.source("in", objects)
POWERS = {
    # name: (base plot, data of pads 1 and 2, x exponent on, exponent off on the warned axis, [(axis, pad) warned])
    "single": ("1d", ("large", None), False, False, []),
    "x_end": ("1d", ("large", None), True, False, [("X", 1)]),
    "x_off": ("1d", ("small", None), False, False, []),
    "lower": ("1d_ratio", ("large", "large"), False, False, [("Y", 2)]),
    "lower_small": ("1d_ratio", ("large", "small"), False, False, []),
    "lower_written": ("1d_ratio", ("large", "large"), False, True, []),
    "column": ("1d_1x2", ("small", "large"), False, False, [("Y", 2)]),
    "map": ("2d", ("large_map", None), False, False, []),
    "maps": ("2d_2x1", ("large_map", "large_map"), False, False, [("Z", 3)]),
    "maps_small": ("2d_2x1", ("small_map", "small_map"), False, False, []),
    "maps_written": ("2d_2x1", ("large_map", "large_map"), False, True, []),
    # (the range of the shared scale is known after a first paint: the warning comes with the second one)
    "maps_ranges": ("2d_2x1", ("large_map", "small_map"), False, False, [("Z", 3)]),
    "maps_ranges_swapped": ("2d_2x1", ("small_map", "large_map"), False, False, [("Z", 3)]),
}
for name, (base, data, xExponent, written, _) in POWERS.items():
    plot = S.Plot(name, "powers", base)
    for padID, hist in enumerate(data, start=1):
        if hist:
            plot[padID].AddData(hist, "in").SetDrawOption(S.colz if "map" in hist else S.hist)
    if xExponent:
        plot[1]["X"].SetNoExponent(False)
    if written:
        plot[0]["Z" if "map" in name else "Y"].SetNoExponent()
    powers.pm.AddPlot(plot)
powersRun = powers.plot("powers")
for name, (_, _, _, _, warned) in POWERS.items():
    said = [m for m in powersRun.messages(name, "powers") if "The power of ten of the" in m]
    good = len(said) == len(warned) and all(any(f"of the {axis} axis of pad {padID} " in m and any(f"plot[{setter}]['{axis}'].SetNoExponent()" in m for setter in ((1, 2) if axis == "Z" else (padID,))) for m in said) for axis, padID in warned)
    check(f"a power of ten of the labels outside the pad is warned about ({name})", good, " | ".join(said))
finish()

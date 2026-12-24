"""A pad whose frame is drawn with horizontal bars (hbars or ROOT's HBAR: ROOT draws the histogram's x axis vertically) keeps the meaning of its axes:
'X' is the horizontal axis (the contents), 'Y' the vertical one (the bins): their ranges, titles and label sizes land on the axis drawn
there; the room above the maximum is room right of the bars, which start at the left edge of the frame, and room above the bins is
room above everything drawn there (bins with labels cannot be widened: warned and ignored); graphs and functions drawn on top keep their pad coordinates (x horizontal): the room counts their x
horizontally and their y vertically, and a formula function spans the horizontal frame; a log horizontal axis starts at
the smallest positive content of the bins shown; axes drawn again on top (SetRedrawAxes) keep the look of the axis drawn at each place;
a side panel of a map shares the map's vertical range, with its labels hidden on the shared axis only.
Cases: every 1d histogram kind drawn with hbars and HBAR × no setting, an x range, a y range inside the bins, room above the maximum
(horizontal and vertical), a log x axis, titles and label sizes × nothing, a graph or a formula function drawn on top, and the named cases.
Reference: the pad ranges and the axes of the frame histogram.
Covers: hbars axes, log minimum from the bins in range, centred titles of the redrawn
axes, user ranges on the axis drawn there, and the named cases.
"""

from srptest import DATA_1D, DATA_KINDS, ROOT, Project, S, add_data, axis_range, cases, check, close, data_objects, describe, finish, is_data, pixels

KINDS = tuple(k for k in DATA_1D if "binned" in DATA_KINDS[k][2] and DATA_KINDS[k][1] != "TEfficiency")  # a TEfficiency is drawn as a graph
SETTINGS = ("none", "x_range", "y_range", "room", "room_y", "log", "looks")
LO, HI = axis_range()
GRAPH = [(10.0 * HI * k, LO + (HI - LO) * k / 4.0) for k in (1, 2, 3)]  # (x, y) of a graph drawn on top: far right of the vertical bins
GRAPH_ERRORS = (0.0, 0.1)  # (x, y): points draws no x errors
FUNCTION_VALUE = 0.5 * (LO + HI)  # a constant formula function: inside the vertical bins
OPTIONS = {"hbars": S.hbars, "raw_HBAR": "HBAR"}  # the alias and ROOT's option as it is
todo = cases(
    {"kind": list(KINDS), "option": list(OPTIONS), "setting": list(SETTINGS), "extra": ["none", "graph", "function"]},
    named=[
        {"kind": "hist_var", "option": "hbars", "setting": "y_range", "extra": "none", "why": "a range between the variable bins ends at their edges"},
        {"kind": "hist", "option": "hbars", "setting": "room_y", "extra": "graph", "why": "the x of a graph is horizontal, not vertical extent"},
        {"kind": "hist", "option": "hbars", "setting": "room", "extra": "function", "why": "a formula function spans the widened horizontal frame"},
        {"kind": "hist_labels", "option": "hbars", "setting": "looks", "extra": "none", "why": "bin labels on the vertical axis are painted at the label size set"},
    ],
)

p = Project("hbar_axes")
p.inputs()
inputs = data_objects()
onTop = ROOT.TGraphErrors(len(GRAPH))
onTop.SetName("g")
for k, (x, y) in enumerate(GRAPH):
    onTop.SetPoint(k, x, y)
    onTop.SetPointError(k, *GRAPH_ERRORS)
p.source("top", {"g": onTop})
for i, case in enumerate(todo):
    plot = S.Plot(f"h{i}", "hbars", "1d")
    pad = plot[1]
    add_data(pad, case["kind"]).SetDrawOption(OPTIONS[case["option"]])
    setting = case["setting"]
    if setting == "x_range":
        pad["X"].SetRange(0.5, 20.0)
    elif setting == "y_range":
        pad["Y"].SetRange(3.0, 7.0)
    elif setting == "room":
        pad["X"].SetRoomAboveMax(0.25)
    elif setting == "room_y":
        pad["Y"].SetRoomAboveMax(0.2)
    elif setting == "log":
        pad["X"].SetLog()
    elif setting == "looks":
        pad["X"].SetTitle("contents horizontal").SetLabelSize(0.031)
        pad["Y"].SetTitle("bins vertical").SetLabelSize(0.047)
    if case["extra"] == "graph":
        pad.AddData("g", "top").SetDrawOption(S.points)
    elif case["extra"] == "function":
        pad.AddFunction(f"{FUNCTION_VALUE}")
    p.pm.AddPlot(plot)

m = ROOT.TH2D("m", ";x;y", 12, -6.0, 6.0, 12, -6.0, 6.0)
h = ROOT.TH1D("hs", ";y;counts", 12, -6.0, 6.0)
for b in range(1, 13):
    h.SetBinContent(b, 10.0 + b)
    for c in range(1, 13):
        m.SetBinContent(b, c, b + c)
p.source("s", {"m": m, "hs": h})
side = S.Plot("side", S.PanelLayout([[S.Panel(), S.Panel(0.4, 1.0)]]))
side.SetGroup("named")
side[1].AddData("m", "s").SetDrawOption(S.col)
side[2].AddData("hs", "s").SetDrawOption(S.hbars)
side[2].SetRedrawAxes()
side[2]["X"].SetTitle("counts").SetTitleCenter()
p.pm.AddPlot(side)

run = p.plot()
check("the plots are made without errors", not run.errors(), " | ".join(run.errors()[:3]))


def contents(obj):
    ax = obj.GetXaxis()
    return [(ax.GetBinLowEdge(b), ax.GetBinUpEdge(b), obj.GetBinContent(b)) for b in range(1, ax.GetNbins() + 1)]


for i, case in enumerate(todo):
    what = describe(case)
    padObj = run.pad(f"h{i}", "hbars")
    frame = run.frame_hist(f"h{i}", "hbars")
    drawn = run.objects(f"h{i}", "hbars")
    if not padObj or not frame or not drawn:
        check(f"{what}: drawn", False, " | ".join(run.messages(f"h{i}", "hbars")))
        continue
    f = run.frame(f"h{i}", "hbars")
    bins = contents(drawn[0])
    setting = case["setting"]
    vertical = (frame.GetXaxis().GetBinLowEdge(frame.GetXaxis().GetFirst()), frame.GetXaxis().GetBinUpEdge(frame.GetXaxis().GetLast()))
    check(f"{what}: the bins on the vertical axis", close(f["Y"][0], vertical[0], 1e-9) and close(f["Y"][1], vertical[1], 1e-9), f"pad y {f['Y']}, bins {vertical}")
    if setting == "y_range":
        # the frame ends at the bin edges enclosing the range (variable bins: 2.7 and 7.5), as for every binned axis
        axis = drawn[0].GetXaxis()
        low, high = 3.0, 7.0
        if not close(axis.GetBinLowEdge(axis.FindFixBin(low)), low, 1e-6):
            low = axis.GetBinLowEdge(axis.FindFixBin(low))
        if not close(axis.GetBinLowEdge(axis.FindFixBin(high)), high, 1e-6):
            high = axis.GetBinUpEdge(axis.FindFixBin(high))
        check(f"{what}: the y range on the bins (vertical), at the bin edges enclosing it", close(f["Y"][0], low, 1e-9) and close(f["Y"][1], high, 1e-9), f"{f['Y']}, expected ({low}, {high})")
    if setting == "x_range":
        check(f"{what}: the x range on the contents (horizontal)", close(f["X"][0], 0.5, 1e-9) and close(f["X"][1], 20.0, 1e-9), f"{f['X']}")
    shown = [c for lo, hi, c in bins if lo >= f["Y"][0] - 1e-9 and hi <= f["Y"][1] + 1e-9]
    graphX = [x + GRAPH_ERRORS[0] for x, y in GRAPH if case["extra"] == "graph" and f["Y"][0] <= y <= f["Y"][1]]  # right ends of the points shown
    if case["extra"] == "function":
        funcs = [o for o in drawn if o.InheritsFrom("TF1")]
        check(f"{what}: the formula function spans the horizontal frame", len(funcs) == 1 and close(funcs[0].GetXmin(), f["X"][0], 1e-9) and close(funcs[0].GetXmax(), f["X"][1], 1e-9), f"{[(o.GetXmin(), o.GetXmax()) for o in funcs]}, frame {f['X']}")
    if setting == "log":
        positive = [c for c in shown if c > 0]
        check(f"{what}: a log horizontal axis from the smallest positive content shown", padObj.GetLogx() and positive and f["X"][0] <= min(positive) and f["X"][0] > 0.0 and f["X"][0] > 0.05 * min(positive), f"from {f['X'][0]}, smallest {min(positive) if positive else None}")
    elif setting == "room":
        largest = max(shown + graphX)
        check(f"{what}: a quarter of the width free right of everything drawn", close((f["X"][1] - largest) / (f["X"][1] - f["X"][0]), 0.25, 1e-6), f"frame {f['X']}, largest {largest}")
    elif setting == "room_y" and "labels" in DATA_KINDS[case["kind"]][2]:  # bins with labels: the axis cannot be widened
        said = [m for m in run.messages(f"h{i}", "hbars") if "The room on the Y axis of pad 1 is ignored: an axis with bin labels cannot be widened" in m]
        check(f"{what}: room above labelled bins ignored with a warning", len(said) == 1 and close(f["Y"][1], max(hi for lo, hi, c in bins)), f"frame {f['Y']}, {said}")
    elif setting == "room_y":
        top = max([hi for lo, hi, c in bins] + [y + GRAPH_ERRORS[1] for x, y in GRAPH if case["extra"] == "graph"])
        check(f"{what}: a fifth of the height free above everything drawn", close((f["Y"][1] - top) / (f["Y"][1] - f["Y"][0]), 0.2, 1e-6), f"frame {f['Y']}, top {top}")
    elif setting != "x_range":
        check(f"{what}: the contents fit horizontally", f["X"][0] <= min(min(shown), 0.0) + 1e-9 and f["X"][1] >= max(shown) - 1e-9, f"frame {f['X']}, contents {min(shown)} to {max(shown)}")
    if not padObj.GetLogx():
        check(f"{what}: the bars start at the left edge of the frame", close(drawn[0].GetMinimum(), f["X"][0], 1e-9), f"minimum {drawn[0].GetMinimum()}, frame from {f['X'][0]}")
    if setting == "looks":
        horizontal, verticalAxis = frame.GetYaxis(), frame.GetXaxis()  # HBAR: the histogram's y axis is drawn horizontally
        # ROOT paints bin labels at 0.66666 of the label size: a labelled axis stores the size divided by it, so they are painted as set
        verticalSize = 0.047 / 0.66666 if "labels" in DATA_KINDS[case["kind"]][2] else 0.047
        ok = horizontal.GetTitle() == "contents horizontal" and close(horizontal.GetLabelSize(), 0.031, 1e-6) and verticalAxis.GetTitle() == "bins vertical" and close(verticalAxis.GetLabelSize(), verticalSize, 1e-6)
        check(f"{what}: titles and label sizes on the axes drawn at each place", ok, f"horizontal {horizontal.GetTitle()!r} {horizontal.GetLabelSize()}, vertical {verticalAxis.GetTitle()!r} {verticalAxis.GetLabelSize()}")

mapPad, sidePad = run.pad("side", "named", 1), run.pad("side", "named", 2)
sideFrame = run.frame_hist("side", "named", 2)
if mapPad and sidePad and sideFrame:
    check("a side panel of a map: the map's vertical range", (round(sidePad.GetUymin(), 9), round(sidePad.GetUymax(), 9)) == (round(mapPad.GetUymin(), 9), round(mapPad.GetUymax(), 9)), f"{(sidePad.GetUymin(), sidePad.GetUymax())}")
    check("a side panel of a map: labels hidden on the shared vertical axis, kept on the count axis", sideFrame.GetXaxis().GetLabelSize() == 0.0 and sideFrame.GetYaxis().GetLabelSize() > 0.0, f"{(sideFrame.GetXaxis().GetLabelSize(), sideFrame.GetYaxis().GetLabelSize())}")
    copies = [o for o in sidePad.GetListOfPrimitives() if o.InheritsFrom("TH1") and o.GetXaxis().GetTitle() == "counts"]
    check("axes drawn again on top keep the centred title of the axis drawn there", copies and all(o.GetXaxis().TestBit(ROOT.TAxis.kCenterTitle) for o in copies), f"{len(copies)} copies")
else:
    check("the side panel of a map is drawn", False, " | ".join(run.messages("side", "named")))

# the frame draws no bars of its own: with the data taken away, the inside of the frame shows its fill only (a fill or a region behind the bars
# would be hidden by them, bins the data leaves out by its range would show)
bare = Project("hbar_frame")
steps = ROOT.TH1D("steps", "", 9, 1.0, 10.0)
for b in range(1, 10):
    steps.SetBinContent(b, b)
profile = ROOT.TProfile("profile", "", 9, 1.0, 10.0)
for b in range(1, 10):
    profile.Fill(b + 0.5, b)
    profile.Fill(b + 0.5, b + 0.2)
bare.source("s", {"steps": steps, "profile": profile})
for name in ("steps", "profile"):
    for option in OPTIONS:
        for ranged in (False, True):
            plot = S.Plot(f"{name}_{option}_{ranged}", "bare", "1d")
            data = plot[1].AddData(name, "s").SetDrawOption(OPTIONS[option])
            if ranged:
                data.SetRangeX(4.0, 7.0)
            plot[1].SetFrameFill(1001, ROOT.kYellow)
            bare.pm.AddPlot(plot)
bareRun = bare.plot("bare")
for name in ("steps", "profile"):
    for option in OPTIONS:
        for ranged in (False, True):
            canvas, pad = bareRun.canvas(f"{name}_{option}_{ranged}", "bare"), bareRun.pad(f"{name}_{option}_{ranged}", "bare")
            what = f"{name} drawn with {option}{', a range of its bins' if ranged else ''}"
            if not pad:
                check(f"plot made: {what}", False, " | ".join(bareRun.errors()[:2]))
                continue
            image, toPixel = pixels(canvas, lambda obj: not is_data(obj))
            (c0, r0), (c1, r1) = toPixel(pad.GetLeftMargin() + 0.04, 0.96 - pad.GetTopMargin()), toPixel(0.96 - pad.GetRightMargin(), pad.GetBottomMargin() + 0.04)
            inside = image[int(r0) : int(r1), int(c0) : int(c1)] & 0xFFFFFF
            check(f"the frame of horizontal bars draws no bars: {what}", bool((inside == 0xFFFF00).all()), f"{int((inside != 0xFFFF00).sum())} of {inside.size} pixels not in the fill of the frame")
finish()

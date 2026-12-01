"""Labels at values of choice (Axis::SetLabels) are painted as ROOT paints the labels of its own divisions:
- an axis labelled at the values ROOT's divisions fall on, with the numbers ROOT writes there, gives the same picture as ROOT's axis:
  ticks and their length, labels with their font, size, colour and offset, grid lines, the ticks on the opposite side of the frame,
  labels left out at the edge of the pad (Axis::SetHideClippedLabels) or kept, the title of the y axis beside the widest label, and a
  legend placed automatically at its distance from the ticks
- ticks are at the values chosen and nowhere else, on linear and log axes: values outside the frame and values a log axis cannot show
  are left out, of values given twice the first text is taken, an empty text gives the tick alone (also as the only value given); the
  texts are those given
- SetLabels() without values gives back ROOT's divisions, also over labels set in pad 0
- labels that cannot be drawn are said: on a Z axis, a value that is not finite (where they are set), none of them within the frame,
  an axis with bin labels, the axes of horizontal bars and of a 3d view
Cases: x and y axis × the looks of an axis; a linear and a log axis with values of every kind.
Reference: the picture of the same plot with ROOT's own divisions at these values; the values given.
"""

import math

import numpy as np

from srptest import ROOT, Project, S, bitmap, captured, check, finish

p = Project("chosen_labels", bases=("1d", "2d"))
h = ROOT.TH1D("h", "", 40, 0.0, 4.0)
for b in range(1, 41):
    h.SetBinContent(b, 0.5 + 0.08 * b)
    h.SetBinError(b, 0.1)
wide = ROOT.TH1D("wide", "", 30, np.geomspace(1.0, 1000.0, 31))
for b in range(1, 31):
    wide.SetBinContent(b, 10.0 * b)
named = ROOT.TH1D("named", "", 3, 0.0, 3.0)
for b, name in enumerate(("a", "b", "c"), 1):
    named.GetXaxis().SetBinLabel(b, name)
    named.SetBinContent(b, b)
m = ROOT.TH2D("m", "", 4, 0.0, 4.0, 4, 0.0, 4.0)
m.Fill(1.5, 2.5)
p.pm.AddDataSource("s", [h, wide, named, m])

# the looks of an axis: each applied to the x and the y axis of both plots of a pair
LOOKS = {
    "plain": lambda axis: axis,
    "grid": lambda axis: axis.SetGrid(),
    "no opposite ticks": lambda axis: axis.SetOppositeTicks(False),
    "long ticks": lambda axis: axis.SetTickLength(0.06),
    "label look": lambda axis: axis.SetLabelColor(ROOT.kRed + 1).SetLabelSize(0.03).SetLabelOffset(0.02).SetLabelFont(132),
    "axis colour": lambda axis: axis.SetAxisColor(ROOT.kBlue + 1),
    "clipped labels kept": lambda axis: axis.SetHideClippedLabels(False),
    "titles": lambda axis: axis.SetTitle("a title"),
}
NUMBERS = [(float(i), str(i)) for i in range(5)]
pairs = {}
for look, apply in LOOKS.items():
    for chosen in (False, True):
        name = f"{'set' if chosen else 'root'}_{len(pairs)}"
        plot = S.Plot(name, "pairs", "1d")
        plot[1].AddData("h", "s", "data")
        plot[1].AddLegend()  # placed automatically: beside the ticks, wherever they come from
        for axis in "XY":
            settings = apply(plot[1][axis].SetRange(0.0, 4.0))
            if chosen:
                settings.SetLabels(NUMBERS)
            else:
                settings.SetNumDivisions(-4)  # four divisions as they are: ticks and labels at 0, 1, 2, 3, 4, none between
        p.pm.AddPlot(plot)
    pairs[look] = (f"root_{len(pairs)}", f"set_{len(pairs)}")

# where the ticks are, and what is written at them
PI = [(0.0, "0"), (math.pi / 2, "#pi/2"), (math.pi, "#pi"), (9.0, "outside"), (-1.0, "outside"), (math.pi, "again"), (2.5, "")]
ENERGIES = [(1.0, "one"), (13.6, "Ry"), (511.0, "m_{e}"), (0.0, "zero"), (-5.0, "negative"), (5000.0, "outside"), (100.0, "")]
plot = S.Plot("linear", "ticks", "1d")
plot[1].AddData("h", "s")
plot[1]["X"].SetLabels(PI)
plot[1]["Y"].SetRange(0.0, 4.0).SetLabels([(1.0, "low"), (3.0, "high")])
p.pm.AddPlot(plot)
plot = S.Plot("tick_alone", "ticks", "1d")
plot[1].AddData("h", "s")
plot[1]["X"].SetLabels([(2.5, "")])
p.pm.AddPlot(plot)
plot = S.Plot("log", "ticks", "1d")
plot[1].AddData("wide", "s")
plot[1]["X"].SetLog().SetLabels(ENERGIES)
p.pm.AddPlot(plot)
plot = S.Plot("unset", "ticks", "1d")
plot[1].AddData("h", "s")
plot[0]["X"].SetLabels(PI)
plot[1]["X"].SetLabels()
p.pm.AddPlot(plot)
plot = S.Plot("none_inside", "ticks", "1d")
plot[1].AddData("h", "s")
plot[1]["X"].SetLabels([(7.0, "seven")])
p.pm.AddPlot(plot)
plot = S.Plot("bin_labels", "ticks", "1d")
plot[1].AddData("named", "s").SetDrawOption(S.hist)
plot[1]["X"].SetLabels(NUMBERS)
p.pm.AddPlot(plot)
plot = S.Plot("hbars", "ticks", "1d")
plot[1].AddData("h", "s").SetDrawOption(S.hbars)
plot[1]["X"].SetLabels(NUMBERS)
p.pm.AddPlot(plot)
plot = S.Plot("view", "ticks", "2d")
plot[1].AddData("m", "s").SetDrawOption(S.lego)
plot[1]["Y"].SetLabels(NUMBERS)
p.pm.AddPlot(plot)
run = p.plot("pairs", mode="png")
for look, (rootName, setName) in pairs.items():
    a, b = (bitmap(p.path("out", "pairs", f"{name}.png")) for name in (rootName, setName))
    same = a is not None and b is not None and a.shape == b.shape and np.array_equal(a, b)
    detail = "a picture is missing" if a is None or b is None else f"{int(np.sum(a != b)) if a.shape == b.shape else 'all'} pixels differ"
    check(f"labels at the values of ROOT's divisions, {look}: the picture of ROOT's axis", same, detail)
check("labels at the values of ROOT's divisions: no warnings or errors", not run.warnings() and not run.errors(), " | ".join(run.warnings() + run.errors()))

run = p.plot("ticks")


def pieces(name, axis):
    """the pieces of axis drawn for the labels of an axis of a plot, side by side: (from, to, option) along the axis"""
    found = [o for o in run.pad(name, "ticks").GetListOfPrimitives() if o.InheritsFrom("TGaxis") and o.GetName().startswith(f"labels_{axis}_")]
    return [((o.GetX1(), o.GetX2()) if axis == "X" else (o.GetY1(), o.GetY2())) + (o.GetOption(),) for o in found]


def ticks(name, axis, low, high):
    """the values with a tick on the side of the labels: the ends of the pieces within the frame"""
    ends = {round(v, 9) for a, b, option in pieces(name, axis) if "U" not in option for v in (a, b)}
    return sorted(ends - {round(low, 9), round(high, 9)})


with run.held():
    for name, axis, low, high, want in (
        ("linear", "X", 0.0, 4.0, [math.pi / 2, 2.5, math.pi]),  # (the label at 0 is at the end of the frame)
        ("linear", "Y", 0.0, 4.0, [1.0, 3.0]),
        ("tick_alone", "X", 0.0, 4.0, [2.5]),
        ("log", "X", 1.0, 1000.0, [13.6, 100.0, 511.0]),
    ):
        got = ticks(name, axis, low, high)
        check(f"{name} {axis} axis: ticks at the values chosen within the frame, and nowhere else", np.allclose(got, want, rtol=1e-9) if len(got) == len(want) else False, f"{got}, expected {want}")
        frame = next(o for o in run.pad(name, "ticks").GetListOfPrimitives() if o.InheritsFrom("TH1"))
        frameAxis = frame.GetXaxis() if axis == "X" else frame.GetYaxis()
        check(f"{name} {axis} axis: the frame axis draws no ticks and labels of its own", frameAxis.GetLabelSize() == 0 and frameAxis.GetTickLength() == 0, f"label size {frameAxis.GetLabelSize()}, tick length {frameAxis.GetTickLength()}")
        both = [o for o in pieces(name, axis) if "U" in o[2]]
        check(f"{name} {axis} axis: the same ticks, without labels, on the opposite side of the frame", len(both) == len(pieces(name, axis)) / 2 > 0, f"{len(both)} of {len(pieces(name, axis))} pieces")
    for name, why in (("unset", "SetLabels() over labels set in pad 0"), ("none_inside", ""), ("bin_labels", "an axis with bin labels"), ("hbars", "horizontal bars")):
        frame = next(o for o in run.pad(name, "ticks").GetListOfPrimitives() if o.InheritsFrom("TH1"))
        kept = not pieces(name, "X") and (name == "none_inside" or frame.GetXaxis().GetLabelSize() > 0)
        if why:
            check(f"{why}: ROOT's ticks and labels", kept, f"{len(pieces(name, 'X'))} pieces, label size {frame.GetXaxis().GetLabelSize()}")
macroTexts = []
canvas = run.canvas("log", "ticks")
for obj in canvas.GetPrimitive("Pad_1").GetListOfPrimitives() if canvas else []:
    if obj.InheritsFrom("TGaxis") and "U" not in obj.GetOption():
        stream = ROOT.std.ostringstream()
        obj.SavePrimitive(stream, "")
        macroTexts.append(str(stream.str()))
written = [text for text in ("one", "Ry", "m_{e}") if sum(f'"{text}"' in macro for macro in macroTexts) == 1]
check("log X axis: each text given is written once, an empty one and those of values left out never", written == ["one", "Ry", "m_{e}"] and not any(f'"{text}"' in macro for macro in macroTexts for text in ("zero", "negative", "outside")), f"{written}")
for name, text in (
    ("none_inside", "none of the values labelled on the X axis of pad 1 (SetLabels) lies within its frame"),
    ("bin_labels", "SetLabels on the X axis of pad 1 is ignored: the axis has the labels of its bins"),
    ("hbars", "SetLabels on the X axis of pad 1 is ignored: values of choice are labelled on the axes of a flat frame"),
    ("view", "SetLabels on the Y axis of pad 1 is ignored: values of choice are labelled on the axes of a flat frame"),
):
    check(f"{name}: said with the reason", any(text in line for line in run.warnings()), " | ".join(run.warnings()))
check("the plots with labels that can be drawn give no warnings or errors", not run.errors() and len(run.warnings()) == 4, " | ".join(run.errors() + run.warnings()))

# refused where they are set
plot = S.Plot("refused", "refused", "2d")
_, said = captured(lambda: plot[1]["Z"].SetLabels(NUMBERS))
check("labels on a Z axis: ignored with a warning where they are set", "The labels set for axis Z are ignored" in said, said)
_, said = captured(lambda: plot[1]["X"].SetLabels([(1.0, "one"), (math.nan, "nothing")]))
check("a value that is not finite: the labels are ignored with a warning where they are set", "the value of 'nothing' is not a finite number" in said, said)
finish()

"""Points drawn beside their x position (Data::SetShiftX).

Claims:
- the points of a histogram are moved by a fraction of the width of their bin, on a log axis of the width seen there; errors, contents and
  the x range of the frame stay, also of the first data of the pad (its automatic y range is that of the graph drawn, as for other aliases)
- the points of a graph are moved by the fraction of the distance to the nearest other point, a single point stays
- placeholders and the statistics use the histogram as it was
- the numerator and denominator of a ratio are divided where they are, the result is moved
- what cannot be moved (steps, functions, 2d data) is drawn as without a shift, with a warning; a shift of 0 changes nothing
- a shift of more than half a bin or none at all (nan) is ignored
Covers: linear and log axes, equal and variable bins.
"""

import math
from array import array

from srptest import ROOT, Project, S, check, finish

p = Project("shifted_points")
EDGES = [1.0, 2.0, 4.0, 10.0]
h = ROOT.TH1D("h", ";x;y", 3, array("d", EDGES))
for b in range(1, 4):
    h.SetBinContent(b, 10.0 + b)
    h.SetBinError(b, 1.0)
g, single = ROOT.TGraphErrors(), ROOT.TGraph()
for i, x in enumerate((1.0, 2.0, 5.0)):
    g.SetPoint(i, x, 10.0 + i)
    g.SetPointError(i, 0.0, 1.0)
single.SetPoint(0, 3.0, 11.0)
h2 = ROOT.TH2D("h2", ";x;y", 3, 0.0, 3.0, 3, 0.0, 3.0)
h2.Fill(1.0, 1.0)
p.source("s", {"h": h, "g": g, "single": single, "h2": h2, "f": ROOT.TF1("f", "10+x", 1.0, 10.0)})

SHIFT = 0.2
for log in (False, True):
    for order in (("h", "g"), ("g", "h")):
        for shift in (SHIFT, 0.0):
            plot = S.Plot(f"{order[0]}_{'log' if log else 'lin'}_{shift:g}".replace(".", "_"), "shift", "1d")
            for name in order:
                plot[1].AddData(name, "s", "<mean[.6g]>" if name == "h" else name).SetDrawOption(S.points).SetShiftX(shift)
            plot[1].AddLegend()
            plot[1]["X"].SetLog(log)
            p.pm.AddPlot(plot)
plot = S.Plot("ratio", "shift", "1d")
plot[1].AddRatio(S.Data("h", "s"), S.Data("h", "s")).SetDrawOption(S.points).SetShiftX(-SHIFT)
p.pm.AddPlot(plot)
plot = S.Plot("others", "shift", "1d")
plot[1].AddData("h", "s").SetDrawOption(S.hist).SetShiftX(SHIFT)
plot[1].AddData("f", "s").SetShiftX(SHIFT)
plot[1].AddData("single", "s").SetShiftX(SHIFT)
plot[1].AddData("h", "s").SetDrawOption(S.points).SetShiftX(0.6).SetShiftX(math.nan)
p.pm.AddPlot(plot)
plot = S.Plot("map", "shift", "2d")
plot[1].AddData("h2", "s").SetShiftX(SHIFT)
p.pm.AddPlot(plot)
run = p.plot()


def moved(x, width, log):
    return x * math.exp(SHIFT * width) if log else x + SHIFT * width


for log in (False, True):
    scale = math.log if log else float
    binned = [moved(0.5 * (lo + hi), scale(hi) - scale(lo), log) for lo, hi in zip(EDGES, EDGES[1:])]
    given = [moved(x, scale(other) - scale(x) if other > x else scale(x) - scale(other), log) for x, other in ((1.0, 2.0), (2.0, 1.0), (5.0, 2.0))]
    for order in (("h", "g"), ("g", "h")):
        name = f"{order[0]}_{'log' if log else 'lin'}"
        objects = dict(zip(order, run.objects(f"{name}_0_2", "shift")))
        for key, want in (("h", binned), ("g", given)):
            drawn = objects.get(key)
            x = list(drawn.GetX()) if drawn and drawn.InheritsFrom("TGraph") else []
            check(f"{name}: the points of {key} are moved", len(x) == 3 and all(math.isclose(a, b, rel_tol=1e-9) for a, b in zip(x, want)), f"{x} instead of {want}")
            check(f"{name}: contents and errors of {key} stay", drawn and list(drawn.GetY()) == ([11.0, 12.0, 13.0] if key == "h" else [10.0, 11.0, 12.0]) and list(drawn.GetEY()) == [1.0] * 3)
        frames = [(pad.GetUxmin(), pad.GetUxmax()) for pad in (run.pad(f"{name}_{s}", "shift") for s in ("0_2", "0"))]
        check(f"{name}: the x range is that without a shift", frames[0] == frames[1], frames)
        legends = [[e.GetLabel() for o in run.pad(f"{name}_{s}", "shift").GetListOfPrimitives() if o.InheritsFrom("TLegend") for e in o.GetListOfPrimitives()] for s in ("0_2", "0")]
        check(f"{name}: the placeholders show the histogram", legends[0] == legends[1] and f"{h.GetMean():.6g}" in legends[0], legends)
        check(f"{name}: a shift of 0 draws the histogram itself", any(o.InheritsFrom("TH1") for o in run.objects(f"{name}_0", "shift")))
        check(f"{name}: without warnings", not [m for m in run.messages(f"{name}_0_2", "shift") if "WARN" in m])
ratio = run.objects("ratio", "shift")
want = [0.5 * (lo + hi) - SHIFT * (hi - lo) for lo, hi in zip(EDGES, EDGES[1:])]
check("the points of a ratio are moved", ratio and all(math.isclose(a, b) for a, b in zip(ratio[0].GetX(), want)) and list(ratio[0].GetY()) == [1.0] * 3, ratio and list(ratio[0].GetX()))
messages = run.messages("others", "shift")
check("steps and a function: not moved, a warning each", sum("SetShiftX has no effect" in m for m in messages) == 2, messages)
alone = [o for o in run.objects("others", "shift") if o.InheritsFrom("TGraph")]
check("a single point stays", [list(o.GetX()) for o in alone] == [[3.0]], [list(o.GetX()) for o in alone])
check("a map: a warning", sum("SetShiftX has no effect" in m for m in run.messages("map", "shift")) == 1, run.messages("map", "shift"))
steps = [o for o in run.objects("others", "shift") if o.InheritsFrom("TH1")]
check("a shift beyond half a bin and nan are ignored: the histogram is drawn itself", len(steps) == 2, len(steps))
finish()

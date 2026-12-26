"""The colour levels of the first map of a pad (Data::SetContours: a number of equal levels or the levels themselves) are those of its colour
scale (levels above the range of the map end with the scale) and of the map, also fewer than ROOT's 20 (its default without levels); levels of later data (contour lines over a map) are their
own and leave the scale alone unless they are more. The boxes of a 3d histogram, which ROOT colours from the whole palette, take the
colours of the scale: the pad paints with a palette of one colour per level; levels given as values warn there and scale and boxes take
as many equal steps.
Every 2d kind and the 3d histograms, also with hostile values (all zero, crossing zero, near the largest float, all one value).
Covers: the frame takes the levels of the first data, a 3d histogram a palette of one colour per level; levels of 2d graphs and 2d
functions (were ignored; contour lines over them gave the scale their levels).
"""

import numpy as np

from srptest import DATA_2D, ROOT, Project, S, add_data, cases, check, close, describe, finish, has_variant, source_of

LEVELS = {"none": None, "five": 5, "thirty": 30, "values": [2.0, 5.0, 10.0, 30.0, 60.0]}
KINDS = DATA_2D + ("hist3d", "profile3d")
VARIANTS = ("normal", "zeros", "negative", "huge", "constant")  # hostile values: all zero, crossing zero, near the largest float, one value
OVERLAY = [3.0, 20.0]  # levels of contour lines drawn over the map


def levels_of(hist):
    return [hist.GetContourLevel(k) for k in range(hist.GetContour())] if hist else None


p = Project("colour_levels")
p.inputs(VARIANTS)
todo = cases(
    {"kind": list(KINDS), "levels": list(LEVELS), "overlay": [False, True], "variant": list(VARIANTS)},
    valid=lambda c: (not c["overlay"] or c["kind"] in DATA_2D) and has_variant(c["kind"], c["variant"]),
    always=lambda c: c["variant"] == "normal",  # small: every case of plain data in the fast run too
)
for i, case in enumerate(todo):
    plot = S.Plot(f"c{i}", "levels", "2d")
    data = add_data(plot[1], case["kind"], source_of(case["variant"]), case["variant"])
    levels = LEVELS[case["levels"]]
    if levels is not None:
        data.SetContours(levels)
    if case["overlay"]:
        add_data(plot[1], "hist2d").SetDrawOption(S.cont).SetContours(OVERLAY)
    p.pm.AddPlot(plot)
run = p.plot("levels")

for i, case in enumerate(todo):
    what = describe(case)
    frame = run.frame_hist(f"c{i}", "levels")
    drawn = run.drawn(f"c{i}", "levels")
    if not frame or not drawn:
        check(f"plot made: {what}", False, " | ".join(run.errors()[:2]))
        continue
    levels = LEVELS[case["levels"]]
    n = len(levels) if isinstance(levels, list) else (levels or 20)
    found = levels_of(frame)
    if isinstance(levels, list) and case["kind"] in DATA_2D:
        # those above the range of the map lie just above it: the scale ends there
        top = frame.GetMaximum() + 1e-9 * abs(frame.GetMaximum() - frame.GetMinimum())
        ok = len(found) == n and all(abs(have - min(level, top)) <= 1e-9 * max(1.0, abs(top)) for have, level in zip(found, levels))
    else:
        ok = len(found) == n and abs(found[0] - frame.GetMinimum()) <= 1e-9 * max(1.0, abs(frame.GetMinimum()))
    check(f"the colour scale has the levels of the first map: {what}", ok, f"{len(found)} levels {found[:3]}, expected {n}")
    obj = drawn[0][0]
    if obj.InheritsFrom("TGraph2D"):  # painted through a histogram ROOT makes when painting: set up as when the pad is painted
        pad = run.pad(f"c{i}", "levels")
        pad.cd()
        for setup in pad.GetListOfPrimitives():
            if setup.InheritsFrom("TExec") and setup.GetName().startswith("levels_"):
                setup.Exec()
        obj = pad.GetPrimitive(obj.GetName()).GetHistogram()
    if obj.InheritsFrom("TH1") or obj.InheritsFrom("TF2"):
        own = obj.GetContour() if obj.InheritsFrom("TF2") else len(levels_of(obj))
        check(f"the map has the levels: {what}", own == n or (levels is None and own in (0, 20)), f"{own} levels, expected {n}")
    if case["overlay"]:
        lines = drawn[1][0]
        check(f"contour lines keep their own levels: {what}", levels_of(lines) == OVERLAY, levels_of(lines))
    if case["kind"] in ("hist3d", "profile3d"):
        colours = set(run.palette(f"c{i}", "levels"))
        check(f"3d boxes painted with one colour per level: {what}", len(colours) == (n if levels is not None else 255) or (levels is None and len(colours) > 20), f"{len(colours)} colours")
warned = run.warnings("are coloured in")
want = sum(1 for case in todo if case["kind"] in ("hist3d", "profile3d") and isinstance(LEVELS[case["levels"]], list))
check("levels as values of a 3d histogram warn once each", len(warned) == want, f"{len(warned)} warnings, expected {want}")
others = [line for line in run.warnings() if line not in warned and not ("efficiency2d" in line and "all lie below its Z axis or colour levels" in line)]  # below levels made for counts
check("no other warnings", not others, " | ".join(others[:5]))
check("no errors", not run.errors(), " | ".join(run.errors()[:5]))

# levels stored with an input map are values of its contents: a map whose modifiers or ratio bring other contents takes ROOT's equal levels
# (all of it lay below the lowest level stored: nothing was coloured), a scaled one keeps them scaled
q = Project("stored_levels")
stored = ROOT.TH2D("stored", "", 4, 0.0, 4.0, 4, 0.0, 4.0)
for x in range(1, 5):
    for y in range(1, 5):
        stored.SetBinContent(x, y, x * y)
other = stored.Clone("other")
stored.SetContour(3, np.array([2.0, 5.0, 10.0]))
q.source("s", {"stored": stored, "other": other})
STORED = {  # plot: (how the data is added, its levels, None: ROOT's 20 from its minimum)
    "plain": (lambda pad: pad.AddData("stored", "s"), [2.0, 5.0, 10.0]),
    "scaled": (lambda pad: pad.AddData("stored", "s").Scale(0.5), [1.0, 2.5, 5.0]),
    "columns": (lambda pad: pad.AddData("stored", "s").NormalizeColumns(), None),
    "rows": (lambda pad: pad.AddData("stored", "s").NormalizeRows(), None),
    "ratio": (lambda pad: pad.AddRatio(S.Data("stored", "s"), S.Data("other", "s")), None),
}
for name, (add, _) in STORED.items():
    plot = S.Plot(name, "stored", "2d")
    add(plot[1])
    q.pm.AddPlot(plot)
storedRun = q.plot("stored")
for name, (_, want) in STORED.items():
    hist = next((obj for obj in storedRun.objects(name, "stored") if obj.InheritsFrom("TH2") and str(obj.GetName()).startswith("1:")), None)
    frame = storedRun.frame_hist(name, "stored")
    found = levels_of(hist)
    userLevels = bool(hist) and hist.TestBit(ROOT.TH1.kUserContour)
    ok = userLevels and all(close(a, b) for a, b in zip(found, want)) if want else hist and not userLevels and not frame.TestBit(ROOT.TH1.kUserContour)
    check(f"levels stored with a map: {'kept' if want else 'not those of other contents'} ({name})", ok, f"{found}, levels of its own: {userLevels}, expected {want}")
finish()

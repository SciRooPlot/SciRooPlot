"""Every data kind in every variant, histograms also stored as float, integer and char (values crossing zero, a NaN or infinite value, all zeros, no entries, a single bin or point, values
near the largest float, one value everywhere, a function NaN over part of its range) gives a plot with a finite frame and no ROOT errors,
on linear and log scales of its value axis: a log axis keeps a positive range (or is switched off with a warning when there is nothing
positive), the colour scale of a map has two different ends unless every content is zero. Data with a NaN or infinite value is reported
with a warning naming it, as data with contents beyond the largest float (ROOT finds axis ranges only below it) and a function NaN in
part of its range. A plot that ROOT throws an exception on while painting is reported and loses only itself (an axis too narrow for ROOT
with that reason). A TGraphMultiErrors without y error sets (ROOT crashes on it) is drawn as a TGraph, with a warning. Data without points
(a graph, a 1d TEfficiency without events) first in its pad is not drawn and leaves the frame to the data after it. A pad without data
whose log axis is given a range from zero or below draws that axis from three decades below its end, with the warning that the lower range is ignored;
an axis without extent, with infinite or undefined ends, or whose extent ROOT cannot compute with is reported (its pad stays empty);
a formula with brackets or quotation marks that do not match or a comment is refused with the reason, a constant (pi) alone is drawn;
a function giving the frame whose range on a log x axis ends right above zero is drawn on a linear axis, with a warning.
Covers: crashes on NaN points of TGraphMultiErrors and on empty 2d graphs, misplaced errors of
2d graphs after removing NaN points, the whole run lost to one plot ROOT could not paint, a map of one value painted in the lowest
colour (its scale had equal ends), the reasons given for a function NaN everywhere and for an efficiency of three dimensions, a function NaN in part of its range drawn as an empty plot (NaN frame), a function NaN at one point
(a removable singularity, inside the range or at one of its ends) taken for one ROOT cannot draw, the frame of an empty TEfficiency (0 to 1.1) hiding the data after it, data of one value up to rounding noise (a ratio by itself scaled) with axes of 16 digits or without frame.
"""

import math
import random
from array import array

from srptest import (
    DATA_KINDS,
    ROOT,
    STORAGES,
    STORED_KINDS,
    VARIANTS,
    Project,
    S,
    add_data,
    base_of,
    cases,
    check,
    close,
    describe,
    drawn_type,
    finish,
    formula,
    has_variant,
    holds_nonfinite,
    message_name,
    message_text,
    source_of,
)

p = Project("robust_frames")
p.inputs(VARIANTS, tuple(STORAGES))
todo = cases(
    {"kind": list(DATA_KINDS), "variant": list(VARIANTS), "log": [False, True], "storage": list(STORAGES)},
    valid=lambda c: has_variant(c["kind"], c["variant"]) and (c["storage"] == "double" or c["kind"] in STORED_KINDS),
)


def value_axis(kind):
    return {1: "Y", 2: "Z", 3: "C"}[DATA_KINDS[kind][0]]


# contents beyond ROOT's float range on a log colour scale: ROOT's TGaxis throws while painting the scale (length_error)
unpaintable = ROOT.TH2D("unpaintable", "", 4, 0.0, 4.0, 4, 0.0, 4.0)
for b in range(1, 5):
    unpaintable.SetBinContent(b, b, 1e200 * b)
p.source("unpaintable", {"unpaintable": unpaintable})
plot = S.Plot("a_unpaintable", "robust", "2d")  # defined first: the plots after it must still be made
plot[1].AddData("unpaintable", "unpaintable")
plot[1]["Z"].SetLog()
p.pm.AddPlot(plot)

# a removable singularity (one point where the formula is NaN, sin(x)/x at 0, hit by a sample): ROOT draws over it
plot = S.Plot("a_removable", "robust", "1d")
plot[1].AddFunction("sin(x)/x").SetRangeX(-10.0, 10.0)
p.pm.AddPlot(plot)
# the same point at an end of the range (the function a number right beside it), as the frame and drawn into the frame of other data
REMOVABLE_ENDS = {"start": ("sin(2*x)/x", 0.0, 20.0), "end": ("sin(x-20)/(x-20)", 0.0, 20.0), "start_far": ("sin(x-1e6)/(x-1e6)", 1e6, 1e6 + 20.0)}
for name, (text, low, high) in REMOVABLE_ENDS.items():
    for second in (False, True):
        plot = S.Plot(f"a_removable_{name}{'_second' if second else ''}", "robust", "1d")
        if second:
            plot[1].AddFunction("1").SetRangeX(low, high)
        plot[1].AddFunction(text).SetRangeX(low, high)
        p.pm.AddPlot(plot)

# a function infinite where ROOT samples it (a pole in the middle of a step), and one infinite from about x = 26.3 on: alone the axis
# range became NaN and nothing was drawn, not even the axes; 1/x from 0 is infinite only where ROOT does not look
INFINITE = {"pole": ("1/(x-50.5)", 100.0), "overflow": ("exp(x*x)", 100.0), "start": ("1/x", 100.0)}
for name, (text, high) in INFINITE.items():
    plot = S.Plot(f"a_infinite_{name}", "robust", "1d")
    plot[1].AddFunction(text).SetRangeX(0.0, high).SetNpx(100)
    p.pm.AddPlot(plot)
# infinite over the first tenth of a decade only, where ROOT samples it on a log axis
plot = S.Plot("a_infinite_log", "robust", "1d")
plot[1].AddFunction("exp(2/x)").SetRangeX(1e-3, 100.0)
plot[1]["X"].SetLog()
p.pm.AddPlot(plot)

# one value everywhere, exactly or up to rounding noise (a ratio by itself scaled): the same frame
rng = random.Random(1)
CONSTANT = {"TH1D": 3e4, "negative": -0.3, "TH1F": 3e4, "TProfile": 0.1, "TGraph": 3e4, "TH2D": 1.0, "log": 3e4, "log_graph": 3e4}
constant = {}
for name, value in CONSTANT.items():
    for noise in (False, True):
        values = [value * (1 + noise * rng.randint(-3, 3) * (1e-7 if name == "TH1F" else 2.3e-16)) for _ in range(9)]
        key = f"{name}{'_noise' if noise else ''}"
        if "graph" in name.lower():
            obj = ROOT.TGraph(9, array("d", range(9)), array("d", values))
            obj.SetName(key)
        elif name == "TH2D":
            obj = ROOT.TH2D(key, "", 3, 0, 3, 3, 0, 3)
            for i, v in enumerate(values):
                obj.SetBinContent(i % 3 + 1, i // 3 + 1, v)
        else:
            obj = getattr(ROOT, name if name.startswith("T") else "TH1D")(key, "", 9, 0, 9)
            for i, v in enumerate(values):
                if name == "TProfile":
                    obj.Fill(i + 0.5, value)
                    obj.Fill(i + 0.5, v)
                else:
                    obj.SetBinContent(i + 1, v)
                    obj.SetBinError(i + 1, 0)
        constant[key] = obj
        plot = S.Plot(key, "constant", "2d" if name == "TH2D" else "1d")
        plot[1].AddData(key, "constant")
        if name.startswith("log"):
            plot[1]["Y"].SetLog()
        p.pm.AddPlot(plot)
p.source("constant", constant)

# functions ROOT cannot draw (reported): the frame spans the values they have, with axes instead of an empty page
UNDRAWABLE = {"gaps": ("3*sqrt(sin(x))", 2.0, 3.2), "infinite": ("1e308+x", 0.5, 1.2), "nowhere": ("sqrt(-2-x*x)", 0.5, 1.2)}
for name, (text, _, _) in UNDRAWABLE.items():
    plot = S.Plot(f"a_undrawable_{name}", "robust", "1d")
    plot[1].AddFunction(text).SetRangeX(0.0, 20.0)
    p.pm.AddPlot(plot)

# formulas ROOT crashes on or never returns from (refused with the reason), and constants it knows by name, alone
REFUSED = {"sin(x))": "a ) closes no (", "[x)": "a ) closes no (", "(sin(x)": "a ( is not closed", "x'": "a ' has no partner", "x//2": "// starts a comment"}
CONSTANTS = {"pi": math.pi, "e": math.e}
for i, text in enumerate((*REFUSED, *CONSTANTS)):
    plot = S.Plot(f"formula_{i}", "formulas", "1d")
    plot[1].AddFunction(text).SetRangeX(0.0, 1.0)
    p.pm.AddPlot(plot)
plot = S.Plot("reference", "formulas", "1d")
plot[1].AddFunction("4*x")
plot[1].SetRefFunc("pi")
p.pm.AddPlot(plot)

# axes ROOT cannot draw (reported): without extent, with infinite or undefined ends, longer than the largest number, too short to divide
BAD_AXES = {
    "never_filled": (ROOT.TH1D("never_filled", "", 10, 0.0, 0.0), "X"),
    "endless": (ROOT.TH1D("endless", "", 10, -math.inf, math.inf), "X"),
    "undefined": (ROOT.TH1D("undefined", "", 10, math.nan, math.nan), "X"),
    "huge": (ROOT.TGraph(2, array("d", [1.0, 2.0]), array("d", [-1.7e308, 1.7e308])), "Y"),
    "tiny": (ROOT.TGraph(2, array("d", [1.0, 2.0]), array("d", [5e-324, 1e-323])), "Y"),
    "fine": (ROOT.TGraph(2, array("d", [1.0, 2.0]), array("d", [1e-100, 2e-100])), None),
}
p.source("bad_axes", {name: data for name, (data, _) in BAD_AXES.items()})
for name in BAD_AXES:
    plot = S.Plot(f"axis_{name}", "axes", "1d")
    plot[1].AddData(name, "bad_axes")
    p.pm.AddPlot(plot)
# 3d views with an axis ROOT crashes on: of the data, or by the range set
far = ROOT.TH2D("far", "", 5, 0.0, 1.0, 5, 0.0, 1e20)
far.Fill(0.5, 5e19)
box = ROOT.TH3D("box", "", 5, 0.0, 1.0, 5, 0.0, 1.0, 5, 0.0, 1.0)
box.Fill(0.5, 0.5, 0.5)
p.source("far_views", {"far": far, "box": box})
FAR_VIEWS = {"far": ("far", S.lego, None, "y"), "far_map": ("far", S.colz, None, ""), "range": ("box", S.box, ("Y", -1e30, 3.0), "y"), "range_z": ("box", S.box, ("Z", 0.0, 1e16), "z"), "near": ("box", S.box, ("Y", -1e15, 3.0), "")}
for name, (data, option, limits, _) in FAR_VIEWS.items():
    plot = S.Plot(f"view_{name}", "far_views", "2d")
    plot[1].AddData(data, "far_views").SetDrawOption(option)
    if limits:
        plot[1][limits[0]].SetRange(*limits[1:])
    p.pm.AddPlot(plot)
# points all at one place: a line through them draws nothing, they are drawn as points
p.source("one_place", {"same": ROOT.TGraph(3, array("d", [2.0] * 3), array("d", [5.0] * 3))})
plot = S.Plot("a_one_place", "robust", "1d")
plot[1].AddData("same", "one_place")
p.pm.AddPlot(plot)

# a 2d function that is NaN or infinite somewhere: ROOT leaves its 3d view empty (one that is a number everywhere is not reported)
UNDEFINED_2D = {"nan": "sqrt(x*y)", "infinite": "1/(x-0.5)+y", "none": "sqrt(x*x+y*y)"}
for name, text in UNDEFINED_2D.items():
    plot = S.Plot(f"a_undefined_2d_{name}", "robust", "2d")
    plot[1].AddFunction(text).SetRangeX(-10.0, 10.0).SetRangeY(-10.0, 10.0).SetNpx(20, 20).SetDrawOption(S.surf)
    p.pm.AddPlot(plot)
# nowhere a number: the colour scale had its ends swapped (and was never finished with few divisions)
plot = S.Plot("a_nowhere_2d", "robust", "2d")
plot[1].AddFunction("sqrt(-2-y*y)*x").SetRangeX(-10.0, 10.0).SetRangeY(-10.0, 10.0).SetDrawOption(S.colz)
p.pm.AddPlot(plot)

# a function that is NaN everywhere in its range, and an efficiency of three dimensions: not drawn, each with the reason
plot = S.Plot("a_nowhere", "robust", "1d")
plot[1].AddFunction("sqrt(-1-x*x)").SetRangeX(0.0, 2.0)
p.pm.AddPlot(plot)
eff3d = ROOT.TEfficiency("eff3d", "", 2, 0.0, 1.0, 2, 0.0, 1.0, 2, 0.0, 1.0)
eff3d.Fill(True, 0.2, 0.2, 0.2)
p.source("eff3d", {"eff3d": eff3d})
plot = S.Plot("a_eff3d", "robust", "1d")
plot[1].AddData("eff3d", "eff3d")
p.pm.AddPlot(plot)

# an axis spanning less than about 1e-196 (ROOT's axis throws) and a TGraphMultiErrors without y error sets (ROOT crashes making its histogram)
tiny = ROOT.TH1D("tiny", "", 10, 1e-300, 2e-300)
tiny.Fill(1.5e-300)
noErrorSets = ROOT.TGraphMultiErrors("noy", "", 4, 0)
for i in range(4):
    noErrorSets.SetPoint(i, i, 2.0 * i)
# contents with errors around 1e-250: no linear axis ROOT can draw, but a log axis
small = ROOT.TH1D("small", "", 10, 0, 10)
for b in range(1, 11):
    small.SetBinContent(b, 1e-250 * b)
    small.SetBinError(b, 1e-251)
p.source("rootbugs", {"tiny": tiny, "noy": noErrorSets, "small": small})
plot = S.Plot("a_small_log", "robust", "1d")
plot[1].AddData("small", "rootbugs")
plot[1]["Y"].SetLog()
p.pm.AddPlot(plot)
# a pad without data whose log axes are given a range from zero: the frame starts at a positive value
plot = S.Plot("a_empty_log", "robust", "1d")
plot[1]["X"].SetRange(0.0, 10.0).SetLog()
plot[1]["Y"].SetRange(0.0, 5.0).SetLog()
p.pm.AddPlot(plot)
# a function giving the frame on a log x axis whose range ends right above zero: no positive range to show
plot = S.Plot("a_log_end_at_zero", "robust", "1d")
plot[1].AddFunction("x+2").SetRangeX(-1.0, 1e-20)
plot[1]["X"].SetLog()
p.pm.AddPlot(plot)
for name in ("tiny", "noy"):
    plot = S.Plot(f"a_{name}", "robust", "1d")
    plot[1].AddData(name, "rootbugs")
    p.pm.AddPlot(plot)

# data without points first in its pad (not drawn) and the same kind after it: the frame of the data after it
UNDRAWN = tuple(k for k in DATA_KINDS if drawn_type(k) in ("graph", "graph2d") and has_variant(k, "empty"))
for kind in UNDRAWN:
    for name, variants in ((f"empty_first_{kind}", ("empty", "normal")), (f"alone_{kind}", ("normal",))):
        plot = S.Plot(name, "robust", base_of(kind))
        for variant in variants:
            add_data(plot[1], kind, source_of(variant), variant)
        p.pm.AddPlot(plot)

for i, case in enumerate(todo):
    plot = S.Plot(f"c{i}", "robust", base_of(case["kind"]))
    add_data(plot[1], case["kind"], source_of(case["variant"], case["storage"]), case["variant"])
    if case["log"]:
        plot[1][value_axis(case["kind"])].SetLog()
    p.pm.AddPlot(plot)
run = p.plot("robust")
log = run.log.splitlines()
for i, case in enumerate(todo):
    what = describe(case)
    pad = run.pad(f"c{i}", "robust")
    if pad is None:
        check(f"plot made: {what}", False, " | ".join(line for line in run.errors() if f"c{i} " in line or "Break" in line)[:300])
        continue
    ranges = [pad.GetUxmin(), pad.GetUxmax(), pad.GetUymin(), pad.GetUymax()]
    frame = run.frame_hist(f"c{i}", "robust")
    if frame and DATA_KINDS[case["kind"]][0] > 1:
        ranges += [frame.GetMinimum(), frame.GetMaximum()]
    # (a TF3 is drawn as surfaces in a 3d view: its frame has no contents to colour)
    nothingToColour = case["variant"] in ("zeros", "empty") or DATA_KINDS[case["kind"]][1] == "TF3"
    ordered = all(ranges[k] < ranges[k + 1] or (k == 4 and nothingToColour and ranges[k] == ranges[k + 1]) for k in range(0, len(ranges), 2))
    check(f"finite frame: {what}", all(math.isfinite(v) for v in ranges) and ordered, str(ranges))
    if case["log"] and frame and DATA_KINDS[case["kind"]][0] == 2:
        if pad.GetLogz():
            check(f"positive range on the log scale: {what}", 0 < frame.GetMinimum() < frame.GetMaximum(), f"{frame.GetMinimum()} to {frame.GetMaximum()}")
        else:
            ignored = [line for line in log if "The log scale of the Z axis of pad 1 is ignored" in line]
            check(f"log scale without positive values ignored with a warning: {what}", bool(ignored), "log scale off without warning")
for kind in UNDRAWN:
    first, alone = run.frame(f"empty_first_{kind}", "robust"), run.frame(f"alone_{kind}", "robust")
    same = first is not None and alone is not None and all(close(a, b, 1e-9) for axis in ("X", "Y") for a, b in zip(first[axis], alone[axis]))
    check(f"{kind} without points first in its pad: the frame of the data after it", same, f"{first} instead of {alone}")
unpaintableErrors = [line for line in run.errors() if "a_unpaintable" in line]
check("a plot ROOT cannot paint is made or reported", bool(run.pad("a_unpaintable", "robust")) or any("could not be painted" in line for line in unpaintableErrors), str(unpaintableErrors))
check("contents beyond the largest float are reported by name", any(message_text(line).split()[0] == "unpaintable:unpaintable" and "beyond the largest float" in line for line in run.warnings()), " | ".join(run.warnings()[:3]))
tinyErrors = [line for line in run.errors() if "a_tiny" in line]
check("an axis too narrow for ROOT: the plot is lost with the reason", not run.pad("a_tiny", "robust") and any("ROOT cannot draw one of its axes" in line for line in tinyErrors), str(tinyErrors))
smallFrame = run.frame("a_small_log", "robust")
check("contents too small for a linear axis of ROOT are drawn on a log axis", bool(smallFrame) and 0 < smallFrame["Y"][0] <= 0.9e-250 and smallFrame["Y"][1] >= 1e-249, f"{smallFrame}, {[line for line in run.errors() if 'a_small_log' in line]}")
emptyLog, emptyLogPad = run.frame("a_empty_log", "robust"), run.pad("a_empty_log", "robust")
check(
    "a pad without data with log axes from zero: log axes starting at a positive value",
    bool(emptyLog) and emptyLogPad.GetLogx() == 1 and emptyLogPad.GetLogy() == 1 and close(emptyLog["X"][0], 0.01, 1e-6) and close(emptyLog["Y"][0], 0.005, 1e-6) and close(emptyLog["X"][1], 10.0, 1e-6) and close(emptyLog["Y"][1], 5.0, 1e-6),
    f"{emptyLog}",
)
ignoredStart = [m for m in run.messages("a_empty_log", "robust") if "lower range (0)" in m and "the axis starts at its automatic minimum" in m]
check("a pad without data with log axes from zero: the lower ranges are reported as ignored", len(ignoredStart) == 2, " | ".join(run.messages("a_empty_log", "robust")))
endAtZero, endAtZeroPad = run.frame("a_log_end_at_zero", "robust"), run.pad("a_log_end_at_zero", "robust")
check("a function on a log x axis ending right above zero: drawn on a linear axis over its range", bool(endAtZero) and endAtZeroPad.GetLogx() == 0 and close(endAtZero["X"][0], -1.0, 1e-6) and abs(endAtZero["X"][1]) < 1e-6, f"{endAtZero}")
check(
    "a function on a log x axis ending right above zero: the log scale is reported as ignored",
    any("The log scale of the X axis of pad 1 is ignored: the axis range has no positive values" in m for m in run.messages("a_log_end_at_zero", "robust")),
    " | ".join(run.messages("a_log_end_at_zero", "robust")),
)
noErrorSetsDrawn = run.objects("a_noy", "robust")
check("a TGraphMultiErrors without y error sets is drawn as a TGraph", [o.ClassName() for o in noErrorSetsDrawn] == ["TGraph"], str([o.ClassName() for o in noErrorSetsDrawn]))
check("a TGraphMultiErrors without y error sets is reported", bool(run.warnings("rootbugs:noy is a TGraphMultiErrors without y errors")), " | ".join(run.warnings()[:3]))
nowhere = [line for line in run.warnings() if "sqrt(-1-x*x)" in line]
check("a function NaN in all of its range is reported with the range", len(nowhere) == 1 and "is NaN in all of [0, 2]: ROOT cannot draw it" in nowhere[0], " | ".join(nowhere) or " | ".join(run.warnings()[:3]))
threeDim = [line for line in run.errors() if "eff3d" in line and "Input data" in line]
check("an efficiency of three dimensions is refused with the reason", len(threeDim) == 1 and "is an efficiency of three dimensions: efficiencies are drawn in one or two" in threeDim[0], " | ".join(line for line in run.errors() if "eff3d" in line))
errors = [line for line in run.errors() if "a_unpaintable" not in line and "a_tiny" not in line and "eff3d" not in line]
check("no ROOT errors", not errors, " | ".join(errors[:5]))
undefined = sorted({case["kind"] for case in todo if case["variant"] == "undefined"})
unreportedUndefined = [kind for kind in undefined if not any("is NaN in " in line and (f"Function {kind}:" in line or formula(kind, "undefined") in line) for line in run.warnings())]
check("a function NaN in part of its range is reported by name", not unreportedUndefined, ", ".join(unreportedUndefined))
removable = run.pad("a_removable", "robust")
check(
    "a function NaN at one point only is drawn over its whole range without a warning",
    removable and math.isclose(removable.GetUxmin(), -10.0) and math.isclose(removable.GetUxmax(), 10.0) and not any("sin(x)/x" in line for line in run.warnings()),
    " | ".join(line for line in run.warnings() if "sin(x)/x" in line),
)
for name, (text, low, high) in REMOVABLE_ENDS.items():
    for second in (False, True):
        plotName = f"a_removable_{name}{'_second' if second else ''}"
        ranges = [(obj.GetXmin(), obj.GetXmax()) for obj in run.objects(plotName, "robust") if obj.InheritsFrom("TF1") and text in str(obj.GetTitle())]
        frame = run.frame(plotName, "robust")
        said = [line for line in run.warnings() if text in line]
        check(
            f"a function NaN only at an end of its range is drawn over the whole range, which the frame shows, without a warning: {plotName}",
            ranges == [(low, high)] and bool(frame) and frame["X"] == (low, high) and not said,
            f"drawn over {ranges}, frame {frame and frame['X']} | " + " | ".join(said),
        )
frame = run.frame("a_infinite_log", "robust")
said = [line for line in run.warnings() if "exp(2/x)" in line]
check(
    "a function infinite at the start of a log axis is drawn from its first finite value, with a warning",
    bool(frame) and all(map(math.isfinite, frame["Y"])) and math.isclose(frame["X"][0], 2 / 690.78, rel_tol=1e-3) and len(said) == 1 and "is infinite in parts of [0.001, 100]" in said[0],
    f"frame {frame} | " + " | ".join(said),
)
for name, (text, high) in INFINITE.items():
    frame = run.frame(f"a_infinite_{name}", "robust")
    said = [line for line in run.warnings() if text in line]
    end = 26.28 if name == "overflow" else high  # exp(x*x) reaches 1e300 there
    check(
        f"a function with infinite values has a finite frame up to its last finite value: {name}",
        bool(frame) and all(map(math.isfinite, frame["Y"])) and frame["Y"][1] > frame["Y"][0] and math.isclose(frame["X"][1], end, rel_tol=1e-3),
        f"frame {frame}",
    )
    reported = len(said) == 1 and "is infinite in parts of [0, 100]: drawn over [0, 26.2" in said[0]
    check(f"a function is reported as infinite only if a part of its range is lost: {name}", reported if name == "overflow" else not said, " | ".join(said))
for name, (text, low, high) in UNDRAWABLE.items():
    frame = run.frame(f"a_undrawable_{name}", "robust")
    check(f"a function ROOT cannot draw has a frame of the values it has: {name}", bool(frame) and frame["X"] == (0.0, 20.0) and low < frame["Y"][1] < high, f"frame {frame}")
    said = [line for line in run.warnings() if text in line]
    check(f"a function ROOT cannot draw is reported: {name}", len(said) == 1 and "ROOT cannot draw it" in said[0], " | ".join(said))
formulas = p.plot("formulas")
for i, (text, reason) in enumerate(REFUSED.items()):
    said = formulas.errors(f"'{text}' is not a valid function expression: {reason}.")
    check(f"a formula ROOT cannot take is refused with the reason: {text}", len(said) == 1 and not formulas.drawn(f"formula_{i}", "formulas"), " | ".join(formulas.errors()[:3]) or formulas.log[-300:])
for i, (text, value) in enumerate(CONSTANTS.items(), len(REFUSED)):
    drawn = formulas.drawn(f"formula_{i}", "formulas")
    check(f"a constant is drawn as function: {text}", bool(drawn) and math.isclose(drawn[0][0].Eval(0.5), value), str(drawn) or formulas.log[-300:])
check("a constant is drawn as reference function", bool(formulas.canvas("reference", "formulas")), formulas.log[-300:])
views = p.plot("far_views")
for name, (_, _, _, axis) in FAR_VIEWS.items():
    said = [line for line in views.errors("and ROOT draws no 3d view of numbers above 2e+15") if f"view_{name} " in line]
    check(f"a 3d view with an axis too far for ROOT is refused, others are drawn: {name}", (len(said) == 1 and f"the {axis} axis of pad 1 goes from" in said[0]) if axis else (not said and bool(views.canvas(f"view_{name}", "far_views"))), views.log[-600:])
said = p.plot("axes").warnings("ROOT cannot draw such an axis")
for name, (_, axis) in BAD_AXES.items():
    own = [line for line in said if f"axis_{name} " in line]
    check(f"an axis ROOT cannot draw is reported: {name}", len(own) == 1 and f"The {axis} axis of pad 1 goes from" in own[0] if axis else not own, " | ".join(own))
drawn = run.drawn("a_one_place", "robust")
check("a graph whose points are all at one place is drawn as points", bool(drawn) and "P" in drawn[0][1] and "L" not in drawn[0][1], str(drawn))
for name, text in UNDEFINED_2D.items():
    said = [line for line in run.warnings() if text in line]
    reported = len(said) == 1 and "is NaN or infinite in parts of its range, e.g. at (" in said[0]
    check(f"a 2d function is reported if it is not a number everywhere: {name}", not said if name == "none" else reported, " | ".join(said))
frame = run.frame_hist("a_nowhere_2d", "robust")
span = (frame.GetMinimum(), frame.GetMaximum()) if frame else None
said = [line for line in run.warnings() if "sqrt(-2-y*y)*x" in line]
check("a 2d function nowhere a number has a colour scale from 0 to 1 and is reported", span == (0.0, 1.0) and len(said) == 1 and "everywhere in its range" in said[0], f"{span} | " + " | ".join(said))
named = {message_name(case["kind"], case["variant"], source_of(case["variant"], case["storage"])) for case in todo if holds_nonfinite(case["kind"], case["variant"], case["storage"])}
unreported = sorted(name for name in named if not any(message_text(line).startswith(f"{name} ") and "NaN" in line for line in run.warnings()))
check("data with a NaN or infinite value is reported by name", not unreported, ", ".join(unreported))
constants = p.plot("constant")
for name, value in CONSTANT.items():
    ends = []
    for key in (name, f"{name}_noise"):
        frame, frameHist = constants.frame(key, "constant"), constants.frame_hist(key, "constant")
        ends.append(None if not frame else (frameHist.GetMinimum(), frameHist.GetMaximum()) if name == "TH2D" else frame["Y"])
    alike = all(ends) and all(math.isclose(a, b, rel_tol=1e-6) for a, b in zip(*ends))
    check(f"values equal up to rounding noise have the frame of one value: {name}", alike and ends[1][1] - ends[1][0] > 1e-5 * abs(value), str(ends))
finish()

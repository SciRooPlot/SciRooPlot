"""Every numerator kind divided by every denominator kind, in every variant, with uncorrelated and binomial (SetCorrelated) errors, and
with the errors of one side only (SetErrors: the other side divides as exact values, as if its errors were zero; binomial errors are
then ignored with a warning), gives the ratio plain ROOT gives, or is reported with an error and loses only its plot. The numerator and denominator are the data as drawn
without the division (profiles as the histograms of their means, TEfficiency as the graph or 2d histogram ROOT makes of it, THn projected).
Histograms by histograms of the same binning: TH1::Divide (TH2Poly only by the same polygons). Otherwise the division is that of the points
(the bin centres of a 1d histogram, with its errors): a denominator at other positions is interpolated with a cubic spline (TSpline3) of its
values (values of one sign: of their logarithms) and of its errors (then relative to the values), a histogram through its filled bins only (no knots at zero for empty bins); a zero denominator, or a
point inside an empty bin of a histogram denominator, drops the point (empty bin); uncorrelated errors add in quadrature, binomial ones as
TH1::Divide with option B; a negative denominator swaps asymmetric errors; a numerator without errors takes the errors of the denominator.
By a function: the value at the bin centre or point (no binomial errors), bins and points outside its range left out (a formula of the plot
definition has none). A function as numerator: sampled at the positions of the denominator. The result of a histogram is a histogram, of a
graph or function a graph. Every warning is expected.
Covers: function numerator by a denominator with errors, graph points removed with their errors, profiles
divided as their means, formulas as denominators divide the whole numerator, TGraphMultiErrors divided; TH2Poly
divided without reading past its bins; NaN in a denominator removed before the division (a spline through it was NaN everywhere); a steep spectrum in other bins as good as its own function; two
formulas without a range reported once; points beyond the denominator that a range of the ratio cuts away not warned about; a TGraphMultiErrors denominator sorted with its errors; a ratio by a function at its zeros reported; a function numerator without values where the denominator has them
reported as such; two formulas giving the frame divided over the pad range; graphs at the same
x values divided point by point whatever their kinds of errors; empty denominator bins (also NaN) no
knots of the interpolation (the ratio swung around them); an empty denominator of other binning reported once; NaN values of data drawn
and divided by in one plot said once; the same bins given by their number and by their edges (a warning of ROOT).
"""

import math

import numpy as np
from srptest import (
    DATA_KINDS,
    ROOT,
    Chunks,
    DivisionExpected,
    Func,
    Project,
    S,
    as_divided,
    base_of,
    cases,
    check,
    data_objects,
    describe,
    message_name,
    division_reference,
    finish,
    first_five,
    graph_values,
    has_variant,
    hist_diff,
    input_range,
    match_messages,
    ratio_input,
    source_of,
    stand_in,
    values_diff,
)

NUM_VARIANTS = ("normal", "negative", "nan", "empty", "single")
DEN_VARIANTS = ("normal", "negative", "zeros", "nan", "empty", "single", "unsorted")


p = Project("ratios")
chunks = Chunks("ratios")  # the full list has tens of thousands of plots: too many for one plot run
p.inputs(set(NUM_VARIANTS) | set(DEN_VARIANTS))
inputs = {variant: data_objects(variant) for variant in set(NUM_VARIANTS) | set(DEN_VARIANTS)}
KINDS = list(DATA_KINDS)
todo = cases(
    {"num": KINDS, "den": KINDS, "num_variant": list(NUM_VARIANTS), "den_variant": list(DEN_VARIANTS), "correlated": [False, True], "errors": ["both", "numer", "denom"]},
    valid=lambda c: has_variant(c["num"], c["num_variant"]) and has_variant(c["den"], c["den_variant"]) and "normal" in (c["num_variant"], c["den_variant"]),
    always=lambda c: c["num_variant"] == c["den_variant"] == "normal" and not c["correlated"] and c["errors"] == "both",
    named=[
        {"num": "function", "den": "graph_errors", "num_variant": "normal", "den_variant": "normal", "correlated": False, "why": "a function numerator by a denominator with errors"},
        {"num": "graph_multi", "den": "graph", "num_variant": "nan", "den_variant": "normal", "correlated": False, "why": "graph points removed with their errors"},
        {"num": "graph_multi", "den": "graph_errors", "num_variant": "normal", "den_variant": "negative", "correlated": False, "why": "a TGraphMultiErrors divided"},
        {"num": "profile", "den": "hist", "num_variant": "normal", "den_variant": "normal", "correlated": True, "why": "profiles divided as their means"},
        {"num": "hist2d", "den": "function2d", "num_variant": "normal", "den_variant": "normal", "correlated": False, "why": "a formula denominator divides the whole numerator"},
        {"num": "hist2poly", "den": "function2d", "num_variant": "normal", "den_variant": "normal", "correlated": False, "why": "TH2Poly statistics"},
        {"num": "hist2poly", "den": "hist2poly", "num_variant": "normal", "den_variant": "normal", "correlated": True, "why": "TH2Poly statistics"},
        {"num": "hist", "den": "graph_errors", "num_variant": "normal", "den_variant": "nan", "correlated": False, "why": "NaN denominator"},
        {"num": "hist", "den": "tf1", "num_variant": "normal", "den_variant": "zeros", "correlated": False, "why": "a function zero at every bin, reported"},
        {"num": "graph_errors", "den": "tf1_cpp", "num_variant": "normal", "den_variant": "zeros", "correlated": False, "why": "a function zero at every point, reported"},
        {"num": "graph_errors", "den": "hist_var", "num_variant": "normal", "den_variant": "nan", "correlated": False, "why": "NaN denominator"},
        {"num": "hist", "den": "hist_var", "num_variant": "normal", "den_variant": "nan", "correlated": False, "why": "empty denominator bins"},
        {"num": "hist", "den": "hist_var", "num_variant": "normal", "den_variant": "empty", "correlated": False, "why": "an empty denominator of other binning reported once"},
        {"num": "graph_errors", "den": "hist_var", "num_variant": "normal", "den_variant": "empty", "correlated": False, "why": "empty denominator bins"},
        {"num": "tf1", "den": "hist", "num_variant": "normal", "den_variant": "single", "correlated": False, "why": "empty denominator bins"},
        {"num": "tf1", "den": "graph_errors", "num_variant": "normal", "den_variant": "empty", "correlated": False, "why": "a function numerator by a graph without points"},
        {"num": "function", "den": "function", "num_variant": "normal", "den_variant": "normal", "correlated": False, "why": "one error for two formulas"},
        {"num": "graph_multi", "den": "graph_errors", "num_variant": "normal", "den_variant": "unsorted", "correlated": False, "why": "sorting a TGraphMultiErrors"},
        {"num": "hist", "den": "graph_multi", "num_variant": "normal", "den_variant": "unsorted", "correlated": False, "why": "sorting a TGraphMultiErrors"},
        {"num": "hist", "den": "hist", "num_variant": "normal", "den_variant": "normal", "correlated": False, "errors": "numer", "why": "data over simulation with the data errors"},
        {"num": "graph_asymm", "den": "hist_var", "num_variant": "normal", "den_variant": "normal", "correlated": False, "errors": "numer", "why": "asymmetric numerator errors only"},
        {"num": "graph_multi", "den": "graph_errors", "num_variant": "normal", "den_variant": "normal", "correlated": False, "errors": "denom", "why": "denominator errors only"},
        {"num": "hist", "den": "hist", "num_variant": "normal", "den_variant": "normal", "correlated": True, "errors": "numer", "why": "binomial errors ignored"},
    ],
)


bases = {}  # (kind, variant): the plot of the data as drawn alone
for i, case in enumerate(todo):
    for kind, variant in ((case["num"], case["num_variant"]), (case["den"], case["den_variant"])):
        if (kind, variant) not in bases:
            bases[(kind, variant)] = name = f"base{len(bases)}"
            p.pm.AddDataSource(name, p.path(f"{source_of(variant)}.root"))
            plot = S.Plot(name, chunks.add(name), base_of(kind))
            plot[1].AddData(ratio_input(kind, name, variant))
            p.pm.AddPlot(plot)
    for side, key in (("n", "num_variant"), ("d", "den_variant")):
        p.pm.AddDataSource(f"{side}{i}", p.path(f"{source_of(case[key])}.root"))
    plot = S.Plot(f"r{i}", chunks.add(f"r{i}"), base_of(case["num"]))
    ratio = plot[1].AddRatio(ratio_input(case["num"], f"n{i}", case["num_variant"]), ratio_input(case["den"], f"d{i}", case["den_variant"]))
    if case["correlated"]:
        ratio.SetCorrelated()
    if case.get("errors", "both") != "both":
        ratio.SetErrors(getattr(S, case["errors"] + "_errors"))
    p.pm.AddPlot(plot)
# a function numerator whose range holds none of the points of the denominator: an error saying so (not an unsupported division)
outside = ROOT.TF1("outside", "2*x", -5.0, -4.0)
p.source("outside", {"outside": outside})
plot = S.Plot("outside_range", chunks.add("outside_range"), "1d")
p.pm.AddDataSource("outside_den", p.path(f"{source_of('normal')}.root"))
plot[1].AddRatio(S.Data("outside", "outside"), S.Data("graph_errors", "outside_den"))
p.pm.AddPlot(plot)
# points beyond the denominator that a range of the ratio cuts away are not warned about
xs = [0.5 + i for i in range(10)]
beyond = {"graph": ROOT.TGraph(10), "hist": ROOT.TH1D("hist", "", 10, 0.0, 10.0), "den": ROOT.TGraph(6), "fun": ROOT.TF1("fun", "x + 1", 0.0, 6.0)}
for i, x in enumerate(xs):
    beyond["graph"].SetPoint(i, x, 2.0 + x)
    beyond["hist"].SetBinContent(i + 1, 2.0 + x)
for i in range(6):
    beyond["den"].SetPoint(i, 0.4 + 1.1 * i, 1.0 + i)
p.source("beyond", beyond)
CUTS = {"none": None, "inside": (0.5, 5.0), "partly": (0.5, 7.0)}
for num in ("graph", "hist"):
    for den in ("den", "fun"):
        for cut, limits in CUTS.items():
            plot = S.Plot(f"cut_{num}_{den}_{cut}", chunks.add(f"cut_{num}_{den}_{cut}"), "1d")
            ratio = plot[1].AddRatio(S.Data(num, "beyond"), S.Data(den, "beyond"))
            if limits:
                ratio.SetRangeX(*limits)
            p.pm.AddPlot(plot)
# two formulas of the plot definition giving the frame are divided over the x range of the pad
plot = S.Plot("formulas_pad_range", chunks.add("formulas_pad_range"), "1d")
plot[1]["X"].SetRange(1.0, 3.0)
plot[1].AddRatio(S.Data("x*x", S.kUserFunctions), S.Data("x", S.kUserFunctions))
p.pm.AddPlot(plot)
# a ratio of two functions is sampled at the number of points set for it
plot = S.Plot("formulas_npx", chunks.add("formulas_npx"), "1d")
plot[1]["X"].SetRange(1.0, 3.0)
plot[1].AddRatio(S.Data("x*x", S.kUserFunctions), S.Data("x", S.kUserFunctions)).SetNpx(7)
p.pm.AddPlot(plot)
# input functions divided where the denominator's range ends below the numerator's: sampled up to its end exactly
funcRanges = [(0.1 * i, 1.0 + 0.37 * i, 0.9 + 0.29 * i) for i in range(24)]  # (low, end of the numerator, end of the denominator)
for i, (lo, hiNum, hiDen) in enumerate(funcRanges):
    p.source(f"funcs{i}", {"num": ROOT.TF1(f"num{i}", "x + 1", lo, hiNum), "den": ROOT.TF1(f"den{i}", "x + 2", lo, hiDen)})
    plot = S.Plot(f"func_ends{i}", chunks.add(f"func_ends{i}"), "1d")
    plot[1].AddRatio(S.Data("num", f"funcs{i}"), S.Data("den", f"funcs{i}"))
    p.pm.AddPlot(plot)
# graphs at the same x values divide point by point whatever their kinds of errors, also with a repeated x (no interpolation needed)
repeatedX = (1.0, 2.0, 2.0)
asymm, symm = ROOT.TGraphAsymmErrors(3), ROOT.TGraphErrors(3)
for i, x in enumerate(repeatedX):
    asymm.SetPoint(i, x, 2.0 + i)
    asymm.SetPointError(i, 0.0, 0.0, 0.2, 0.4)
    symm.SetPoint(i, x, 1.0 + i)
    symm.SetPointError(i, 0.0, 0.1)
asymm.SetName("asymm")
symm.SetName("symm")
p.source("same_x", {"asymm": asymm, "symm": symm})
for name, (num, den) in {"same_x_asymm": ("asymm", "symm"), "same_x_symm": ("symm", "asymm")}.items():
    plot = S.Plot(name, chunks.add(name), "1d")
    plot[1].AddRatio(S.Data(num, "same_x"), S.Data(den, "same_x"))
    p.pm.AddPlot(plot)
run = chunks.plot(p)


expectedWarnings, expectedErrors = [], []
for kind, variant in bases:
    if variant in ("nan", "inf"):
        expectedWarnings.append((f" {message_name(kind, variant, bases[(kind, variant)])} has", "NaN or infinite"))
    if kind.startswith("graph2d") and variant == "single":
        expectedWarnings.append((f"Plot {bases[(kind, variant)]} ", "lie on one line or at one place"))
    if stand_in(kind, variant, inputs) is not None:
        expectedWarnings.append((f"Graph {kind}:{bases[(kind, variant)]} ", "has no points: it is not drawn"))


def without_errors(obj):
    """a copy that divides as exact values: no y errors (a profile as its means)"""
    if obj.InheritsFrom("TF1"):
        return obj
    copy = as_divided(obj) if obj.InheritsFrom("TH1") else obj.Clone(f"{obj.GetName()}_c")
    if copy.InheritsFrom("TH1"):
        for b in range(copy.GetNcells()):
            copy.SetBinError(b, 0.0)
        return copy
    if copy.InheritsFrom("TGraphMultiErrors"):
        for e in range(copy.GetNYErrors()):
            for i in range(copy.GetN()):
                copy.SetPointEY(i, e, 0.0, 0.0)
    for errors in (copy.GetEY(), copy.GetEYlow(), copy.GetEYhigh()):
        if errors:
            for i in range(copy.GetN()):
                errors[i] = 0.0
    return copy


def compare(i, case):
    """checks one ratio against its reference; collects its expected messages"""
    what = describe(case)
    objs = []
    for k in ("num", "den"):
        drawnAlone = run.drawn(bases[(case[k], case[f"{k}_variant"])])
        objs.append(drawnAlone[0][0] if drawnAlone else stand_in(case[k], case[f"{k}_variant"], inputs))
    numObj, denObj = objs
    if not numObj or not denObj:
        check(f"data drawn alone: {what}", False, " | ".join(run.errors()[:2]))
        return
    denInput = inputs[case["den_variant"]].get(case["den"])
    exp = DivisionExpected(message_name(case["num"], case["num_variant"], f"n{i}"), message_name(case["den"], case["den_variant"], f"d{i}"), input_range(denInput) if denInput else None)
    caseWarnings = []
    for k in ("num", "den"):  # each input reported by its name before the division
        if case[f"{k}_variant"] in ("nan", "inf") and not DATA_KINDS[case[k]][1].startswith("TF"):
            caseWarnings.append((f" {message_name(case[k], case[f'{k}_variant'], f'{k[0]}{i}')} has", "NaN or infinite"))
    profiles = [k for k in ("num", "den") if any(base.InheritsFrom(c) for base in ([numObj] if k == "num" else [denObj]) for c in ("TProfile", "TProfile2D", "TProfile3D"))]
    binomial = case["correlated"]
    errors = case.get("errors", "both")
    if errors != "both":
        numObj, denObj = (without_errors(numObj), denObj) if errors == "denom" else (numObj, without_errors(denObj))
    if binomial and errors != "both":
        binomial = False
        caseWarnings.append((f"SetCorrelated of ratio {message_name(case['num'], case['num_variant'], f'n{i}')} / {message_name(case['den'], case['den_variant'], f'd{i}')} ", "binomial errors need the errors of numerator and denominator"))
    if binomial and profiles:
        binomial = False
        # a ratio is named by its numerator and denominator
        caseWarnings.append((f"SetCorrelated of ratio {message_name(case['num'], case['num_variant'], f'n{i}')} / {message_name(case['den'], case['den_variant'], f'd{i}')} ", "is ignored: binomial errors are not defined for the mean values of a profile"))
    funcs = {k: Func(case[k], case[f"{k}_variant"], numObj if k == "num" else denObj) for k in ("num", "den") if DATA_KINDS[case[k]][1].startswith("TF")}
    ref = division_reference(numObj, denObj, funcs.get("num"), funcs.get("den"), binomial, exp)
    caseWarnings += [(exp.num, w) for w in exp.warnings]
    if ref is not None:  # a failing ratio, the first data of its pad, stops the plot before the pass that reports warnings
        expectedWarnings.extend(caseWarnings)
    drawn = run.drawn(f"r{i}")
    if ref is None:
        expectedErrors.extend(exp.errors + [f"Plot r{i} from group {chunks.groupOf[f'r{i}']} could not be created"])
        check(f"reported as not possible: {what}", not drawn, "the ratio was drawn")
        return
    if isinstance(ref, dict) and not ref["x"]:  # no points left: a graph without points is not drawn
        expectedWarnings.append((f"Graph {message_name(case['num'], case['num_variant'], f'n{i}')} ", "has no points: it is not drawn"))
        check(f"a ratio without points not drawn: {what}", not drawn, "drawn")
        return
    if not drawn:
        check(f"ratio made: {what}", False, " | ".join(line for line in run.errors() if f":n{i}" in line or f"r{i} " in line)[:300])
        return
    obs = drawn[0][0]
    rel = 1e-6 if numObj.ClassName().endswith("F") or denObj.ClassName().endswith("F") or "_cpp" in case["num"] + case["den"] else 1e-9
    if isinstance(ref, dict):
        ref = {k: v for k, v in ref.items() if not k.startswith("ErrorX")}  # the x errors are the numerator's (drawn or not by the alias)
        seen = graph_values(obs)
        if case["correlated"]:  # binomial errors of equal values: the terms cancel up to rounding, whose square root is compared as zero
            for values in (ref, seen):
                for key in [k for k in values if k.startswith(("ErrorY", "ey"))]:
                    values[key] = [0.0 if e < 1e-7 * abs(y) else e for e, y in zip(values[key], values["y"])]
        diff = values_diff(ref, seen, rel) if obs.InheritsFrom("TGraph") else f"drawn as {obs.ClassName()}, expected a graph"
    else:
        diff = hist_diff(ref, obs, rel)
    check(f"as plain ROOT: {what}", not diff, diff)


for i, case in enumerate(todo):
    with run.held(colours=False):  # thousands of canvases: each case frees those it read
        compare(i, case)


check("a function numerator without values at the denominator: not drawn", not run.drawn("outside_range"))
expectedErrors += ["none of the points of", f"Plot outside_range from group {chunks.groupOf['outside_range']} could not be created"]
sampled = [obj.GetN() for obj, _ in run.drawn("formulas_npx") if obj.InheritsFrom("TGraph")]
check("a ratio of two functions is sampled at the points of its SetNpx, without a warning", sampled == [7] and not run.warnings("SetNpx"), f"{sampled} | " + " | ".join(run.warnings("SetNpx")))
padRange = run.drawn("formulas_pad_range")
ratioPoints = [padRange[0][0].GetPointX(i) for i in range(padRange[0][0].GetN())] if padRange and padRange[0][0].InheritsFrom("TGraph") else []
check(
    "two formulas giving the frame: divided over the x range of the pad",
    ratioPoints and math.isclose(ratioPoints[0], 1.0) and math.isclose(ratioPoints[-1], 3.0) and all(math.isclose(padRange[0][0].GetPointY(i), x) for i, x in enumerate(ratioPoints)),
    str(ratioPoints[:3]) + " | " + " | ".join(run.errors("formulas_pad_range")),
)
for num in ("graph", "hist"):
    for den, text in (("den", "are outside the range"), ("fun", "outside the range of function")):
        said = {cut: [int(w.split(f" {'of' if den == 'den' else ('points' if num == 'graph' else 'bins')} ")[0].split()[-1]) for w in run.warnings(f"cut_{num}_{den}_{cut}") if text in w] for cut in CUTS}
        check(f"{num} / {den}: only the points a range of the ratio leaves are counted as beyond the denominator", said == {"none": [4], "inside": [], "partly": [1]}, str(said))
        if den == "den":
            expectedWarnings += [(f"cut_{num}_{den}_{cut}", f"points of {num}:beyond are outside the range") for cut in ("none", "partly")]
        else:
            expectedWarnings += [(f"cut_{num}_{den}_{cut}", f"{n} {'points' if num == 'graph' else 'bins'} of {num}:beyond lie outside the range of function") for cut, n in (("none", 4), ("partly", 1))]
cutShort = []
for i, (lo, hiNum, hiDen) in enumerate(funcRanges):
    drawn = run.drawn(f"func_ends{i}")
    graph = drawn[0][0] if drawn and drawn[0][0].InheritsFrom("TGraph") else None
    if not graph or graph.GetPointX(graph.GetN() - 1) != hiDen or run.warnings(f"func_ends{i}"):
        cutShort.append(f"{lo:g}..{hiNum:g}/{hiDen:g}")
check("functions divided where the denominator ends first: up to its end, without a point lost", not cutShort, str(cutShort[:4]) + " " + " | ".join(run.warnings()[:1]))
for name, (num, den) in {"same_x_asymm": (asymm, symm), "same_x_symm": (symm, asymm)}.items():
    drawn = run.drawn(name)
    got = [drawn[0][0].GetPointY(i) for i in range(drawn[0][0].GetN())] if drawn else []
    want = [num.GetPointY(i) / den.GetPointY(i) for i in range(3)]
    check(f"graphs at the same x values with a repeated x divided point by point: {name}", len(got) == 3 and all(math.isclose(a, b) for a, b in zip(got, want)), f"{got} expected {want}" + " | ".join(run.errors(name)))
unmatched, unexpected = match_messages(run.warnings(), expectedWarnings, True)
check("every warning expected", not unexpected, first_five(unexpected))
check("every expected warning given", not unmatched, first_five(unmatched))
unmatched, unexpected = match_messages(run.errors(), expectedErrors, False)
check("every error expected", not unexpected, first_five(unexpected))
check("every expected error given", not unmatched, first_five(unmatched))

# data drawn and divided by in the same plot (and divided by itself): its NaN values are said once
n = Project("nan_once", bases=("1d_ratio",))
withNan = ROOT.TH1D("withNan", "", 4, 0.0, 4.0)
for b, v in enumerate((1.0, math.nan, 2.0, 3.0), 1):
    withNan.SetBinContent(b, v)
n.source("ns", {"withNan": withNan})
plot = S.Plot("drawn_and_divided", "nan", "1d_ratio")
plot[1].AddData("withNan", "ns")
plot[2].AddRatio(["withNan", "ns"], ["withNan", "ns"])
n.pm.AddPlot(plot)
nanRun = n.plot("nan")
said = [w for w in nanRun.warnings() if "withNan:ns has 1 bin with NaN or infinite values" in w]
check("data drawn and divided by itself: its NaN values said once", len(said) == 1, " | ".join(nanRun.warnings()))
drawnNan = nanRun.objects("drawn_and_divided", "nan", 1)
check("a NaN bin does not give a histogram stored errors", any("withNan" in o.GetName() for o in drawnNan) and not any(o.InheritsFrom("TH1") and o.GetSumw2N() for o in drawnNan), str([(o.GetName(), o.ClassName()) for o in drawnNan]))
# the same bins given by their number and by their edges: divided bin by bin without a word
b = Project("same_bins", bases=("1d_ratio",))
bins = {"counted": ROOT.TH1D("counted", "", 4, 0.0, 4.0), "edges": ROOT.TH1D("edges", "", 4, np.array([0.0, 1.0, 2.0, 3.0, 4.0]))}
for value, hist in enumerate(bins.values(), 2):
    for k in range(1, 5):
        hist.SetBinContent(k, value * k)
b.source("bs", bins)
for name, (num, den) in {"by_edges": ("counted", "edges"), "by_number": ("edges", "counted")}.items():
    plot = S.Plot(name, "bins", "1d_ratio")
    plot[1].AddData(num, "bs")
    plot[2].AddRatio([num, "bs"], [den, "bs"])
    b.pm.AddPlot(plot)
binsRun = b.plot("bins")
for name, expected in (("by_edges", 2 / 3), ("by_number", 3 / 2)):
    drawn = next((o for o in binsRun.objects(name, "bins", 2) if o.InheritsFrom("TH1")), None)
    check(f"the same bins given by number and by edges divided bin by bin: {name}", drawn and all(math.isclose(drawn.GetBinContent(k), expected) for k in range(1, 5)), f"{drawn and drawn.GetBinContent(1)}")
said = [line for line in binsRun.log.splitlines() if "Warning in <" in line or "[ WARN" in line]
check("the same bins given by number and by edges: no warning", not said, " | ".join(said))
# a steep denominator with few points cannot be interpolated reliably: warned about, unless it has many points, is flat, its errors are
# larger than what is uncertain, or the points are at the same x values
steep = Project("steep_denominator", bases=("1d_ratio",))


def power_law(n, power, error, low=0.15, high=50.0):
    """n points of x^power from low to high with these relative errors"""
    x = np.geomspace(low, high, n)
    y = x**power
    return ROOT.TGraphErrors(n, x, y, np.zeros(n), error * y)


steep.source("st", {"numer": power_law(60, -2.0, 0.001, 0.2, 45.0), "few": power_law(6, -2.0, 0.001), "enough": power_law(20, -2.0, 0.001), "many": power_law(200, -2.0, 0.001), "flat": power_law(6, 0.01, 0.001), "uncertain": power_law(6, -2.0, 2.0), "same": power_law(60, -3.0, 0.001, 0.2, 45.0)})
for name in ("few", "enough", "many", "flat", "uncertain", "same"):
    plot = S.Plot(name, "steep", "1d_ratio")
    plot[1].AddData("numer", "st")
    plot[2].AddRatio(["numer", "st"], [name, "st"])
    steep.pm.AddPlot(plot)
steepRun = steep.plot("steep")
for name in ("few", "enough", "many", "flat", "uncertain", "same"):
    said = [w for w in steepRun.warnings() if f"{name}:st cannot be interpolated reliably" in w]
    check(f"a ratio by a denominator that is {name}: {'a' if name == 'few' else 'no'} warning that its interpolation is uncertain", steepRun.objects(name, "steep", 2) and len(said) == (name == "few"), " | ".join(steepRun.warnings()))
# a spectrum falling as pT^-5 in bins of 0.5, dividing the same spectrum in bins of 0.25 (contents: the function at the bin centres)
spectrum = Project("spectrum_other_bins", bases=("1d_ratio",))


def falling(name, nBins, sign=1):
    h = ROOT.TH1D(name, "", nBins, 1.0, 11.0)
    for k in range(1, nBins + 1):
        h.SetBinContent(k, sign * h.GetBinCenter(k) ** -5)
        h.SetBinError(k, 0.02 * h.GetBinCenter(k) ** -5)
    return h


spectrum.source("sp", {"fine": falling("fine", 40), "coarse": falling("coarse", 20), "negative": falling("negative", 20, -1)})
for name in ("coarse", "negative"):
    plot = S.Plot(name, "spectrum", "1d_ratio")
    plot[1].AddData("fine", "sp")
    plot[2].AddRatio(["fine", "sp"], [name, "sp"])
    spectrum.pm.AddPlot(plot)
spectrumRun = spectrum.plot("spectrum")
for name, sign in (("coarse", 1), ("negative", -1)):
    ratio = next((o for o in spectrumRun.objects(name, "spectrum", 2) if o.InheritsFrom("TH1") and o.GetNbinsX() == 40), None)
    inside = [k for k in range(5, 39) if ratio and ratio.GetBinCenter(k) > 2]
    off = max((abs(sign * ratio.GetBinContent(k) - 1) for k in inside), default=1)
    offError = max((abs(ratio.GetBinError(k) / (0.02 * math.sqrt(2)) - 1) for k in inside), default=1)
    check(f"a steep spectrum divided by itself in other bins ({name}): one, with the errors of both sides", off < 0.01 and offError < 0.02, f"off by {off:.3g}, the errors by {offError:.3g}")
finish()

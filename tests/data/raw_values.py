"""What is drawn is what a computation by hand gives from the raw numbers of the input (the counts, the values filled), not from the
objects ROOT makes of the input:
- a stored efficiency (TEfficiency) has the interval of the statistic option and confidence level stored with it: Clopper-Pearson,
  normal, Wilson, Agresti-Coull, Feldman-Cousins, mid-p, and the Bayesian ones with Jeffreys' and the uniform prior (the mean of the
  posterior with its central interval), each computed from the passed and total counts of a bin; a 2d efficiency is a histogram of
  the fractions, each with the mean of its lower and upper error (none for a fraction of 0, which is drawn as an empty cell);
- the mean and standard deviation of a histogram (statistics box, <mean>, <stddev>) are those of the values filled, also along an axis
  scaled with ScaleX, ScaleY or ScaleZ: the factor times those of the input, not the moments of the bin centres.
- <median> of a histogram is the value half of its contents lie below, the contents spread evenly over each bin; it stays that of the
  counts when they are divided by the bin widths (DivideBinWidth, Density) or normalised as a density, whatever the widths of the bins.
- <scale> is the factor the values are drawn times: that of Scale times that of the axis of the values (ScaleY of 1d, ScaleZ of 2d data).
Covers: the frequentist options of an efficiency read from a file, the errors of a 2d efficiency, the statistics of scaled axes,
<scale> of values scaled with ScaleY or ScaleZ, the median of densities in bins of different widths.
"""

import math

import numpy as np
from srptest import ROOT, Project, S, check, close, finish

p = Project("raw_values")

# ---------------------------------------------------------------------------------------------
# efficiencies: the interval of every statistic option, from the counts
# ---------------------------------------------------------------------------------------------
TOTAL = (40, 25, 60, 12, 80, 33)
PASSED = (4, 20, 31, 12, 0, 16)
E = ROOT.TEfficiency
INTERVALS = {  # option: the bounds (total, passed, level, upper) of ROOT's functions for single counts
    "cp": (E.kFCP, E.ClopperPearson),
    "normal": (E.kFNormal, E.Normal),
    "wilson": (E.kFWilson, E.Wilson),
    "agresti_coull": (E.kFAC, E.AgrestiCoull),
    "feldman_cousins": (E.kFFC, E.FeldmanCousins),
    "mid_p": (E.kMidP, E.MidPInterval),
    "jeffreys": (E.kBJeffrey, lambda total, passed, level, upper: E.Bayesian(total, passed, level, 0.5, 0.5, upper)),  # central
    "uniform": (E.kBUniform, lambda total, passed, level, upper: E.Bayesian(total, passed, level, 1.0, 1.0, upper)),
}
PRIORS = {"jeffreys": 0.5, "uniform": 1.0}
LEVELS = (0.683, 0.95)
efficiencies = {}
for option, (statistic, _) in INTERVALS.items():
    for level in LEVELS:
        name = f"eff_{option}_{round(100 * level)}"
        eff = E(name, name, len(TOTAL), 0.0, float(len(TOTAL)))
        eff.SetStatisticOption(statistic)
        eff.SetConfidenceLevel(level)
        for i, (total, passed) in enumerate(zip(TOTAL, PASSED)):
            eff.SetTotalEvents(i + 1, total)
            eff.SetPassedEvents(i + 1, passed)
        efficiencies[name] = eff
TOTAL2D = ((40, 25, 60), (12, 80, 33))  # [y][x]
PASSED2D = ((4, 20, 31), (12, 0, 16))
eff2d = E("eff2d", "eff2d", 3, 0.0, 3.0, 2, 0.0, 2.0)
eff2d.SetStatisticOption(E.kFWilson)
eff2d.SetConfidenceLevel(0.683)
for iy, (totals, passeds) in enumerate(zip(TOTAL2D, PASSED2D)):
    for ix, (total, passed) in enumerate(zip(totals, passeds)):
        eff2d.SetTotalEvents(eff2d.GetGlobalBin(ix + 1, iy + 1), total)
        eff2d.SetPassedEvents(eff2d.GetGlobalBin(ix + 1, iy + 1), passed)
efficiencies["eff2d"] = eff2d
p.source("eff", efficiencies)
for name in efficiencies:
    plot = S.Plot(name, "eff", "2d" if name == "eff2d" else "1d")
    plot[1].AddData(name, "eff")
    p.pm.AddPlot(plot)

# ---------------------------------------------------------------------------------------------
# statistics: the moments of the values filled, along scaled axes too
# ---------------------------------------------------------------------------------------------
rng = np.random.default_rng(1)
VALUES = {axis: rng.uniform(0.0, 10.0, 500) ** (1.0 + 0.5 * i) / 10.0 ** (0.5 * i) for i, axis in enumerate("xyz")}  # skewed: not at the bin centres on average
WEIGHTS = rng.uniform(0.5, 2.0, 500)
FACTORS = {"x": 2.5, "y": 0.2, "z": 30.0}
filled = {
    "h1": ROOT.TH1D("h1", "", 8, 0.0, 10.0),
    "h1_var": ROOT.TH1D("h1_var", "", 5, np.array([0.0, 0.5, 2.0, 4.0, 7.0, 10.0])),
    "h2": ROOT.TH2D("h2", "", 8, 0.0, 10.0, 6, 0.0, 10.0),
    "h3": ROOT.TH3D("h3", "", 8, 0.0, 10.0, 6, 0.0, 10.0, 5, 0.0, 10.0),
    "prof": ROOT.TProfile("prof", "", 8, 0.0, 10.0),
}
for x, y, z, w in zip(VALUES["x"], VALUES["y"], VALUES["z"], WEIGHTS):
    filled["h1"].Fill(x, w)
    filled["h1_var"].Fill(x, w)
    filled["h2"].Fill(x, y, w)
    filled["h3"].Fill(x, y, z, w)
    filled["prof"].Fill(x, y, w)
p.source("filled", filled)
SCALED = {  # plot: (input, the axes scaled)
    "stats_h1": ("h1", ""),
    "stats_h1_x": ("h1", "x"),
    "stats_h1_var_x": ("h1_var", "x"),
    "stats_h2_x": ("h2", "x"),
    "stats_h2_xy": ("h2", "xy"),
    "stats_h3": ("h3", ""),
    "stats_h3_xyz": ("h3", "xyz"),
    "stats_h3_z": ("h3", "z"),
    "stats_prof_x": ("prof", "x"),
}
for name, (source, axes) in SCALED.items():
    plot = S.Plot(name, "stats", "1d" if filled[source].GetDimension() == 1 else "2d")
    data = plot[1].AddData(source, "filled", "<mean[.12g]> <stddev[.12g]>")
    for axis in axes:
        getattr(data, f"Scale{axis.upper()}")(FACTORS[axis])
    plot[1].AddLegend()
    p.pm.AddPlot(plot)

# the factor of the values: plot: (input, the calls, the factor)
FACTOR = {
    "factor_scale": ("h1", lambda data: data.Scale(3.0), 3.0),
    "factor_scale_y": ("h1", lambda data: data.Scale(3.0).ScaleY(2.0), 6.0),
    "factor_y": ("prof", lambda data: data.ScaleY(0.5), 0.5),
    "factor_x": ("h1", lambda data: data.ScaleX(2.0), 1.0),
    "factor_z_2d": ("h2", lambda data: data.ScaleZ(4.0).Scale(2.0), 8.0),
    "factor_y_2d": ("h2", lambda data: data.ScaleY(4.0), 1.0),
    "factor_z_3d": ("h3", lambda data: data.ScaleZ(4.0), 1.0),
}
for name, (source, modify, _) in FACTOR.items():
    plot = S.Plot(name, "stats", "1d" if filled[source].GetDimension() == 1 else "2d")
    modify(plot[1].AddData(source, "filled", "<scale[.12g]> <integral[.12g]>"))
    plot[1].AddLegend()
    p.pm.AddPlot(plot)

# the median of counts in bins of different widths, as counts and as densities: plot: the calls
MEDIAN = {
    "median_counts": lambda data: data,
    "median_divided": lambda data: data.DivideBinWidth(),
    "median_density": lambda data: data.Density(),
    "median_as_density": lambda data: data.DivideBinWidth().NormalizeArea(),
    "median_scaled": lambda data: data.DivideBinWidth().Scale(7.0),
    "median_range": lambda data: data.DivideBinWidth().SetRangeX(0.5, 7.0),
}
for name, modify in MEDIAN.items():
    plot = S.Plot(name, "stats", "1d")
    modify(plot[1].AddData("h1_var", "filled", "<median[.12g]>"))
    plot[1].AddLegend()
    p.pm.AddPlot(plot)

run = p.plot()

for option, (_, bound) in INTERVALS.items():
    for level in LEVELS:
        name = f"eff_{option}_{round(100 * level)}"
        drawn = run.drawn(name, "eff")
        graph = drawn[0][0] if drawn else None
        wrong = [] if graph and graph.GetN() == len(TOTAL) else ["not drawn with a point per bin"]
        for i, (total, passed) in enumerate(zip(TOTAL, PASSED)):
            if wrong:
                break
            # the Bayesian estimate is the mean of the posterior (the prior Beta(a, a) with the counts added)
            value = (passed + PRIORS[option]) / (total + 2.0 * PRIORS[option]) if option in PRIORS else passed / total
            low, high = value - bound(total, passed, level, False), bound(total, passed, level, True) - value
            got = (graph.GetPointY(i), graph.GetErrorYlow(i), graph.GetErrorYhigh(i))
            if not all(close(a, b, 1e-9) for a, b in zip(got, (value, low, high))):
                wrong.append(f"{passed} of {total}: {got[0]:.6g} -{got[1]:.6g} +{got[2]:.6g}, expected {value:.6g} -{low:.6g} +{high:.6g}")
        check(f"efficiency with the {option} interval at {level}: values and errors from the counts", not wrong, "; ".join(wrong[:2]))

drawn = run.drawn("eff2d", "eff")
hist = drawn[0][0] if drawn else None
wrong = [] if hist and hist.InheritsFrom("TH2") else ["not drawn as a 2d histogram"]
for iy, (totals, passeds) in enumerate(zip(TOTAL2D, PASSED2D)):
    for ix, (total, passed) in enumerate(zip(totals, passeds)):
        if wrong:
            break
        value = passed / total
        error = 0.5 * (E.Wilson(total, passed, 0.683, True) - E.Wilson(total, passed, 0.683, False)) if passed else 0.0
        got = (hist.GetBinContent(ix + 1, iy + 1), hist.GetBinError(ix + 1, iy + 1))
        # ROOT makes a histogram of floats
        if not close(got[0], value, 1e-6) or not close(got[1], error, 1e-6):
            wrong.append(f"{passed} of {total}: {got[0]:.6g} +-{got[1]:.6g}, expected {value:.6g} +-{error:.6g}")
check("2d efficiency: the fractions with the mean of their lower and upper errors", not wrong, "; ".join(wrong[:2]))


def legend_label(name):
    legend = next((prim for prim in run.pad(name, "stats").GetListOfPrimitives() if prim.InheritsFrom("TLegend")), None) if run.pad(name, "stats") else None
    return legend.GetListOfPrimitives().First().GetLabel() if legend else ""


def moments(axis, factor):
    values = factor * VALUES[axis]
    mean = np.average(values, weights=WEIGHTS)
    return mean, math.sqrt(np.average((values - mean) ** 2, weights=WEIGHTS))


for name, (source, axes) in SCALED.items():
    drawn = run.drawn(name, "stats")
    hist = drawn[0][0] if drawn else None
    wrong = [] if hist else ["not drawn"]
    for axis in "XYZ"[: filled[source].GetDimension()] if hist else "":
        getattr(hist, f"Get{axis}axis")().SetRange(0, 0)  # the statistics stored with it, not those of the bins of the range a 3d view is drawn with
    for i, axis in enumerate("xyz"[: filled[source].GetDimension()] if hist else ""):
        expected = moments(axis, FACTORS[axis] if axis in axes else 1.0)
        got = (hist.GetMean(i + 1), hist.GetStdDev(i + 1))
        if not close(got[0], expected[0], 1e-9) or not close(got[1], expected[1], 1e-9):
            wrong.append(f"{axis}: mean {got[0]:.9g}, standard deviation {got[1]:.9g}, expected {expected[0]:.9g} and {expected[1]:.9g}")
    if hist and filled[source].GetDimension() == 1:
        label = legend_label(name)
        expected = moments("x", FACTORS["x"] if "x" in axes else 1.0)
        if label != f"{expected[0]:.12g} {expected[1]:.12g}":
            wrong.append(f"<mean> <stddev> written as {label}, expected {expected[0]:.12g} {expected[1]:.12g}")
    check(f"mean and standard deviation of {source} with the axes '{axes}' scaled: those of the values filled, times the factors", not wrong, "; ".join(wrong[:2]))


for name, (source, _, factor) in FACTOR.items():
    # the integral of the bins drawn: the weights of the values inside the axes, times the factor (a profile: its means)
    inside = np.all([VALUES[axis] < 10.0 for axis in "xyz"[: filled[source].GetDimension()]], axis=0)
    integral = factor * (sum(filled[source].GetBinContent(i) for i in range(1, 9)) if source == "prof" else WEIGHTS[inside].sum())
    label = legend_label(name).split()
    ok = len(label) == 2 and label[0] == f"{factor:.12g}" and close(float(label[1]), integral, 1e-9)
    check(f"<scale> of {source} in {name}: the factor its values are drawn times", ok, f"<scale> <integral> written as {' '.join(label)}, expected {factor:.12g} {integral:.12g}")


def median(edges, counts):
    """where half of the counts lie below, each spread evenly over its bin"""
    below = 0.0
    for low, high, count in zip(edges[:-1], edges[1:], counts):
        if count > 0.0 and below + count >= 0.5 * sum(counts):
            return low + (high - low) * (0.5 * sum(counts) - below) / count
        below += count
    return 0.0


EDGES = [0.0, 0.5, 2.0, 4.0, 7.0, 10.0]
COUNTS = [WEIGHTS[(VALUES["x"] >= low) & (VALUES["x"] < high)].sum() for low, high in zip(EDGES[:-1], EDGES[1:])]
for name in MEDIAN:
    expected = median(EDGES[1:5], COUNTS[1:4]) if name == "median_range" else median(EDGES, COUNTS)
    label = legend_label(name)
    check(f"<median> in {name}: that of the counts", bool(label) and close(float(label), expected, 1e-9), f"written as {label}, expected {expected:.12g}")

finish()

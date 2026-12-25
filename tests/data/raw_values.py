"""What is drawn is what a computation by hand gives from the raw numbers of the input (the counts, the values filled), not from the
objects ROOT makes of the input:
- a stored efficiency (TEfficiency) has the interval of the statistic option and confidence level stored with it: Clopper-Pearson,
  normal, Wilson, Agresti-Coull, Feldman-Cousins, mid-p, and the Bayesian ones with Jeffreys' and the uniform prior (the mean of the
  posterior with its central interval), each computed from the passed and total counts of a bin.
Covers: the frequentist options of an efficiency read from a file.
"""

from srptest import ROOT, Project, S, check, close, finish

p = Project("raw_values", bases=("1d",))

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
p.source("eff", efficiencies)
for name in efficiencies:
    plot = S.Plot(name, "eff", "1d")
    plot[1].AddData(name, "eff")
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

finish()

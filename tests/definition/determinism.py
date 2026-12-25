"""The same definition gives the same plots: nothing depends on the order of hashing, on the run or on the other plots of a run.

The plots: every data kind in the variants normal and negative in its base plot, each with an rgb colour, a legend and a text placed
automatically, half of them with a gradient of default colours; a ratio, a request of a tree read with weights and a filter, a 1d grid of
four pads sharing their axes. References:
- the definition program run in two processes of their own (other seeds of Python's hashing) saves the same file, byte for byte, as the
  test process does;
- a plot run twice draws every plot the same: the same primitives in the same order, with the same values, positions, sizes, styles,
  colours (as rgb and alpha) and pad ranges, the same palette;
- a plot drawn among only half of the plots (every other one) is drawn as among all of them;
- the plots drawn after the calling program changed gStyle and forced it (gROOT->ForceStyle) are drawn as before, and the program keeps
  its style and its palette.
Covers: the same file from processes with other hash seeds, a plot drawn among half of the plots, a style changed by the program.
"""

import os
import re

import numpy as np

from srptest import DATA_KINDS, FORMULAS, ROOT, Project, S, WORK, axis_range, base_of, check, fingerprint, fingerprint_diff, finish, formula, given_points, has_variant, python, source_of, write_tree

p = Project("determinism", bases=())
p.inputs(("normal", "negative"))
rows = 200
write_tree(p.path("trees.root"), {"x": np.linspace(0.5, 9.5, rows), "y": np.linspace(0.0, 4.0, rows), "w": np.linspace(1.0, 2.0, rows)})
inputs = {"inputs": p.path("inputs.root"), "inputs_negative": p.path("inputs_negative.root"), "trees": p.path("trees.root")}

# the definition as a program of its own (SciRooPlot only)
lines = [f"pm.AddBasePlot(PlotManager.MakeBasePlot({base!r}))" for base in ("1d", "2d", "1d_ratio", "1d_2x2")]
names = []
for kind in DATA_KINDS:
    for variant in ("normal", "negative"):
        if not has_variant(kind, variant):
            continue
        name = f"p{len(names):03d}"
        names.append(name)
        source = source_of(variant)
        if "given" in DATA_KINDS[kind][2]:
            add = f"AddPoints(*{given_points(variant)!r}, 'data')"
        elif kind in FORMULAS or kind == "function2d":
            add = f"AddFunction({formula(kind, variant)!r}, 'f').SetRangeX(*{axis_range(variant)!r})" + (f".SetRangeY(*{axis_range(variant)!r})" if kind == "function2d" else "")
        else:
            add = f"AddData({kind!r}, {source!r}, 'data')" + (f".Project({[0] if DATA_KINDS[kind][0] == 1 else [0, 1]!r})" if "projected" in DATA_KINDS[kind][2] else "")
        lines += [
            f"p = Plot({name!r}, 'g', {base_of(kind)!r})",
            f"p[1].{add}.SetColor((0.2, 0.45, 0.7))",
            f"p[1].AddData('hist', {source!r}, 'second')" if DATA_KINDS[kind][0] == 1 else "",
            "p[1].AddLegend()",
            "p[1].AddText('<name> <entries>')",
            "p[0].SetDefaultColors([((0.9, 0.1, 0.1), 0.), ((0.1, 0.1, 0.9), 1.)])" if len(names) % 2 else "",
            "pm.AddPlot(p)",
        ]
extras = {
    "ratio": "p = Plot('{name}', 'g', '1d_ratio')\np[1].AddData('hist', 'inputs')\np[1].AddData('hist_var', 'inputs')\np[2].AddRatio('hist', 'inputs', 'hist_var', 'inputs')\np[1].AddLegend()\npm.AddPlot(p)",
    "request": "p = Plot('{name}', 'g', '1d')\np[1].AddData('t', 'trees').Project1D(('x', 20, (0., 10.)), 'w').Filter('y > 1')\np[1].AddData('t', 'trees').Profile1D(('x', 10), 'y')\npm.AddPlot(p)",
    "grid": "p = Plot('{name}', 'g', '1d_2x2')\n" + "".join(f"p[{i}].AddData('{kind}', 'inputs')\n" for i, kind in enumerate(("hist", "graph_errors", "profile", "tf1"), 1)) + "pm.AddPlot(p)",
}
for what, code in extras.items():
    name = f"p{len(names):03d}"
    names.append(name)
    lines.append(code.format(name=name))
definition = "\n".join(line for line in lines if line)
sources = "".join(f"pm.AddDataSource({source!r}, {path!r})\n" for source, path in inputs.items())

namespace = dict(vars(S), pm=p.pm)
exec(sources + definition, namespace)  # noqa: S102  the plots of the test
own = os.path.join(WORK, "own.info")
p.pm.SavePlots(file=own)
with open(own, "rb") as f:
    reference = f.read()
for seed in ("1", "2"):
    out = os.path.join(WORK, f"seed{seed}.info")
    program = f"from SciRooPlot import *\npm = PlotManager('determinism_{seed}')\n{sources}{definition}\npm.SavePlots(file={out!r})\n"
    result = python(program, env={"PYTHONHASHSEED": seed})
    saved = open(out, "rb").read() if os.path.exists(out) else b""
    check(f"the definition run in a process of its own (hash seed {seed}) saves the same file", result.rc == 0 and saved == reference, result.tail() if result.rc else "the files differ")


first = p.plot("g")
check("the plots are made without errors", not first.errors(), " | ".join(first.errors()[:3]))
reference = {name: fingerprint(first, name, "g") for name in names}
check("every plot is made", all(reference.values()), str([n for n, f in reference.items() if not f]))
again = p.plot("g")
for name in names:
    diff = fingerprint_diff(reference[name], fingerprint(again, name, "g"))
    check(f"plot {name} is drawn the same by a second run", not diff, diff)
for half, pattern in (("odd", r"p\d\d[13579]"), ("even", r"p\d\d[02468]")):
    run = p.plot("g", pattern)
    for name in names:
        if re.fullmatch(pattern, name):
            diff = fingerprint_diff(reference[name], fingerprint(run, name, "g"))
            check(f"plot {name} drawn among the {half} plots only is drawn as among all", not diff, diff)

style = ROOT.gStyle
style.SetLabelColor(ROOT.kRed, "xyz")
style.SetTickLength(0.1, "xyz")
style.SetNdivisions(3, "xyz")
style.SetPadLeftMargin(0.4)
style.SetOptLogy(1)
style.SetEndErrorSize(12)
style.SetLineStyleString(2, "100 100")
style.SetPalette(ROOT.kSunset)
palette = list(ROOT.TColor.GetPalette())
ROOT.gROOT.ForceStyle()
canvas = ROOT.TCanvas("of_the_program", "")  # the current pad of the program
styled = p.plot("g")
check("the plots are made without errors in a program with its own style", not styled.errors(), " | ".join(styled.errors()[:3]))
kept = (ROOT.gStyle.GetName(), style.GetLabelColor("x"), style.GetOptLogy(), style.GetEndErrorSize(), str(style.GetLineStyleString(2)), ROOT.gROOT.GetForceStyle())
check("the program keeps its style", kept == ("Modern", ROOT.kRed, 1, 12, " 100 100", True), str(kept))
check("the program keeps its palette", list(ROOT.TColor.GetPalette()) == palette)
check("the program keeps its current pad", bool(ROOT.gPad) and ROOT.gPad.GetName() == "of_the_program")
ROOT.gROOT.ForceStyle(False)  # it would also change the plots read back
for name in names:
    diff = fingerprint_diff(reference[name], fingerprint(styled, name, "g"))
    check(f"plot {name} is drawn the same in a program with its own style", not diff, diff)
finish()

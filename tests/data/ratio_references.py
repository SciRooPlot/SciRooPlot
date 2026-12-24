"""A ratio of data drawn in the plot, given by their numbers (AddRatio({1, 2}, {1, 1}): data 2 over data 1 of pad 1).

The reference is the same plot with the ratio written out, by names and with every setting of the data repeated by hand: both pictures are
equal pixel by pixel. The ratio takes what the data have when the plot is made (inputs, selections, modifiers, ranges, and the look of the
numerator, also the colours and styles it takes from the default lists of its pad), what is set on the ratio goes on top and leaves the data
as they are, and each side can be given by names instead. A reference to data the plot does not have, or to a ratio, is an error naming it,
and only its plot is not made. The definition saved holds the numbers, so that copies of the plot refer to their own data.
Data given as object instead is copied as it is at that moment, also when it is drawn.
Covers: modifiers changed after the ratio is added, modifiers and selections on one side of the ratio on top of those of the data, default
colours, markers and gradients, a base plot with data of its own, a plot copied and changed, rows selected on the ratio.
"""

import os

import numpy as np
from srptest import Project, ROOT, S, WORK, bitmap, captured, check, finish, info_plots

p = Project("ratiorefs", bases=("1d", "1d_ratio"))
hists = []
for i, scale in enumerate((1.0, 0.7, 0.4)):
    hist = ROOT.TH1D(f"h{i}", ";x;y", 24, 0.0, 12.0)
    for b in range(1, 25):
        hist.SetBinContent(b, scale * (100.0 + 10.0 * ((3 * b + i * b) % 7)))
        hist.SetBinError(b, 5.0 + i)
    hists.append(hist)
map2d = ROOT.TH2D("map", ";x;y", 12, 0.0, 12.0, 6, 0.0, 6.0)
for x in range(1, 13):
    for y in range(1, 7):
        map2d.SetBinContent(x, y, 10.0 + x + 3 * y)
tree = ROOT.TTree("t", "t")
value, weight = np.zeros(1), np.zeros(1)
tree.Branch("x", value, "x/D")
tree.Branch("w", weight, "w/D")
for i in range(2000):
    value[0], weight[0] = (i * 7919 % 1200) / 100.0, i % 5
    tree.Fill()
p.source("s", {obj.GetName(): obj for obj in (*hists, map2d, tree)})
p.source("other", {hist.GetName(): hist for hist in hists})

THREE = 'p[1].AddData("h0", "s", "a"){0}\np[1].AddData("h1", "s", "b"){1}\np[1].AddData("h2", "s", "c"){2}\n'
ROWS = '.Project1D(("x", 12, (0.0, 12.0)))'
END = 'p[1].AddLegend()\np[2].AddLegend()\np[2]["Y"].SetRange(0.0, 3.0)\n'
BLACK, BLUE, RED = "kBlack", "kP10Blue", "kP10Red"  # the first default colours
CASES = {
    "plain": (THREE + "p[2].AddRatio((1, 2), (1, 1))\n", THREE + f'p[2].AddRatio(("h1", "s"), ("h0", "s"), "b").SetColor({BLUE})\n'),
    "loop": (
        THREE + "for i in (2, 3):\n    p[2].AddRatio((1, i), (1, 1))\n",
        THREE + f'p[2].AddRatio(("h1", "s"), ("h0", "s"), "b").SetColor({BLUE})\np[2].AddRatio(("h2", "s"), ("h0", "s"), "c").SetColor({RED})\n',
    ),
    "label": (THREE + 'p[2].AddRatio((1, 2), (1, 1), "own")\n', THREE + f'p[2].AddRatio(("h1", "s"), ("h0", "s"), "own").SetColor({BLUE})\n'),
    "modifiers": (
        THREE.format(".RebinX(2).Normalize()", ".RebinX(2).Normalize().SetColor(kGreen + 2).SetRangeX(2.0, 9.0)", "") + "p[2].AddRatio((1, 2), (1, 1))\n",
        THREE.format(".RebinX(2).Normalize()", ".RebinX(2).Normalize().SetColor(kGreen + 2).SetRangeX(2.0, 9.0)", "") + 'p[2].AddRatio(("h1", "s"), ("h0", "s"), "b").Both().RebinX(2).Normalize().Result().SetColor(kGreen + 2).SetRangeX(2.0, 9.0)\n',
    ),
    "changed_later": (
        THREE + "p[2].AddRatio((1, 2), (1, 1))\np[1](1).RebinX(4)\np[1](2).RebinX(4).SetColor(kGreen + 2)\n",
        THREE.format(".RebinX(4)", ".RebinX(4).SetColor(kGreen + 2)", "") + 'p[2].AddRatio(("h1", "s"), ("h0", "s"), "b").Both().RebinX(4).Result().SetColor(kGreen + 2)\n',
    ),
    "own_settings": (
        THREE.format(".RebinX(2)", ".RebinX(2).Scale(3.0)", "") + "p[2].AddRatio((1, 2), (1, 1)).SetColor(kOrange).SetCorrelated().Both().RebinX([0.0, 4.0, 12.0]).Numer().Scale(2.0).Result().Scale(0.5)\n",
        THREE.format(".RebinX(2)", ".RebinX(2).Scale(3.0)", "") + 'p[2].AddRatio(("h1", "s"), ("h0", "s"), "b").SetColor(kOrange).SetCorrelated().Both().RebinX([0.0, 4.0, 12.0]).Numer().Scale(2.0).Result().Scale(0.5)\n',
    ),
    "shifted": (THREE.format("", ".SetShiftX(0.2)", "") + "p[2].AddRatio((1, 2), (1, 1))\n", THREE.format("", ".SetShiftX(0.2)", "") + f'p[2].AddRatio(("h1", "s"), ("h0", "s"), "b").SetColor({BLUE}).SetShiftX(0.2)\n'),
    "shifted_back": (THREE.format("", ".SetShiftX(0.2)", "") + "p[2].AddRatio((1, 2), (1, 1)).SetShiftX(-0.1)\n", THREE.format("", ".SetShiftX(0.2)", "") + f'p[2].AddRatio(("h1", "s"), ("h0", "s"), "b").SetColor({BLUE}).SetShiftX(-0.1)\n'),
    "named_denominator": (THREE.format("", ".RebinX(2)", "") + 'p[2].AddRatio((1, 2), Data("h0", "other").RebinX(2))\n', THREE.format("", ".RebinX(2)", "") + f'p[2].AddRatio(("h1", "s"), ("h0", "other"), "b").SetColor({BLUE}).Both().RebinX(2)\n'),
    "denominator_without_source": (THREE + 'p[2].AddRatio((1, 2), ["h0"])\n', THREE + f'p[2].AddRatio(("h1", "s"), ("h0", "s"), "b").SetColor({BLUE})\n'),
    "named_numerator": (
        THREE.format(".RebinX(2)", "", "") + 'p[2].AddRatio(Data("h1", "other", "n").RebinX(2), (1, 1))\n',
        THREE.format(".RebinX(2)", "", "") + 'p[2].AddRatio(("h1", "other"), ("h0", "s"), "n").Both().RebinX(2)\n',
    ),
    "default_after_reference": (  # the ratio of drawn data uses up no entry of the lists of its own pad
        THREE + 'p[2].AddRatio((1, 3), (1, 1))\np[2].AddRatio(("h1", "s"), ("h0", "s"))\n',
        THREE + f'p[2].AddRatio(("h2", "s"), ("h0", "s"), "c").SetColor({RED})\np[2].AddRatio(("h1", "s"), ("h0", "s")).SetColor({BLACK})\n',
    ),
    "default_lists": (
        "p[1].SetDefaultMarkerStyles([20, 21, 25]).SetDefaultColors([kRed, kGreen + 2, kMagenta])\n" + THREE + "p[2].AddRatio((1, 3), (1, 1))\n",
        "p[1].SetDefaultMarkerStyles([20, 21, 25]).SetDefaultColors([kRed, kGreen + 2, kMagenta])\n" + THREE + 'p[2].AddRatio(("h2", "s"), ("h0", "s"), "c").SetColor(kMagenta).SetMarkerStyle(25)\n',
    ),
    "gradient": (
        "p[1].SetDefaultColors([(kRed, 0.0), (kBlue, 1.0)])\n" + THREE + "p[2].AddRatio((1, 3), (1, 1))\n",
        "p[1].SetDefaultColors([(kRed, 0.0), (kBlue, 1.0)])\n" + THREE + 'p[2].AddRatio(("h2", "s"), ("h0", "s"), "c").SetColor(kBlue)\n',
    ),
    "same_pad": ('p[1].AddData("h1", "s", "b").Scale(0.01)\np[1].AddData("h0", "s", "a").Scale(0.01)\np[1].AddRatio((1, 1), (1, 2), "ratio").SetColor(kRed)\np[2].AddRatio((1, 2), (1, 1))\n',)
    + (f'p[1].AddData("h1", "s", "b").Scale(0.01)\np[1].AddData("h0", "s", "a").Scale(0.01)\np[1].AddRatio(("h1", "s"), ("h0", "s"), "ratio").SetColor(kRed).Both().Scale(0.01)\np[2].AddRatio(("h0", "s"), ("h1", "s"), "a").SetColor({BLUE}).Both().Scale(0.01)\n',),
    "projections": (
        'p[1].AddData("map", "s", "a").ProjectX(0.0, 2.0)\np[1].AddData("map", "s", "b").ProjectX(2.0, 5.0)\np[2].AddRatio((1, 2), (1, 1))\np[2].AddRatio((1, 2), (1, 1)).Denom().ProjectX(4.0, 6.0).SetColor(kRed)\n',
        'p[1].AddData("map", "s", "a").ProjectX(0.0, 2.0)\np[1].AddData("map", "s", "b").ProjectX(2.0, 5.0)\n' + "".join(f'p[2].AddRatio(("map", "s"), ("map", "s"), "b").Numer().ProjectX(2.0, 5.0).Denom().ProjectX({a}).SetColor({c})\n' for a, c in (("0.0, 2.0", BLUE), ("4.0, 6.0", "kRed"))),
    ),
    "rows": (
        f'p[1].AddData("t", "s", "a"){ROWS}\np[1].AddData("t", "s", "b"){ROWS}.Filter("w > 1")\np[2].AddRatio((1, 2), (1, 1)).Both().Filter("w < 4")\n',
        f'p[1].AddData("t", "s", "a"){ROWS}\np[1].AddData("t", "s", "b"){ROWS}.Filter("w > 1")\np[2].AddRatio(("t", "s"), ("t", "s"), "b").SetColor({BLUE}).Numer(){ROWS}.Filter("w > 1").Filter("w < 4").Denom(){ROWS}.Filter("w < 4")\n',
    ),
}
CASES = {name: tuple(code.format("", "", "") if "{0}" in code else code for code in codes) for name, codes in CASES.items()}

namespace = dict(vars(S), pm=p.pm)


def define(name, code, base="1d_ratio"):
    result, printed = captured(lambda: exec(f'p = Plot("{name}", "g", "{base}")\n{code}{END}pm.AddPlot(p)', namespace))  # noqa: S102  the cases
    check(f"{name}: defined without a message", not isinstance(result, Exception) and not printed.strip(), f"{result!r} {printed}"[:400])


for name, (by_number, written_out) in CASES.items():
    define(name, by_number)
    define(f"{name}_ref", written_out)

# what the ratio sets does not change the data drawn: the upper pad is that of the plot without the ratio's settings (own_settings above),
# and a copy of a plot refers to its own data
exec('q = Plot("copied", "g", "1d_ratio")\n' + CASES["plain"][0].replace("p[", "q["), namespace)  # noqa: S102
exec('p = Plot(q, "copy", "g")\np[1](2).RebinX(2)\np[1](1).RebinX(2)\n' + END + "pm.AddPlot(p)", namespace)  # noqa: S102
define("copy_ref", THREE.format(".RebinX(2)", ".RebinX(2)", "") + f'p[2].AddRatio(("h1", "s"), ("h0", "s"), "b").SetColor({BLUE}).Both().RebinX(2)\n')
CASES["copy"] = None
# plots added to each other: the numbers of the added plot refer to its own data
exec('p = Plot("added", "g", "1d_ratio")\np[1].AddData("h2", "s", "c")\n' + 'q = Plot("added", "g", "1d_ratio")\nq[1].AddData("h0", "s", "a")\nq[1].AddData("h1", "s", "b")\nq[2].AddRatio((1, 2), (1, 1))\np += q\n' + END + "pm.AddPlot(p)", namespace)  # noqa: S102
define("added_ref", 'p[1].AddData("h2", "s", "c")\np[1].AddData("h0", "s", "a")\np[1].AddData("h1", "s", "b")\n' + f'p[2].AddRatio(("h1", "s"), ("h0", "s"), "b").SetColor({RED})\n')
CASES["added"] = None

# data defined once in a variable and used twice, and data drawn given as object: copied as they are when the ratio is added
VARIABLES = f'a = Data("h0", "s", "a").RebinX(2).SetColor({RED})\nb = Data("h1", "s", "b").RebinX(2).SetColor({BLUE})\n'
define("variables", VARIABLES + "p[1].AddData(a)\np[1].AddData(b)\np[2].AddRatio(b, a)\n")
define("variables_ref", VARIABLES + "p[1].AddData(a)\np[1].AddData(b)\np[2].AddRatio((1, 2), (1, 1))\n")
CASES["variables"] = None
define("objects", VARIABLES + "p[1].AddData(a)\np[1].AddData(b)\np[2].AddRatio(p[1](2), p[1](1))\np[1](1).RebinX(3)\n")
define("objects_ref", VARIABLES + "p[1].AddData(a)\np[1].AddData(b)\np[1](1).RebinX(3)\np[2].AddRatio(b, a)\n")
CASES["objects"] = None

BROKEN = {
    "no_data": ("p[2].AddRatio((1, 7), (1, 1))\n", "Ratio 1 of pad 2 refers to data 7 of pad 1, which the plot does not have."),
    "no_pad": ("p[2].AddRatio((1, 2), (5, 1))\n", "Ratio 1 of pad 2 refers to data 1 of pad 5, which the plot does not have."),
    "to_ratio": ('p[2].AddRatio(("h1", "s"), ("h0", "s"))\np[2].AddRatio((2, 1), (1, 1))\n', "Ratio 2 of pad 2 refers to data 1 of pad 2, which is a ratio itself."),
}
for name, (code, _) in BROKEN.items():
    define(name, THREE.format("", "", "") + code)
for reference in ((0, 1), (1, 0), (300, 1)):
    result, _ = captured(lambda reference=reference: S.Plot("bad", "g")[1].AddRatio(reference, (1, 1)))
    check(f"a reference to {reference} is refused", isinstance(result, Exception) and "numbered from 1" in str(result), repr(result))

run = p.plot(mode="png")
for name in CASES:
    pictures = [os.path.join(p.path("out"), "g", f"{which}.png") for which in (name, f"{name}_ref")]
    made = all(os.path.exists(picture) for picture in pictures)
    check(f"{name}: as the ratio written out", made and np.array_equal(*(np.asarray(bitmap(picture)) for picture in pictures)), "different pictures" if made else f"not made: {run.proc.stderr[-600:]}")
for name, (_, message) in BROKEN.items():
    check(f"{name}: an error names the reference", bool(run.errors(message)), str(run.errors())[:600])
    check(f"{name}: the plot is not made", not os.path.exists(os.path.join(p.path("out"), "g", f"{name}.png")))

# saved and loaded again, the definition is the same and holds the numbers
first, second = os.path.join(WORK, "first.info"), os.path.join(WORK, "second.info")
p.pm.SavePlots(file=first)
again = S.PlotManager("ratiorefs_again")
again.LoadPlots(file=first)
again.SavePlots(file=second)
check("loaded and saved again: the same definitions", info_plots(first) == info_plots(second))
finish()

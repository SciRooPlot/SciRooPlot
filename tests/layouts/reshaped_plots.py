"""A plot whose own width or height changes the proportions of its base plot is warned about once, since the margins, tick lengths
and text sizes of the base plot are made for its proportions. For a shipped base plot the warning names the shipped form to take
instead: of the tall, plain and wide form of the same grid the next one on the side of the plot's proportions (measured here from the
pictures of the three forms), and only a BasePlotShape where the base plot is the last form on that side. A base plot of another name
gets the warning without a name to take. Not warned: a plot keeping the width / height ratio of its base plot (larger or smaller, or
within 2% of it), a plot without dimensions of its own, a plot without base plot.
Covers: every form of several grids of 1d and 2d base plots, made wider and narrower; several modes in one run.
"""

import re

from srptest import ROOT, Project, S, bitmap, check, finish

FORMS = ["_tall", "", "_wide"]
GRIDS = [("1d", ""), ("1d", "_ratio"), ("1d", "_2x1_ratio_gap"), ("1d", "_1x3"), ("2d", ""), ("2d", "_2x2")]
BASES = [typ + form + grid for typ, grid in GRIDS for form in FORMS]


def project(name):
    p = Project(name, bases=BASES)
    hist = ROOT.TH1D("h", "", 10, 0.0, 10.0)
    hist.Fill(5.0)
    map2d = ROOT.TH2D("m", "", 10, 0.0, 10.0, 10, 0.0, 10.0)
    map2d.Fill(5.0, 5.0)
    p.source("s", {"h": hist, "m": map2d})
    return p


def add(p, name, base, width=None, height=None):
    plot = S.Plot(name, "g", base) if base else S.Plot(name, "g")
    if width:
        plot.SetWidth(width)
    if height:
        plot.SetHeight(height)
    plot[0]["X"].SetRange(0.0, 10.0)  # an empty frame in the panels without data
    plot[0]["Y"].SetRange(0.0, 10.0)
    plot[1].AddData("m" if base and base.startswith("2d") else "h", "s")
    p.pm.AddPlot(plot)


# the size of every base plot, from its picture
shapes = project("shapes")
for base in BASES:
    add(shapes, base, base)
sized = shapes.plot(mode="png")
check("the base plots are plotted without warnings", not sized.lines("WARN") and not sized.errors(), " | ".join(sized.lines("WARN")[:3]))
SIZE = {}
for base in BASES:
    picture = bitmap(shapes.path("out", "g", f"{base}.png"))
    if picture is None:
        check(f"{base}: plotted", False)
        finish()
    SIZE[base] = (picture.shape[1], picture.shape[0])

p = project("reshaped")
expected = {}  # plot: (base, the shipped base plot named in its warning or None, warned at all)
for typ, grid in GRIDS:
    ratios = {form: SIZE[typ + form + grid][0] / SIZE[typ + form + grid][1] for form in FORMS}
    for form in FORMS:
        base = typ + form + grid
        width, height = SIZE[base]
        for side, factor in (("wider", 1.3), ("narrower", 0.75)):
            ratio = ratios[form] * factor
            onSide = [other for other in FORMS if other != form and (ratios[other] > ratios[form]) == (factor > 1.0)]
            nearest = min(onSide, key=lambda other: abs(ratios[other] - ratios[form]), default=None)
            name = f"{base}_{side}"
            add(p, name, base, width=round(width * factor))
            expected[name] = (base, typ + nearest + grid if nearest is not None else None, True)
        if form == "":
            add(p, f"{base}_higher", base, height=round(height * 1.4))  # the height alone
            expected[f"{base}_higher"] = (base, typ + "_tall" + grid, True)
            add(p, f"{base}_larger", base, width=2 * width, height=2 * height)
            expected[f"{base}_larger"] = (base, None, False)
            add(p, f"{base}_close", base, width=round(width * 1.015))
            expected[f"{base}_close"] = (base, None, False)
            add(p, f"{base}_plain", base)
            expected[f"{base}_plain"] = (base, None, False)
own = S.PlotManager.MakeBasePlot("1d")
own.SetName("own_look")
p.pm.AddBasePlot(own)
add(p, "own_wider", "own_look", width=1200)
expected["own_wider"] = ("own_look", None, True)
add(p, "no_base", None, width=1200, height=500)
expected["no_base"] = (None, None, False)

run = p.plot(mode="png,pdf")
check("the plots are made without errors", not run.errors(), " | ".join(run.errors()[:3]))
for name, (base, shipped, warned) in expected.items():
    lines = run.warnings(f"Plot {name} from group g: Its dimensions")
    if not warned:
        check(f"{name}: no warning about its proportions", not lines, " | ".join(lines))
        continue
    check(f"{name}: one warning about the proportions of {base}, in a run of two modes", len(lines) == 1 and f"base plot {base} (" in lines[0], " | ".join(lines))
    named = re.findall(r'MakeBasePlot\("([^"]+)"\)', " ".join(lines))  # a name alone; the form with a BasePlotShape has more arguments
    check(f"{name}: the warning names {shipped or 'no shipped base plot'} to take instead", named == ([shipped] if shipped else []), " | ".join(lines))
    if base in BASES:
        check(f"{name}: the warning tells of a BasePlotShape", "BasePlotShape" in " ".join(lines), " | ".join(lines))
others = [line for line in run.lines("WARN") if "Its dimensions" not in line]
check("no other warnings", not others, " | ".join(others[:3]))

finish()

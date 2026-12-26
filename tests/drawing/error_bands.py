"""An error band covers the errors and what lies between them, for histograms and graphs with every kind of errors: with points whose errors
lie on straight lines in the frame, the band and the smoothed band paint the same as the band of a graph with many points on these
lines, also where the frame cuts the band in x or y and on a log scale. The smoothed band goes through the ends of the errors of the given
points; between them it follows a parabola the errors lie on.
Covers: the smoothed band flared out over its last interval, and it fell apart where the frame cuts it; a straight band cut by the frame between two
points was narrower than the errors.
"""

import numpy as np

from srptest import ROOT, Project, S, cases, check, close, describe, finish, in_chunks, own, pixels

EDGES = np.array([0.0, 1.0, 2.0, 4.0, 6.0, 7.0, 10.0])  # of bins with uneven widths, whose centres are the points
CENTRES = 0.5 * (EDGES[1:] + EDGES[:-1])
MANY = np.linspace(CENTRES[0], CENTRES[-1], 801)
KINDS = ("hist", "graph_errors", "graph_asymm", "graph_multi")


def line(x):
    """value and lower and upper error of two sets: the edges are straight lines"""
    return 1.0 + 0.8 * x, (0.5 + 0.1 * x, 0.5 + 0.1 * x), (0.2 + 0.1 * x, 0.6 + 0.0 * x)


def falling(x):
    """the same for lines on a log scale"""
    y = 1000.0 * np.exp(-0.6 * x)
    return y, (0.4 * y, 0.4 * y), (0.2 * y, 0.5 * y)


def parabola(x):
    y = 2.0 + 0.3 * (x - 4.0) ** 2
    return y, (0.5 + 0.02 * x**2, 0.5 + 0.02 * x**2), (0.3 + 0.0 * x, 0.1 + 0.03 * x**2)


def make(kind, name, x, shape):
    """an object of a kind with these points (graph_asymm: the errors of the second set, graph_multi: of both)"""
    y, (sym, _), (low, high) = shape(x)
    zero = np.zeros(len(x))
    if kind == "hist":
        obj = own(ROOT.TH1D(name, "", len(EDGES) - 1, EDGES))
        for i in range(len(x)):
            obj.SetBinContent(i + 1, y[i])
            obj.SetBinError(i + 1, sym[i])
        return obj
    if kind == "graph_errors":
        obj = own(ROOT.TGraphErrors(len(x), x, y, zero, sym))
    elif kind == "graph_asymm":
        obj = own(ROOT.TGraphAsymmErrors(len(x), x, y, zero, zero, low, high))
    else:
        obj = own(ROOT.TGraphMultiErrors(name, "", len(x), x, y, zero, zero, sym, sym))
        obj.AddYError(len(x), low, high)
    obj.SetName(name)
    return obj


# frames: shape of the data, x range, y range, log y
FRAMES = {
    "whole": (line, (0.0, 10.0), (-1.0, 12.0), False),
    "cut_x": (line, (2.3, 7.4), (-1.0, 12.0), False),
    "cut_y": (line, (0.0, 10.0), (2.6, 5.7), False),
    "cut_x_y": (line, (1.1, 8.0), (3.3, 6.2), False),
    "at_points": (line, (CENTRES[1], CENTRES[4]), (-1.0, 12.0), False),
    "log": (falling, (0.0, 10.0), (1.0, 3000.0), True),
    "log_cut": (falling, (1.0, 8.0), (20.0, 300.0), True),
}
todo = cases({"kind": list(KINDS), "alias": ["band", "band_smooth"], "frame": list(FRAMES)}, always=lambda c: True)
p = Project("error_bands", bases=("1d",))
objects = {}
for shape in (line, falling, parabola):
    for kind in KINDS:
        name = f"{kind}_{shape.__name__}"
        objects[name] = make(kind, name, CENTRES, shape)
    objects[f"both_{shape.__name__}"] = make("graph_errors", f"both_{shape.__name__}", MANY, shape)
    objects[f"second_{shape.__name__}"] = make("graph_asymm", f"second_{shape.__name__}", MANY, shape)
MANY_OF = {"hist": ("both",), "graph_errors": ("both",), "graph_asymm": ("second",), "graph_multi": ("both", "second")}  # with many points: one graph per set of errors
p.source("bands", objects)


def add(name, data, alias, frame):
    _, rangeX, rangeY, log = FRAMES[frame]
    plot = S.Plot(name, "bands", "1d")
    for one in data:
        plot[1].AddData(one, "bands").SetDrawOption(getattr(S, alias)).SetFill(1001, S.kAzure - 9)
    plot[1]["X"].SetRange(*rangeX)
    plot[1]["Y"].SetRange(*rangeY)
    if log:
        plot[1]["Y"].SetLog()
    p.pm.AddPlot(plot)


for i, case in enumerate(todo):
    shape = FRAMES[case["frame"]][0].__name__
    add(f"c{i}", [f"{case['kind']}_{shape}"], case["alias"], case["frame"])
    add(f"c{i}_many", [f"{many}_{shape}" for many in MANY_OF[case["kind"]]], "band", case["frame"])
for kind in KINDS:
    add(f"parabola_{kind}", [f"{kind}_parabola"], "band_smooth", "whole")
run = p.plot("bands")
check("no errors", not run.errors(), " | ".join(run.errors()[:5]))


def compare(i, case):
    what = describe(case)
    if not run.drawn(f"c{i}", "bands") or not run.drawn(f"c{i}_many", "bands"):
        return [(f"plots made: {what}", False, " | ".join(run.errors()[:2]))]
    found, _ = pixels(run.canvas(f"c{i}", "bands"), lambda o: True)
    want, _ = pixels(run.canvas(f"c{i}_many", "bands"), lambda o: True)
    differ = found != want
    # along the slanted edges of the band single pixels may differ, but no patch of 4 x 4
    patches = differ.copy()
    for _ in range(3):
        patches = patches[1:, 1:] & patches[:-1, 1:] & patches[1:, :-1] & patches[:-1, :-1]
    return [(f"the band of points on straight lines is that of many points on them: {what}", not patches.any(), f"{int(differ.sum())} pixels differ, first patch at (row, column) {np.argwhere(patches)[:1].tolist()}")]


in_chunks(todo, compare)


def bands_of(graph):
    """the edges of the bands of a graph: x and lower and upper end of every set of errors at each point"""
    n = graph.GetN()
    x, y = np.array([graph.GetPointX(i) for i in range(n)]), np.array([graph.GetPointY(i) for i in range(n)])
    sets = range(graph.GetNYErrors()) if graph.InheritsFrom("TGraphMultiErrors") else [None]

    def errors(side, number):
        return np.array([getattr(graph, f"GetErrorY{side}")(*((i,) if number is None else (i, number))) for i in range(n)])

    return x, [(y - errors("low", number), y + errors("high", number)) for number in sets]


for kind in KINDS:
    drawn = run.drawn(f"parabola_{kind}", "bands")
    if not drawn:
        check(f"plot made: smoothed band of a parabola, {kind}", False, " | ".join(run.errors()[:2]))
        continue
    x, edges = bands_of(drawn[0][0])
    y, both, second = parabola(x)
    wanted = {"graph_asymm": [second], "graph_multi": [both, second]}.get(kind, [both])
    given = [int(np.argmin(abs(x - c))) for c in CENTRES]
    inner = (x >= CENTRES[1]) & (x <= CENTRES[-2])  # the outer intervals have a neighbour on one side only
    check(f"the smoothed band has points between the given ones: {kind}", len(x) > 5 * len(CENTRES) and np.allclose(x[given], CENTRES, rtol=1e-12), f"{len(x)} points")
    check(f"the smoothed band goes through the ends of the given errors: {kind}", len(edges) == len(wanted) and all(np.allclose(e[0][given], (y - w[0])[given]) and np.allclose(e[1][given], (y + w[1])[given]) for e, w in zip(edges, wanted)))
    worst = max(max(abs(e[0] - (y - w[0]))[inner].max(), abs(e[1] - (y + w[1]))[inner].max()) for e, w in zip(edges, wanted))
    check(f"the smoothed band follows the parabola its errors lie on: {kind}", close(1.0 + worst, 1.0, 1e-9), f"off by {worst:.3g}")

finish()

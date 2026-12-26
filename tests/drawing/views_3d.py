"""Data drawn in 3d (lego, surf, triangles and the points and lines of 2d graphs, 3d histograms and functions) is drawn into the 3d frame
the first data of its pad makes when it is drawn in 3d itself; data drawn flat (colours, contours, boxes, text) into a flat frame. Data
of the other kind is not drawn, with one warning, and the data after it keeps its number. In a 3d view no data covers the data drawn
before it with the background (ROOT paints the frame fill colour behind the box for 2d graphs drawn in 3d and the colour boxes of 3d
histograms). The edges ROOT draws around every box, bar, cell and triangle of a 3d view have width 1 unless the data sets one (or keeps
the width of its input); the faces of a 3d function are white unless it has a fill colour of its own. The points and lines of a 2d graph
in 3d paint only themselves, also when its z range goes below zero. Likewise a polar graph is drawn only on the polar grid of a first polar
graph, and 1d data of other kinds only in a cartesian frame (not in a 3d frame).
Histograms, functions and 2d graphs drawn as boxes or a surface lie in a 3d view where the axes of its frame say: with a range of the pad inside or beyond their own, and with
other axes than the first data of the pad. Every bin inside the frame has its content there, the frame around the data is empty; a 2d
function is drawn over the whole frame, with a warning if that goes beyond its range. Data of which nothing lies in the box gets a warning.
A 3d function read from a file has the surface of its formula up to the ends of its range, also if the file holds only its values.
Covers: 3d views over a flat map and flat maps in a 3d view drawn silently, polar graphs and cartesian data in one pad drawn silently, a 2d graph drawn as points or lines covering the data before
it, the colour boxes of a 3d histogram on walls in the palette maximum, wide black edges hiding the colours of small 3d boxes, black faces
of 3d functions, a plane of colour behind the coloured points and a mesh under the lines of a 2d graph reaching below zero, bins stretched over the box of a 3d view whose axes have
another range (drawn at wrong coordinates), an iso surface reaching out of the box, the axes of a 3d function without its range.
"""

import itertools
import re

from srptest import DATA_1D, DATA_2D, DATA_3D, DATA_KINDS, DATA_POLAR, ROOT, Project, S, add_data, bitmap, cases, check, close, data_name, data_objects, describe, drawn_type, finish, in_chunks, message_name, pixels, rgba

OPTIONS = {  # aliases of what the data is drawn as, flat and in 3d (None: the default of the kind)
    "hist2d": ("colz", "cont", "box", "text", "lego", "surf", "surf_col"),
    "graph2d": ("colz", "cont", "triangles", "points", "line", "lego", "surf"),
    "function2d": ("colz", "cont", "lego", "surf"),
    "hist3d": (None, "box", "iso"),
    "function3d": (None, "iso"),
}
FRAMES = {  # first data of the pad: (kind, alias, data drawn after the second one as (kind, alias))
    "flat": ("hist2d", "colz", ("hist2d", "cont")),
    "view2d": ("hist2d", "lego", ("hist2d", "surf")),
    "view3d": ("hist3d", None, ("hist3d", "box")),
}
VIEWS = (("hist2d", "lego"), ("hist2d", "surf_col"), ("tf2", "surf"), ("graph2d", "triangles"), ("graph2d", "points"), ("graph2d_errors", "points"), ("graph2d", "line"), ("hist3d", "box"), ("hist3d", None), ("hist3d", "iso"))


def in_3d(kind, alias):
    """whether data of a kind is drawn in 3d with an alias (a TH2Poly is drawn flat for lego and surf, with a warning)"""
    if DATA_KINDS[kind][0] == 3:
        return True
    if DATA_KINDS[kind][2] >= {"polygons"}:
        return False
    return alias is not None and (alias.startswith(("lego", "surf", "triangles")) or (drawn_type(kind) == "graph2d" and alias in ("points", "line")))


def add(pad, kind, alias):
    data = add_data(pad, kind)
    return data.SetDrawOption(getattr(S, alias)) if alias else data


p = Project("views_3d")
p.inputs()
styled = {}  # inputs with a line width and a fill colour of their own
for kind, obj in data_objects().items():
    if DATA_KINDS[kind][0] > 1 and obj.InheritsFrom("TAttLine"):
        styled[kind] = obj.Clone()
        styled[kind].SetLineWidth(4)
        styled[kind].SetFillColor(ROOT.kOrange)
p.source("styled", styled)

# data drawn after a first data that makes a flat or a 3d frame
frames = cases(
    {"frame": list(FRAMES), "kind": list(DATA_2D + DATA_3D), "alias": sorted({a or "" for o in OPTIONS.values() for a in o})},
    valid=lambda c: (c["alias"] or None) in OPTIONS[drawn_type(c["kind"])],
    always=lambda c: c["kind"] in ("hist2d", "graph2d", "hist3d"),
    named=[
        {"frame": "flat", "kind": "hist2d", "alias": "lego", "why": "a lego plot over a flat map"},
        {"frame": "flat", "kind": "hist3d", "alias": "", "why": "a 3d histogram over a flat map"},
        {"frame": "view2d", "kind": "hist2d", "alias": "colz", "why": "a flat map in a lego plot"},
        {"frame": "view2d", "kind": "hist2poly", "alias": "colz", "why": "a TH2Poly in a 3d frame"},
        {"frame": "flat", "kind": "graph2d", "alias": "triangles", "why": "triangles of a 2d graph over a flat map"},
        {"frame": "view2d", "kind": "graph2d", "alias": "triangles", "why": "triangles of a 2d graph on top of a lego plot"},
    ],
)
for i, case in enumerate(frames):
    first, firstAlias, after = FRAMES[case["frame"]]
    plot = S.Plot(f"f{i}", "frames", "2d")
    add(plot[1], first, firstAlias)
    add(plot[1], case["kind"], case["alias"] or None)
    add(plot[1], *after)
    p.pm.AddPlot(plot)
# 1d data after a first data drawn in 3d
flat1d = [{"frame": frame, "kind": kind} for frame in ("view2d", "view3d") for kind in ("hist", "graph", "function")]
for i, case in enumerate(flat1d):
    first, firstAlias, after = FRAMES[case["frame"]]
    plot = S.Plot(f"o{i}", "frames", "2d")
    add(plot[1], first, firstAlias)
    add(plot[1], case["kind"], None)
    add(plot[1], *after)
    p.pm.AddPlot(plot)

# 1d data drawn after a first polar graph or a first cartesian histogram, then data of the kind of the first
polars = cases(
    {"first": ["hist", DATA_POLAR[0]], "kind": list(DATA_1D + DATA_POLAR)},
    always=lambda c: c["kind"] in ("hist", "graph") + DATA_POLAR,
    named=[
        {"first": "hist", "kind": DATA_POLAR[0], "why": "a polar graph over a cartesian frame"},
        {"first": DATA_POLAR[0], "kind": "hist", "why": "a histogram on a polar grid"},
    ],
)
q = Project("views_3d_polar")  # a run of its own: 1d data of some kinds gives warnings of its own (efficiencies below a histogram's frame)
q.inputs()
for i, case in enumerate(polars):
    plot = S.Plot(f"p{i}", "polar", "1d")
    add(plot[1], case["first"], None)
    add(plot[1], case["kind"], None)
    add(plot[1], case["first"], None)
    q.pm.AddPlot(plot)
polarRun = q.plot("polar")

# a 3d view drawn after another one
pairs = cases({"first": list(range(len(VIEWS))), "second": list(range(len(VIEWS)))}, always=lambda c: VIEWS[c["second"]][1] in ("points", "line"))
for i, case in enumerate(pairs):
    plot = S.Plot(f"v{i}", "pairs", "2d")
    add(plot[1], *VIEWS[case["first"]])
    add(plot[1], *VIEWS[case["second"]])
    p.pm.AddPlot(plot)

# the edges of 3d views and the faces of 3d functions: the data alone, with a line width or fill colour of its own, keeping its input's
STYLES = ("none", "own", "input")
looks = cases(
    {"kind": list(DATA_2D + DATA_3D), "alias": sorted({a or "" for o in OPTIONS.values() for a in o}), "style": list(STYLES)},
    valid=lambda c: (c["alias"] or None) in OPTIONS[drawn_type(c["kind"])] and in_3d(c["kind"], c["alias"] or None) and not (c["style"] == "input" and c["kind"] not in styled),
    always=lambda c: c["kind"] in ("hist3d", "tf3"),
)
for i, case in enumerate(looks):
    plot = S.Plot(f"l{i}", "looks", "2d")
    source = "styled" if case["style"] == "input" else "inputs"
    data = plot[1].AddData(case["kind"], source) if "formula" not in DATA_KINDS[case["kind"]][2] else add_data(plot[1], case["kind"])
    if "projected" in DATA_KINDS[case["kind"]][2]:
        data.Project([0, 1])
    if case["alias"]:
        data.SetDrawOption(getattr(S, case["alias"]))
    if case["style"] == "own":
        data.SetLineWidth(3.0).SetFillColor(ROOT.kCyan)
    elif case["style"] == "input":
        data.SetKeepInputStyle()
    p.pm.AddPlot(plot)

# the points and lines of a 2d graph alone in its 3d view, also when its z range goes below zero: ROOT then paints the cells of the empty
# histogram they are drawn from as well, at their coordinates in the view (seen for x and y from 0 to 1)
below = {}
for name, cls in (("below", ROOT.TGraph2D), ("below_errors", ROOT.TGraph2DErrors), ("below_asymm", ROOT.TGraph2DAsymmErrors)):
    graph = cls(36)
    graph.SetName(name)
    for n in range(36):
        graph.SetPoint(n, n % 6, n // 6, (n % 6) * (n // 6) - 3.0)
        if cls == ROOT.TGraph2DErrors:
            graph.SetPointError(n, 0.1, 0.1, 1.0)
        elif cls == ROOT.TGraph2DAsymmErrors:
            graph.SetPointError(n, 0.1, 0.1, 0.1, 0.1, 0.5, 1.5)
    below[name] = graph
p.source("below", below)
lows = cases(
    {"graph": list(below), "alias": ["points", "points_col", "line"]},
    always=lambda c: True,
    named=[
        {"graph": "below_errors", "alias": "points_col", "why": "coloured points of a 2d graph reaching below zero"},
        {"graph": "below_asymm", "alias": "points_col", "why": "coloured points of a 2d graph with asymmetric errors reaching below zero"},
    ],
)
for i, case in enumerate(lows):
    plot = S.Plot(f"z{i}", "lows", "2d")
    plot[1].AddData(case["graph"], "below").SetDrawOption(getattr(S, case["alias"]))
    p.pm.AddPlot(plot)
# histograms and functions in a 3d view with a range of the pad, and drawn after data with other axes
BINNED = [(kind, alias) for kind in DATA_2D + DATA_3D if "polygons" not in DATA_KINDS[kind][2] for alias in {"hist2d": ("lego", "surf"), "hist3d": ("box", "iso"), "function2d": ("surf",), "graph2d": ("lego", "surf"), "function3d": ("iso",)}.get(drawn_type(kind), ())]
VIEW_RANGES = {"inside": (3.2, 7.1), "beyond": (-2.0, 14.0), "partly": (4.0, 14.0), "outside": (20.0, 30.0)}
placed = cases(
    {"data": BINNED, "axis": ["X", "Y", "Z"], "range": list(VIEW_RANGES)},
    valid=lambda c: (c["axis"] != "Z" or DATA_KINDS[c["data"][0]][0] == 3) and not (c["range"] == "outside" and drawn_type(c["data"][0]) == "function2d") and not (c["range"] != "inside" and "labels" in DATA_KINDS[c["data"][0]][2]),
    always=lambda c: c["data"][0] in ("hist2d", "profile2d", "hist3d", "profile3d", "tf2", "tf3", "graph2d"),
)
for name in ("", "_other"):  # without range, and after a histogram with other axes
    for kind, alias in BINNED:
        plot = S.Plot(f"ref_{kind}_{alias}{name}", "placed", "2d")
        if name:
            plot[1].AddData(f"other{DATA_KINDS[kind][0]}d", "others").SetDrawOption(getattr(S, alias))
        add(plot[1], kind, alias)
        p.pm.AddPlot(plot)
for i, case in enumerate(placed):
    plot = S.Plot(f"r{i}", "placed", "2d")
    add(plot[1], *case["data"])
    plot[1][case["axis"]].SetRange(*VIEW_RANGES[case["range"]])
    p.pm.AddPlot(plot)
others = {"other2d": ROOT.TH2D("other2d", "", 7, 3.3, 14.1, 5, -4.0, 6.5), "other3d": ROOT.TH3D("other3d", "", 7, 3.3, 14.1, 5, -4.0, 6.5, 4, 0.0, 8.3)}
others["other2d"].Fill(5.0, 5.0, 100.0)
others["other3d"].Fill(5.0, 5.0, 5.0, 100.0)
p.source("others", others)
run = p.plot()


def shown(hist):
    """the ranges a histogram shows of its axes, which ROOT stretches over the box of a 3d view"""
    axes = (hist.GetXaxis(), hist.GetYaxis(), hist.GetZaxis())[: hist.GetDimension()]
    return [(axis.GetBinLowEdge(axis.GetFirst()), axis.GetBinUpEdge(axis.GetLast())) for axis in axes]


def check_place(name, kind, alias, what):
    """whether data drawn in a 3d view shows its values at their coordinates in the frame"""
    drawn = run.drawn(name, "placed")
    frame = run.frame_hist(name, "placed")
    reference = run.drawn(f"ref_{kind}_{alias}", "placed")
    if not drawn or not frame or not reference:
        check(f"plot made: {what}", False, " | ".join(run.errors()[:2]))
        return
    obj, plain, box = drawn[-1][0], reference[0][0], shown(frame)
    if plain.InheritsFrom("TGraph2D"):  # the histogram ROOT paints it through
        plain = plain.GetHistogram()
    if obj.InheritsFrom("TGraph2D"):
        obj = obj.GetHistogram()
    if obj.InheritsFrom("TF1"):
        spans = [(obj.GetXmin(), obj.GetXmax()), (obj.GetYmin(), obj.GetYmax())]
        if obj.InheritsFrom("TF3"):
            spans.append((obj.GetZmin(), obj.GetZmax()))
            whole = [(axis.GetXmin(), axis.GetXmax()) for axis in (frame.GetXaxis(), frame.GetYaxis(), frame.GetZaxis())]
            if frame.GetEntries() == 0:  # its own frame, an empty histogram: ROOT writes the numbers of its whole axes
                check(f"the numbers at the axes of a 3d function are those of its range: {what}", all(close(a, b) for ends in zip(whole, box) for a, b in zip(*ends)), f"axes {whole}, box {box}")
        check(f"a function spans the box of a 3d view: {what}", all(close(a, b) for ends in zip(spans, box) for a, b in zip(*ends)), f"function over {spans}, box {box}")
        if obj.InheritsFrom("TF3"):
            return
        warned = any("is drawn beyond its range, over the whole frame" in line for line in run.messages(name, "placed"))
        own = [(plain.GetXmin(), plain.GetXmax()), (plain.GetYmin(), plain.GetYmax())]
        beyond = any(low < a - 1e-6 or high > b + 1e-6 for (low, high), (a, b) in zip(box, own))
        check(f"a warning for a function drawn beyond its range, and only then: {what}", warned == beyond, f"warned {warned}, box {box}, function {own}")
        return
    check(f"the bins shown span the box of a 3d view: {what}", all(close(a, b) for ends in zip(shown(obj), box) for a, b in zip(*ends)), f"bins {shown(obj)}, box {box}")
    if alias == "iso":  # paints all bins, whatever the range of the axes
        nBins = [axis.GetNbins() for axis in (obj.GetXaxis(), obj.GetYaxis(), obj.GetZaxis())]
        whole = [(axis.GetXmin(), axis.GetXmax()) for axis in (obj.GetXaxis(), obj.GetYaxis(), obj.GetZaxis())]
        check(f"no bins beyond the box of an iso surface: {what}", all(close(a, b) for ends in zip(whole, box) for a, b in zip(*ends)), f"{nBins} bins over {whole}, box {box}")
    wrong = []
    for point in itertools.product(*([low + (high - low) * (k + 0.5) / 12 for k in range(12)] for low, high in box)):
        inside = all(low < x < high for x, (low, high) in zip(point, shown(plain)))
        want = plain.GetBinContent(plain.FindFixBin(*point)) if inside else 0.0
        got = obj.GetBinContent(obj.FindFixBin(*point))
        if not close(got, want, 1e-6):
            wrong.append((point, got, want))
    check(f"every value at its coordinates in a 3d view: {what}", not wrong, f"{len(wrong)} points, the first (point, drawn, input): {wrong[:1]}")


UNSEEN = re.compile(r"nothing of it is visible|is zero nowhere in the ranges of the axes")
for i, case in enumerate(placed):
    check_place(f"r{i}", *case["data"], describe(case))
    said = [line for line in run.messages(f"r{i}", "placed") if UNSEEN.search(line)]
    unseen = case["range"] == "outside" and drawn_type(case["data"][0]) != "function3d"  # (x * y * z = 60 also there)
    check(f"data of which nothing is in the box of a 3d view is warned about, and only then: {describe(case)}", len(said) == int(unseen), " | ".join(said))
for kind, alias in BINNED:
    check_place(f"ref_{kind}_{alias}_other", kind, alias, f"{kind} as {alias} after data with other axes")

for i, case in enumerate(frames):
    what = describe(case)
    first, firstAlias, after = FRAMES[case["frame"]]
    alias = case["alias"] or None
    names = [obj.GetName().split(":", 2)[:2] for obj, _ in run.drawn(f"f{i}", "frames")]
    drawn = in_3d(case["kind"], alias) == in_3d(first, firstAlias)
    name = data_name(case["kind"])
    want = [["1", first], ["2", name], ["3", after[0]]] if drawn else [["1", first], ["3", after[0]]]
    check(f"drawn only into a frame of its kind, the next data keeping its number: {what}", names == want, f"drawn {names}, expected {want}")
    messages = [line for line in run.messages(f"f{i}", "frames") if "[ WARN" in line or "[WARN" in line]
    refused = [line for line in messages if line.rstrip(".").endswith("It is not drawn")]
    check(f"{0 if drawn else 1} warning that it is not drawn: {what}", len(refused) == (0 if drawn else 1) and all(f" {message_name(case['kind'])} " in line for line in refused), " | ".join(messages))

for i, case in enumerate(flat1d):
    first, firstAlias, after = FRAMES[case["frame"]]
    names = [obj.GetName().split(":", 2)[:2] for obj, _ in run.drawn(f"o{i}", "frames")]
    refused = [line for line in run.messages(f"o{i}", "frames") if line.rstrip(".").endswith("It is not drawn")]
    check(f"1d data in a 3d frame not drawn with one warning, the next data keeping its number: {case['kind']} after {first} ({case['frame']})", names == [["1", first], ["3", after[0]]] and len(refused) == 1, f"drawn {names}, {refused}")

for i, case in enumerate(polars):
    what = describe(case)
    numbers = [obj.GetName().split(":", 1)[0] for obj, _ in polarRun.drawn(f"p{i}", "polar") if not obj.InheritsFrom("TGraphPolargram")]
    drawn = (case["kind"] in DATA_POLAR) == (case["first"] in DATA_POLAR)
    want = ["1", "2", "3"] if drawn else ["1", "3"]
    check(f"drawn only into a polar grid or a cartesian frame as the first data, the next data keeping its number: {what}", numbers == want, f"drawn {numbers}, expected {want}")
    messages = [line for line in polarRun.messages(f"p{i}", "polar") if "[ WARN" in line or "[WARN" in line]
    refused = [line for line in messages if line.rstrip(".").endswith("It is not drawn")]
    check(f"{0 if drawn else 1} warning that it is not drawn: {what}", len(refused) == (0 if drawn else 1) and all(f" {message_name(case['kind'])} " in line for line in refused), " | ".join(messages))


def erased(i, case):
    """the share of the pixels of the first data that the second one turns back into the background (frame, axes and box)"""
    title = f"the second view keeps the first visible: {describe(dict(first=VIEWS[case['first']], second=VIEWS[case['second']]))}"
    canvas = run.canvas(f"v{i}", "pairs")
    if not canvas:
        return [(title, False, "plot not made")]
    background, _ = pixels(canvas, lambda obj: not re.match(r"\d+:", obj.GetName()))
    first, _ = pixels(run.canvas(f"v{i}", "pairs"), lambda obj: not obj.GetName().startswith("2:"))
    both, _ = pixels(run.canvas(f"v{i}", "pairs"), lambda obj: True)
    shown = first != background
    share = ((both == background) & shown).sum() / max(1, shown.sum())
    return [(title, share < 0.3, f"{share:.0%} of the first data covered by the background")]  # covered by the faces of the second: 0-20 %


in_chunks(pairs, erased)


def painted(i, case):
    """the share of the plot that a 2d graph drawn alone as points or lines in 3d paints (its points, error bars and lines: a few percent)"""
    title = f"paints only its points and lines: {describe(case)}"
    canvas = run.canvas(f"z{i}", "lows")
    if not canvas:
        return [(title, False, "plot not made")]
    background, _ = pixels(canvas, lambda obj: not re.match(r"\d+:", obj.GetName()))
    alone, _ = pixels(run.canvas(f"z{i}", "lows"), lambda obj: True)
    share = (alone != background).mean()
    return [(title, share < 0.08, f"{share:.1%} of the plot painted by the data")]


in_chunks(lows, painted)

for i, case in enumerate(looks):
    what = describe(case)
    drawn = run.drawn(f"l{i}", "looks")
    if not drawn:
        check(f"plot made: {what}", False, " | ".join(run.errors()[:2]))
        continue
    obj, opt = drawn[0]
    if case["kind"] in DATA_3D or any(word in opt for word in ("LEGO", "SURF", "TRI")):
        width = {"none": 1, "own": 3, "input": 4}[case["style"]]
        check(f"edges of width {width}: {what}", obj.GetLineWidth() == width, f"width {obj.GetLineWidth()}")
    if drawn_type(case["kind"]) == "function3d":
        fill = {"none": ROOT.kWhite, "own": ROOT.kCyan, "input": ROOT.kOrange}[case["style"]]
        check(f"faces in {rgba(fill)}: {what}", rgba(obj.GetFillColor()) == rgba(fill), f"faces {rgba(obj.GetFillColor())}")
    pad = run.pad(f"l{i}", "looks")
    if drawn_type(case["kind"]) == "hist3d" and "BOX2" in opt or (drawn_type(case["kind"]) == "graph2d" and case["alias"] in ("triangles", "points", "line")):
        check(f"no background painted behind the box: {what}", pad.GetFrameFillColor() == 0, f"frame fill colour {pad.GetFrameFillColor()}")
check("no warnings but those of data not drawn and TH2Poly drawn flat", all("It is not drawn" in w or "drawing it as col" in w or "is drawn beyond its range" in w or UNSEEN.search(w) for w in run.warnings()), " | ".join(w for w in run.warnings() if "It is not drawn" not in w)[:500])
check("no errors", not run.errors(), " | ".join(run.errors()[:5]))

# 3d functions read from a file, by formula and compiled (stored as their values up to the ends of the range): the same surface, whatever the steps
STEPS = (5, 7, 11, 20)
ROOT.gInterpreter.Declare("double stored_surface(double* x, double*) { return x[0] * x[1] * x[2] - 60.; }")
s3 = Project("stored_3d", bases=("2d",))
functions = {}
for n in STEPS:
    functions[f"formula{n}"] = ROOT.TF3(f"formula{n}", "x*y*z-60", 1.0, 10.0, 1.0, 10.0, 1.0, 10.0)
    functions[f"compiled{n}"] = ROOT.TF3(f"compiled{n}", ROOT.stored_surface, 1.0, 10.0, 1.0, 10.0, 1.0, 10.0, 0)
for name, function in functions.items():
    n = int(re.sub(r"\D", "", name))
    function.SetNpx(n)
    function.SetNpy(n)
    function.SetNpz(n)
    plot = S.Plot(name, "surfaces", "2d")
    plot[1].AddData(name, "functions")
    s3.pm.AddPlot(plot)
s3.source("functions", functions)
run = s3.plot("surfaces", ".+", "png")
check("3d functions read from a file: no errors", not run.errors(), " | ".join(run.errors()[:2]))
for n in STEPS:
    first, second = (bitmap(s3.path("out", "surfaces", f"{kind}{n}.png")) for kind in ("formula", "compiled"))
    differing = float((first != second).mean()) if first is not None and second is not None and first.shape == second.shape else 1.0
    check(f"a compiled 3d function read from a file, {n} steps: the surface of its formula", differing < 0.005, f"{differing:.4f} of the pixels differ")
finish()

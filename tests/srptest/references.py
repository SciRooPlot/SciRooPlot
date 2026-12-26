"""Independent references: plain ROOT, the values of drawn objects and what the modifiers and divisions of the data area give."""

import functools
import itertools
import math
import operator
import re

import numpy as np

from .framework import ROOT, close, quiet
from .data import DATA_KINDS, formula, given_indices, given_points, number_text, rgba, source_of


# ---------------------------------------------------------------------------------------------
# references: differences between a drawn object and the one plain ROOT gives ("" if equal)
# ---------------------------------------------------------------------------------------------
def _close_all(name, ref, obs, rel):
    for i, (a, b) in enumerate(zip(ref, obs)):
        if a != b and not close(a, b, rel) and not (math.isnan(a) and math.isnan(b)):
            return f"{name}[{i}] {b:g}, expected {a:g}"
    return ""


def hist_diff(ref, obs, rel=1e-9):
    """bin edges, contents and errors of every cell (with under- and overflow) of two histograms of any dimension, TH2Poly by bin"""
    if not obs:
        return "not drawn"
    if ref.GetDimension() != obs.GetDimension() or ref.InheritsFrom("TH2Poly") != obs.InheritsFrom("TH2Poly"):
        return f"{obs.ClassName()}, expected {ref.ClassName()}"
    if ref.InheritsFrom("TH2Poly"):
        bins = range(1, ref.GetNumberOfBins() + 1)
    else:
        for axis in "XYZ"[: ref.GetDimension()]:
            a, b = getattr(ref, f"Get{axis}axis")(), getattr(obs, f"Get{axis}axis")()
            if a.GetNbins() != b.GetNbins():
                return f"{b.GetNbins()} bins in {axis}, expected {a.GetNbins()}"
            edges = _close_all(f"{axis} edge", [a.GetBinLowEdge(i) for i in range(1, a.GetNbins() + 2)], [b.GetBinLowEdge(i) for i in range(1, b.GetNbins() + 2)], rel)
            if edges:
                return edges
        bins = range(ref.GetNcells())
    return _close_all("content", [ref.GetBinContent(i) for i in bins], [obs.GetBinContent(i) for i in bins], rel) or _close_all("error", [ref.GetBinError(i) for i in bins], [obs.GetBinError(i) for i in bins], rel)


def drawn_diff(ref, obs, rel=1e-9):
    """differences between two drawn objects of any kind, or two lists of them (as by Run.objects): class, then histograms by
    hist_diff, graphs by graph_diff, functions by func_diff"""
    if isinstance(ref, (list, tuple)) or isinstance(obs, (list, tuple)):
        ref, obs = list(ref or []), list(obs or [])
        if len(ref) != len(obs):
            return f"{len(obs)} objects drawn, expected {len(ref)}"
        return next((f"{i}: {d}" for i, d in enumerate(drawn_diff(a, b, rel) for a, b in zip(ref, obs)) if d), "")
    if not obs:
        return "not drawn"
    if ref.ClassName() != obs.ClassName():
        return f"{obs.ClassName()}, expected {ref.ClassName()}"
    if ref.InheritsFrom("TH1"):
        return hist_diff(ref, obs, rel)
    if ref.InheritsFrom("TF1"):
        return func_diff(ref, obs, rel)
    return graph_diff(ref, obs, rel)


def flows_diff(ref, lines):
    """differences between the under- and overflow of a 1d or 2d histogram and those in the lines of its statistics box (four digits in one
    dimension, whole numbers in two)"""
    if ref.GetDimension() == 1:
        expected = {"Underflow": ref.GetBinContent(0), "Overflow": ref.GetBinContent(ref.GetNbinsX() + 1)}
        shown = {label.strip(): float(value) for label, _, value in (line.partition("=") for line in lines) if label.strip() in expected}
        return next((f"{label} {shown.get(label)}, expected {value}" for label, value in expected.items() if label not in shown or abs(shown[label] - value) > 6e-4 * abs(value)), "")
    spans = [((0, 0), (1, n), (n + 1, n + 1)) for n in (ref.GetNbinsX(), ref.GetNbinsY())]
    expected = [sum(ref.GetBinContent(x, y) for x in range(x1, x2 + 1) for y in range(y1, y2 + 1)) for y1, y2 in reversed(spans[1]) for x1, x2 in spans[0]]
    shown = [float(cell) for line in lines if "|" in line for cell in line.split("|")]
    return "" if len(shown) == 9 and all(abs(a - b) < 1.0 + 1e-6 * abs(b) for a, b in zip(shown, expected)) else f"cells {shown}, expected {expected}"


def shown_diff(ref, run, *plot, rel=1e-9):
    """drawn_diff of the data of a plot (name and group, Chunks: only the name), each with SetShowStats("uo"): the under- and overflow of a histogram, never drawn, are compared
    with its statistics box"""
    drawn = []
    for number, obj in enumerate(ref, 1):
        if obj.InheritsFrom("TH1"):
            if obj.GetDimension() < 3:
                flows = flows_diff(obj, run.stats_lines(*plot, number=number))
                if flows:
                    return f"{number}: {flows}"
            obj = obj.Clone()
            obj.ClearUnderflowAndOverflow()
        drawn.append(obj)
    return drawn_diff(drawn, run.objects(*plot), rel)


ATT_GETTERS = (("Line", ("Color", "Style", "Width")), ("Fill", ("Color", "Style")), ("Marker", ("Color", "Style", "Size")), ("Text", ("Color", "Font", "Size", "Align", "Angle")))
AXIS_GETTERS = (
    "GetTitle",
    "GetTitleColor",
    "GetTitleFont",
    "GetTitleSize",
    "GetTitleOffset",
    "GetLabelColor",
    "GetLabelFont",
    "GetLabelSize",
    "GetLabelOffset",
    "GetTickLength",
    "GetNdivisions",
    "GetAxisColor",
    "GetCenterTitle",
    "GetCenterLabels",
    "GetNoExponent",
    "GetMoreLogLabels",
    "GetDecimals",
    "GetTimeDisplay",
    "GetTimeFormat",
    "GetTicks",
    "GetMaxDigits",
)
PAD_GETTERS = (
    "GetLeftMargin",
    "GetRightMargin",
    "GetBottomMargin",
    "GetTopMargin",
    "GetGridx",
    "GetGridy",
    "GetTickx",
    "GetTicky",
    "GetBorderMode",
    "GetBorderSize",
    "GetFrameFillColor",
    "GetFrameFillStyle",
    "GetFrameLineColor",
    "GetFrameLineStyle",
    "GetFrameLineWidth",
    "GetFrameBorderMode",
    "GetFrameBorderSize",
    "GetXlowNDC",
    "GetYlowNDC",
    "GetWNDC",
    "GetHNDC",
    "HasFixedAspectRatio",
)
PALETTE_AXIS_GETTERS = ("GetTitle", "GetOption", "GetNdiv", "GetTickSize", "GetLabelColor", "GetLabelFont", "GetLabelSize", "GetLabelOffset", "GetTitleOffset", "GetTitleSize", "GetWmin", "GetWmax")
SHAPE_GETTERS = ("GetX1", "GetY1", "GetX2", "GetY2", "GetR1", "GetR2", "GetPhimin", "GetPhimax", "GetTheta", "GetArrowSize", "GetAngle", "GetOption")


def fingerprint(run, name, group):
    """What is drawn in a plot: every primitive of every pad with its values and attributes (colours as rgb and alpha), the axes of
    histograms, the look of pads, legends, texts and shapes, the ranges of the pads and their palettes; the name of the plot is replaced by
    {name}, so that two plots can be compared. None if the plot was not made."""
    canvas = run.canvas(name, group)
    if not canvas:
        return None
    found = [{"depth": 0, "class": "TCanvas", "name": "", "size": (canvas.GetWw(), canvas.GetWh()), "pad": (rgba(canvas.GetFillColor()), canvas.GetFillStyle(), round(canvas.GetAspectRatio(), 9))}]

    def value(v):
        if isinstance(v, float):
            return round(v, 9)
        return str(v).replace(name, "{name}") if not isinstance(v, (int, bool)) else v

    def attributes(obj, item, prefix=""):
        for part, getters in ATT_GETTERS:
            if obj.InheritsFrom(f"TAtt{part}"):
                for getter in getters:
                    v = getattr(obj, f"Get{part}{getter}")()
                    item[prefix + part + getter] = rgba(v) if getter == "Color" else round(float(v), 9)

    def walk(pad, depth):
        link = pad.GetListOfPrimitives().FirstLink()
        while link:
            obj = link.GetObject()
            item = {"depth": depth, "class": obj.ClassName(), "name": value(obj.GetName()), "option": value(link.GetOption())}
            attributes(obj, item)
            if obj.InheritsFrom("TPave"):
                item["box"] = tuple(round(getattr(obj, f"Get{c}NDC")(), 9) for c in ("X1", "Y1", "X2", "Y2"))
                item["border"] = (obj.GetBorderSize(), obj.GetShadowColor(), value(obj.GetOption()))
            if obj.InheritsFrom("TLegend"):
                item["legend"] = (obj.GetNColumns(), round(obj.GetMargin(), 9), round(obj.GetColumnSeparation(), 9), round(obj.GetEntrySeparation(), 9))
                item["lines"] = []
                for entry in obj.GetListOfPrimitives():
                    row = {"label": value(entry.GetLabel()), "option": entry.GetOption(), "symbol": entry.GetObject().ClassName() if entry.GetObject() else ""}
                    attributes(entry, row)
                    item["lines"].append(row)
            elif obj.InheritsFrom("TPaveText"):
                item["lines"] = []
                for line in obj.GetListOfLines() or []:
                    row = {"text": value(line.GetTitle())}
                    attributes(line, row)
                    item["lines"].append(row)
            if obj.InheritsFrom("TH1"):
                for axis in "XYZ":
                    a = getattr(obj, f"Get{axis}axis")()
                    item[f"axis{axis}"] = tuple(rgba(getattr(a, getter)()) if "Color" in getter else value(getattr(a, getter)()) for getter in AXIS_GETTERS if hasattr(a, getter)) + (round(a.GetXmin(), 9), round(a.GetXmax(), 9))
                item["contents"] = (round(obj.GetMinimum(), 9), round(obj.GetMaximum(), 9), tuple(round(obj.GetContourLevel(i), 9) for i in range(obj.GetContour())))
                item["functions"] = []
                for function in obj.GetListOfFunctions():
                    part = {"class": function.ClassName()}
                    attributes(function, part)
                    if function.InheritsFrom("TPave"):
                        part["box"] = tuple(round(getattr(function, f"Get{c}NDC")(), 9) for c in ("X1", "Y1", "X2", "Y2"))
                    if function.InheritsFrom("TPaveStats"):
                        part["opt"] = (function.GetOptStat(), function.GetOptFit(), value(function.GetStatFormat()))
                    if function.InheritsFrom("TPaletteAxis"):
                        a = function.GetAxis()  # a TGaxis: its title is its text, its axis line its line
                        attributes(a, part, "axis")
                        part["axis"] = tuple(rgba(getattr(a, getter)()) if "Color" in getter else value(getattr(a, getter)()) for getter in PALETTE_AXIS_GETTERS)
                    item["functions"].append(part)
            if obj.InheritsFrom("TH1") or obj.InheritsFrom("TGraph") or obj.InheritsFrom("TGraph2D") or obj.InheritsFrom("TF1"):
                item["object"] = obj
            if obj.InheritsFrom("TLine") or obj.InheritsFrom("TBox") or obj.InheritsFrom("TEllipse") or obj.InheritsFrom("TPolyLine"):
                item["shape"] = tuple(value(getattr(obj, getter)()) for getter in SHAPE_GETTERS if hasattr(obj, getter))
                if obj.InheritsFrom("TPolyLine"):
                    item["points"] = tuple(round(v, 9) for i in range(obj.GetN()) for v in (obj.GetX()[i], obj.GetY()[i]))
            if obj.InheritsFrom("TExec"):
                item["code"] = re.sub(r"\b\d{3,}\b", "#", value(obj.GetTitle()))  # colour indices depend on the colours defined before
            found.append(item)
            if obj.InheritsFrom("TPad"):
                item["ranges"] = tuple(round(v, 9) for v in (obj.GetUxmin(), obj.GetUxmax(), obj.GetUymin(), obj.GetUymax())) + (obj.GetLogx(), obj.GetLogy(), obj.GetLogz())
                item["pad"] = tuple(rgba(getattr(obj, getter)()) if "Color" in getter else value(getattr(obj, getter)()) for getter in PAD_GETTERS)
                match = re.match(r"Pad_(\d+)$", obj.GetName())
                if match:
                    item["palette"] = run.palette(name, group, int(match.group(1)))
                walk(obj, depth + 1)
            link = link.Next()

    walk(canvas, 1)
    return found


def fingerprint_diff(a, b):
    """what differs between two fingerprints ("" if nothing)"""
    if a is None or b is None:
        return "not made" if (a is None) != (b is None) else ""
    if [(x["class"], x["name"]) for x in a] != [(x["class"], x["name"]) for x in b]:
        return f"primitives {[(x['class'], x['name']) for x in a]} vs {[(x['class'], x['name']) for x in b]}"[:400]
    for x, y in zip(a, b):
        keys = (set(x) | set(y)) - {"object"}
        diff = {k: (x.get(k), y.get(k)) for k in keys if x.get(k) != y.get(k)}
        if diff:
            return f"{x['class']} {x['name']}: {diff}"[:400]
        if "object" in x and drawn_diff(x["object"], y["object"]):
            return f"{x['class']} {x['name']}: {drawn_diff(x['object'], y['object'])}"
    return ""


def graph_values(graph):
    """the given points of a 1d or 2d graph as lists of values by name (x, y, z and the errors it has; per error dimension of a TGraphMultiErrors)"""
    n = graph.GetN()
    if graph.InheritsFrom("TGraph2D"):
        values = {k: [getattr(graph, f"Get{k.upper()}")()[i] for i in range(n)] for k in "xyz"} if n else {k: [] for k in "xyz"}
        if graph.InheritsFrom("TGraph2DErrors"):
            values.update({f"e{k}": [getattr(graph, f"GetError{k.upper()}")(i) for i in range(n)] for k in "xyz"})
        elif graph.InheritsFrom("TGraph2DAsymmErrors"):
            values.update({f"e{k}{side}": [getattr(graph, f"GetError{k.upper()}{side}")(i) for i in range(n)] for k in "xyz" for side in ("low", "high")})
        return values
    given = given_indices(graph)
    values = {"x": [graph.GetPointX(i) for i in given], "y": [graph.GetPointY(i) for i in given]}
    if graph.GetEY() or graph.GetEYlow():  # a TGraph has no errors (its getters give -1)
        for e in ("ErrorXlow", "ErrorXhigh", "ErrorYlow", "ErrorYhigh"):
            values[e] = [getattr(graph, f"Get{e}")(i) for i in given]
    if graph.InheritsFrom("TGraphBentErrors"):  # the displacements of the error bars (of x along y, of y along x)
        for e in ("EXlowd", "EXhighd", "EYlowd", "EYhighd"):
            values[e] = [getattr(graph, f"Get{e}")()[i] for i in given]
    if graph.InheritsFrom("TGraphMultiErrors"):
        for d in range(graph.GetNYErrors()):
            values[f"ey{d}low"] = [graph.GetErrorYlow(i, d) for i in given]
            values[f"ey{d}high"] = [graph.GetErrorYhigh(i, d) for i in given]
    return values


def values_diff(ref, obs, rel=1e-9):
    """differences between two dicts of value lists (see graph_values)"""
    for key, values in ref.items():
        if key not in obs:
            return f"no {key}"
        if len(values) != len(obs[key]):
            return f"{len(obs[key])} points, expected {len(values)}"
        found = _close_all(key, values, obs[key], rel)
        if found:
            return found
    return ""


def graph_diff(ref, obs, rel=1e-9):
    """points and errors of two 1d or 2d graphs (ref may also be a dict as by graph_values)"""
    if not obs:
        return "not drawn"
    return values_diff(ref if isinstance(ref, dict) else graph_values(ref), graph_values(obs), rel)


def func_points(func):
    """points inside the range of a function where it is compared: 5 per axis, away from the edges, on the points it is sampled at (a
    function stored as samples gives its exact values there)"""
    dim = func.GetNdim()
    lows = [getattr(func, f"Get{axis}min")() for axis in "XYZ"[:dim]]
    highs = [getattr(func, f"Get{axis}max")() for axis in "XYZ"[:dim]]
    counts = [func.GetNpx(), func.GetNpy() if dim > 1 else 0, func.GetNpz() if dim > 2 else 0][:dim]
    steps = [[lo + (hi - lo) * round(n * (k + 1) / 6) / n for k in range(5)] for lo, hi, n in zip(lows, highs, counts)]
    return list(itertools.product(*steps))


def func_diff(ref, obs, rel=1e-9):
    """values of two functions at func_points(obs); ref a function or a callable taking the coordinates"""
    if not obs:
        return "not drawn"
    points = func_points(obs)
    evaluate = ref if callable(ref) and not hasattr(ref, "Eval") else (lambda *c: ref.Eval(*c))
    return _close_all("value", [evaluate(*c) for c in points], [obs.Eval(*c) for c in points], rel)


# ---------------------------------------------------------------------------------------------
# references of the data area: modifiers and divisions done with plain ROOT on data as drawn without them
# ---------------------------------------------------------------------------------------------
RANGE = (3.0, 7.0)  # range in x of Normalize and NormalizeToMaximum: bin edges of the inputs
FLOAT_MAX = 3.4028234663852886e38  # the largest float

FACTOR = 3.7  # Scale
AXIS_FACTOR = 2.0  # ScaleX/Y/Z
GROUP = 3  # Rebin: 18 and 9 bins are multiples, the 10 of hist_var are not
REBIN = {"rebin_x": "X", "rebin_y": "Y", "rebin_z": "Z", "rebin_xy": "XY", "rebin_xyz": "XYZ"}  # the axes of each
SLICES = {"norm_columns": "NormalizeColumns", "norm_rows": "NormalizeRows"}  # each slice of a 2d histogram to a sum of 1
MODIFIERS = {  # name: setter of the data
    "normalize": lambda d: d.Normalize(),
    "normalize_area": lambda d: d.NormalizeArea(),
    "normalize_range": lambda d: d.Normalize(*RANGE),
    "density": lambda d: d.Density(),
    "divide_width": lambda d: d.DivideBinWidth(),
    "norm_max": lambda d: d.NormalizeToMaximum(),
    "norm_max_range": lambda d: d.NormalizeToMaximum(*RANGE),
    "norm_columns": lambda d: d.NormalizeColumns(),
    "norm_rows": lambda d: d.NormalizeRows(),
    "scale": lambda d: d.Scale(FACTOR),
    "scale_x": lambda d: d.ScaleX(AXIS_FACTOR),
    "scale_y": lambda d: d.ScaleY(AXIS_FACTOR),
    "scale_z": lambda d: d.ScaleZ(AXIS_FACTOR),
    "rebin_x": lambda d: d.RebinX(GROUP),
    "rebin_y": lambda d: d.RebinY(GROUP),
    "rebin_z": lambda d: d.RebinZ(GROUP),
    "rebin_xy": lambda d: d.RebinXY(GROUP, GROUP),
    "rebin_xyz": lambda d: d.RebinXYZ(GROUP, GROUP, GROUP),
    "smooth": lambda d: d.Smooth(1),
    "smooth_3": lambda d: d.Smooth(3),
    "cumulative": lambda d: d.Cumulative(),
    "cumulative_backward": lambda d: d.Cumulative(False),
}
COMBINATIONS = (  # set in this order, applied in the fixed one
    ("cumulative", "normalize"),  # a cumulative distribution ending at 1
    ("norm_max", "cumulative"),
    ("normalize", "rebin_x"),
    ("normalize_area", "divide_width"),
    ("scale", "scale_x", "norm_max"),
    ("divide_width", "norm_columns"),  # a density along each column
    ("norm_rows", "scale"),
    ("normalize_range", "density"),  # the later call counts: Density normalizes over everything
)


def normalize_name(mods):
    """the call that messages name (Density() counts as Normalize())"""
    return "NormalizeArea" if "normalize_area" in mods else "Normalize"


def in_normalize_range(mods):
    """whether the range of Normalize(min, max) counts: a Density() set after it (as in COMBINATIONS) normalizes over everything"""
    return "normalize_range" in mods and "density" not in mods


def family(obj):
    """how SciRooPlot treats the drawn data: hist, profile (1d to 3d), poly, graph, graph2d, func"""
    if obj.InheritsFrom("TF1"):
        return "func"
    if obj.InheritsFrom("TGraph2D"):
        return "graph2d"
    if obj.InheritsFrom("TGraph"):
        return "graph"
    if obj.InheritsFrom("TH2Poly"):
        return "poly"
    if any(obj.InheritsFrom(c) for c in ("TProfile", "TProfile2D", "TProfile3D")):
        return "profile"
    return "hist"


def sum_in_order(values):
    """the sum in order, as the C++ code adds (Python's sum compensates rounding: values summing up to almost zero would differ)"""
    return functools.reduce(operator.add, values, 0.0)


class ModifierExpected:
    """the reference of one case: the result and the warnings (fragments) it must give"""

    def __init__(self, name):
        self.name = name  # the data's name in messages
        self.warnings = []
        self.mixed = False  # a labelled axis rebinned: ROOT's result has the wrong labels (and is not compared)

    def unsupported(self, what, cls):
        self.warnings.append(f"{what} of {self.name} is ignored: it is not supported for a {cls}")

    def warn(self, text):
        self.warnings.append(text)


def bins_in_range_x(h):
    """the cells of a histogram (without under- and overflow) reaching into RANGE in x; of a TH2Poly the polygons with their centre in it
    (those drawn with that range)"""
    if h.InheritsFrom("TH2Poly"):
        return [b.GetBinNumber() for b in h.GetBins() if RANGE[0] <= 0.5 * (b.GetXMin() + b.GetXMax()) <= RANGE[1]]
    axis = h.GetXaxis()
    xs = [i for i in range(1, axis.GetNbins() + 1) if axis.GetBinLowEdge(i) < RANGE[1] and axis.GetBinUpEdge(i) > RANGE[0]]
    return [c for c in inner_cells(h) if cell_x(h, c) in xs]


def inner_cells(h):
    if h.InheritsFrom("TH2Poly"):
        return list(range(1, h.GetNumberOfBins() + 1))
    return [c for c in range(h.GetNcells()) if not h.IsBinUnderflow(c) and not h.IsBinOverflow(c)]


def cell_x(h, c):
    bx, by, bz = ROOT.std.vector("int")(1), ROOT.std.vector("int")(1), ROOT.std.vector("int")(1)
    h.GetBinXYZ(c, bx.data(), by.data(), bz.data())
    return bx[0]


def cell_width(h, c):
    """the width (area, volume) of a cell"""
    if h.InheritsFrom("TH2Poly"):
        return next(b.GetArea() for b in h.GetBins() if b.GetBinNumber() == c)
    bx, by, bz = ROOT.std.vector("int")(1), ROOT.std.vector("int")(1), ROOT.std.vector("int")(1)
    h.GetBinXYZ(c, bx.data(), by.data(), bz.data())
    width = h.GetXaxis().GetBinWidth(bx[0])
    if h.GetDimension() > 1:
        width *= h.GetYaxis().GetBinWidth(by[0])
    if h.GetDimension() > 2:
        width *= h.GetZaxis().GetBinWidth(bz[0])
    return width


def set_cell(h, c, content, error):
    if h.InheritsFrom("TProfile") or h.InheritsFrom("TProfile2D") or h.InheritsFrom("TProfile3D"):
        raise ValueError("profiles are compared through their means")
    h.SetBinContent(c, content)
    h.SetBinError(c, error)


def profile_means(p):
    """a profile as the histogram of its means (contents and errors per cell), for the comparison"""
    dim = p.GetDimension()
    h = {1: lambda: ROOT.TH1D("m", "", 1, 0, 1), 2: lambda: ROOT.TH2D("m", "", 1, 0, 1, 1, 0, 1), 3: lambda: ROOT.TH3D("m", "", 1, 0, 1, 1, 0, 1, 1, 0, 1)}[dim]()
    for axis in "XYZ"[:dim]:
        a = getattr(p, f"Get{axis}axis")()
        edges = ROOT.std.vector("double")([a.GetBinLowEdge(i) for i in range(1, a.GetNbins() + 2)])
        getattr(h, f"Get{axis}axis")().Set(a.GetNbins(), edges.data())
    h.SetBinsLength()
    for c in range(p.GetNcells()):
        h.SetBinContent(c, p.GetBinContent(c))
        h.SetBinError(c, p.GetBinError(c))
    return h


def scale_hist_axis(h, axis, factor):
    a = getattr(h, f"Get{axis}axis")()
    edges = ROOT.std.vector("double")([a.GetBinLowEdge(i) * factor for i in range(1, a.GetNbins() + 2)])
    a.Set(a.GetNbins(), edges.data())


def reference_hist(base, mods, exp):
    """histograms and profiles (profiles as the histogram of their means): the operations of plain ROOT, on a histogram storing integers as
    on one storing doubles"""
    if base.ClassName() in ("TH1I", "TH1C", "TH2I", "TH2C") and mods - {"scale_x"}:
        doubles = getattr(ROOT, base.ClassName()[:-1] + "D")()
        base.Copy(doubles)
        base = doubles
    h = base.Clone("reference")
    h.SetDirectory(0)
    cls, dim, fam = base.ClassName(), base.GetDimension(), family(base)
    profile, poly = fam == "profile", fam == "poly"
    content = 1.0
    for axis, mod in (("X", "scale_x"), ("Y", "scale_y"), ("Z", "scale_z")):
        if mod not in mods:
            continue
        if "XYZ".index(axis) == dim:
            content *= AXIS_FACTOR  # the value axis
        elif "XYZ".index(axis) > dim:
            exp.unsupported("ScaleZ", cls)
        elif poly:
            exp.unsupported(f"Scale{axis}", cls)
        else:
            scale_hist_axis(h, axis, AXIS_FACTOR)
    groups = [axis for mod, axes in REBIN.items() if mod in mods for axis in axes]
    for axis in groups:
        if "XYZ".index(axis) >= dim or (poly and axis != "Z"):
            exp.unsupported(f"Rebin{axis}", cls)
    if groups and profile and dim == 3:
        exp.unsupported("Rebinning", cls)
    elif groups and not poly:
        axes = [a for a in "XYZ"[:dim] if a in groups]
        for axis in axes:
            a = getattr(h, f"Get{axis}axis")()
            if a.GetLabels():
                exp.warn(f"Rebin{axis} on the labelled axis of {exp.name} mixes up the labels")
                exp.mixed = True
            if a.GetNbins() % GROUP:
                exp.warn(f"Rebin{axis}({GROUP}): the {a.GetNbins()} bins of {exp.name} are no multiple of it")
        with quiet(ROOT.kError):
            if dim == 2 and axes == ["X", "Y"]:
                h.Rebin2D(GROUP, GROUP)  # both axes of a 2d histogram in one go, as RebinXY asks (sums beyond an integer storage depend on the order)
            else:
                for axis in axes:
                    getattr(h, f"Rebin{axis}" if dim > 1 else "Rebin")(GROUP)
    density = "normalize_area" in mods
    if "divide_width" in mods or "density" in mods:
        if profile:
            exp.unsupported("DivideBinWidth", cls)
        elif poly:
            for c in inner_cells(h):
                width = cell_width(h, c)
                set_cell(h, c, h.GetBinContent(c) / width, h.GetBinError(c) / width)
            density = True
        else:
            h.Scale(1.0, "width")
            density = True
    smooth = 3 if "smooth_3" in mods else (1 if "smooth" in mods else 0)
    if profile and smooth and dim < 3:
        h = profile_means(h)  # the means are smoothed
    if smooth:
        if dim == 2 and not poly and smooth > 1:
            exp.warn(f"Smooth({smooth}) smooths 2d histogram {exp.name} once")
        if dim == 3 or poly:
            exp.unsupported("Smooth", cls)
        elif profile:
            filled = [c for c in inner_cells(base) if base.GetBinEntries(c) > 0]
            if dim == 1:
                if len(filled) < 3:
                    exp.warn(f"Smooth of {exp.name} is ignored: a profile needs at least 3 filled bins")
                else:
                    values = ROOT.std.vector("double")([h.GetBinContent(c) for c in filled])
                    ROOT.TH1.SmoothArray(len(filled), values.data(), smooth)
                    for c, v in zip(filled, values):
                        h.SetBinContent(c, v)
            else:  # the kernel of TH2::Smooth over the filled cells only
                total, weight = h.Clone("total"), h.Clone("weight")
                total.Sumw2(False)
                weight.Sumw2(False)
                for c in range(h.GetNcells()):
                    weight.SetBinContent(c, 1.0 if base.GetBinEntries(c) > 0 else 0.0)
                with quiet(ROOT.kError):
                    total.Smooth(smooth)
                    weight.Smooth(smooth)
                for c in filled:
                    h.SetBinContent(c, total.GetBinContent(c) / weight.GetBinContent(c))
        elif dim == 1 and h.GetNbinsX() < 3:
            exp.warn(f"Smooth of {exp.name} is ignored: it needs at least 3 bins")
        else:
            with quiet(ROOT.kError):  # ROOT smooths 2d histograms only once, and says so
                h.Smooth(smooth)
    if any(m.startswith("normalize") for m in mods) or "density" in mods:
        cells = bins_in_range_x(h) if in_normalize_range(mods) else inner_cells(h)
        integral = sum_in_order(h.GetBinContent(c) * (cell_width(h, c) if density else 1.0) for c in cells)
        if not cells:
            exp.warn(f"{normalize_name(mods)} of {exp.name} is ignored: its range contains no bins")
        elif integral == 0:
            exp.warn(f"Cannot normalize {exp.name} because its integral is zero")
        else:
            h.Scale(1.0 / integral)
    for mod, what in SLICES.items():
        if mod not in mods:
            continue
        if dim != 2 or profile or poly:
            exp.unsupported(what, cls)
            continue
        columns = mod == "norm_columns"
        along = h.GetYaxis() if columns else h.GetXaxis()
        zeroSums = 0  # slices with contents summing up to zero: left as they are, said
        for s in range(1, (h.GetNbinsX() if columns else h.GetNbinsY()) + 1):
            cells = [h.GetBin(s, i) if columns else h.GetBin(i, s) for i in range(1, along.GetNbins() + 1)]
            total = sum_in_order(h.GetBinContent(c) * (along.GetBinWidth(i + 1) if density else 1.0) for i, c in enumerate(cells))
            zeroSums += total == 0 and any(h.GetBinContent(c) != 0 for c in cells)
            for c in cells if total else ():
                set_cell(h, c, h.GetBinContent(c) / total, h.GetBinError(c) / abs(total))
        if zeroSums:
            exp.warn(f"Cannot normalize {zeroSums} {'column' if columns else 'row'}{'s' if zeroSums > 1 else ''} of {exp.name} ({what})")
    if "cumulative" in mods or "cumulative_backward" in mods:
        if profile and dim == 1:
            exp.warn(f"Cumulative of {exp.name} is ignored: it is not supported for a profile")
        elif dim > 1:
            exp.unsupported("Cumulative", cls)
        else:
            if density:
                for b in range(1, h.GetNbinsX() + 1):
                    h.SetBinContent(b, h.GetBinContent(b) * h.GetBinWidth(b))
                    h.SetBinError(b, h.GetBinError(b) * h.GetBinWidth(b))
            entries = h.GetEntries()
            h = h.GetCumulative("cumulative" in mods, "reference_cumulative")
            h.SetEntries(entries)  # ROOT before 6.42 gives it none, and Scale then stores errors of zero
    factor = None
    if "norm_max" in mods or "norm_max_range" in mods:
        cells = bins_in_range_x(h) if "norm_max_range" in mods else inner_cells(h)
        maximum = max(h.GetBinContent(c) for c in cells) if cells else None
        if maximum == 0:
            exp.warn(f"Cannot normalize {exp.name} to maximum because it is zero")
        elif maximum is not None:
            factor = 1.0 / maximum
    if "scale" in mods:
        factor = (factor or 1.0) * FACTOR
    if content != 1.0:
        factor = (factor or 1.0) * content
    if factor:
        h.Scale(factor)
    # contents brought beyond the largest float (rebinning bins near it): ROOT finds axis ranges only below it, said
    beyond = sum(math.isfinite(h.GetBinContent(c)) and abs(h.GetBinContent(c)) > FLOAT_MAX for c in range(h.GetNcells()))
    if beyond:
        exp.warn(f"{exp.name} has {beyond} bin{'s' if beyond > 1 else ''} with contents beyond the largest float")
    if not poly:
        h.ClearUnderflowAndOverflow()  # not drawn (the drawn histogram has them cleared)
    return profile_means(h) if family(h) == "profile" else h


def reference_graph(base, mods, exp):
    """1d graphs: the values as plain numbers"""
    cls = base.ClassName()
    v = graph_values(base)
    n = len(v["x"])
    for axis in [axis for mod, axes in REBIN.items() if mod in mods for axis in axes]:
        exp.unsupported(f"Rebin{axis}", cls)
    if "divide_width" in mods or "density" in mods:
        exp.unsupported("DivideBinWidth", cls)
    if "cumulative" in mods or "cumulative_backward" in mods:
        exp.unsupported("Cumulative", cls)
    for mod, what in SLICES.items():
        if mod in mods:
            exp.unsupported(what, cls)
    if "scale_z" in mods:
        exp.unsupported("ScaleZ", cls)

    def scale(keys, factor):
        for key in [k for k in keys if k in v]:
            v[key] = [value * factor for value in v[key]]

    if "scale_x" in mods:
        scale(["x", "ErrorXlow", "ErrorXhigh", "EYlowd", "EYhighd"], AXIS_FACTOR)
    smooth = 3 if "smooth_3" in mods else (1 if "smooth" in mods else 0)
    if smooth:
        if n < 4:
            exp.warn(f"Smooth of {exp.name} is ignored: it needs at least 4 points, the graph has {n}")
        else:
            order = sorted(range(n), key=lambda i: v["x"][i])
            v = {k: [values[i] for i in order] for k, values in v.items()}
            graph = ROOT.TGraph(n)
            for i in range(n):
                graph.SetPoint(i, v["x"][i], v["y"][i])
            smoother = ROOT.TGraphSmooth()
            for _ in range(smooth):
                smoothed = smoother.SmoothSuper(graph)
                for i in range(n):
                    graph.SetPointY(i, smoothed.GetPointY(i))
            v["y"] = [graph.GetPointY(i) for i in range(n)]
    factor = None
    if any(m.startswith("normalize") for m in mods) or "density" in mods:
        inside = [y for x, y in zip(v["x"], v["y"]) if not in_normalize_range(mods) or RANGE[0] <= x <= RANGE[1]]
        if not inside and n:
            exp.warn(f"{normalize_name(mods)} of {exp.name} is ignored: its range contains no points")
        elif not n:
            exp.warn(f"Cannot normalize graph {exp.name} because it has no points")
        elif sum_in_order(inside) == 0:
            exp.warn(f"Cannot normalize graph {exp.name} because the sum of its values is zero")
        else:
            factor = 1.0 / sum_in_order(inside)
        if "normalize_area" in mods:
            exp.warn(f"NormalizeArea of {exp.name} works like Normalize: the points of a graph have no widths")
    if "norm_max" in mods or "norm_max_range" in mods:
        inside = [y for x, y in zip(v["x"], v["y"]) if "norm_max_range" not in mods or RANGE[0] <= x <= RANGE[1]]
        if not n:
            exp.warn(f"Cannot normalize graph {exp.name} to maximum because it has no points")
        elif not inside:
            exp.warn(f"NormalizeToMaximum of {exp.name} is ignored: its range contains no points")
        elif max(inside) == 0:
            exp.warn(f"Cannot normalize graph {exp.name} to maximum because it is zero")
        else:
            factor = 1.0 / max(inside)
    for mod, f in (("scale", FACTOR), ("scale_y", AXIS_FACTOR)):
        if mod in mods:
            factor = (factor or 1.0) * f
    if factor:
        flip(v, "y", factor)
    return v


def flip(v, axis, factor):
    """values times a factor: errors stay positive, a negative factor swaps low and high errors (also of every error set)"""
    v[axis] = [value * factor for value in v[axis]]
    for key in [k for k in v if k != axis and (k.startswith((f"Error{axis.upper()}", f"e{axis}")))]:
        v[key] = [abs(factor) * value for value in v[key]]
    other = "x" if axis == "y" else "y"  # bent error bars of the other axis are displaced along this one: with the values
    for key in [k for k in (f"E{other.upper()}lowd", f"E{other.upper()}highd") if k in v]:
        v[key] = [value * factor for value in v[key]]
    if factor < 0:
        pairs = [(f"Error{axis.upper()}low", f"Error{axis.upper()}high"), (f"E{axis.upper()}lowd", f"E{axis.upper()}highd")] + [(k, k[:-3] + "high") for k in v if k.startswith(f"e{axis}") and k.endswith("low")]
        for low, high in [p for p in pairs if p[0] in v]:
            v[low], v[high] = v[high], v[low]


def reference_graph2d(base, mods, exp):
    cls = base.ClassName()
    v = graph_values(base)
    for axis in [axis for mod, axes in REBIN.items() if mod in mods for axis in axes]:
        exp.unsupported(f"Rebin{axis}", cls)
    for mod, what in (("divide_width", "DivideBinWidth"), ("density", "DivideBinWidth"), ("smooth", "Smooth"), ("smooth_3", "Smooth"), ("cumulative", "Cumulative"), ("cumulative_backward", "Cumulative"), *SLICES.items()):
        if mod in mods:
            exp.unsupported(what, cls)
    if any(m.startswith("normalize") for m in mods) or "density" in mods:
        exp.unsupported(normalize_name(mods), cls)
    for axis in "xy":
        if f"scale_{axis}" in mods:
            for key in [k for k in v if k == axis or k.startswith(f"e{axis}")]:
                v[key] = [value * AXIS_FACTOR for value in v[key]]
    factor = None
    if "norm_max" in mods or "norm_max_range" in mods:
        inside = [z for x, z in zip(v["x"], v["z"]) if "norm_max_range" not in mods or RANGE[0] <= x <= RANGE[1]]
        if not v["z"]:
            exp.warn(f"Cannot normalize graph {exp.name} to maximum because it has no points")
        elif not inside:
            exp.warn(f"NormalizeToMaximum of {exp.name} is ignored: its range contains no points")
        elif max(inside) == 0:
            exp.warn(f"Cannot normalize graph {exp.name} to maximum because it is zero")
        else:
            factor = 1.0 / max(inside)
    for mod, f in (("scale", FACTOR), ("scale_z", AXIS_FACTOR)):
        if mod in mods:
            factor = (factor or 1.0) * f
    if factor:
        flip(v, "z", factor)
    return v


def reference_func(base, mods, exp):
    """functions: a callable giving the expected value at a point"""
    cls, dim = base.ClassName(), base.GetNdim()
    for axis in [axis for mod, axes in REBIN.items() if mod in mods for axis in axes]:
        exp.unsupported(f"Rebin{axis}", cls)
    for mod, what in (("divide_width", "DivideBinWidth"), ("density", "DivideBinWidth"), ("smooth", "Smooth"), ("smooth_3", "Smooth"), ("cumulative", "Cumulative"), ("cumulative_backward", "Cumulative"), *SLICES.items()):
        if mod in mods:
            exp.unsupported(what, cls)
    if "norm_max" in mods or "norm_max_range" in mods:
        exp.unsupported("NormalizeToMaximum", cls)
    if any(m.startswith("normalize") for m in mods) or "density" in mods:
        exp.unsupported(normalize_name(mods), cls)
    domain = [AXIS_FACTOR if f"scale_{a}" in mods else 1.0 for a in "xyz"[:dim]]
    content = FACTOR if "scale" in mods else 1.0
    if f"scale_{'xyz'[dim]}" in mods if dim < 3 else False:
        content *= AXIS_FACTOR
    if dim == 1 and "scale_z" in mods:
        exp.unsupported("ScaleZ", cls)
    return lambda *c: content * base.Eval(*[x / f for x, f in zip(c, domain)])


GRAPHS = ("TGraph", "TGraphErrors", "TGraphAsymmErrors", "TGraphBentErrors", "TGraphMultiErrors", "TGraphPolar", "TGraph2D", "TGraph2DErrors", "TGraph2DAsymmErrors")


def modifier_reference(base, mods, exp):
    """the data as drawn without modifiers with the modifiers mods done by plain ROOT: a histogram (a profile as its means), the values of a
    graph (graph_values) or a function as a callable; what is not supported for the data goes into exp (a ModifierExpected)"""
    fam = family(base)
    reference = {"graph": reference_graph, "graph2d": reference_graph2d, "func": reference_func}.get(fam, reference_hist)
    return reference(base, set(mods), exp)


def division_family(obj):
    if obj.InheritsFrom("TF1"):
        return f"func{obj.GetNdim()}"
    if obj.InheritsFrom("TGraph2D"):
        return "graph2d"
    if obj.InheritsFrom("TGraph"):
        return "graph"
    return f"hist{obj.GetDimension()}"


def as_divided(h):
    """a profile as the histogram of its means; other histograms as they are"""
    if not any(h.InheritsFrom(c) for c in ("TProfile", "TProfile2D", "TProfile3D")):
        return h.Clone(f"{h.GetName()}_c")
    if h.InheritsFrom("TProfile"):
        m = h.ProjectionX(f"{h.GetName()}_m")
    elif h.InheritsFrom("TProfile2D"):
        m = h.ProjectionXY(f"{h.GetName()}_m")
    else:
        m = h.ProjectionXYZ(f"{h.GetName()}_m")
    m.SetDirectory(0)
    return m


class Points:
    """data as divided point by point: x, y and the y errors (kind none, sym or asym), per error dimension for a TGraphMultiErrors"""

    def __init__(self, obj):
        self.edges = None  # the bin edges of a histogram
        if obj.InheritsFrom("TH1"):
            n = obj.GetNbinsX()
            self.x = [obj.GetBinCenter(b) for b in range(1, n + 1)]
            self.y = [obj.GetBinContent(b) for b in range(1, n + 1)]
            self.kind, self.e = "sym", [obj.GetBinError(b) for b in range(1, n + 1)]
            self.edges = [obj.GetXaxis().GetBinLowEdge(b) for b in range(1, n + 2)]
            self.multi = None
            return
        v = graph_values(obj)
        self.x, self.y = v["x"], v["y"]
        if "ErrorYlow" not in v:
            self.kind = "none"
        elif obj.GetEY():
            self.kind, self.e = "sym", v["ErrorYlow"]
        else:
            self.kind, self.lo, self.hi = "asym", v["ErrorYlow"], v["ErrorYhigh"]
        self.multi = [(v[f"ey{d}low"], v[f"ey{d}high"]) for d in range(obj.GetNYErrors())] if obj.InheritsFrom("TGraphMultiErrors") else None


def interpolate(num, den, exp):
    """the denominator at the numerator's positions: (values, errors as sym list or (low, high) lists or None), or None if impossible;
    a histogram through its filled bins only (an empty bin, no content and no error, has no value: zero where a numerator point lies in it)"""
    knots = range(len(den.x))
    inEmptyBin = [False] * len(num.x)
    if den.edges:
        knots = [i for i in knots if den.y[i] or den.e[i]]
        empty = [(den.edges[i], den.edges[i + 1]) for i in range(len(den.x)) if not (den.y[i] or den.e[i])]
        inEmptyBin = [any(lo <= x < hi for lo, hi in empty) for x in num.x]
        if not knots:
            return [0.0] * len(num.x), None
    n = len(knots)
    if n < 2:
        exp.error(f"Cannot interpolate {exp.den} for the division")
        return None
    order = sorted(knots, key=lambda i: den.x[i])
    xs = [den.x[i] for i in order]
    if any(a == b for a, b in itertools.pairwise(xs)):
        exp.error(f"Cannot divide {exp.num} by graph {exp.den}: it has two points at x")
        return None

    def spline(values):
        knotsX, knotsY = ROOT.std.vector("double")(xs), ROOT.std.vector("double")(values)  # alive while the spline is made
        sp = ROOT.TSpline3("s", knotsX.data(), knotsY.data(), n)
        return [sp.Eval(x) for x in num.x]

    ys = [den.y[i] for i in order]
    # values of one sign: through their logarithms, with the errors relative to them
    sign = 1 if all(y > 0 for y in ys) else (-1 if all(y < 0 for y in ys) else 0)
    values = [sign * math.exp(v) for v in spline([math.log(abs(y)) for y in ys])] if sign else spline(ys)
    errors = None
    if den.kind != "none":
        sides = (den.e, den.e) if den.kind == "sym" else (den.lo, den.hi)
        low, high = ([abs(e * v) if sign else abs(e) for e, v in zip(spline([side[i] / (abs(den.y[i]) if sign else 1) for i in order]), values)] for side in sides)
        if num.kind == "sym":
            errors = [math.sqrt(0.5 * (lo**2 + hi**2)) for lo, hi in zip(low, high)]
        elif num.kind == "asym":
            errors = (low, high)
    lo, hi = exp.denRange if exp.denRange else (xs[0], xs[-1])
    if any((x < lo or x > hi) and not skip for x, skip in zip(num.x, inEmptyBin)):
        exp.warn(f"points of {exp.num} are outside the range")
    if sign:  # the spline over the logarithm of the distance to the lower edge of the first point gives something else by more than 5% and the errors
        start = xs[0] - 0.5 * (xs[1] - xs[0])
        knotsX, knotsY = ROOT.std.vector("double")([math.log(x - start) for x in xs]), ROOT.std.vector("double")([math.log(abs(y)) for y in ys])
        other = ROOT.TSpline3("other", knotsX.data(), knotsY.data(), n)
        largest = [0.0] * len(num.x) if errors is None else (errors if num.kind == "sym" else [max(e) for e in zip(*errors)] if num.kind == "asym" else [0.0] * len(num.x))
        inside = [(x, abs(v), e) for x, v, e, skip in zip(num.x, values, largest, inEmptyBin) if xs[0] <= x <= xs[-1] and not skip]
        if any(abs(math.exp(other.Eval(math.log(x - start))) / v - 1) > max(0.05, e / v) for x, v, e in inside):
            exp.warn(f"{exp.den} cannot be interpolated reliably")
    values = [0.0 if skip else v for v, skip in zip(values, inEmptyBin)]
    return values, errors


def divide_points(num, den, binomial, exp):
    """the ratio of two Points objects as a dict like graph_values (with "bins": the index of each kept point), or None on an error"""
    same = len(num.x) <= len(den.x) and all(a == b for a, b in zip(num.x, den.x))
    if same:  # at the same x values the errors of the denominator take the kind of the numerator's (symmetric: their root mean square)
        values = den.y[: len(num.x)]
        if den.kind == "none" or num.kind == "none":
            errors = None
        elif num.kind == "sym":
            errors = den.e if den.kind == "sym" else [math.sqrt(0.5 * (lo**2 + hi**2)) for lo, hi in zip(den.lo, den.hi)]
        else:
            errors = (den.lo, den.hi) if den.kind == "asym" else (den.e, den.e)
    else:
        found = interpolate(num, den, exp)
        if found is None:
            return None
        values, errors = found
    out = {"x": [], "y": [], "lo": [], "hi": [], "index": [], "den": [], "multi": [] if num.multi else None}
    for i, (x, y, d) in enumerate(zip(num.x, num.y, values)):
        if not d:
            continue
        same_sign = (y > 0) == (d > 0)

        def propagate(e, de, y=y, d=d):
            if binomial:
                return 0.0 if y == d else math.sqrt(abs(((1 - 2 * y / d) * e**2 + y**2 * de**2 / d**2) / d**2))
            return math.sqrt((e / d) ** 2 + (de * y / d**2) ** 2)

        if num.kind == "sym":
            lo = hi = propagate(num.e[i], errors[i] if errors else 0.0)
        elif num.kind == "asym":
            dLow, dHigh = (errors[0][i], errors[1][i]) if errors else (0.0, 0.0)
            lo = propagate(num.lo[i], dHigh if same_sign else dLow)
            hi = propagate(num.hi[i], dLow if same_sign else dHigh)
            if d < 0:
                lo, hi = hi, lo
        else:
            lo = hi = None
        out["x"].append(x)
        out["y"].append(y / d)
        out["lo"].append(lo)
        out["hi"].append(hi)
        out["index"].append(i)
        out["den"].append(d)
        if num.multi:
            oldLow, oldHigh = num.lo[i], num.hi[i]
            if d < 0:
                oldLow, oldHigh = oldHigh, oldLow
            dims = [(dl[i], dh[i]) if d > 0 else (dh[i], dl[i]) for dl, dh in num.multi]
            out["multi"].append([(a * lo / oldLow if oldLow else (lo if k == 0 else 0.0), b * hi / oldHigh if oldHigh else (hi if k == 0 else 0.0)) for k, (a, b) in enumerate(dims)])
    if num.x and not out["x"]:
        exp.warn(f"{exp.den} is zero at every point of {exp.num}")
    return out


class DivisionExpected:
    def __init__(self, num, den, denRange):
        self.num, self.den = num, den  # the names in messages
        self.denRange = denRange  # where the denominator has values: beyond, it is extrapolated
        self.warnings, self.errors = [], []

    def warn(self, text):
        self.warnings.append(text)

    def error(self, text):
        self.errors.append(text)


def subset(points, keep):
    """the points with the given indices"""
    for key in ("x", "y", "e", "lo", "hi", "exlow", "exhigh"):
        if getattr(points, key, None) is not None:
            setattr(points, key, [getattr(points, key)[i] for i in keep])
    if points.multi:
        points.multi = [([lo[i] for i in keep], [hi[i] for i in keep]) for lo, hi in points.multi]
    return points


def with_errors_of(num, den):
    """a numerator graph without errors takes the kind of errors of the denominator (zero errors of its own)"""
    if num.kind == "none" and den.kind != "none":
        num.kind = den.kind
        if den.kind == "sym":
            num.e = [0.0] * len(num.x)
        else:
            num.lo, num.hi = [0.0] * len(num.x), [0.0] * len(num.x)
    return num


def x_errors(obj, points):
    """the x errors a Points object keeps (for the result and the extrapolation check)"""
    if obj.InheritsFrom("TH1"):
        points.exlow = points.exhigh = [obj.GetBinWidth(b) / 2 for b in range(1, obj.GetNbinsX() + 1)]
    elif obj.InheritsFrom("TGraph") and (obj.GetEX() or obj.GetEXlow()):
        points.exlow = [obj.GetErrorXlow(i) for i in range(obj.GetN())]
        points.exhigh = [obj.GetErrorXhigh(i) for i in range(obj.GetN())]
    else:
        points.exlow = points.exhigh = None
    return points


def division_reference(numObj, denObj, numFunc, denFunc, binomial, exp):
    """the expected ratio: a histogram, a dict like graph_values, or None (an error is expected); a histogram with bin labels on x is
    divided only by one of as many bins or by a function: the rest would place its bins among numeric positions"""
    nf, df = division_family(numObj), division_family(denObj)
    numLabels, denLabels = (o.InheritsFrom("TH1") and bool(o.GetXaxis().GetLabels()) for o in (numObj, denObj))
    if nf == "graph2d" or nf in ("func2", "func3"):
        exp.error(f"Cannot divide {exp.num} ({as_divided(numObj).ClassName() if numObj.InheritsFrom('TH1') else numObj.ClassName()}) by {exp.den}")
        return None
    if nf == "func1":
        if df == "hist1" and denLabels:
            exp.error(f"Cannot divide {exp.num} by {exp.den}: the x axis of {exp.den} is alphanumeric")
            return None
        if df == "graph" or df == "hist1":
            den = x_errors(denObj, Points(as_divided(denObj) if df == "hist1" else denObj))
            keep = [i for i, x in enumerate(den.x) if numFunc.inside(x)]  # a function of the inputs within its range
            positions = "points" if df == "graph" else "bin centres"
            if not den.x:  # nothing to take the function at
                exp.error(f"has no {positions} to take the function at")
                return None
            if not keep:
                exp.error(f"none of the {positions} of")
                return None
            den = subset(den, keep)
            num = Points(denObj if df == "graph" else as_divided(denObj))
            num.x = list(den.x)
            num.y = [numFunc(x) for x in den.x]
            num.kind, num.multi = "none", None
            num.exlow = num.exhigh = None
            num = with_errors_of(num, den)
            return result_graph(divide_points(num, den, binomial, exp), num, None)
        if df == "func1":  # sampled at the numerator's points where both are defined
            if numFunc.formula and denFunc.formula:
                exp.error("two formulas of the plot definition have no range to be divided in")
                return None
            ranges = [(f.obj.GetXmin(), f.obj.GetXmax()) for f in (numFunc, denFunc) if not f.formula]
            lo, hi = max(r[0] for r in ranges), min(r[1] for r in ranges)
            npx = max(numObj.GetNpx(), 2)
            xs = [lo + (hi - lo) * i / (npx - 1) for i in range(npx)]
            graph = ROOT.TGraph(npx)
            for i, x in enumerate(xs):
                graph.SetPoint(i, x, numFunc(x))
            return divide_by_function_graph(graph, denFunc, binomial, exp)
        exp.error(f"Cannot divide {exp.num} (TF1) by {exp.den}")
        return None
    if nf.startswith("hist"):
        dim = int(nf[4:])
        num = as_divided(numObj)
        if df.startswith("func"):
            if int(df[4:]) > dim:
                exp.error(f"Cannot divide {exp.num} by the higher dimensional function")
                return None
            return divide_by_function_hist(num, denFunc, int(df[4:]), binomial, exp)
        if df == "graph":
            if dim != 1:
                exp.error(f"Cannot divide {exp.num} ({as_divided(numObj).ClassName() if numObj.InheritsFrom('TH1') else numObj.ClassName()}) by {exp.den}")
                return None
            if numLabels:
                exp.error(f"Cannot divide {exp.num} by graph {exp.den}: its x axis is alphanumeric")
                return None
            return graph_to_hist(num, divide_points(x_errors(num, Points(num)), x_errors(denObj, Points(denObj)), binomial, exp))
        if df == "graph2d":
            exp.error(f"Cannot divide {exp.num} ({as_divided(numObj).ClassName() if numObj.InheritsFrom('TH1') else numObj.ClassName()}) by {exp.den}")
            return None
        den = as_divided(denObj)
        empty = all(den.GetBinContent(c) == 0 for c in range(den.GetNcells()))
        if empty:
            exp.warn(f"{exp.den} is empty: the ratio {exp.num} has no values")
        if den.GetDimension() != dim:
            exp.error(f"Cannot divide {exp.num} ({dim}d) by {exp.den}")
            return None
        if numObj.InheritsFrom("TH2Poly") or denObj.InheritsFrom("TH2Poly"):
            if not (numObj.InheritsFrom("TH2Poly") and denObj.InheritsFrom("TH2Poly")):
                exp.error(f"Cannot divide {exp.num} by {exp.den}: a TH2Poly")
                return None
        elif not same_binning(num, den):
            if dim > 1:
                exp.error(f"Cannot divide {exp.num} by {exp.den}: their binnings differ")
                return None
            if numLabels or denLabels:
                exp.error(f"Cannot divide {exp.num} by {exp.den}: their binnings differ and interpolation needs numeric axes")
                return None
            said = len(exp.warnings)
            ratio = graph_to_hist(num, divide_points(x_errors(num, Points(num)), x_errors(den, Points(den)), binomial, exp))
            if empty:  # said once: the division of the points says nothing more (that the denominator is zero everywhere)
                del exp.warnings[said:]
            return ratio
        if num.InheritsFrom("TH2Poly"):
            return divide_polygons(num, den, binomial)
        for operand in (num, den):  # without stored errors TH1::Divide gives sqrt(ratio) as error, NaN for a negative denominator
            if not operand.GetSumw2N():
                operand.Sumw2()
        num.Divide(num, den, 1.0, 1.0, "B" if binomial else "")
        num.ClearUnderflowAndOverflow()
        return num
    # a graph numerator
    if df == "hist1" and denLabels:
        exp.error(f"Cannot divide graph {exp.num} by {exp.den}: the x axis of {exp.den} is alphanumeric")
        return None
    if df == "graph" or df == "hist1":
        den = x_errors(denObj, Points(as_divided(denObj) if df == "hist1" else denObj))
        num = with_errors_of(x_errors(numObj, Points(numObj)), den)
        return result_graph(divide_points(num, den, binomial, exp), num, numObj)
    if df == "func1":
        return divide_by_function_graph(numObj, denFunc, binomial, exp)
    exp.error(f"Cannot divide {exp.num} ({as_divided(numObj).ClassName() if numObj.InheritsFrom('TH1') else numObj.ClassName()}) by {exp.den}")
    return None


def divide_polygons(num, den, binomial):
    """a TH2Poly by one of the same polygons with the formulas of TH1::Divide, whose ResetStats reads past the arrays of a TH2Poly"""
    entries = den.GetEntries() if binomial else num.GetEntries()
    for b in range(1, num.GetNumberOfBins() + 1):
        b1, b2 = num.GetBinContent(b), den.GetBinContent(b)
        e1sq, e2sq = num.GetBinError(b) ** 2, den.GetBinError(b) ** 2
        if not b2:
            errsq = 0.0
        elif binomial:
            errsq = 0.0 if b1 == b2 else abs(((1 - 2 * b1 / b2) * e1sq + b1 * b1 * e2sq / (b2 * b2)) / (b2 * b2))
        else:
            errsq = (e1sq * b2 * b2 + e2sq * b1 * b1) / b2**4
        num.SetBinContent(b, b1 / b2 if b2 else 0.0)
        num.SetBinError(b, math.sqrt(errsq))
    num.SetEntries(entries)
    return num


def same_binning(a, b):
    """as SciRooPlot compares them before dividing: the same number of bins, and the same edges unless one axis has bin labels"""
    for axis in "XYZ"[: a.GetDimension()]:
        x, y = getattr(a, f"Get{axis}axis")(), getattr(b, f"Get{axis}axis")()
        if x.GetNbins() != y.GetNbins():
            return False
        if x.GetLabels() or y.GetLabels():
            continue
        if any(not close(x.GetBinLowEdge(i), y.GetBinLowEdge(i), 1e-10) for i in range(1, x.GetNbins() + 2)):
            return False
    return True


def graph_to_hist(num, ratio):
    """the ratio of a 1d histogram: the bins of the kept points, the others empty"""
    if ratio is None:
        return None
    h = num.Clone("reference")
    h.Reset()
    for i, y, e in zip(ratio["index"], ratio["y"], ratio["lo"]):
        h.SetBinContent(i + 1, y)
        h.SetBinError(i + 1, e)
    return h


def result_graph(ratio, num, numObj):
    """the ratio of a graph as a dict like graph_values"""
    if ratio is None:
        return None
    v = {"x": ratio["x"], "y": ratio["y"]}
    if num.kind != "none":
        v["ErrorYlow"], v["ErrorYhigh"] = ratio["lo"], ratio["hi"]
        v["ErrorXlow"] = [num.exlow[i] if num.exlow else 0.0 for i in ratio["index"]]
        v["ErrorXhigh"] = [num.exhigh[i] if num.exhigh else 0.0 for i in ratio["index"]]
    if numObj is not None and numObj.InheritsFrom("TGraphBentErrors"):  # the x error bars displaced along y with the values, the y bars swapped with their errors
        for side in ("low", "high"):
            v[f"EX{side}d"] = [getattr(numObj, f"GetEX{side}d")()[i] / d for i, d in zip(ratio["index"], ratio["den"])]
        v["EYlowd"], v["EYhighd"] = ([getattr(numObj, f"GetEY{s if d > 0 else t}d")()[i] for i, d in zip(ratio["index"], ratio["den"])] for s, t in (("low", "high"), ("high", "low")))
    if ratio["multi"] is not None:
        for d in range(len(num.multi)):
            v[f"ey{d}low"] = [m[d][0] for m in ratio["multi"]]
            v[f"ey{d}high"] = [m[d][1] for m in ratio["multi"]]
    return v


def divide_by_function_hist(num, func, funcDim, binomial, exp):
    """a histogram by a function: the value at the bin centre (a TH2Poly: the centre of the bounding box), bins outside its range empty,
    bins at a zero of the function zero (reported)"""
    outside = zero = 0
    if num.InheritsFrom("TH2Poly"):
        for b in num.GetBins():
            c = b.GetBinNumber()
            x, y = 0.5 * (b.GetXMin() + b.GetXMax()), 0.5 * (b.GetYMin() + b.GetYMax())
            d = func.value(*[x, y][:funcDim])
            outside += d is None and num.GetBinContent(c) != 0
            zero += d == 0
            num.SetBinError(c, num.GetBinError(c) / abs(d) if d else 0.0)
            num.SetBinContent(c, num.GetBinContent(c) / d if d else 0.0)
    else:
        if not num.GetSumw2N():
            num.Sumw2()
        bx, by, bz = (ROOT.std.vector("int")(1) for _ in range(3))
        canExtend = num.SetCanExtend(ROOT.TH1.kNoAxis)  # ROOT doubles an axis with bin labels when its overflow bin is set
        for c in range(num.GetNcells()):
            if num.IsBinUnderflow(c) or num.IsBinOverflow(c):
                num.SetBinContent(c, 0.0)
                num.SetBinError(c, 0.0)
                continue
            num.GetBinXYZ(c, bx.data(), by.data(), bz.data())
            xyz = [num.GetXaxis().GetBinCenter(bx[0]), num.GetYaxis().GetBinCenter(by[0]), num.GetZaxis().GetBinCenter(bz[0])]
            d = func.value(*xyz[:funcDim])
            outside += d is None and num.GetBinContent(c) != 0
            zero += d == 0
            num.SetBinError(c, num.GetBinError(c) / abs(d) if d else 0.0)
            num.SetBinContent(c, num.GetBinContent(c) / d if d else 0.0)
        num.SetCanExtend(canExtend)
    if outside:
        exp.warn(f"{outside} bins of {exp.num} lie outside the range of function {exp.den}")
    if zero:
        exp.warn(f"Function {exp.den} is zero at {zero} bin{'s' if zero != 1 else ''} of {exp.num}: the ratio is set to zero there")
    if binomial:
        exp.warn(f"Binomial errors are not supported for the division of {exp.num} by function {exp.den}")
    return num


def divide_by_function_graph(numObj, func, binomial, exp):
    """a graph by a function: points outside its range and where it is zero left out (the latter reported)"""
    v = graph_values(numObj)
    keep = [i for i, x in enumerate(v["x"]) if func.inside(x)]
    if len(keep) < len(v["x"]):
        exp.warn(f"{len(v['x']) - len(keep)} points of {exp.num} lie outside the range of function {exp.den}")
    zero = sum(1 for i in keep if func.value(v["x"][i]) == 0)
    if zero:
        exp.warn(f"Function {exp.den} is zero at {zero} point{'s' if zero != 1 else ''} of {exp.num}: they are left out of the ratio")
    keep = [i for i in keep if func.value(v["x"][i])]
    out = {k: [values[i] for i in keep] for k, values in v.items()}
    for n, i in enumerate(keep):
        d = func.value(v["x"][i])
        out["y"][n] = v["y"][i] / d
        swap = d < 0 and "ErrorYlow" in v and not numObj.GetEY()
        for k in [k for k in v if k.startswith(("ErrorY", "ey"))]:
            out[k][n] = v[k][i] / abs(d)
        for k in [k for k in ("EXlowd", "EXhighd") if k in v]:  # bent x error bars displaced along y with the values
            out[k][n] = v[k][i] / d
        if swap:
            for low, high in [("ErrorYlow", "ErrorYhigh"), ("EYlowd", "EYhighd")] + [(f"ey{d}low", f"ey{d}high") for d in range(numObj.GetNYErrors() if numObj.InheritsFrom("TGraphMultiErrors") else 0)]:
                if low in out:
                    out[low][n], out[high][n] = out[high][n], out[low][n]
    if binomial:
        exp.warn(f"Binomial errors are not supported for the division of {exp.num} by function {exp.den}")
    return out


def input_range(obj):
    """the x range an input covers as denominator: a histogram its axis, a graph its finite points with their x errors (as read, before
    drawing removes x errors)"""
    if obj.InheritsFrom("TEfficiency"):
        with quiet(ROOT.kError):  # ROOT's note that weighted events take the normal approximation
            obj = obj.CreateGraph() if obj.GetDimension() == 1 else obj.GetTotalHistogram()
    if not obj:
        return None
    if obj.InheritsFrom("THnBase"):
        return (obj.GetAxis(0).GetXmin(), obj.GetAxis(0).GetXmax())
    if obj.InheritsFrom("TH1"):
        return (obj.GetXaxis().GetXmin(), obj.GetXaxis().GetXmax())
    if not obj.InheritsFrom("TGraph") or obj.InheritsFrom("TGraph2D"):
        return None
    points = sorted((obj.GetPointX(i), max(0.0, obj.GetErrorXlow(i)), max(0.0, obj.GetErrorXhigh(i))) for i in range(obj.GetN()) if all(math.isfinite(v) for v in (obj.GetPointX(i), obj.GetPointY(i), obj.GetErrorYlow(i), obj.GetErrorYhigh(i))))
    return (points[0][0] - points[0][1], points[-1][0] + points[-1][2]) if points else None


class Func:
    """a function as divisor or numerator: its value and whether a point is inside its range (a formula of the plot definition has none)"""

    def __init__(self, kind, variant, obj, evaluate=None):
        self.formula = "formula" in DATA_KINDS[kind][2]
        self.obj = obj if not self.formula else {1: ROOT.TF1, 2: ROOT.TF2}[DATA_KINDS[kind][0]](f"f_{kind}_{variant}", formula(kind, variant))
        self.evaluate = evaluate or (lambda *x: self.obj.Eval(*x))  # exact values of a function drawn as samples (modified)

    def inside(self, *x):
        if self.formula:
            return True
        lows = [getattr(self.obj, f"Get{a}min")() for a in "XYZ"[: len(x)]]
        highs = [getattr(self.obj, f"Get{a}max")() for a in "XYZ"[: len(x)]]
        return all(lo <= c <= hi for c, lo, hi in zip(x, lows, highs))

    def value(self, *x):
        return self.evaluate(*x) if self.inside(*x) else None

    def __call__(self, x):
        return self.evaluate(x)


def stand_in(kind, variant, inputs):
    """an empty graph is not drawn alone (see frames/robust_frames.py): the input instead (no points either), of inputs[variant][kind]"""
    dim, cls, _ = DATA_KINDS[kind]
    if variant != "empty" or not (cls.startswith("TGraph") or (cls == "TEfficiency" and dim == 1)):
        return None
    return ROOT.TGraphAsymmErrors() if cls == "TEfficiency" else inputs[variant][kind]


def auto_axis(values, integer, nBins):
    """the automatic binning of the finite values (util/Binning.h: 1% beyond both ends, bins of whole-number width for integers)"""
    finite = values[np.isfinite(values)]
    lo, hi = (float(finite.min()), float(finite.max())) if len(finite) else (math.inf, -math.inf)
    if integer and lo <= hi:
        nValues = round(hi) - round(lo) + 1.0
        width = math.ceil(nValues / max(nBins, 1))
        n = math.ceil(nValues / width)
        low = round(lo) - 0.5
        return n, low, max(low + n * width, math.nextafter(hi, math.inf))
    if not lo <= hi:
        return nBins, 0.0, 1.0
    pad = 0.01 * ((hi - lo) if hi > lo else max(abs(hi), 1.0))
    return nBins, lo - pad, max(hi + pad, math.nextafter(hi, math.inf))


def message_name(kind, variant="normal", source=None, label=None):
    """the name of data of a kind in messages: name:source (by default the source Project.inputs makes for the variant), a formula of
    the plot definition by itself, points of the plot definition by their legend label or else their number and x range"""
    if "formula" in DATA_KINDS[kind][2]:
        return formula(kind, variant)
    if "given" in DATA_KINDS[kind][2]:
        if label:
            return f"points '{label}'"
        xs, _ = given_points(variant)
        return f"points ({len(xs)} at x = {number_text(xs[0])} to {number_text(xs[-1])})"
    return f"{kind}:{source or source_of(variant)}"


def match_messages(lines, expected, keyed):
    """the expected messages not given, the messages not expected"""

    def fits(e, line):
        return (re.search(re.escape(e[0]) + "(?![0-9])", line) and e[1] in line) if keyed else e in line

    unmatched, unexpected = list(expected), []
    for line in lines:
        hit = next((e for e in unmatched if fits(e, line)), None)
        if hit is None:
            unexpected.append(line)
        else:
            unmatched.remove(hit)
    return unmatched, unexpected


def first_five(items):
    """the first five items for a message, and how many more"""
    return " | ".join(str(x) for x in items[:5]) + (f" (+{len(items) - 5})" if len(items) > 5 else "")

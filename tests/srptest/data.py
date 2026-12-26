"""The inputs of the tests: data of every kind and variant, tables, colours, multi-panel layouts and drawing options."""

import functools
import math
import os
import re

import numpy as np

from .framework import SOURCE, ROOT, S, own, quiet


# ---------------------------------------------------------------------------------------------
# data of every kind
# ---------------------------------------------------------------------------------------------
# Every kind of data SciRooPlot draws, by kind: (dimension of the drawn data, class, properties). The data covers 1 to 10 on every axis
# (-4 to 5 in the variant crossing) with positive values (usable on log axes): about 1 to 10 for 1d data, products of those for 2d and 3d data, about 0.1 to 0.8 for
# efficiencies. Properties: binned (a histogram: the frame shows whole bins), polar (drawn in a polar grid, no cartesian frame), formula
# (a function of the plot definition, no input object), given (points of the plot definition, AddPoints: no input object; data_objects
# gives the graph they make, as reference), cpp (a function of compiled C++ code: stored as values sampled over its range),
# labels (alphanumeric bin labels on x: hist_labels is hist with a word for every bin),
# projected (an n-dimensional histogram, drawn as its projection onto the first axis, or the first two), polygons (bins that are
# polygons: the axes have no bins, a frame ends where it is asked to as for graphs).
# hist_noerrors is a histogram whose errors are all zero, hist_counts one filled without weights (no Sumw2: its errors are the square
# roots of the contents), profile_spread a profile whose errors are the spread of its entries (error option s), efficiency_weighted an
# efficiency of weighted events (SetUseWeightedEvents).
# A test takes its kinds from these tables, so a kind added here is covered everywhere.
DATA_KINDS = {
    "hist": (1, "TH1D", {"binned"}),
    "hist_var": (1, "TH1D", {"binned"}),
    "hist_noerrors": (1, "TH1D", {"binned"}),
    "hist_counts": (1, "TH1D", {"binned"}),
    "hist_poisson": (1, "TH1D", {"binned"}),
    "hist_labels": (1, "TH1D", {"binned", "labels"}),
    "profile": (1, "TProfile", {"binned"}),
    "profile_spread": (1, "TProfile", {"binned"}),
    "efficiency": (1, "TEfficiency", {"binned"}),
    "efficiency_weighted": (1, "TEfficiency", {"binned"}),
    "thn": (1, "THnD", {"binned", "projected"}),
    "thn_sparse": (1, "THnSparseD", {"binned", "projected"}),
    "graph": (1, "TGraph", set()),
    "graph_errors": (1, "TGraphErrors", set()),
    "graph_asymm": (1, "TGraphAsymmErrors", set()),
    "graph_bent": (1, "TGraphBentErrors", set()),
    "graph_multi": (1, "TGraphMultiErrors", set()),
    "graph_polar": (1, "TGraphPolar", {"polar"}),
    "points": (1, "TGraph", {"given"}),
    "tf1": (1, "TF1", set()),
    "tf1_cpp": (1, "TF1", {"cpp"}),
    "function": (1, "TF1", {"formula"}),
    "hist2d": (2, "TH2D", {"binned"}),
    "profile2d": (2, "TProfile2D", {"binned"}),
    "hist2poly": (2, "TH2Poly", {"binned", "polygons"}),
    "efficiency2d": (2, "TEfficiency", {"binned"}),
    "thn_sparse2d": (2, "THnSparseD", {"binned", "projected"}),
    "thn2d": (2, "THnD", {"binned", "projected"}),
    "hist2d_var": (2, "TH2D", {"binned"}),
    "graph2d": (2, "TGraph2D", set()),
    "graph2d_errors": (2, "TGraph2DErrors", set()),
    "graph2d_asymm": (2, "TGraph2DAsymmErrors", set()),
    "tf2": (2, "TF2", set()),
    "tf2_cpp": (2, "TF2", {"cpp"}),
    "function2d": (2, "TF2", {"formula"}),
    "hist3d": (3, "TH3D", {"binned"}),
    "hist3d_var": (3, "TH3D", {"binned"}),
    "profile3d": (3, "TProfile3D", {"binned"}),
    "tf3": (3, "TF3", set()),
    "tf3_cpp": (3, "TF3", {"cpp"}),
}
DATA_1D = tuple(k for k, (dim, _, props) in DATA_KINDS.items() if dim == 1 and "polar" not in props)  # cartesian 1d frames
DATA_POLAR = tuple(k for k, (_, _, props) in DATA_KINDS.items() if "polar" in props)
DATA_2D = tuple(k for k, (dim, _, _) in DATA_KINDS.items() if dim == 2)
DATA_3D = tuple(k for k, (dim, _, _) in DATA_KINDS.items() if dim == 3)
HISTS = tuple(k for k, (_, _, props) in DATA_KINDS.items() if "binned" in props)
BINNED_AXES = tuple(k for k in HISTS if "polygons" not in DATA_KINDS[k][2])  # frames ending at bin edges
FUNCTIONS = tuple(k for k, (_, cls, _) in DATA_KINDS.items() if cls.startswith("TF"))
FORMULAS = {"function": "1 + (x - 1) * (1 - 0.3 * ((x - 5.5) / 4.5)^2)"}

# Variants of the data of every kind, for robustness: values crossing zero (negative), one NaN or infinite value (nan, inf), all values
# zero (zeros), no entries or points at all (empty), a single filled bin or point (single), values near the largest float (huge),
# graph points in shuffled order (unsorted), histograms with large underflow and overflow contents (overflow), functions sampled with
# few or many points (coarse, fine), coordinates from -4 to 5 on every axis with the values of normal (crossing: bins and points at and
# below zero, for log axes), every value 3 (constant: a flat map, an efficiency of one value), a 1d function NaN below x = 4
# (undefined: sqrt of a negative number). A TEfficiency counts events: it has no negative, NaN, infinite, huge or overflow variant. Polar
# graphs have no crossing variant (their coordinates are angles).
VARIANTS = ("normal", "negative", "nan", "inf", "zeros", "empty", "single", "huge", "unsorted", "overflow", "coarse", "fine", "crossing", "constant", "undefined")
COUNTS_VARIANTS = ("normal", "zeros", "empty", "single", "crossing", "constant")
FUNCTION_VARIANTS = ("normal", "negative", "zeros", "coarse", "fine", "crossing", "constant", "undefined")
CROSSING_SHIFT = -5.0  # the shift of every coordinate in the variant crossing
NPX = {"normal": 100, "coarse": 5, "fine": 10000}  # points of a function per axis, at most NPX_MAX in 2d and 3d (memory of the stored samples)
NPX_MAX = {1: 10000, 2: 200, 3: 20}


def has_variant(kind, variant):
    _, cls, props = DATA_KINDS[kind]
    if variant == "crossing" and "polar" in props:
        return False
    if variant == "undefined":
        return cls == "TF1"
    if variant == "empty" and "given" in props:  # AddPoints needs at least one point
        return False

    if cls == "TEfficiency" or kind == "hist_poisson":
        return variant in COUNTS_VARIANTS
    if cls.startswith("TF"):
        return variant in FUNCTION_VARIANTS and not ("formula" in props and variant in NPX and variant != "normal")
    if variant in ("coarse", "fine"):
        return False
    if variant == "unsorted":
        return "binned" not in props
    if variant == "overflow":
        return "binned" in props
    return True


def _value(x):
    return 1.0 + (x - 1.0) * (1.0 - 0.3 * ((x - 5.5) / 4.5) ** 2)


def formula(kind, variant="normal"):
    """the formula of a function kind in a variant"""
    dim = DATA_KINDS[kind][0]
    base = {1: FORMULAS["function"], 2: "x * y", 3: "x * y * z - 60"}[dim]  # (3d functions are drawn where they are zero)
    if variant == "crossing":
        return re.sub(r"\b([xyz])\b", rf"(\1 + {-CROSSING_SHIFT:g})", base)
    variants = {"negative": f"({base}) - {5**dim}", "zeros": f"0 * {' * '.join('xyz'[:dim])}", "constant": f"3 + 0 * {' * '.join('xyz'[:dim])}"}
    if dim == 1:
        variants["undefined"] = f"({base}) * sqrt(x - 4) / sqrt(x - 4)"
    return variants.get(variant, base)


def variant_warnings(kind, variant):
    """the warnings data of a kind in a variant gives where it is drawn, as (data name, fragment): a function NaN in part of its range,
    a 3d function that is zero nowhere"""
    if variant == "undefined":
        return [(f"Function {formula(kind, variant)} " if "formula" in DATA_KINDS[kind][2] else f"Function {kind}:", "is NaN in ")]
    if variant == "constant" and DATA_KINDS[kind][1] == "TF3":
        return [(f"Function {kind}:", "is zero nowhere in the ranges of the axes")]
    return []


def axis_range(variant="normal"):
    """the range the data of a variant covers on every axis"""
    shift = CROSSING_SHIFT if variant == "crossing" else 0.0
    return (1.0 + shift, 10.0 + shift)


def _declare():
    """C++ makers for what PyROOT cannot build: TH2Poly bins (AddBin with numbers fails in a pythonization) and compiled functions"""
    if hasattr(ROOT, "srptest_poly"):
        return
    code = """
    TH2Poly* srptest_poly(double shift) {
      auto* h = new TH2Poly("hist2poly", "", 1. + shift, 10. + shift, 1. + shift, 10. + shift);
      for (int i = 0; i < 9; ++i)
        for (int j = 0; j < 9; ++j) h->AddBin(1. + shift + i, 1. + shift + j, 2. + shift + i, 2. + shift + j);
      return h;
    }
    double srptest_value(double x) { return 1. + (x - 1.) * (1. - 0.3 * std::pow((x - 5.5) / 4.5, 2)); }
    double srptest_f1_constant(double*, double*) { return 3.; }
    double srptest_f2_constant(double*, double*) { return 3.; }
    double srptest_f3_constant(double*, double*) { return 3.; }
    double srptest_f1_undefined(double* x, double*) { return srptest_value(x[0]) * std::sqrt(x[0] - 4.) / std::sqrt(x[0] - 4.); }
    """
    for variant, shift, scale, d in (("normal", 0, 1, 0), ("negative", 1, 1, 0), ("zeros", 0, 0, 0), ("crossing", 0, 1, -CROSSING_SHIFT)):
        code += f"""
    double srptest_f1_{variant}(double* x, double*) {{ return {scale} * (srptest_value(x[0] + {d}) - {shift} * 5.); }}
    double srptest_f2_{variant}(double* x, double*) {{ return {scale} * ((x[0] + {d}) * (x[1] + {d}) - {shift} * 25.); }}
    double srptest_f3_{variant}(double* x, double*) {{ return {scale} * ((x[0] + {d}) * (x[1] + {d}) * (x[2] + {d}) - 60. - {shift} * 125.); }}"""
    ROOT.gInterpreter.Declare(code)


def sized(cls, n):
    """a graph of n points: cls(0) may be taken as the constructor from a null histogram (cppyy picks the overload)"""
    graph = cls()
    graph.Set(n)
    return graph


def data_objects(variant="normal"):
    """one object of every data kind that has the variant (see VARIANTS), by kind; the formula kinds need none"""
    _declare()
    special = 3  # the item of every object that gets the NaN or infinite value, or stays filled in the single variant
    d = CROSSING_SHIFT if variant == "crossing" else 0.0  # the shift of every coordinate
    lo, hi = axis_range(variant)

    def value(index, *coords):
        """the value of item index (in fill order) at coords"""
        v = 1e35 if variant == "huge" else 1.0  # ROOT finds minima and maxima of histograms only below the largest float (3.4e38)
        for c in coords:
            v *= _value(c - d)
        if variant == "negative":
            v -= 5.0 ** len(coords)
        elif variant == "zeros":
            v = 0.0
        elif variant == "constant":
            v = 3.0
        elif variant in ("nan", "inf") and index == special:
            v = float(variant)
        return v

    def keep(index):
        """whether item index is filled"""
        return variant != "empty" and (variant != "single" or index == special)

    def order(items):
        """the order the points of a graph are set in"""
        return sorted(items, key=lambda item: (7 * item[0]) % len(items)) if variant == "unsorted" else items

    outside = 1e6 if variant == "overflow" else 0.0  # content of the underflow and overflow bins

    h = ROOT.TH1D("hist", "", 18, lo, hi)
    hn = ROOT.TH1D("hist_noerrors", "", 18, lo, hi)
    hc = ROOT.TH1D("hist_counts", "", 18, lo, hi)
    edges = ROOT.std.vector("double")([e + d for e in (1.0, 1.2, 1.5, 2.0, 2.7, 3.5, 4.5, 6.0, 7.5, 9.0, 10.0)])
    hv = ROOT.TH1D("hist_var", "", edges.size() - 1, edges.data())
    p = ROOT.TProfile("profile", "", 18, lo, hi)
    ps = ROOT.TProfile("profile_spread", "", 18, lo, hi)
    ps.SetErrorOption("s")
    for hist in (h, hv):
        for b in range(1, hist.GetNbinsX() + 1):
            if keep(b - 1):
                hist.SetBinContent(b, value(b - 1, hist.GetBinCenter(b)))
                hist.SetBinError(b, abs(0.1 * value(b - 1, hist.GetBinCenter(b))))
        hist.SetBinContent(0, outside)
        hist.SetBinContent(hist.GetNbinsX() + 1, outside)
        hist.SetEntries(sum(keep(b) for b in range(hist.GetNbinsX())))
    hn.Sumw2()
    for hist in (hn, hc):
        for b in range(1, hist.GetNbinsX() + 1):
            if keep(b - 1):
                hist.SetBinContent(b, value(b - 1, hist.GetBinCenter(b)))
        hist.SetBinContent(0, outside)
        hist.SetBinContent(hist.GetNbinsX() + 1, outside)
    for prof in (p, ps):
        for b in range(1, prof.GetNbinsX() + 1):
            if keep(b - 1):
                x = prof.GetBinCenter(b)
                prof.Fill(x, 0.9 * value(b - 1, x))
                prof.Fill(x, 1.1 * value(b - 1, x))
        if outside:
            prof.Fill(0.0, outside)
            prof.Fill(11.0, outside)
    nBins = np.array([18, 3, 3], dtype=np.int32)
    low, high = np.array([lo, 0.0, 0.0]), np.array([hi, 3.0, 3.0])
    thn = ROOT.THnD("thn", "", 2, nBins[:2], low[:2], high[:2])
    sparse = ROOT.THnSparseD("thn_sparse", "", 2, nBins[:2], low[:2], high[:2], 16384)
    sparse2 = ROOT.THnSparseD("thn_sparse2d", "", 3, np.array([18, 18, 3], dtype=np.int32), np.array([lo, lo, 0.0]), np.array([hi, hi, 3.0]), 16384)
    thn2 = ROOT.THnD("thn2d", "", 3, np.array([18, 18, 3], dtype=np.int32), np.array([lo, lo, 0.0]), np.array([hi, hi, 3.0]))
    for b in range(18):
        x = lo + 0.25 + 0.5 * b
        for nd in (thn, sparse):
            if keep(b):
                nd.Fill(np.array([x, 1.5]), value(b, x))
        for c in range(18):
            y = lo + 0.25 + 0.5 * c
            if keep(18 * b + c):
                for nd in (sparse2, thn2):
                    nd.Fill(np.array([x, y, 1.5]), value(18 * b + c, x, y))
    if outside:
        for nd, coords in ((thn, ([0.0, 1.5], [11.0, 1.5])), (sparse, ([0.0, 1.5], [11.0, 1.5])), (sparse2, ([0.0, 5.0, 1.5], [11.0, 5.0, 1.5])), (thn2, ([0.0, 5.0, 1.5], [11.0, 5.0, 1.5]))):
            for c in coords:
                nd.Fill(np.array(c), outside)
    xs = [lo + 0.5 * i for i in range(19)]
    kept = order([(i, x) for i, x in enumerate(xs) if keep(i)])
    g, ge, ga, gb, gp = (sized(cls, len(kept)) for cls in (ROOT.TGraph, ROOT.TGraphErrors, ROOT.TGraphAsymmErrors, ROOT.TGraphBentErrors, ROOT.TGraphPolar))
    gm = ROOT.TGraphMultiErrors("graph_multi", "", len(kept), 2)
    for n, (i, x) in enumerate(kept):
        y = value(i, x)
        for graph in (g, ge, ga, gb, gm):
            graph.SetPoint(n, x, y)
        ge.SetPointError(n, 0.2, abs(0.1 * y))
        ga.SetPointError(n, 0.2, 0.2, abs(0.05 * y), abs(0.15 * y))
        gb.SetPointError(n, 0.1, 0.3, abs(0.15 * y), abs(0.05 * y), 0.1, -0.1, -0.05, 0.05)  # the x errors bent in y, the y errors in x
        gm.SetPointEX(n, 0.2, 0.2)
        gm.SetPointEY(n, 0, abs(0.05 * y), abs(0.05 * y))
        gm.SetPointEY(n, 1, abs(0.1 * y), abs(0.1 * y))
        gp.SetPoint(n, 2 * ROOT.TMath.Pi() * i / len(xs), y)
    total = ROOT.TH1D("total", "", 18, lo, hi)
    passed = ROOT.TH1D("passed", "", 18, lo, hi)
    total2 = ROOT.TH2D("total2", "", 9, lo, hi, 9, lo, hi)
    passed2 = ROOT.TH2D("passed2", "", 9, lo, hi, 9, lo, hi)
    for b in range(1, 19):
        if keep(b - 1):
            total.SetBinContent(b, 100)
            passed.SetBinContent(b, {"zeros": 0, "constant": 30}.get(variant, round(8 * _value(total.GetBinCenter(b) - d))))
    for i in range(1, 10):
        for j in range(1, 10):
            if keep(9 * (i - 1) + j - 1):
                total2.SetBinContent(i, j, 100)
                passed2.SetBinContent(i, j, {"zeros": 0, "constant": 30}.get(variant, round(4 * (_value(i + 0.5) + _value(j + 0.5)))))
    eff = ROOT.TEfficiency(passed, total)
    eff2 = ROOT.TEfficiency(passed2, total2)
    # weighted events: each bin of total holds 20 events of weights 0.5 to 2.4, passed those of them a fraction of the normal efficiency
    totalW, passedW = ROOT.TH1D("total_w", "", 18, lo, hi), ROOT.TH1D("passed_w", "", 18, lo, hi)
    totalW.Sumw2()
    passedW.Sumw2()
    for b in range(1, 19):
        if keep(b - 1):
            x = totalW.GetBinCenter(b)
            fraction = {"zeros": 0.0, "constant": 0.3}.get(variant, 0.08 * _value(x - d))
            for k in range(20):
                totalW.Fill(x, 0.5 + 0.1 * k)
                if k < round(20 * fraction):
                    passedW.Fill(x, 0.5 + 0.1 * k)
    with quiet():  # ROOT's info that the histograms hold weights
        effW = ROOT.TEfficiency(passedW, totalW)
        effW.SetUseWeightedEvents()
    h2 = ROOT.TH2D("hist2d", "", 18, lo, hi, 18, lo, hi)
    p2 = ROOT.TProfile2D("profile2d", "", 18, lo, hi, 18, lo, hi)
    for i in range(1, 19):
        for j in range(1, 19):
            index = 18 * (i - 1) + j - 1
            if keep(index):
                x, y = h2.GetXaxis().GetBinCenter(i), h2.GetYaxis().GetBinCenter(j)
                h2.SetBinContent(i, j, value(index, x, y))
                p2.Fill(x, y, 0.9 * value(index, x, y))
                p2.Fill(x, y, 1.1 * value(index, x, y))
    h2.SetEntries(sum(keep(n) for n in range(18 * 18)))
    nv = edges.size() - 1
    h2v = ROOT.TH2D("hist2d_var", "", nv, edges.data(), nv, edges.data())
    h3v = ROOT.TH3D("hist3d_var", "", nv, edges.data(), nv, edges.data(), nv, edges.data())
    for i in range(1, nv + 1):
        for j in range(1, nv + 1):
            x, y = h2v.GetXaxis().GetBinCenter(i), h2v.GetYaxis().GetBinCenter(j)
            if keep(nv * (i - 1) + j - 1):
                h2v.SetBinContent(i, j, value(nv * (i - 1) + j - 1, x, y))
                h2v.SetBinError(i, j, abs(0.1 * value(nv * (i - 1) + j - 1, x, y)))
            for k in range(1, nv + 1):
                index = nv * nv * (i - 1) + nv * (j - 1) + k - 1
                if keep(index):
                    z = h3v.GetZaxis().GetBinCenter(k)
                    h3v.SetBinContent(i, j, k, value(index, x, y, z))
    h2v.SetEntries(sum(keep(n) for n in range(nv * nv)))
    h3v.SetEntries(sum(keep(n) for n in range(nv**3)))
    poly = ROOT.srptest_poly(d)
    for i in range(9):
        for j in range(9):
            if keep(9 * i + j):
                poly.SetBinContent(1 + 9 * i + j, value(9 * i + j, lo + 0.5 + i, lo + 0.5 + j))
    h3 = ROOT.TH3D("hist3d", "", 9, lo, hi, 9, lo, hi, 9, lo, hi)
    p3 = ROOT.TProfile3D("profile3d", "", 9, lo, hi, 9, lo, hi, 9, lo, hi)
    for i in range(1, 10):
        for j in range(1, 10):
            for k in range(1, 10):
                index = 81 * (i - 1) + 9 * (j - 1) + k - 1
                x, y, z = (lo - 0.5 + n for n in (i, j, k))
                if keep(index):
                    h3.SetBinContent(i, j, k, value(index, x, y, z))
                    p3.Fill(x, y, z, value(index, x, y, z))
    h3.SetEntries(sum(keep(n) for n in range(9**3)))
    if outside:
        for hist in (h2, p2, poly, h2v):
            hist.Fill(0.0, 5.0, outside)
            hist.Fill(11.0, 5.0, outside)
        for hist in (h3, p3, h3v):
            hist.Fill(0.0, 5.0, 5.0, outside)
            hist.Fill(11.0, 5.0, 5.0, outside)
    points = order([(n, lo + (n % 10), lo + (n // 10)) for n in range(100) if keep(n)])
    g2, g2e, g2a = sized(ROOT.TGraph2D, len(points)), sized(ROOT.TGraph2DErrors, len(points)), sized(ROOT.TGraph2DAsymmErrors, len(points))
    for m, (n, x, y) in enumerate(points):
        for graph in (g2, g2e, g2a):
            graph.SetPoint(m, x, y, value(n, x, y))
        g2e.SetPointError(m, 0.1, 0.1, abs(0.1 * value(n, x, y)))
        g2a.SetPointError(m, 0.1, 0.2, 0.2, 0.1, abs(0.05 * value(n, x, y)), abs(0.15 * value(n, x, y)))
    for graph, name in ((g2, "graph2d"), (g2e, "graph2d_errors"), (g2a, "graph2d_asymm")):
        graph.SetName(name)
    hpo = hc.Clone("hist_poisson")  # counts with Poisson errors (asymmetric, also for empty bins)
    hpo.SetBinErrorOption(ROOT.TH1.kPoisson)
    hl = h.Clone("hist_labels")
    for b in range(1, hl.GetNbinsX() + 1):
        hl.GetXaxis().SetBinLabel(b, f"bin {chr(ord('a') + b - 1)}")
    objects = {"hist": h, "hist_labels": hl, "hist_noerrors": hn, "hist_counts": hc, "hist_poisson": hpo, "hist_var": hv, "profile": p, "profile_spread": ps, "efficiency": eff, "efficiency_weighted": effW}
    objects.update({"thn": thn, "thn_sparse": sparse, "graph": g, "graph_errors": ge, "graph_asymm": ga, "graph_bent": gb, "graph_multi": gm, "graph_polar": gp})
    objects["points"] = g.Clone("points")  # the graph the points of the plot definition make (the points of graph)
    objects.update({"hist2d": h2, "hist2d_var": h2v, "profile2d": p2, "hist2poly": poly, "efficiency2d": eff2, "thn_sparse2d": sparse2, "thn2d": thn2})
    objects.update({"graph2d": g2, "graph2d_errors": g2e, "graph2d_asymm": g2a, "hist3d": h3, "hist3d_var": h3v, "profile3d": p3})
    if variant in FUNCTION_VARIANTS:
        npx = NPX.get(variant, NPX["normal"])
        cpp = variant if variant in ("negative", "zeros", "crossing", "constant", "undefined") else "normal"
        cpp2 = "normal" if variant == "undefined" else cpp  # undefined is a 1d variant
        functions = {
            "tf1": ROOT.TF1("tf1", formula("tf1", variant), lo, hi),
            "tf2": ROOT.TF2("tf2", formula("tf2", variant), lo, hi, lo, hi),
            "tf3": ROOT.TF3("tf3", formula("tf3", variant), lo, hi, lo, hi, lo, hi),
            "tf1_cpp": ROOT.TF1("tf1_cpp", getattr(ROOT, f"srptest_f1_{cpp}"), lo, hi, 0),
            "tf2_cpp": ROOT.TF2("tf2_cpp", getattr(ROOT, f"srptest_f2_{cpp2}"), lo, hi, lo, hi, 0),
            "tf3_cpp": ROOT.TF3("tf3_cpp", getattr(ROOT, f"srptest_f3_{cpp2}"), lo, hi, lo, hi, lo, hi, 0),
        }
        for name, func in functions.items():
            dim = DATA_KINDS[name][0]
            n = min(npx, NPX_MAX[dim])
            func.SetNpx(n)
            if dim > 1:
                func.SetNpy(n)
            if dim > 2:
                func.SetNpz(n)
        objects.update(functions)
    objects = {kind: obj for kind, obj in objects.items() if has_variant(kind, variant)}
    for kind, obj in objects.items():
        obj.SetName(kind)  # the name it is found by when handed over in memory (in a file it is the key's)
        ROOT.SetOwnership(obj, False)
    return objects


def write_objects(path, objects):
    """writes objects (a dict name: object) into a ROOT file"""
    f = ROOT.TFile(path, "RECREATE")
    for name, obj in objects.items():
        obj.Write(name)
    f.Close()


def one_bin(name, content, owned=True):
    """a histogram of 4 bins from 0 to 4 with a content in its first bin (kept alive for ROOT containers, unless owned is False)"""
    h = ROOT.TH1D(name, "", 4, 0.0, 4.0)
    h.SetBinContent(1, content)
    return own(h) if owned else h


def given_indices(graph):
    """the numbers of the points of a drawn graph that were given (an error band may get 19 points between each two of them)"""
    return range(0, graph.GetN(), 20 if graph.TestBit(1 << 22) else 1)


def points_of(graph):
    """the given points of a graph as (x, y)"""
    return [(graph.GetPointX(i), graph.GetPointY(i)) for i in given_indices(graph)]


def collection(kind, name):
    """an empty in-memory container of a class (TList, THashList, TObjArray, TOrdCollection, TSortedList, THashTable, TFolder, TMap) and a name"""
    if kind == "TFolder":
        return own(ROOT.TFolder(name, ""))
    obj = own(getattr(ROOT, kind)())
    obj.SetName(name)
    return obj


def put(container, obj):
    """adds obj to an in-memory container (a map under a key of the object's name)"""
    if container.InheritsFrom("TMap"):
        container.Add(own(ROOT.TObjString(obj.GetName())), obj)
    else:
        container.Add(obj)


# ---------------------------------------------------------------------------------------------
# tables: the same columns as tree, RNTuple or CSV file
# ---------------------------------------------------------------------------------------------
class Texts(list):
    """a column of strings (std::string; in a CSV file the text)"""


class CStrings(list):
    """a column of C strings (a leaf of type C, as Branch("s", buffer, "s/C") or uproot write them; trees only)"""


class Vectors(list):
    """a column of collections (std::vector<float>, one sequence per row; trees and RNTuples only)"""


# the leaf type of a numpy type, and the C++ type of an RNTuple field
LEAF_TYPES = {"float64": "D", "float32": "F", "int8": "B", "uint8": "b", "int16": "S", "uint16": "s", "int32": "I", "uint32": "i", "int64": "L", "uint64": "l", "bool": "O"}


def _declare_tables():
    if hasattr(ROOT, "srptest_columns"):
        return
    ROOT.gInterpreter.Declare(r"""
    #include <ROOT/RNTupleModel.hxx>
    #include <ROOT/RNTupleWriter.hxx>
    struct srptest_columns {
      struct column_t { std::string name; char type; std::vector<double> values; std::vector<std::string> texts; std::vector<std::size_t> offsets; };
      struct buffer_t { double D; float F; Char_t B; UChar_t b; Short_t S; UShort_t s; Int_t I; UInt_t i; Long64_t L; ULong64_t l; bool O; std::string str; char cstr[64]; std::vector<float> vec; };
      std::vector<column_t> columns;
      void Numbers(const char* name, char type, const double* v, std::size_t n) { columns.push_back({name, type, std::vector<double>(v, v + n), {}, {}}); }
      void Texts(const char* name, char type, const std::vector<std::string>& t) { columns.push_back({name, type, {}, t, {}}); }
      void Vectors(const char* name, const double* flat, const std::vector<std::size_t>& offsets) { columns.push_back({name, 'V', std::vector<double>(flat, flat + offsets.back()), {}, offsets}); }
      void Set(const column_t& c, buffer_t& b, std::size_t k) {
        double v = (c.values.empty() || c.type == 'V') ? 0. : c.values[k];
        switch (c.type) {
          case 'D': b.D = v; break; case 'F': b.F = v; break; case 'B': b.B = v; break; case 'b': b.b = v; break;
          case 'S': b.S = v; break; case 's': b.s = v; break; case 'I': b.I = v; break; case 'i': b.i = v; break;
          case 'L': b.L = v; break; case 'l': b.l = v; break; case 'O': b.O = v; break;
          case 'T': b.str = c.texts[k]; break;
          case 'C': std::strncpy(b.cstr, c.texts[k].c_str(), 63); b.cstr[63] = 0; break;
          case 'V': b.vec.assign(c.values.begin() + c.offsets[k], c.values.begin() + c.offsets[k + 1]); break;
        }
      }
      TDirectory* Folder(TFile& f, const char* folder) {
        if (!folder[0]) return &f;
        return f.GetDirectory(folder) ? f.GetDirectory(folder) : f.mkdir(folder, "", true);
      }
      void WriteTree(const char* path, const char* folder, const char* name, std::size_t begin, std::size_t end) {
        TFile f(path, "UPDATE");
        Folder(f, folder)->cd();
        TTree t(name, name);
        std::deque<buffer_t> buffers(columns.size());
        for (std::size_t i = 0; i < columns.size(); ++i) {
          auto& c = columns[i]; auto& b = buffers[i]; const std::string leaf = c.name + "/" + c.type;
          switch (c.type) {
            case 'D': t.Branch(c.name.c_str(), &b.D, leaf.c_str()); break; case 'F': t.Branch(c.name.c_str(), &b.F, leaf.c_str()); break;
            case 'B': t.Branch(c.name.c_str(), &b.B, leaf.c_str()); break; case 'b': t.Branch(c.name.c_str(), &b.b, leaf.c_str()); break;
            case 'S': t.Branch(c.name.c_str(), &b.S, leaf.c_str()); break; case 's': t.Branch(c.name.c_str(), &b.s, leaf.c_str()); break;
            case 'I': t.Branch(c.name.c_str(), &b.I, leaf.c_str()); break; case 'i': t.Branch(c.name.c_str(), &b.i, leaf.c_str()); break;
            case 'L': t.Branch(c.name.c_str(), &b.L, leaf.c_str()); break; case 'l': t.Branch(c.name.c_str(), &b.l, leaf.c_str()); break;
            case 'O': t.Branch(c.name.c_str(), &b.O, leaf.c_str()); break; case 'C': t.Branch(c.name.c_str(), b.cstr, leaf.c_str()); break;
            case 'T': t.Branch(c.name.c_str(), &b.str); break; case 'V': t.Branch(c.name.c_str(), &b.vec); break;
          }
        }
        for (std::size_t k = begin; k < end; ++k) {
          for (std::size_t i = 0; i < columns.size(); ++i) Set(columns[i], buffers[i], k);
          t.Fill();
        }
        t.Write();
      }
      template <typename T> std::function<void(std::size_t)> Field(ROOT::RNTupleModel& model, const column_t& c, T (buffer_t::*member)) {
        auto field = model.MakeField<T>(c.name);
        auto b = std::make_shared<buffer_t>();
        return [this, &c, field, b, member](std::size_t k) { Set(c, *b, k); *field = (*b).*member; };
      }
      void WriteNTuple(const char* path, const char* folder, const char* name, std::size_t begin, std::size_t end) {
        auto model = ROOT::RNTupleModel::Create();
        std::vector<std::function<void(std::size_t)>> setters;
        for (const auto& c : columns) {
          switch (c.type) {
            case 'D': setters.push_back(Field<double>(*model, c, &buffer_t::D)); break; case 'F': setters.push_back(Field<float>(*model, c, &buffer_t::F)); break;
            case 'B': setters.push_back(Field<std::int8_t>(*model, c, reinterpret_cast<std::int8_t buffer_t::*>(&buffer_t::B))); break;
            case 'b': setters.push_back(Field<std::uint8_t>(*model, c, &buffer_t::b)); break;
            case 'S': setters.push_back(Field<std::int16_t>(*model, c, &buffer_t::S)); break; case 's': setters.push_back(Field<std::uint16_t>(*model, c, &buffer_t::s)); break;
            case 'I': setters.push_back(Field<std::int32_t>(*model, c, &buffer_t::I)); break; case 'i': setters.push_back(Field<std::uint32_t>(*model, c, &buffer_t::i)); break;
            case 'L': setters.push_back(Field<std::int64_t>(*model, c, reinterpret_cast<std::int64_t buffer_t::*>(&buffer_t::L))); break;
            case 'l': setters.push_back(Field<std::uint64_t>(*model, c, reinterpret_cast<std::uint64_t buffer_t::*>(&buffer_t::l))); break;
            case 'O': setters.push_back(Field<bool>(*model, c, &buffer_t::O)); break; case 'T': setters.push_back(Field<std::string>(*model, c, &buffer_t::str)); break;
            case 'V': setters.push_back(Field<std::vector<float>>(*model, c, &buffer_t::vec)); break;
            default: throw std::invalid_argument("RNTuples have no C strings");
          }
        }
        TFile f(path, "UPDATE");
        auto writer = ROOT::RNTupleWriter::Append(std::move(model), name, *Folder(f, folder));
        for (std::size_t k = begin; k < end; ++k) {
          for (auto& set : setters) set(k);
          writer->Fill();
        }
      }
    };
    """)


def _columns(columns):
    _declare_tables()
    table = ROOT.srptest_columns()
    for name, values in columns.items():
        if isinstance(values, (Texts, CStrings)):
            table.Texts(name, "T" if isinstance(values, Texts) else "C", ROOT.std.vector["std::string"]([str(v) for v in values]))
        elif isinstance(values, Vectors):
            offsets = np.cumsum([0] + [len(v) for v in values]).astype(np.uint64)
            flat = np.concatenate([np.asarray(v, dtype=np.float64) for v in values] + [np.zeros(1)])
            table.Vectors(name, flat, ROOT.std.vector["std::size_t"](offsets.tolist()))
        else:
            array = np.asarray(values)
            buffer = np.ascontiguousarray(array if len(array) else np.zeros(1), dtype=np.float64)  # an empty one is no buffer for cppyy
            table.Numbers(name, LEAF_TYPES[array.dtype.name], buffer, len(array))
    return table


def write_tree(path, columns, name="t", folder="", rows=None, ntuple=False):
    """writes columns (a dict name: numpy array, Texts, CStrings or Vectors) as a tree (an RNTuple with ntuple) into a ROOT file, created if
    needed, into a folder of it; rows: the slice of rows to write (all by default). The type of a column is its numpy type."""
    table = _columns(columns)
    n = len(next(iter(columns.values())))
    begin, end, _ = (rows or slice(None)).indices(n)
    (table.WriteNTuple if ntuple else table.WriteTree)(path, folder, name, begin, end)


def write_csv(path, columns, rows=None, delimiter=","):
    """writes columns (a dict name: numpy array or Texts) as a table file with a header: numbers as Python writes them (they read back
    exactly), bools as true and false"""
    n = len(next(iter(columns.values())))

    def text(v):
        if isinstance(v, (bool, np.bool_)):
            return "true" if v else "false"
        return repr(float(v)) if isinstance(v, (float, np.floating)) else str(v)

    with open(path, "w") as f:
        f.write(delimiter.join(columns) + "\n")
        for k in range(n)[rows or slice(None)]:
            f.write(delimiter.join(text(values[k]) for values in columns.values()) + "\n")


_GIVEN = {}  # the points of the kinds given in the plot definition, by variant


def given_points(variant="normal"):
    """the points (x values, y values) of the data kinds given in the plot definition (AddPoints), in a variant"""
    if variant not in _GIVEN:
        graph = data_objects(variant)["points"]
        _GIVEN[variant] = ([graph.GetPointX(i) for i in range(graph.GetN())], [graph.GetPointY(i) for i in range(graph.GetN())])
    return _GIVEN[variant]


def number_text(v):
    """a number as SciRooPlot writes it into names (the shortest form that reads back exactly, without a trailing .0)"""
    text = repr(float(v))
    return text[:-2] if text.endswith(".0") else text


def points_name(variant="normal"):
    """the name AddPoints gives its points: their x and y values"""
    xs, ys = given_points(variant)
    return ",".join(map(number_text, xs)) + ";" + ",".join(map(number_text, ys))


def add_data(pad, kind, source="inputs", variant="normal"):
    """adds data of a kind (see data_objects) to a pad and returns it; source names the data source holding the variant"""
    if "given" in DATA_KINDS[kind][2]:
        return pad.AddPoints(*given_points(variant))
    if kind == "function":
        return pad.AddFunction(formula(kind, variant)).SetRangeX(*axis_range(variant))
    if kind == "function2d":
        return pad.AddFunction(formula(kind, variant)).SetRangeX(*axis_range(variant)).SetRangeY(*axis_range(variant))
    data = pad.AddData(kind, source)
    if "projected" in DATA_KINDS[kind][2]:
        data.Project([0] if DATA_KINDS[kind][0] == 1 else [0, 1])
    return data


def source_of(variant, storage="double"):
    """the data source Project.inputs makes for a variant (and storage type of the histograms)"""
    return ("inputs" if variant == "normal" else f"inputs_{variant}") + ("" if storage == "double" else f"_{storage}")


# The contents of histograms in other storage types than double (TH1F, TH1I, TH1C, ...): float precision and range, integers truncated
# and saturating at the ends of their range, NaN as 0 (ROOT's SetBinContent casts: beyond the range of the type the result depends on
# the machine, so the values are brought into it first). A dimension of the tests where storage matters, not data kinds.
STORAGES = {"double": "D", "float": "F", "int": "I", "char": "C"}
INTEGER_RANGES = {"int": (-(2**31), 2**31 - 1), "char": (-128, 127)}
STORED_KINDS = ("hist", "hist_var", "hist2d")  # the kinds the storage types are made of (TH1D, TH2D)


def stored(obj, storage):
    """a TH1D or TH2D with the same bins, contents, errors and entries in another storage type"""
    if storage == "double" or obj.ClassName() not in ("TH1D", "TH2D"):
        return obj
    cls = getattr(ROOT, obj.ClassName()[:-1] + STORAGES[storage])
    axes = [obj.GetXaxis(), obj.GetYaxis()][: obj.GetDimension()]
    binning = [arg for axis in axes for arg in (axis.GetNbins(), np.array([axis.GetBinLowEdge(b) for b in range(1, axis.GetNbins() + 2)]))]
    copy = cls(obj.GetName(), obj.GetTitle(), *binning)
    if obj.GetSumw2N():
        copy.Sumw2()
    low, high = INTEGER_RANGES.get(storage, (-math.inf, math.inf))
    for cell in range(obj.GetNcells()):
        value = obj.GetBinContent(cell)
        copy.SetBinContent(cell, 0.0 if math.isnan(value) and storage in INTEGER_RANGES else min(max(value, low), high))
        if obj.GetSumw2N():
            copy.SetBinError(cell, obj.GetBinError(cell))
    copy.SetEntries(obj.GetEntries())
    ROOT.SetOwnership(copy, False)
    return copy


@functools.cache
def _stored_objects(variant, storage):
    return {k: stored(o, storage) for k, o in data_objects(variant).items() if k in STORED_KINDS}


def holds_nonfinite(kind, variant, storage="double"):
    """whether the input of a kind in a variant holds a NaN or infinite value (in an integer storage type the contents are what ROOT
    converts them to, stored errors keep them)"""
    if variant not in ("nan", "inf"):
        return False
    if storage == "double":
        return True
    obj = _stored_objects(variant, storage)[kind]
    return any(not math.isfinite(obj.GetBinContent(c)) or not math.isfinite(obj.GetBinError(c)) for c in range(obj.GetNcells()))


def base_of(kind):
    """the base plot for data of a kind"""
    return "1d" if DATA_KINDS[kind][0] == 1 else "2d"


# Multi-panel plots of a data kind: grid (every panel of <dim>_2x2 draws it; 2d with the colour-scale cell), ratio (1d_2x1_ratio: the
# kind in both panels, its ratio by itself below each), gap (<dim>_2x1_gap, the panels sharing y or z by ShareAxis), strip (two panels
# under an empty strip holding a legend with the rows of their data, labelled by a placeholder and in the row), view (beside a 2d
# histogram drawn as a 3d view sharing z).
LAYOUTS = ("grid", "ratio", "gap", "strip", "view")
LAYOUT_BASES = ("1d_2x2", "2d_2x2", "1d_2x1_ratio", "1d_2x1_gap", "2d_2x1_gap", "2d_2x1")  # Project(bases=...) of a test using them


def has_layout(kind, layout):
    """whether a multi-panel plot of that layout is made of data of a kind: ratio panels for 1d frames, 3d views beside 2d and 3d data"""
    dim, _, props = DATA_KINDS[kind]
    if layout == "ratio":
        return dim == 1 and "polar" not in props
    return layout != "view" or dim > 1


def ratio_input(kind, source, variant):
    """an input of a ratio (Data) of a kind in a variant: formulas of the plot definition, projected kinds projected"""
    if "formula" in DATA_KINDS[kind][2]:
        return S.Data(formula(kind, variant), S.kUserFunctions)
    if "given" in DATA_KINDS[kind][2]:
        return S.Data(points_name(variant), S.kUserGraphs)
    d = S.Data(kind, source)
    if "projected" in DATA_KINDS[kind][2]:
        d.Project([0] if DATA_KINDS[kind][0] == 1 else [0, 1])
    return d


def layout_plot(name, group, kind, layout, source="inputs", variant="normal"):
    """a multi-panel plot (see LAYOUTS) whose panels draw data of a kind in a variant"""
    dim, cls, props = DATA_KINDS[kind]
    flat = "1d" if dim == 1 else "2d"
    if layout == "strip":
        plot = S.Plot(name, S.PanelLayout([[S.Empty(1, 0.2).Span(2)], [S.Panel(), S.Panel()]]))
        plot.SetGroup(group)
        legend = plot[1].AddLegend()
        legend.SetNumColumns(2)
        add_data(plot[2], kind, source, variant).SetLegendLabel("<name>")
        add_data(plot[3], kind, source, variant)
        legend.AddDataEntry(2, 1)
        legend.AddDataEntry(3, 1).SetLabel("own label")
        return plot
    base = {"grid": f"{flat}_2x2", "ratio": "1d_2x1_ratio", "gap": f"{flat}_2x1_gap", "view": "2d_2x1"}[layout]
    plot = S.Plot(name, group, base)
    pads = {"1d_2x2": (1, 2, 3, 4), "2d_2x2": (1, 2, 4, 5), "1d_2x1_ratio": (1, 2), "1d_2x1_gap": (1, 2), "2d_2x1_gap": (1, 2), "2d_2x1": (1,)}[base]
    for pad in pads:
        add_data(plot[pad], kind, source, variant)
    if layout == "ratio":
        for pad in (3, 4):
            ratio = plot[pad].AddRatio(ratio_input(kind, source, variant), ratio_input(kind, source, variant))
            if "formula" in props:
                ratio.SetRangeX(*axis_range(variant))
    if layout == "gap" and "polar" not in props and cls != "TF3":  # polar drawings and TF3s share no y or z
        plot.ShareAxis("Y" if flat == "1d" else "Z", [1, 2])
    if layout == "view":
        add_data(plot[2], "hist2d").SetDrawOption(S.lego_colz)
    return plot


def drawn_type(kind):
    """the type data of a kind is drawn as (the columns of the drawing option tables): hist1d, graph, function, hist2d, graph2d,
    function2d, hist3d, function3d; a TEfficiency as the graph or 2d histogram ROOT makes of it, a THn as its projection"""
    dim, cls, _ = DATA_KINDS[kind]
    if cls.startswith("TF"):
        return ("function", "function2d", "function3d")[dim - 1]
    if cls.startswith("TGraph2D"):
        return "graph2d"
    if cls.startswith("TGraph") or (cls == "TEfficiency" and dim == 1):
        return "graph"
    return f"hist{dim}d"


def data_name(kind, variant="normal"):
    """the name of data of a kind in the plot definition: the formula of a function of the plot definition, the coordinates of points of
    the plot definition, else the input's name (in messages: message_name)"""
    if "given" in DATA_KINDS[kind][2]:
        return points_name(variant)
    return formula(kind, variant) if "formula" in DATA_KINDS[kind][2] else kind


def option(text):
    """a drawing option as ROOT reads it: upper case, without SAME, single spaces"""
    return " ".join(str(text).upper().replace("SAME", "").split())


def per_error_set(opt, sets=2):
    """the option an alias gives a graph with several sets of y errors (TGraphMultiErrors; that of data_objects has 2), as option() reads
    it: the graph part, then one part per set holding the error styles (boxes and bands 2-5, no errors X, no end lines Z, brackets, arrows)"""
    drawn = "SAME " + opt
    graph = "".join(c for c in drawn if c not in "2345")
    errors = "".join(c for c in drawn if c in "2345XZ[]|> ")
    return option(graph + f";{errors}" * sets)


def no_scale(opt):
    """a drawing option without its colour scale: the Z ending a word of a 2d or 3d option (COLZ, COLZ0, LEGO2Z, CONTZ, PCOLZ, BOX2Z)"""
    return " ".join(re.sub(r"(?<=[A-Z0-9])Z(?=0?$)", "", word) for word in opt.split())


ALIASES = list(S.draw_option_t.__members__)


def alias_table():
    """the documented alias table (docs/skill/scirooplot/reference/drawing-options.md): {alias: {drawn type: ROOT option}}, with "-" for
    an alias the type cannot draw and "graph" or "hist1d" for one it is drawn with as that type (see drawn_type)"""
    columns = {"1D histogram": "hist1d", "graph": "graph", "function": "function", "2D histogram": "hist2d", "2D graph": "graph2d", "2D function": "function2d", "3D histogram": "hist3d", "3D function": "function3d"}
    table, header = {}, None
    with open(os.path.join(SOURCE, "docs", "skill", "scirooplot", "reference", "drawing-options.md"), encoding="utf-8") as f:
        for line in f:
            cells = [c.strip() for c in re.split(r" \| ", line.strip().strip("|").strip())]
            if cells[0] == "alias":
                header = [columns[c] for c in cells[1:]]
            elif header and len(cells) == len(header) + 1 and cells[0].startswith("`"):
                values = [{"*as graph*": "graph", "*as histogram*": "hist1d", "–": "-"}.get(c, c.strip("`").replace("\\|", "|")) for c in cells[1:]]
                table[cells[0].strip("`")] = dict(zip(header, values))
    return table


# ---------------------------------------------------------------------------------------------
# colours
# ---------------------------------------------------------------------------------------------
# the colours data takes when neither it nor its pad nor pad 0 sets one, in this order and repeating (documented in SKILL.md)
DEFAULT_COLORS = (ROOT.kBlack, ROOT.kP10Blue, ROOT.kP10Red, ROOT.kP10Violet, ROOT.kP8Orange, ROOT.kP10Ash, ROOT.kP10Brown, ROOT.kTeal + 3)


def rgba(color, alpha=None):
    """a colour in any form SciRooPlot takes (ROOT index, "#rrggbb", (r, g, b) from 0 to 1) as (r, g, b, alpha), components from 0 to 255
    and alpha to two decimals (None for an index ROOT does not know); alpha replaces the colour's own"""
    if isinstance(color, str):
        rgb = tuple(int(color[i : i + 2], 16) for i in (1, 3, 5))
        own = 1.0
    elif isinstance(color, (tuple, list)):
        rgb = tuple(int(c * 255 + 0.5) for c in color)  # as SciRooPlot and ROOT round
        own = 1.0
    else:
        found = ROOT.gROOT.GetColor(int(color))
        if not found:
            return None
        rgb = tuple(int(getattr(found, f"Get{c}")() * 255 + 0.5) for c in ("Red", "Green", "Blue"))
        own = found.GetAlpha()
    return (*rgb, round(own if alpha is None else alpha, 2))


def palette_colours(palette, alpha=None):
    """the colours of a palette (none: the default one) in plain ROOT, as (r, g, b, alpha)"""
    ROOT.gStyle.SetPalette(palette or ROOT.kBird, ROOT.nullptr, 1.0 if alpha is None else alpha)
    return [rgba(ROOT.TColor.GetColorPalette(k)) for k in range(ROOT.TColor.GetNumberOfColors())]


def colour_diff(expected, index, alpha=None, steps=1):
    """ "" if the ROOT colour index has the colour expected (any form, with alpha if given), else what it has. ROOT gives an rgb colour the
    index of an existing colour within one step of 255 in each component (TColor::GetColor): steps is the tolerance of the components"""
    want, got = rgba(expected, alpha), rgba(index)
    same = want is not None and got is not None and all(abs(a - b) <= steps for a, b in zip(want[:3], got[:3])) and want[3] == got[3]
    return "" if same else f"{got} (index {index}), expected {want}"

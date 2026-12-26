"""The numpy-style helpers of the Python interface give the objects numpy and pandas describe, and they are read as data of a project:
histo and histo2d fill like numpy.histogram and numpy.histogram2d (bins as a number, with the range given or that of the values widened by
1% on each side, or as edges, also mixed per axis; the last bin includes its upper edge; values outside the range in under- and overflow;
weights with errors from the sum of their squares) from numpy arrays of any numeric type, lists and pandas Series; graph makes a
TGraphErrors with optional errors; table makes a tree of a dict of arrays, a structured array, a DataFrame or a 2d array with column
names: numbers and bools keep their type, strings become std::string, columns that cannot be stored are skipped with a warning naming
the reason (a type that cannot be stored, a name a branch cannot have or one taken before, several values per row). Wrong input raises an exception saying what is wrong (a TypeError for the wrong kind of argument, a ValueError for wrong
values). Masked entries of numpy masked arrays count as NaN. Dates and time differences are refused. A pandas Series given to a call of
the plot definition is taken in its order. Arrays, lists of numbers and dicts of columns given to AddDataSource directly raise a TypeError naming the helpers; a dict of
ROOT objects one saying they are given as a list. Handed to
AddDataSource, a table works with Project1D and Filter (also on strings), a histogram is drawn as filled.
Covers: histo, histo2d, graph, table and their checks.
"""

import math
import os

import numpy as np
from srptest import ROOT, WORK, Project, S, auto_axis, captured, check, finish, skip

try:
    import pandas as pd
except ImportError:
    pd = None
if pd is None:
    skip("pandas")

rng = np.random.default_rng(1)
N = 1000
x = rng.normal(size=N)
y = rng.normal(size=N)
w = rng.uniform(0.5, 1.5, size=N)


def diff_1d(h, values, bins, rng_=None, weights=None):
    """differences of a histogram from numpy.histogram of the same values: inner bins (contents, errors from the squared weights), flows"""
    if not h:
        return f"{h}"
    values = np.asarray(values, dtype=np.float64)
    if isinstance(bins, (int, np.integer)):
        rng_ = rng_ or auto_axis(values, False, int(bins))[1:]
        edges = np.linspace(rng_[0], rng_[1], int(bins) + 1)
    else:
        edges = np.asarray(bins, dtype=np.float64)
    counts, _ = np.histogram(values, edges, weights=weights)
    sumw2, _ = np.histogram(values, edges, weights=None if weights is None else np.asarray(weights) ** 2)
    if h.GetNbinsX() != len(counts):
        return f"{h.GetNbinsX()} bins, expected {len(counts)}"
    wts = np.ones(len(values)) if weights is None else np.asarray(weights, dtype=np.float64)
    under, over = wts[values < edges[0]].sum(), wts[values > edges[-1]].sum()
    for i, (c, e2) in enumerate(zip(counts, sumw2)):
        if abs(h.GetBinContent(i + 1) - c) > 1e-9 * max(1, abs(c)) or abs(h.GetBinError(i + 1) ** 2 - e2) > 1e-9 * max(1, e2):
            return f"bin {i + 1}: {h.GetBinContent(i + 1)} ± {h.GetBinError(i + 1)}, expected {c} ± {math.sqrt(e2)}"
    if abs(h.GetBinContent(0) - under) > 1e-9 or abs(h.GetBinContent(len(counts) + 1) - over) > 1e-9:
        return f"flows {h.GetBinContent(0)}, {h.GetBinContent(len(counts) + 1)}, expected {under}, {over}"
    return ""


def diff_2d(h, xs, ys, bins, rng_, weights=None):
    counts, xe, ye = np.histogram2d(xs, ys, bins, rng_, weights=weights)
    if (h.GetNbinsX(), h.GetNbinsY()) != counts.shape:
        return f"{h.GetNbinsX()} x {h.GetNbinsY()} bins, expected {counts.shape}"
    edges = [h.GetXaxis().GetBinLowEdge(i + 1) for i in range(len(xe))], [h.GetYaxis().GetBinLowEdge(i + 1) for i in range(len(ye))]
    if not (np.allclose(edges[0], xe, rtol=1e-12) and np.allclose(edges[1], ye, rtol=1e-12)):
        return f"edges {edges}, expected {xe}, {ye}"
    bad = [(i, j) for i in range(counts.shape[0]) for j in range(counts.shape[1]) if abs(h.GetBinContent(i + 1, j + 1) - counts[i, j]) > 1e-9 * max(1, counts[i, j])]
    return f"bins {bad[:3]} differ" if bad else ""


def raises(what, func, exc, text=""):
    try:
        func()
    except exc as e:
        check(f"{what}: raises {exc.__name__}", text in str(e), f"message '{e}' lacks '{text}'")
        return
    except Exception as e:  # noqa: BLE001
        check(f"{what}: raises {exc.__name__}", False, f"{type(e).__name__}: {e}")
        return
    check(f"{what}: raises {exc.__name__}", False, "no exception")


# histo: forms of the values, bins and ranges, weights
FORMS = {"float64": x, "float32": x.astype(np.float32), "int": np.round(x * 3).astype(np.int64), "list": x.tolist(), "Series": pd.Series(x)}
for form, values in FORMS.items():
    ref = np.asarray(values, dtype=np.float64)
    for bins, label in ((20, "a number of bins"), (np.int64(7), "a numpy number of bins"), ([-4.0, -1.0, 0.0, 0.5, 4.0], "edges"), (np.array([-2.0, 0.0, 2.0]), "edges as array")):
        for rng_ in (None, (-3.0, 3.0)):
            if rng_ and not isinstance(bins, (int, np.integer)):
                continue
            diff = diff_1d(S.histo("h", values, bins, rng_), ref, bins, rng_)
            check(f"histo of {form} values, {label}, {'range ' + str(rng_) if rng_ else 'range of the values'}: as numpy.histogram", not diff, diff)
    for weights, label in ((w, "numpy"), (w.tolist(), "list")):
        diff = diff_1d(S.histo("h", values, 20, (-4.0, 4.0), weights=weights), ref, 20, (-4.0, 4.0), w)
        check(f"histo of {form} values with weights as {label}: as numpy.histogram, errors from the squared weights", not diff, diff)
edges = [0.0, 1.0, 2.0]
diff = diff_1d(S.histo("h", [0.0, 1.0, 2.0, 2.0, 3.0], edges), [0.0, 1.0, 1.9, 1.9, 3.0], edges)
check("histo: the last bin includes its upper edge (as numpy)", not diff, diff)
diff = diff_1d(S.histo("h", [0.0, 0.5, 1.0], 4, (0.0, 1.0)), [0.0, 0.5, 0.9], 4, (0.0, 1.0))
check("histo: the last bin includes its upper edge, even bins", not diff, diff)
h = S.histo("h", [], 5)
check("histo of no values: empty bins on [0, 1] (as numpy)", h.GetNbinsX() == 5 and h.GetXaxis().GetXmin() == 0.0 and h.GetXaxis().GetXmax() == 1.0 and h.GetEntries() == 0, f"{h.GetNbinsX()} [{h.GetXaxis().GetXmin()}, {h.GetXaxis().GetXmax()}]")
h = S.histo("h", x)
check("histo: 100 bins by default", h.GetNbinsX() == 100 and not diff_1d(h, x, 100), diff_1d(h, x, 100))
check("histo: named as given", S.histo("my name", x).GetName() == "my name", "")
raises("histo: one edge", lambda: S.histo("e", x, [1.0]), ValueError, "at least two increasing, finite bin edges")
raises("histo: decreasing edges", lambda: S.histo("e", x, [0.0, 2.0, 1.0]), ValueError, "increasing")
raises("histo: an infinite edge", lambda: S.histo("e", x, [0.0, math.inf]), ValueError, "finite")
raises("histo: no bins", lambda: S.histo("e", x, 0), ValueError, "at least 1")
raises("histo: values up to the largest double without a range", lambda: S.histo("e", [0.0, float(np.finfo(float).max)], 5), ValueError, "reach too far for an axis")
raises("histo: bins as text", lambda: S.histo("e", x, "auto"), TypeError)
raises("histo: bins as bool", lambda: S.histo("e", x, True), TypeError)
raises("histo: a reversed range", lambda: S.histo("e", x, 10, (1.0, 0.0)), ValueError, "lower end below the upper end")
raises("histo: an infinite range", lambda: S.histo("e", x, 10, (0.0, math.inf)), ValueError, "finite")
raises("histo: a range of text", lambda: S.histo("e", x, 10, ("a", "b")), ValueError, "The range must be (min, max)")
raises("histo: a range of three numbers", lambda: S.histo("e", x, [0.0, 1.0], (0.0, 1.0, 2.0)), ValueError, "The range must be (min, max)")
raises("histo: values that are not finite without range", lambda: S.histo("e", [1.0, math.nan]), ValueError, "give a range or bin edges")
raises("histo: weights of another length", lambda: S.histo("e", x, weights=w[:5]), ValueError, "as many entries as the values")
raises("histo: text values", lambda: S.histo("e", ["a", "b"]), TypeError, "one-dimensional sequence of numbers")
raises("histo: a 2d array", lambda: S.histo("e", np.ones((3, 3))), TypeError, "one-dimensional")

# histo: bins counted elsewhere (counts with their edges and errors)
for form, to in (("arrays", lambda a: a), ("lists", lambda a: a.tolist()), ("integer counts", lambda a: a)):
    counts, edges = np.histogram(x, [-4.0, -1.0, 0.0, 0.5, 4.0])
    h = S.histo("h", counts=to(counts if form == "integer counts" else counts.astype(float)), edges=to(edges))
    diff = diff_1d(h, x, edges)
    check(f"histo of counts and edges as {form}: the bins as numpy.histogram counted them", not diff, diff)
    sqrt_n = all(abs(h.GetBinError(i + 1) - math.sqrt(c)) < 1e-12 for i, c in enumerate(counts))
    check(f"histo of counts as {form}: the counts are its entries, with the errors of counts", h.GetEntries() == counts.sum() and h.GetSumw2N() == 0 and sqrt_n, f"{h.GetEntries()} entries, Sumw2N {h.GetSumw2N()}")
counts, edges = np.histogram(x, 20, (-4.0, 4.0), weights=w)
errors = np.sqrt(np.histogram(x, 20, (-4.0, 4.0), weights=w * w)[0])
h = S.histo("h", counts=counts, edges=edges, errors=errors)
diff = diff_1d(h, x, 20, (-4.0, 4.0), w)
check("histo of counts with errors: bins and errors as given", not diff, diff)
reference = S.histo("h", x, 20, (-4.0, 4.0), weights=w)
check("histo of counts: mean and standard deviation of the bins (as a filled histogram, up to the bin width)", abs(h.GetMean() - reference.GetMean()) < 0.2 and abs(h.GetStdDev() - reference.GetStdDev()) < 0.2, f"{h.GetMean()} {reference.GetMean()}, {h.GetStdDev()} {reference.GetStdDev()}")
check("histo of counts: named as given", S.histo("my counts", counts=[1.0], edges=[0.0, 1.0]).GetName() == "my counts", "")
raises("histo: counts without edges", lambda: S.histo("e", counts=[1.0, 2.0]), ValueError, "Counts need the bin edges")
raises("histo: as many edges as counts", lambda: S.histo("e", counts=[1.0, 2.0], edges=[0.0, 1.0]), ValueError, "one entry more than the counts (2 counts, 2 edges)")
raises("histo: a number of bins as edges of counts", lambda: S.histo("e", counts=[1.0, 2.0], edges=2), TypeError, "sequence of bin edges")
raises("histo: decreasing edges of counts", lambda: S.histo("e", counts=[1.0, 2.0], edges=[0.0, 2.0, 1.0]), ValueError, "increasing")
raises("histo: errors of another length", lambda: S.histo("e", counts=[1.0, 2.0], edges=[0.0, 1.0, 2.0], errors=[1.0]), ValueError, "as many entries as the counts")
raises("histo: counts and values", lambda: S.histo("e", x, counts=[1.0], edges=[0.0, 1.0]), ValueError, "without values, range or weights")
raises("histo: counts and weights", lambda: S.histo("e", counts=[1.0], edges=[0.0, 1.0], weights=[1.0]), ValueError, "without values, range or weights")
raises("histo: edges without counts", lambda: S.histo("e", x, edges=[0.0, 1.0]), ValueError, "belong to counts")
raises("histo: errors without counts", lambda: S.histo("e", x, errors=[0.0, 1.0]), ValueError, "belong to counts")
raises("histo: neither values nor counts", lambda: S.histo("e"), ValueError, "Give the values to fill")
raises("histo: counts as a positional argument", lambda: S.histo("e", None, 100, None, None, [1.0]), TypeError)
raises("histo: text counts", lambda: S.histo("e", counts=["a"], edges=[0.0, 1.0]), TypeError, "one-dimensional sequence of numbers")
h, said = captured(lambda: S.histo("h", [1.0, math.nan, math.inf, -math.inf, 0.5], 2, (0.0, 2.0)))
check("histo: infinite values with a range go to the flows, NaN is left out with a warning", [h.GetBinContent(i) for i in range(4)] == [1, 1, 1, 1] and h.GetEntries() == 4 and said.count("with NaN left out") == 1, f"{[h.GetBinContent(i) for i in range(4)]}, {h.GetEntries()} entries; {said}")
h2, said = captured(lambda: S.histo2d("h2", [0.5, math.nan, 1.5], [0.5, 0.5, math.nan], 2, ((0.0, 2.0), (0.0, 2.0))))
check("histo2d: entries with NaN in x or y are left out with a warning", h2.GetEntries() == 1 and h2.GetBinContent(1, 1) == 1 and said.count("2 entries with NaN left out") == 1, f"{h2.GetEntries()} entries; {said}")
masked = np.ma.masked_array([1, 7, 1], [False, True, False])
h, said = captured(lambda: S.histo("h", masked, 2, (0.0, 10.0)))
check("histo: masked values are left out with a warning", [h.GetBinContent(1), h.GetBinContent(2)] == [2, 0] and said.count("1 entry with NaN left out") == 1, f"{[h.GetBinContent(i) for i in range(4)]}; {said}")
h, said = captured(lambda: S.histo("h", [1.0, 7.0, 1.0], 2, (0.0, 10.0), weights=np.ma.masked_array([2.0, 1.0, 1.0], [False, False, True])))
check("histo: values with a masked weight are left out with a warning", [h.GetBinContent(1), h.GetBinContent(2)] == [2, 1] and "left out" in said, f"{[h.GetBinContent(i) for i in range(4)]}; {said}")

# histo2d
for form in ("float64", "list", "Series"):
    xs, ys = FORMS[form], (y.tolist() if form == "list" else pd.Series(y) if form == "Series" else y)
    for bins, rng_, label in (
        (10, ((-4.0, 4.0), (-4.0, 4.0)), "one number of bins"),
        ((10, 5), ((-4.0, 4.0), (-3.0, 3.0)), "a number of bins per axis"),
        (([-4.0, -1.0, 0.0, 0.5, 4.0], [-4.0, 0.0, 4.0]), None, "edges per axis"),
        ((8, [-4.0, 0.0, 4.0]), ((-4.0, 4.0), None), "a number and edges"),
    ):
        h = S.histo2d("h", xs, ys, bins, rng_)
        diff = diff_2d(h, x, y, bins if not isinstance(bins, tuple) or not isinstance(bins[0], int) or not isinstance(bins[1], list) else [np.linspace(-4, 4, 9), bins[1]], rng_ if rng_ and None not in rng_ else None)
        check(f"histo2d of {form} values, {label}: as numpy.histogram2d", not diff, diff)
h = S.histo2d("h", x, y, 10, ((-4.0, 4.0), (-4.0, 4.0)), weights=w)
diff = diff_2d(h, x, y, 10, ((-4.0, 4.0), (-4.0, 4.0)), w)
check("histo2d with weights: as numpy.histogram2d", not diff, diff)
h = S.histo2d("h", x, y)
xr, yr = auto_axis(x, False, 1)[1:], auto_axis(y, False, 1)[1:]
check("histo2d: 50 x 50 bins over the ranges of the values by default", h.GetNbinsX() == 50 and h.GetNbinsY() == 50 and not diff_2d(h, x, y, 50, (xr, yr)), diff_2d(h, x, y, 50, (xr, yr)))
h = S.histo2d("h", x, y, (8, [-4.0, 0.0, 4.0]), ((-4.0, 4.0), None))
check("histo2d: a number of bins beside edges is evenly spaced", not h.GetXaxis().IsVariableBinSize() or np.allclose([h.GetXaxis().GetBinLowEdge(i) for i in range(1, 10)], np.linspace(-4, 4, 9)), "")
raises("histo2d: x and y of other lengths", lambda: S.histo2d("e", x, y[:3]), ValueError, "same length")
raises("histo2d: three numbers of bins", lambda: S.histo2d("e", x, y, (1, 2, 3)), ValueError, "(nx, ny)")
raises("histo2d: a range of one axis only", lambda: S.histo2d("e", x, y, 10, (-4.0, 4.0)), ValueError, "((xmin, xmax), (ymin, ymax))")

# graph
g = S.graph("g", np.arange(5.0), np.arange(5) ** 2, yerr=np.full(5, 0.5))
check("graph: a TGraphErrors through the points with the y errors given", g.ClassName() == "TGraphErrors" and g.GetN() == 5 and g.GetPointY(3) == 9 and g.GetErrorY(2) == 0.5 and g.GetErrorX(2) == 0 and g.GetName() == "g", "")
g = S.graph("g", [1, 2], pd.Series([3.0, 4.0]), xerr=[0.1, 0.2])
check("graph of a list and a Series with x errors", g.GetN() == 2 and g.GetPointY(1) == 4 and g.GetErrorX(1) == 0.2 and g.GetErrorY(1) == 0, "")
g = S.graph("g", [1.0, 2.0], np.ma.masked_array([3.0, 4.0], [False, True]))
check("graph: a masked value is no number", g.GetPointY(0) == 3 and math.isnan(g.GetPointY(1)), f"{g.GetPointY(1)}")
raises("graph: x and y of other lengths", lambda: S.graph("e", [1, 2], [3]), ValueError, "same length")
raises("graph: errors of another length", lambda: S.graph("e", [1, 2], [3, 4], xerr=[1]), ValueError, "as many entries as the points")

dates = pd.Series(pd.to_datetime(["2026-01-01", "2026-01-02", None]))
for what, values in (("a Series", dates), ("an array of days", dates.to_numpy().astype("datetime64[D]")), ("a list", list(dates.to_numpy()))):
    raises(f"graph: {what} of dates is no list of numbers", lambda values=values: S.graph("e", values, [1, 2, 3]), TypeError, "The x values are dates, not numbers")
raises("histo: dates are no numbers", lambda: S.histo("e", dates), TypeError, "The values are dates, not numbers")
raises("graph: time differences are no numbers", lambda: S.graph("e", [1, 2], pd.to_timedelta([1, 2], unit="s")), TypeError, "The y values are time differences, not numbers")
seconds = (dates - np.datetime64("1970-01-01")) / np.timedelta64(1, "s")
check("graph: dates converted as the error says are seconds, a missing one nan", S.graph("g", seconds, [1, 2, 3]).GetPointX(1) == 1767312000 and math.isnan(S.graph("g", seconds, [1, 2, 3]).GetPointX(2)), "")

# a Series given to a call of the plot definition is taken in its order, whatever its index: sorted, filtered or named rows
shuffled = pd.DataFrame({"x": [3.0, 1.0, 2.0], "y": [30.0, 10.0, 20.0]})
SERIES = {"sorted": shuffled.sort_values("x"), "filtered": shuffled[shuffled.x < 3], "named": shuffled.set_index(pd.Index(["c", "a", "b"]))}
CALLS = {
    "AddPoints": lambda pad, x, y: pad.AddPoints(x, y),
    "SetDefaultMarkerStyles": lambda pad, x, y: pad.SetDefaultMarkerStyles(x.astype(int) if hasattr(x, "astype") else [int(v) for v in x]),
    "SetLabels": lambda pad, x, y: pad["X"].SetLabels(pd.Series(list(zip(x, "abc")), index=x.index) if hasattr(x, "index") and not isinstance(x, list) else list(zip(x, "abc"))),
    "SetContours": lambda pad, x, y: pad.AddData("h", "s").SetContours(x),
    "Project1D edges": lambda pad, x, y: pad.AddData("t", "s").Project1D(("x", x)),
}
for order, frame in SERIES.items():
    for name, call in CALLS.items():
        if order == "named" and name in ("SetContours", "Project1D edges"):
            continue  # (levels and edges have to increase)
        saved = []
        for i, (xs, ys) in enumerate(((frame.x, frame.y), (frame.x.tolist(), frame.y.tolist()))):
            plot = S.Plot("series", "g")
            _, printed = captured(lambda plot=plot, xs=xs, ys=ys, call=call: call(plot[1], xs, ys))
            manager = S.PlotManager()
            manager.AddPlot(plot)
            manager.SavePlots(file=os.path.join(WORK, f"series{i}.info"))
            saved.append((printed, open(os.path.join(WORK, f"series{i}.info")).read()))
        check(f"{name} of a {order} Series: as of the list of its values", saved[0] == saved[1] and not saved[0][0], f"{saved}")

# table
n = 600
frame = pd.DataFrame(
    {
        "pt": rng.exponential(2.0, n),
        "eta": rng.uniform(-1, 1, n).astype(np.float32),
        "charge": rng.choice(np.array([-1, 1], dtype=np.int8), n),
        "nHits": rng.integers(0, 100, n).astype(np.uint16),
        "id": np.arange(n, dtype=np.int64),
        "u8": rng.integers(0, 200, n).astype(np.uint8),
        "i16": rng.integers(-300, 300, n).astype(np.int16),
        "i32": rng.integers(-3000, 3000, n).astype(np.int32),
        "u32": rng.integers(0, 3000, n).astype(np.uint32),
        "u64": rng.integers(0, 3000, n).astype(np.uint64),
        "isPrimary": rng.uniform(size=n) > 0.3,
        "det": rng.choice(["ITS", "TPC", "TOF"], n),
        "when": pd.date_range("2026-01-01", periods=n, freq="h"),
        "missing": pd.array([1, None] * (n // 2), dtype="Int64"),
        "mixed": [1, "a"] * (n // 2),
    }
)
tree, printed = captured(lambda: S.table("tracks", frame))
types = {b.GetName(): b.GetLeaf(b.GetName()).GetTypeName() for b in tree.GetListOfBranches()}
want = {"pt": "Double_t", "eta": "Float_t", "charge": "Char_t", "nHits": "UShort_t", "id": "Long64_t", "u8": "UChar_t", "i16": "Short_t", "i32": "Int_t", "u32": "UInt_t", "u64": "ULong64_t", "isPrimary": "Bool_t", "det": "string", "missing": "Double_t"}
check("table of a DataFrame: numbers and bools keep their type, strings become std::string", types == want, f"{types}")
check("table: a column of a type that cannot be stored is skipped, with the reason", "Table tracks: column 'when' is skipped (its type datetime64" in printed, printed)
check("table: a column of numbers and strings is skipped, with the reason", "Table tracks: column 'mixed' is skipped (its values are neither numbers of one type nor all strings" in printed, printed)
frameRDF = ROOT.RDataFrame(tree)
sums = {c: frameRDF.Sum(c).GetValue() for c in ("pt", "charge", "id", "u64", "i16")}
check("table: the values of the columns", tree.GetEntries() == n and all(abs(sums[c] - frame[c].astype(float).sum()) < 1e-6 * max(1, abs(frame[c].astype(float).sum())) for c in sums), str(sums))
check("table: strings usable in filters", frameRDF.Filter('det == "TPC"').Count().GetValue() == (frame.det == "TPC").sum(), "")
check("table: nullable integers with missing values become floating point with nan", np.isnan(ROOT.RDataFrame(tree).AsNumpy(["missing"])["missing"][1]), "")
masks = {"i": masked, "f": np.ma.masked_array([1.5, 2.5, 3.5], [False, True, False], dtype=np.float32), "all": np.ma.masked_array([1, 2, 3]), "s": np.ma.masked_array(["a", "b", "c"], [False, True, False])}
tree, printed = captured(lambda: S.table("masked", masks))
got = {str(k): v.tolist() for k, v in ROOT.RDataFrame(tree).AsNumpy().items()}
check("table: masked numbers become nan, integers without masked values stay integers", str(sorted(got.items())) == str([("all", [1, 2, 3]), ("f", [1.5, math.nan, 3.5]), ("i", [1.0, math.nan, 1.0])]), f"{got}")
check("table: a column of masked strings is skipped, with the reason", "column 's' is skipped (its values are neither numbers of one type nor all strings (missing values" in printed, printed)
got = ROOT.RDataFrame(S.table("masked", np.ma.masked_equal([[1, 2], [3, 9]], 9), columns=["a", "b"])).AsNumpy()["b"].tolist()
check("table of a masked 2d array: masked numbers become nan", got[0] == 2 and math.isnan(got[1]), f"{got}")
check("table of a dict of lists", S.table("d", {"a": [1.0, 2.0], "b": [True, False]}).GetEntries() == 2, "")
structured = np.zeros(4, dtype=[("x", "f8"), ("n", "i4")])
structured["x"] = [1, 2, 3, 4]
check("table of a structured array", ROOT.RDataFrame(S.table("s", structured)).Sum("x").GetValue() == 10, "")
check("table of a categorical column", S.table("c", pd.DataFrame({"cat": pd.Categorical(["a", "b", "a"])})).GetEntries() == 3, "")
tree, printed = captured(lambda: S.table("i", pd.DataFrame({0: [1.0], "x[2]": [1.0], "ok": [2.0], "a/b": [1.0]})))
check("table: names a branch cannot have are skipped with the reason", tree.GetNbranches() == 2 and "column 'x[2]' is skipped (a branch name cannot be empty or contain / [ ] :)" in printed, printed)
tree, printed = captured(lambda: S.table("dup", pd.DataFrame([[1.0, 2.0]], columns=[0, "0"])))
check("table: a column named as one before it is skipped with the reason", tree.GetNbranches() == 1 and "column '0' is skipped (a column of the same name comes first)" in printed, printed)
pairs = np.zeros(3, dtype=[("x", "f8"), ("v", "f8", (2,))])
tree, printed = captured(lambda: S.table("pairs", pairs))
check("table: a column with several values per row is skipped with the reason", tree.GetNbranches() == 1 and "column 'v' is skipped (only one value per row is supported)" in printed, printed)
check("table of an empty DataFrame", S.table("z", pd.DataFrame({"a": np.array([], dtype=float)})).GetEntries() == 0, "")
matrix = rng.normal(size=(100, 3))
tm = S.table("m", matrix, columns=["a", "b", "c"])
check("table of a 2d array with column names", tm.GetEntries() == 100 and tm.GetNbranches() == 3 and abs(ROOT.RDataFrame(tm).Sum("b").GetValue() - matrix[:, 1].sum()) < 1e-9, "")
ti = S.table("mi", np.arange(6).reshape(3, 2), columns=["p", "q"])
check("table of a 2d integer array: integers", ti.GetBranch("q").GetLeaf("q").GetTypeName() == "Long64_t" and ROOT.RDataFrame(ti).Sum("q").GetValue() == 9, "")
check("table of rows as lists with column names", ROOT.RDataFrame(S.table("rows", [[1, 2.5], [3, 4.5]], columns=["n", "x"])).Sum("n").GetValue() == 4, "")
check("table of a 1d array and one name", S.table("one", np.arange(5.0), columns=["score"]).GetEntries() == 5, "")
raises("table: fewer names than columns", lambda: S.table("e", matrix, columns=["a", "b"]), ValueError, "3 columns, but 2 names")
raises("table: names for a dict", lambda: S.table("e", {"a": [1.0]}, columns=["b"]), TypeError, "has its own")
raises("table: names as one text", lambda: S.table("e", matrix, columns="abc"), TypeError, "list of names")
raises("table: a 3d array", lambda: S.table("e", np.ones((2, 2, 2)), columns=["a", "b"]), ValueError, "2D array")
raises("table: a 2d array without names, with a hint", lambda: S.table("e", matrix), TypeError, "columns=")
raises("table: columns of other lengths", lambda: S.table("e", {"a": [1, 2], "b": [1]}), ValueError, "same length")
raises("table of a list", lambda: S.table("e", [1, 2]), TypeError)
raises("table: nothing that can be stored", lambda: S.table("e", {"w": pd.date_range("2026-01-01", periods=2)}), ValueError, "no column that can be stored")
# arrays given to AddDataSource directly: the error points to the helpers
for what, given in (("a numpy array", np.arange(3.0)), ("a list of numbers", [1.0, 2.0, 3.0]), ("a dict of columns", {"a": np.arange(3.0)}), ("a list holding a dict of columns", [{"a": np.arange(3.0)}])):
    raises(f"AddDataSource of {what}", lambda given=given: S.PlotManager().AddDataSource("arr", given), TypeError, "Data source arr: arrays and DataFrames are made into ROOT objects with histo()")
hDict = ROOT.TH1D("hDict", "", 2, 0.0, 1.0)
raises("AddDataSource of a dict of ROOT objects: given as a list", lambda: S.PlotManager().AddDataSource("objs", {"h": hDict}), TypeError, "Data source objs: ROOT objects are given as a list, not a dict")

# the objects as data of a project
p = Project("python_helpers")
edges = np.array([-4.0, -1.0, 0.0, 0.5, 4.0])
p.pm.AddDataSource("ml", [S.table("events", frame), S.histo("weighted", x, edges, weights=w), S.histo2d("map", x, y, 10, ((-4.0, 4.0), (-4.0, 4.0))), S.graph("points", [1.0, 2.0], [3.0, 4.0], yerr=[0.1, 0.2])])
plot = S.Plot("project", "helpers", "1d")
plot[1].AddData("events", "ml").Project1D(("pt", 10, [0.0, 10.0])).Filter('det == "TPC" && isPrimary').SetShowStats("uo")
plot[1].AddData("points", "ml")
p.pm.AddPlot(plot)
plot = S.Plot("weighted", "helpers", "1d")  # a frame of its own: its contents lie far above those of the table's projection
plot[1].AddData("weighted", "ml").SetShowStats("uo")
p.pm.AddPlot(plot)
plot = S.Plot("map", "helpers", "2d")
plot[1].AddData("map", "ml")
p.pm.AddPlot(plot)
run = p.plot()
objs = run.objects("project", "helpers")
sel = frame[(frame.det == "TPC") & frame.isPrimary]
check("a table in a project: Project1D with a filter on a string column", len(objs) == 2 and not diff_1d(objs[0], sel.pt, 10, (0.0, 10.0)), diff_1d(objs[0], sel.pt, 10, (0.0, 10.0)) if objs else "not drawn")
check("a graph in a project", len(objs) == 2 and objs[1].GetN() == 2 and objs[1].GetErrorY(1) == 0.2, "")
objs = [o for o in run.objects("weighted", "helpers") if o.InheritsFrom("TH1")]
check("a weighted histogram in a project: drawn as filled", len(objs) == 1 and not diff_1d(objs[0], x, edges, weights=w), diff_1d(objs[0], x, edges, weights=w) if objs else "not drawn")
maps = run.objects("map", "helpers")
check("a 2d histogram in a project", maps and not diff_2d(maps[0], x, y, 10, ((-4.0, 4.0), (-4.0, 4.0))), diff_2d(maps[0], x, y, 10, ((-4.0, 4.0), (-4.0, 4.0))) if maps else "not drawn")
check("the helpers' objects give no warnings or errors", not run.warnings() and not run.errors(), " | ".join(run.warnings() + run.errors()))
finish()

"""Placeholders in legend labels, texts and statistics box titles are replaced by what they name:
- <entries> the stored entries of a histogram, the points of a graph; <integral>, <maximum>, <minimum>, <mean> and <stddev> of a histogram
  over the bins drawn (those inside the frame; a TH2Poly by its polygons), <median> of a 1d histogram (the contents spread evenly over
  each bin), <maximum> and <minimum> of a graph the largest and smallest y
  of the points inside the frame, of a 2d graph z; a placeholder a kind of data has no value for (also <mean> and <stddev> of bins with
  labels, which are categories) is left as it is, with a warning naming it and the data
- <name>, <source>, <projection> and <selection> from the definition of the data (the name without request or projection, the data
  source, what is filled in the notation of TTree::Draw, which entries or bins with the axis titles of the input); <title> the title of the
  drawn object; an empty one takes one separating space with it
- <par(0)> or <par(Sigma)> a parameter by number or name, <parerr(0)> its error, <chi2> and <ndf> of the function drawn or of the last one
  fitted to the data drawn; without one (none stored, dropped by modifiers), without that parameter or fit left as it is, with a warning
- in a legend label the data of its row, in a text, a legend title or a legend row without data (AddEntry) the data named by number (<mean:2>, <mean:1@2> for data 1 of pad 2), the format in
  brackets ([.2f], [>8.2f], [-8.2f] aligned to the left as by printf, [d], the last also for a value beyond the 64 bits of an integer); a placeholder without number in a text, a number without data, a malformed number or format and a word
  that is no placeholder are left as they are, with a warning (a known word followed by other text, <mean value>, is text); a format
  given to a text (<name[.2f]>) is ignored with a warning
- a range in x in parentheses after the word, (min,max) with either end left out, restricts <integral>, <mean>, <stddev>, <median>,
  <maximum> and <minimum> to the bins reaching into it (the points within it), whatever the frame shows; a range that is none, or given
  to another word, is ignored with a warning; one without bins (points of a graph) leaves the placeholder as it is, with a warning
- <underflow> and <overflow> of a 1d histogram as read and modified (the drawn histogram has them cleared), <scale> the factor given to
  Scale (1 without), <date> the day the plot is made (ISO, or in a format of strftime; needs no data)
Cases: every data kind × every numeric placeholder × legend label or text × the frame at the data or an x range inside it × hostile data
(no entries or points, a single one, a NaN value), and named definitions for the descriptive ones. Data that is not drawn (a graph without
points) has no legend row; a text naming it keeps the placeholder, with a warning.
Reference: the drawn objects read back (bins with their centre inside the frame, the points inside it) and the documented descriptions.
Covers: <name> for every kind, axis titles in <projection>/<selection>, <stddev> and data numbers in texts, formats with '>' and
look-alike typos, the entries, mean and standard deviation of the input after DivideBinWidth, the entries of the input after modifiers writing bins one by one
(NormalizeColumns, NormalizeRows, Cumulative of a density, a NaN bin drawn as zero, polygon bins divided by their area, scaled, normalized), <mean> and <stddev> of a TH2Poly (0 from ROOT's empty
statistics of its grid), and the named cases.
"""

import datetime
import math

from srptest import DATA_KINDS, ROOT, Project, S, add_data, base_of, cases, check, describe, drawn_type, finish, has_variant, message_name, source_of, write_tree

import numpy as np

NUMERIC = ("entries", "integral", "maximum", "minimum", "mean", "stddev", "median")
RANGE = (3.0, 7.0)  # an x range inside the data (bin edges of the inputs)

VARIANTS = ("normal", "empty", "single", "nan")  # hostile data: no entries or points, one, a NaN value
todo = cases(
    {"kind": list(DATA_KINDS), "word": list(NUMERIC), "place": ["legend", "text"], "range": ["data", "inside"], "variant": list(VARIANTS)},
    valid=lambda c: (c["range"] == "data" or DATA_KINDS[c["kind"]][0] == 1 and "polar" not in DATA_KINDS[c["kind"]][2]) and has_variant(c["kind"], c["variant"]),
    always=lambda c: c["variant"] == "normal" and (c["place"], c["range"]) in (("legend", "data"), ("text", "inside")),
)

p = Project("placeholders", bases=("1d", "1d_ratio", "2d"))
p.inputs(VARIANTS)
FORMAT = "[.9g]"
for i, case in enumerate(todo):
    plot = S.Plot(f"n{i}", "numbers", base_of(case["kind"]))
    data = add_data(plot[1], case["kind"], source_of(case["variant"]), case["variant"])
    word = f"<{case['word']}{FORMAT}>"
    if case["place"] == "legend":
        data.SetLegendLabel(f"value {word}")
        plot[1].AddLegend()
    else:
        data.SetLegendLabel("data")
        plot[1].AddText(0.2, 0.8, f"value {word[:-1]}:1>")
    if case["range"] == "inside":
        plot[1]["X"].SetRange(*RANGE)
    p.pm.AddPlot(plot)

# descriptive placeholders, from the definition of the data
rng = np.random.default_rng(5)
n = 1000
pt, eta, cent = rng.exponential(1.5, n), rng.uniform(-0.9, 0.9, n), rng.uniform(0, 100, n)
h2 = ROOT.TH2D("hPtEta", "a title;#it{p}_{T};#eta", 50, 0, 10, 18, -0.9, 0.9)
h2u = ROOT.TH2D("hUntitled", "", 50, 0, 10, 18, -0.9, 0.9)
h3 = ROOT.TH3D("hPtEtaCent", ";#it{p}_{T};#eta;centrality", 50, 0, 10, 18, -0.9, 0.9, 10, 0, 100)
hs = ROOT.THnSparseD("hSparse", "", 3, np.array([50, 18, 10], dtype=np.int32), np.array([0, -0.9, 0]), np.array([10, 0.9, 100]), 16384)
hs.GetAxis(0).SetTitle("pt")
hs.GetAxis(2).SetTitle("centrality")  # axis 1 without title
h1 = ROOT.TH1D("h", "histogram title", 10, 0, 10)
for k in range(n):
    h2.Fill(pt[k], eta[k])
    h2u.Fill(pt[k], eta[k])
    h3.Fill(pt[k], eta[k], cent[k])
    hs.Fill(np.array([pt[k], eta[k], cent[k]]))
    h1.Fill(pt[k])
hVar = ROOT.TH1D("hVar", "", 6, np.array([0.0, 0.5, 1.0, 2.0, 4.0, 8.0, 32.0]))  # bins of different widths
for value in pt:
    hVar.Fill(value)
g = ROOT.TGraph(3, np.array([1.0, 2.0, 3.0]), np.array([4.0, 5.0, 6.0]))
g.SetName("g")
g.SetTitle("graph title")
# a histogram with a NaN bin (drawn as zero), and polygon bins: modifiers writing bins one by one keep the entries of the input
hNan = ROOT.TH1D("hNan", "", 10, 0, 10)
hPoly = ROOT.TH2Poly("hPoly", "", 0, 8, 0, 8)
hPoly.Honeycomb(0.0, 0.0, 0.5, 8, 8)
for value in pt[:100]:
    hNan.Fill(value)
    hPoly.Fill(1 + value % 4, 1 + 4 * value % 4)
hNan.SetBinContent(9, float("nan"))  # 101 entries
hFlow = ROOT.TH1D("hFlow", "", 10, 0, 10)
for b in range(12):
    hFlow.SetBinContent(b, b + 1.0)  # underflow 1, overflow 12
# a frame of ten bins up to 100, a graph reaching beyond its x axis, and one spread along the contents for horizontal bars
hBars = ROOT.TH1D("hBars", "", 10, 0, 10)
for b in range(1, 11):
    hBars.SetBinContent(b, 10.0 * b)
gBeyond = ROOT.TGraph(7, np.array([1.0, 3.0, 5.0, 7.0, 9.0, 11.0, 13.0]), np.array([10.0, 20.0, 30.0, 40.0, 50.0, 60.0, 70.0]))
gBeyond.SetName("gBeyond")
gAlong = ROOT.TGraph(5, np.array([5.0, 20.0, 40.0, 60.0, 80.0]), np.array([1.0, 2.0, 4.0, 6.0, 8.0]))
gAlong.SetName("gAlong")
hUnits = ROOT.TH2D("hUnits", ";#it{p}_{T} (GeV/#it{c});#it{t} [ns]", 10, 0.0, 5.0, 4, 0.0, 1.0)
hUnits.Fill(1.0, 0.3)
hLabels = ROOT.TH2D("hLabels", ";cut;x", 3, 0.0, 3.0, 4, 0.0, 1.0)
for b, text in enumerate(("all", "vertex", "track"), 1):
    hLabels.GetXaxis().SetBinLabel(b, text)
    hLabels.Fill(b - 0.5, 0.3)
p.source("s", {"hUnits": hUnits, "hLabels": hLabels, "hPtEta": h2, "hUntitled": h2u, "hPtEtaCent": h3, "hSparse": hs, "h": h1, "g": g, "hVar": hVar, "hNan": hNan, "hPoly": hPoly, "hFlow": hFlow, "hBars": hBars, "gBeyond": gBeyond, "gAlong": gAlong})
write_tree(p.path("t.root"), {"x": np.arange(100.0), "y": np.arange(100.0) % 7, "w": np.ones(100), "q": np.arange(100.0) % 2})
p.pm.AddDataSource("t", p.path("t.root"))
p.pm.AddDataSource("other", p.path("s.root"))
hFit = ROOT.TH1D("hFit", ";x;y", 40, 0.0, 10.0)
gFit = ROOT.TGraphErrors()
for i in range(40):
    hFit.SetBinContent(i + 1, 100 * math.exp(-0.5 * ((hFit.GetBinCenter(i + 1) - 4.7) / 1.2) ** 2) + i % 3)
    hFit.SetBinError(i + 1, 2.0)
    gFit.SetPoint(i, i, 2.0 * i + i % 2)
    gFit.SetPointError(i, 0.0, 0.7)
fitGaus, fitLine, freeLine = ROOT.TF1("fGaus", "gaus", 0, 10), ROOT.TF1("fLine", "pol1", 0, 40), ROOT.TF1("fFree", "[amp]*x", 0, 10)
freeLine.SetParameter(0, 3.5)
hFit.Fit(ROOT.TF1("fFirst", "pol0", 0, 10), "Q")
hFit.Fit(fitGaus, "Q+")
gFit.Fit(fitLine, "Q")
p.source("fits", {"hFit": hFit, "gFit": gFit, "fGaus": fitGaus, "fFree": freeLine})
L = "<name>|<source>|<projection>|<selection>"
DESCRIPTIONS = {  # name: (definition, label, expected label)
    "hist": (lambda pad, lab: pad.AddData("h", "s", lab), L, "h|s||"),
    "other_source": (lambda pad, lab: pad.AddData("h", "other", lab), L, "h|other||"),
    "graph": (lambda pad, lab: pad.AddData("g", "s", lab), L, "g|s||"),
    "hist_as_graph": (lambda pad, lab: pad.AddData("h", "s", lab).SetDrawOption(S.points_line), L, "h|s||"),
    "ratio": (lambda pad, lab: pad.AddRatio(["h", "s"], ["h", "other"], lab), L, "h|s||"),
    "function": (lambda pad, lab: pad.AddFunction("std::abs(x)", lab), L, "std::abs(x)|||"),
    "points": (lambda pad, lab: pad.AddPoints([1.0, 2.0], [1.0, 2.0], lab), L, "1,2;1,2|||"),
    "tree": (lambda pad, lab: pad.AddData("t", "t", lab).Project1D("x"), L, "t|t|x|"),
    "tree2d_weight": (lambda pad, lab: pad.AddData("t", "t", lab).Project2D("x", "y", "w"), L, "t|t|y:x (w)|"),
    "tree_profile": (lambda pad, lab: pad.AddData("t", "t", lab).Profile1D("x", "y"), L, "t|t|prof. y:x|"),
    "tree_efficiency": (lambda pad, lab: pad.AddData("t", "t", lab).Efficiency1D("x", "q == 1", "w"), L, "t|t|eff. q == 1:x (w)|"),
    "tree_scatter": (lambda pad, lab: pad.AddData("t", "t", lab).Scatter("x", "y", "w", "w"), L, "t|t|y:x|"),
    "tree_filters": (lambda pad, lab: pad.AddData("t", "t", lab).Filter("x > 4").Filter("q == 1 || y < 2").Project1D("x"), L, "t|t|x|x > 4 && (q == 1 || y < 2)"),
    "tree_define_entries": (lambda pad, lab: pad.AddData("t", "t", lab).Define("z", "2 * x").Entries(10, 50).Project1D("z"), L, "t|t|z|entries [10, 50)"),
    "tree_entries_filter": (lambda pad, lab: pad.AddData("t", "t", lab).Filter("x > 4").Entries(30).Project1D("x"), L, "t|t|x|x > 4, entries [0, 30)"),
    "tree2d_projection": (lambda pad, lab: pad.AddData("t", "t", lab).Project2D("x", "y").ProjectX(1, 3, S.bin_numbers), L, "t|t|x|-0.06 < y < 0.1236"),
    "projection_bins": (lambda pad, lab: pad.AddData("hPtEta", "s", lab).ProjectX(2, 5, S.bin_numbers), L, "hPtEta|s|#it{p}_{T}|-0.8 < #eta < -0.4"),
    "projection_user": (lambda pad, lab: pad.AddData("hPtEta", "s", lab).ProjectY(2.0, 5.5), L, "hPtEta|s|#eta|2 < #it{p}_{T} < 5.6"),
    "projection_untitled": (lambda pad, lab: pad.AddData("hUntitled", "s", lab).ProjectX(2, 5, S.bin_numbers), L, "hUntitled|s|x|-0.8 < y < -0.4"),
    "projection_open_end": (lambda pad, lab: pad.AddData("hPtEta", "s", lab).ProjectX(2, -1, S.bin_numbers), L, "hPtEta|s|#it{p}_{T}|#eta > -0.8"),
    "projection_whole_axis": (lambda pad, lab: pad.AddData("hPtEta", "s", lab).ProjectX(0, 0, S.bin_numbers), L, "hPtEta|s|#it{p}_{T}|"),
    "profile_open_end": (lambda pad, lab: pad.AddData("hUnits", "s", lab).ProfileY(3, -1, S.bin_numbers), "<selection>", "1 < #it{p}_{T} < 5 GeV/#it{c}"),
    "projection_unit": (lambda pad, lab: pad.AddData("hUnits", "s", lab).ProjectY(2, 4, S.bin_numbers), "<selection>", "0.5 < #it{p}_{T} < 2 GeV/#it{c}"),
    "projection_unit_in_brackets": (lambda pad, lab: pad.AddData("hUnits", "s", lab).ProjectX(0.3, 0.6), "<selection>", "0.25 < #it{t} < 0.75 ns"),
    "projection_with_overflow": (lambda pad, lab: pad.AddData("hUnits", "s", lab).ProjectY(3, 11, S.bin_numbers), "<selection>", "#it{p}_{T} > 1 GeV/#it{c}"),
    "projection_with_underflow": (lambda pad, lab: pad.AddData("hUnits", "s", lab).ProjectY(0, 3, S.bin_numbers), "<selection>", "#it{p}_{T} < 1.5 GeV/#it{c}"),
    "projection_with_both_flows": (lambda pad, lab: pad.AddData("hUnits", "s", lab).ProjectY(0, 11, S.bin_numbers), "<selection>|", "|"),
    "projection_bin_label": (lambda pad, lab: pad.AddData("hLabels", "s", lab).ProjectY(2, 2, S.bin_numbers), "<selection>", "vertex"),
    "projection_bin_labels": (lambda pad, lab: pad.AddData("hLabels", "s", lab).ProjectY(1, 2, S.bin_numbers), "<selection>", "all to vertex"),
    "profile": (lambda pad, lab: pad.AddData("hPtEta", "s", lab).ProfileX(), L, "hPtEta|s|prof. #it{p}_{T}|"),
    "profile_as_graph": (lambda pad, lab: pad.AddData("hPtEta", "s", lab).ProfileX().SetDrawOption(S.points_line), L, "hPtEta|s|prof. #it{p}_{T}|"),
    "h3_projection": (lambda pad, lab: pad.AddData("hPtEtaCent", "s", lab).Project([0, 1], [(2, 1, 3)], S.bin_numbers), L, "hPtEtaCent|s|#eta:#it{p}_{T}|0 < centrality < 30"),
    "h3_projection_user": (lambda pad, lab: pad.AddData("hPtEtaCent", "s", lab).Project([0, 2], [(1, 0.5, 2.5)]), L, "hPtEtaCent|s|centrality:#it{p}_{T}|0.5 < #eta < 0.9"),
    "projection_user_sums": (lambda pad, lab: pad.AddData("hPtEta", "s", lab).ProjectY(3 * 1.1, 0.7 + 4.1), L, "hPtEta|s|#eta|3.2 < #it{p}_{T} < 4.8"),  # a limit within a bin takes in the whole bin
    "projection_open_low": (lambda pad, lab: pad.AddData("hUnits", "s", lab).ProjectY(-math.inf, 1.5), "<selection>", "#it{p}_{T} < 1.5 GeV/#it{c}"),
    "projection_open_high": (lambda pad, lab: pad.AddData("hUnits", "s", lab).ProjectY(1.0, math.inf), "<selection>", "#it{p}_{T} > 1 GeV/#it{c}"),
    "h3_profile": (lambda pad, lab: pad.AddData("hPtEtaCent", "s", lab).Profile([0, 1]), L, "hPtEtaCent|s|prof. #eta:#it{p}_{T}|"),
    "thn_untitled_axis": (lambda pad, lab: pad.AddData("hSparse", "s", lab).Project([0], [(1, -0.5, 0.5)]), L, "hSparse|s|pt|-0.5 < y < 0.5"),
    "thn_titled_axis": (lambda pad, lab: pad.AddData("hSparse", "s", lab).Project([1], [(2, 10.0, 50.0)]), L, "hSparse|s|y|10 < centrality < 50"),
    "empty_takes_a_space": (lambda pad, lab: pad.AddData("h", "s", lab), "<name> <projection> <selection>", "h"),
    "empty_in_the_middle": (lambda pad, lab: pad.AddData("t", "t", lab).Project1D("x"), "<name> <selection> <projection>", "t x"),
    "title_hist": (lambda pad, lab: pad.AddData("h", "s", lab), "<title>", "histogram title"),
    "title_graph": (lambda pad, lab: pad.AddData("g", "s", lab), "<title>", "graph title"),
    "format_aligned": (lambda pad, lab: pad.AddData("h", "s", lab), "<entries[>8.1f]>|", f"{1000:>8.1f}|"),
    "format_left_as_printf": (lambda pad, lab: pad.AddData("h", "s", lab), "<entries[-8.1f]>|", f"{1000:<8.1f}|"),
    "format_left_as_printf_with_sign": (lambda pad, lab: pad.AddData("h", "s", lab), "<entries[%-+8.1f]>|", f"{1000:<+8.1f}|"),
    "format_minus_as_sign_of_fmt": (lambda pad, lab: pad.AddData("h", "s", lab), "<entries[>-8.1f]>|", f"{1000:>-8.1f}|"),
    "format_integer": (lambda pad, lab: pad.AddData("h", "s", lab), "<entries[d]> entries", "1000 entries"),
    "format_integer_printf_i": (lambda pad, lab: pad.AddData("h", "s", lab), "<entries[%i]> entries", "1000 entries"),
    "format_integer_beyond_64_bits": (lambda pad, lab: pad.AddData("h", "s", lab).Scale(1.0e30), "<scale[d]>", f"{1.0e30:.0f}"),
    "entries_after_cumulative": (lambda pad, lab: pad.AddData("h", "s", lab).Cumulative(), "<entries[d]> entries", "1000 entries"),
    "entries_after_cumulative_scaled": (lambda pad, lab: pad.AddData("h", "s", lab).Cumulative().NormalizeToMaximum(), "<entries[d]> entries", "1000 entries"),
    "statistics_after_divide_bin_width": (lambda pad, lab: pad.AddData("hVar", "s", lab).DivideBinWidth(), "<entries[d]> <mean[.4f]> <stddev[.4f]>", f"{n} {hVar.GetMean():.4f} {hVar.GetStdDev():.4f}"),
    "entries_after_cumulative_of_density": (lambda pad, lab: pad.AddData("h", "s", lab).DivideBinWidth().Cumulative(), "<entries[d]> entries", "1000 entries"),
    "entries_after_normalize_columns": (lambda pad, lab: pad.AddData("hPtEta", "s", lab).NormalizeColumns(), "<entries[d]> entries", "1000 entries"),
    "entries_after_normalize_rows": (lambda pad, lab: pad.AddData("hPtEta", "s", lab).NormalizeRows(), "<entries[d]> entries", "1000 entries"),
    "entries_with_nan_bin": (lambda pad, lab: pad.AddData("hNan", "s", lab), "<entries[d]> entries", "101 entries"),
    "entries_of_polygons_divided_by_area": (lambda pad, lab: pad.AddData("hPoly", "s", lab).DivideBinWidth(), "<entries[d]> entries", f"{hPoly.GetEntries():.0f} entries"),
    "entries_of_polygons_scaled": (lambda pad, lab: pad.AddData("hPoly", "s", lab).Scale(2.0), "<entries[d]> entries", f"{hPoly.GetEntries():.0f} entries"),
    "entries_of_polygons_normalized": (lambda pad, lab: pad.AddData("hPoly", "s", lab).Normalize(), "<entries[d]> entries", f"{hPoly.GetEntries():.0f} entries"),
    "format_after_number": (lambda pad, lab: pad.AddData("h", "s", lab), "<entries[.1e]>", f"{1000:.1e}"),
    "not_a_placeholder": (lambda pad, lab: pad.AddData("h", "s", lab), "x < 3, y [cm] <x[cm]>", "x < 3, y [cm] <x[cm]>"),
}
for name, (define, label, _) in DESCRIPTIONS.items():
    plot = S.Plot(name, "descriptions", "1d")
    define(plot[1], label)
    plot[1].AddLegend()
    p.pm.AddPlot(plot)

# texts naming data by number, and the messages of what cannot be replaced
plot = S.Plot("text_numbers", "texts", "1d_ratio")
plot[1].AddData("h", "s")
plot[1].AddData("g", "s")
plot[2].AddData("h", "s").Scale(2.0)
MALFORMED = ("<mean:1@>", "<mean::1>", "<mean: 1>", "<mean:-1>", "<mean:1e3>", "<mean:1@p2>", "<mean:1234567890>", "<mean[.2f]x>")
plot[1].AddText(0.2, 0.8, ["<entries[d]:2> <maximum[.1f]:2> <integral[.1f]:1@2>", "<mean> <mean:5> <mean:1@7> <meen:1> <mean:123456> plain #mu < 3", " ".join(MALFORMED[:4]), " ".join(MALFORMED[4:]) + " <mean value>"])
p.pm.AddPlot(plot)
plot = S.Plot("text_range_pad", "texts", "1d_ratio")  # the only placeholder of the text names another pad, with a range in x
plot[1].AddData("h", "s")
plot[2].AddData("h", "s").Scale(2.0)
plot[1].AddText(0.2, 0.8, "<integral(-1000,1000)[.1f]:1@2>")
p.pm.AddPlot(plot)
plot = S.Plot("legend_number", "texts", "1d")
plot[1].AddData("h", "s", "<mean:1>")
plot[1].AddLegend()
p.pm.AddPlot(plot)
plot = S.Plot("legend_title_entry", "texts", "1d")
plot[1].AddData("h", "s", "data")
legend = plot[1].AddLegend()
legend.SetTitle("<entries[d]:1> in total")
legend.AddEntry("<entries[d]:1> entries")
legend.AddEntry("<mean>")
p.pm.AddPlot(plot)
plot = S.Plot("legend_other_pad", "texts", "1d_ratio")
plot[1].AddData("h", "s", "data")
plot[2].AddData("h", "s").Scale(2.0)
plot[2]["Y"].SetNoExponent()  # (ROOT would write the power of ten of its labels above the frame, outside the pad)
plot[1].AddLegend().SetTitle("<name:1@2> below").AddEntry("<name:1@2> in pad 2")
p.pm.AddPlot(plot)
plot = S.Plot("stats_title", "texts", "1d")
plot[1].AddData("h", "s").SetShowStats("e", "<name> <source> <entries[d]>")
p.pm.AddPlot(plot)
plot = S.Plot("stats_title_graph", "texts", "1d")
plot[1].AddData("h", "s").SetShowStats("e", "<name> <source>").SetDrawOption(S.points_line)
p.pm.AddPlot(plot)
plot = S.Plot("bad_format", "texts", "1d")
plot[1].AddData("h", "s", "<mean[q]>")
plot[1].AddLegend()
p.pm.AddPlot(plot)
TEXT_WORDS = ("name", "title", "source", "projection", "selection")
for word in TEXT_WORDS:  # a format given to a text: before and after the data number
    plot = S.Plot(f"text_format_{word}", "texts", "1d")
    plot[1].AddData("h", "s", f"<{word}[.2f]>")
    plot[1].AddLegend()
    plot[1].AddText(0.3, 0.5, f"<{word}:1[d]>")
    p.pm.AddPlot(plot)

# a range in x, the flow bins, the scale factor, the date
RANGED = {"integral": (3.0, 7.0), "mean": (3.0, 7.0), "stddev": (3.0, 7.0), "median": (3.0, 7.0), "maximum": (3.0, None), "minimum": (None, 7.0)}


def ranged(word, number=""):
    lo, hi = RANGED[word]
    return f"<{word}({'' if lo is None else lo},{'' if hi is None else hi}){FORMAT}{number}>"


plot = S.Plot("ranges", "texts", "1d")
plot[1].AddData("h", "s", " ".join(ranged(word) for word in RANGED))
plot[1].AddData("g", "s")
plot[1].AddLegend()
plot[1].AddText(0.2, 0.8, [" ".join(ranged(word, ":1") for word in RANGED), "<maximum(1.5,2.5):2> <minimum(1.5,):2> <scale:2>"])
plot[1]["X"].SetRange(0.0, 5.0)  # the frame shows less than the ranges
p.pm.AddPlot(plot)
plot = S.Plot("range_problems", "texts", "1d")
plot[1].AddData("h", "s", "<integral(7,3)[.9g]> <entries(3,7)[d]> <mean(3;7)[.9g]> <integral(100,200)> <integral(3,7)x>")
plot[1].AddLegend()
p.pm.AddPlot(plot)
plot = S.Plot("graph_range_empty", "texts", "1d")
plot[1].AddData("g", "s")
plot[1].AddText(0.2, 0.8, "<maximum(10,):1> <minimum(0,0.5):1>")
p.pm.AddPlot(plot)
# the frame of a graph is the frame in the end: one widened by room on x after the graph was drawn, one showing horizontal bars
plot = S.Plot("graph_room", "texts", "1d")
plot[1].AddData("hBars", "s")
plot[1].AddData("gBeyond", "s")
plot[1].AddText(0.2, 0.8, "<maximum:2> <minimum:2>")
plot[1]["X"].SetRoomAboveMax(0.05)
p.pm.AddPlot(plot)
plot = S.Plot("graph_hbars", "texts", "1d")
plot[1].AddData("hBars", "s").SetDrawOption(S.hbars)
plot[1].AddData("gAlong", "s")
plot[1].AddText(0.2, 0.8, "<maximum:2> <minimum:2>")
p.pm.AddPlot(plot)
plot = S.Plot("flows", "texts", "1d")
plot[1].AddData("hFlow", "s", "<underflow> <overflow> <median[.4f]> <scale>").Scale(2.0)
plot[1].AddLegend()
p.pm.AddPlot(plot)
plot = S.Plot("flows_2d", "texts", "2d")
plot[1].AddData("hPtEta", "s")
plot[1].AddText(0.2, 0.8, "<overflow:1> <median:1>")
p.pm.AddPlot(plot)
FIT = "<par(Sigma)[.6g]> <par(2)[.6g]> <parerr(Sigma)[.6g]> <chi2[.6g]> <ndf>"
plot = S.Plot("fit", "texts", "1d")
plot[1].AddData("hFit", "fits", FIT)
plot[1].AddData("fGaus", "fits", FIT)
plot[1].AddData("gFit", "fits", "<par(1)[.6g]> <chi2[.6g]>")
plot[1].AddData("fFree", "fits", "<par(amp)>")
plot[1].AddLegend()
plot[1].AddText(0.2, 0.8, "<par(Mean)[.6g]:1>")
p.pm.AddPlot(plot)
plot = S.Plot("fit_added", "texts", "1d")
other = S.Plot("fit_added", "texts", "1d")
other[1].AddData("hFit", "fits")
other[1].AddText(0.2, 0.8, "<par(Mean)[.6g]:1> <chi2[.6g]:1@1>")
plot[1].AddData("h", "s")
plot = plot + other
p.pm.AddPlot(plot)
plot = S.Plot("fit_missing", "texts", "1d")
plot[1].AddData("hFit", "fits", "<par(7)> <par> <parerr(sigma)>")
plot[1].AddData("h", "s", "<chi2>")
plot[1].AddData("hFit", "fits", "<ndf>").Scale(2.0)
plot[1].AddData("fFree", "fits", "<chi2>")
plot[1].AddLegend()
p.pm.AddPlot(plot)
plot = S.Plot("date", "texts", "1d")
plot[1].AddData("h", "s")
plot[1].AddText(0.2, 0.8, "<date>|<date[%Y]>|<date:1>|<date[]>")
p.pm.AddPlot(plot)

today = [datetime.date.today()]
run = p.plot()
today.append(datetime.date.today())
check("the plots are made", all(run.canvas(f"n{i}", "numbers") for i in range(len(todo))), " | ".join(run.errors()[:3]))


def labels(name, group, pad=1):
    """the legend labels and text lines of a pad"""
    padObj = run.pad(name, group, pad)
    found = []
    for obj in padObj.GetListOfPrimitives() if padObj else []:
        if obj.InheritsFrom("TLegend"):
            found += [e.GetLabel() for e in obj.GetListOfPrimitives()]
        elif obj.InheritsFrom("TPaveText") and not obj.InheritsFrom("TPaveStats"):
            found += [line.GetTitle() for line in obj.GetListOfLines()]
    return found


def inside(lo, hi, frame):
    return frame[0] - 1e-9 * abs(frame[0] or 1) <= 0.5 * (lo + hi) <= frame[1] + 1e-9 * abs(frame[1] or 1)


NO_POINTS = object()  # a graph without points in the frame: the placeholder is left as it is, with a warning


def reference(obj, word, frame):
    """the value of a numeric placeholder for a drawn object, None if the kind has none"""
    if obj.InheritsFrom("TH1"):
        if word == "entries":
            return obj.GetEntries()
        if word in ("mean", "stddev", "median") and obj.GetXaxis().GetLabels():
            return None  # bins with labels are categories: no mean and spread
        if word == "median":
            if obj.GetDimension() != 1:
                return None
            axis = obj.GetXaxis()
            bins = [b for b in range(1, axis.GetNbins() + 1) if inside(axis.GetBinLowEdge(b), axis.GetBinUpEdge(b), frame["X"])]
            total, below = sum(obj.GetBinContent(b) for b in bins), 0.0
            for b in bins if total > 0 else ():
                content = obj.GetBinContent(b)
                if content > 0 and below + content >= 0.5 * total:
                    return axis.GetBinLowEdge(b) + axis.GetBinWidth(b) * (0.5 * total - below) / content
                below += content
            return 0.0
        if obj.InheritsFrom("TH2Poly"):
            values = [(b.GetContent(), 0.5 * (b.GetXMin() + b.GetXMax()), b.GetContent()) for b in obj.GetBins() if inside(b.GetXMin(), b.GetXMax(), frame["X"]) and inside(b.GetYMin(), b.GetYMax(), frame["Y"])]
        else:
            axes = [obj.GetXaxis(), obj.GetYaxis(), obj.GetZaxis()][: obj.GetDimension()]
            limits = [frame["X"], frame["Y"]] if obj.GetDimension() == 2 else [frame["X"]] if obj.GetDimension() == 1 else [None] * 3  # a 3d view shows every bin
            values = []
            for cell in np.ndindex(*[a.GetNbins() for a in axes]):
                bins = [c + 1 for c in cell]
                if all(lim is None or inside(a.GetBinLowEdge(b), a.GetBinUpEdge(b), lim) for a, b, lim in zip(axes, bins, limits)):
                    # a profile is weighted by the entries of its bins (ROOT's mean of x), the contents are mean values
                    content = obj.GetBinContent(*bins)
                    profile = any(obj.InheritsFrom(cls) for cls in ("TProfile", "TProfile2D", "TProfile3D"))
                    values.append((content, axes[0].GetBinCenter(bins[0]), obj.GetBinEntries(obj.GetBin(*bins)) if profile else content))
        contents = [v for v, _, _ in values]
        if word == "integral":
            return sum(contents)
        if word in ("maximum", "minimum"):
            return (max if word == "maximum" else min)(contents) if contents else 0.0
        total = sum(w for _, _, w in values)
        mean = sum(w * x for _, x, w in values) / total if total else 0.0
        if word == "mean":
            return mean
        return math.sqrt(max(sum(w * (x - mean) ** 2 for _, x, w in values) / total, 0.0)) if total else 0.0
    if obj.InheritsFrom("TGraph") and not obj.InheritsFrom("TGraphPolar"):
        if word == "entries":
            return obj.GetN()
        if word in ("maximum", "minimum") and obj.GetN():
            ys = [obj.GetY()[k] for k in range(obj.GetN()) if frame["X"][0] <= obj.GetX()[k] <= frame["X"][1]]
            return (max if word == "maximum" else min)(ys) if ys else NO_POINTS
    if obj.InheritsFrom("TGraph2D"):
        if word == "entries":
            return obj.GetN()
        if word in ("maximum", "minimum") and obj.GetN():
            zs = [obj.GetZ()[k] for k in range(obj.GetN()) if frame["X"][0] <= obj.GetX()[k] <= frame["X"][1] and frame["Y"][0] <= obj.GetY()[k] <= frame["Y"][1]]
            return (max if word == "maximum" else min)(zs) if zs else NO_POINTS
    if obj.InheritsFrom("TGraphPolar"):
        if word == "entries":
            return obj.GetN()
        if word in ("maximum", "minimum") and obj.GetN():
            return (max if word == "maximum" else min)(obj.GetY()[k] for k in range(obj.GetN()))
    return None


for i, case in enumerate(todo):
    name, kind, word = f"n{i}", case["kind"], case["word"]
    drawn = run.objects(name, "numbers")
    found = labels(name, "numbers")
    what = describe(case)
    placeholder = f"<{word}{FORMAT}>" if case["place"] == "legend" else f"<{word}{FORMAT}:1>"
    if case["variant"] == "empty" and drawn_type(kind) in ("graph", "graph2d"):
        # a graph without points is not drawn: no legend row; a text naming it keeps the placeholder, with a warning
        said = [m for m in run.messages(name, "numbers") if "there is no data 1 drawn in this pad" in m]
        ok = found == [] if case["place"] == "legend" else found == [f"value {placeholder}"] and len(said) == 1
        check(f"{what}: data not drawn: {'no legend row' if case['place'] == 'legend' else 'the placeholder left as it is, with a warning'}", ok, f"{found} {said}")
        continue
    if not drawn or len(found) != 1:
        check(f"{what}: one label with the value", False, f"labels {found}, {len(drawn)} drawn")
        continue
    frame = run.frame(name, "numbers") or {"X": (-math.inf, math.inf), "Y": (-math.inf, math.inf)}
    want = reference(drawn[0], word, frame)
    warned = [line for line in run.messages(name, "numbers") if "is not available" in line]
    if want is NO_POINTS:
        said = [m for m in run.messages(name, "numbers") if f"Placeholder {placeholder}: " in m and "contains no points of" in m]
        check(f"{what}: no points in the frame: left as it is, with a warning", found == [f"value {placeholder}"] and len(said) == 1, f"{found} {said}")
        continue
    if want is None:
        said = message_name(kind, case["variant"], source_of(case["variant"]), f"value {placeholder}" if case["place"] == "legend" else "data")
        check(f"{what}: left as it is, with a warning naming the data", found == [f"value {placeholder}"] and len(warned) == 1 and said in warned[0], f"{found} {warned}")
        continue
    got = found[0].split(" ", 1)[1]
    ok = False
    try:
        ok = math.isclose(float(got), want, rel_tol=1e-6, abs_tol=1e-9 * max(1.0, abs(want)))
    except ValueError:
        pass
    check(f"{what}: the value of the data drawn", ok and not warned, f"{got} instead of {want:.9g} {warned}")

for name, (_, _, want) in DESCRIPTIONS.items():
    found = labels(name, "descriptions")
    check(f"{name}: the label reads {want!r}", found == [want], f"{found}")

found = labels("text_numbers", "texts")
h = [o for o in run.objects("text_numbers", "texts", 2) if o.InheritsFrom("TH1")]
first = f"3 6.0 {h[0].Integral():.1f}" if h else None
check("a text names data of its pad and of another pad drawn after it by number", found[:1] == [first], f"{found[:1]} instead of {first}")
found = labels("text_range_pad", "texts")
check("a placeholder with a range in x names data of another pad drawn after it", h and found == [f"{h[0].Integral():.1f}"], f"{found}")
found = labels("text_numbers", "texts")
check("what cannot be replaced is left as it is", found[1:] == ["<mean> <mean:5> <mean:1@7> <meen:1> <mean:123456> plain #mu < 3", " ".join(MALFORMED[:4]), " ".join(MALFORMED[4:]) + " <mean value>"], f"{found[1:]}")
messages = run.messages("text_numbers", "texts")
for text in ("<mean> in a text needs the number", "<mean:5>: there is no data 5 drawn in this pad", "<mean:1@7>: there is no data 1 drawn in pad 7", "Placeholder <meen:1> is not valid", "<mean:123456>: there is no data 123456"):
    check(f"a warning: {text}", sum(text in line for line in messages) == 1, " | ".join(messages))
for text in MALFORMED:
    check(f"a warning: {text} is not valid", sum(f"Placeholder {text} is not valid: the data is named as" in line for line in messages) == 1, " | ".join(messages))
check("a known word followed by other text is text", not any("<mean value>" in line for line in messages), " | ".join(messages))
check("a number in a legend label is left as it is, with a warning", labels("legend_number", "texts") == ["<mean:1>"] and any("a legend label shows the data of its row" in m for m in run.messages("legend_number", "texts")), f"{labels('legend_number', 'texts')}")
found = labels("legend_title_entry", "texts")
check("a legend title and a row without data name their data by number as texts do", found == ["1000 in total", "data", "1000 entries", "<mean>"], f"{found}")
found = labels("legend_other_pad", "texts")
said = [m for m in run.messages("legend_other_pad", "texts") if "[ HINT" not in m]  # what the plot shows (axes without titles) aside
check("a legend title and a row without data name the data of a pad drawn later", found == ["h below", "data", "h in pad 2"] and not said, f"{found} {said}")
check("a legend row without data and a placeholder without number: a warning", sum("<mean> in a text needs the number" in m for m in run.messages("legend_title_entry", "texts")) == 1, " | ".join(run.messages("legend_title_entry", "texts")))
for name in ("stats_title", "stats_title_graph"):
    padObj = run.pad(name, "texts")
    stats = [o for o in padObj.GetListOfPrimitives() if o.InheritsFrom("TPaveStats")] if padObj else []
    title = stats[0].GetListOfLines().First().GetTitle() if stats else None
    want = "h s 1000" if name == "stats_title" else "h s"
    check(f"{name}: the title of the statistics box reads {want!r}", title == want, f"{title!r}")
for word in TEXT_WORDS:
    said = [m for m in run.messages(f"text_format_{word}", "texts") if f"<{word}> is a text, a format in brackets applies to numbers only" in m]
    check(f"a format given to <{word}>, which is a text: warned about where given (legend and text)", len(said) == 2, said)
check("a format that does not fit is an error, the placeholder left as it is", labels("bad_format", "texts") == ["<mean[q]>"] and any("Placeholder <mean[q]>: [q] is not a format for a number" in m for m in run.messages("bad_format", "texts")), f"{labels('bad_format', 'texts')}")


def warnings(name):
    return [m for m in run.messages(name, "texts") if "WARN" in m]


# a range in x, the flow bins, the scale factor, the date
found = labels("ranges", "texts")
h = [o for o in run.objects("ranges", "texts") if o.InheritsFrom("TH1")]
want = [reference(h[0], word, {"X": (-math.inf if lo is None else lo, math.inf if hi is None else hi)}) for word, (lo, hi) in RANGED.items()] if h else []
for line, where in zip(found[2:] + found[:1], ("legend label", "text")):  # the text box comes first
    got = [float(v) for v in line.split()]
    ok = len(got) == len(want) and all(math.isclose(g, w, rel_tol=1e-6) for g, w in zip(got, want))
    check(f"a range in x in a {where}: the bins reaching into it, also beyond the frame", ok, f"{got} instead of {want}")
check("a range in x for a graph: the points within it; <scale> without Scale is 1", found[1:2] == ["5 5 1"] and not warnings("ranges"), f"{found[1:2]} {warnings('ranges')}")
found = labels("range_problems", "texts")
h = [o for o in run.objects("range_problems", "texts") if o.InheritsFrom("TH1")]
want = f"{h[0].Integral():.9g} 1000 {h[0].GetMean():.9g} <integral(100,200)> <integral(3,7)x>" if h else None
check("a range that is none or given to <entries> is ignored, one without bins or followed by text leaves the placeholder", found == [want], f"{found} instead of {want}")
messages = run.messages("range_problems", "texts")
for text in ("<integral(7,3)[.9g]>: (7,3) is no range in x", "<entries(3,7)[d]>: a range applies to", "<mean(3;7)[.9g]>: (3;7) is no range in x", "<integral(100,200)>: its range contains no bins of h", "Placeholder <integral(3,7)x> is not valid"):
    check(f"a warning: {text}", sum(text in line for line in messages) == 1, " | ".join(messages))
messages = [m for m in run.messages("graph_range_empty", "texts") if "its range contains no points of g" in m]
found = labels("graph_range_empty", "texts")
check("a range in x without points of a graph leaves the placeholder as it is, with a warning", found == ["<maximum(10,):1> <minimum(0,0.5):1>"] and len(messages) == 2, f"{found} {messages}")
check("a graph in a frame widened by room on x: its points drawn there count", labels("graph_room", "texts") == ["70 10"] and not warnings("graph_room"), f"{labels('graph_room', 'texts')} {warnings('graph_room')}")
check("a graph in a frame of horizontal bars: the points along the contents count", labels("graph_hbars", "texts") == ["8 1"] and not warnings("graph_hbars"), f"{labels('graph_hbars', 'texts')} {warnings('graph_hbars')}")
check("<underflow>, <overflow>, <median> and <scale> of a scaled histogram", labels("flows", "texts") == ["2 24 6.6875 2"] and not warnings("flows"), f"{labels('flows', 'texts')} {warnings('flows')}")
messages = [m for m in run.messages("flows_2d", "texts") if "is not available for TH2D" in m]
check("<overflow> and <median> of a 2d histogram: left as they are, a warning each", labels("flows_2d", "texts") == ["<overflow:1> <median:1>"] and len(messages) == 2, f"{labels('flows_2d', 'texts')} {messages}")
fitted = f"{fitGaus.GetParameter(2):.6g} {fitGaus.GetParameter(2):.6g} {fitGaus.GetParError(2):.6g} {fitGaus.GetChisquare():.6g} {fitGaus.GetNDF()}"
mean = f"{fitGaus.GetParameter(1):.6g}"
found = labels("fit", "texts")
want = [mean, fitted, fitted, f"{fitLine.GetParameter(1):.6g} {fitLine.GetChisquare():.6g}", "3.5"]
check("fit parameters by name and number, their errors, chi2 and ndf: the last fit of a histogram or graph, and a function drawn", found == want and not warnings("fit"), f"{found} {want} {warnings('fit')}")
found = labels("fit_added", "texts")
check("a parameter of data named by number follows its data when plots are added", found == [f"{mean} {fitGaus.GetChisquare():.6g}"], f"{found} {warnings('fit_added')}")
found = labels("fit_missing", "texts")
messages = warnings("fit_missing")
check("no such parameter, no fit, modified data, a function not fitted: left as they are", found == ["<par(7)> <par> <parerr(sigma)>", "<chi2>", "<ndf>", "<chi2>"], f"{found}")
check("each with a warning, which lists the parameters", len(messages) == 6 and sum("has the parameters 0 (Constant), 1 (Mean), 2 (Sigma)" in m for m in messages) == 3 and sum("was not fitted" in m for m in messages) == 1, " | ".join(messages))
found = labels("date", "texts")
want = [f"{day.isoformat()}|{day.year}|{day.isoformat()}|<date[]>" for day in today]
check("<date>: the day the plot is made, in a format of strftime, without data; an empty format warned about", found[:1] in ([want[0]], [want[1]]) and sum("<date[]>: [] gives no date" in m for m in run.messages("date", "texts")) == 1, f"{found} {run.messages('date', 'texts')}")
finish()

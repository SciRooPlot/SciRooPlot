"""A style hint (verbosity hint) names the flaw it is written for, and stays silent for the same plot without that flaw: boxes at set
positions on or close to the ticks of the frame, on or touching data (with the free room named), wider than the frame, nearly aligned
or with overlapping contents; a legend without free room (with the room that holds it); text much smaller than the axis labels; legend
rows with the same label, showing an object name, all repeating the same words or in the reverse order of the curves; an axis title
longer than its room, a log axis with one label, values cut off (with how far they reach), points over decades on a linear axis, a few
values far out setting the range beside a reference line (values below a log axis are a tail cut on purpose); marker styles ROOT draws at unequal sizes (not one style in two sizes), markers merging into a band, data
covered by data drawn after it (an opaque band, larger markers), markers in error bars as wide as them (thinner lines named only where they can be half as wide as the markers), markers on the upper or lower line of the
frame (not on one at zero), the one-pixel dot marker, a colour that hardly stands out from the frame, colours close to each other; an input drawn with another look in
the ratio pad (not in two looks the plot chose), and a reference line not in the colour of the data the ratios divide by (also black, beside a copy of that data in colour);
data of several inputs in several colours without a legend (not one input drawn twice), axes without title, data in a narrow part of the x axis (bars drawn with HBAR: cut off at the side, in a narrow part of the height), a map in colours without colour scale;
the last points beyond the end of the x axis (not a zoom, nor data with a range of its own); data that leaves much of the frame empty above it (not where a box
needs that room, nor beside a reference line); a reference line along the edge of the frame; a linear axis with one or two labels; a y title cut off at the side of the pad;
a band or boxes with a colour but no fill style (not where the style 0 is set, nor boxes in a colour without alpha);
error bars ending a little beyond the frame (not below an axis starting at zero, nor those ending far out); markers and error bars in two colours of which one is a default of the pad;
LaTeX of other programs ($, a backslash; the TLatex command named only where it has one of that name) in a title or text, an axis title or a line of text that reads as a name in code (in a text not a name of several words that starts with a capital: MadGraph).
Across the plots of a run: an input beside the same inputs with other colours or markers set (a line colour not compared with a fill colour), and an input giving the frame with other
x titles. Each hint ends with its id, listed with it on the site; a hint accepted for its pad or for all pads (AcceptHint) is not given, also
one about a setting without effect in that pad; accepting one of the two hints across plots leaves the other. The run ends with the number of hints;
with SCIROOPLOT_STRICT a hint fails it (exit status 1, the hints shown at any verbosity), a run without hints passes; only a value saying
yes (1, on, true, yes) switches it on, one saying neither yes nor no is reported and ignored. The run report
holds the plots and their hints and every file written (of each mode, a file of several plots); a run that fails before its end leaves none, also not one of an earlier run; its folder is made; srp commands that make no plots keep it.
Cases: one pair of plots per hint, differing in the one setting the hint is about; as files of the plot and as pictures at bitmapscale 2.
Reference: the pair itself (the hint for the first plot, none of that kind for the second); some hints with the call they name, and
the plot with that call applied to the letter, which no longer gets the hint (a range named for the pad setting it where pads share the axis,
the free position named for a box in its own coordinates, less room above the data beside a peak than the height of the box).
"""

import glob
import json
import os
import re
import subprocess
import sys

from srptest import ROOT, SOURCE, SRP, Project, S, add_data, check, finish
from srptest import run as run_command

LONG = "a title that goes on and on about the quantity it names, its definition, its normalisation and the unit it is given in"


def two_texts(pad, shift):
    """two texts below each other, the second shifted to the right"""
    pad.AddText(0.30, 0.90, "first")
    pad.AddText(0.30 + shift, 0.75, "second")


def rows(pad, labels):
    """three data with these legend labels and a legend"""
    for kind, label in zip(("hist", "hist_var", "hist_counts"), labels):
        add_data(pad, kind).SetLegendLabel(label)
    pad.AddLegend()


def markers(pad, second, color=None):
    """two graphs with markers, the second with this style (and colour)"""
    add_data(pad, "graph_errors").SetMarkerStyle(S.kFullCircle).SetColor(S.kBlue + 1)
    add_data(pad, "graph_asymm").SetMarkerStyle(second).SetColor(S.kRed + 1 if color is None else color)


def ratio(plot, same_look, line):
    """a histogram in green above its ratio to itself, the ratio in the same look or another, the reference line in this colour"""
    add_data(plot[1], "hist").SetColor(S.kGreen + 2).SetMarkerStyle(S.kFullSquare)
    data = plot[2].AddRatio(["hist", "inputs"], ["hist", "inputs"])
    if same_look:
        data.SetColor(S.kGreen + 2).SetMarkerStyle(S.kFullSquare)
    else:
        data.SetColor(S.kMagenta + 1).SetMarkerStyle(S.kFullCircle)
    plot[2].SetRefFunc("1").SetLine(S.kDashed, 2.0, line)


def ratio_of_defaults(plot, set_color):
    """two histograms in the default colours above the ratio of the second to the first, in the default colour or one set"""
    add_data(plot[1], "hist")
    add_data(plot[1], "hist_var")
    data = plot[2].AddRatio(["hist_var", "inputs"], ["hist", "inputs"])
    if set_color:
        data.SetColor(S.kMagenta + 1)


def ratio_with_copy(plot, first, line):
    """a histogram in this colour and a scaled copy of it in blue above the ratio of the histogram to itself, the reference line in this colour"""
    add_data(plot[1], "hist").SetColor(first)
    add_data(plot[1], "hist").SetColor(S.kBlue + 1).Scale(1.1)
    plot[2].AddRatio(["hist", "inputs"], ["hist", "inputs"])
    plot[2].SetRefFunc("1").SetLine(S.kDashed, 2.0, line)


def bars(contents):
    """a histogram from 0 to 10 with these contents"""
    h = ROOT.TH1D("bars", "", len(contents), 0.0, 10.0)
    for i, content in enumerate(contents):
        h.SetBinContent(i + 1, content)
    return h


def graph(points):
    """a graph of these points"""
    g = ROOT.TGraph(len(points))
    for i, (x, y) in enumerate(points):
        g.SetPoint(i, x, y)
    return g


def errors(points, ex, ey):
    """a graph with errors of these points"""
    g = ROOT.TGraphErrors(len(points))
    for i, (x, y) in enumerate(points):
        g.SetPoint(i, x, y)
        g.SetPointError(i, ex, ey)
    return g


# inputs whose place in a frame from 0 to 10 is known: a column of points at x = 3, three flat rows of points, a line rising from 1 to 10,
# points all over the frame, 300 and 20 points in a row; points over four decades of x or of y; a row of points with errors, a band
# around it reaching beyond its ends, 20 points with errors; values rising to 1 and staying there; values close to 1, and with one far out;
# points all over the frame up to 9 with a single one at 10
OWN = {
    "column": graph([(3.0, 1.0 + i) for i in range(9)]),
    "low": graph([(1.0 + i, 2.0) for i in range(9)]),
    "mid": graph([(1.0 + i, 5.0) for i in range(9)]),
    "high": graph([(1.0 + i, 8.0) for i in range(9)]),
    "rising": graph([(1.0 + 0.9 * i, 1.0 + i) for i in range(10)]),
    "all_over": graph([(0.35 + 0.66 * i, 0.35 + 0.66 * j) for i in range(15) for j in range(15)]),
    "dense": graph([(0.5 + 0.03 * i, 5.0) for i in range(300)]),
    "sparse": graph([(0.5 + 0.45 * i, 5.0) for i in range(20)]),
    "decades_x": graph([(10.0 ** (0.2 * i), 1.0 + i) for i in range(20)]),
    "decades_y": graph([(1.0 + i, 10.0 ** (0.2 * i)) for i in range(30)]),
    "near_one": graph([(0.5 + 0.45 * i, 1.0 + 0.01 * ((i * 7) % 5 - 2)) for i in range(20)]),
    "mid_errors": errors([(1.0 + i, 5.0) for i in range(9)], 0.3, 0.3),
    "low_errors": errors([(1.0 + i, 0.3) for i in range(9)], 0.0, 0.35),
    "mid_band": errors([(0.5 + 0.5 * i, 5.0) for i in range(19)], 0.0, 1.5),
    "wide_band": errors([(0.5 + 0.5 * i, 5.0) for i in range(19)], 0.0, 2.5),
    "sparse_errors": errors([(0.5 + 0.45 * i, 5.0) for i in range(20)], 0.0, 1.0),
    "to_one": graph([(0.5 + 0.45 * i, min(1.0, 0.1 * i)) for i in range(20)]),
    "far_out": graph([(0.5 + 0.45 * i, 3.0 if i == 7 else 1.0 + 0.01 * ((i * 7) % 5 - 2)) for i in range(20)]),
    "bars": bars([1.0 + i for i in range(10)]),
    "peak": graph([(0.05 + 0.1 * i, 10.0 if i == 50 else 9.3 * ((i % 10) + 0.5) / 10.0) for i in range(100)]),
}


def framed(plot, *names):
    """own inputs in a frame from 0 to 10; returns the pad"""
    plot[1]["X"].SetRange(0, 10)
    plot[1]["Y"].SetRange(0, 10)
    for name in names:
        plot[1].AddData(name, "own")
    return plot[1]


def labelled(plot, names, colors=(S.kBlue + 1, S.kRed + 1, S.kGreen + 2)):
    """own inputs in these colours with a legend, its rows in the order given"""
    pad = framed(plot)
    for name, color in zip(names, colors):
        pad.AddData(name, "own").SetColor(color).SetMarkerStyle(S.kFullCircle).SetLegendLabel(name)
    pad.AddLegend()


def covered(plot, order):
    """two own inputs in this order: points with errors and an opaque band around them, or small markers and large ones on the same points"""
    pad = framed(plot)
    looks = {
        "mid_errors": lambda d: d.SetMarkerStyle(S.kFullCircle).SetColor(S.kBlue + 1),
        "mid_band": lambda d: d.SetDrawOption(S.band).SetFill(1001, S.kOrange, 1.0),
        "small": lambda d: d.SetMarker(S.kFullCircle, 1.0, S.kBlue + 1),
        "large": lambda d: d.SetMarker(S.kFullCircle, 2.0, S.kRed + 1),
    }
    for name in order:
        looks[name](pad.AddData("mid" if name in ("small", "large") else name, "own"))


def on_frame(plot, top):
    """values rising to 1 as points, in a y range from 0 to top"""
    plot[1].AddData("to_one", "own").SetDrawOption(S.points)
    plot[1]["Y"].SetRange(0, top)


def two_colours(plot):
    """two own inputs in different colours without a legend"""
    for name, color in (("low", S.kBlue + 1), ("high", S.kRed + 1)):
        framed(plot).AddData(name, "own").SetColor(color)


def one_input_twice(plot):
    """one own input drawn twice in different colours without a legend, as error boxes and as points"""
    pad = framed(plot)
    pad.AddData("low", "own").SetDrawOption(S.boxes_nomarkers).SetFill(1001, S.kBlue - 9)
    pad.AddData("low", "own").SetColor(S.kBlue + 1)


def ending_at(plot, end):
    """30 points at x from 1 to 30, over decades of y, in an x range from 0 to this end; returns the data"""
    plot[1]["X"].SetRange(0, end)
    plot[1]["Y"].SetLog()
    return plot[1].AddData("decades_y", "own").SetDrawOption(S.points)


def two_sizes(pad):
    """two graphs with markers of the same style in different sizes"""
    add_data(pad, "graph_errors").SetMarkerStyle(S.kFullCircle).SetMarkerSize(1.0).SetColor(S.kBlue + 1)
    add_data(pad, "graph_asymm").SetMarkerStyle(S.kFullCircle).SetMarkerSize(2.2).SetColor(S.kRed + 1)


def unframed(plot, name, log=""):
    """an own input in the frame it sets, with these axes logarithmic; returns the pad"""
    plot[1].AddData(name, "own")
    for axis in log:
        plot[1][axis].SetLog()
    return plot[1]


# name: (text of the hint, base plot, the plot with the flaw, the plot without it)
PAIRS = {
    "ticks": ("lies on the ticks", "1d", lambda p: (add_data(p[1], "hist"), p[1].AddText(0.0, 1.0, "text")), lambda p: (add_data(p[1], "hist"), p[1].AddText(0.3, 0.7, "text"))),
    "close_to_ticks": ("is close to the ticks at the left edge", "1d", lambda p: framed(p, "column").AddText(0.01, 0.6, "text"), lambda p: framed(p, "column").AddText(0.1, 0.6, "text")),
    "on_data": ("There is free room for it", "1d", lambda p: framed(p, "column").AddText(0.27, 0.6, "text"), lambda p: framed(p, "column").AddText(0.5, 0.6, "text")),
    "touching": ("touches drawn data", "1d", lambda p: framed(p, "column").AddText(0.299, 0.6, "text").SetBorderWidth(1.0), lambda p: framed(p, "column").AddText(0.5, 0.6, "text").SetBorderWidth(1.0)),
    "wider": ("It is wider than the frame", "1d", lambda p: framed(p, "column").AddText(0.05, 0.9, LONG), lambda p: framed(p, "column").AddText(0.05, 0.9, "text")),
    "no_room": ("Room above the data holds it: SetRoomAboveMax(", "1d", lambda p: labelled(p, ["all_over"]), lambda p: (unframed(p, "all_over").AddLegend(), p[1]["Y"].SetRoomAboveMax(0.2))),
    "aligned": ("nearly share their left edge", "1d", lambda p: (add_data(p[1], "hist"), two_texts(p[1], 0.006)), lambda p: (add_data(p[1], "hist"), two_texts(p[1], 0.0))),
    "overlap": ("lies on another box", "1d", lambda p: (add_data(p[1], "hist"), p[1].AddText(0.3, 0.8, "a longer text"), p[1].AddText(0.44, 0.79, "another text")), lambda p: (add_data(p[1], "hist"), p[1].AddText(0.3, 0.8, "a longer text"), p[1].AddText(0.3, 0.6, "another text"))),
    "small_text": ("of the size of the axis labels", "1d", lambda p: (add_data(p[1], "hist"), p[1].AddText("small").SetTextSize(0.018)), lambda p: (add_data(p[1], "hist"), p[1].AddText("normal"))),
    "same_rows": ("has more than one row", "1d", lambda p: rows(p[1], ("data", "data", "model")), lambda p: rows(p[1], ("data", "fit", "model"))),
    "object_name": ("shows the name of the object", "1d", lambda p: rows(p[1], ("data", "hist_var", "model")), lambda p: rows(p[1], ("data", "variable bins", "model"))),
    "repeated_words": ("rows of legend 1 of pad 1 repeat", "1d", lambda p: rows(p[1], ("measured cross section of process A", "measured cross section of process B", "measured cross section of process C")), lambda p: rows(p[1], ("process A", "process B", "process C"))),
    "legend_order": ("run from the lowest curve to the highest", "1d", lambda p: labelled(p, ["low", "mid", "high"]), lambda p: labelled(p, ["high", "mid", "low"])),
    "long_title": ("is longer than its room", "1d", lambda p: (add_data(p[1], "hist"), p[1]["Y"].SetTitle(LONG)), lambda p: (add_data(p[1], "hist"), p[1]["Y"].SetTitle("a title"))),
    "one_log_label": ("holds one power of ten", "1d", lambda p: unframed(p, "rising", "Y")["Y"].SetRange(2, 50).SetMoreLogLabels(False), lambda p: unframed(p, "rising", "Y")["Y"].SetRange(0.5, 500)),
    "cut_off": ("they reach up to 10; the first data, or the data set with SetDefinesFrame, decides the frame: a Y range holding that shows them: plot[1]['Y'].SetRange(0, 11)", "1d", lambda p: unframed(p, "rising")["Y"].SetRange(0, 6), lambda p: unframed(p, "rising")["Y"].SetRange(0, 12)),
    "log_tail": ("lie below it: cut off", "1d", lambda p: unframed(p, "rising")["Y"].SetRange(2, 50), lambda p: unframed(p, "rising", "Y")["Y"].SetRange(2, 50)),
    "log_x": ("a log X axis (plot[1]['X'].SetLog())", "1d", lambda p: unframed(p, "decades_x"), lambda p: unframed(p, "decades_x", "X")),
    "log_y": ("a log Y axis", "1d", lambda p: unframed(p, "decades_y"), lambda p: unframed(p, "decades_y", "Y")),
    "far_out": ("a few values far out set the range", "1d", lambda p: unframed(p, "far_out").SetRefFunc("1"), lambda p: unframed(p, "near_one").SetRefFunc("1")),
    "marker_size": ("of the area of those of data", "1d", lambda p: markers(p[1], S.kFullDiamond), lambda p: markers(p[1], S.kFullSquare)),
    "marker_same_style": ("of the area of those of data", "1d", lambda p: markers(p[1], S.kFullDiamond), lambda p: two_sizes(p[1])),
    "merging": ("merge into a band", "1d", lambda p: framed(p).AddData("dense", "own").SetMarkerStyle(S.kFullCircle), lambda p: framed(p).AddData("sparse", "own").SetMarkerStyle(S.kFullCircle)),
    "covered_band": ("cannot be seen: data 2 drawn after it covers it", "1d", lambda p: covered(p, ("mid_errors", "mid_band")), lambda p: covered(p, ("mid_band", "mid_errors"))),
    "covered_markers": ("cannot be seen: data 2 drawn after it covers it", "1d", lambda p: covered(p, ("small", "large")), lambda p: covered(p, ("large", "small"))),
    "hbar_cut": ("beyond its right edge: cut off", "1d", lambda p: p[1].AddData("bars", "own").SetDrawOption(S.hbars) and p[1]["X"].SetRange(0, 6), lambda p: p[1].AddData("bars", "own").SetDrawOption(S.hbars) and p[1]["X"].SetRange(0, 11)),
    "hbar_narrow": ("The bars of pad 1 lie within", "1d", lambda p: p[1].AddData("bars", "own").SetDrawOption(S.hbars) and p[1]["Y"].SetRange(0, 100), lambda p: p[1].AddData("bars", "own").SetDrawOption(S.hbars) and p[1]["Y"].SetRange(0, 10)),
    "bars_tiny": ("the markers vanish in the bars. Larger markers (SetMarkerSize(0.4)) show them", "1d", lambda p: framed(p).AddData("sparse_errors", "own").SetMarkerSize(0.2).SetLineWidth(2.0), lambda p: framed(p).AddData("sparse_errors", "own").SetMarkerSize(1.0).SetLineWidth(2.0)),
    "bars": ("the markers vanish in the bars", "1d", lambda p: framed(p).AddData("sparse_errors", "own").SetMarkerSize(0.5).SetLineWidth(6.0), lambda p: framed(p).AddData("sparse_errors", "own").SetMarkerSize(1.0).SetLineWidth(6.0)),
    "on_frame": ("10 of the 20 points of data 1 of pad 1 sit on the upper edge of the frame, its line runs through their markers: plot[1]['Y'].SetRange(0, 1.05)", "1d", lambda p: on_frame(p, 1.0), lambda p: on_frame(p, 1.1)),
    "on_frame_zero": ("sits on the lower edge", "1d", lambda p: (on_frame(p, 1.1), p[1]["Y"].SetRange(0.1, 1.1)), lambda p: (on_frame(p, 1.1), p[1]["Y"].SetRange(-1e-5, 1.1))),
    "dot_marker": ("the dot marker of one pixel: SetMarkerStyle(kFullCircle)", "1d", lambda p: markers(p[1], S.kDot), lambda p: markers(p[1], S.kFullSquare)),
    "faint": ("hardly stands out from the background", "1d", lambda p: markers(p[1], S.kFullSquare, S.kYellow), lambda p: markers(p[1], S.kFullSquare, S.kOrange + 7)),
    "close_colours": ("colours hard to tell apart", "1d", lambda p: labelled(p, ["low", "high"], (S.kRed + 1, S.kRed + 2)), lambda p: labelled(p, ["low", "high"], (S.kRed + 1, S.kBlue + 1))),
    "ratio_look": ("show the same input", "1d_ratio", lambda p: ratio(p, False, S.kGreen + 2), lambda p: ratio(p, True, S.kGreen + 2)),
    "reference_line": ("The reference line of pad 2 is not in the colour", "1d_ratio", lambda p: ratio(p, True, S.kGray + 2), lambda p: ratio(p, True, S.kGreen + 2)),
    "no_legend": ("and the plot has no legend", "1d", two_colours, lambda p: labelled(p, ["low", "high"])),
    "ratio_defaults": ("show the same input", "1d_ratio", lambda p: ratio_of_defaults(p, True), lambda p: ratio_of_defaults(p, False)),
    "one_input": ("and the plot has no legend", "1d", two_colours, one_input_twice),
    "accepted": ("and the plot has no legend", "1d", two_colours, lambda p: (two_colours(p), p[1].AcceptHint("no-legend"))),
    "accepted_all": ("and the plot has no legend", "1d", two_colours, lambda p: (two_colours(p), p[0].AcceptHint("no-legend"))),
    "accepted_untitled": ("labels but no title", "1d", lambda p: unframed(p, "rising"), lambda p: (unframed(p, "rising"), p[1].AcceptHint("untitled-axis"))),
    "accepted_ignored": ("is ignored: the pad has no z axis", "1d", lambda p: unframed(p, "rising")["Z"].SetRoomAboveMax(0.2), lambda p: (unframed(p, "rising")["Z"].SetRoomAboveMax(0.2), p[1].AcceptHint("ignored-setting"))),
    "untitled": ("labels but no title", "1d", lambda p: unframed(p, "rising"), lambda p: (unframed(p, "rising")["X"].SetTitle("x"), p[1]["Y"].SetTitle("y"))),
    "narrow_x": ("of the width of its x axis, from 1 to 9.1, the rest of the frame is empty: plot[1]['X'].SetRange(0.5, 9.6)", "1d", lambda p: unframed(p, "rising")["X"].SetRange(0, 100), lambda p: unframed(p, "rising")["X"].SetRange(0, 12)),
    "cut_tail": ("1 of the 30 points of data 1 (decades_y:own) of pad 1 not shown, beyond the ends of the X axis (0 to 29.5)", "1d", lambda p: ending_at(p, 29.5), lambda p: ending_at(p, 20)),
    "cut_tail_projection": ("not shown, beyond the ends of the X axis", "1d", lambda p: ending_at(p, 29.5), lambda p: ending_at(p, 29.5).SetRangeX(0, 40)),
    "headroom": ("The data of pad 1 reaches only 34% of the height of the frame", "1d", lambda p: unframed(p, "rising")["Y"].SetRange(0, 30), lambda p: unframed(p, "rising")["Y"].SetRange(0, 12)),
    "headroom_used": ("of the height of the frame, more room than the boxes above it need", "1d", lambda p: unframed(p, "mid")["Y"].SetRange(0, 10), lambda p: (unframed(p, "mid")["Y"].SetRange(0, 10), p[1].AddText(0.1, 0.95, ["one", "two", "three", "four", "five", "six"]))),
    "headroom_reference": ("of the height of the frame, more room than the boxes above it need", "1d", lambda p: unframed(p, "mid")["Y"].SetRange(0, 10), lambda p: (unframed(p, "mid").SetRefFunc("8"), p[1]["Y"].SetRange(0, 10))),
    "line_on_frame": ("The reference line of pad 1 at 0.02 runs along the lower edge of the frame", "1d", lambda p: (unframed(p, "to_one").SetRefFunc("0.02"), p[1]["Y"].SetRange(0, 1.1)), lambda p: (unframed(p, "to_one").SetRefFunc("0.5"), p[1]["Y"].SetRange(0, 1.1))),
    "few_labels": ("The Y axis of pad 1 shows 2 labels, too few to read values off", "1d", lambda p: unframed(p, "rising")["Y"].SetRange(0, 11).SetNumDivisions(1), lambda p: unframed(p, "rising")["Y"].SetRange(0, 11).SetNumDivisions(505)),
    "title_beyond": ("The title of the Y axis of pad 1 reaches beyond the left edge of the pad", "1d", lambda p: unframed(p, "rising")["Y"].SetTitle("values").SetTitleOffset(3.0), lambda p: unframed(p, "rising")["Y"].SetTitle("values")),
    "hollow_band": (
        "Only the outline of the band of data 1 of pad 1 is drawn",
        "1d",
        lambda p: framed(p).AddData("wide_band", "own").SetDrawOption(S.band).SetColor(S.kBlue + 1).SetAlpha(0.3),
        lambda p: framed(p).AddData("wide_band", "own").SetDrawOption(S.band).SetColor(S.kBlue + 1).SetAlpha(0.3).SetFillStyle(0),
    ),
    "hollow_boxes": (
        "Only the outline of the boxes of data 1 of pad 1 is drawn",
        "1d",
        lambda p: framed(p).AddData("mid_errors", "own").SetDrawOption(S.boxes_nomarkers).SetFillColor(S.kBlue + 1).SetFillAlpha(0.3),
        lambda p: framed(p).AddData("mid_errors", "own").SetDrawOption(S.boxes_nomarkers).SetColor(S.kBlue + 1),
    ),
    "bars_cut": ("Error bars of data 1 (mid_errors:own) end beyond the frame of pad 1, cut off at 9 points: plot[1]['Y'].SetRange(", "1d", lambda p: framed(p, "mid_errors")["Y"].SetRange(4.0, 5.2), lambda p: framed(p, "mid_errors")["Y"].SetRange(4.0, 5.4)),
    "bars_to_zero": ("Error bars of data 1 (low_errors:own) end beyond the frame of pad 1, cut off at 9 points", "1d", lambda p: framed(p, "low_errors")["Y"].SetRange(0.1, 1.0), lambda p: framed(p, "low_errors")["Y"].SetRange(0.0, 1.0)),
    "bars_far_out": ("Error bars of data 1 (mid_errors:own) end beyond the frame of pad 1", "1d", lambda p: framed(p, "mid_errors")["Y"].SetRange(4.6, 5.2), lambda p: framed(p, "mid_errors")["Y"].SetRange(4.9, 5.1)),
    "two_colours": (
        "The error bars of data 1 of pad 1 have another colour than its markers: only the colour of the markers is set",
        "1d",
        lambda p: framed(p).AddData("mid_errors", "own").SetMarkerColor(S.kRed + 1),
        lambda p: framed(p).AddData("mid_errors", "own").SetMarkerColor(S.kRed + 1).SetLineColor(S.kBlue + 1),
    ),
    "two_colours_line": ("only the colour of the error bars is set", "1d", lambda p: framed(p).AddData("mid_errors", "own").SetLineColor(S.kRed + 1), lambda p: framed(p).AddData("mid_errors", "own").SetColor(S.kRed + 1)),
    "map_scale": ("and the plot has no colour scale", "2d", lambda p: add_data(p[1], "hist2d").SetDrawOption("col"), lambda p: add_data(p[1], "hist2d").SetDrawOption("colz")),
    "dollar": ("contains $: ROOT draws it as it is", "1d", lambda p: unframed(p, "rising")["X"].SetTitle("$p_T$ (GeV)"), lambda p: unframed(p, "rising")["X"].SetTitle("p_{T} (GeV)")),
    "backslash": ("contains \\alpha: with a backslash ROOT draws it as TMathText", "1d", lambda p: unframed(p, "rising").AddText("\\alpha = 0.5"), lambda p: unframed(p, "rising").AddText("#alpha = 0.5")),
    "backslash_unknown": ("contains \\mathrm: with a backslash ROOT draws it as TMathText, in another font and without its spaces. TLatex has no #mathrm", "1d", lambda p: unframed(p, "rising").AddText("\\mathrm{GeV}"), lambda p: unframed(p, "rising").AddText("GeV")),
    "backslash_known": ("contains \\subseteq: with a backslash ROOT draws it as TMathText, in another font and without its spaces. TLatex writes #subseteq", "1d", lambda p: unframed(p, "rising").AddText("A \\subseteq B"), lambda p: unframed(p, "rising").AddText("A #subseteq B")),
    "code_title": ("('pt_reco') reads as a name in code", "1d", lambda p: unframed(p, "rising")["Y"].SetTitle("pt_reco"), lambda p: unframed(p, "rising")["Y"].SetTitle("p_{T}")),
    "code_text": ("('nTracks') reads as a name in code, not as the quantity: a reader needs what it is, e.g.", "1d", lambda p: unframed(p, "rising").AddText("nTracks"), lambda p: unframed(p, "rising").AddText(["PbPb", "MadGraph", "FastJet"])),
    "reference_line_black": ("The reference line of pad 2 is not in the colour", "1d_ratio", lambda p: ratio_with_copy(p, S.kGreen + 2, S.kGray + 2), lambda p: ratio_with_copy(p, S.kBlack, S.kBlack)),
}

p = Project("style_hints", bases=("1d", "1d_ratio", "1d_2x1", "2d"))
p.inputs()
p.source("own", OWN)
for name, (text, base, flawed, clean) in PAIRS.items():
    for variant, define in (("flawed", flawed), ("clean", clean)):
        plot = S.Plot(f"{name}_{variant}", "hints", base)
        define(plot)
        p.pm.AddPlot(plot)

# one input as an area in one plot and as a band in another, the same fill set: its line colour (area) is not compared with its fill colour (band)
for alias in ("area", "band"):
    plot = S.Plot(f"fill_as_{alias}", "hints", "1d")
    plot[1].AddData("mid_band", "own").SetDrawOption(getattr(S, alias)).SetFill(1001, S.kOrange, 1.0)
    p.pm.AddPlot(plot)

# the plain ratio plot: two inputs in the default colours above the ratio of the first to the second, the black line of the base plot
plot = S.Plot("ratio_to_second", "hints", "1d_ratio")
add_data(plot[1], "hist")
add_data(plot[1], "hist_var")
plot[2].AddRatio(["hist", "inputs"], ["hist_var", "inputs"])
p.pm.AddPlot(plot)


def shared_y(plot, top):
    """two touching panels sharing y, the first one setting its range up to top; the points of the second rise to 10"""
    plot[1].AddData("low", "own")
    plot[2].AddData("rising", "own")
    plot[1]["Y"].SetRange(0, top)


# the remedies the hints name, applied to the letter, remove them, without a hint at the values they cut off on purpose
# name: (base plot, the plot with the flaw, the id of its hint, the remedy it names, the plot with that remedy applied)
REMEDIES = {
    "shared_range": ("1d_2x1", lambda p: shared_y(p, 6), "data-cut-off", "plot[1]['Y'].SetRange(0, 11)", lambda p: shared_y(p, 11)),
    "far_out": (
        "1d",
        lambda p: unframed(p, "far_out").SetRefFunc("1"),
        "outliers-set-range",
        "plot[1]['Y'].SetRange(0.96, 1.04) shows the differences (the values far out are then cut off on purpose: plot[1].AcceptHint(\"data-cut-off\"))",
        lambda p: (unframed(p, "far_out").SetRefFunc("1"), p[1]["Y"].SetRange(0.96, 1.04), p[1].AcceptHint("data-cut-off")),
    ),
    "cut_tail": ("1d", lambda p: ending_at(p, 29.5), "cut-tail", "plot[1]['X'].SetRange(0, 30)", lambda p: ending_at(p, 30)),
    "headroom": ("1d", lambda p: unframed(p, "rising")["Y"].SetRange(0, 30), "empty-headroom", "plot[1]['Y'].SetRange(0, 10.7)", lambda p: unframed(p, "rising")["Y"].SetRange(0, 10.7)),
    "line_on_frame": ("1d", lambda p: (unframed(p, "to_one").SetRefFunc("0.02"), p[1]["Y"].SetRange(0, 1.1)), "reference-line-on-frame", "plot[1]['Y'].SetRange(-0.11, 1.1)", lambda p: (unframed(p, "to_one").SetRefFunc("0.02"), p[1]["Y"].SetRange(-0.11, 1.1))),
    "few_labels": ("1d", lambda p: unframed(p, "rising")["Y"].SetRange(0, 11).SetNumDivisions(1), "few-labels", "plot[1]['Y'].SetNumDivisions(503)", lambda p: unframed(p, "rising")["Y"].SetRange(0, 11).SetNumDivisions(503)),
    "title_offset": ("1d", lambda p: unframed(p, "rising")["Y"].SetTitle("values").SetTitleOffset(3.0), "title-beyond-pad", "plot[1]['Y'].SetTitleOffset(1.53)", lambda p: unframed(p, "rising")["Y"].SetTitle("values").SetTitleOffset(1.53)),
    "title_margin": ("1d", lambda p: unframed(p, "rising")["Y"].SetTitle("values").SetNoExponent().SetRange(0, 1e10), "title-beyond-pad", "plot[1].SetLeftMargin(0.18)", lambda p: (unframed(p, "rising")["Y"].SetTitle("values").SetNoExponent().SetRange(0, 1e10), p[1].SetLeftMargin(0.18))),
    "hollow_band": ("1d", lambda p: framed(p).AddData("wide_band", "own").SetDrawOption(S.band).SetColor(S.kBlue + 1).SetAlpha(0.3), "hollow-fill", "SetFillStyle(1001)", lambda p: framed(p).AddData("wide_band", "own").SetDrawOption(S.band).SetColor(S.kBlue + 1).SetAlpha(0.3).SetFillStyle(1001)),
    "bars_cut": ("1d", lambda p: framed(p, "mid_errors")["Y"].SetRange(4.0, 5.2), "error-bars-cut", "plot[1]['Y'].SetRange(", lambda p: framed(p, "mid_errors")["Y"].SetRange(4.0, 5.4)),
    "two_colours": ("1d", lambda p: framed(p).AddData("mid_errors", "own").SetMarkerColor(S.kRed + 1), "marker-line-colours", "SetColor sets both", lambda p: framed(p).AddData("mid_errors", "own").SetColor(S.kRed + 1)),
    "beside_peak": ("1d", lambda p: framed(p, "peak").AddText("a text beside it"), "no-free-space", "SetRoomAboveMax(0.10)", lambda p: (unframed(p, "peak").AddText("a text beside it"), p[1]["Y"].SetRoomAboveMax(0.10))),
}
for name, (base, flawed, _, _, applied) in REMEDIES.items():
    for variant, define in (("flawed", flawed), ("applied", applied)):
        plot = S.Plot(f"{name}_{variant}", "remedies", base)
        define(plot)
        p.pm.AddPlot(plot)
# the position a hint names for a box is one to set for it, in the coordinates of the box: set to the letter, the hints at it are gone
# name: (the id of the hint, where the text is put, the setter of its coordinates if not those of the frame)
POSITIONS = {
    "on_data_frame": ("box-on-data", (0.27, 0.6), None),
    "on_data_pad": ("box-on-data", (0.36, 0.6), "SetPadCoordinates"),
    "on_data_user": ("box-on-data", (2.7, 6.0), "SetUserCoordinates"),
    "near_ticks_frame": ("box-near-ticks", (0.01, 0.6), None),
}


def text_at(name, group, position, system):
    """a plot with a text at a position in a coordinate system beside the column of points at x = 3"""
    plot = S.Plot(name, group, "1d")
    box = framed(plot, "column").AddText(*position, "text")
    if system:
        getattr(box, system)()
    p.pm.AddPlot(plot)


for name, (_, position, system) in POSITIONS.items():
    text_at(name, "positions", position, system)
# an input in two plots with other colours set and other x titles; the second plot accepts one of the two hints across plots
# name: the hint the second plot accepts
ACROSS = {"low": "look-across-plots", "mid": "title-across-plots"}
for name, accepted in ACROSS.items():
    for variant, color in (("first", S.kRed + 1), ("second", S.kBlue + 1)):
        plot = S.Plot(f"{name}_{variant}", "across", "1d")
        framed(plot, name).GetData(1).SetColor(color)
        plot[1]["X"].SetTitle(f"the {variant} quantity")
        if variant == "second":
            plot[1].AcceptHint(accepted)
        p.pm.AddPlot(plot)
remedied = p.plot("^remedies$")
for name, (_, _, hintID, remedy, _) in REMEDIES.items():
    given = {variant: [line for line in remedied.hints(f"[{hintID}]") + remedied.hints("[data-cut-off]") * (variant == "applied") if f"Plot {name}_{variant} from group " in line] for variant in ("flawed", "applied")}
    check(f"the hint {hintID} names the remedy {remedy}: {name}", len(given["flawed"]) == 1 and remedy in given["flawed"][0], " | ".join(given["flawed"]))
    check(f"the remedy of the hint {hintID} applied to the letter removes it, with no hint at values cut off: {name}", remedied.pad(f"{name}_applied", "remedies") is not None and not given["applied"], " | ".join(given["applied"]))

placed = p.plot("^positions$")
named = {}
for name, (hintID, _, system) in POSITIONS.items():
    given = [line for line in placed.hints(f"[{hintID}]") if f"Plot {name} from group " in line]
    coordinates = (system or "SetFrameCoordinates")[3:-11].lower()
    found = re.search(rf"upper left corner (?:at|to) \(([^,()]+), ([^,()]+)\) in {coordinates} coordinates", given[0]) if len(given) == 1 else None
    check(f"the hint {hintID} names a position in {coordinates} coordinates: {name}", found is not None, " | ".join(given))
    if found:
        named[name] = (float(found.group(1)), float(found.group(2)))
        text_at(name, "positions_set", named[name], system)
plot = S.Plot("many_close", "hints", "1d")
labelled(plot, ["low"] * 6, [(0.6 + 0.02 * i, 0.0, 0.0) for i in range(6)])
p.pm.AddPlot(plot)
p.pm.SaveProject()
moved = p.plot("^positions_set$") if named else None
for name, (hintID, _, _) in POSITIONS.items():
    left = [line for line in moved.hints("[box-") if f"Plot {name} from group " in line] if name in named else ["no position named"]
    check(f"the position the hint {hintID} names, set to the letter, leaves no hint at the box: {name}", not left and moved.pad(name, "positions_set") is not None, " | ".join(left))

# as files of the plot, and as pictures of twice the size: sizes in pixels are scaled, what a hint is about is not
for scale in (1, 2):
    if scale != 1:
        p.srp("bitmapscale", str(scale))
    run = p.plot(mode="root+" if scale == 1 else "png")
    check(f"scale {scale}: the plots are made without errors", not run.errors(), " | ".join(run.errors()[:3]))
    for name, (text, base, flawed, clean) in PAIRS.items():
        hints = run.hints(text)
        got = {variant: [line for line in hints if f"Plot {name}_{variant} from group " in line] for variant in ("flawed", "clean")}
        check(f"scale {scale}: the hint '{text}' is given for the plot with the flaw: {name}", len(got["flawed"]) >= 1, f"hints of the plot: {run.hints(f'Plot {name}_flawed from group ')}")
        check(f"scale {scale}: the hint '{text}' is not given for the plot without the flaw: {name}", not got["clean"], f"{got['clean']}")
    without_id = [line for line in run.hints("") if not re.search(r" \[[a-z0-9-]+\]$", line)]
    check(f"scale {scale}: every hint ends with its id", not without_id, " | ".join(without_id[:3]))

# across the plots of the run: an input beside the same inputs with other colours set (close_colours), an input giving the frame with
# other x titles (dollar); not an input drawn with the default colours of its pads only
check("an input beside the same inputs with other colours set in two plots: a hint", run.hints("Input high:own is drawn with another colour"), " | ".join(run.hints("across-plots")))
check("an input giving the frame with other x titles in two plots: a hint", run.hints("Input rising:own gives the frame"), " | ".join(run.hints("across-plots")))
# each of the two is accepted on its own: the other one is still given
across = p.plot("^across$")
for name, accepted in ACROSS.items():
    given = {"look-across-plots": across.hints(f"Input {name}:own is drawn with another colour"), "title-across-plots": across.hints(f"Input {name}:own gives the frame")}
    other = next(hintID for hintID in given if hintID != accepted)
    check(f"a pad accepting {accepted}: that hint is not given, {other} still is", not given[accepted] and len(given[other]) == 1, " | ".join(across.hints("across-plots")))
# the remedies the hints name do what they say: a marker size that no longer merges (8 pixels per unit, merging below a third of the width)
for apart, size in re.findall(r"lie ([0-9.]+) pixels apart .*?SetMarkerSize\(([0-9.]+)\)", "\n".join(run.hints("merge into a band"))):
    check(f"merging markers: SetMarkerSize({size}) no longer merges at {apart} pixels apart", 0.33 * 8 * float(size) <= float(apart) + 0.05, f"{0.33 * 8 * float(size):.2f} pixels")
check("an input drawn as area and as band with the same fill: no hint across plots", not run.hints("Input mid_band:own is drawn"), " | ".join(run.hints("Input mid_band:own")))
check("the black reference line of the base plot beside a denominator in a default colour: no hint", not [line for line in run.hints("The reference line") if "Plot ratio_to_second " in line], " | ".join(run.hints("The reference line")))
gradient = run.hints("Plot many_close from group ")
check("data of a pad in the colours of a gradient: one hint for all pairs of close colours", sum("[close-colours]" in line for line in gradient) == 1 and any("Data 1 and data 2 of pad 1 (and 14 more pairs)" in line for line in gradient), " | ".join(gradient))
check("an input with default colours only: no hint across plots", not run.hints("Input decades_y:own is drawn"), " | ".join(run.hints("Input decades_y:own")))

# values cut off at the top are a warning where no hints are shown and the plot chose no y range: not with a range set for the pad or for
# all pads, data marked to give the frame, a frame of its own or the hint accepted
CUT = {
    "nothing_chosen": (True, lambda p: None),
    "x_range_set": (True, lambda p: p[1]["X"].SetRange(0, 10)),
    "range_set": (False, lambda p: p[1]["Y"].SetRange(0, 6)),
    "range_set_for_all": (False, lambda p: p[0]["Y"].SetMaxRange(6)),
    "frame_data_marked": (False, lambda p: p[1].GetData(1).SetDefinesFrame()),
    "frame_set": (False, lambda p: p[1].SetFrame("low", "own")),
    "accepted": (False, lambda p: p[1].AcceptHint("data-cut-off")),
}
for name, (_, choose) in CUT.items():
    plot = S.Plot(name, "cut", "1d")
    for data in ("mid_errors", "rising"):
        plot[1].AddData(data, "own")
    choose(plot)
    p.pm.AddPlot(plot)
p.pm.SaveProject()
for verbosity in ("warning", "info", "hint"):
    cut = p.plot("^cut$", env={"SCIROOPLOT_VERBOSITY": verbosity})
    for name, (warns, _) in CUT.items():
        said = [line for line in cut.warnings() if f"Plot {name} from group cut" in line and "of data rising:own in pad 1 lie above or below the frame and are cut off" in line and "plot[1]['Y'].SetRange(" in line]
        check(f"values cut off, {name}, verbosity {verbosity}: {'a' if warns and verbosity != 'hint' else 'no'} warning", len(said) == (warns and verbosity != "hint"), " | ".join(cut.warnings()))
    check(f"values cut off, verbosity {verbosity}: {'a hint' if verbosity == 'hint' else 'no hint'}", bool(cut.hints("[data-cut-off]")) == (verbosity == "hint"), " | ".join(cut.hints()))

# the count at the end of the run, and the strict mode
check("the run ends with the number of hints and of the plots they are in", re.search(r"\[ HINT \]\S* \d+ hints in \d+ plots\.", run.log) is not None, run.log[-300:])
strict = {"SCIROOPLOT_STRICT": "1", "SCIROOPLOT_VERBOSITY": "warning"}
flawed = p.plot("^hints$", "^no_legend_flawed$", env=strict)
check("strict: a hint fails the run", flawed.rc == 1 and flawed.errors("SCIROOPLOT_STRICT"), f"exit status {flawed.rc}: {flawed.log[-300:]}")
check("strict: the hints are shown at verbosity warning", flawed.hints("[no-legend]") and "2 hints in 1 plot." in flawed.log, flawed.log[-300:])
clean = p.plot("^hints$", "^untitled_clean$", env=strict)
check("strict: a run without hints passes", clean.rc == 0 and "No hints." in clean.log, f"exit status {clean.rc}: {clean.log[-300:]}")
# only a value saying yes switches the strict mode on (in any case of its letters); one saying neither is reported and ignored
for value, on in (("true", True), ("ON", True), ("yes", True), ("0", False), ("false", False), ("off", False), ("No", False), ("maybe", False)):
    valued = p.plot("^hints$", "^no_legend_flawed$", env={"SCIROOPLOT_STRICT": value, "SCIROOPLOT_VERBOSITY": "warning"})
    check(f"strict: SCIROOPLOT_STRICT={value} switches it {'on' if on else 'off'}", (valued.rc == 1 and bool(valued.errors("SCIROOPLOT_STRICT"))) if on else (valued.rc == 0 and not valued.hints()), f"exit status {valued.rc}: {valued.log[-300:]}")
    ignored = valued.log.count(f"Ignoring invalid SCIROOPLOT_STRICT '{value}'")
    check(f"strict: SCIROOPLOT_STRICT={value} is {'reported as invalid once' if value == 'maybe' else 'taken without a message'}", ignored == (value == "maybe"), f"{ignored} messages")

# the run report: what the plots show and the hints about them, also where the verbosity shows no hints
report = p.path("report.json")
reported = p.plot("^hints$", "^no_legend_(flawed|clean)$", mode="png", env={"SCIROOPLOT_REPORT": report, "SCIROOPLOT_VERBOSITY": "warning"})
summary = json.load(open(report)) if os.path.isfile(report) else {}
byName = {plot["name"]: plot for plot in summary.get("plots", [])}
check("report: the run and both plots, with their files", reported.rc == 0 and summary.get("ok") and set(byName) == {"no_legend_flawed", "no_legend_clean"} and all(plot["file"] and os.path.isfile(plot["file"]) for plot in byName.values()), str(summary)[:300])
flawedIds = [m.get("id") for m in byName.get("no_legend_flawed", {}).get("messages", [])]
cleanIds = [m.get("id") for m in byName.get("no_legend_clean", {}).get("messages", [])]
check("report: the hints of a plot, at verbosity warning", "no-legend" in flawedIds and "no-legend" not in cleanIds and summary.get("hints") == len(flawedIds) + len(cleanIds) and not reported.hints(), f"{flawedIds} / {cleanIds}")
pads = byName.get("no_legend_flawed", {}).get("pads", [])
data = pads[0]["data"] if pads else []
check("report: the frame and the data as drawn", pads and pads[0]["frame"]["kind"] == "flat" and len(data) == 2 and all(d["marker"]["colour"].startswith("#") for d in data), str(pads)[:300])

# a run that ends before its report (no plot matches) leaves no report of an earlier run; a report into a folder not there yet
missing = p.plot("^hints$", "^no_such_plot$", mode="png", env={"SCIROOPLOT_REPORT": report, "SCIROOPLOT_VERBOSITY": "warning"})
check("report: a run that fails before its end leaves no report of an earlier run", missing.rc != 0 and not os.path.exists(report), f"exit status {missing.rc}")
nested = p.path("reports/run/report.json")
made = p.plot("^hints$", "^no_legend_clean$", mode="png", env={"SCIROOPLOT_REPORT": nested, "SCIROOPLOT_VERBOSITY": "warning"})
check("report: written into a folder made for it", made.rc == 0 and os.path.isfile(nested), f"exit status {made.rc}: {made.log[-300:]}")

# the files of the run: those of every mode (pdf,png: the plots of the second mode are made muted), the one file of several plots (pdf+)
for mode, endings in (("pdf,png", {".pdf": 2, ".png": 2}), ("pdf+", {".pdf": 1})):
    made = p.plot("^hints$", "^no_legend_(flawed|clean)$", mode=mode, env={"SCIROOPLOT_REPORT": report, "SCIROOPLOT_VERBOSITY": "warning"})
    files = json.load(open(report)).get("files", []) if os.path.isfile(report) else []
    counted = {ending: sum(1 for file in files if file.endswith(ending)) for ending in endings}
    check(f"report: every file of mode {mode} listed", made.rc == 0 and counted == endings and all(os.path.isfile(file) for file in files), f"exit status {made.rc}: {files}")
# commands that make no plots leave the report of the last run where it is
asked = [run_command(SRP, *args, env={"SCIROOPLOT_REPORT": report}) for args in (("projects",), ("get", "@current", "program"), ("settings",))]
check("report: kept by srp commands that make no plots", os.path.isfile(report) and all(out.rc == 0 for out in asked), f"exit statuses {[out.rc for out in asked]}, the report {'kept' if os.path.isfile(report) else 'removed'}")

# the ids AcceptHint takes are those the hints give
used = set()
for path in glob.glob(os.path.join(SOURCE, "src", "*.cpp")):
    used |= set(re.findall(r'[Hh]int\(\{"([a-z0-9-]+)"', open(path).read()))
listed = set(re.findall(r'"([a-z0-9-]+)"', open(os.path.join(SOURCE, "src", "HintIds.h")).read()))
check("the ids of the hints are the ids AcceptHint takes", used == listed, f"not listed: {sorted(used - listed)}, not given: {sorted(listed - used)}")
# and the message list of the site names each of them
messages = json.loads(subprocess.run([sys.executable, os.path.join(SOURCE, "docs", "site", "extract_messages.py"), SOURCE], capture_output=True, text=True, check=True).stdout)
shown = {message.get("i") for message in messages if message["k"].startswith("hint")} - {None}
check("the message list of the site has every hint with its id", shown == listed, f"missing: {sorted(listed - shown)}, unknown: {sorted(shown - listed)}")

finish()

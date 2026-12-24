---
name: scirooplot
description: Define, organize and generate ROOT plots with SciRooPlot (C++ or Python). Use when writing or changing a DefinePlots.cpp / DefinePlots.py program, calling the `plot` or `srp` command line tools, defining data sources, base plots, ratios, tree/RNTuple/table projections or drawing option aliases, or when a user mentions SciRooPlot.
---

# SciRooPlot

SciRooPlot is a C++/Python library on top of ROOT that separates *defining* plots from *drawing* them.
Describes SciRooPlot 4.2.0 (ROOT >= 6.36.04). Repository: https://github.com/SciRooPlot/SciRooPlot — docs: https://scirooplot.github.io/SciRooPlot/

**Version check** (once per session, where you can run commands): the first line of `srp info` names the installed version.
- Older than the version above: tell the user to run `srp update` (afterwards, run each Python plotting program once); until then, code written from this skill may use what the installed version lacks. A version ending in `+dev` is the development version after that release (built from the repository's master): the release itself is older, and only a source installation gets the newer parts before the next release.
- Newer: this skill is outdated. Tell the user to import the current one, https://scirooplot.github.io/SciRooPlot/skill/scirooplot.skill, and meanwhile take the interface from https://scirooplot.github.io/SciRooPlot/skill/scirooplot/reference/api.md and the changes from https://scirooplot.github.io/SciRooPlot/api-changes.md.

## How it works

The program (`DefinePlots.py` or `.cpp`) only declares data sources and plots and ends with `pm.SaveProject()`; the command `plot <group> <name> png` reads the inputs and draws (it reruns a changed program first). A plot has a name, a group and a *base plot* that brings the layout, fonts, sizes and colours; `plot[1]`, `plot[2]`, … are its pads, `plot[0]` holds defaults for all of them. Setters chain.

## From the request to the plot

1. **Read the input**: `srp print file.root` lists the objects, `srp print file.root:<name>` gives binning, titles, the smallest content above 0.
2. **Set up** (once): `srp init-py <project> <dir>` (or `init-cpp`), then write the definitions into its `DefinePlots.py`. `srp bitmapscale 2` doubles the pixels of png files (about 800 wide otherwise: too coarse for a paper or a slide); a pdf needs none of it.
3. **Write the plot complete**, following the template, the recipe for its kind and the rules below. Leave sizes, fonts, line widths and margins to the base plot.
4. **Check**: `SCIROOPLOT_STRICT=1 plot <group> <name> png` prints a hint for each flaw it can see, with the call that fixes it, and fails while one is left. `plot[<pad>].AcceptHint("<id>")` is for what is meant that way.
5. **Look at the png** and compare it with the rules: the hints do not read what a plot says.

## Template

```python
from SciRooPlot import *

measured = Data().SetDataSource("data").SetDrawOption(points).SetMarkerStyle(kFullCircle)     # one look per kind of data, reused in every plot
simulated = Data().SetDataSource("mc").SetDrawOption(hist_open)

pm = PlotManager("myProject")                                      # the name given to srp
pm.AddDataSource("data", "/path/run.root")
pm.AddDataSource("mc", "/path/simulation.root")
pm.AddBasePlot(PlotManager.MakeBasePlot("1d_ratio"))               # each base plot that is used is added once

plot = Plot("ptSpectrum", "spectra", "1d_ratio")                   # name, group, base plot
plot[1].AddData(measured("hPt").SetColor(kBlack), "data")          # name in the input, legend label
plot[1].AddData(simulated("hPtMC").SetColor(kRed + 1), "simulation")
plot[1].AddLegend()                                                # placed where it is free; or a corner: top_right, bottom_left, ...
plot[1].AddText(["ALICE, pp, #sqrt{#it{s}} = 13.6 TeV", "|#it{#eta}| < 0.8"])
plot[2].AddRatio(measured("hPt").SetColor(kBlack), simulated("hPtMC"))   # .SetCorrelated(): binomial errors where the numerator is part of the denominator
plot[0]['X'].SetTitle("#it{p}_{T} (GeV/#it{c})").SetLog()
plot[1]['Y'].SetTitle("1/#it{N}_{ev} d#it{N}/d#it{p}_{T} (GeV/#it{c})^{#minus1}").SetLog()
plot[2]['Y'].SetTitle("data / MC").SetRange(0.8, 1.2)
pm.AddPlot(plot)
pm.SaveProject()
```
Base plots: `1d`, `1d_wide`, `1d_tall`, `2d` (map with colour scale), `1d_ratio` (pad 2 below pad 1, a line at 1), grids `1d_<columns>x<rows>` of touching panels sharing their axes (`1d_3x1`, `1d_2x2`), `_gap` for panels with axes of their own (`1d_2x2_gap`), and combined, `1d_wide_ratio`, `1d_2x1_ratio`.
C++ is the same with `PlotManager::MakeBasePlot`, `Plot plot("…");` and braces for lists.

## Rules for a plot that needs no second round

- **Everything in the input is shown.** The x axis runs from the first to the last filled bin or point; leave the range out, or end it there. Cut only what the request cuts.
- **The first data set of a pad decides its frame**: add the one that reaches highest and widest first, mark it with `SetDefinesFrame()`, or set the ranges; what lies beyond is cut off.
- **The data fills the frame**: its highest point (with error bars) at 80 to 90% of the height. Without a y range the axis fits the data; where a box needs room, `SetRoomAboveMax(0.2)`. Boxes go where the data is not: beside a peak or below a falling curve. Split a high text into two short ones in two corners, or give a legend columns (`GetLegend(1).SetNumColumns(2)`), before giving away more than a quarter of the frame.
- **A log axis for values over more than two decades**, and wherever tails or small components matter (a panel of pulls below, a signal on a background); otherwise counts and efficiencies start at 0 (`SetMinRange(0.)`).
- **The ratio range follows the ratio**: about as wide as its points with their errors. Where the ratio stays far from 1, take out the line at 1 (`plot[2].SetRefFunc("")`).
- **Say everything the request says**: system, energy, centrality, selection, and "simulation" where it is one, in a text; every curve in the legend in the words of the request; what bars and boxes stand for ("bars: stat., boxes: syst.") where there are both.
- **One way of writing**: axis titles, legend and texts all start with a capital or all without; a mark or arrow stands next to what it points at, and its text says what it is.
- **Titles name quantity and unit**, y also the normalisation or bin width: `counts / (50 MeV/#it{c}^{2})`, `1/#it{N}_{ev} d#it{N}/d#it{p}_{T} (GeV/#it{c})^{#minus1}`. Give the axis unit of the input a readable size (GeV to MeV, s to h) rather than long numbers.
- **Text is TLatex**: `#it{p}_{T}`, `#sqrt{#it{s}_{NN}}`, `#Delta#varphi`, `#minus`, `#LT…#GT` for a mean; no `$`, no backslash, no characters beyond ASCII.
- **Nothing is hidden**: bands, boxes and stacks first, points last; many points of a smooth distribution as `hist_open` or smaller markers; curves of a model as lines in the colour of their data.

## Recipes

**Fit.** Fit with ROOT in the program, add the functions as a data source, print the result with its errors; `1d_wide` leaves room for the numbers beside the peak:
```python
plot = Plot("massFit", "fits", "1d_wide"); pad = plot[1]
f = ROOT.TFile.Open(INPUT); h = f.Get("hMass"); h.SetDirectory(0)              # import ROOT
fit = ROOT.TF1("fit", "gaus(0) + pol1(3)", 0.45, 0.55); fit.SetNpx(500)
fit.SetParameters(h.GetMaximum(), 0.4976, 0.004, 0., 0.)
h.Fit(fit, "QS0R")                                                             # 0: not drawn, R: in the range of the function; add L for few counts
background = ROOT.TF1("background", "pol1", 0.45, 0.55); background.SetParameters(fit.GetParameter(3), fit.GetParameter(4))
pm.AddDataSource("fits", [fit, background])
pad.AddData(measured("hMass"), "data")
pad.AddData("fit", "fits", "Gaussian + linear fit").SetDrawOption(line).SetColor(kRed + 1)
pad.AddData("background", "fits", "background").SetDrawOption(line).SetColor(kBlue + 1)
mean, sigma = (f"{1e3 * fit.GetParameter(i):.2f} #pm {1e3 * fit.GetParError(i):.2f}" for i in (1, 2))
pad.AddText(top_left, "1 < #it{p}_{T} < 2 GeV/#it{c}")                         # two short texts, left and right of the peak
pad.AddText(top_right, [f"#mu = {mean} MeV/#it{{c}}^{{2}}", f"#sigma = {sigma} MeV/#it{{c}}^{{2}}"])
```

**Stack.** Add up the components, draw the sums from the highest to the lowest, each in the colour of its last component; the points come last and head the legend:
```python
components = [("hBkg", "background", "#5790fc"), ("hPsi", "#psi(2S)", "#f89c20"), ("hJpsi", "J/#psi", "#e42536")]   # from bottom to top
total, sums = None, []
for name, label, color in components:
    h = f.Get(name)
    total = total.Clone("sum_" + name) if total else h.Clone("sum_" + name)
    total.SetDirectory(0)
    if sums: total.Add(h)
    sums.append((total, label, color))
pm.AddDataSource("stack", [h for h, _, _ in sums])
for h, label, color in reversed(sums):
    plot[1].AddData(h.GetName(), "stack", label).SetDrawOption(hist).SetFill(1001, color).SetLine(kSolid, 1., color)
plot[1].AddData(measured("hData").SetColor(kBlack), "data").GetLegendEntry().AtTop()
plot[1].SetRedrawAxes()                                                        # the ticks on top of the fills
plot[2].AddRatio(measured("hData").SetColor(kBlack), Data(total.GetName(), "stack")).SetErrors(numer_errors)
```

**Statistical and systematic uncertainties.** Boxes first, then the points; one legend row shows both:
```python
pad.AddData("gSyst", "data").SetDrawOption(boxes_nomarkers).SetLine(kSolid, 2., color).SetFill(1001, color, 0.25)      # data 1
pad.AddData("gStat", "data", "0#minus5%").SetDrawOption(points).SetColor(color).GetLegendEntry().AddSymbolOf(1)
```
A band (`band`, `SetFill(1001, color, 0.3)`) around a curve works the same way: the band, then the curve as `line`.

**Map.** Many bins look smooth only with many colours, and the scale needs a title:
```python
plot = Plot("hitMap", "qa", "2d")
plot[1].AddData("hXY", "data").SetDrawOption(colz).SetContours(255)
plot[1]['Z'].SetTitle("hits / (0.4 #times 0.4 cm^{2})")                        # .SetLog() for contents over decades, SetRange to bring out small differences
plot[1].AddText(17., 38., "dead sector").SetUserCoordinates()                  # name what the reader should see
plot[1].AddArrow((27., 32.), (22., 18.)).SetArrowHead("|>")
```

**Trees and tables** (`.csv` too): `AddData(Data("events", "data").Project1D(("pt", 100, [0., 10.])).Filter("abs(eta) < 0.8"), "label")`, `.Efficiency1D(("pt", 50), "isGood")` for the fraction passing, `.Profile1D(("eta", 40), "pt")` for a mean, `.Scatter("x", "y")` with `.SetDrawOption(points)` for one point per row (a line through them without it). **Efficiency from counts**: `AddRatio(["hPass", "data"], ["hAll", "data"], "label").SetCorrelated().SetDrawOption(points_xerr)` in pad 1.

**Lines, regions, marks**: `AddHorizontalLine(1.)`, `AddVerticalLine(x)`, `AddRegionX(a, b).SetBehindData()`; tick labels of your own `['X'].SetLabels([(0., "0"), (3.14159, "#pi")])`; a time axis `['X'].SetTimeFormat("%H:%M")`.

## Where to look for more

Search these by the setter or keyword instead of reading them whole:
- `reference/guide.md`: the full guide: installation, data sources, axes and layouts, modifiers (rebin, normalize, projections), trees and joins, legends, own layouts, C++ vs Python, pitfalls, what each hint means, working on a user's computer.
- `reference/api.md`: every method with its arguments (generated from the headers).
- `reference/drawing-options.md`: alias → ROOT option for each data type (generated).
- `reference/cli.md`: `srp` and `plot` commands, modes, settings, environment variables.
- https://scirooplot.github.io/SciRooPlot/api-changes.md: interface changes between versions; read it when user code was written for an older version. https://scirooplot.github.io/SciRooPlot/: tour and example plots with their code (`srp example-py` creates a runnable copy).

**On a user's computer** leave the setup as it is: `SCIROOPLOT_PROJECT=<name>` instead of `srp select`, `SCIROOPLOT_OUTDIR=<scratch folder>` for test pictures, `SCIROOPLOT_VERBOSITY` instead of `srp verbosity`, and no `srp add`, `remove` or settings unless asked.
**Several plots of one paper or talk**: the same input keeps one look (one `Data` template), the same quantity one axis title and unit; build variants with `Plot(plot, "newName", "group")`.

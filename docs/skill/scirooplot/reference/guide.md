# SciRooPlot: the full guide

Everything beyond the first page (`../SKILL.md`): look up the section a task needs. Sections: Mental model, Install and project setup, The `plot` app, Program skeleton, Data sources, Plot, pads, axes, Data, Modifiers, Ratios, Trees and tables, Legends and texts, Practices, C++ vs Python, Pitfalls.

## Mental model (read this first)

1. The user's program (`DefinePlots.cpp` or `DefinePlots.py`) declares data sources and plots and ends with `pm.SaveProject()`. It draws nothing; it writes `plots.info` and `dataSources.info` into `~/.SciRooPlot/<project>/` (or `$SCIROOPLOT_CONFIG_PATH/<project>/`).
2. The command line app `plot <group> <name> [<mode>]` reads these files, loads the data, draws the plots and shows or saves them. It rebuilds (CMake) and re-runs the program automatically when the sources changed.
3. Every plot belongs to a group (subgroups with `/`), builds on a *base plot* (layout, fonts, colours) and consists of pads `plot[1]`, `plot[2]`, …; `plot[0]` holds defaults for all pads. Everything is a fluent setter chain returning the modified object.
4. `plot` and `srp` act on the **currently selected project** (`srp select <project>`), not on the directory you are in.

**Looks right by default.** The base plots are made for their proportions; a plot that keeps them needs no sizes:
- Proportions come from the base plot only: its name (`1d_wide_ratio`, `1d_tall`, …) or a `BasePlotShape`. No `SetDimensions` on a shipped base plot: other proportions squeeze its margins, ticks and texts (a warning says so).
- Text sizes come from the layout (`PanelLayout().SetTextSize(…)` in `MakeBasePlot`), not from each box: no `SetTextFont(43).SetTextSize(…)` on texts and legends.
- Boxes are placed by name (`AddText(top_left, …)`, `AddLegend(bottom_right)`) or left to the automatic placement.
- Look at the png at its normal size before calling a plot done.

Points with error bars: keep the markers at the default size (1.4) or larger, since smaller markers vanish behind the 5 px error bars. Thin the bars instead (`SetLineWidth(3.)`) if smaller markers are needed.

## Install and project setup

```bash
brew tap SciRooPlot/scirooplot && brew install scirooplot && source "$(brew --prefix scirooplot)/share/scirooplot/env.sh"   # macOS/Linux
conda install conda-forge::scirooplot && source "${CONDA_PREFIX}/share/scirooplot/env.sh"
git clone https://github.com/SciRooPlot/SciRooPlot.git && cd SciRooPlot && ./scripts/install.sh   # from source (needs ROOT + Boost)
```
Put the `source .../env.sh` line into `.zshrc`/`.bashrc` (absolute path); it provides `srp`, `plot`, the Python module `SciRooPlot` and tab completion.

```bash
srp init-cpp <project> [<dir>]      # minimal C++ project (CMake), or init-py for Python; contains one plot: `plot myGroup myFirstPlot`
srp example-cpp <project> [<dir>]   # commented example plots with example data (also example-py), e.g. `plot spectra ptSpectrum`, `plot higgs .+`
srp add <project> <program> [<outdir>]   # register an existing program
srp add <folder>                    # register the project in a folder (e.g. a colleague's): its program names it, plots go to <folder>/output
srp select <project>                # make it the current project
srp set <project> outdir <dir>      # where files are saved (subfolders per group)
srp set <project> <name> <value>    # a setting the program declares and reads: pm.Setting("<name>", <default>, "<description>")
srp projects [<project>] | srp settings | srp help
srp verbosity (debug|hint|log|info|warning|error|silent) ; srp plotmode (show|pdf|png|...) ; srp matchmode (exact|contains)
```

## The `plot` app

```bash
plot <group> <name> [<mode>]        # group and name are regular expressions (whole match by default)
plot myGroup .+                     # all plots of myGroup and its subgroups
plot 'myGroup$' .+                  # without subgroups;  plot myGroup/QA ctrl.*  selects a subgroup
plot thesis 'fig_(a|b)' pdf         # quote patterns with ( ) | in bash
```
Modes: `show` (interactive, the default unless `srp plotmode` sets another; `s`/`a` next/previous, `q` closes; double-click a legend, text, image or shape to print its name and coordinates), `spread` (one window per plot), `list`, `print` (dump definition), `pdf`, `eps`, `ps`, `svg`, `png`, `jpg`, `pdf+` (all matching plots in one pdf, a page with bookmark per plot in the order they were defined: `<group>.pdf` next to the folder of the deepest group they share, `<project>.pdf` without one), `gif+` (all matching plots as one animation in the order they were defined, named as the pdf of `pdf+`; plain `gif` writes one picture per plot; one plot per frame in a group of its own, e.g. a loop over `SetView` angles, see the example group `animations`; `gif+8++` 8 centiseconds per frame, looping endlessly), `html` (ROOT 6.42 or newer), `json`, `xml`, `root`, `macro` (ROOT macro; needs a graphical display, as `show` and `spread`: without one it fails), `root+` (canvases into one ROOT file, named as the pdf of `pdf+` with `.root`; every `+` run ends with `Saved <n> plots to <file>.` (the path within the output directory), which names it), `data` (the input objects as read); the modes writing a file per plot can be given together, `plot paper .+ pdf,png` (data read once). All keys, gif timing and file naming: `cli.md`.

## Program skeleton

C++ (`using namespace SciRooPlot; using std::vector; using std::string; using Data = Plot::Pad::Data; using LegendEntry = Plot::Pad::LegendEntry; using StatsBox = Plot::Pad::StatsBox;`):
```cpp
#include "SciRooPlot/PlotManager.h"
using namespace SciRooPlot;
int main() {
  PlotManager pm("myProject");                                  // project name = the one given to srp
  pm.AddDataSource("data", "/path/run1.root");                  // see "Data sources"
  pm.AddDataSource("mc", "/path/simulation.root");
  pm.AddBasePlot(PlotManager::MakeBasePlot("1d"));              // layouts used as third Plot argument
  pm.AddBasePlot(PlotManager::MakeBasePlot("1d_ratio"));
  {
    Plot plot("spectrum", "paper/pt", "1d_ratio");              // name, group[/subgroup], base plot
    plot[1].AddData("hPt", "data", "data <mean[.2f]>").SetDrawOption(points).SetColor(kBlue + 1);
    plot[1].AddData("hPtMC", "mc", "simulation").SetDrawOption(curve);
    plot[2].AddRatio({"hPt", "data"}, {"hPtMC", "mc"}).SetCorrelated().SetColor(kBlue + 1);   // the ratio in the colour of its data
    plot[1].AddLegend();                                        // auto-placed, or AddLegend(0.6, 0.9) / AddLegend(top_right)
    plot[0]['X'].SetRange(0.5, 20.0).SetLog().SetTitle("#it{p}_{T} (GeV/#it{c})");
    plot[1]['Y'].SetLog();
    plot[2]['Y'].SetRange(0.5, 1.5).SetTitle("data / MC");
    pm.AddPlot(plot);
  }
  pm.SaveProject();
}
```
Python is the same API: `from SciRooPlot import *`, `PlotManager("myProject")`, `plot[1]['X']`, `pm.AddPlot(plot)`, `pm.SaveProject()` (see "C++ vs Python").
Scripts can make plots without the `plot` app: `pm.SetOutputDirectory("/path/out")` (a registered project has one already), then `pm.GeneratePlots("pdf", "name", "group")` (a mode of `plot` other than `list`, then the name and the group pattern: the reverse order of `plot <group> <name>`) on the plots added so far, `pm.LoadPlots(name, group)` to read saved definitions back first, `pm.ListPlots()`. This is also the way for definitions run from `python3 -c`, stdin or a notebook: there is no program file to register with `srp add`.
For a quick look at data in memory, `pm.Show(h1, h2)` draws histograms, graphs and functions into one frame with a legend of their titles or names, without base plot, data source or definition (Python only; 2d data alone as a map; `pm.Show(h1, h2, layout="1d_ratio")` also divides by the first; numpy through `pm.Show(histo("mass", values))`). Titles, ranges, log axes and colours need a definition.
In a Jupyter notebook `pm.Show(plot)` displays the plot below the cell, elsewhere in a window, without adding it or writing a file (Python only; the base plots are added as in a program, and `AddDataSource(..., replace=True)` lets a cell run again). For the final figure copy the definition into the program, with `pm.AddPlot(plot)` in place of `pm.Show(plot)`.

## Data sources

`pm.AddDataSource(name, input | [inputs])` — a data source is one data set made of its inputs:
- `"/path/a.root"` whole file; `"/path/a.root:dir/list"` a directory or TList inside it; `"/path/folder/"` all ROOT and table files below a directory (`"/path/folder/:DF_*"`: those folders in each of its ROOT files); wildcards `AO2D_*.root:DF_*` (files and folders inside files); `${HOME}/...` environment variables; remote files `root://host//path/a.root` (also `https://`, `alien://`; read through ROOT, with folders, wildcards and directories where ROOT can list them, not tables); HEPData records `"hepdata:ins1419244"` (`"hepdata:ins1419244:Table 1"` for one table; `"hepdata:/path/table.root"` for a table or record downloaded as ROOT file or `.tar.gz`, converted the same way; `srp print hepdata:<record>[:<table>]` lists the data names; `"hepdata:ins1419244v2"` reads version 2, without a version the latest one hepdata.net tells (asked once per run); each version downloaded once with curl into the folder of local copies (srp cache, also when off); per table `y1` with the total errors, `y1_<label>` with one error source, e.g. `"Table 1/y1_stat"`, a histogram for a binned table with symmetric errors, a graph otherwise (text bins then without labels; a 2d table with asymmetric errors gets a point per cell, none for a cell whose value and errors are all 0, which HEPData's histograms cannot tell from a cell without value); no `y1_<label>` for tables without bins or with overlapping bins, only HEPData's `Hist3D_*` for three independent variables (HEPData's ROOT file lacks them; reported); `:` in a table name is `_`); `"/path/table.csv"` (also `.tsv`, `.dat`, `.txt`, `.tab`, delimiter detected; data name = file name without the ending).
- Data of any kind is read from the first input holding the name; the inputs after it are not opened. `pm.AddDataSource("data", "run*.root").MergeInputs()` reads it as if `hadd` had merged the inputs (nothing is written), from all inputs holding it at the path it has in the first: trees and RNTuples chained, table rows appended (same columns), histograms of any dimension, profiles and efficiencies added (same axes, else an error; a line says when some inputs lack it), graphs and functions still from the first. Only counts can be added: not for normalised histograms, spectra or ratios. It is a property of the data source: inputs appended before or after count, `replace` resets it. Useful while iterating: `.MergeInputs(pm.Setting("fullStats", False))`. To use one histogram of the first input beside a merged tree, define two data sources with the same inputs. Folders matched by a wildcard (`DF_*`) are inputs too. The files of a directory or wildcard are taken alphabetically (`run10.root` before `run2.root`). Train/test samples etc. therefore belong in separate sources.
- The data name may be a path inside the input: `AddData("folder1/hist", "src")`. A stored `THStack`/`TMultiGraph` is such a folder of its histograms/graphs (`"myStack/hPion"`; `srp print file.root` lists the names, `srp print file.root:<path>` gives one object's axes, binning, entries and contents, e.g. the smallest content above 0 for a log axis). Sub-sources are allowed in `AddData` as `"src:folder"` (restricts the search to that folder) — the folder is part of the source, never of the name.
- Without a path, a name is searched in the folder of the data source first, then in its sub-folders/lists one after the other in stored order, each completely (depth-first); the first match counts. If a name exists more than once, give the path. A tree found in one folder of a whole file while folders beside it hold it too (AO2D `DF_` folders) is read from that folder only, with a warning: give the folders and merge them (`AddDataSource("ao2d", "AO2D.root:DF_*").MergeInputs()`) to read all.
- `AddDataSource(name, TObject*)` or a vector of objects adds in-memory objects; they are copied into the project, so they may be deleted afterwards. A named list (TList, TObjArray, ...) or a TDirectory becomes a folder of the data source (`AddData("myList/myHist", "src")`, trees inside are copied with all entries); a nameless list (ROOT reports its class name) or an open TFile adds its contents directly. Folders of the same name are merged, an object of an existing name replaces it (with a warning).
- Calling `AddDataSource` again with the same name appends the new inputs; `AddDataSource(name, inputs, true)` defines the data source anew.

## Plot, pads, axes

```cpp
Plot plot("name", "group/sub", "basePlot");  Plot copy(plot, "name2", "group2");   // copy keeps everything
plot.SetTransparent().AppendGroup("QA");   // size and proportions from the base plot; SetDimensions(w, h) only on a base plot of your own layout
plot.SetDescription("pT spectra of the three centrality classes with their ratio to pp");   // one sentence, shown below the plot's line by `plot <group> <name> list`
plot[0]...        // defaults for all pads (text font/size, margins, colour lists, ref function); a pad's own value wins
plot[1].SetPosition(x1,y1,x2,y2).SetMargins(t,b,l,r).SetFrameFill(1001, 10).SetPalette(kBird).SetView(theta, phi)   // 3D view in degrees (ROOT: 30, 30)
plot[1].SetDefaultMarkerColors({kBlack, kRed+1}).SetDefaultLineStyles({kSolid, kDashed})   // cycled over the data
// without a colour list data takes kBlack, kP10Blue, kP10Red, kP10Violet, kP8Orange, kP10Ash, kP10Brown, kTeal + 3 (every plot; fills only with a fill style set)
// every colour argument takes a ROOT colour (kRed + 1), "#rrggbb" or {r, g, b} from 0 to 1 (Python: a tuple); transparency only with the alpha setters
plot[1].SetDefaultColors(gradient)   // {{"#000080", 0.0}, {kRed, 0.5}, {{1.0, 1.0, 0.0}, 1.0}}: (colour, position) or {r,g,b,position}, all in [0,1], positions not decreasing (end colours beyond the first/last); also SetPalette(gradient)
plot[1].SetRefFunc("1");              // reference line/function in a ratio pad (drawn first, black); SetRefFunc("") removes the one of the base plot
plot[1]['X'].SetTitle("#it{x}").SetRange(a, b).SetLog().SetGrid().SetNumDivisions(305).SetMaxDigits(3).SetNoExponent()
            .SetTitleFont(43).SetTitleSize(28).SetTitleOffset(1.1).SetLabelFont(43).SetLabelSize(24)   // sizes in pixels only with font 43; with the default font 42 they are fractions of the pad
            .SetOppositeTicks().SetTickOrientation("+-").SetTimeFormat("%H:%M")   // ticks every fixed number of seconds: not on calendar years; for long ranges store decimal years on a plain axis
            .SetHideClippedLabels(false) // the base plots drop a label whose text would reach beyond the pad (top label of a ratio pad at the shared edge); false keeps it
            .SetLabels({{0., "0"}, {3.14159, "#pi"}})   // X and Y: ticks and labels at these values only, with these texts (instead of ROOT's divisions; "" gives the tick alone, SetLabels() ROOT's again); Python: [(0, "0"), (3.14159, "#pi")]
            .SetMoreLogLabels()          // also the labels 2 to 9 times the powers of ten (false: only at the powers of ten)
            .SetMoreLogLabelsIfFew()     // the same only where the range holds fewer than three powers of ten: set on x by the base plots; SetMoreLogLabels decides where set
            .SetLabelOffset(0.01).SetLabelAngle(45.).SetTitleCenter().SetTickLength(0.03).SetAxisColor(kGray + 2)   // label angle: alphanumeric bin labels of x only
plot[1]['Z'].SetColorScaleOffset(0.01).SetColorScaleWidth(0.05)   // colour scale beside the frame, fractions of the pad width ('C' for a TH3); room for it: PanelLayout().SetColorScaleMargin(pixel)
plot[1].SetRedrawAxes()               // axes (ticks) drawn again on top of the data, e.g. over filled areas
plot[1]['Y'].SetRoomAboveMax(0.3).SetRoomBelowMin(0.1)    // 30 % / 10 % of the frame free beyond everything drawn in the pad (any axis; error bars
                                                         // where ROOT counts them; log axes in decades); an explicit SetMinRange/SetMaxRange wins on its side; SetRange() removes a range
```
Pads count from 1; data in a pad from 1 (`plot[1](2)` or `plot[1].GetData(2)` modifies the second data later). The first data drawn defines the axis frame unless another one calls `.SetDefinesFrame()`; an input that should only give the frame (bin labels, a binning) is set with `plot[1].SetFrame("name", "source")`: it is not drawn and not numbered. A pad without data needs no dummy input: its X and Y ranges (`plot[1]['X'].SetRange(0.0, 10.0)`) give an empty frame.

Text sizes, three levels: for a whole class of plots change the base plot (`MakeBasePlot("1d", PanelLayout().SetTextSize(24).SetTitleSize(30))`, see below: the only way that keeps all panels consistent); for one plot set the pad (`plot[1].SetDefaultTextSize(s)`: labels, legends and texts of that pad; `plot[0]` for all pads, except in base plots with several panels (`1d_ratio`, `1d_2x1`, …), whose pads carry their own text sizes, margins and tick lengths, which win over `plot[0]`: set those per pad) or the axis (`plot[1]['Y'].SetTitleSize(s).SetLabelSize(s)`); for one box `AddText(...).SetTextSize(s)`, `GetLegend(1).SetTextSize(s)`. With the default font 42 a size is a fraction of the pad, so the same number is smaller in a smaller pad; font 43 (`SetDefaultTextFont(43)`, `SetTitleFont(43)`, `SetTextFont(43)`) takes pixels of the plot.

Inset (a zoom inside the frame): an extra pad placed with `SetPosition` in fractions of the plot; pads are drawn in the order of their numbers, so the inset covers what is below it, and its text sizes are fractions of the small pad:
```cpp
plot[2].SetPosition(0.5, 0.5, 0.88, 0.88).SetMargins(0.05, 0.22, 0.3, 0.05).SetDefaultTextSize(0.09);
plot[2].AddData("diphoton/mgg_data", "higgs");                      // no label: no legend row
plot[2]['X'].SetRange(120, 130).SetNumDivisions(505).SetTitleSize(0.1).SetLabelSize(0.08).SetHideClippedLabels(false);
plot[2]['Y'].SetRange(1500, 2600).SetNoExponent().SetNumDivisions(505).SetTitleSize(0.1).SetLabelSize(0.08).SetTitleOffset(1.4).SetHideClippedLabels(false);
```

Base plots: `PlotManager::MakeBasePlot("<type>[_wide|_tall][_<cols>x<rows>][_ratio][_gap]")` with type `1d` or `2d` (colour scale), e.g. `1d`, `1d_ratio`, `2d`, `1d_wide`, `1d_2x1`, `1d_2x1_ratio`, `1d_2x2`, `2d_2x1`. Pads are numbered row by row; ratio pads (a line at 1) follow their panels; `2d_<cols>x<rows>` grids share one colour scale in a cell of its own after the panels of the first row (`2d_2x2`: panels 1, 2, 4, 5, scale 3; `_gap` keeps a scale per panel). Modify and re-add them (`auto bp = PlotManager::MakeBasePlot("1d"); bp[1]['X'].SetColor(kRed); pm.AddBasePlot(bp);`). Other text sizes, line widths or margins go in as the lengths of a `PanelLayout` in pixels: `PlotManager::MakeBasePlot("1d_ratio", PanelLayout().SetTextSize(24).SetTitleSize(30))` keeps them equal in all panels; setting `SetDefaultTextSize` on the pads of a base plot afterwards does not (each pad holds a size relative to its own dimensions, and pad 0 is overridden by them in multi-panel layouts). Other proportions go in as a `BasePlotShape`: `MakeBasePlot("1d_wide_ratio", PanelLayout(), BasePlotShape().SetAspectRatio(4.0 / 3.0).SetRatioHeight(0.25))`. Or build your own with `PanelLayout` (see "Own layouts with PanelLayout" below). Touching panels share their axes (x within a column, y within a row: range, log, time format; without a range the union of their automatic ranges) and a row/column of them gets its outer title once (`PanelLayout().SetCommonTitles(false)` keeps one per panel); other pads share with `plot.ShareAxis('Y', {1, 2})`, `ShareAxis('Y', {})` undoes the groups of an axis; `ShareAxis('Z', {…})` gives 2D panels one colour range (shown once by a `ColorScale()` cell of the layout).

## Data: adding, appearance, labels

```cpp
plot[1].AddData("hist", "src", "label");                    // histogram, graph, function, TEfficiency, tree, RNTuple, table — type is detected
// also TH2Poly, TProfile2D/TProfile3D and THn/THnSparse (n dimensions: select with .Project/.Profile, see Modifiers)
plot[1].AddFunction("sin(x)/x", "label");  plot[1].AddPoints({x...}, {y...});  plot[1].AddPoints({x1, x2}, {y1, y2}, "label").SetDrawOption(line);  // a line as data
// shapes are not data (never in the axis ranges, not numbered, no default colours, no legend row), drawn after the data unless SetBehindData()/SetOnTop():
plot[1].AddVerticalLine(125.);  plot[1].AddHorizontalLine(1.);  plot[1].AddRegionX(120., 130.).SetBehindData();  plot[1].AddRegionY(y1, y2);
plot[1].AddLine({x1, y1}, {x2, y2});  plot[1].AddArrow({x1, y1}, {x2, y2}).SetArrowHead("|>").SetArrowSize(0.03);  plot[1].AddRegion({x1, y1}, {x2, y2});
plot[1].AddEllipse({x, y}, rx, ry).SetArc(0., 180.).SetRotation(30.);  plot[1].AddPolygon({{x1, y1}, {x2, y2}, {x3, y3}});  // line and fill setters as for data; SetPadCoordinates()/SetFrameCoordinates(): fractions of the pad or the frame instead of axis values
plot[1].AddFunction("[](double* x, double* p) { return std::exp(-x[0] * x[1]); }");  // C++ lambda as text: x[0..2] set the dimension, no parameters
// any callable (with captures, also from python): TF1 f("f", callable, xmin, xmax, 0); f.SetNpx(n); pm.AddDataSource("src", &f); then AddData("f", "src")
plot[1].AddData(myTemplate("hist"), "label");               // Data template: Data().SetDrawOption(curve).SetColor(kRed) then template("name"[, "src"])
.SetDrawOption(points | "HIST C")     // alias (preferred) or raw ROOT option string
.SetColor(c).SetAlpha(a)           // all of marker, line, fill at once; the setters below set only their part, the rest takes the data's default colour
.SetMarker(style, size, color).SetLine(style, width, color).SetFill(style, color)  // optional alpha last, default 1 (+ SetMarkerColor, SetLineStyle, ... SetFillAlpha)
.SetRangeX(a, b).SetMaxRangeX(b).SetRangeY(a, b)             // visible range of this data, independent of the axis
.SetLegend(2).SetLegendLabel("l").SetDefinesFrame().SetContours(n).SetTextFormat("4.2f")
.SetKeepInputStyle()               // line, marker, fill stored with the input win over the pad defaults (what the data sets still wins)
.SetNpx(n[, ny])                   // points a function is drawn with (AddFunction: 1000 in 1d; inputs keep their own)
.SetShiftX(0.1)                    // points of several series at the same x side by side: moved by a tenth of the bin width (drawing only; -0.5 to 0.5; series i of n: d * (i - (n - 1) / 2.))
.SetTextAngle(45.)                 // angle of the values written by text / points_text
.SetShowStats("eMR", "title")   // statistics box of a histogram (letters of TStyle::SetOptStat, u and o: under- and overflow; the optional title is its first line)
.SetStatsBox(StatsBox().SetAutoPlacement(top_left).SetFill(1001, kWhite))   // its placement and appearance: all setters of legend and text boxes
```
Labels may contain `<name> <title> <entries> <integral> <maximum> <minimum> <mean> <stddev> <median> <underflow> <overflow> <scale> <par(0)> <parerr(0)> <chi2> <ndf> <date>` with printf formats: `"avg = <mean[.2f]>"`; a range in x directly after the word restricts `<integral>`, `<mean>`, `<stddev>`, `<median>`, `<maximum>`, `<minimum>` to the bins reaching into it (points within it), whatever the frame shows: `"<integral(120,130)[.0f]> events"`, `(2,)`/`(,5)` with one end; `<median>`, `<underflow>`, `<overflow>` for 1D histograms, `<scale>` the factor given to `Scale` (`"data (#times <scale>)"`; times that of `ScaleY` for 1D and `ScaleZ` for 2D data, which scale the values too), `<date>` the day the plot is made (`<date[%d.%m.%Y]>`, strftime; needs no data), `<par(Sigma)>` or `<par(2)>` a parameter, by name or number, of the drawn function or of the function last fitted to the drawn histogram or graph, `<parerr(Sigma)>` its error, `<chi2>`, `<ndf>` (`"#sigma = <par(Sigma)[.2f]> #pm <parerr(Sigma)[.2f]>"`; not with modifiers that change the data, the fit does not follow them) (graphs: `<entries>` points, `<maximum>`/`<minimum>` of y, of z for 2D graphs, of the points inside the frame; `<integral>`, `<mean>`, `<stddev>`, `<maximum>`, `<minimum>` cover the drawn range, `<entries>` is the stored total), and from the definition `<source>`, `<projection>` (`x`, `y:x`, `prof. y:x`, weight in parentheses) and `<selection>` (filters joined with `&&`, entries range, projection ranges); histogram projections name the axes by the axis titles of the input (`x`, `y`, `z` where a title is empty), tree requests by the variables; an empty placeholder takes one separating space with it, so `"<name> <projection> <selection>"` never ends in a space. `"<name> <selection>"` tells apart requests differing only in the filter. Texts name their data by number: `AddText("#sigma = <stddev[.1f]:2> mm")` (data 2 of the pad), `<stddev[.1f]:1@4>` (data 1 of pad 4). ROOT TLatex syntax works in all texts (`#it{p}_{T}`, `#sqrt{s}`); write characters beyond ASCII that way too (`#Delta#phi`, `#ddot{u}`, not `Δφ`, `ü`): all pictures but svg draw them wrongly.

Without `SetDrawOption` the same rule holds for histograms and graphs: a fill set → `hist` (graph: `area`); a marker style or size set on the data, non-zero errors, `Scatter` or a graph of a single point → `points`; otherwise `hist` (graph: `line`); 2D histograms, graphs and functions → `colz` (one colour axis covering all 2D data of the pad). The legend row follows what is drawn.
Drawing option aliases (one appearance for every type; histograms and graphs are interchangeable, the data is converted when ROOT lacks the option):

| 1D alias | look | 2D alias | look |
|---|---|---|---|
| `points` | markers + y errors | `col` / `colz`, `col_clamped` / `colz_clamped` | colour map (z = colour axis); cells below the z minimum left out / in the lowest colour |
| `points_xerr`, `points_endcaps`, `points_xerr_endcaps` | + x errors / end caps | `box`, `text`, `colz_text` | boxes, numbers, colour map with numbers |
| `points_line`, `points_text`, `points_arrows` | + line / values written / arrow ends (limits: one-sided errors) | `lego`, `lego_col(z)`, `lego_noborders` | lego |
| `line`, `curve` | polyline, smooth curve (no markers) | `surf`, `surf_col(z)`, `surf_fill(z)`, `surf_contours`, `surf_shaded` | surfaces |
| `hist`, `hist_open`, `bars`, `hbars` | steps, open steps, bars with gaps, horizontal bars | `cont`, `cont_col(z)`, `cont_fill(z)`, `cont_smooth(z)` | contours |
| `area`, `area_smooth` | filled to zero | `candle`, `candle_minmax`, `candle_mean`, `candle_notched`, `candle_points`, `candle_scatter`, `candle_meanline` | candle plots |
| `band`, `band_smooth` | filled error band | `violin`, `violin_minmax` | violin plots |
| `boxes`, `boxes_nomarkers`, `brackets` | error boxes, brackets | `col_polar`, `colz_polar`, `lego_polar`, `lego_col_polar`, `surf_polar`, `surf_col_polar` | polar coordinates (x angle, y radius) |
| `hist_clipped`, `hist_open_clipped`, `curve_clipped` | as `hist`, `hist_open`, `curve`, but cut at the frame instead of running along its edge (drawn as graph) | | |

Axes of a pad are named by where they are drawn: with `hbars` the bins run along `'Y'` (vertical) and the contents along `'X'` (horizontal), for ranges, titles, room and shared axes alike.

The suffix always adds one feature (`_xerr`, `_endcaps`, `_smooth`, `_nomarkers`, `_clipped`; 2D: `_col` lines coloured by content, `_fill` filled, trailing `z` adds the colour axis). An alias a type cannot draw gives a WARNING: histograms and graphs are then drawn as without an option, other types with ROOT's default.
Functions (`TF1`): `points`, `line`, `curve`, `area`, `area_smooth` (a fill colours the area between curve and zero; `line`/`curve` drop it). 2D functions and 2D graphs: the `col`, `lego`, `surf`, `cont` aliases (no `box`, `text`, `colz_text`, candles). 2D graphs only, drawn in 3D: `triangles`, `triangles_wire`, `triangles_col(z)`, `triangles_fill(z)` (Delaunay triangles), `points`, `points_col(z)` (markers coloured by z; error bars for TGraph2DErrors), `line`; such data must be the first in its pad or follow 3D data (lego, surf).
3D histograms (`TH3`, default `colz`): `box` (box volume follows the content), `col`/`colz` (equal boxes coloured by content), `iso` (iso surface at the mean content); `Z` is the third binned axis, the colour scale of the contents is the axis `'C'` (`plot[1]['C'].SetRange(a, b).SetTitle("counts")`, only there; linear only, ROOT colours the boxes linearly; `SetContours(n)` sets its number of colour levels as in 2D). 3D functions (`TF3`): `iso` (also the default), the surface f(x, y, z) = 0 (write f − c for the value c; white faces, mesh in the data colour; a fill colour fills the faces).
Polar: the `_polar` aliases take x as the angle (one full turn) and y as the radius; `col_polar`/`colz_polar` draw a round disc in a square frame with a radial axis below it (no cartesian axes, no cell outlines unless a line width is set). Polar graphs (`TGraphPolar`, angle in radians) are drawn on a polar grid filling the pad (use a square base plot such as `1d`); x/y ranges, divisions and label styles apply to angle/radius; the raw option of the first polar graph sets the grid as in ROOT (`D`/`G` degrees/grads, `N` no angle labels, `O` angle labels along the radius); shapes are not drawn in such a pad, nor data other than polar graphs (and polar graphs only after a first polar graph); automatic legends and texts go into its corners, beside the grid and its labels.

## Modifiers (applied in this order, before drawing)

`ScaleX/Y/Z(f)` (on the value axis, i.e. `ScaleY` of 1D data and `ScaleZ` of 2D data, they act as `Scale(f)` at the end) → `RebinX/Y/Z(n)` (n bins merged) or `RebinX/Y/Z({edges})` (to new bin edges, which must be edges of the input), `RebinXY`, `RebinXYZ` → `DivideBinWidth()` → `Smooth(n)` → `Normalize([min, max])` (the sum of the bins becomes 1) or `NormalizeArea([min, max])` (the area becomes 1: contents times bin widths, added up) → `NormalizeColumns()` / `NormalizeRows()` (2D histograms: the bins at one x / at one y sum up to 1, e.g. a response matrix or dE/dx per momentum bin; of a density they integrate to 1 along the slice) → `Cumulative([forward])` → `NormalizeToMaximum([min, max])`, `Scale(f)` → then the range cuts `SetRangeX/Y`.
With `min, max` (both, an infinite limit leaves its side open) the sum, area or maximum is taken only in that x range (the bins reaching into it; graphs: the points within it), e.g. `Normalize(0.6, 0.9)` to compare shapes in a peak region while showing everything.
What is 1 afterwards: the sum of the bins with `Normalize()`, the highest bin with `NormalizeToMaximum()`, the area with `NormalizeArea()` and `Density()`. Counts: use `Density()`; already divided by the bin widths (e.g. dN/dpT): use `NormalizeArea()`.
`Density()` = `DivideBinWidth().Normalize()`: a probability density from counts; on data already divided by the bin widths it would divide twice. `NormalizeArea()` only scales, so counts in bins of different widths keep the shape of counts. After `DivideBinWidth()` the statistics box, `<entries>`, `<mean>` and `<stddev>` stay those of the input over the whole axis, and `<median>` is that of the counts (each bin with its density times its width, also for data normalised with `NormalizeArea()`); over an x range that cuts bins, ROOT computes mean and standard deviation from the bin contents, which then are the densities.
So `Normalize().Cumulative()` is a CDF and `Cumulative().NormalizeToMaximum()` ends at 1.0

Projections of histograms: `.ProjectX(minY, maxY)`, `.ProjectY(...)`, `.ProfileX/Y(...)`, generic `.Project({dims}, {{axis, lo, hi}, ...})` and `.Profile(...)` for n-dimensional inputs; the ranges are axis values (whole bins; both limits or none, an infinite one leaves that side open), bin numbers with `bin_numbers` as the last argument, without a range the whole axis is taken (dims in the order they become x, y, z of the result: a projection keeps one to three axes, a profile one or two); a profile is the mean of the only axis besides dims, or of the axis named first: `.Profile(averagedAxis, {dims}, ...)` (needed for a THn with more axes, e.g. `.Profile(4, {0})`: the mean of axis 4 along axis 0, the others integrated out). They follow ROOT's conventions per class: a profile over the whole range leaves out the under- and overflow of the axis it averages over (`.ProfileX(0, n + 1, bin_numbers)`, n its number of bins, takes them in), while a projection without a range counts the under- and overflow of the axes it integrates out (a range of axis values never does); the entries (stats box) are ROOT's: every fill for a THn, the effective entries in range for a TH2 or TH3.

## Ratios

```cpp
plot[2].AddRatio({"num", "src"}, {"den", "src"}, "label").SetCorrelated();   // binomial errors for sub-samples
plot[2].AddRatio({"data", "src"}, {"mc", "src"}).SetErrors(numer_errors);     // the data errors only; AddRatio(mc, mc) with them: the MC band
plot[2].AddRatio(templ("num"), Data("den", "src"));                           // from Data objects (ratio keeps the numerator's look)
plot[2].AddRatio({1, 2}, {1, 1}).SetCorrelated();                             // drawn data as {pad, data}: data 2 over data 1 of pad 1
plot[2].AddRatio({1, 2}, {"den", "src"});                                    // drawn data over data by name (or the other way round)
plot[2].AddRatio({"num", "src"}, {"den"});                                   // denominator without data source: the numerator's
plot[2].AddRatio(...).Both().Normalize().Result().SetColor(kRed);            // modifier scope: Numer() / Denom() / Both() / Result() (default)
plot[2].AddRatio({"data", "src"}, Function("1250*exp(-x)"));                // by a formula of the plot definition (= {"1250*exp(-x)", kUserFunctions})
plot[2].AddRatio({"model", "src"}, {"data", "src"});                         // model / data: a function numerator is evaluated at the data points, errors from the data
```
Data given by name or as `Data` object is copied as it is at that moment (by name: read afresh, without modifiers); `{pad, data}` (both from 1; Python: `(1, 2)`) points to what is drawn. Data defined once can be used twice, without repeating its settings:
```cpp
auto pbpb = Data("hPt", "PbPb").RebinX(2).SetColor(kRed);
auto pp = Data("hPt", "pp").RebinX(2);
plot[1].AddData(pbpb, "Pb-Pb");
plot[1].AddData(pp, "pp");
plot[2].AddRatio(pbpb, pp);   // what is set on plot[1](1) after this line does not reach the ratio; AddRatio({1, 1}, {1, 2}) takes it over
```
By `{pad, data}` the ratio takes the data as defined when the plot is made: selections, modifiers and ranges of both, look, legend label and default colour of the numerator. What is set on the ratio wins there (filters are added) and leaves the drawn data as it is. A number the plot does not have, or that of a ratio, is an error. Data inserted before others in the pad shifts the numbers.
Incompatible binnings are divided via spline interpolation of the denominator, through the logarithms of its values if all have the same sign (a histogram through its filled bins: inside an empty bin of the denominator the ratio has no value); a profile is divided as the histogram of its means (after its `Numer()`/`Denom()` modifiers). Modifiers in `Result()` mode (the default) act on the ratio itself; Rebin, Cumulative, DivideBinWidth and Normalize there warn. Data selections (projections, profiles, `Scatter`, `Define`, `Filter`, `Entries`) always act on the inputs: in `Result()` mode they are taken as `Numer()` with a warning — write `Numer()`, `Denom()` or `Both()` explicitly.

## Trees and tables (TTree, RNTuple, CSV)

```cpp
.Project1D("pt")                                  // 100 automatic bins (integer columns: bins of whole-number width); {"pt", 200}, {"pt", 200, {0.1, 20.0}}, {"pt", {edges...}}
.Project2D({"pt", 50}, {"eta", 50})  .Project({dims...}[, "weight"])   // up to 3D
.Profile1D({"eta", 70}, "pt")  .Profile2D(x, y, "pt")                   // <pt> vs eta
.Efficiency1D({"pt", 50}, "isReconstructed")  .Efficiency2D(x, y, "isReconstructed")  // fraction of the rows per bin that pass the expression (a TEfficiency: binomial errors; one value per row)
.Scatter("x", "y"[, "ex", "ey"])  .Scatter(x, y, exl, exh, eyl, eyh)    // graph from columns
.Scatter("x", "y", "z")                                                  // points in 3D: a 2D graph (TGraph2D; scalar columns), e.g. points_colz or triangles
.Filter("abs(eta) < 0.8").Filter("z == 8")  .Define("r", "sqrt(x*x+y*y)")  .Entries(100) / .Entries(800, 1200)
.Join("scores")                                  // row by row, columns as 'scores.col' or 'col' (the tree's own, else the first joined tree's); the tree's own also as '<tree>.col'
.Join("truth/events", {}, "truth")               // tree in another folder, with alias
.Join({"events", "otherSource"}, {"run", "event"})   // from another data source, matched by up to two integer keys
.Join("O2ft0", {"fIndexBCs"}, "ft0")             // same data source: keys matched within each input (AO2D: per DF_ folder)
.Join("O2ft0", {"fIndexBCs"}, "ft0", true)       // keep rows without a match: ft0.matched; joined columns NaN / 0 / empty there
.JoinByIndex("O2collision", "fIndexCollisions")  // the row a column of the tree holds, counted within the joined tree of the same input (AO2D: inputs "AO2D.root:DF_*")
```
Column expressions and filters are C++ expressions over the column/leaf names and the aliases stored with the tree (`TTree::SetAlias`, if their expression is valid C++; unlike in `TTree::Draw`, which computes in double, `a/b` of integer columns in an alias is an integer division) (evaluated with RDataFrame when the plot is generated); as in C++, an integer division by zero (`a/b` of integer columns) stops the program, so divide as floating point (`a/double(b)`). Without explicit bins, 100 bins over the observed range are used (integer columns: bins of whole-number width). RNTuples (ROOT's newer table format, e.g. written by uproot's `f["t"] = df`) work like trees, but cannot be joined, and with `MergeInputs()` are chained only when they have the same path in every file.

## Legends and texts

```cpp
plot[1].AddLegend();  AddLegend(top_right);  AddLegend(0.5, 0.8[, "title"]);   // corners: best_corner, top_left, top_right, bottom_right, bottom_left
plot[1].GetLegend(2).SetNumColumns(2).SetColumnSpacing(1.5).SetOrderTopDown().SetDefaultLineWidth(5.0).SetNoBox().SetTransparent();   // spacing in text heights; top down: fill a column first
plot[1].AddData("band", "src", "unc.").GetLegendEntry().SetSymbolElements("F");   // style of a data's row (label stays on the data; SetLegendEntry(entry) applies a prepared one); symbol element letters: L line, P marker, F fill, E error bar
plot[1].GetLegend(1).AddEntry("custom").SetSymbolElements("L").SetLine(kSolid, 2.0, kRed);   // row of its own (AddEntry(): empty line); SetRefData(n): symbol of data n
plot[1].AddData("line", "src", "model").GetLegendEntry().AddSymbolOf(1);   // the row also shows the symbol of data 1 (e.g. its band) in that data's look; AddSymbolOf({1, 4}) for several
plot[1].GetLegend(1).AddEntry("#bf{group}").BeforeData(4);   // placed relative to data n of the pad (as in plot[1](n)): AtTop(), BeforeData(n), AfterData(n); default: at the end
plot[1](1).SetLegendEntry(LegendEntry().AfterData(2));       // the row of a data item placed the same way (a model drawn under the data, listed after it)
plot[1].AddText({"line one", "line two"});  AddText(top_left, "text");  AddText(0.2, 0.9, "text").SetTextAlign(13);   // sizes from the layout
plot[1].AddImage(0.2, 0.7, "/path/logo.png").SetWidth(0.3);  AddImage(top_right, "logo.png");   // default width 0.2 of the frame, height from the image; in pdf files only with ROOT >= 6.42
```
Positions are the upper left corner as fractions of the frame ((0, 0) its lower left, (1, 1) its upper right corner; negative or above 1: outside of it; in a 3d view the pad within its margins, in an empty layout cell and a pad with a polar graph the whole pad), the same place in every panel of a multi-panel layout (also `SetSize`); `.SetPadCoordinates()` switches to fractions of the pad, `.SetUserCoordinates()` to axis units; for all boxes of a plot: `plot[0].SetDefaultBoxCoordinates(pad_coordinates)` (shapes: `SetDefaultShapeCoordinates`). Box geometry (legends, texts, stats boxes): `.SetSize(w, h)` instead of the measured size, `.SetMargin(m)`, `.SetLineSpacing(s)` (in text heights), `.SetBorder(style, width, color)`; `GetLegend(1).SetSymbolColScale(f)` widens or narrows the symbol column. Legend symbols are derived from what is actually drawn; override with `SetSymbolElements`/`SetDefaultSymbolElements`.

## Practices to suggest (this is where SciRooPlot saves work)

**Define appearance once, reuse it everywhere.** Each kind of data (measured points, simulation, model, systematics) should look the same in every figure. A `Data` without a name is a template for one kind; calling it with a name gives a data object with all its settings, so plots only name the data and a change of the template changes every figure:
```cpp
const Data measured = Data().SetDataSource("data").SetMarker(kFullCircle, 1.0, kBlack);
const Data simulated = Data().SetDataSource("mc").SetDrawOption(hist_open).SetLine(kSolid, 3.0, kRed + 1);
plot[1].AddData(measured("ptSpec"), "data");               // name from the template's data source
plot[1].AddData(simulated("ptSpec", "otherMC"), "MC");     // or another data source
plot[2].AddRatio(measured("ptSpec"), simulated("ptSpec"));
```
Templates carry everything a `Data` has (options, colours, ranges, modifiers, projections, tree queries) and can be kept in a `map` keyed by an enum. `.ApplyStyle(tmpl)` gives existing data the look set in a template (drawing option, `SetKeepInputStyle`, text format and angle, legend entry, ranges, marker, line, fill, contours, `SetNpx`); what the template leaves out stays as it is. A `Ratio` called with a name gives its numerator as data (its selection and modifiers, with the ratio's appearance; not the denominator nor the modifiers of the ratio itself): use it with `AddData`, or as numerator or denominator of `AddRatio`. Put them (and label constants like the experiment name) at file scope of `DefinePlots`.

**Derive plots instead of repeating them.** `Plot variant(plot, "newName", "group")` copies a finished plot; add or change data and axes afterwards (`variant[1](2).SetColor(kRed)`). Generate plot families in loops — over centralities, cuts, runs, detector parts — with the loop variable in the name and group (`"raa_" + cent`, `AppendGroup("raaPerCentrality")`), so `plot heavyion/raaPerCentrality .+` makes the whole set.

**Put layout into base plots, not into plots.** Everything that is the same for a class of plots — dimensions, margins, fonts, colour sequence, axis conventions, ratio reference line — belongs into a base plot; the plots then only contain data, titles and ranges (data in a base plot is ignored with a warning). Start from the shipped ones (`MakeBasePlot("1d")`, `"1d_ratio"`, `"2d"`, `"1d_2x1"`, …; modify and `AddBasePlot` under the same or a new name) and keep `plot[0]` for per-plot defaults (`plot[0]['X'].SetRange(...)` acts on all pads).

**Own layouts with PanelLayout** when the grid of panels is not one of the shipped names: panels are placed in rows in units of the standard panel, the sizes (text, ticks, line widths, margins in pixels) are shared, so plots of different layouts look alike in a document:
```cpp
PanelLayout sizes;                                            // the defaults; or sizes.SetTextSize(31.52).SetTitleSize(39.4).SetLineWidth(5)
const vector<vector<Panel>> rows = {{Panel(), Panel()},       // two panels sharing their y axis
                                    {Panel(1, 0.37), Panel(1, 0.37)}};  // a ratio row below each
Plot layout("1d_2x1_ratio_mine", PanelLayout(sizes, rows));   // pads numbered row by row: 1 2 / 3 4, with the look of the shipped base plots
layout[0].SetDefaultColors({kBlack, kBlue + 1, kRed + 1});    // change any of the look with the ordinary setters
for (uint8_t ratioPad : {3, 4}) layout[ratioPad].SetRefFunc("1");
pm.AddBasePlot(layout);
```
Cells: `Panel(w, h)` scales a panel; `Gap()` between panels makes them independent (own axes); `Empty()` / `Empty(w, h)` leaves a pad for text; `Hole()` a blank cell without pad number (e.g. a corner beside a ratio panel); `Panel().ColorScale()` reserves room for the panel's own colour scale, while a `ColorScale()` cell holds one scale for the z group of the panel left of it (`ColorScale(padID)`: of that panel). `.Span(columns, rows)` lets a cell cover several columns/rows, listed once in the row where it starts, e.g. `{{Empty(1, 0.2).Span(3)}, {Panel(), Panel(), Panel()}}` for a common legend strip, rows of it filled with `legend.AddDataEntry(padID, dataID)`. `.SpacingAbove(px)`/`.SpacingLeft(px)` sets a touching cell off from the cells above/left of it, for the whole boundary, instead of `SetPanelSpacing` (e.g. `Panel(1, 0.37).SpacingAbove(12)` for a ratio panel). The source of `PlotManager::MakeBasePlot` is the full worked example.

**Keep inputs out of the code.** Machine-specific paths go into project settings (`pm.Setting("inputDir", "/data", "folder of the inputs")` in the program, `srp set <project> inputDir /path` on each machine) or environment variables in the data source strings (`${HOME}/...`); the data source names stay stable across machines. In-memory objects (a graph computed in the program) are registered with `pm.AddDataSource("glauber", &graph)` and used like file data.

**Let the plot show numbers.** Label placeholders (`"<mean[.2f]>"`, `"<entries>"`, `"<integral[.2e]>"`) and `points_text` save hand-copied values; `AddColorOverview("colors", "overview")` renders SciRooPlot's default colour sequence with names and indices (`AddColorOverview("colors", "overview", "1d_mine", 1)`: the colours that pad of a base plot gives its data) (`plot overview colors`), `srp colorwheel` shows all of ROOT's named colours.

## C++ vs Python

Identical names and chains. Differences:
- `from SciRooPlot import *` exports everything: classes, the drawing option aliases (`points`, `colz`, …), `box_placement_t` corners and ROOT's colour/style constants (`kRed`, `kFullCircle`, `kDashed`, `kBird`, …), so `kRed + 1` works.
- Braces become tuples/lists: `Project1D(("pt", 200, [0.1, 20.0]))`, `Project1D(("pt", [0.1, 0.5, 1.0]))`, `AddRatio(["num", "src"], ["den", "src"])` or `AddRatio(("num", "src"), ("den", "src"))` (never `{...}`: a Python set), `Join(["events", "otherSource"], ["run", "event"])`, colour lists `[kBlack, "#1f77b4", (0.2, 0.6, 0.3)]`, gradients `[("#0000ff", 0.0), (kRed, 1.0)]` or `[(0.0, 0.0, 1.0, 0.0), (1.0, 0.0, 0.0, 1.0)]`.
- A list `["name", "src"]` is accepted wherever a `Data` is expected (the Python form of the C++ braces); templates are called the same way: `tmpl("name", "src")`.
- Optional arguments may be left out as in C++; `std::optional` values are `None` when unset.
- No `SRC_DIR` macro: use `Path(__file__).resolve().parent`. The program is plain Python; `plot` runs it with the interpreter from the environment script.
- Python projects are created with `srp init-py` / `srp example-py` and otherwise behave identically.
- numpy/pandas data in memory (Python only): `histo(name, values, bins=100, range=None, weights=None)` (bins counted elsewhere: `histo(name, counts=..., edges=..., errors=None)`), `histo2d(name, x, y, bins=None, range=None, weights=None)`, `graph(name, x, y, xerr=None, yerr=None)` and `table(name, data, columns=None)` (dict of arrays, structured array, DataFrame) return ROOT objects for `pm.AddDataSource("src", [...])`; tables work with `Project1D`/`Filter`/`Define`.
- Text, legend and image boxes are made only with `AddText`/`AddLegend`/`AddImage`; `StatsBox()` and `LegendEntry()` take no arguments, as in C++ (use their setters).

## Pitfalls that cost time

- bash: `plot` is an alias that turns off file-name expansion for its patterns; after `||`, `!` or `time` it needs braces (`make || { plot g .+; }`, `time { plot g p png; }`), otherwise it runs with the wrong condition or unprotected patterns.
- Nothing shows up / "Found no plots matching": the wrong project is selected (`srp projects`, `srp select`), or the program did not run `pm.SaveProject()`, or the group/name regex does not match whole names (`srp matchmode contains` relaxes this).
- `plot` uses the program registered for the project (`srp projects @current`), not the file in the current directory.
- Data not found: check the data source name and that the object name (or path) exists in one of the inputs; `plot ... print` shows the definition; the error of `plot` names the missing data and its data source, with up to three names like it in the inputs ("did you mean …": other case, another folder, a few typos away). For sub-folders use `"src:folder"` or a path in the name, never both for the same folder.
- The same data may be added several times to a pad; refer to data by its number (`plot[1](2)`), there is no lookup by name.
- Axis ranges live on the pad (`plot[1]['X'].SetRange`), data ranges on the data (`SetRangeX`); the first data (or `SetDefinesFrame`) decides the frame.
- Ranges, minimum and maximum stored with an input histogram or graph are ignored: set them in the plot definition. Exception: data marked `.SetDefinesFrame()` and the frame set with `SetFrame` keep them for the frame they draw (e.g. an empty dummy histogram with the y range stored); an explicit `plot[i]['Y'].SetRange` still wins. A projection or profile never applies stored ranges and warns when one sits on an axis it integrates out. Functions from inputs are drawn where they are defined, functions from `AddFunction` span the frame; `SetRangeX` overrides both (a function written from C++ code only has values within its own range).
- Fill colours are drawn for `hist`/`area`/`band`/`bars`; histograms drawn with `line`/`curve` are not filled even if a fill colour is set by the pad defaults.
- Line widths are whole pixels: ROOT stores them as integers, so a fractional width (`SetLine(s, 3.5, c)`, `SetLineWidth(2.5)`, `SetBorder(s, 1.5, c)`, `SetDefaultLineWidth`, `PanelLayout::SetLineWidth`) is rounded to the nearest integer, with a warning. Write whole numbers (`3.`); marker sizes, text sizes and alpha may be fractional. Exclusion contours: a graph drawn `line`/`curve` with width 100 × zone + width (`SetLine(kSolid, 1503., kBlack).SetFill(3354, kBlack)`) hatches a zone of width 15 on one side in its fill, as in ROOT (negative width: the other side).
- Squeezed labels and titles: `SetDimensions` (or `SetWidth`/`SetHeight`) on a plot of a shipped base plot changes its proportions, and the margins, tick lengths and text sizes made for them no longer fit (warned). Take the base plot of the wanted shape (`1d_wide_ratio`, `1d_tall`, or `MakeBasePlot(name, PanelLayout(), BasePlotShape().SetAspectRatio(r))`); for a larger picture keep the ratio, or raise `srp bitmapscale <factor>` for larger png files.
- Rebin/Scale/Normalize on a ratio act on the result — use `.Both().Normalize()` etc. to act on the inputs.
- `num = r.Numer(); den = r.Denom()` are the same ratio: calls on either act on the side selected last. Chain them: `.Numer().RebinX(2).Denom().RebinX(2)`.
- In C++ `AddData({"h", "src"}, "label")` is ambiguous (the brace list also converts to a `std::string`): write `AddData("h", "src", "label")` or `AddData(Data("h", "src"), "label")`. Without a label, `AddData({"h", "src"})` is fine.
- A relative input path is taken relative to the current directory (as the output directory) and stored as an absolute path; for paths that stay valid wherever the program runs, build them from the program's folder (`SRC_DIR`) or start them with an environment variable such as `${HOME}`.
- `from SciRooPlot import *` also brings the drawing option aliases (`line`, `text`, `box`, `col`, …) and the helpers `graph`, `histo`, `table`: a user variable of the same name hides them.
- In bash, quote patterns containing `(`, `)` or `|`.
- Verify by generating: `SCIROOPLOT_VERBOSITY=hint plot <group> <name> png` and look at the file, or `plot ... list`. Messages about a plot follow a line naming it (`<name> from group <group>:`), each with ` - ` after its tag; hints (`[ HINT ]`, shown only at verbosity `hint`) report what a person sees at a glance but a program reading the output does not: a box that found no free room and covers data, a box placed at a position that lies on the data (curves, points, bars; a label on a map is fine) or on another box, a box larger than the frame or reaching beyond its pad, an empty legend or text (not drawn), x labels running into each other, labels hidden beside a touching panel that shares no axis, values of data cut off at the top or bottom of the frame, error bars ending a little beyond it, 1d data filling under a tenth of the height of a linear y axis (looks flat: a range set too wide), data drawn alike (nothing tells them apart), data drawn invisible (alpha 0, size or width 0, the colour of the background), a band or boxes with a colour and alpha but no fill style (only the outline is drawn: `SetFillStyle(1001)`), error bars in another colour than their markers because only one of the two is set (`SetColor` sets both), a log axis holding no power of ten or a single one without labels between them (no label or a single one; `SetMoreLogLabels()` adds them), data in different colours without a legend in the plot, an axis with labels but no title, data in under a quarter of the width of a linear x axis (for bars drawn with HBAR: cut off at the left or right, under a quarter of the height), a map in colours without a colour scale, a linear axis with one or two labels, a y title reaching beyond the edge of its pad (cut off), `$` or a backslash command (`\alpha`) in a title or text (ROOT draws `$` as it is and a backslash as TMathText in another font: write TLatex, `#alpha`, `p_{T}`), an axis title or a line of text that reads as a name in code (`pt_reco`, `nTracks`); settings without effect that the plot shows anyway (a colour scale at the edge of its pad, a fit stored with the input and not drawn, room or a view where it cannot apply). Hints at style, each naming its remedy: a box at a set position on the ticks of the frame, close to them while a small shift is free, touching data, wider than the frame, nearly aligned with another box or with contents overlapping it (where there is free room the hint gives the position, and for a box without free room the room above the data that holds it); box text under 70% of the axis label size; legend rows with the same label, showing an object name, all repeating the same words, or in the reverse order of the curves; an axis title longer than its axis (cut off); points crowding at the start of a linear axis while spanning decades (a log axis), a few values far out setting the range of a pad with a reference line; stars and diamonds drawn much smaller than other markers of the same size, markers of many points merging into a band, data covered by opaque fills or larger markers of data added after it, markers vanishing in error bars as wide as them, markers on the upper or lower line of the frame (an efficiency of 1 with the range ending at 1), an x range cutting off the last few filled bins or points of the input (a range asked for: accept it), a y range ending far above data and boxes, a reference line on the edge of the frame, the one-pixel dot marker, a colour too light against the background, the same marker or line style in colours close to each other; an input drawn with different colours or markers in two pads (data and its ratio), a reference line not in the colour of the data the ratios divide by; at the end of a run, an input beside the same inputs with other colours or markers set in two plots, or giving the frame with other x titles. Each hint ends with its id in brackets (`[no-legend]`): when what it points at is meant, `plot[<pad>].AcceptHint("<id>")` (pad 0: all pads) keeps it from coming back, so a later check does not reopen the choice. The run ends with the number of hints (`3 hints in 2 plots.`); `SCIROOPLOT_STRICT=1 plot <group> <name> png` fails (exit status 1) while any hint is left, for a loop of plotting and fixing. Work through them until none is left, then look at the picture: a hint is followed to the letter at a cost (room above the data empties the frame, smaller markers can hide points), and what a plot says (labels, titles, units) no hint checks. At verbosity `debug` each plot also logs what it shows, pad by pad: the frame (axis ranges, log, or a 3d view or polar), each data item as drawn (class, drawing option, marker, line and fill with their colours, the z range of 2d data, for 1d histograms and graphs how many values lie within the x range of the frame and how many of them above or below it), the position of every legend, text, statistics box, image and shape as a double-click in `show` mode prints it (in the coordinates given, ready to copy into the code) and the rows of each legend with their placeholders filled in: check a plot against what was meant with `SCIROOPLOT_VERBOSITY=debug plot <group> <name> png`. The same as json, with each plot's file and its hints (id, pad, text), warnings and errors, at any verbosity: `SCIROOPLOT_REPORT=report.json plot <group> <name> png` (`ok`, the counts, `files` (every file written), `plots[].pads[].frame/data/boxes/legends`, `plots[].messages`, and `messages` about no plot made). Only the `plot` command of `env.sh` runs a changed program first: `<prefix>/bin/plot` called directly (e.g. under `xvfb-run`) uses the stored definitions and warns when the program file is newer than them (a changed module it imports is not looked for). `SCIROOPLOT_VERBOSITY` sets the verbosity of one command and leaves the user's `srp verbosity` as it is; likewise `SCIROOPLOT_PROJECT=<name>` works on a registered project without `srp select` (`plot`, `srp … @current`, the `plot` command of `env.sh`; a project added meanwhile is not selected either), so the user's selected project stays as it is: use it rather than `srp select` when working on the user's computer.
- Working on the user's computer, leave their setup as it was: check with `SCIROOPLOT_PROJECT=<name>` instead of `srp select`, `SCIROOPLOT_VERBOSITY` instead of `srp verbosity`, and `SCIROOPLOT_OUTDIR=<scratch folder>` so that `plot` writes its pictures and joined files (`root+`, `pdf+`, `gif+`) there instead of over the files in the project's output folder (the stored output folder stays as it is; one naming a variable that is not set writes no files and says so; an empty `SCIROOPLOT_OUTDIR` counts as not set, so the files go to the project's output folder). Don't change the global settings (`srp verbosity`, `matchmode`, `plotmode`, `bitmapscale`, `screenscale`) or the registry (`srp add`, `remove`, `init-*`, `example-*`) unless asked. A quick check of an idea needs no project: a script with its own `PlotManager()`, `SetOutputDirectory(<scratch folder>)`, the base plots it uses and `GeneratePlots(...)`, without `SaveProject()`, touches nothing of the user's. `plot` on a project whose program changed runs the program and stores its definitions, as the user's own `plot` would.

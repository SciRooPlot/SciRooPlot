from SciRooPlot import *  # pyright: ignore[reportWildcardImportFromLibrary]
from pathlib import Path
import math
import sys

SRC_DIR = str(Path(__file__).resolve().parent) + "/"

# The plots below are organised in groups and subgroups (higgs/diphoton, detector/pid, ...).
# Each plot is produced with `plot <group> <name> [mode]`, where group and name are regular expressions:
#   plot higgs/diphoton massSpectrum      one plot
#   plot higgs .+ pdf                     all plots of the group "higgs" and its subgroups as PDF
#   plot detector '.*(Eff|Res).*'         every plot in "detector" whose name contains Eff or Res

# labels shown on most plots
EXPERIMENT = "Example Experiment"
COLLISIONS = "pp, #sqrt{#it{s}} = 13.6 TeV"


def DefineDataSources(pm: PlotManager):
    """Data sources: a short name for one or more input files, used when adding data to a plot."""
    # pseudo-data shipped with SciRooPlot; replace these with your own files
    inputFolder = "${SCIROOPLOT_DATA_DIR}/ExampleData"

    # a whole file: objects are addressed by their path inside the file, e.g. "diphoton/mgg_data"
    pm.AddDataSource("higgs", inputFolder + "/higgs.root")
    # "file.root:path" makes a directory (or TList) inside the file the entry point
    pm.AddDataSource("data", inputFolder + "/spectra.root:data")
    pm.AddDataSource("mc", inputFolder + "/spectra.root:mc")
    # typical analysis output: one TList per task inside a directory
    for task in ["EventQA", "TriggerQA", "TrackQA", "PIDQA", "CaloQA"]:
        pm.AddDataSource(task, inputFolder + "/AnalysisResults_data.root:" + task + "/output")
        pm.AddDataSource(task + "_MC", inputFolder + "/AnalysisResults_mc.root:" + task + "/output")
    # trees and tables (.csv, .txt, .dat, ...) are turned into histograms or graphs when plotted
    pm.AddDataSource("tracks", inputFolder + "/tracks.root")
    pm.AddDataSource("published", inputFolder + "/ptSpec_published.csv")
    pm.AddDataSource("testbeam", inputFolder + "/testbeam.csv")
    pm.AddDataSource("luminosity", inputFolder + "/luminosity.csv")
    pm.AddDataSource("runQA", inputFolder + "/runQA.csv")
    pm.AddDataSource("systematics", inputFolder + "/systematics.csv")
    pm.AddDataSource("dimuon", inputFolder + "/dimuon.root")
    pm.AddDataSource("decays", inputFolder + "/decays.root")
    pm.AddDataSource("ml", inputFolder + "/ml.root")
    pm.AddDataSource("medical", inputFolder + "/medical.root")
    pm.AddDataSource("atomic", inputFolder + "/atomic.root")
    pm.AddDataSource("accelerator", inputFolder + "/accelerator.root")
    pm.AddDataSource("co2", inputFolder + "/co2.csv")
    pm.AddDataSource("stars", inputFolder + "/stars.csv")
    pm.AddDataSource("spikes", inputFolder + "/spikes.csv")
    pm.AddDataSource("nuclear", inputFolder + "/nuclear.root")
    pm.AddDataSource("neutrino", inputFolder + "/neutrino.root")
    pm.AddDataSource("searches", inputFolder + "/searches.root")
    pm.AddDataSource("neutronstars", inputFolder + "/neutronstars.root")
    pm.AddDataSource("biophysics", inputFolder + "/biophysics.root")
    pm.AddDataSource("theory", inputFolder + "/theory.root")
    pm.AddDataSource("astronomy", inputFolder + "/astronomy.root")
    pm.AddDataSource("trigger", inputFolder + "/trigger.root")
    pm.AddDataSource("timeline", inputFolder + "/timeline.root")
    pm.AddDataSource("tpc", inputFolder + "/tpc.root")
    pm.AddDataSource("temperature", inputFolder + "/temperature.csv")
    pm.AddDataSource("warming", inputFolder + "/warming.csv")
    pm.AddDataSource("climate", inputFolder + "/climate.root")
    pm.AddDataSource("membrane", inputFolder + "/membrane.csv")
    pm.AddDataSource("tuning", inputFolder + "/tuning.csv")
    pm.AddDataSource("clustering", inputFolder + "/clustering.root")
    pm.AddDataSource("mdn", inputFolder + "/mdn.root")
    pm.AddDataSource("electronics", inputFolder + "/electronics.root")
    pm.AddDataSource("detector", inputFolder + "/detector.root")
    pm.AddDataSource("qcd", inputFolder + "/qcd.root")
    pm.AddDataSource("energyScan", inputFolder + "/spectra.root:energyScan")
    # a directory: all files in it (and its subdirectories) form one data source
    pm.AddDataSource("jets", inputFolder + "/jets/")
    # several files: they are searched in the given order, the first file containing an object wins
    pm.AddDataSource("heavyion", [inputFolder + "/heavyion.root", inputFolder + "/raa_published.csv"])
    # in-memory objects created in this program are stored with the project
    # mean numbers of participating nucleons and of binary nucleon-nucleon collisions in Pb-Pb collisions per centrality class
    # (illustrative Glauber values; x errors: half the width of the class), two graphs in one data source
    centre = [2.5, 7.5, 15.0, 25.0, 35.0, 45.0, 55.0, 65.0, 75.0, 85.0]
    halfWidth = [2.5, 2.5, 5.0, 5.0, 5.0, 5.0, 5.0, 5.0, 5.0, 5.0]
    nPart = [383.0, 331.0, 262.0, 188.0, 131.0, 87.0, 54.0, 31.0, 16.0, 7.0]
    nColl = [1762.0, 1380.0, 978.0, 600.0, 346.0, 186.0, 91.0, 40.0, 15.0, 5.0]
    pm.AddDataSource("glauber", [graph("npart", centre, nPart, halfWidth), graph("ncoll", centre, nColl, halfWidth)])

    # more options:
    # pm.AddDataSource("merged", ["/path/to/a.root", "/path/to/b.root"]).CombineInputs()  # several files read together (without CombineInputs: the first that holds the data)
    # pm.AddDataSource("folder", "/path/to/folder/")                      # all files in a directory
    # pm.AddDataSource("local", SRC_DIR + "../rel/path/to/file.root")     # relative to this file
    # pm.AddDataSource("numbers", histo("myHist", [1.2, 3.4, 2.2]))       # histograms can be made in-memory, too
    # pm.AddDataSource("frame", table("events", df))                      # and trees from a pandas DataFrame or a dict of arrays


def DefineBasePlots(pm: PlotManager):
    """Base plots: layouts that the plots build upon (third argument of the Plot constructor).
    SciRooPlot provides base plots with consistent layout among them: text sizes, tick lengths, distances, line
    widths and marker sizes are the same in every panel, so that plots of different layouts look alike.
    The name describes the layout: <type>[_wide|_tall][_<columns>x<rows>][_ratio][_gap], with type 1d (plain
    panels) or 2d (panels with colour scale), wide or tall panels, a grid of panels sharing their axes, a ratio
    panel below each panel, or gaps between independent panels. Pads are numbered row by row.
    The code of PlotManager::MakeBasePlot shows how they are made with PanelLayout, as a start for your own."""
    for name in ["1d", "1d_wide", "1d_2x1", "1d_2x2", "1d_3x1", "1d_2x1_gap", "1d_3x1_gap", "1d_3x2_gap", "1d_wide_1x2", "2d", "2d_2x1", "2d_2x1_gap", "2d_3x1", "2d_2x2"]:
        pm.AddBasePlot(PlotManager.MakeBasePlot(name))
    # the ratio base plots with a thin dashed line at unity in their ratio pads
    for name, ratioPads in [("1d_ratio", [2]), ("1d_2x1_ratio", [3, 4])]:
        ratioBase = PlotManager.MakeBasePlot(name)
        for pad in ratioPads:
            ratioBase[pad].SetRefFunc("1").SetLine(kDashed, 2.0, kGray + 2)
        pm.AddBasePlot(ratioBase)
    # a base plot can be adapted before adding it, e.g. for all 2d plots with a logarithmic z axis
    logz = PlotManager.MakeBasePlot("2d")
    logz.SetName("2d_logz")
    logz[1]['Z'].SetLog()
    pm.AddBasePlot(logz)
    # and other proportions: a frame twice as wide as high for maps of the whole sphere, with small margins (a map has no axes)
    worldMap = PlotManager.MakeBasePlot("2d_wide", PanelLayout().SetMargins(32.0, 32.0, 32.0, 32.0), BasePlotShape().SetAspectRatio(2.0))
    worldMap.SetName("2d_map")
    pm.AddBasePlot(worldMap)
    # the same proportions with the margins of the shipped base plots, for a map with longitude and latitude as its axes
    lonLatMap = PlotManager.MakeBasePlot("2d_wide", PanelLayout(), BasePlotShape().SetAspectRatio(2.0))
    lonLatMap.SetName("2d_lonlat")
    pm.AddBasePlot(lonLatMap)
    # a map of a region in longitude and latitude, true to scale at 52 degrees north: a degree of longitude is cos(52 deg) = 0.62 of
    # a degree of latitude, so 45 x 38 degrees of Europe need a frame 1.37 times as high as wide
    regionMap = PlotManager.MakeBasePlot("2d_tall", PanelLayout(), BasePlotShape().SetAspectRatio(1.37))
    regionMap.SetName("2d_europe")
    pm.AddBasePlot(regionMap)


def DefineHiggsPlots(pm: PlotManager):
    """Higgs boson: invariant-mass spectra, fits, expected vs. observed, exclusion limits."""
    # data with fit functions, and a ratio pad dividing the data by the background fit ------------
    plot = Plot("massSpectrum", "higgs/diphoton", "1d_ratio")
    plot[1].AddData("diphoton/mgg_data", "higgs", "data")
    plot[1].AddData("diphoton/mgg_sigBkgFit", "higgs", "fit: signal + bkg.").SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddData("diphoton/mgg_bkgFit", "higgs", "fit: bkg. only").SetLine(kDashed, 3.0, "#2f4fb0")
    plot[1].AddText(0.52, 0.95, [EXPERIMENT, COLLISIONS, "140 fb^{-1}, H #rightarrow #gamma#gamma"])  # clear of the signal window
    plot[1].AddLegend(0.52, 0.65)  # upper left corner of the box, as fractions of the frame
    plot[2].AddRatio(["diphoton/mgg_data", "higgs"], ["diphoton/mgg_bkgFit"])  # histogram / function
    plot[2].SetRefFunc("1").SetLine(kDashed, 3.0, "#2f4fb0")  # the line at unity is the background fit: in its look
    plot[2]['Y'].SetTitle("data / bkg.").SetRange(0.87, 1.15)
    for pad in [1, 2]:  # the signal window as a shape behind the data: not data, so no legend row and not in the axis ranges
        plot[pad].AddRegionX(120.0, 130.0).SetBehindData()
    pm.AddPlot(plot)

    # normalised shape; <mean> etc. in a label are replaced by properties of the data -------------
    plot = Plot("signalShape", "higgs/diphoton", "1d")
    plot[1].AddData("diphoton/mgg_signalMC", "higgs", "simulation, mean = <mean[.2f]> GeV").Normalize().SetDrawOption(hist).SetColor("#d6403a")
    plot[1].AddLegend(0.04, 0.93)
    plot[1]['Y'].SetTitle("normalised counts").SetRange(0.0, 0.05)
    pm.AddPlot(plot)

    # expectation as a filled area, data as points ------------------------------------------------
    plot = Plot("massSpectrum", "higgs/fourLepton", "1d")
    plot[1].AddData("fourLepton/m4l_sigPlusBkg", "higgs", "background + H(125)").SetDrawOption(hist).SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddData("fourLepton/m4l_background", "higgs", "background (Z#rightarrow4l, ZZ*, Z+jets)").SetDrawOption(hist).SetFill(1001, "#b9d3ee").SetLineColor("#b9d3ee")
    plot[1].AddData("fourLepton/m4l_data", "higgs", "data").SetColor(kBlack).SetMarkerStyle(kFullCircle).SetMarkerSize(1.2)
    plot[1].AddText(0.06, 0.93, [EXPERIMENT, "H #rightarrow ZZ* #rightarrow 4l"])
    plot[1].AddLegend(0.06, 0.75)
    plot[1]['Y'].SetRange(-2.0, 40.0)
    pm.AddPlot(plot)

    # "Brazil plot": uncertainty bands, a reference line, the first data defines the frame --------
    plot = Plot("brazilPlot", "higgs/limits", "1d")
    # legend entries follow the data by default; here the bands should appear as filled boxes
    plot[1].AddData("limits/band2sigma", "higgs", "expected #pm 2#sigma").SetDrawOption(band).SetFill(1001, "#f5b041").SetLineColor("#f5b041").SetLegendEntry(LegendEntry().SetSymbolElements("F"))
    plot[1].AddData("limits/band1sigma", "higgs", "expected #pm 1#sigma").SetDrawOption(band).SetFill(1001, "#6bbf59").SetLineColor("#6bbf59").SetLegendEntry(LegendEntry().SetSymbolElements("F"))
    plot[1].AddData("limits/expected", "higgs", "expected").SetDrawOption(line).SetLine(kDashed, 3.0, kBlack)
    plot[1].AddData("limits/observed", "higgs", "observed").SetDrawOption(points_line).SetColor(kBlack).SetMarkerStyle(kFullCircle).SetMarkerSize(0.8)
    plot[1].SetRefFunc("1").SetLine(kSolid, 3.0, "#d6403a")  # SM expectation
    plot[1].AddLegend(0.06, 0.93)
    plot[1]['Y'].SetLog().SetRange(0.08, 20.0)
    pm.AddPlot(plot)


def DefineSpectraPlots(pm: PlotManager):
    """Charged-particle spectra: data vs. simulation, a published reference, 2d data and projections."""
    # templates: how each kind of data looks, said once; measured("ptSpec") is the data "ptSpec" of the source "data" in this look,
    # and changing a template here changes every plot that uses it
    measured = Data().SetDataSource("data").SetColor(kBlack).SetMarkerStyle(kFullCircle).SetMarkerSize(1.0)
    simulated = Data().SetDataSource("mc").SetDrawOption(hist_open).SetLine(kSolid, 3.0, "#d6403a")

    plot = Plot("ptSpectrum", "spectra", "1d")
    plot[1].AddData(measured("ptSpec"), "data")
    plot[1].AddData(simulated("ptSpec"), "simulation")
    plot[1].AddLegend()
    plot[1].AddText([EXPERIMENT, COLLISIONS, "|#eta| < 0.8"])
    plot[1]['X'].SetLog().SetRange(0.15, 10.0)
    plot[1]['Y'].SetLog()
    pm.AddPlot(plot)

    # a copy of the plot above, extended by a ratio pad
    ratioPlot = Plot(plot, "ptSpectrumRatio", "spectra")
    ratioPlot.SetBasePlot("1d_ratio")
    ratioPlot[2].AddRatio(["ptSpec", "data"], ["ptSpec", "mc"]).SetRangeX(0.15, 6.0)  # where the data still have statistics
    ratioPlot[2].SetRefFunc("1").SetLine(kSolid, 2.0, "#d6403a")  # the line at unity is the simulation: in its look
    ratioPlot[2]['Y'].SetTitle("data / sim.").SetRange(0.8, 1.7)
    ratioPlot[0]['X'].SetLog().SetRange(0.15, 10.0)  # pad 0 holds settings shared by all pads
    pm.AddPlot(ratioPlot)

    # table columns become a graph; any C++ expression of the columns can be used -----------------
    plot = Plot("ptSpectrumPublished", "spectra", "1d")
    plot[1].AddData(measured("ptSpec"), "this analysis").SetRangeX(0.15, 10.0)  # where this analysis has the statistics
    plot[1].AddData("ptSpec_published", "published", "published (stat. #oplus syst.)").Scatter("pt", "value", "pt_err", "sqrt(stat*stat + syst*syst)").SetColor("#3a78c2").SetMarkerStyle(kOpenSquare).SetMarkerSize(1.3)
    plot[1].AddLegend()
    plot[1]['X'].SetLog().SetRange(0.1, 20.0)  # room for every published point
    plot[1]['Y'].SetLog().SetRange(5e-6, 15.0)
    pm.AddPlot(plot)

    plot = Plot("multiplicity", "spectra", "1d")
    plot[1].AddData(measured("multDist"), "data, #LT#it{N}_{ch}#GT = <mean[.1f]>")
    plot[1].AddData(simulated("multDist"), "simulation, #LT#it{N}_{ch}#GT = <mean[.1f]>")
    plot[1].AddLegend()
    plot[1]['X'].SetRange(0.0, 60.0)
    plot[1]['Y'].SetLog()
    pm.AddPlot(plot)

    plot = Plot("ptVsMult", "spectra", "2d_logz")
    plot[1].AddData("ptVsMult", "data")
    pm.AddPlot(plot)

    # projections of a 2d histogram in a loop, each divided by the lowest class -------------------
    plot = Plot("ptInMultClasses", "spectra", "1d_ratio")
    classes = [(46, 60), (31, 45), (21, 30), (11, 20), (1, 10)]  # from the hardest spectrum down: the legend rows in the order of the curves
    # one colour per class, set on the spectrum and on its ratio (the lowest class has none), and on the line at unity for the lowest class
    colors = [kRed + 1, kOrange + 7, kGreen + 2, kAzure + 7, kBlue + 2]
    for (low, high), color in zip(classes, colors):
        label = f"{low} #leq #it{{N}}_{{ch}} #leq {high}"
        # ProjectY(from, to, True): project onto y for x in [from, to] (in axis units, not bins)
        plot[1].AddData("ptVsMult", "data", label).ProjectY(low, high, True).Normalize().SetRangeX(0.0, 2.6).SetColor(color)
        if low > 1:
            # Numer() / Denom() / Both(): the following settings act on numerator, denominator or both
            plot[2].AddRatio(["ptVsMult", "data"], ["ptVsMult"]).Numer().ProjectY(low, high, True).Denom().ProjectY(1, 10, True).Both().Normalize().Result().SetRangeX(0.0, 2.6).SetColor(color)
    plot[1].AddLegend()
    plot[2].SetRefFunc("1").SetLine(kSolid, 2.0, kBlue + 2)
    plot[0]['X'].SetRange(0.0, 2.6)
    plot[1]['Y'].SetLog().SetRange(2e-5, 0.4).SetTitle("normalised counts")  # the first data would set the range: the lowest class reaches further down
    plot[2]['Y'].SetLog().SetTitle("ratio to lowest").SetRange(0.2, 150.0)  # the ratios grow over two orders of magnitude
    pm.AddPlot(plot)

    # Normalize().Cumulative() sums the normalised distribution from the left: the probability to find at most N_ch particles,
    # rising to 1 (Cumulative(False) sums from the right) ----------------------------------------------------------------------
    plot = Plot("multiplicityCumulative", "spectra", "1d")
    plot[1].AddData(measured("multDist"), "data").Normalize().Cumulative()
    plot[1].AddData(simulated("multDist"), "simulation").Normalize().Cumulative()
    plot[1].AddLegend(0.56, 0.43)
    plot[1]['X'].SetRange(0.0, 60.0)
    plot[1]['Y'].SetRange(0.0, 1.1).SetTitle("#it{P}(#leq #it{N}_{ch})")
    pm.AddPlot(plot)

    # ProjectX(from, to, True): multiplicity of events with a track in a given pT range ------------
    plot = Plot("multiplicityForHighPt", "spectra", "1d")
    plot[1].AddData("ptVsMult", "data", "#it{p}_{T} < 1 GeV/#it{c}").RebinX(3).ProjectX(0.0, 1.0, True).Normalize()
    plot[1].AddData("ptVsMult", "data", "2 < #it{p}_{T} < 5 GeV/#it{c}").RebinX(3).ProjectX(2.0, 5.0, True).Normalize()
    plot[1].AddLegend(0.37, 0.93)
    plot[1]['Y'].SetTitle("normalised counts")
    pm.AddPlot(plot)

    # charged-particle spectra at twelve collision energies from a model, measurements at five of them; one colour per energy, with
    # a key of the colours beside the panels (a narrow panel showing a histogram with one labelled cell per energy, coloured by the same
    # colours as palette); the spectra are scaled by 100 per energy step to be seen apart, the ratio shows model / data as a line per energy with the data uncertainty as band
    energies = ["1.5", "2.76", "5.02", "5.36", "7", "8", "9.62", "13", "13.6", "14", "20", "27"]
    measuredEnergies = ["2.76", "5.02", "7", "8", "13"]
    energyColors = ["#e0607e", "#e5743c", "#c98f2b", "#a19e2c", "#69ab2e", "#30ae5e", "#2ca88e", "#2ba0b5", "#3b91e6", "#8c80e6", "#c26be0", "#e562b8"]
    # the layout: a panel with its ratio below and, set off by a gap, a narrow panel over both rows for the key
    pm.AddBasePlot(Plot("1d_ratio_key", PanelLayout([[Panel(), Gap(), Panel(0.08, 1.0).Span(1, 2)], [Panel(1.0, 0.4), Gap()]])))
    plot = Plot("energyScan", "spectra", "1d_ratio_key")
    for i, (energy, color) in enumerate(zip(energies, energyColors)):
        plot[1].AddData(f"model_{energy}", "energyScan").Scale(100.0**i).SetLine(kSolid, 3.0, color)
        if energy in measuredEnergies:
            plot[1].AddData(f"data_{energy}", "energyScan").Scale(100.0**i).SetColor(color).SetMarkerStyle(kFullCircle).SetMarkerSize(1.0)
            plot[3].AddRatio([f"model_{energy}", "energyScan"], [f"data_{energy}"]).SetDrawOption("L3").SetFill(1001, color, 0.3).SetLine(kSolid, 3.0, color)
    legend = plot[1].AddLegend(0.06, 0.26).SetTitle("scaled by 100 per energy")  # in the free corner, clear of the curves
    legend.AddEntry("data").SetSymbolElements("PE").SetMarker(kFullCircle, 1.0, kGray + 2).SetLineColor(kGray + 2)
    legend.AddEntry("model").SetSymbolElements("L").SetLine(kSolid, 3.0, kGray + 2)
    plot[1].AddText(0.06, 0.98, [EXPERIMENT, "pp, charged particles, |#it{#eta}| < 0.8"])
    plot[1]['X'].SetLog().SetRange(0.07, 60.0)
    plot[1]['Y'].SetLog().SetRange(1e-17, 1e31).SetTitle("1/#it{N}_{ev} d^{2}#it{N}/(d#it{p}_{T}d#it{#eta}) (GeV/#it{c})^{-1}")
    plot[2].AddData("key", "energyScan").SetDrawOption(col)
    plot[2].SetPalette([(color, i / 11.0) for i, color in enumerate(energyColors)], None, 12)
    plot[2]['Z'].SetRange(0.5, 12.5)
    plot[2]['X'].SetLabelSize(0.0).SetTickLength(0.0)  # no axis along the key (also in ROOT's web canvas)
    plot[2]['Y'].SetTickLength(0.0)
    plot[3].AddHorizontalLine(1.0).SetLine(kDashed, 3.0, kBlack).SetBehindData()
    plot[3]['X'].SetTitle("#it{p}_{T} (GeV/#it{c})")
    plot[3]['Y'].SetRange(0.85, 1.15).SetTitle("model / data")
    for pad in [1, 3]:
        plot[pad].SetLeftMargin(0.17)  # room for the axis title
    pm.AddPlot(plot)

    # the same in a grid: three energies, each in its panel; the legend for all of them in the empty fourth cell (rows for the data of
    # another pad: AddDataEntry(padID, dataID))
    pm.AddBasePlot(Plot("1d_2x2_corner", PanelLayout([[Panel(), Panel()], [Panel(), Empty()]])))  # three panels, the fourth cell empty
    plot = Plot("energyScanPanels", "spectra", "1d_2x2_corner")
    for pad, energy in enumerate(["2.76", "7", "13"], 1):
        plot[pad].AddData(f"model_{energy}", "energyScan", "model").SetLine(kSolid, 3.0, "#3a78c2")
        plot[pad].AddData(f"data_{energy}", "energyScan", "data").SetColor(kBlack).SetMarkerStyle(kFullCircle).SetMarkerSize(1.0)
        plot[pad].AddText(0.57, 0.92, f"#sqrt{{#it{{s}}}} = {energy} TeV")
    legend = plot[4].AddLegend(0.25, 0.6)
    legend.AddDataEntry(1, 2)
    legend.AddDataEntry(1, 1)
    plot[4].AddText(0.25, 0.85, [EXPERIMENT, "pp, charged particles", "|#it{#eta}| < 0.8"])
    plot[0]['X'].SetLog().SetRange(0.1, 20.0).SetTitle("#it{p}_{T} (GeV/#it{c})")
    plot[0]['Y'].SetLog().SetRange(2e-6, 50.0).SetTitle("1/#it{N}_{ev} d^{2}#it{N}/(d#it{p}_{T}d#it{#eta}) (GeV/#it{c})^{-1}")
    pm.AddPlot(plot)

    # the same 2d histogram shown in 3d, as contours and as candles ------------------------------
    plot3d = Plot("ptVsMultLego", "spectra/2dViews", "1d_3dview")
    plot3d[1].AddData("ptVsMult", "data").RebinXY(4, 2).Scale(1e-3).SetDrawOption(lego)
    plot3d[1]['Y'].SetNumDivisions(505)
    plot3d[1]['Z'].SetTitle("tracks (10^{3})")
    plot3d[1].SetView(35.0, 240.0)  # viewing angles theta and phi in degrees
    pm.AddPlot(plot3d)

    plotContours = Plot("ptVsMultContours", "spectra/2dViews", "2d_logz")
    plotContours[1].AddData("ptVsMult", "data").SetDrawOption(cont_fillz).SetContours(12)
    plotContours[1].SetPalette(kViridis)  # any ROOT palette, or a custom gradient like the colours above
    pm.AddPlot(plotContours)

    plotCandles = Plot("ptVsMultCandles", "spectra/2dViews", "1d")
    plotCandles[1].AddData("ptVsMult", "data").RebinX(10).SetDrawOption(candle)  # one candle per x bin
    plotCandles[1]['Y'].SetRange(0.0, 3.0)
    pm.AddPlot(plotCandles)


def DefineDetectorPlots(pm: PlotManager):
    """Detector performance: event selection, tracking, particle identification, calorimetry."""
    # ---- events ---------------------------------------------------------------------------------
    # data vs. simulation; Both() normalises numerator and denominator before dividing
    plot = Plot("vertexZ", "detector/events", "1d_ratio")
    plot[1].AddData("hVtxZ", "EventQA", "data").Normalize()
    plot[1].AddData("hVtxZ", "EventQA_MC", "simulation").Normalize().SetDrawOption(hist).SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddLegend(0.05, 0.94)
    # the first data defines the frame: leave room for the simulation, which peaks higher
    plot[1]['Y'].SetTitle("normalised counts").SetMaxRange(0.036)
    plot[2].AddRatio(["hVtxZ", "EventQA"], ["hVtxZ", "EventQA_MC"]).Both().Normalize().Result().SetRangeX(-20.0, 20.0)
    plot[2].SetRefFunc("1").SetLine(kSolid, 2.0, "#d6403a")  # the line at unity is the simulation: in its colour
    plot[2]['Y'].SetTitle("data / sim.").SetRange(0.5, 3.9)
    pm.AddPlot(plot)

    # labelled bins, with the bin contents printed on top
    plot = Plot("eventSelection", "detector/events", "1d_wide")
    plot[1].AddData("hEventSelection", "EventQA").SetDrawOption("HIST TEXT0").SetTextFormat(".0f").SetFill(1001, "#b9d3ee")
    plot[1]['Y'].SetRange(0.0, 1.15e6)  # ends between two labels: a label at the top would touch the factor of the axis
    pm.AddPlot(plot)

    # ---- tracking -------------------------------------------------------------------------------
    # acceptance map: the hole is a TPC sector that was switched off
    plot = Plot("etaPhi", "detector/tracking", "2d")
    plot[1].AddData("hEtaPhi", "TrackQA")
    plot[1].SetPalette(kViridis)
    pm.AddPlot(plot)

    # two colour maps side by side: data and simulation
    plot = Plot("etaPhiDataVsSim", "detector/tracking", "2d_2x1")
    plot[1].AddData("hEtaPhi", "TrackQA")
    plot[1].AddText(0.05, 0.93, "data")
    plot[2].AddData("hEtaPhi", "TrackQA_MC")
    plot[2].AddText(0.05, 0.93, "simulation")
    plot[0].SetPalette(kViridis)
    plot[0]['X'].SetNumDivisions(505)
    pm.AddPlot(plot)

    # efficiency = reconstructed / generated; SetCorrelated() gives binomial errors
    plot = Plot("trackingEfficiency", "detector/tracking", "1d")
    plot[1].AddRatio(["hPt", "TrackQA_MC"], ["hPtGen"]).SetCorrelated().SetRangeX(0.1, 3.0)  # the simulation runs out of tracks above
    plot[1]['X'].SetLog().SetRange(0.1, 5.0)
    plot[1]['Y'].SetTitle("tracking efficiency").SetRange(-0.05, 1.0).SetGrid()
    pm.AddPlot(plot)

    plot = Plot("ptResponse", "detector/tracking", "2d_logz")
    plot[1].AddData("hPtRecVsGen", "TrackQA_MC")
    pm.AddPlot(plot)

    # histograms from a tree: variables, binning and selections are chosen at plot time
    plot = Plot("dcaXY", "detector/tracking", "1d")
    plot[1].AddData("tracks", "tracks", "secondaries").Project1D(("dcaXY", 50, [-0.5, 0.5])).Filter("!isPrimary").SetDrawOption(hist).SetFill(1001, "#f6c1bb").SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddData("tracks", "tracks", "primaries").Project1D(("dcaXY", 50, [-0.5, 0.5])).Filter("isPrimary").SetDrawOption(hist).SetLine(kSolid, 3.0, "#2f4fb0")
    plot[1].AddData("tracks", "tracks", "all tracks").Project1D(("dcaXY", 50, [-0.5, 0.5])).SetColor(kBlack).SetMarkerStyle(kFullCircle).SetMarkerSize(1.2)
    plot[1].AddLegend(0.58, 0.93)
    plot[1]['X'].SetTitle("DCA_{#it{xy}} (cm)").SetNumDivisions(505)
    plot[1]['Y'].SetLog().SetRoomAboveMax(0.3).SetTitle("tracks")  # the frame is from the first data: room above all data of the pad
    pm.AddPlot(plot)

    # Define() adds a derived column that can then be used for projections and filters
    plot = Plot("trackSelection", "detector/tracking", "1d")
    ptBins = [0.1, 0.2, 0.3, 0.5, 0.7, 1.0, 1.5, 2.0, 3.0, 5.0, 10.0]
    plot[1].AddData("tracks", "tracks", "all tracks").Project1D(("pt", ptBins))
    plot[1].AddData("tracks", "tracks", "#it{N}_{cls} > 120, |DCA_{#it{xy}}| < 3#sigma").Define("dcaSigma", "0.002 + 0.003 / pt").Project1D(("pt", ptBins)).Filter("nClustersTPC > 120").Filter("abs(dcaXY) < 3 * dcaSigma")
    plot[1].AddLegend()
    plot[1]['X'].SetLog().SetTitle("#it{p}_{T} (GeV/#it{c})")
    plot[1]['Y'].SetLog().SetTitle("tracks")
    pm.AddPlot(plot)

    # Profile1D(x, y): mean of y in bins of x
    plot = Plot("clustersVsEta", "detector/tracking", "1d")
    plot[1].AddData("tracks", "tracks").Profile1D(("eta", 18, [-0.9, 0.9]), "nClustersTPC")
    plot[1]['X'].SetTitle("#eta")
    plot[1]['Y'].SetTitle("#LT#it{N}_{cls}^{TPC}#GT").SetRange(115.0, 155.0)
    pm.AddPlot(plot)

    # two different quantities side by side, each with its own palette and colour scale (_gap: the panels share no axis)
    plot = Plot("trackingQAMaps", "detector/tracking", "2d_2x1_gap")
    plot[1].AddData("tracks", "tracks").Project2D(("eta", 18, [-0.9, 0.9]), ("phi", 36, [0.0, 2.0 * math.pi]))
    plot[2].AddData("tracks", "tracks").Profile2D(("eta", 18, [-0.9, 0.9]), ("phi", 36, [0.0, 2.0 * math.pi]), "nClustersTPC")
    plot[1].SetPalette(kViridis)
    plot[2].SetPalette(kCividis)
    plot[1]['Z'].SetTitle("tracks")
    plot[2]['Z'].SetTitle("#LT#it{N}_{cls}^{TPC}#GT")
    plot[0]['X'].SetTitle("#eta").SetNumDivisions(505)
    plot[0]['Y'].SetTitle("#varphi (rad)")
    pm.AddPlot(plot)

    # where photons convert into e+e- pairs: the map of conversion vertices is an x-ray image of the material (beam pipe, the layers
    # of the inner tracker, its support and the inner wall of the TPC); log z, since the layers are 100 times denser than the gas
    plot = Plot("photonConversions", "detector/tracking", "2d_logz")
    plot[1].AddData("conversions/vertexXY", "detector").SetDrawOption(colz)
    plot[1].AddText(0.06, 0.96, [EXPERIMENT, "simulation, " + COLLISIONS])
    plot[1].SetPalette(kRainBow)
    plot[1]['X'].SetRange(-140.0, 140.0).SetNumDivisions(505)  # room for the text in the corner above the disc
    plot[1]['Y'].SetRange(-140.0, 140.0)
    plot[1]['Z'].SetRange(1.0, 1e5)
    pm.AddPlot(plot)

    # the two topologies of a V0 decay (e.g. K0S -> pi+ pi-) in the magnetic field: the daughters bend towards each other and cross
    # again (cowboy) or bend away from each other (sailor); the same opening angle, only the charges swapped
    plot = Plot("v0Topologies", "detector/tracking", "1d_2x1")
    for pad, topology in enumerate(["cowboy", "sailor"], 1):
        plot[pad].AddData(f"v0/{topology}_pos", "detector", "positive daughter").SetDrawOption(line).SetLine(kSolid, 4.0, "#d6403a")
        plot[pad].AddData(f"v0/{topology}_neg", "detector", "negative daughter").SetDrawOption(line).SetLine(kSolid, 4.0, "#3a78c2")
        plot[pad].AddLine((0.0, 0.0), (24.0, 12.0)).SetLine(kDashed, 3.0, kGray + 2)  # the flight path of the V0
        plot[pad].AddPoints([0.0], [0.0], "primary vertex").SetColor(kBlack).SetMarkerStyle(kFullCircle).SetMarkerSize(1.8)
        plot[pad].AddPoints([24.0], [12.0], "decay vertex").SetColor(kBlack).SetMarkerStyle(kOpenCircle).SetMarkerSize(2.2)
        plot[pad].AddText(0.13, 0.95, topology)
    plot[1].AddText(0.47, 0.12, "#it{B} out of the page")
    plot[1].AddLegend(0.05, 0.85)
    plot[0]['X'].SetRange(-10.0, 130.0).SetNumDivisions(505).SetTitle("#it{x} (cm)")
    plot[0]['Y'].SetRange(-45.0, 120.0).SetTitle("#it{y} (cm)")
    pm.AddPlot(plot)

    # ---- particle identification ----------------------------------------------------------------
    plot = Plot("tpcdEdx", "detector/pid", "2d_logz")
    plot[1].AddData("hTPCdEdxVsP", "PIDQA")
    plot[1]['X'].SetLog()
    pm.AddPlot(plot)

    plot = Plot("tofBeta", "detector/pid", "2d_logz")
    plot[1].AddData("hTOFBetaVsP", "PIDQA")
    plot[1]['X'].SetLog()
    pm.AddPlot(plot)

    # pion efficiencies from tracking to identification; above them the momentum ranges in which each detector separates pions from kaons,
    # as bars (regions between two corners, in axis units) labelled inside --------------------------------------------------------------
    plot = Plot("pidEfficiency", "detector/pid", "1d")
    for x1, x2, y, color, name in [(0.1, 0.75, 1.24, "#f0a29a", "inner TOF"), (0.3, 2.6, 1.155, "#d9574e", "outer TOF"), (2.0, 11.0, 1.07, "#a8241d", "RICH")]:
        plot[1].AddRegion((x1, y - 0.035), (x2, y + 0.035)).SetFill(1001, color)
        plot[1].AddText(math.sqrt(x1 * x2), y, name).SetUserCoordinates().SetTextAlign(22).SetText(42, 0.03, kWhite)
    for name, color, marker, size, label in [("tracked", "#262626", kFullCircle, 1.3, "reconstructed"), ("matched", "#3a78c2", kFullSquare, 1.2, "matched to TOF"), ("identified", "#d9574e", kFullDiamond, 1.9, "identified (#pi/K, 3#it{#sigma})")]:
        plot[1].AddData(f"pid/{name}", "detector", label).SetColor(color).SetMarker(marker, size, color)
    plot[1].AddHorizontalLine(1.0).SetLine(kDashed, 2.0, kGray + 1).SetBehindData()
    plot[1].AddLegend(0.33, 0.49)
    plot[1].AddText(0.33, 0.29, [EXPERIMENT, "simulation", "#pi^{#pm}, |#it{#eta}| < 0.8"])
    plot[1]['X'].SetLog().SetRange(0.04, 25.0).SetNoExponent().SetTitle("#it{p}_{T} (GeV/#it{c})")
    plot[1]['Y'].SetRange(0.0, 1.36).SetTitle("efficiency")
    pm.AddPlot(plot)

    # ---- calorimetry ----------------------------------------------------------------------------
    # measured points from a table and a user-defined function
    plot = Plot("energyResolution", "detector/calorimeter", "1d")
    plot[1].AddData("testbeam", "testbeam", "test beam").Scatter("energy", "resolution", "0.", "resolution_err")
    plot[1].AddFunction("sqrt(pow(0.10/sqrt(x), 2) + pow(0.01, 2) + pow(0.05/x, 2))", "design: 10%/#sqrt{#it{E}} #oplus 1% #oplus 5%/#it{E}").SetLine(kSolid, 3.0, "#d6403a")
    # a few numbers typed in directly, e.g. from a logbook
    plot[1].AddPoints([1.0, 5.0, 20.0], [0.135, 0.062, 0.035], "prototype 2022").SetColor("#3a78c2").SetMarkerStyle(kOpenSquare).SetMarkerSize(1.6)
    plot[1].AddLegend()
    plot[1]['X'].SetLog().SetTitle("#it{E} (GeV)")
    plot[1]['Y'].SetTitle("#sigma_{#it{E}} / #it{E}").SetRange(0.0, 0.2)
    pm.AddPlot(plot)

    plot = Plot("diphotonMass", "detector/calorimeter", "1d")
    # ScaleX(1000.0) converts the x axis from GeV to MeV; Smooth() reduces fluctuations of the simulation
    plot[1].AddData("hInvMassGG", "CaloQA", "data").ScaleX(1000.0)
    plot[1].AddData("hInvMassGG", "CaloQA_MC", "simulation (smoothed)").ScaleX(1000.0).Smooth(2).SetDrawOption(hist).SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddLegend(0.43, 0.93)
    plot[1].AddText(0.17, 0.96, "#pi^{0}")  # text at a fixed position (fractions of the frame)
    plot[1].AddText(0.665, 0.21, "#eta")
    plot[1]['X'].SetRange(0.0, 800.0).SetTitle("#it{m}_{#gamma#gamma} (MeV/#it{c}^{2})")
    plot[1]['Y'].SetRange(0.0, 16e3)
    pm.AddPlot(plot)

    # the pi0 peak in six bins of pair pT, each panel with its own axes (_gap); ProjectX(from, to, True) takes the mass of the
    # pairs with pT in [from, to] (axis units); the background from mixed events is scaled to the same-event pairs in the
    # normalisation region: Normalize(False, 190, 240) normalises both to their integral there (shown as a line)
    plot = Plot("pi0PeakVsPt", "detector/calorimeter", "1d_3x2_gap")
    for i, (low, high) in enumerate([(1.0, 1.5), (1.5, 2.0), (2.0, 3.0), (3.0, 4.0), (4.0, 6.0), (6.0, 10.0)]):
        plot[i + 1].AddData("hInvMassGGVsPtMixed", "CaloQA", "mixed event").ProjectX(low, high, True).ScaleX(1000.0).Normalize(False, 190.0, 240.0).SetDrawOption(hist).SetFill(1001, "#b9d3ee").SetLineColor("#b9d3ee")
        plot[i + 1].AddData("hInvMassGGVsPt", "CaloQA", "same event").ProjectX(low, high, True).ScaleX(1000.0).Normalize(False, 190.0, 240.0).SetColor(kBlack).SetMarkerStyle(kFullCircle).SetMarkerSize(1.0).SetDefinesFrame()
        plot[i + 1].AddPoints([190.0, 240.0], [0.05, 0.05], "norm. region").SetDrawOption(line).SetLine(kSolid, 5.0, "#d6403a")  # 20 bins: 1/20 each
        plot[i + 1].AddText(0.56, 0.93, f"{low:g} < #it{{p}}_{{T}} < {high:g} GeV/#it{{c}}")
    plot[1].AddLegend(0.56, 0.8)  # upper left corner, as fractions of the frame like the texts
    plot[0]['X'].SetRange(55.0, 240.0).SetNumDivisions(505).SetTitle("#it{m}_{#gamma#gamma} (MeV/#it{c}^{2})")
    plot[0]['Y'].SetTitle("pairs (norm. region = 1)").SetMinRange(0.0)
    pm.AddPlot(plot)

    # the status of each calorimeter cell from the calibration: a map of categories in discrete colours, explained by a legend of its own
    # (rows without data: AddEntry with a fill)
    plot = Plot("cellStatus", "detector/calorimeter", "1d")  # no colour scale: the colours are the categories
    status = [("good cells", "#fff3b0"), ("dead cells", kGray + 1), ("bad cells", "#d6403a")]
    plot[1].SetPalette([(color, i / 2.0) for i, (label, color) in enumerate(status)], None, 3)  # one colour per status (1, 2, 3)
    plot[1].AddData("calo/cellStatus", "detector").SetDrawOption(col).SetContours(3)
    plot[1]['Z'].SetRange(0.5, 3.5)
    legend = plot[1].AddLegend(0.31, 0.95).SetFill(1001, kWhite)  # one white box: the description above the categories
    for description in [EXPERIMENT, COLLISIONS]:
        legend.AddEntry(description).SetSymbolElements("")
    for label, color in status:
        legend.AddEntry(label).SetSymbolElements("F").SetFill(1001, color)
    pm.AddPlot(plot)

    # ---- trigger and pile-up --------------------------------------------------------------------
    # turn-on curve; Result() switches to settings acting on the ratio itself (here: in %)
    plot = Plot("turnOn", "detector/trigger", "1d")
    plot[1].AddRatio(["hLeadingPtTriggered", "TriggerQA"], ["hLeadingPtAll"], "data").SetCorrelated().Result().Scale(100.0)
    # SetRangeX limits the range in which a data item is drawn
    plot[1].AddFunction("98*0.5*(1+TMath::Erf((x-8)/(sqrt(2)*1.5)))", "erf, #it{p}_{T}^{thr} = 8 GeV/#it{c}").SetRangeX(0.0, 20.0).SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddLegend(0.5, 0.26)
    plot[1]['Y'].SetTitle("trigger efficiency (%)").SetRange(0.0, 110.0)
    pm.AddPlot(plot)

    # TEfficiency objects keep passed and total counts; drawn, their errors are binomial intervals (Clopper-Pearson) -------
    plot = Plot("muonEfficiency", "detector/trigger", "1d")
    plot[1].AddData("eta_2023", "trigger", "2023").SetMarkerStyle(kOpenCircle).SetMarkerSize(1.2).SetColor("#d6403a")
    plot[1].AddData("eta_2024", "trigger", "2024 (repaired)").SetMarkerStyle(kFullCircle).SetColor(kBlack)
    plot[1].AddText(0.04, 0.28, ["muon trigger", "#it{p}_{T} > 25 GeV/#it{c}"])
    plot[1].AddLegend(0.58, 0.28)
    plot[1]['Y'].SetRange(0.0, 1.1)
    pm.AddPlot(plot)

    # a 2d TEfficiency is drawn as a map of the efficiency: holes where the detector stands on its feet ------------------
    plot = Plot("muonEfficiencyMap", "detector/trigger", "2d")
    plot[1].AddData("etaPhi_2023", "trigger").SetDrawOption(colz)
    plot[1].SetPalette(kCividis)
    plot[1]['Z'].SetRange(0.0, 1.0)
    pm.AddPlot(plot)

    # shapes compared at their maxima
    plot = Plot("pileUp", "detector/events", "1d")
    plot[1].AddData("hNPV", "EventQA", "data").NormalizeToMaximum()
    plot[1].AddData("hNPV", "EventQA_MC", "simulation").NormalizeToMaximum().SetDrawOption(hist).SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddLegend(0.05, 0.94)
    plot[1]['Y'].SetTitle("normalised to maximum").SetRoomAboveMax(0.25)  # a quarter of the frame free above the data for the legend
    pm.AddPlot(plot)

    # ---- run-by-run quality assurance -----------------------------------------------------------
    # wide custom base plot; a line with a legend row is data (points drawn as a line), one without would be a shape (AddHorizontalLine)
    plot = Plot("meanMultiplicityVsRun", "detector/qa", "1d_wide")
    plot[1].AddData("runQA", "runQA", "run average").Scatter("run", "meanNch", "0.", "meanNch_err")
    plot[1].AddPoints([544000.0, 544400.0], [9.6, 9.6], "reference").SetDrawOption(line).SetLine(kDashed, 3.0, "#d6403a")
    plot[1].AddLegend(0.71, 0.94)
    plot[1]['X'].SetTitle("run number").SetRange(544000.0, 544400.0).SetNumDivisions(504).SetTickOrientation("+")
    plot[1]['Y'].SetTitle("#LT#it{N}_{ch}#GT").SetRange(8.7, 10.2)
    pm.AddPlot(plot)

    # ---- more from the track tree ---------------------------------------------------------------
    # 2d histogram from a tree; Entries() uses only part of the tree (quick checks)
    plot = Plot("dcaVsPt", "detector/tracking", "2d_logz")
    plot[1].AddData("tracks", "tracks").Project2D(("pt", 50, [0.0, 5.0]), ("dcaXY", 100, [-0.2, 0.2])).Entries(20000)
    plot[1]['X'].SetTitle("#it{p}_{T} (GeV/#it{c})")
    plot[1]['Y'].SetTitle("DCA_{#it{xy}} (cm)").SetTitleOffset(1.1)
    pm.AddPlot(plot)

    # Profile2D(x, y, z): mean of z in bins of x and y
    plot = Plot("meanPtEtaPhi", "detector/tracking", "2d")
    plot[1].AddData("tracks", "tracks").Profile2D(("eta", 18, [-0.9, 0.9]), ("phi", 36, [0.0, 6.2832]), "pt")
    plot[1]['X'].SetTitle("#eta")
    plot[1]['Y'].SetTitle("#varphi (rad)")
    plot[1]['Z'].SetTitle("#LT#it{p}_{T}#GT (GeV/#it{c})").SetRange(0.4, 0.9)
    pm.AddPlot(plot)

    # the second argument of Project1D is a weight: here the summed pT per eta bin
    plot = Plot("ptFlowVsEta", "detector/tracking", "1d")
    plot[1].AddData("tracks", "tracks").Project1D(("eta", 18, [-0.9, 0.9]), "pt")
    plot[1]['X'].SetTitle("#eta")
    plot[1]['Y'].SetTitle("#Sigma #it{p}_{T} (GeV/#it{c})").SetRange(1200.0, 1500.0)
    pm.AddPlot(plot)

    # hit density on four barrel layers of a tracker (radii invented), from the tracks crossing them (z = r sinh(eta)), in hits per
    # cm^2: the weight is one over the area of a bin; one colour scale for all layers shows how the density falls with the radius,
    # a scale per layer would make them look alike; one module of the third layer is off -------------------------------------
    plot = Plot("hitDensity", "detector/tracking", "2d_2x2")  # pads 1, 2, 4, 5; pad 3 is the common scale
    for pad, radius in zip([1, 2, 4, 5], [30.0, 45.0, 60.0, 80.0]):
        data = plot[pad].AddData("tracks", "tracks").Define("z", f"{radius:g} * sinh(eta)").Define("w", f"1.0 / ({radius:g} * 0.08727 * 2.5)")
        if radius == 60.0:
            data.Filter("phi < 2.1 || phi > 2.6")
        data.Project2D(("z", 64, [-80.0, 80.0]), ("phi", 72, [0.0, 6.2832]), "w")
        plot[pad].AddText(top_left, f"#it{{r}} = {radius:g} cm").SetTextColor(kWhite)
    plot[0].SetPalette(kViridis)
    plot[0].SetFrameFill(1001, kBlack)
    plot[0]['X'].SetTitle("#it{z} (cm)").SetNumDivisions(505)
    plot[0]['Y'].SetTitle("#varphi (rad)")
    plot[0]['Z'].SetTitle("hits per cm^{2}")
    pm.AddPlot(plot)

    # ---- systematic uncertainties ---------------------------------------------------------------
    # several columns of one table; line styles cycle through the pad's default styles
    plot = Plot("systematicsBreakdown", "detector/systematics", "1d")
    plot[1].SetDefaultLineStyles([kDashed, kDotted, kDashDotted, 9])  # 9: long dashes
    for source in ["tracking", "pid", "material", "normalisation"]:
        plot[1].AddData("systematics", "systematics", source).Scatter("pt", source).SetDrawOption(line)
    plot[1].AddData("systematics", "systematics", "total").Scatter("pt", "total").SetDrawOption(line).SetLine(kSolid, 4.0, kBlack)
    plot[1].AddLegend(0.12, 0.93).SetNumColumns(2)
    plot[1]['X'].SetLog().SetTitle("#it{p}_{T} (GeV/#it{c})")
    plot[1]['Y'].SetTitle("relative uncertainty (%)").SetRange(0.0, 6.5)
    pm.AddPlot(plot)

    # the same, one source per panel against the total: all four panels share one y range (the rows of a grid only share theirs),
    # so the dominant source stands out instead of every panel being zoomed to its own range ---------------------------------
    plot = Plot("systematicsPerSource", "detector/systematics", "1d_2x2")
    plot.ShareAxis('Y', [1, 2, 3, 4])
    for pad, source in enumerate(["tracking", "pid", "material", "normalisation"], 1):
        plot[pad].AddData("systematics", "systematics", "this source").Scatter("pt", source).SetDrawOption(line).SetLine(kSolid, 4.0, "#2f4fb0")
        plot[pad].AddData("systematics", "systematics", "total").Scatter("pt", "total").SetDrawOption(line).SetLine(kDashed, 3.0, kGray + 2)
        plot[pad].AddText(top_left, source)
    plot[2].AddLegend(top_right)
    plot[0]['X'].SetLog().SetTitle("#it{p}_{T} (GeV/#it{c})")
    plot[0]['Y'].SetTitle("relative uncertainty (%)").SetRoomAboveMax(0.3)
    pm.AddPlot(plot)

    # ---- operation ------------------------------------------------------------------------------
    # time axis: unix time stamps shown as dates
    plot = Plot("integratedLuminosity", "detector/operation", "1d")
    plot[1].AddData("luminosity", "luminosity").Scatter("time", "lumi").SetDrawOption(points_line)
    plot[1].AddText(0.06, 0.93, [EXPERIMENT, COLLISIONS, "2023"])
    plot[1].AddImage(0.07, 0.68, "${SCIROOPLOT_DATA_DIR}/ExampleData/logo.png").SetWidth(0.3)  # an image (e.g. a logo): upper left corner and width
    plot[1]['X'].SetTimeFormat("%b%F1970-01-01 00:00:00").SetNumDivisions(508).SetTitle("")
    plot[1]['Y'].SetTitle("delivered luminosity (fb^{-1})")
    pm.AddPlot(plot)


def DefineCollisionPlots(pm: PlotManager):
    """Collider physics: the dimuon spectrum and jets."""
    # DivideBinWidth() turns counts in logarithmic bins into a density ---------------------------
    plot = Plot("massSpectrum", "collisions/dimuon", "1d")
    plot[1].AddData("mMuMu", "dimuon").DivideBinWidth().SetDrawOption(hist).SetLine(kSolid, 3.0, "#3a78c2")
    plot[1].AddText(0.1, 0.78, "#omega #phi")
    plot[1].AddText(0.28, 0.94, "J/#psi")
    plot[1].AddText(0.41, 0.87, "#psi'")
    plot[1].AddText(0.57, 0.75, "#Upsilon(1S,2S,3S)")
    plot[1].AddText(0.9, 0.63, "Z")
    plot[1]['X'].SetLog()
    plot[1]['Y'].SetLog().SetTitle("d#it{N}/d#it{m}_{#mu#mu} (GeV^{-1})")
    pm.AddPlot(plot)

    # spectra from a directory data source; a theory curve with a wider range defines the frame -----
    plot = Plot("spectra", "collisions/jets", "1d")
    # ApplyLayout applies only the properties set in the layout; SetLayout would replace all of them
    jetStyle = Data().SetMarkerStyle(kFullSquare).SetMarkerSize(1.2)
    for tag, label in [("R02", "#it{R} = 0.2"), ("R04", "#it{R} = 0.4"), ("R06", "#it{R} = 0.6")]:
        plot[1].AddData(f"hJetPt_{tag}", "jets", label).ApplyLayout(jetStyle).RebinX(2)
    plot[1].AddData("fNLO_R04", "jets", "NLO, #it{R} = 0.4").SetDefinesFrame().SetLine(kDashed, 3.0, kGray + 2)
    plot[1].AddLegend(0.08, 0.38, "anti-#it{k}_{T} jets, |#eta| < 0.5")  # legend with a title
    # the theory curve defining the frame has no axis titles
    plot[1]['X'].SetLog().SetTitle("#it{p}_{T}^{jet} (GeV/#it{c})")
    plot[1]['Y'].SetLog().SetTitle("d#it{N}/d#it{p}_{T} (GeV/#it{c})^{-1}")
    pm.AddPlot(plot)

    # a 1d profile drawn on top of the 2d histogram it was made from ------------------------------
    plot = Plot("energyResponse", "collisions/jets", "2d_logz")
    plot[1].AddData("hJESResponse", "jets")
    plot[1].AddData("hJESResponse", "jets", "mean response").ProfileX().SetMarker(kFullCircle, 1.0, kBlack).SetLineColor(kBlack)
    plot[1].AddLegend(0.53, 0.13)
    plot[1]['X'].SetLog().SetMoreLogLabels()  # one power of ten in the range: the labels in between say where it lies
    pm.AddPlot(plot)

    # Armenteros-Podolanski plot of V0 candidates from a tree: each two-body decay is an arc, texts in axis units -------
    plot = Plot("armenteros", "collisions/decays", "2d_logz")
    plot[1].AddData("v0s", "decays").Project2D(("alpha", 200, [-1.0, 1.0]), ("qT", 125, [0.0, 0.25]))
    plot[1].AddText(-0.1, 0.235, "K^{0}_{S}").SetUserCoordinates()
    plot[1].AddText(0.64, 0.05, "#Lambda").SetUserCoordinates()
    plot[1].AddText(-0.78, 0.05, "#bar{#Lambda}").SetUserCoordinates()
    plot[1].AddText(0.84, 0.025, "#gamma").SetUserCoordinates()
    plot[1]['X'].SetTitle("#it{#alpha} = (#it{p}_{L}^{+} #minus #it{p}_{L}^{#minus}) / (#it{p}_{L}^{+} + #it{p}_{L}^{#minus})")
    plot[1]['Y'].SetTitle("#it{q}_{T} (GeV/#it{c})")
    plot[1]['Z'].SetTitle("candidates")
    pm.AddPlot(plot)

    # Dalitz plot of D0 -> K0S pi+ pi-: the K*(892) and rho(770) resonances are bands ----------------------------------
    plot = Plot("dalitz", "collisions/decays", "2d")
    plot[1].AddData("d0ToK0sPiPi", "decays").Project2D(("m2KsPip", 70, [0.3, 3.1]), ("m2KsPim", 70, [0.3, 3.1]))
    plot[1].AddText(top_right, "D^{0} #rightarrow K^{0}_{S}#pi^{+}#pi^{#minus}")
    plot[1]['X'].SetTitle("#it{m}^{2}(K^{0}_{S}#pi^{+}) (GeV^{2}/#it{c}^{4})")
    plot[1]['Y'].SetTitle("#it{m}^{2}(K^{0}_{S}#pi^{#minus}) (GeV^{2}/#it{c}^{4})")
    plot[1]['Z'].SetTitle("candidates")
    pm.AddPlot(plot)


def DefineQCDPlots(pm: PlotManager):
    """Final results of a pp analysis as in a publication: systematic uncertainties as boxes, theory as bands and curves."""

    # a measurement: the systematic uncertainties as boxes (raw ROOT option "5": filled pale, outlined in the full colour), the points with
    # their statistical errors on top; one legend row shows both
    def addResult(pad, name, color, marker, label=None, size=1.4):
        syst = pad.AddData(f"{name}_syst", "qcd", label).SetDrawOption("5").SetFill(1001, color, 0.3).SetLine(kSolid, 2.0, color)
        syst.GetLegendEntry().SetSymbolElements("FPE").SetMarker(marker, size, color)
        pad.AddData(f"{name}_stat", "qcd").SetColor(color).SetMarker(marker, size, color)

    # the same for a ratio of two measurements (statistical and systematic uncertainties each propagated) or to a function
    def addResultRatio(pad, numer, denom, color, marker, denomIsFunction=False):
        pad.AddRatio([f"{numer}_syst", "qcd"], [denom if denomIsFunction else f"{denom}_syst"]).SetDrawOption("5").SetFill(1001, color, 0.3).SetLine(kSolid, 2.0, color)
        pad.AddRatio([f"{numer}_stat", "qcd"], [denom if denomIsFunction else f"{denom}_stat"]).SetColor(color).SetMarkerStyle(marker)

    # correlation functions of deuterons and protons with protons: left the two particle pairs, right three momentum classes of the
    # deuterons; below each the ratio to the black reference ----------------------------------------------------------------------
    plot = Plot("deltaPhi", "qcd/correlations", "1d_2x1_ratio")
    green, blue, red = "#4c9a2a", "#3a78c2", "#e0453a"
    addResult(plot[1], "pp", green, kFullSquare, "#bar{p}p + pp")
    addResult(plot[1], "dp", kBlack, kFullCircle, "#bar{d}p + dp")
    plot[1].AddLegend(0.05, 0.83, "0.6 < #it{p}_{T}/#it{A} < 1.0 GeV/#it{c}")
    plot[1].AddText(0.05, 0.94, EXPERIMENT + ", " + COLLISIONS)
    addResult(plot[2], "dp_lowPt", blue, kFullCross, "0.6 < #it{p}_{T} < 1.0 GeV/#it{c}")
    addResult(plot[2], "dp", kBlack, kFullCircle, "0.6 < #it{p}_{T}/#it{A} < 1.0 GeV/#it{c}")  # the reference: as in the left panel
    addResult(plot[2], "dp_highPt", red, kFullSquare, "1.2 < #it{p}_{T} < 2.0 GeV/#it{c}")
    plot[2].AddLegend(0.08, 0.95, "#bar{d}p + dp")
    addResultRatio(plot[3], "pp", "dp", green, kFullSquare)
    addResultRatio(plot[4], "dp_lowPt", "dp", blue, kFullCross)
    addResultRatio(plot[4], "dp_highPt", "dp", red, kFullSquare)
    plot[0]['X'].SetRange(-0.5 * math.pi, 1.5 * math.pi).SetTitle("#Delta#it{#varphi} (rad)")
    plot[1]['Y'].SetRange(0.6, 1.9).SetTitle("#it{C}(#Delta#it{#varphi})")  # room for the legends above the peaks
    plot[0]['Y'].SetRange(0.8, 1.2)  # the panels of the lower row share their y axis and title
    plot[3]['Y'].SetTitle("ratio to #bar{d}p+dp")
    pm.AddPlot(plot)

    # the pi0 cross section against NLO calculations and event generators, each divided by the fit to the data in a panel of its own -------
    # (a layout of three rows; their reference lines and axis conventions are set once in the base plot)
    twoRatios = Plot("1d_ratio_ratio", PanelLayout([[Panel()], [Panel(1.0, 0.4)], [Panel(1.0, 0.4)]]))
    for pad in [2, 3]:
        twoRatios[pad].SetRefFunc("1").SetLine(kDashed, 2.0, kGray + 2)
        twoRatios[pad]['Y'].SetNumDivisions(305).SetTitleCenter()
    pm.AddBasePlot(twoRatios)
    plot = Plot("pi0CrossSection", "qcd/neutralMesons", "1d_ratio_ratio")
    nlo = [("nlo_A", "#2fb5c8", kDashed, "PDF A + FF A"), ("nlo_B", "#5bb450", kDashDotted, "PDF A + FF B"), ("nlo_C", "#6b7bd6", kSolid, "PDF B + FF B")]
    generators = [("generator_A", "#a3201d", kSolid, "generator A"), ("generator_B", "#e377c2", kDashed, "generator B"), ("generator_C", "#f28e2b", kDotted, "generator C")]
    for name, color, style, label in nlo:
        # the band, and its central value as a line; the legend row (in the second legend) shows both
        plot[1].AddData(name, "qcd", f"NLO, {label}").SetDrawOption(band).SetFill(1001, color, 0.35).SetLine(style, 3.0, color).SetLegend(2).GetLegendEntry().SetSymbolElements("LF")
        plot[1].AddData(name, "qcd").SetDrawOption(line).SetLine(style, 3.0, color)
        plot[2].AddRatio([name, "qcd"], ["pi0_fit"]).SetDrawOption(band).SetFill(1001, color, 0.35)
        plot[2].AddRatio([name, "qcd"], ["pi0_fit"]).SetDrawOption(line).SetLine(style, 3.0, color)
    for name, color, style, label in generators:
        plot[1].AddData(name, "qcd", label).SetDrawOption(curve).SetLine(style, 4.0, color).SetLegend(2)
        plot[3].AddRatio([name, "qcd"], ["pi0_fit"]).SetDrawOption(curve).SetLine(style, 4.0, color)
    # the fit behind the data, its legend row after theirs (data 11: the systematic boxes carrying the label)
    plot[1].AddData("pi0_fit", "qcd", "Tsallis fit").SetLine(kSolid, 2.0, kGray + 1).GetLegendEntry().AfterData(11)
    addResult(plot[1], "pi0", kBlack, kFullCircle, "data")
    for pad in [2, 3]:
        addResultRatio(plot[pad], "pi0", "pi0_fit", kBlack, kFullCircle, True)
    # the data in the free upper right, the calculations in the free lower left corner
    plot[1].AddText(0.11, 0.94, EXPERIMENT + ", " + COLLISIONS)
    plot[1].AddLegend(0.56, 0.86, "#pi^{0}, |#it{y}| < 0.8")
    plot[1].AddLegend(0.06, 0.48)
    plot[0]['X'].SetLog().SetRange(0.3, 45.0).SetNoExponent().SetTitle("#it{p}_{T} (GeV/#it{c})")
    # a grid on both logarithmic axes of the spectrum (lines at the major ticks: every decade)
    plot[1]['X'].SetGrid()
    plot[1]['Y'].SetLog().SetGrid().SetRange(0.03, 3e12).SetTitle("#it{E} d^{3}#it{#sigma}/d#it{p}^{3} (pb GeV^{#minus2}#it{c}^{3})")
    plot[2]['Y'].SetRange(0.4, 2.1).SetNumDivisions(509).SetTitle("NLO / fit")
    plot[3]['Y'].SetRange(0.5, 1.5).SetTitle("MC / fit")
    pm.AddPlot(plot)

    # eta/pi0 in jets against the momentum fraction z, in four classes of jet pT, side by side in each bin; an event generator as lines of the same
    # colours; the legend in two columns under a title --------------------------------------------------------------------------------
    plot = Plot("etaToPi0InJets", "qcd/neutralMesons", "1d")
    jetBins = [("10", "10#minus20", "#cf3d96", kFullCircle, 1.6), ("20", "20#minus40", "#8752d4", kFullSquare, 1.5), ("40", "40#minus60", "#2f74d0", kFullTriangleUp, 1.8), ("60", "60#minus80", "#6fae1c", kFullDiamond, 2.3)]
    for tag, label, color, marker, size in jetBins:
        plot[1].AddData(f"generator_jetPt{tag}", "qcd").SetDrawOption(line).SetLine(kSolid, 3.0, color, 0.6)
    for tag, label, color, marker, size in jetBins:
        addResult(plot[1], f"etaToPi0_jetPt{tag}", color, marker, label, size)
    legend = plot[1].AddLegend(0.06, 0.85, "#it{p}_{T}^{jet} (GeV/#it{c}), anti-#it{k}_{T}, #it{R} = 0.4").SetNumColumns(2)
    legend.AddEntry("generator A").SetSymbolElements("L").SetLine(kSolid, 3.0, kGray + 2)
    plot[1].AddText(0.06, 0.96, EXPERIMENT + ", " + COLLISIONS)
    plot[1]['X'].SetRange(0.05, 1.0).SetTitle("#it{z} = #it{p}_{T}^{meson} / #it{p}_{T}^{jet}")
    plot[1]['Y'].SetRange(0.25, 1.05).SetTitle("#it{#eta} / #it{#pi}^{0}")
    pm.AddPlot(plot)

    # fragmentation functions at three orders: a grid of blocks, each a panel with the ratios to LO and to NLO below it (touching
    # panels share their axes, the blocks are set apart by a gap), the legend in the free cell -------------------------------------------
    main, ratio = Panel(1.0, 0.8), Panel(1.0, 0.32)
    pm.AddBasePlot(Plot("fragmentationGrid", PanelLayout([[main] * 3, [ratio] * 3, [ratio] * 3, [Gap()], [main, main, Empty().Span(1, 3)], [ratio] * 2, [ratio] * 2])))
    # pads: 1-3 the upper panels, 4-6 and 7-9 their ratios, 10 and 11 the lower panels, 12 the free cell, 13-14 and 15-16 their ratios
    plot = Plot("fragmentationFunctions", "qcd/fragmentation", "fragmentationGrid")
    orders = [("LO", "#2c6fbb", 3354, 1.0), ("NLO", "#2e9e4f", 3345, 1.0), ("NNLO", "#d1352b", 1001, 0.35)]  # hatched, hatched, filled
    partons = [("g", "g"), ("u", "u + #bar{u}"), ("d", "d + #bar{d}"), ("s", "s + #bar{s}"), ("c", "c + #bar{c}")]
    for (parton, label), (mainPad, toLO, toNLO) in zip(partons, [(1, 4, 7), (2, 5, 8), (3, 6, 9), (10, 13, 15), (11, 14, 16)]):
        for order, color, fill, alpha in orders:
            name = f"{parton}_{order}"
            plot[mainPad].AddData(name, "qcd", order).SetDrawOption(band).SetFill(fill, color, alpha).SetLine(kSolid, 3.0, color).GetLegendEntry().SetSymbolElements("LF")
            plot[mainPad].AddData(name, "qcd").SetDrawOption(line).SetLine(kSolid, 3.0, color)
            for pad, denom in [(toLO, "_LO_central"), (toNLO, "_NLO_central")]:
                plot[pad].AddRatio([name, "qcd"], [parton + denom]).SetDrawOption(band).SetFill(fill, color, alpha)
                plot[pad].AddRatio([name, "qcd"], [parton + denom]).SetDrawOption(line).SetLine(kSolid, 3.0, color)
        plot[mainPad].AddText(0.91, 0.88, label + " #rightarrow h^{#pm}").SetTextAlign(32)
        plot[mainPad]['Y'].SetLog().SetRange(1e-4, 2.0).SetTitle("#it{z} #it{D}(#it{z})")  # down to the last points of the gluon
        plot[toLO]['Y'].SetRange(0.65, 1.35).SetNumDivisions(305).SetTitle("/ LO").SetTitleCenter()
        plot[toNLO]['Y'].SetRange(0.75, 1.3).SetNumDivisions(305).SetTitle("/ NLO").SetTitleCenter()
        for pad in [mainPad, toLO, toNLO]:
            plot[pad]['X'].SetGrid()  # a grid in x only, through the panel and its ratios
        plot[toLO].SetRefFunc("1").SetLine(kDashed, 2.0, kGray + 2)
        plot[toNLO].SetRefFunc("1").SetLine(kDashed, 2.0, kGray + 2)
    plot[12].AddText(0.15, 0.75, ["fragmentation into", "charged hadrons", "#it{Q} = 10 GeV"])
    legend = plot[12].AddLegend(0.15, 0.62)
    for dataID in [1, 3, 5]:  # the bands of the first panel
        legend.AddDataEntry(1, dataID)
    plot[0]['X'].SetLog().SetRange(0.01, 1.0).SetTitle("#it{z}")
    pm.AddPlot(plot)


def DefineHeavyIonPlots(pm: PlotManager):
    """Heavy-ion collisions: centrality, nuclear modification factor, flow."""
    centralities = ["0-10", "10-30", "30-50"]
    ncoll = {"0-10": 1500.0, "10-30": 750.0, "30-50": 260.0}
    centColors = {"0-10": "#e0453a", "10-30": "#f28e2b", "30-50": "#3a78c2"}  # one colour per centrality class in all plots

    # vertical lines marking the centrality classes (shapes: over the height of the frame, not data) ---
    plot = Plot("centrality", "heavyion", "1d")
    plot[1].AddData("hV0M", "heavyion").SetMarkerSize(1.0)  # 232 bins: small markers keep them apart
    for boundary in [2700.0, 6800.0, 14000.0]:
        plot[1].AddVerticalLine(boundary).SetLine(kDashed, 3.0, "#d6403a")
    plot[1].AddText(0.68, 0.43, "0-10%")
    plot[1].AddText(0.35, 0.56, "10-30%")
    plot[1].AddText(0.13, 0.68, "30-50%")
    plot[1]['Y'].SetLog()
    pm.AddPlot(plot)

    # the in-memory graphs defined with the data sources: N_coll grows faster than N_part towards central collisions, so hard
    # processes (scaling with N_coll) gain on soft ones (scaling with N_part); two of the classes of the R_AA plots below shaded
    plot = Plot("ncoll", "heavyion", "1d")
    for low, high in [(0.0, 10.0), (30.0, 50.0)]:  # every other class, so that the three can be told apart
        plot[1].AddRegionX(low, high).SetFill(1001, kGray, 0.5).SetBehindData()
    plot[1].AddData("ncoll", "glauber", "#LT#it{N}_{coll}#GT").SetDrawOption(points_xerr).SetMarker(kFullCircle, 1.4, "#d6403a").SetLineColor("#d6403a")
    plot[1].AddData("npart", "glauber", "#LT#it{N}_{part}#GT").SetDrawOption(points_xerr).SetMarker(kFullSquare, 1.3, "#3a78c2").SetLineColor("#3a78c2")
    plot[1].AddText(0.42, 0.95, ["Pb-Pb, #sqrt{#it{s}_{NN}} = 5.02 TeV", "Glauber model", "shaded: 0-10, 30-50%"])
    plot[1].AddLegend(0.66, 0.7)
    plot[1]['X'].SetRange(0.0, 90.0).SetTitle("centrality (%)")
    plot[1]['Y'].SetLog().SetRange(2.0, 8000.0).SetTitle("nucleons or collisions")
    pm.AddPlot(plot)

    # R_AA in three panels: Numer().Scale() divides the Pb-Pb yield by <N_coll> -------------------
    plot = Plot("nuclearModification", "heavyion", "1d_3x1")
    for i, cent in enumerate(centralities):
        panel = plot[i + 1]
        label = "Pb-Pb / pp" if i == 0 else None  # one legend entry is enough
        panel.AddRatio([f"cent_{cent}/ptSpec", "heavyion"], ["ptSpec", "data"], label).Numer().Scale(1.0 / ncoll[cent]).Result().SetRangeX(0.15, 6.0).SetColor(centColors[cent])
        panel.SetRefFunc("1").SetLine(kDashed, 3.0, kGray + 1)
        panel.AddText(0.72, 0.95, f"{cent}%")
    # the published values in the first panel: systematic uncertainties as boxes, statistical as bars,
    # both from the same table; they get their own (second) legend
    plot[1].AddData("raa_published", "heavyion", "published, syst.").Scatter("pt", "raa", "pt_err", "pt_err", "syst_low", "syst_high").SetDrawOption(boxes).SetColor("#f28e2b").SetFill(1001, "#fbd5a5").SetLegend(2).SetLegendEntry(LegendEntry().SetSymbolElements("F"))
    plot[1].AddData("raa_published", "heavyion", "published, stat.").Scatter("pt", "raa", "0.", "stat").SetColor("#f28e2b").SetMarkerStyle(kOpenCircle).SetMarkerSize(1.2).SetLegend(2)
    plot[1].AddLegend(0.05, 0.19)
    plot[1].AddLegend(0.05, 0.95)  # above the line at unity
    # a legend row that belongs to no data: a note on the normalisation
    plot[3].AddLegend(0.11, 0.19).AddEntry("norm. unc. 5%").SetSymbolElements("F").SetFill(1001, kGray)
    plot[0]['X'].SetLog().SetRange(0.15, 10.0)
    plot[0]['Y'].SetRange(0.0, 1.4).SetTitle("#it{R}_{AA}").SetTitleCenter()
    pm.AddPlot(plot)

    # the same, one plot per centrality in the subgroup heavyion/raaPerCentrality
    for cent in centralities:
        single = Plot(f"raa_{cent}", "heavyion", "1d")
        single.AppendGroup("raaPerCentrality")
        single[1].AddRatio([f"cent_{cent}/ptSpec", "heavyion"], ["ptSpec", "data"]).Numer().Scale(1.0 / ncoll[cent]).Result().SetRangeX(0.15, 6.0).SetColor(centColors[cent])
        single[1].SetRefFunc("1").SetLine(kDashed, 3.0, kGray + 1)
        single[1].AddText(0.43, 0.93, f"Pb-Pb {cent}%")
        single[1]['X'].SetLog().SetRange(0.15, 10.0)
        single[1]['Y'].SetRange(0.0, 1.4).SetTitle("#it{R}_{AA}")
        pm.AddPlot(single)

    # graphs in a loop; a legend in several columns ----------------------------------------------
    plot = Plot("ellipticFlow", "heavyion", "1d")
    for cent in centralities:
        plot[1].AddData(f"cent_{cent}/v2", "heavyion", f"{cent}%").SetColor(centColors[cent])
    plot[1].AddLegend(0.06, 0.93, "Pb-Pb, #it{v}_{2}{2}").SetNumColumns(3)
    plot[1]['Y'].SetRange(0.0, 0.3)
    pm.AddPlot(plot)

    # projections of a THnSparse with ranges on the other axes -----------------------------------
    plot = Plot("ptInCentralityClasses", "heavyion", "1d")
    # Project([axes to keep], [(axis, from, to), ...], True): the ranges are in axis units;
    # a bin is included if the range overlaps it, so from 0 to 10 takes exactly the bins between these edges
    for low, high in [(0.0, 10.0), (40.0, 50.0), (80.0, 100.0)]:
        label = f"{int(low)}-{int(high)}%"
        plot[1].AddData("hPtEtaCent", "heavyion", label).Project([0], [(2, low, high)], True).Normalize()
    plot[1].AddLegend()
    plot[1]['X'].SetRange(0.0, 4.0)
    plot[1]['Y'].SetLog().SetRange(2e-5, 0.5).SetTitle("normalised counts")  # the first data would set the range: the peripheral classes reach further down
    pm.AddPlot(plot)

    # two centrality classes side by side, each with the R_AA below: the panels of a row share the y axis,
    # so their ranges are set on plot[0]; pads are numbered row by row (1, 2 above, 3, 4 below)
    plot = Plot("spectraAndRaa", "heavyion", "1d_2x1_ratio")
    for i, cent in enumerate([centralities[0], centralities[2]]):  # 0-10 and 30-50
        plot[i + 1].AddData(f"cent_{cent}/ptSpec", "heavyion", f"Pb-Pb {cent}%").SetColor(centColors[cent])
        plot[i + 1].AddData("ptSpec", "data", "pp #times #LT#it{N}_{coll}#GT").Scale(ncoll[cent]).SetDrawOption(hist).SetLine(kDashed, 3.0, kGray + 2)
        plot[i + 1].AddLegend()
        plot[i + 3].AddRatio([f"cent_{cent}/ptSpec", "heavyion"], ["ptSpec", "data"]).Numer().Scale(1.0 / ncoll[cent]).Result().SetRangeX(0.15, 6.0).SetColor(centColors[cent])
    plot[0]['X'].SetLog().SetRange(0.15, 10.0)
    plot[1]['Y'].SetLog().SetRange(1e-3, 1e6).SetTitle("d#it{N}/d#it{p}_{T} (GeV/#it{c})^{-1}")
    plot[2]['Y'].SetLog().SetRange(1e-3, 1e6)
    plot[3]['Y'].SetRange(0.0, 1.4).SetTitle("#it{R}_{AA}")
    plot[4]['Y'].SetRange(0.0, 1.4)
    pm.AddPlot(plot)

    # four centrality classes in a grid with shared axes
    plot = Plot("ptInCentralityGrid", "heavyion", "1d_2x2")
    for i, (low, high) in enumerate([(0.0, 10.0), (10.0, 30.0), (30.0, 50.0), (50.0, 80.0)]):
        plot[i + 1].AddData("hPtEtaCent", "heavyion").Project([0], [(2, low, high)], True).Normalize()
        plot[i + 1].AddText(0.58, 0.86, f"{int(low)}-{int(high)}%")
    plot[0]['X'].SetRange(0.0, 4.0)
    plot[0]['Y'].SetLog().SetRange(5e-6, 1.0).SetTitle("normalised counts")
    pm.AddPlot(plot)

    # two panels side by side, sharing the y axis
    plot = Plot("flowCentralVsPeripheral", "heavyion", "1d_2x1")
    for i, cent in enumerate([centralities[0], centralities[2]]):  # 0-10 and 30-50
        plot[i + 1].AddData(f"cent_{cent}/v2", "heavyion").SetColor(centColors[cent])
        plot[i + 1].AddText(0.13, 0.86, f"Pb-Pb {cent}%")
    plot[1].AddText(0.05, 0.74, [EXPERIMENT, "#it{v}_{2}{2}"])
    plot[0]['Y'].SetRange(0.0, 0.3).SetTitle("#it{v}_{2}")
    pm.AddPlot(plot)

    # identified particles: lighter ones flow more at low pT (mass ordering), baryons more at intermediate pT --------
    hadrons = [("pi", "#pi^{#pm}", "#d6403a", kFullCircle), ("K", "K^{#pm}", "#3f9b45", kFullSquare), ("p", "p+#bar{p}", "#3a78c2", kFullTriangleUp)]
    plot = Plot("flowIdentified", "heavyion", "1d")
    for name, label, color, marker in hadrons:
        plot[1].AddData(f"flow/v2_{name}", "heavyion", label).SetMarker(marker, 1.4, color).SetLineColor(color)
    plot[1].AddLegend(0.06, 0.93, "Pb-Pb 30-40%, #it{v}_{2}{SP}")
    plot[1]['X'].SetRange(0.0, 6.0).SetTitle("#it{p}_{T} (GeV/#it{c})")
    plot[1]['Y'].SetRange(0.0, 0.4).SetTitle("#it{v}_{2}")  # room for the legend above the protons
    pm.AddPlot(plot)

    # the same per constituent quark against the kinetic energy per quark: one common curve -----------------------------
    plot = Plot("quarkScaling", "heavyion", "1d")
    for name, label, color, marker in hadrons:
        plot[1].AddData(f"flow/v2ncq_{name}", "heavyion", label).SetMarker(marker, 1.4, color).SetLineColor(color)
    plot[1].AddLegend(0.06, 0.93, "Pb-Pb 30-40%")
    plot[1]['X'].SetRange(0.0, 2.8).SetTitle("(#it{m}_{T} #minus #it{m}) / #it{n}_{q} (GeV/#it{c}^{2})")
    plot[1]['Y'].SetRange(0.0, 0.12).SetTitle("#it{v}_{2} / #it{n}_{q}")
    pm.AddPlot(plot)

    # flow harmonics against centrality, the class widths as x errors --------------------------------------------------
    plot = Plot("flowHarmonics", "heavyion", "1d")
    for n, color in [(2, "#d6403a"), (3, "#3a78c2"), (4, "#3f9b45")]:
        plot[1].AddData(f"flow/v{n}", "heavyion", f"#it{{v}}_{{{n}}}{{2}}").SetDrawOption(points_xerr).SetColor(color)
    plot[1].AddLegend(0.06, 0.93, "Pb-Pb, |#Delta#eta| > 1")
    plot[1]['X'].SetRange(0.0, 70.0).SetTitle("centrality (%)")
    plot[1]['Y'].SetRange(0.0, 0.14).SetTitle("#it{v}_{#it{n}}")
    pm.AddPlot(plot)

    # the yield around the second-order event plane in polar coordinates (angle phi - Psi2, radius pT): each pT ring relative
    # to its mean, so the elliptic modulation of the flow shows how it grows with pT ---------------------------------------
    plot = Plot("azimuthalMap", "heavyion", "2d")
    plot[1].AddData("flow/azimuthalMap", "heavyion").SetDrawOption(colz_polar)
    plot[1].AddText(-0.15, 1.03, ["Pb-Pb, 30-40%", "angle: #varphi - #Psi_{2}"])  # in the corner beside the disc
    plot[1]['Z'].SetRange(0.5, 1.5).SetTitle("yield / mean of the ring")
    pm.AddPlot(plot)

    # mean pT against the multiplicity for ten collision systems: all start alike, pp rises steeply, p-Pb follows and bends away,
    # A-A rises in a step and then slowly; the systematic uncertainties as bands behind the points, one colour per system for both;
    # A-A and p-Pb in the first legend, pp in the second (SetLegend), with larger markers than in the plot ---------------------
    plot = Plot("meanPtVsNch", "heavyion", "1d")
    systems = [
        ("PbPb_5TeV", "Pb-Pb, 5.02 TeV", "#2b7bab"),
        ("PbPb_2.76TeV", "Pb-Pb, 2.76 TeV", "#62c2ff"),
        ("XeXe_5.44TeV", "Xe-Xe, 5.44 TeV", "#1a1f8c"),
        ("pPb_8.16TeV", "p-Pb, 8.16 TeV", "#7e2fd0"),
        ("pPb_5TeV", "p-Pb, 5.02 TeV", "#cc1f6a"),
        ("pp_13TeV", "pp, 13 TeV", "#d81b1b"),
        ("pp_8TeV", "pp, 8 TeV", "#ff7a00"),
        ("pp_7TeV", "pp, 7 TeV", "#f5b400"),
        ("pp_5TeV", "pp, 5.02 TeV", "#1f9e89"),
        ("pp_2.76TeV", "pp, 2.76 TeV", "#1d6b1d"),
    ]
    for system, label, hexColor in systems:
        plot[1].AddData(f"meanPt/{system}_syst", "heavyion").SetDrawOption(band).SetFill(1001, hexColor, 0.3).SetLine(kSolid, 0.0, hexColor)
    for system, label, hexColor in systems:
        plot[1].AddData(f"meanPt/{system}", "heavyion", label).SetMarker(kFullCircle, 0.6, hexColor).SetLineColor(hexColor).SetLegend(2 if system.startswith("pp") else 1)
    plot[1].AddText(0.04, 0.96, [f"{EXPERIMENT}, charged particles", "|#eta| < 0.8, 0.15 GeV/#it{c} < #it{p}_{T} < 10 GeV/#it{c}"])
    plot[1].AddLegend(0.04, 0.82).SetDefaultMarkerSize(1.2)
    plot[1].AddLegend(0.62, 0.37).SetDefaultMarkerSize(1.2)
    plot[1]['X'].SetLog().SetRange(0.6, 4000.0).SetTitle("#it{N}_{ch}")
    plot[1]['Y'].SetRange(0.38, 1.08).SetTitle("#LT#it{p}_{T}#GT (GeV/#it{c})")
    pm.AddPlot(plot)

    # two-particle correlations in high-multiplicity events: the jet peak cut off by the z range to show the ridge ----
    plot = Plot("ridge", "heavyion/correlations", "1d_3dview")  # the base plot of the lego animation below
    plot[1].AddData("correlations/ridge", "heavyion").SetDrawOption(surf_col)
    plot[1].SetView(40.0, 135.0)
    plot[1].SetPalette(kViridis)
    plot[1]['Z'].SetRange(0.985, 1.03)  # the jet peak reaches 1.15
    pm.AddPlot(plot)

    # the ridge emerging with multiplicity: three classes on one colour scale, the jet peak cut off by the common z range, so the
    # long-range structure at small Delta phi (and the away side at pi) can be compared between the classes ----------------------
    plot = Plot("ridgeVsMultiplicity", "heavyion/correlations", "2d_3x1")  # pads 1-3, pad 4 is the common scale
    for pad, (name, label) in enumerate([("ridge_lowMult", "low multiplicity"), ("ridge_midMult", "intermediate"), ("ridge", "high multiplicity")], 1):
        plot[pad].AddData(f"correlations/{name}", "heavyion")
        plot[pad].AddText(top_left, label).SetTextColor(kWhite)
    plot[0].SetPalette(kViridis)
    plot[0]['Z'].SetRange(0.985, 1.02)  # the jet peak reaches 1.15
    pm.AddPlot(plot)

    # the long-range part projected on Delta phi, with the Fourier fit stored with the data --------------------------
    plot = Plot("longRange", "heavyion/correlations", "1d")
    plot[1].AddData("correlations/ridge", "heavyion", "2 < #Delta#eta < 4").ProjectX(2.0, 4.0, True).SetColor(kBlack)
    plot[1].AddData("correlations/fourier_longRange", "heavyion", "<title>").SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddLegend(0.06, 0.95)
    plot[1]['Y'].SetTitle("pairs per trigger (a.u.)").SetRange(7.92, 8.23)  # room for the legend
    pm.AddPlot(plot)

    # femtoscopy: the width of the Bose-Einstein peak measures the size of the source, larger for central collisions ---
    plot = Plot("femtoscopy", "heavyion/correlations", "1d")
    for centrality, color in [("0-5", "#d6403a"), ("20-30", "#3f9b45"), ("50-60", "#3a78c2")]:
        plot[1].AddData(f"femtoscopy/cf_{centrality}", "heavyion", f"{centrality}%").SetColor(color)
        plot[1].AddData(f"femtoscopy/fit_{centrality}", "heavyion", "<title>").SetLine(kSolid, 3.0, color)
    plot[1].AddLegend(0.21, 0.95, "#pi^{#pm}#pi^{#pm}, Pb-Pb").SetNumColumns(2)
    plot[1]['X'].SetRange(0.0, 0.2).SetTitle("#it{q}_{inv} (GeV/#it{c})")
    plot[1]['Y'].SetRange(0.85, 1.45).SetTitle("#it{C}(#it{q}_{inv})")
    pm.AddPlot(plot)

    # the same for direct photons: the Bose-Einstein enhancement is a few 10^-3, as most photons come from pi0 decays, whose
    # two photons make the peak at the pi0 mass; the full range, and the small q_inv with the fit, each panel with its own axes --
    plot = Plot("photonHBT", "heavyion/correlations", "1d_2x1_gap")
    for pad in [1, 2]:
        plot[pad].AddHorizontalLine(1.0).SetLine(kDashed, 1.0, kGray + 1).SetBehindData()
        plot[pad].AddData("femtoscopy/photons_cf", "heavyion", "same / mixed events").SetColor(kBlack).SetMarkerStyle(kFullCircle).SetMarkerSize(0.8)
        plot[pad].AddData("femtoscopy/photons_fit", "heavyion", "<title>").SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddText(0.148, 1.12, "#pi^{0} #rightarrow #gamma#gamma").SetUserCoordinates()  # beside the peak
    plot[1].AddText(0.06, 0.95, ["#gamma#gamma, Pb-Pb 0-10%", "0.1 < #it{k}_{T} < 0.3 GeV/#it{c}"])
    plot[1]['X'].SetRange(0.0, 0.2)
    plot[1]['Y'].SetRange(0.97, 1.16)
    plot[2].AddLegend(0.06, 0.95)
    plot[2]['X'].SetRange(0.0, 0.08)
    plot[2]['Y'].SetRange(0.988, 1.025).SetNumDivisions(504)  # room for the legend; labels with few digits leave room for the title
    plot[0]['X'].SetTitle("#it{q}_{inv} (GeV/#it{c})").SetNumDivisions(505)
    plot[0]['Y'].SetTitle("#it{C}(#it{q}_{inv})").SetTitleCenter()  # at the end of the axis it would run off the top of the pad
    pm.AddPlot(plot)

    # strangeness enhancement: yields of identified hadrons relative to pions grow with the multiplicity, the more the more strange
    # quarks the hadron has, smoothly from pp over p-Pb to Pb-Pb collisions; one colour per hadron (scaled to be seen apart, the factor
    # in its label at the right), one marker per collision system (a legend of its own: rows without data)
    plot = Plot("strangenessEnhancement", "heavyion", "1d_wide")
    species = [
        ("proton", "p + #bar{p} (#times6)", 6.0, 0.28, "#cf3d96"),
        ("K0S", "2K^{0}_{S}", 2.0, 0.15, kBlack),
        ("phi", "2#phi (#times2)", 4.0, 0.074, "#f28e2b"),
        ("Lambda", "#Lambda + #bar{#Lambda}", 1.0, 0.026, "#2f5fbf"),
        ("Xi", "#Xi^{#minus} + #bar{#Xi}^{+} (#times2)", 2.0, 0.009, "#3f9b45"),
        ("Omega", "#Omega^{#minus} + #bar{#Omega}^{+} (#times4)", 4.0, 0.0028, "#d6403a"),
    ]  # name, label, factor, scaled ratio at high multiplicity, colour
    # name, label, marker and its size: ROOT draws diamonds and stars smaller than circles and squares of the same size
    systems = [("pp7", "pp, 7 TeV", kOpenCircle, 1.5), ("pp13", "pp, 13 TeV", kFullCircle, 1.5), ("pPb5", "p-Pb, 5.02 TeV", kOpenDiamond, 2.2), ("pPb8", "p-Pb, 8.16 TeV", kFullDiamond, 2.2), ("XeXe", "Xe-Xe, 5.44 TeV", kFullStar, 2.4), ("PbPb", "Pb-Pb, 5.02 TeV", kFullSquare, 1.3)]
    for name, label, factor, value, color in species:
        for system, systemLabel, marker, size in systems:
            plot[1].AddData(f"strangeness/{name}_{system}", "heavyion").Scale(factor).SetMarker(marker, size, color).SetLineColor(color)
        plot[1].AddText(2.6e3, 1.3 * value, label).SetUserCoordinates()  # at the right of the curve
    legend = plot[1].AddLegend(0.02, 0.15).SetNumColumns(3)
    for system, systemLabel, marker, size in systems:
        legend.AddEntry(systemLabel).SetSymbolElements("P").SetMarker(marker, size, kGray + 2)
    plot[1].AddText(0.02, 0.96, EXPERIMENT)
    plot[1]['X'].SetLog().SetRange(1.0, 3e4).SetTitle("#LTd#it{N}_{ch}/d#it{#eta}#GT_{|#it{#eta}| < 0.5}")
    plot[1]['Y'].SetLog().SetRange(5e-5, 1.0).SetTitle("ratio of yields to (#pi^{+} + #pi^{#minus})")
    pm.AddPlot(plot)


def DefineMLPlots(pm: PlotManager):
    """Machine learning: classifier scores, cut efficiencies, ROC curves, feature importance."""
    # score distributions, training sample filled, test sample as points: does the classifier overtrain? ---------------
    plot = Plot("scoreDistribution", "ml", "1d")
    plot[1].AddData("hBDT_sig_train", "ml", "signal, train").Normalize().SetDrawOption(hist).SetFill(1001, "#b9d3ee").SetLineColor("#3a78c2")
    plot[1].AddData("hBDT_bkg_train", "ml", "background, train").Normalize().SetDrawOption(hist).SetFill(3004, "#d6403a").SetLineColor("#d6403a")
    plot[1].AddData("hBDT_sig_test", "ml", "signal, test").Normalize().SetColor("#3a78c2").SetMarkerStyle(kFullCircle)
    plot[1].AddData("hBDT_bkg_test", "ml", "background, test").Normalize().SetColor("#d6403a").SetMarkerStyle(kFullSquare)
    plot[1].AddLegend(top_left).SetNumColumns(2)
    plot[1]['Y'].SetLog().SetRange(2e-5, 1.0).SetTitle("normalised counts")
    pm.AddPlot(plot)

    # efficiency of a cut on the score: Normalize().Cumulative(False) sums from the right, i.e. the fraction above the cut
    plot = Plot("efficiencyVsCut", "ml", "1d")
    plot[1].AddData("hBDT_sig_test", "ml", "signal").Normalize().Cumulative(False).SetDrawOption(line).SetLine(kSolid, 3.0, "#3a78c2")
    plot[1].AddData("hBDT_bkg_test", "ml", "background").Normalize().Cumulative(False).SetDrawOption(line).SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddLegend(bottom_left)
    plot[1]['X'].SetTitle("cut on the BDT score")
    plot[1]['Y'].SetLog().SetRange(5e-5, 2.0).SetTitle("efficiency (score > cut)")
    pm.AddPlot(plot)

    # ROC curves of two classifiers; <title> puts the title of each graph (with its AUC) into the label --------------
    plot = Plot("rocCurve", "ml", "1d")
    plot[1].AddData("roc_BDT", "ml", "<title>").SetDrawOption(line).SetLine(kSolid, 3.0, "#3a78c2")
    plot[1].AddData("roc_DNN", "ml", "<title>").SetDrawOption(line).SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddFunction("1 - x", "random guess").SetLine(kDashed, 3.0, kGray + 1)
    plot[1].AddLegend(bottom_left)
    plot[1]['X'].SetRange(0.0, 1.0)
    plot[1]['Y'].SetRange(0.0, 1.05)
    pm.AddPlot(plot)

    # feature importance as horizontal bars, the labels of the bins on the y axis ---------------------------------------
    plot = Plot("featureImportance", "ml", "1d")
    plot[1].AddData("hFeatureImportance", "ml").SetDrawOption(hbars).SetFill(1001, "#b9d3ee").SetLineColor("#3a78c2")
    plot[1].SetLeftMargin(0.2)  # room for the bin labels
    pm.AddPlot(plot)

    # unsupervised learning: a Gaussian mixture separates three groups of points; the cluster map behind them in pale colours,
    # its contours are the learned borders, the ellipses mark 2 sigma of each fitted component -----------------------------
    plot = Plot("clustering", "ml", "1d")  # no colour scale: the colours are the clusters
    clusterColors = ["#3a78c2", "#e8743b", "#3f9b45"]
    plot[1].SetPalette([(color, i / 2.0) for i, color in enumerate(clusterColors)], 0.15, 3)  # one pale colour per cluster
    plot[1].AddData("clusterMap", "clustering").SetDrawOption(col)
    for k, color in enumerate(clusterColors, 1):
        plot[1].AddData("points", "clustering", f"cluster {k}").Filter(f"cluster == {k}").Scatter("x", "y").SetColor(color).SetMarkerStyle(kFullCircle).SetMarkerSize(0.7)
        plot[1].AddData(f"ellipse_{k}", "clustering").SetDrawOption(line).SetLine(kDashed, 3.0, color)
    plot[1].AddData("clusterMap", "clustering", "borders").SetDrawOption(cont).SetContours([1.5, 2.5]).SetLine(kSolid, 3.0, kBlack)
    plot[1].AddData("centres", "clustering", "centres").SetColor(kBlack).SetMarkerStyle(kFullStar).SetMarkerSize(1.8)
    plot[1].AddLegend(0.04, 0.95).SetNumColumns(2)
    plot[1]['X'].SetRange(-4.0, 4.0).SetTitle("feature 1")
    plot[1]['Y'].SetRange(-4.6, 7.2).SetTitle("feature 2")  # room for the legend above the border
    pm.AddPlot(plot)

    # a mixture density network for the electron pT resolution: bremsstrahlung in the material gives a tail to negative values. The
    # material grows towards the forward region and peaks where the services leave the barrel (dashed line, in radiation lengths),
    # so the tail takes weight from the core. The network predicts four Gaussians per |eta| (the core and three for the tail):
    # mean +- sigma, the weights below
    plot = Plot("mixtureComponents", "ml", "1d_wide_1x2")
    components = [("core", "#3a78c2"), ("tail 1", "#8752d4"), ("tail 2", "#e8743b"), ("tail 3", "#3f9b45")]
    for k, (label, color) in enumerate(components, 1):
        plot[1].AddData(f"component_{k}", "mdn", f"{label} (#mu #pm #sigma)").SetDrawOption(band).SetFill(1001, color, 0.4).SetLineColor(color).SetLegendEntry(LegendEntry().SetSymbolElements("F"))
        plot[1].AddData(f"component_{k}", "mdn").SetDrawOption(line).SetLine(kSolid, 3.0, color)  # the mean
        plot[2].AddData(f"weight_{k}", "mdn").SetDrawOption(points_line).SetMarkerStyle(kFullCircle).SetMarkerSize(0.8).SetColor(color)
    plot[2].AddData("material", "mdn", "material #it{x} / #it{X}_{0}").SetDrawOption(line).SetLine(kDashed, 3.0, kGray + 2)
    plot[1].AddLegend(0.02, 0.98).SetNumColumns(4)
    plot[1].AddText(0.02, 0.21, "1 < #it{p}_{T}^{gen} < 10 GeV/#it{c}")
    plot[2].AddLegend(0.02, 0.88)
    plot[1]['Y'].SetRange(-0.7, 0.2).SetTitle("(#it{p}_{T}^{rec} #minus #it{p}_{T}^{gen}) / #it{p}_{T}^{gen}")
    plot[2]['Y'].SetRange(0.0, 1.0).SetTitle("weight")
    plot[0]['X'].SetRange(0.0, 2.5).SetTitle("|#eta|")
    pm.AddPlot(plot)

    # at 2 < pT_gen < 2.5 GeV/c: the predicted density, its weighted components and the simulated electrons -----------------------
    plot = Plot("mixtureSlice", "ml", "1d")
    plot[1].AddData("electrons", "mdn", "simulated electrons").Filter("ptGen > 2.0 && ptGen < 2.5").Project1D(("deltaPt", 115, [-1.0, 0.15])).Normalize(True).SetColor(kBlack).SetMarkerStyle(kFullCircle).SetMarkerSize(0.9)
    for k, (label, color) in enumerate(components, 1):
        plot[1].AddData(f"slice_component_{k}", "mdn", f"{label}, weight <title>").SetDrawOption(area).SetFill(1001, color, 0.3).SetLineColor(color)
    plot[1].AddData("slice_total", "mdn", "mixture").SetDrawOption(line).SetLine(kSolid, 3.0, "#d6403a").SetRangeX(-0.648, 0.1235)  # where it lies in the frame
    plot[1].AddText(0.06, 0.95, ["electrons, |#eta| < 0.9", "2 < #it{p}_{T}^{gen} < 2.5 GeV/#it{c}"])
    plot[1].AddLegend(0.06, 0.78)
    plot[1]['X'].SetRange(-1.0, 0.15).SetTitle("(#it{p}_{T}^{rec} #minus #it{p}_{T}^{gen}) / #it{p}_{T}^{gen}")
    plot[1]['Y'].SetLog().SetRange(2.0e-3, 2000.0).SetTitle("probability density")
    pm.AddPlot(plot)


def DefineMedicalPlots(pm: PlotManager):
    """Medical physics: depth-dose curves of ion beams in water and the dose of a treatment plan."""
    # the Bragg peak moves deeper with the energy of the protons: one colour per energy from a gradient ---------------
    plot = Plot("braggPeaks", "medical", "1d")
    energies = [100, 150, 200]
    plot[0].SetDefaultColors([(0.1, 0.3, 0.8, 0.0), (0.8, 0.1, 0.1, 1.0)], None, len(energies))
    for energy in energies:
        plot[1].AddData(f"depthDose/proton_{energy}MeV", "medical", f"{energy} MeV").SetDrawOption(curve)
    plot[1].AddLegend(0.28, 0.96, "protons in water")
    plot[1]['Y'].SetRange(0.0, 150.0)  # room for the legend above the peaks
    pm.AddPlot(plot)

    # protons and carbon ions of the same range: the carbon peak is sharper, its fragments deposit dose behind it ---
    plot = Plot("protonVsCarbon", "medical", "1d")
    plot[1].AddData("depthDose/proton_150MeV", "medical", "protons, 150 MeV").SetDrawOption(curve).SetColor("#3a78c2")
    plot[1].AddData("depthDose/carbon_280MeVu", "medical", "^{12}C, 280 MeV/#it{u}").SetDrawOption(curve).SetColor("#d6403a")
    plot[1].AddLegend(0.06, 0.95)
    plot[1]['Y'].SetLog().SetRange(0.5, 500.0)  # down to the end of the proton range, room for the legend above the peaks
    pm.AddPlot(plot)

    # dose map of a two-field plan with isodose lines on top: the same histogram drawn twice ------------------------
    plot = Plot("treatmentPlan", "medical", "2d")
    plot[1].AddData("plan/doseMap", "medical").SetDrawOption(colz)
    plot[1].AddData("plan/doseMap", "medical").SetDrawOption(cont).SetContours([20.0, 50.0, 80.0, 95.0]).SetLine(kSolid, 3.0, kBlack)
    plot[1].SetPalette(kTemperatureMap)
    plot[1].AddText(0.06, 0.19, "isodose lines 20, 50, 80, 95%")
    plot[1]['Y'].SetRange(-75.0, 100.0)
    pm.AddPlot(plot)


def DefineAtomicPlots(pm: PlotManager):
    """Atomic physics: laser spectroscopy, strong-field ionisation, hydrogen orbitals and the photoelectric effect."""
    # the fit stored with the data, and the data divided by it below ---------------------------------------------------
    plot = Plot("hyperfineScan", "atomic", "1d_ratio")
    plot[1].AddData("hScan", "atomic", "data").SetMarkerSize(0.8)  # 300 points: small markers keep them apart
    plot[1].AddData("fitScan", "atomic", "fit: 4 Voigt profiles").SetLine(kSolid, 2.0, "#d6403a")
    plot[1].AddLegend(0.06, 0.89)
    plot[1].AddText(0.06, 0.74, ["laser spectroscopy", "hyperfine structure of ^{A}X"])
    plot[1]['Y'].SetRange(0.0, 69000.0)  # room for the texts above the lines
    plot[2].AddRatio(["hScan", "atomic"], ["fitScan"]).SetMarkerSize(0.8)
    plot[2].SetRefFunc("1").SetLine(kSolid, 2.0, "#d6403a")  # the line at unity is the fit: in its colour
    plot[2]['Y'].SetTitle("data / fit").SetRange(0.94, 1.07)
    pm.AddPlot(plot)

    # Doppler-free spectroscopy: the pump burns narrow dips into the Doppler profile, the ratio shows them alone -------
    plot = Plot("saturatedAbsorption", "atomic", "1d_ratio")
    plot[1].AddData("laser/probeOnly", "atomic", "probe only").SetDrawOption(line).SetLine(kSolid, 3.0, kGray + 2)
    plot[1].AddData("laser/withPump", "atomic", "probe with pump").SetDrawOption(line).SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddLegend(0.06, 0.32, "^{87}Rb D_{2}, #it{F} = 2 #rightarrow #it{F}'")
    plot[1]['Y'].SetTitle("probe transmission")
    plot[2].AddRatio(["laser/withPump", "atomic"], ["laser/probeOnly"]).SetDrawOption(line).SetLine(kSolid, 3.0, "#d6403a")
    # the lines (F') and the strongest crossover, halfway between F' = 2 and 3; a text box hangs from its upper left corner
    for x, label in [(-179.0, "1"), (-22.0, "2"), (115.0, "c"), (245.0, "3")]:
        plot[2].AddText(x, 1.43, label).SetUserCoordinates()
    plot[2].AddText(0.06, 0.55, "c: crossover 2-3")
    plot[2].SetRefFunc("")  # no line at unity: the ratio lies there wherever the pump burns no dip
    plot[2]['Y'].SetTitle("ratio").SetRange(0.97, 1.52)
    plot[0]['X'].SetRange(-700.0, 700.0).SetTitle("detuning from #it{F}' = 2 (MHz)")
    pm.AddPlot(plot)

    # Rabi oscillations: measured points and the expectation in the same colour, one colour per detuning ---------------
    plot = Plot("rabiOscillations", "atomic", "1d")
    for detuning, color in [(0, "#3a78c2"), (1, "#d6403a"), (2, "#3f9b45")]:
        plot[1].AddData(f"laser/rabi_{detuning}MHz", "atomic", f"#Delta/2#pi = {detuning} MHz").SetColor(color)
        plot[1].AddData(f"laser/theory_{detuning}MHz", "atomic").SetLine(kSolid, 3.0, color)  # no label: no legend entry
    plot[1].AddLegend(0.62, 0.95, "#Omega/2#pi = 1 MHz")
    plot[1]['X'].SetTitle("pulse duration (#mus)")
    plot[1]['Y'].SetTitle("excited-state population").SetRange(0.0, 1.3)
    pm.AddPlot(plot)

    # photoelectron spectra of xenon at three peak intensities: the ATI peaks move down with the ponderomotive energy
    # and low orders close, the Freeman resonances (Rydberg states shifted into resonance during the pulse) stay -------
    plot = Plot("freemanResonances", "atomic", "1d")
    intensities = [1, 2, 4]
    plot[0].SetDefaultColors([(0.1, 0.3, 0.8, 0.0), (0.8, 0.1, 0.1, 1.0)], None, len(intensities))
    for intensity in intensities:
        plot[1].AddData(f"strongField/xenon_{intensity}e13", "atomic", f"{intensity} #times 10^{{13}} W/cm^{{2}}").SetDrawOption(hist)
    plot[1].AddText(0.6, 6.0e5, "4f").SetUserCoordinates()  # the first-order Freeman peaks of two states
    plot[1].AddText(0.93, 6.0e5, "5f").SetUserCoordinates()
    plot[1].AddLegend(0.43, 0.95, "Xe, 800 nm")
    plot[1]['X'].SetRange(0.0, 5.0)
    plot[1]['Y'].SetLog().SetRange(0.4, 1.0e7)  # room for the legend above the peaks
    pm.AddPlot(plot)

    # above-threshold ionisation at high intensity: direct electrons up to 2 U_p, rescattered ones up to 10 U_p --------
    plot = Plot("atiPlateau", "atomic", "1d")
    plot[1].AddData("strongField/argon_1e14", "atomic", "Ar, 800 nm, 10^{14} W/cm^{2}").SetDrawOption(hist).SetColor("#3a78c2")
    plot[1].AddPoints([11.9, 11.9], [1.0, 1.0e5], "2#it{U}_{p}").SetDrawOption(line).SetLine(kDashed, 3.0, kGray + 2)
    plot[1].AddPoints([59.7, 59.7], [1.0, 1.0e5], "10#it{U}_{p}").SetDrawOption(line).SetLine(kDashed, 3.0, "#d6403a")
    plot[1].AddText(3.5, 2.0e7, "direct").SetUserCoordinates()
    plot[1].AddText(28.0, 5.0e3, "rescattered").SetUserCoordinates()
    plot[1].AddLegend(0.37, 0.93)
    plot[1]['Y'].SetLog().SetRange(0.4, 1.0e8)
    pm.AddPlot(plot)

    # a velocity-map image: the momentum slice of the photoelectrons, the laser polarised along z ---------------------
    plot = Plot("vmiImage", "atomic", "2d_logz")
    plot[1].AddData("strongField/vmi", "atomic").Project2D(("px", 140, [-0.7, 0.7]), ("pz", 140, [-0.7, 0.7]))
    plot[1]['X'].SetTitle("#it{p}_{#it{x}} (a.u.)")
    plot[1]['Y'].SetTitle("#it{p}_{#it{z}} (a.u.)")
    plot[1]['Z'].SetTitle("electrons")
    pm.AddPlot(plot)

    # the angular distribution of two ATI rings from the same image: energy and angle defined from the momenta, a ring
    # selected by its energy; the Legendre fits (their beta parameters in the titles) in the colour of their ring ------
    plot = Plot("angularDistributions", "atomic", "1d")
    rings = [("1st ATI ring", "energy > 0.8 && energy < 1.2", "fitRing1", "#3a78c2"), ("2nd ATI ring", "energy > 2.3 && energy < 2.8", "fitRing2", "#d6403a")]
    for label, ring, fit, color in rings:
        plot[1].AddData("strongField/vmi", "atomic", label).Define("energy", "13.6055 * (px * px + pz * pz)").Define("cosTheta", "pz / sqrt(px * px + pz * pz)").Project1D(("cosTheta", 40, [-1.0, 1.0])).Filter(ring).SetColor(color)
        plot[1].AddData(f"strongField/{fit}", "atomic", "<title>").SetLine(kSolid, 3.0, color)
    plot[1].AddLegend(0.06, 0.95)
    plot[1]['X'].SetTitle("cos #theta")
    plot[1]['Y'].SetTitle("electrons").SetRange(-250.0, 4500.0)  # room for the legend
    pm.AddPlot(plot)

    # photoelectron angular distributions, the light polarised along the angle 0: the cos^2 dipole of He 1s (beta = 2) and the
    # rounder Ar 3p; the inputs are polar graphs, drawn on a polar grid in place of the axes (x the angle, y the radius) -------
    plot = Plot("photoelectronAngles", "atomic", "1d")
    for name, label, color in [("he1s", "He 1s, #beta = 2", "#3a78c2"), ("ar3p", "Ar 3p, #beta = 0.88", "#d6403a")]:
        plot[1].AddData(f"angular/{name}_model", "atomic").SetDrawOption(line).SetLine(kSolid, 3.0, color)
        plot[1].AddData(f"angular/{name}", "atomic", label).SetDrawOption(points).SetColor(color).SetDefinesFrame()
    plot[1].AddLegend(0.015, 0.985).SetPadCoordinates()  # in the corner above the grid, which fills the pad
    plot[1].AddText(bottom_left, "1 + #beta #it{P}_{2}(cos #theta)")
    plot[1]['Y'].SetRange(0.0, 3.3)
    pm.AddPlot(plot)

    # four orbitals of hydrogen in a grid of maps sharing their axes and one colour scale (pad 3 is the scale) -----------
    plot = Plot("orbitals", "atomic", "2d_2x2")
    for pad, (name, label) in zip([1, 2, 4, 5], [("psi_2pz", "2p_{z}"), ("psi_3pz", "3p_{z}"), ("psi_3dz2", "3d_{z^{2}}"), ("psi_3dxz", "3d_{xz}")]):
        plot[pad].AddData(f"orbitals/{name}", "atomic").SetDrawOption(colz)
        plot[pad].AddText(0.07, 0.89, label).SetTextColor(kWhite)
    plot[0].SetPalette(kViridis)
    plot[0]['Z'].SetLog().SetRange(0.005, 6.0)  # the densities of the shells differ by an order of magnitude
    plot[0].SetFrameFill(1001, kBlack)  # behind the cells below the range
    pm.AddPlot(plot)

    # radial probability densities in independent panels, one per shell; one colour per angular momentum -------------
    plot = Plot("radialDensities", "atomic", "1d_3x1_gap")
    colors = {"s": kBlack, "p": "#3a78c2", "d": "#d6403a"}
    for n in [1, 2, 3]:
        for orbital in "spd"[:n]:
            plot[n].AddData(f"orbitals/radial_{n}{orbital}", "atomic", f"{n}{orbital}").SetLine(kSolid, 3.0, colors[orbital])
        plot[n].AddLegend(0.56, 0.93, "hydrogen" if n == 1 else None)
        plot[n]['X'].SetRange(0.0, 10.0 * n).SetTitle("#it{r} (#it{a}_{0})")
        plot[n]['Y'].SetTitle("#it{r}^{2}|#it{R}_{#it{nl}}|^{2} (#it{a}_{0}^{-1})").SetRange(0.0, [0.65, 0.21, 0.115][n - 1]).SetTitleOffset(1.42)
    pm.AddPlot(plot)

    # Millikan's measurement of Planck's constant: the slope of the stopping voltage against the frequency is h/e ------
    plot = Plot("millikan", "atomic", "1d")
    plot[1].AddData("photoeffect/stoppingVoltage", "atomic", "Hg lines, Cs cathode").SetColor(kBlack)
    plot[1].AddData("photoeffect/fitStopping", "atomic", "<title>").SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddHorizontalLine(0.0).SetLine(kDashed, 1.0, kGray + 1)
    plot[1].AddLegend(0.06, 0.93)
    plot[1]['X'].SetRange(4.0, 9.0).SetTitle("frequency #nu (10^{14} Hz)")
    plot[1]['Y'].SetRange(-0.6, 1.8).SetTitle("stopping voltage (V)")
    pm.AddPlot(plot)

    # photocurrent against the voltage: each colour of light sets in at its own stopping voltage --------------------
    plot = Plot("photocurrent", "atomic", "1d")
    for wavelength, color in [(365, "#8752d4"), (436, "#3a78c2"), (546, "#3f9b45")]:
        plot[1].AddData(f"photoeffect/current_{wavelength}nm", "atomic", f"{wavelength} nm").SetColor(color)
    plot[1].AddLegend(0.06, 0.93, "Hg lamp")
    plot[1]['X'].SetTitle("voltage #it{U} (V)")
    plot[1]['Y'].SetTitle("photocurrent (nA)").SetRange(-0.6, 15.0)  # from below zero: the points without current stay clear of the axis
    pm.AddPlot(plot)

    # how photons are absorbed in lead: photoeffect with its absorption edges, Compton scattering, pair production ----
    plot = Plot("photonAttenuation", "atomic", "1d")
    plot[1].AddData("photoeffect/lead_total", "atomic", "total").SetDrawOption(line).SetLine(kSolid, 3.0, kBlack)
    # the two curves that leave the frame at the bottom end there: the points below it are left out
    plot[1].AddData("photoeffect/lead_photo", "atomic", "photoeffect").SetDrawOption(line).SetLine(kSolid, 3.0, "#d6403a").SetRangeX(0.01, 6.6)
    plot[1].AddData("photoeffect/lead_compton", "atomic", "Compton scattering").SetDrawOption(line).SetLine(kSolid, 3.0, "#3a78c2")
    plot[1].AddData("photoeffect/lead_pair", "atomic", "pair production").SetDrawOption(line).SetLine(kSolid, 3.0, "#3f9b45").SetRangeX(1.55, 100.0)
    plot[1].AddText(0.075, 30.0, "K edge").SetUserCoordinates()
    plot[1].AddText(0.021, 300.0, "L edges").SetUserCoordinates()
    plot[1].AddLegend(0.49, 0.93, "lead")
    plot[1]['X'].SetLog().SetRange(0.01, 100.0).SetTitle("photon energy (MeV)")
    plot[1]['Y'].SetLog().SetRange(5.0e-4, 1.0e3).SetTitle("#mu/#rho (cm^{2}/g)")
    pm.AddPlot(plot)


def DefineAcceleratorPlots(pm: PlotManager):
    """Accelerator physics: the profile of a beam and its phase space."""
    # a beam profile with its projections in panels of their own: an own layout, the projections sharing the axes ------
    # of the map, and the colour scale of the map (pad 3) in a cell of its own beyond the projection on the right;
    # PanelLayout arranges the panels and gives them the look of the shipped base plots
    profileLayout = Plot("profileWithProjections", PanelLayout([[Panel(1.0, 0.4), Empty().Span(2)], [Panel(), Panel(0.4, 1.0), ColorScale(3)]]))
    pm.AddBasePlot(profileLayout)
    plot = Plot("beamProfile", "accelerator", "profileWithProjections")  # pads: 1 above, 2 the empty cell, 3 the map, 4 right, 5 its colour scale
    plot[3].AddData("hBeamSpot", "accelerator").SetDrawOption(colz)
    plot[3].SetPalette([("#e8f2ff", 0.0), ("#b9d3ee", 0.35), ("#3a78c2", 0.7), ("#2a5d9f", 1.0)])  # pale to dark azure, as the projections
    plot[1].AddData("hBeamSpot", "accelerator").ProjectX().NormalizeToMaximum().SetDrawOption(hist).SetFill(1001, "#b9d3ee").SetLineWidth(0.0)
    plot[4].AddData("hBeamSpot", "accelerator").ProjectY().NormalizeToMaximum().SetDrawOption(hbars).SetFill(1001, "#b9d3ee")
    plot[2].AddText(0.05, 0.8, ["screen 3", "#sigma_{#it{x}} = <stddev[.1f]:1@1> mm", "#sigma_{#it{y}} = <stddev[.1f]:1@4> mm"])
    plot[1]['Y'].SetRange(0.0, 1.1).SetTitle("")
    plot[4]['Y'].SetTitle("")
    plot[1].AcceptHint("untitled-axis")  # the projections show shapes: their value axes need no title
    plot[4].AcceptHint("untitled-axis")
    pm.AddPlot(plot)

    # the particles of a bunch in horizontal phase space, with the rms ellipse (the emittance in its title) ------------
    plot = Plot("phaseSpace", "accelerator", "2d_logz")
    plot[1].AddData("beam", "accelerator").Project2D(("x", 80, [-8.0, 8.0]), ("xp", 88, [-2.2, 2.2]))
    plot[1].AddData("rmsEllipse", "accelerator", "rms ellipse, #varepsilon = <title> mm mrad").SetDrawOption(line).SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddLegend(0.06, 0.95)
    plot[1]['X'].SetTitle("#it{x} (mm)")
    plot[1]['Y'].SetTitle("#it{x}' (mrad)")
    plot[1]['Z'].SetTitle("particles")
    pm.AddPlot(plot)

    # the beta functions along a FODO lattice: the beam is widest in x at the focusing, in y at the defocusing quadrupoles --
    plot = Plot("betaFunctions", "accelerator", "1d_wide")
    plot[1].AddData("lattice/betaX", "accelerator", "#beta_{#it{x}}").SetDrawOption(line).SetLine(kSolid, 3.0, "#3a78c2")
    plot[1].AddData("lattice/betaY", "accelerator", "#beta_{#it{y}}").SetDrawOption(line).SetLine(kSolid, 3.0, "#d6403a")
    for s in [0.0, 10.0, 20.0, 30.0, 40.0, 50.0, 60.0]:  # the quadrupoles: shapes behind the data, no legend rows
        plot[1].AddLine((s, 0.0), (s, 40.0)).SetLine(kSolid if s % 20.0 == 0.0 else kDashed, 1.0, kGray + 1).SetBehindData()
    plot[1].AddText(0.03, 0.95, ["FODO lattice, 90#circ phase advance per cell", "quadrupoles focusing in #it{x} (solid) and #it{y} (dashed)"])
    plot[1].AddLegend(0.74, 0.95).SetNumColumns(2)
    plot[1]['X'].SetRange(0.0, 60.0).SetTitle("#it{s} (m)")
    plot[1]['Y'].SetRange(0.0, 55.0).SetTitle("#beta (m)")
    pm.AddPlot(plot)


def DefineNuclearPlots(pm: PlotManager):
    """Nuclear and neutrino physics: beta decay spectra, the neutrino mass at the tritium endpoint, reactor neutrino oscillations."""
    # the tritium beta spectrum ---------------------------------------------------------------------------------------
    plot = Plot("tritiumSpectrum", "nuclear", "1d")
    plot[1].AddData("betaDecay/tritium", "nuclear", "^{3}H #rightarrow ^{3}He e^{#minus} #bar{#nu}_{e}").SetDrawOption(hist).SetColor("#3a78c2")
    plot[1].AddLegend(0.37, 0.93)
    pm.AddPlot(plot)

    # Kurie plot: a straight line for an allowed decay, crossing zero at the endpoint (from the fit, in its title) -----
    plot = Plot("kuriePlot", "nuclear", "1d")
    plot[1].AddData("betaDecay/kurie", "nuclear", "tritium").SetColor(kBlack)
    plot[1].AddData("betaDecay/kurieFit", "nuclear", "<title>").SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddLegend(0.37, 0.93)
    plot[1]['X'].SetRange(0.0, 19.5).SetTitle("electron kinetic energy (keV)")
    plot[1]['Y'].SetRange(0.0, 1.2).SetTitle("#sqrt{#it{N} / (#it{F} #it{p} #it{E})} (a.u.)")
    pm.AddPlot(plot)

    # the last eV of the spectrum: a neutrino mass moves the endpoint and bends the spectrum before it ----------------
    plot = Plot("tritiumEndpoint", "nuclear", "1d")
    masses = [("0eV", "0"), ("05eV", "0.5"), ("1eV", "1")]
    plot[0].SetDefaultColors([(0.1, 0.3, 0.8, 0.0), (0.8, 0.1, 0.1, 1.0)], None, len(masses))
    for name, mass in masses:
        plot[1].AddData(f"betaDecay/endpoint_{name}", "nuclear", f"#it{{m}}_{{#nu}} = {mass} eV").SetLineWidth(3.0)  # colour from the gradient
    plot[1].AddLegend(0.49, 0.93)
    plot[1]['X'].SetRange(-3.2, 0.5).SetTitle("#it{E} #minus #it{E}_{0} (eV)")
    plot[1]['Y'].SetRange(0.0, 10.0).SetTitle("rate (a.u.)")
    pm.AddPlot(plot)

    # electrons and positrons from the same nucleus: the Coulomb field slows one and pushes the other ------------------
    plot = Plot("copperBeta", "nuclear", "1d")
    plot[1].AddData("betaDecay/cu64_betaMinus", "nuclear", "#beta^{#minus}: ^{64}Cu #rightarrow ^{64}Zn").SetDrawOption(line).SetLine(kSolid, 3.0, "#3a78c2")
    plot[1].AddData("betaDecay/cu64_betaPlus", "nuclear", "#beta^{+}: ^{64}Cu #rightarrow ^{64}Ni").SetDrawOption(line).SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddLegend(0.43, 0.93)
    plot[1]['X'].SetRange(0.0, 700.0).SetTitle("kinetic energy (keV)")
    plot[1]['Y'].SetRange(0.0, 3.5).SetTitle("d#it{N}/d#it{T} (MeV^{#minus1})")
    pm.AddPlot(plot)

    # reactor antineutrinos disappear and come back with L/E: the oscillation, washed out by the spread of distances ---
    plot = Plot("reactorOscillation", "neutrino", "1d")
    plot[1].AddData("survival", "neutrino", "data #minus background").SetDrawOption(points_xerr).SetColor(kBlack)
    plot[1].AddData("expectation", "neutrino", "oscillation, best fit").SetDrawOption(line).SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddPoints([15.0, 105.0], [1.0, 1.0], "no oscillation").SetDrawOption(line).SetLine(kDashed, 3.0, kGray + 2)
    plot[1].AddLegend(0.37, 0.95)
    plot[1]['X'].SetRange(15.0, 105.0).SetTitle("#it{L}_{0} / #it{E}_{#bar{#nu}_{e}} (km/MeV)")
    plot[1]['Y'].SetRange(0.0, 1.4).SetTitle("survival probability")
    pm.AddPlot(plot)

    # the allowed region of the oscillation parameters: Delta chi2 as colour, its 1, 2, 3 sigma contours on top --------
    plot = Plot("oscillationParameters", "neutrino", "2d")
    plot[1].AddData("deltaChi2", "neutrino").SetDrawOption(colz)
    plot[1].AddData("deltaChi2", "neutrino").SetDrawOption(cont).SetContours([2.30, 6.18, 11.83]).SetLine(kSolid, 3.0, kWhite)
    plot[1].AddData("bestFit", "neutrino").SetColor(kWhite).SetMarkerStyle(kFullStar).SetMarkerSize(2.5)
    plot[1].AddText(0.06, 0.95, "contours: 1#sigma, 2#sigma, 3#sigma")
    plot[1].SetPalette(kDarkBodyRadiator)  # dark at the minimum, fading to white where the parameters are excluded
    plot[1]['X'].SetRange(0.6, 1.0)
    plot[1]['Y'].SetRange(6.7, 8.5)
    plot[1]['Z'].SetRange(0.0, 30.0)
    pm.AddPlot(plot)

    # neutrino-nucleon cross-sections from quasi-elastic scattering to deep-inelastic scattering, with measurements ---------
    plot = Plot("crossSections", "neutrino", "1d")
    for name, label, color in [("qe", "quasi-elastic", "#3a78c2"), ("res", "resonance production", "#3f9b45"), ("dis", "deep-inelastic", "#e8743b")]:
        plot[1].AddData(f"crossSection/{name}", "neutrino", label).SetDrawOption(line).SetLine(kSolid, 3.0, color)
    plot[1].AddData("crossSection/total", "neutrino", "total").SetDrawOption(line).SetLine(kSolid, 3.0, kBlack)
    for name, label, marker, color in [("data_A", "experiment A", kFullCircle, kBlack), ("data_B", "experiment B", kOpenSquare, "#8752d4"), ("data_C", "experiment C", kFullTriangleUp, kGray + 2)]:
        plot[1].AddData(f"crossSection/{name}", "neutrino", label).SetMarkerStyle(marker).SetMarkerSize(1.3).SetColor(color)
    plot[1].AddText(0.06, 0.95, "#nu_{#mu} #it{N} #rightarrow #mu^{#minus} #it{X}")
    plot[1].AddLegend(0.06, 0.88).SetNumColumns(2)
    plot[1]['X'].SetLog().SetRange(0.1, 100.0).SetTitle("#it{E}_{#nu} (GeV)")
    plot[1]['Y'].SetRange(-0.1, 2.0).SetTitle("#sigma / #it{E}_{#nu} (10^{#minus38} cm^{2}/GeV)")
    pm.AddPlot(plot)


def DefineSearchPlots(pm: PlotManager):
    """Searches: exclusion limits on dark matter and on top squarks."""
    # limits of three experiments, the expectation of the newest with its bands, the neutrino fog beneath -------------
    plot = Plot("darkMatterLimits", "searches/darkMatter", "1d")
    plot[1].AddData("darkMatter/neutrinoFog", "searches", "neutrino fog").SetDrawOption(band).SetFill(1001, kGray).SetLineColor(kGray).SetLegendEntry(LegendEntry().SetSymbolElements("F"))
    plot[1].AddData("darkMatter/expected_A_2sigma", "searches", "expected A #pm 2#sigma").SetDrawOption(band).SetFill(1001, "#f5b041").SetLineColor("#f5b041").SetLegendEntry(LegendEntry().SetSymbolElements("F"))
    plot[1].AddData("darkMatter/expected_A_1sigma", "searches", "expected A #pm 1#sigma").SetDrawOption(band).SetFill(1001, "#6bbf59").SetLineColor("#6bbf59").SetLegendEntry(LegendEntry().SetSymbolElements("F"))
    for name, label, color in [("limit_A", "experiment A (2025)", kBlack), ("limit_B", "experiment B (2020)", "#3a78c2"), ("limit_C", "experiment C, low threshold", "#d6403a")]:
        plot[1].AddData(f"darkMatter/{name}", "searches", label).SetDrawOption(line).SetLine(kSolid, 3.0, color)
    plot[1].AddLegend(0.28, 0.95, "90% CL upper limits")
    plot[1]['X'].SetLog().SetRange(1.0, 1.0e4).SetTitle("WIMP mass (GeV/#it{c}^{2})")
    plot[1]['Y'].SetLog().SetRange(3.0e-51, 1.0e-37).SetTitle("#sigma_{SI} (cm^{2})")
    plot[1].SetLeftMargin(0.17)  # room for the axis title
    pm.AddPlot(plot)

    # the mass plane of a top-squark search: the upper limit as colour, the excluded region as contours ---------------
    plot = Plot("stopExclusion", "searches/stop", "2d_logz")
    plot[1].AddData("stop/upperLimit", "searches").SetDrawOption(colz)
    plot[1].AddData("stop/expected", "searches", "expected #pm 1#sigma_{exp}").SetDrawOption(line).SetLine(kDashed, 3.0, "#d6403a")
    for variation in ["expected_up", "expected_down"]:
        plot[1].AddData(f"stop/{variation}", "searches").SetDrawOption(line).SetLine(kDashed, 1.0, "#d6403a")
    plot[1].AddData("stop/observed", "searches", "observed #pm 1#sigma_{theory}").SetDrawOption(line).SetLine(kSolid, 803.0, kBlack).SetFill(3354, kBlack)  # 803: hatches of width 8 on the excluded side
    for variation in ["observed_theoryUp", "observed_theoryDown"]:
        plot[1].AddData(f"stop/{variation}", "searches").SetDrawOption(line).SetLine(kSolid, 1.0, kBlack)
    plot[1].AddPoints([200.0, 973.0], [27.0, 800.0], "#it{m}(#tilde{t}) = #it{m}(t) + #it{m}(#tilde{#chi}^{0}_{1})").SetDrawOption(line).SetLine(kDotted, 3.0, kGray + 2)
    plot[1].AddText(0.6, 0.95, "#tilde{t} #tilde{t}*, #tilde{t} #rightarrow t #tilde{#chi}^{0}_{1}")
    plot[1].AddLegend(0.04, 0.95)  # in the corner above the diagonal, where no decay is possible
    plot[1]['Y'].SetRoomAboveMax(0.25).SetNoExponent().SetTitleOffset(1.2)  # a quarter of the frame free above the data; labels with four digits
    plot[1]['Z'].SetTitle("95% CL upper limit on #sigma (pb)").SetRange(3.0e-3, 0.1)
    plot[1].SetLeftMargin(0.13)  # room for the axis title
    pm.AddPlot(plot)

    # a bump hunt: the dijet mass spectrum with a smooth fit, below it the significance of each bin's deviation ----------
    plot = Plot("dijetMass", "searches/resonance", "1d_ratio")
    plot[1].AddData("dijet/spectrum", "searches", "data").SetColor(kBlack).SetMarkerStyle(kFullCircle).SetMarkerSize(0.9)
    plot[1].AddData("dijet/fit", "searches", "<title>").SetLine(kSolid, 3.0, "#d6403a")
    plot[2].AddData("dijet/significance", "searches").SetRangeX(1.5, 6.5).SetDrawOption(hist).SetFill(1001, "#f6c1bb").SetLineColor("#d6403a")  # empty bins above
    # what a signal would look like: excited quarks of two masses on top of the fit, and below the significance each would give
    for mass, color in [(3, "#3a78c2"), (5, "#3f9b45")]:
        plot[1].AddData(f"dijet/sigPlusBkg_{mass}TeV", "searches", f"fit + excited quark, {mass} TeV").SetDrawOption(line).SetLine(kSolid, 3.0, color)
        plot[2].AddData(f"dijet/significance_{mass}TeV", "searches").SetRangeX(0.79 * mass, 1.21 * mass).SetDrawOption(hist).SetLine(kSolid, 3.0, color)  # 3 sigma
    plot[1].AddText(0.37, 0.95, [EXPERIMENT, COLLISIONS + ", 140 fb^{-1}", "|#it{y}*| < 0.6"])
    plot[1].AddLegend(0.37, 0.71)
    plot[1]['Y'].SetLog().SetRange(0.2, 3.0e8)  # room for the legend above the spectrum
    plot[2].SetRefFunc("0")
    plot[2]['Y'].SetRange(-3.5, 4.5).SetTitle("signif.")
    plot[0]['X'].SetRange(1.5, 7.0)
    pm.AddPlot(plot)


def DefineNeutronStarPlots(pm: PlotManager):
    """Neutron stars: equations of state, masses and radii, and a merger seen in gravitational waves and light."""
    eos = [("soft", "#3a78c2"), ("medium", "#3f9b45"), ("stiff", "#d6403a")]

    # three equations of state, pressure against energy density ------------------------------------------------------
    plot = Plot("equationOfState", "neutronStars", "1d")
    for name, color in eos:
        plot[1].AddData(f"structure/eos_{name}", "neutronstars", name).SetDrawOption(line).SetLine(kSolid, 3.0, color)
    plot[1].AddLegend(0.06, 0.93, "polytropes")
    plot[1]['X'].SetLog().SetRange(60.0, 2000.0).SetTitle("energy density #varepsilon (MeV/fm^{3})")
    plot[1]['Y'].SetLog().SetRange(0.3, 2500.0).SetTitle("pressure #it{p} (MeV/fm^{3})")  # the first data would set the range: the stiff one reaches higher
    pm.AddPlot(plot)

    # the mass-radius relations they give, against measurements: a heavy pulsar rules out the soft one ---------------
    plot = Plot("massRadius", "neutronStars", "1d")
    plot[1].AddData("structure/pulsar_J0740", "neutronstars", "J0740 mass").SetDrawOption(band).SetFill(1001, kGray).SetLineColor(kGray).SetLegendEntry(LegendEntry().SetSymbolElements("F"))
    for name, color in eos:
        plot[1].AddData(f"structure/massRadius_{name}", "neutronstars", name).SetDrawOption(line).SetLine(kSolid, 3.0, color)
    plot[1].AddData("structure/nicer_J0030", "neutronstars", "NICER J0030").SetDrawOption(line).SetLine(kSolid, 3.0, "#8752d4")
    plot[1].AddData("structure/nicer_J0740", "neutronstars", "NICER J0740").SetDrawOption(line).SetLine(kSolid, 3.0, "#e8743b")
    plot[1].AddLegend(0.04, 0.95).SetNumColumns(2)
    plot[1]['X'].SetRange(8.0, 16.0).SetTitle("radius (km)")
    plot[1]['Y'].SetRange(-0.2, 3.9).SetTitle("mass (#it{M}_{#odot})")  # room for the legend
    pm.AddPlot(plot)

    # the chirp of the last tenth of a second before the merger: detector data and the template found in it -----------------
    plot = Plot("gwStrain", "neutronStars/merger", "1d_wide")
    plot[1].AddData("merger/strain", "neutronstars", "data (whitened)").SetDrawOption(line).SetLine(kSolid, 1.0, kGray + 1)
    plot[1].AddData("merger/template", "neutronstars", "template, #it{M}_{c} = 1.19 #it{M}_{#odot}").SetDrawOption(line).SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddLegend(0.06, 0.95)
    plot[1]['X'].SetRange(-0.1, 0.01).SetTitle("time from merger (s)")
    plot[1]['Y'].SetRange(-2.5, 3.5).SetTitle("strain (a.u.)")
    pm.AddPlot(plot)

    # the same as a time-frequency map: the frequency sweeps up to the merger --------------------------------------------
    plot = Plot("gwSpectrogram", "neutronStars/merger", "2d")
    plot[1].AddData("merger/spectrogram", "neutronstars").SetDrawOption(colz)
    plot[1].SetPalette(kViridis)
    plot[1]['Y'].SetLog()
    plot[1]['Z'].SetRange(0.0, 25.0)
    pm.AddPlot(plot)

    # the kilonova: the light of the radioactive ejecta, a fast blue and a slow red part -----------------------------
    plot = Plot("kilonova", "neutronStars/merger", "1d")
    plot[1].AddData("merger/bolometric", "neutronstars", "bolometric").SetMarker(kFullCircle, 1.2, kBlack).SetLineColor(kBlack)
    plot[1].AddData("merger/model_blue", "neutronstars", "lanthanide-poor ejecta").SetLine(kSolid, 3.0, "#3a78c2")
    plot[1].AddData("merger/model_red", "neutronstars", "lanthanide-rich ejecta").SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddData("merger/model_total", "neutronstars", "sum").SetLine(kSolid, 3.0, kGray + 2)
    plot[1].AddLegend(0.37, 0.95)
    plot[1]['X'].SetLog().SetRange(0.2, 20.0).SetTitle("time after merger (days)")
    plot[1]['Y'].SetLog().SetRange(1.0, 1000.0).SetTitle("luminosity (10^{40} erg/s)")
    pm.AddPlot(plot)


def DefineBiophysicsPlots(pm: PlotManager):
    """Biophysics: protein structure, single-molecule mechanics and spectroscopy, enzyme kinetics, ion channels."""
    # the Ramachandran plot: where the backbone angles of proteins cluster -------------------------------------------
    plot = Plot("ramachandran", "biophysics", "2d_logz")
    plot[1].AddData("dihedrals", "biophysics").Project2D(("phi", 120, [-180.0, 180.0]), ("psi", 120, [-180.0, 180.0]))
    plot[1].AddText(-95.0, -15.0, "#alpha_{R}").SetUserCoordinates().SetTextColor(kWhite)
    plot[1].AddText(-150.0, 155.0, "#beta").SetUserCoordinates().SetTextColor(kWhite)
    plot[1].AddText(80.0, 30.0, "#alpha_{L}").SetUserCoordinates()
    plot[1].SetPalette(kViridis)
    plot[1]['X'].SetTitle("#varphi (deg)")
    plot[1]['Y'].SetTitle("#psi (deg)")
    plot[1]['Z'].SetTitle("residues")
    pm.AddPlot(plot)

    # stretching a DNA molecule: entropic elasticity, then the overstretching plateau at 65 pN ----------------------
    plot = Plot("dnaStretching", "biophysics", "1d")
    plot[1].AddData("forceExtension", "biophysics", "#lambda-DNA, optical tweezers").SetColor(kBlack)
    plot[1].AddData("wormLikeChain", "biophysics", "worm-like chain, #it{P} = 50 nm").SetDrawOption(line).SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddPoints([16.4, 16.4], [0.0, 100.0], "contour length").SetDrawOption(line).SetLine(kDashed, 3.0, kGray + 2)
    plot[1].AddLegend(0.06, 0.95)
    plot[1]['X'].SetRange(0.0, 32.0).SetTitle("extension (#mum)")
    plot[1]['Y'].SetRange(0.0, 180.0).SetTitle("force (pN)")  # up to the last point, the molecule about to break
    pm.AddPlot(plot)

    # single-molecule FRET: folded and unfolded molecules as two peaks, the fractions from the fit --------------------
    plot = Plot("fretEfficiency", "biophysics", "1d")
    plot[1].AddData("fretEfficiency", "biophysics", "molecules").SetDrawOption(hist).SetLine(kSolid, 3.0, kGray + 2)
    # the two states of the fit as filled areas under the curve of the whole fit
    plot[1].AddData("fretUnfolded", "biophysics", "unfolded, <title>").SetDrawOption(area).SetFill(1001, "#3a78c2", 0.35).SetLineColor("#3a78c2").SetLegendEntry(LegendEntry().SetSymbolElements("F"))
    plot[1].AddData("fretFolded", "biophysics", "folded, <title>").SetDrawOption(area).SetFill(1001, "#d6403a", 0.35).SetLineColor("#d6403a").SetLegendEntry(LegendEntry().SetSymbolElements("F"))
    plot[1].AddData("fretFit", "biophysics", "fit, with donor-only peak").SetLine(kSolid, 3.0, kBlack)
    plot[1].AddLegend(0.06, 0.95)
    plot[1]['Y'].SetRange(0.0, 1300.0)  # room for the legend
    pm.AddPlot(plot)

    # enzyme kinetics: a competitive inhibitor raises K_M and leaves the maximal rate --------------------------------
    plot = Plot("michaelisMenten", "biophysics", "1d")
    for name, label, color in [("noInhibitor", "without inhibitor", "#3a78c2"), ("inhibitor", "with inhibitor", "#d6403a")]:
        plot[1].AddData(f"rate_{name}", "biophysics", label).SetColor(color)
        plot[1].AddData(f"fit_{name}", "biophysics", "<title>").SetLine(kSolid, 3.0, color)
    plot[1].AddLegend(0.06, 0.95)
    plot[1]['X'].SetLog().SetRange(0.5, 1000.0).SetTitle("substrate concentration (#muM)")
    plot[1]['Y'].SetRange(0.0, 10.5).SetTitle("initial rate (#muM/s)")
    pm.AddPlot(plot)

    # a single ion channel opening and closing -----------------------------------------------------------------------
    plot = Plot("ionChannel", "biophysics", "1d_wide")
    plot[1].AddData("current", "biophysics").SetDrawOption(line).SetLine(kSolid, 1.0, "#3a78c2")
    plot[1].AddText(0.06, 0.17, "open")  # below and above the two levels of the trace
    plot[1].AddText(0.06, 0.95, "closed")
    plot[1]['X'].SetRange(0.0, 300.0).SetTitle("time (ms)")
    plot[1]['Y'].SetRange(-8.5, 2.5).SetTitle("current (pA)")
    pm.AddPlot(plot)

    # its open times in logarithmic bins: one exponential is one peak at its time constant ----------------------------
    plot = Plot("dwellTimes", "biophysics", "1d")
    plot[1].AddData("openDwellTimes", "biophysics", "open times").SetColor("#3a78c2")
    plot[1].AddData("fit_openDwellTimes", "biophysics", "<title>").SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddLegend(0.06, 0.95)
    plot[1]['X'].SetLog()
    plot[1]['Y'].SetRange(-20.0, 400.0)
    pm.AddPlot(plot)


def DefineElectronicsPlots(pm: PlotManager):
    """Electronics: threshold scans and tuning of a pixel chip, pulse shapes and frequency response of its front end, eye diagrams of its data link."""
    # threshold scans: the hit efficiency while the injected charge rises, one colour per pixel for the points and their erf fit -----
    plot = Plot("sCurves", "electronics/pixelChip", "1d")
    for pixel, color in [("A", "#3a78c2"), ("B", kBlack), ("C", "#d6403a")]:
        plot[1].AddData(f"pixelChip/scan_{pixel}", "electronics", f"pixel {pixel}: <title>").SetColor(color)
        plot[1].AddData(f"pixelChip/fit_{pixel}", "electronics").SetLine(kSolid, 3.0, color)  # no label: no legend row
    plot[1].AddLegend(0.06, 0.95, "threshold and noise, 50 injections per charge")
    plot[1]['X'].SetRange(0.0, 2000.0).SetNumDivisions(505).SetTitle("injected charge (e^{#minus})")
    plot[1]['Y'].SetRange(0.0, 1.55).SetTitle("hit efficiency")  # room for the legend above the plateau
    pm.AddPlot(plot)

    # the thresholds of all pixels before and after tuning the trim DAC of each pixel; masked pixels left out ---------------
    plot = Plot("thresholdTuning", "electronics/pixelChip", "1d")
    plot[1].AddData("pixelChip/pixels", "electronics", "before tuning").Filter("!masked").Project1D(("thresholdUntuned", 140, [400.0, 1800.0])).SetDrawOption(hist).SetFill(1001, kGray).SetLineColor(kGray + 1)
    plot[1].AddData("pixelChip/pixels", "electronics", "after tuning").Filter("!masked").Project1D(("threshold", 140, [400.0, 1800.0])).SetDrawOption(hist).SetLine(kSolid, 3.0, "#3a78c2")
    plot[1].AddData("pixelChip/fitTuned", "electronics", "<title>").SetLine(kDashed, 3.0, "#d6403a")
    plot[1].AddVerticalLine(1000.0).SetLine(kDotted, 3.0, kGray + 2).SetBehindData()
    plot[1].AddText(0.06, 0.95, ["128 #times 64 pixels", "target 1000 e^{#minus}"])
    plot[1].AddLegend(0.47, 0.95)
    plot[1]['X'].SetRange(550.0, 1500.0).SetNumDivisions(505).SetTitle("threshold (e^{#minus})")
    plot[1]['Y'].SetLog().SetRange(0.5, 1.0e5).SetTitle("pixels per 10 e^{#minus}")  # room for the legend above the peak
    pm.AddPlot(plot)

    # the same as maps of the matrix sharing one colour scale: a weight puts the threshold into the cell of its pixel; the
    # gradient over the rows (the supply voltage drops with the distance from the periphery) is tuned away ------------------
    plot = Plot("thresholdMaps", "electronics/pixelChip", "2d_2x1")
    for pad, (column, label) in enumerate([("thresholdUntuned", "before tuning"), ("threshold", "after tuning")], 1):
        plot[pad].AddData("pixelChip/pixels", "electronics").Filter("!masked").Project2D(("col", 128, [-0.5, 127.5]), ("row", 64, [-0.5, 63.5]), column)
        plot[pad].AddText(0.07, 0.93, label).SetTextColor(kWhite)
    plot[2].AddText(42.0, 12.0, ["masked", "double column"]).SetUserCoordinates().SetTextColor(kWhite)
    plot[2].AddArrow((74.0, 14.0), (85.0, 26.0)).SetLine(kSolid, 3.0, kWhite).SetFill(1001, 10).SetArrowSize(0.02).SetOnTop()  # 10: white (0 leaves the head open)
    plot[0].SetPalette(kViridis)
    plot[0]['X'].SetTitle("column")
    plot[0]['Y'].SetTitle("row")
    plot[0]['Z'].SetRange(600.0, 1500.0).SetNoExponent().SetTitle("threshold (e^{#minus})")
    pm.AddPlot(plot)

    # the shaper output for three charges: the larger pulse crosses the threshold earlier (time walk) and stays above it
    # longer (time over threshold); arrows and lines are shapes: no data, no legend rows ------------------------------------
    plot = Plot("pulseShapes", "electronics/frontEnd", "1d")
    for charge, color in [(2, "#3a78c2"), (5, "#3f9b45"), (10, "#d6403a")]:
        plot[1].AddData(f"frontEnd/pulse_{charge}ke", "electronics", f"{charge}000 e^{{#minus}}").SetDrawOption(line).SetLine(kSolid, 3.0, color)
    plot[1].AddHorizontalLine(25.0).SetLine(kDashed, 3.0, kGray + 2).SetBehindData()
    plot[1].AddText(157.0, 75.0, "threshold").SetUserCoordinates()
    # where the smallest and the largest pulse cross the threshold, measured below the pulses
    plot[1].AddLine((19.0, 25.0), (19.0, -25.0)).SetLine(kDotted, 3.0, "#3a78c2")
    plot[1].AddLine((6.6, 25.0), (6.6, -55.0)).SetLine(kDotted, 3.0, "#d6403a")
    plot[1].AddLine((168.2, 25.0), (168.2, -55.0)).SetLine(kDotted, 3.0, "#d6403a")
    plot[1].AddArrow((6.6, -25.0), (19.0, -25.0)).SetArrowHead("<|>").SetLine(kSolid, 3.0, kBlack).SetFill(1001, kBlack).SetArrowSize(0.012)
    plot[1].AddText(22.0, -13.0, "time walk").SetUserCoordinates()
    plot[1].AddArrow((6.6, -55.0), (168.2, -55.0)).SetArrowHead("<|>").SetLine(kSolid, 3.0, "#d6403a").SetFill(1001, "#d6403a").SetArrowSize(0.012)
    plot[1].AddText(50.0, -62.0, "time over threshold").SetUserCoordinates()
    plot[1].AddLegend(0.56, 0.95, "injected charge")
    plot[1]['X'].SetRange(-10.0, 220.0).SetTitle("time (ns)")
    plot[1]['Y'].SetRange(-100.0, 300.0).SetTitle("shaper output (mV)")
    pm.AddPlot(plot)

    # a Bode plot: gain and phase of the shaper at two peaking times, in two panels sharing the logarithmic frequency axis; the
    # measurement leaves the ideal CR-RC^2 response at high frequencies, where the preamplifier has its pole --------------------
    plot = Plot("bodePlot", "electronics/frontEnd", "1d_wide_1x2")
    for peaking, color in [(25, "#3a78c2"), (100, "#d6403a")]:
        plot[1].AddData(f"frontEnd/gain_{peaking}ns", "electronics", f"peaking time {peaking} ns").SetColor(color).SetMarkerStyle(kFullCircle).SetMarkerSize(0.8)
        plot[1].AddData(f"frontEnd/gainModel_{peaking}ns", "electronics").SetDrawOption(line).SetLine(kSolid, 3.0, color)
        plot[2].AddData(f"frontEnd/phase_{peaking}ns", "electronics").SetColor(color).SetMarkerStyle(kFullCircle).SetMarkerSize(0.8)
        plot[2].AddData(f"frontEnd/phaseModel_{peaking}ns", "electronics").SetDrawOption(line).SetLine(kSolid, 3.0, color)
    plot[1].AddHorizontalLine(-3.0).SetLine(kDashed, 1.0, kGray + 2).SetBehindData()
    plot[1].AddLegend(0.26, 0.35, "points: measured, lines: ideal CR-RC^{2}")
    plot[1]['Y'].SetRange(-110.0, 10.0).SetTitle("gain (dB)")
    plot[2]['Y'].SetRange(-290.0, 120.0).SetNumDivisions(505).SetTitle("phase (deg)")
    plot[0]['X'].SetLog().SetRange(0.01, 1000.0).SetTitle("frequency (MHz)")
    pm.AddPlot(plot)

    # the radiation pattern of an array of four patch antennas, fed in phase and steered by 30 deg with phase steps: polar graphs
    # drawn on a polar grid in place of the axes (x the angle, the front of the array up, y the field strength) ----------------
    plot = Plot("antennaPattern", "electronics/antenna", "1d")
    for name, label, color in [("broadside", "in phase", "#3a78c2"), ("steered30", "steered by 30#circ", "#d6403a")]:
        plot[1].AddData(f"antenna/{name}_model", "electronics").SetDrawOption(line).SetLine(kSolid, 3.0, color)
        plot[1].AddData(f"antenna/{name}", "electronics", label).SetDrawOption(points).SetMarker(kFullCircle, 0.7, color).SetLineColor(color).SetDefinesFrame()
    plot[1].AddLegend(0.02, 0.985).SetPadCoordinates().SetDefaultMarkerSize(1.2)  # in the corner above the grid, which fills the pad
    plot[1].AddText(0.02, 0.125, ["4 patches, #lambda/2 apart", "relative field strength"]).SetPadCoordinates()  # in the corner below the grid
    plot[1]['Y'].SetRange(0.0, 1.1)
    pm.AddPlot(plot)


def DefineTheoryPlots(pm: PlotManager):
    """Theory: QCD (running coupling, parton distributions, lattice thermodynamics), chaos, critical phenomena."""
    # asymptotic freedom: the strong coupling falls with the scale ---------------------------------------------------
    plot = Plot("runningCoupling", "theory", "1d")
    plot[1].AddData("alphaS", "theory", "2-loop QCD, #alpha_{s}(#it{m}_{Z}) = 0.118").SetDrawOption(band).SetFill(1001, "#fbd5a5").SetLineColor("#f28e2b").SetLegendEntry(LegendEntry().SetSymbolElements("F"))
    plot[1].AddData("alphaS_measurements", "theory", "measurements").SetColor(kBlack)
    plot[1].AddLegend(0.19, 0.95)
    plot[1]['X'].SetLog().SetRange(1.0, 3000.0).SetTitle("#it{Q} (GeV)")
    plot[1]['Y'].SetRange(0.03, 0.45).SetTitle("#alpha_{s}(#it{Q})")
    pm.AddPlot(plot)

    # what is inside a proton: parton distributions with their uncertainty bands -------------------------------------
    plot = Plot("partonDistributions", "theory", "1d")
    for name, label, color in [("uv", "#it{x}#it{u}_{v}", "#d6403a"), ("dv", "#it{x}#it{d}_{v}", "#3a78c2"), ("g", "#it{x}#it{g} / 10", "#3f9b45"), ("sea", "#it{x}#it{S} / 10", "#8752d4")]:
        plot[1].AddData(f"pdf_{name}", "theory", label).SetDrawOption(band).SetFill(1001, color, 0.4).SetLineColor(color).SetLegendEntry(LegendEntry().SetSymbolElements("F"))
    plot[1].AddLegend(0.56, 0.95, "#it{Q}^{2} = 10 GeV^{2}")
    plot[1]['X'].SetLog().SetRange(1e-4, 1.0).SetTitle("#it{x}")
    plot[1]['Y'].SetRange(-0.06, 1.2).SetTitle("#it{x}#it{f}(#it{x}, #it{Q}^{2})")
    pm.AddPlot(plot)

    # QCD matter from the lattice: the crossover from hadrons to quarks and gluons -----------------------------------
    plot = Plot("latticeQCD", "theory", "1d")
    plot[1].AddData("crossover", "theory", "#it{T}_{c}").SetDrawOption(boxes_nomarkers).SetFill(1001, kGray).SetLineColor(kGray).SetLegendEntry(LegendEntry().SetSymbolElements("F"))
    for name, label, color in [("energy", "#varepsilon/#it{T}^{4}", "#d6403a"), ("entropy", "3#it{s}/4#it{T}^{3}", "#3a78c2"), ("3p", "3#it{p}/#it{T}^{4}", "#3f9b45")]:
        plot[1].AddData(f"lattice_{name}", "theory", label).SetDrawOption(band).SetFill(1001, color, 0.6).SetLineColor(color).SetLegendEntry(LegendEntry().SetSymbolElements("F"))
    plot[1].AddPoints([130.0, 410.0], [15.62, 15.62], "Stefan-Boltzmann limit").SetDrawOption(line).SetLine(kDashed, 3.0, kBlack)
    plot[1].AddLegend(0.43, 0.37)
    plot[1]['X'].SetRange(130.0, 410.0).SetTitle("#it{T} (MeV)")
    plot[1]['Y'].SetRange(0.0, 17.0)
    plot[1].AcceptHint("untitled-axis")  # the legend names the quantities on the y axis
    pm.AddPlot(plot)

    # the logistic map: period doubling into chaos, with windows of order ---------------------------------------------
    plot = Plot("bifurcation", "theory", "2d_logz")
    plot[1].AddData("bifurcation", "theory").SetDrawOption(col)
    plot[1].SetPalette(kInvertedDarkBodyRadiator)  # light where rarely visited, dark on the stable orbits
    plot[1].AcceptHint("no-colour-scale")  # the shades show where the orbits go, not values to read off
    pm.AddPlot(plot)

    # its Lyapunov exponent: positive where nearby orbits separate -------------------------------------------------
    plot = Plot("lyapunov", "theory", "1d_wide")
    plot[1].AddData("lyapunov", "theory").SetDrawOption(line).SetLine(kSolid, 1.0, "#3a78c2")
    plot[1].SetRefFunc("0").SetLine(kDashed, 3.0, kGray + 1)
    plot[1]['X'].SetRange(2.8, 4.0).SetTitle("#it{r}")
    plot[1]['Y'].SetRange(-2.7, 1.0).SetTitle("Lyapunov exponent #lambda")  # the lowest label clear of the first x label
    pm.AddPlot(plot)

    # the Mandelbrot set, black inside: around it the number of iterations until the orbit escapes, on a log scale --------
    plot = Plot("mandelbrot", "theory", "2d_logz")
    plot[1].AddData("mandelbrot", "theory").SetContours(99)
    plot[1].SetFrameFill(1001, kBlack)  # the empty cells (the set itself) show the frame's fill
    plot[1].SetPalette(kSunset)
    pm.AddPlot(plot)

    # the 2D Ising model: Binder cumulants of all lattice sizes cross at the critical temperature ----------------------
    sizes = [8, 16, 32, 64]
    plot = Plot("binderCumulant", "theory", "1d")
    plot[0].SetDefaultColors([(0.1, 0.3, 0.8, 0.0), (0.8, 0.1, 0.1, 1.0)], None, len(sizes))
    for size in sizes:
        plot[1].AddData(f"binder_L{size}", "theory", f"#it{{L}} = {size}").SetDrawOption(points_line)
    plot[1].AddPoints([2.269, 2.269], [0.0, 0.7], "#it{T}_{c} (Onsager)").SetDrawOption(line).SetLine(kDashed, 3.0, kGray + 2)
    plot[1].AddLegend(0.04, 0.43)
    plot[1]['X'].SetTitle("#it{T} (#it{J}/#it{k}_{B})")
    plot[1]['Y'].SetRange(-0.03, 0.9).SetTitle("#it{U}_{4} = 1 #minus #LT#it{m}^{4}#GT / 3#LT#it{m}^{2}#GT^{2}")  # from below zero: the points at zero stay clear of the axis
    pm.AddPlot(plot)

    # the magnetisation of finite lattices approaches the exact solution ---------------------------------------------
    plot = Plot("isingMagnetisation", "theory", "1d")
    plot[0].SetDefaultColors([(0.1, 0.3, 0.8, 0.0), (0.8, 0.1, 0.1, 1.0)], None, len(sizes))
    for size in sizes:
        plot[1].AddData(f"magnetisation_L{size}", "theory", f"#it{{L}} = {size}")
    plot[1].AddData("onsager", "theory", "Onsager, #it{L} #rightarrow #infty").SetLine(kSolid, 3.0, kBlack)
    plot[1].AddLegend(0.56, 0.95)
    plot[1]['X'].SetRange(1.5, 3.5).SetTitle("#it{T} (#it{J}/#it{k}_{B})")
    plot[1]['Y'].SetRange(-0.03, 1.2).SetTitle("#LT|#it{m}|#GT")  # from below zero: the points at zero stay clear of the axis
    pm.AddPlot(plot)


def DefineOtherSciencePlots(pm: PlotManager):
    """Beyond physics: tables (CSV) from climate science, astronomy and neuroscience."""
    # monthly CO2 with its seasonal cycle, and the trend without it ----------------------------------------------------------
    plot = Plot("co2", "climate", "1d_wide")
    plot[1].AddData("co2", "co2", "monthly mean").Scatter("year", "co2").SetDrawOption(line).SetLine(kSolid, 3.0, "#3a78c2")
    plot[1].AddData("co2", "co2", "seasonal cycle removed").Scatter("year", "deseasonalized").SetDrawOption(line).SetLine(kSolid, 3.0, kBlack)
    plot[1].AddLegend(0.06, 0.86)
    plot[1]['X'].SetRange(1960.0, 2030.0).SetTitle("year")
    plot[1]['Y'].SetTitle("CO_{2} (ppm)")
    pm.AddPlot(plot)

    # yearly global temperature anomalies as bars, warm years red and cold years blue: Filter selects the rows of a table --
    plot = Plot("temperatureAnomaly", "climate", "1d_wide")
    years = ("year", 146, [1879.5, 2025.5])
    plot[1].AddData("temperature", "temperature").Filter("anomaly >= 0").Project1D(years, "anomaly").SetDrawOption(bars).SetFill(1001, "#ec7063").SetLineColor("#ec7063")
    plot[1].AddData("temperature", "temperature").Filter("anomaly < 0").Project1D(years, "anomaly").SetDrawOption(bars).SetFill(1001, "#7aa6dc").SetLineColor("#7aa6dc")
    plot[1].AddData("temperature", "temperature", "11-year mean").Scatter("year", "smoothed").SetDrawOption(line).SetLine(kSolid, 3.0, kBlack)
    plot[1].AddLegend(0.06, 0.86)
    plot[1]['X'].SetRange(1879.5, 2025.5).SetTitle("year")
    plot[1]['Y'].SetRange(-0.7, 1.6).SetTitle("anomaly to 1951-1980 (K)")
    pm.AddPlot(plot)

    # the anomaly by latitude and year from a table with one row per cell: the weight of Project2D puts it into the cell ---
    plot = Plot("warmingByLatitude", "climate", "2d")
    plot[1].AddData("warming", "warming").Project2D(("year", 76, [1949.5, 2025.5]), ("latitude", 36, [-90.0, 90.0]), "anomaly")
    plot[1].SetPalette(kTemperatureMap)
    plot[1]['X'].SetTitle("year")
    plot[1]['Y'].SetTitle("latitude (deg)").SetNumDivisions(506)
    plot[1]['Z'].SetRange(-3.0, 3.0).SetTitle("anomaly to 1960-1970 (K)")
    pm.AddPlot(plot)

    # anomalies on a diverging scale: blue below, white at zero, red above (a gradient of rgb colours and positions on the scale)
    anomalyColors = [("#2166ac", 0.0), ("#67a9cf", 0.3), ("#f7f7f7", 0.5), ("#ef8a62", 0.7), ("#b2182b", 0.85), ("#67001f", 1.0)]

    # the warming of the last decade on a world map: a 2d histogram in degrees drawn with ROOT's Mollweide projection (equal area),
    # Z adds the colour scale; the axes would show the projected coordinates, which are not longitude and latitude inside the map -
    plot = Plot("warmingMap", "climate", "2d_map")
    plot[1].AddData("warmingMap", "climate").SetDrawOption("MOLLWEIDE Z")
    plot[1].SetPalette(anomalyColors, None, 60)
    plot[1].AddText(0.03, 0.95, "2015-2024").SetPadCoordinates()  # in the corner beside the map
    # no axes: without ticks and in white, as ROOT draws transparent lines opaque in png
    plot[1]['X'].SetTitle("").SetLabelSize(0.0).SetTickLength(0.0).SetAxisColor(kWhite)
    plot[1]['Y'].SetTitle("").SetLabelSize(0.0).SetTickLength(0.0).SetAxisColor(kWhite)
    plot[1]['Z'].SetRange(-3.0, 3.0)
    pm.AddPlot(plot)

    # the same map unprojected: drawn as a plain colour map, longitude and latitude are the axes -------------------------------
    plot = Plot("warmingMapLonLat", "climate", "2d_lonlat")
    plot[1].AddData("warmingMap", "climate").SetDrawOption(colz)
    plot[1].SetPalette(anomalyColors, None, 60)
    plot[1]['X'].SetNumDivisions(-6)  # every 60 degrees (negative: exactly these divisions)
    plot[1]['Y'].SetNumDivisions(-6)  # every 30 degrees
    plot[1]['Z'].SetRange(-3.0, 3.0)
    pm.AddPlot(plot)

    # the Arctic, where the warming is strongest: a range on the pad cuts the projection to a part of the sphere -------------
    plot = Plot("arcticWarming", "climate", "2d_map")
    plot[1].AddData("warmingMap", "climate").SetDrawOption("MOLLWEIDE Z")
    plot[1].SetPalette(anomalyColors, None, 60)
    plot[1].AddText(0.03, 0.95, "north of 45#circ, 2015-2024").SetPadCoordinates()
    plot[1]['X'].SetTitle("").SetLabelSize(0.0).SetTickLength(0.0).SetAxisColor(kWhite)
    plot[1]['Y'].SetTitle("").SetLabelSize(0.0).SetTickLength(0.0).SetAxisColor(kWhite).SetRange(45.0, 90.0)
    plot[1]['Z'].SetRange(-3.0, 3.0)
    pm.AddPlot(plot)

    # regions with their own shapes (countries, districts, detector cells) are a TH2Poly: here lightning over Europe on hexagonal cells of land
    plot = Plot("lightningEurope", "climate", "2d_europe")
    plot[1].AddData("lightningEurope", "climate").SetDrawOption(colz)
    plot[1]['Z'].SetLog().SetRange(0.01, 5.0)
    pm.AddPlot(plot)

    # a Hertzsprung-Russell diagram: the density of 15000 stars of a catalogue -------------------------------------------
    plot = Plot("hertzsprungRussell", "astronomy", "2d_logz")
    plot[1].AddData("stars", "stars").Project2D(("bv", 100, [-0.4, 2.0]), ("logL", 100, [-4.0, 4.0]))
    # texts placed in the units of the axes
    plot[1].AddText(0.1, 3.3, "main sequence").SetUserCoordinates()
    plot[1].AddText(1.1, 3.3, "red giants").SetUserCoordinates()
    plot[1].AddText(0.65, -2.9, "white dwarfs").SetUserCoordinates()
    plot[1]['X'].SetTitle("colour index #it{B}#minus#it{V} (mag)")
    plot[1]['Y'].SetTitle("log_{10}(#it{L} / #it{L}_{#odot})")
    plot[1]['Z'].SetTitle("stars")
    pm.AddPlot(plot)

    # the rotation curve of a spiral galaxy: stars and gas alone cannot hold it flat, a dark matter halo does -------------
    plot = Plot("rotationCurve", "astronomy", "1d")
    plot[1].AddData("rotation/measured", "astronomy", "measured (H I, H#alpha)").SetColor(kBlack).SetMarkerStyle(kFullCircle).SetMarkerSize(1.1)
    plot[1].AddData("rotation/total", "astronomy", "total").SetDrawOption(line).SetLine(kSolid, 3.0, kBlack)
    for name, label, color in [("bulge", "bulge", "#e8743b"), ("disk", "stellar disk", "#3a78c2"), ("halo", "dark matter halo", kGray + 2)]:
        plot[1].AddData(f"rotation/{name}", "astronomy", label).SetDrawOption(line).SetLine(kSolid, 3.0, color)
    plot[1].AddLegend(0.06, 0.95).SetNumColumns(2)
    plot[1]['X'].SetRange(0.0, 30.0).SetTitle("radius (kpc)")
    plot[1]['Y'].SetRange(0.0, 300.0).SetTitle("rotation velocity (km/s)")
    pm.AddPlot(plot)

    # the temperature power spectrum of the cosmic microwave background: the acoustic peaks of the early universe ---------
    plot = Plot("cmbPowerSpectrum", "astronomy", "1d_wide")
    plot[1].AddData("cmb/measured", "astronomy", "measured").SetDrawOption(points_xerr).SetMarkerStyle(kFullCircle).SetMarkerSize(0.8).SetColor("#d6403a")
    plot[1].AddData("cmb/model", "astronomy", "#LambdaCDM best fit").SetDrawOption(line).SetLine(kSolid, 3.0, kBlack)
    plot[1].AddLegend(0.69, 0.93)
    plot[1]['X'].SetRange(0.0, 2520.0).SetTitle("multipole #it{l}")
    plot[1]['Y'].SetRange(0.0, 6900.0).SetNoExponent().SetTitle("#it{l}(#it{l}+1)#it{C}_{#it{l}} / 2#pi (#muK^{2})")
    plot[1].SetLeftMargin(0.12)  # room for the axis title
    pm.AddPlot(plot)

    # the gamma-ray sky in galactic coordinates as all-sky maps show it: an Aitoff projection with the centre of the Milky Way in
    # the middle, the disk along the equator, the Fermi bubbles above and below the centre ---------------------------------------
    plot = Plot("gammaRaySky", "astronomy", "2d_map")
    plot[1].AddData("sky/gammaRays", "astronomy").SetDrawOption("AITOFF Z")
    plot[1].AddText(0.03, 0.95, "#it{E} > 1 GeV").SetPadCoordinates()
    # no axes: without ticks and in white, as ROOT draws transparent lines opaque in png
    plot[1]['X'].SetTitle("").SetLabelSize(0.0).SetTickLength(0.0).SetAxisColor(kWhite)
    plot[1]['Y'].SetTitle("").SetLabelSize(0.0).SetTickLength(0.0).SetAxisColor(kWhite)
    plot[1]['Z'].SetLog()
    pm.AddPlot(plot)

    # a spike raster of 40 trials and the firing rate below it: the neuron answers the stimulus at 0 ms ------------------
    plot = Plot("spikeRaster", "neuroscience", "1d_wide_1x2")
    plot[1].AddData("spikes", "spikes").Scatter("time", "trial").SetDrawOption(points).SetColor(kBlack).SetMarkerStyle(kFullDotLarge).SetMarkerSize(1.0)
    plot[1]['Y'].SetRange(0.0, 41.0).SetTitle("trial")
    # 40 trials and 50 ms bins: the counts times 1 / (40 x 0.05 s) are spikes per second
    plot[2].AddData("spikes", "spikes").Project1D(("time", 30, [-500.0, 1000.0])).Scale(0.5).SetDrawOption(hist).SetFill(1001, "#b9d3ee").SetLineColor("#3a78c2")
    plot[2]['Y'].SetTitle("rate (spikes/s)")
    plot[0]['X'].SetRange(-500.0, 1000.0).SetTitle("time after stimulus (ms)")
    pm.AddPlot(plot)

    # a train of action potentials in the Hodgkin-Huxley model while a current is injected, the current below ------------
    plot = Plot("actionPotentials", "neuroscience", "1d_wide_1x2")
    plot[1].AddData("membrane", "membrane").Scatter("time", "voltage").SetDrawOption(line).SetLine(kSolid, 3.0, "#3a78c2")
    plot[1]['Y'].SetRange(-85.0, 55.0).SetTitle("membrane voltage (mV)")
    plot[2].AddData("membrane", "membrane").Scatter("time", "current").SetDrawOption(line).SetLine(kSolid, 3.0, "#d6403a")
    plot[2]['Y'].SetRange(-2.8, 13.0).SetTitle("#it{I} (#muA/cm^{2})")
    plot[0]['X'].SetRange(0.0, 100.0).SetTitle("time (ms)")
    pm.AddPlot(plot)

    # the orientation tuning curve of a visual cortex neuron, with the von Mises function it was drawn from --------------
    plot = Plot("orientationTuning", "neuroscience", "1d")
    plot[1].AddData("tuning", "tuning", "20 trials per orientation").Scatter("orientation", "rate", "0", "rate_err").SetColor(kBlack).SetMarkerStyle(kFullCircle).SetMarkerSize(1.2)
    plot[1].AddFunction("2 + 38*exp(2.5*(cos(2*(x - 60)*TMath::DegToRad()) - 1))", "von Mises, peak at 60#circ").SetRangeX(0.0, 180.0).SetLine(kSolid, 3.0, "#d6403a")
    plot[1].AddLegend(0.37, 0.93)
    plot[1]['X'].SetRange(0.0, 180.0).SetNumDivisions(504).SetTitle("grating orientation (deg)")
    plot[1]['Y'].SetRange(0.0, 55.0).SetTitle("firing rate (spikes/s)")
    pm.AddPlot(plot)


def DefineAnimations(pm: PlotManager):
    """Animations: one plot per frame, in a group of its own; mode gif+ writes all plots it is given as one animated gif."""
    # a camera flight around a lego plot: the same plot seen from 36 angles ---------------------------------------------
    # plot animations/legoRotation .+ gif+8++ makes them one gif, 8 centiseconds per frame, looping endlessly
    # the axes change sides while the view turns, so the base plot leaves the same room on both sides
    view3d = PlotManager.MakeBasePlot("1d", PanelLayout().SetMargins(60.0, 150.0, 190.0, 190.0))
    view3d.SetName("1d_3dview")
    pm.AddBasePlot(view3d)
    for phi in range(5, 360, 10):  # never looking exactly along an axis, where its labels would pile up
        plot = Plot(f"phi{phi}", "animations/legoRotation", "1d_3dview")
        plot[1].AddData("ptVsMult", "data").RebinXY(4, 2).SetDrawOption(lego_col)
        plot[1].SetView(35.0, phi)
        plot[1]['Y'].SetNumDivisions(505)
        plot[1]['Z'].SetLog()
        pm.AddPlot(plot)

    # a TPC read out continuously, in end view and side view: tracks appear with their collision and disappear as their
    # electrons drift to the endcaps (2.58 cm/us, the drifted position from a Define); Profile2D colours the cells by the mean age
    # of their clusters, so that each collision has its own colour
    # plot animations/tpcDrift .+ gif+20++ makes them one gif, 0.2 s per frame (10 us of drift), looping endlessly
    for time in range(0, 200, 10):
        plot = Plot(f"t{time:03d}us", "animations/tpcDrift", "2d_2x1")
        for pad, (horizontal, title) in enumerate([("x", "#it{x} (cm)"), ("zNow", "#it{z} (cm)")], 1):
            plot[pad].AddData("clusters", "tpc").Define("age", f"{time} - t0").Define("zNow", "z + (z > 0 ? 2.58 : -2.58) * age").Filter("age >= 0 && abs(zNow) < 250").Profile2D((horizontal, 250, [-250.0, 250.0]), ("y", 250, [-250.0, 250.0]), "age")
            plot[pad].SetFrameFill(1001, kBlack)
            plot[pad]['X'].SetTitle(title)
        for r in [84.85, 246.4]:  # the readout chambers: 18 sectors of 20 deg between these radii
            plot[1].AddEllipse((0.0, 0.0), r, r).SetLine(kSolid, 1.0, kGray + 1).SetFillStyle(0).SetBehindData()
        for sector in range(18):
            angle = sector * 20.0 * math.pi / 180.0
            plot[1].AddLine((84.85 * math.cos(angle), 84.85 * math.sin(angle)), (246.4 * math.cos(angle), 246.4 * math.sin(angle))).SetLine(kSolid, 1.0, kGray + 1).SetBehindData()
        plot[2].AddVerticalLine(0.0).SetLine(kDashed, 1.0, kGray + 1).SetBehindData()  # the central electrode: the drift starts here
        plot[1].AddText(0.05, 0.95, "end view").SetTextColor(kWhite)
        plot[2].AddText(0.05, 0.95, ["side view", f"#it{{t}} = {time} #mus"]).SetTextColor(kWhite)
        plot[0].SetPalette(kRainBow)
        plot[0]['X'].SetNumDivisions(505)
        plot[0]['Y'].SetTitle("#it{y} (cm)")
        plot[0]['Z'].SetRange(0.0, 97.0).SetTitle("time since the collision (#mus)")  # fixed: the frames differ only in the data
        pm.AddPlot(plot)

    # the same in one sector: sector 0 (0 to 20 deg, z > 0) in its own coordinates, across the sector and along the radius,
    # binned in the pad rows of its chambers (variable bin edges, the gaps between the chambers empty) and in 6 mm across;
    # the inner chamber and the three stacks of the outer chamber are black polygons behind the data, the rest of the frame stays clear
    # plot animations/tpcSector .+ gif+20++ makes them one gif, 0.2 s per frame (10 us of drift), looping endlessly
    pm.AddBasePlot(PlotManager.MakeBasePlot("2d_tall"))
    tan10 = math.tan(10.0 * math.pi / 180.0)  # half the opening angle of a sector
    chambers = [(84.85, 63, 0.75), (134.7, 34, 1.0), (170.8, 30, 1.2), (208.9, 25, 1.5)]  # first radius (cm), pad rows, row length (cm)
    rowEdges = []
    for start, nRows, length in chambers:
        rowEdges += [start + row * length for row in range(nRows + 1)]
    for time in range(0, 200, 10):
        plot = Plot(f"t{time:03d}us", "animations/tpcSector", "2d_tall")
        clusters = plot[1].AddData("clusters", "tpc").Define("age", f"{time} - t0").Define("zNow", "z + 2.58 * age").Filter("age >= 0 && z > 0 && zNow < 250")
        clusters.Define("phi", "atan2(y, x)").Filter("phi >= 0 && phi < 20 * TMath::DegToRad()")  # in the sector
        clusters.Define("radial", "hypot(x, y) * cos(phi - 10 * TMath::DegToRad())").Define("across", "hypot(x, y) * sin(phi - 10 * TMath::DegToRad())")
        clusters.Profile2D(("across", 150, [-45.0, 45.0]), ("radial", rowEdges), "age")
        for start, nRows, length in chambers:
            low, high = start, start + nRows * length
            plot[1].AddPolygon([(-tan10 * low, low), (tan10 * low, low), (tan10 * high, high), (-tan10 * high, high)]).SetFill(1001, kBlack).SetLineColor(kBlack).SetBehindData()
        plot[1].AddText(0.02, 0.23, ["TPC", "sector 0", f"#it{{t}} = {time} #mus"])
        plot[1].SetPalette(kRainBow)
        plot[1]['X'].SetTitle("across the sector (cm)")
        plot[1]['Y'].SetRange(80.0, 250.0).SetTitle("radius (cm)")
        plot[1]['Z'].SetRange(0.0, 97.0).SetTitle("time since the collision (#mus)")
        pm.AddPlot(plot)

    # the spectrum class by class, against all classes together: it gets harder with the multiplicity ---------------
    # plot animations/multiplicityClasses .+ gif+60++ makes them one gif, 0.6 s per frame, looping endlessly
    for low in range(1, 60, 4):
        high = low + 3
        plot = Plot(f"nch{low}", "animations/multiplicityClasses", "1d_ratio")
        plot[1].AddData("ptVsMult", "data", f"{low} #leq #it{{N}}_{{ch}} #leq {high}").ProjectY(low, high, True).Normalize().SetColor("#d6403a").SetRangeX(0.0, 2.6)
        plot[1].AddData("ptVsMult", "data", "all #it{N}_{ch}").ProjectY(1, 60, True).Normalize().SetDrawOption(hist_open).SetLine(kSolid, 3.0, kBlack)
        plot[1].AddLegend(0.56, 0.92)
        plot[1].AddText(0.06, 0.92, [EXPERIMENT, COLLISIONS])
        plot[1]['Y'].SetLog().SetRange(1e-5, 3.0).SetTitle("normalised counts")
        plot[2].AddRatio(["ptVsMult", "data"], ["ptVsMult"]).Numer().ProjectY(low, high, True).Denom().ProjectY(1, 60, True).Both().Normalize().Result().SetRangeX(0.0, 2.6).SetColor("#d6403a")
        plot[2]['Y'].SetLog().SetRange(0.05, 60.0).SetTitle("class / all")
        plot[0]['X'].SetRange(0.0, 2.6)  # fixed ranges: the frames differ only in the data
        pm.AddPlot(plot)

    # the Higgs peak growing out of the background while the data come in: each frame takes the events up to a luminosity -----
    # plot animations/higgsDiscovery .+ gif+40++ makes them one gif, 0.4 s per frame, looping endlessly
    for lumi in range(20, 150, 10):
        plot = Plot(f"lumi{lumi:03d}", "animations/higgsDiscovery", "1d")
        plot[1].AddData("diphoton", "timeline", "data").Filter(f"lumi < {lumi}").Project1D(("mass", 60, [100.0, 160.0])).SetColor(kBlack).SetMarkerStyle(kFullCircle).SetMarkerSize(1.0)
        background = f"{lumi / 140.0 * 5350.0:g} * exp(-(x - 100) / 22)"  # the shape the background was drawn from, per GeV
        plot[1].AddFunction(f"{background} + {lumi / 140.0 * 1400.0:g} * TMath::Gaus(x, 125, 1.7, true)", "signal + background").SetLine(kSolid, 3.0, "#d6403a")
        plot[1].AddFunction(background, "background").SetLine(kDashed, 3.0, "#3a78c2")
        plot[1].AddText(0.37, 0.93, [EXPERIMENT, f"#sqrt{{#it{{s}}}} = 13.6 TeV, {lumi} fb^{{-1}}", "H #rightarrow #gamma#gamma"])
        plot[1].AddLegend(0.37, 0.65)
        plot[1]['X'].SetTitle("#it{m}_{#gamma#gamma} (GeV)")
        plot[1]['Y'].SetRange(-300.0, 6500.0).SetTitle("events / GeV")
        plot[1].AcceptHint("empty-headroom")  # one range for all frames of the animation
        pm.AddPlot(plot)

    # an eye diagram: the waveform of a serial link cut into pieces of two bits, laid on top of each other; the receiver needs the eye
    # open around the mask (a polygon in the units of the axes); it closes with the length of the cable, which smears each bit into the
    # next ones ---------------------------------------------------------------------------------------------------------------
    # plot animations/eyeClosing .+ gif+50++ makes them one gif, 0.5 s per frame, looping endlessly
    for length in range(1, 11):
        plot = Plot(f"cable{length:02d}m", "animations/eyeClosing", "2d_logz")
        plot[1].AddData(f"link/eye_{length}m", "electronics").SetDrawOption(colz)
        plot[1].AddPolygon([(0.3, 0.0), (0.4, 80.0), (0.6, 80.0), (0.7, 0.0), (0.6, -80.0), (0.4, -80.0)]).SetFill(3354, "#ec7063").SetLine(kSolid, 3.0, "#ec7063")
        plot[1].AddText(0.06, 0.95, f"2.56 Gb/s, PRBS7, {length} m cable").SetTextColor(kWhite)
        plot[1].SetFrameFill(1001, kBlack)  # dark like the screen of an oscilloscope
        plot[1].SetPalette(kBird)
        plot[1]['X'].SetNumDivisions(505)
        plot[1]['Z'].SetRange(1.0, 2.0e3)  # fixed: the frames differ only in the data
        pm.AddPlot(plot)


def main():
    pm = PlotManager("PROJECT_NAME")
    # own messages in the style of SciRooPlot: logger.print (always shown),
    # logger.info, logger.log, logger.hint, logger.debug, logger.warning, logger.error (shown depending on `srp verbosity`)
    logger.info(f"Defining the example plots in {SRC_DIR}")
    DefineDataSources(pm)
    DefineBasePlots(pm)
    DefineHiggsPlots(pm)
    DefineSpectraPlots(pm)
    DefineDetectorPlots(pm)
    DefineCollisionPlots(pm)
    DefineQCDPlots(pm)
    DefineHeavyIonPlots(pm)
    DefineMLPlots(pm)
    DefineMedicalPlots(pm)
    DefineAtomicPlots(pm)
    DefineAcceleratorPlots(pm)
    DefineNuclearPlots(pm)
    DefineSearchPlots(pm)
    DefineNeutronStarPlots(pm)
    DefineBiophysicsPlots(pm)
    DefineElectronicsPlots(pm)
    DefineTheoryPlots(pm)
    DefineOtherSciencePlots(pm)
    DefineAnimations(pm)
    # the default colours of the data with their names and indices (`plot overview colors`; `srp colorwheel` shows all)
    pm.AddColorOverview("colors", "overview")
    # a non-zero exit code makes plot stop instead of drawing the definitions saved before
    if not pm.SaveProject():
        sys.exit(1)


if __name__ == "__main__":
    main()

from SciRooPlot import *  # pyright: ignore[reportWildcardImportFromLibrary]
import ROOT

# The figures of the slides (docs/slides/plots). To make them again, run in the root folder of the repository:
#   srp add slides docs/slides/DefineSlidePlots.py /tmp/slides
#   SCIROOPLOT_PROJECT=slides plot '.+' '.+' png
#   mogrify -path docs/slides/plots -resize 560x560 -colors 128 /tmp/slides/*/*.png

EXAMPLE = "${SCIROOPLOT_DATA_DIR}/ExampleData"


def DefineFirstFigure(pm: PlotManager):
    """The plot of the slide "From Code to Figure", with the code shown there."""
    plot = Plot("ptSpectrum", "spectra", "1d")
    plot[1].AddData("ptSpec", "data", "data").SetMarker(kFullCircle, 1.0, kBlack)
    plot[1].AddData("ptSpec", "mc", "simulation").SetDrawOption(hist_open).SetLine(kSolid, 3.0, kRed + 1)
    plot[1]['X'].SetTitle("#it{p}_{T} (GeV/#it{c})").SetLog()
    plot[1]['Y'].SetLog()
    plot[1].AddLegend()
    plot[1].AddText(["My Experiment", "pp, #sqrt{#it{s}} = 13.6 TeV"])
    pm.AddPlot(plot)


def DefineLayouts(pm: PlotManager):
    """One plot per shipped base plot shown on the slide "Base Plots"."""
    for name in ["1d", "1d_ratio", "1d_wide", "1d_2x1", "1d_2x2", "2d"]:
        pm.AddBasePlot(PlotManager.MakeBasePlot(name))
    colors = [kBlack, kP10Blue, kP10Red, kP10Violet]
    for name, pads in [("1d", 1), ("1d_wide", 1), ("1d_ratio", 1), ("1d_2x1", 2), ("1d_2x2", 4)]:
        plot = Plot("layout_" + name, "layouts", name)
        for pad in range(1, pads + 1):
            plot[pad].AddData("peak", "shapes").SetDrawOption(points).SetColor(colors[pad - 1])
            plot[pad]['Y'].SetRange(0.0, 110.0).SetTitle("#it{y}")
            plot[pad]['X'].SetTitle("#it{x}")
        if name.endswith("_ratio"):
            plot[2].AddRatio(["peak", "shapes"], ["smooth", "shapes"]).SetColor(kBlack)
            plot[2]['Y'].SetRange(0.5, 1.5).SetTitle("ratio")
            plot[2]['X'].SetTitle("#it{x}")
        pm.AddPlot(plot)
    plot = Plot("layout_2d", "layouts", "2d")
    plot[1].AddData("map", "shapes").SetDrawOption(colz)
    plot[1]['X'].SetTitle("#it{x}")
    plot[1]['Y'].SetTitle("#it{y}")
    pm.AddPlot(plot)


def DefineLooks(pm: PlotManager):
    """The same histogram with one drawing option each, and the two kinds of default colours."""
    for name in ["points", "hist", "curve", "area", "band", "boxes"]:
        plot = Plot("option_" + name, "looks", "1d")
        data = plot[1].AddData("peak", "shapes").SetDrawOption(globals()[name]).SetColor(kAzure + 2)
        if name in ("area", "band", "boxes"):
            data.SetFill(1001, kAzure + 2, 0.35)
        plot[1]['Y'].SetRange(0.0, 110.0).SetTitle("")
        plot[1]['X'].SetTitle("")
        pm.AddPlot(plot)
    rainbow = [(0.0, 0.0, 1.0, 0.0), (0.0, 1.0, 1.0, 0.25), (0.0, 1.0, 0.0, 0.5), (1.0, 1.0, 0.0, 0.75), (1.0, 0.0, 0.0, 1.0)]
    for name, count in [("list", 3), ("gradient", 9)]:
        plot = Plot("colors_" + name, "looks", "1d")
        if name == "list":
            plot[1].SetDefaultColors([kBlue, kRed, kGreen + 2]).SetDefaultMarkerStyles([kFullCircle, kOpenSquare])
        else:
            plot[1].SetDefaultColors(rainbow)
        for i in range(count):
            data = plot[1].AddData(f"step{i}" if name == "gradient" else f"level{i}", "shapes")
            data.SetDrawOption(points if name == "list" else hist)
        plot[1]['Y'].SetRange(0.0, 110.0).SetTitle("")
        plot[1]['X'].SetTitle("")
        pm.AddPlot(plot)


def DefineShapes(pm: PlotManager):
    """Histograms with a peak on a falling background: whole counts scattered around it, and the expectation itself."""
    random = ROOT.TRandom3(1)
    shapes = []

    def spectrum(name, scale, scatter, bins=16):
        f = ROOT.TF1("f", f"{scale}*(70*exp(-x/3.2)+60*exp(-0.5*((x-4.5)/0.7)^2)+5)", 0.0, 8.0)
        h = ROOT.TH1D(name, "", bins, 0.0, 8.0)
        for i in range(1, bins + 1):
            mean = f.Eval(h.GetBinCenter(i))
            h.SetBinContent(i, random.Poisson(mean) if scatter else mean)
            h.SetBinError(i, h.GetBinContent(i) ** 0.5 if scatter else 0.0)
        shapes.append(h)

    spectrum("peak", 1.0, True)
    spectrum("smooth", 1.0, False)
    for i in range(3):
        spectrum(f"level{i}", 1.0 - 0.3 * i, True)
    for i in range(9):
        spectrum(f"step{i}", 1.0 - 0.1 * i, False, 80)
    g = ROOT.TF2("g", "exp(-0.5*((x-3)^2+(y-3)^2)/1.5)+0.7*exp(-0.5*((x-6)^2+(y-5)^2)/0.8)", 0.0, 8.0, 0.0, 8.0)
    m = ROOT.TH2D("map", "", 32, 0.0, 8.0, 32, 0.0, 8.0)
    for i in range(1, 33):
        for j in range(1, 33):
            m.SetBinContent(i, j, 100.0 * g.Eval(m.GetXaxis().GetBinCenter(i), m.GetYaxis().GetBinCenter(j)))
    shapes.append(m)
    pm.AddDataSource("shapes", shapes)


def main():
    pm = PlotManager("slides")
    pm.AddDataSource("data", EXAMPLE + "/spectra.root:data")
    pm.AddDataSource("mc", EXAMPLE + "/spectra.root:mc")
    DefineShapes(pm)
    DefineLayouts(pm)
    DefineFirstFigure(pm)
    DefineLooks(pm)
    pm.SaveProject()


if __name__ == "__main__":
    main()

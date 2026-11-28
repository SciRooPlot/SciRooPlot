from SciRooPlot import *  # pyright: ignore[reportWildcardImportFromLibrary]
import math
import random

import ROOT

# Plots shown on the web page: the steps of the tour and one small plot per drawing option alias.
# Rendered by build-site.sh with `plot '.+' '.+' png`.

EXAMPLE = "${SCIROOPLOT_DATA_DIR}/ExampleData"

ALIASES_1D = ["points", "points_xerr", "points_endcaps", "points_xerr_endcaps", "points_line", "points_text", "points_arrows",
              "line", "curve", "curve_clipped", "hist", "hist_open", "hist_clipped", "hist_open_clipped", "bars", "hbars",
              "area", "area_smooth", "band", "band_smooth", "boxes", "boxes_nomarkers", "brackets", "text"]
ALIASES_2D = ["col", "colz", "col_clamped", "colz_clamped", "colz_text", "box", "text", "lego", "lego_col", "lego_colz", "lego_noborders", "surf", "surf_col", "surf_colz",
              "surf_fill", "surf_fillz", "surf_contours", "surf_shaded", "col_polar", "colz_polar", "lego_polar", "lego_col_polar",
              "surf_polar", "surf_col_polar", "cont", "cont_col", "cont_colz", "cont_fill", "cont_fillz",
              "cont_smooth", "cont_smoothz", "candle", "candle_minmax", "candle_mean", "candle_notched", "candle_points",
              "candle_scatter", "candle_meanline", "violin", "violin_minmax"]
ALIASES_FUNC = ["points", "line", "curve", "area", "area_smooth"]
ALIASES_3D = ["box", "col", "colz", "iso"]
ALIASES_2D_FUNC = [a for a in ALIASES_2D if a not in ("box", "text", "colz_text") and not a.startswith(("candle", "violin"))]
ALIASES_2D_GRAPH = ALIASES_2D_FUNC + ["triangles", "triangles_wire", "triangles_col", "triangles_colz", "triangles_fill", "triangles_fillz",
                                      "points", "points_col", "points_colz", "line"]
POLAR_FUNC = "(1+0.6*cos(2*x))*exp(-(y-1.5)*(y-1.5))"  # x the angle, y the radius: two lobes on a ring
VIEWS = [(30, 30), (35, 225), (60, 30), (10, 300)]  # (theta, phi) of the viewing angle demo; keep in sync with VIEW_ANGLES in template.html


def DefineTour(pm: PlotManager):
    pm.AddDataSource("data", EXAMPLE + "/spectra.root:data")
    pm.AddDataSource("mc", EXAMPLE + "/spectra.root:mc")

    plot = Plot("function", "tour", "1d")
    plot[1].AddFunction("sin(x)/x", "sin(#it{x})/#it{x}")
    plot[1].AddLegend(top_right)
    plot[1]['X'].SetTitle("#it{x}").SetRange(0.1, 20.0)
    plot[1]['Y'].SetRange(-0.3, 1.1)
    pm.AddPlot(plot)

    plot = Plot("data", "tour", "1d")
    plot[1].AddData("ptSpec", "data", "data")
    pm.AddPlot(plot)

    plot = Plot("style", "tour", "1d")
    plot[1].AddData("ptSpec", "data", "data").SetMarker(kFullCircle, 1.0, kBlack)
    plot[1].AddData("ptSpec", "mc", "simulation").SetDrawOption(hist_open).SetLine(kDotted, 3.0, kMagenta + 2)
    pm.AddPlot(plot)

    plot = Plot("axes", "tour", "1d")
    plot[1].AddData("ptSpec", "data", "data").SetMarker(kFullCircle, 1.0, kBlack)
    plot[1].AddData("ptSpec", "mc", "simulation").SetDrawOption(hist_open).SetLine(kDotted, 3.0, kMagenta + 2)
    plot[1]['X'].SetLog().SetTitle("#it{p}_{T} (GeV/#it{c})")
    plot[1]['Y'].SetLog()
    pm.AddPlot(plot)

    plot = Plot("legend", "tour", "1d")
    plot[1].AddData("ptSpec", "data", "data").SetMarker(kFullCircle, 1.0, kBlack)
    plot[1].AddData("ptSpec", "mc", "simulation").SetDrawOption(hist_open).SetLine(kDotted, 3.0, kMagenta + 2)
    plot[1]['X'].SetLog().SetTitle("#it{p}_{T} (GeV/#it{c})")
    plot[1]['Y'].SetLog()
    plot[1].AddLegend()
    plot[1].AddText(["My Experiment", "pp, #sqrt{#it{s}} = 13.6 TeV"])
    pm.AddPlot(plot)

    plot = Plot("ratio", "tour", "1d_ratio")
    plot[1].AddData("ptSpec", "data", "data").SetMarker(kFullCircle, 1.0, kBlack)
    plot[1].AddData("ptSpec", "mc", "simulation").SetDrawOption(hist_open).SetLine(kDotted, 3.0, kMagenta + 2)
    plot[1]['Y'].SetLog()
    plot[1].AddLegend()
    plot[1].AddText(["My Experiment", "pp, #sqrt{#it{s}} = 13.6 TeV"])
    plot[2].AddRatio(["ptSpec", "data"], ["ptSpec", "mc"])
    plot[2]['Y'].SetTitle("data / sim.").SetRange(0.7, 1.3)
    plot[0]['X'].SetLog().SetRange(0.15, 15.0).SetTitle("#it{p}_{T} (GeV/#it{c})")
    pm.AddPlot(plot)


def DefineGallery(pm: PlotManager):
    rng = random.Random(4)
    # one spectrum for all 1D kinds: a peak on a falling background, as histogram, as graph (the bin centres) and as function;
    # the frame leaves room beside the bins, so that the outer edges of the steps (hist vs. hist_open) do not hide in the frame
    frameX = (-0.5, 8.5)
    peak = "55*exp(-x/3.2)+45*exp(-0.5*((x-4.5)/0.7)^2)"
    spectrum = ROOT.TF1("spectrum", peak, 0.0, 8.0)
    h = ROOT.TH1D("h", "", 16, 0.0, 8.0)
    bins = range(1, h.GetNbinsX() + 1)
    for i in bins:  # whole counts with their sqrt(N) errors
        h.SetBinContent(i, round(spectrum.Eval(h.GetBinCenter(i))))
        h.SetBinError(i, math.sqrt(h.GetBinContent(i)))
    pm.AddDataSource("hist", h)
    pm.AddDataSource("graph", graph("g", [h.GetBinCenter(i) for i in bins], [h.GetBinContent(i) for i in bins],
                                    [0.5 * h.GetBinWidth(i) for i in bins], [h.GetBinError(i) for i in bins]))
    for alias in ALIASES_1D:
        for kind in ["hist", "graph"]:
            name = "h" if kind == "hist" else "g"
            clipped = alias.endswith("_clipped")
            if clipped:
                # ROOT moves what lies beyond a log frame onto its edge (on a linear axis both look the same): the alias without
                # _clipped above runs along the edges where the peak and the tail leave the frame, the clipped one below has no line there
                plot = Plot(alias, PanelLayout([[Panel(1.0, 0.5)], [Panel(1.0, 0.5)]]))
                plot.SetGroup("gallery/" + kind)
                for pad, shown in [(1, alias.removesuffix("_clipped")), (2, alias)]:
                    plot[pad].AddData(name, kind).SetDrawOption(globals()[shown]).SetColor(kAzure + 2)
                    plot[pad].AddText(0.19, 0.45, shown)  # below the dip, clear of the outer edge of the first bin
                    plot[pad]['Y'].SetLog().SetRange(7.5, 35.0).SetTitle("")
                plot[0]['X'].SetRange(*frameX).SetTitle("")
                pm.AddPlot(plot)
                continue
            plot = Plot(alias, "gallery/" + kind, "1d")
            data = plot[1].AddData(name, kind).SetDrawOption(globals()[alias]).SetColor(kAzure + 2).SetFill(1001, kAzure + 2)
            if alias != "points_arrows":  # the arrowheads are filled with the fill colour: transparent ones are hardly visible
                data.SetFillAlpha(0.35)
            if alias in ("text", "points_text"):
                data.SetTextFormat("g")
                plot[1]['Y'].SetRoomAboveMax(0.12)  # the value of the highest bin stays inside the frame
            plot[1]['X'].SetTitle("")
            plot[1]['Y'].SetTitle("")
            if alias != "hbars":  # (the bins of hbars go up the y axis)
                plot[1]['X'].SetRange(*frameX)
                plot[1]['Y'].SetMinRange(0.0)  # counts: bars, areas and steps start at zero
            pm.AddPlot(plot)
    pm.AddDataSource("heavyion", EXAMPLE + "/heavyion.root")
    # a two-particle correlation for the 2D aliases, filled with its expectation (smooth, no empty cells): the jet peak at the
    # origin, the away-side ridge at pi and the flow modulation over the pair acceptance, which falls off with the distance in eta
    ridge = ROOT.TH2D("ridge", "", 32, -1.6, 1.6, 36, -0.5 * math.pi, 1.5 * math.pi)
    ridge.GetZaxis().SetTitle("#it{C}(#Delta#eta, #Delta#varphi)")
    for i in range(1, 33):
        for j in range(1, 37):
            eta, phi = ridge.GetXaxis().GetBinCenter(i), ridge.GetYaxis().GetBinCenter(j)
            acceptance = 1.0 - abs(eta) / 5.0
            flow = 1.0 + 0.12 * math.cos(2.0 * phi) + 0.04 * math.cos(3.0 * phi)
            jet = 0.5 * math.exp(-0.5 * (eta * eta + phi * phi) / 0.4 ** 2)
            away = 0.25 * math.exp(-0.5 * (phi - math.pi) ** 2 / 0.6 ** 2)
            ridge.SetBinContent(i, j, acceptance * (flow + away) + jet)
    # skewed distributions with a mean and width growing from bin to bin for the candle and violin aliases
    spread = ROOT.TH2D("spread", "", 6, 0.5, 6.5, 70, 0.0, 3.5)
    for i in range(1, 7):
        for j in range(1, 71):
            spread.SetBinContent(i, j, round(400.0 * ROOT.TMath.GammaDist(spread.GetYaxis().GetBinCenter(j), 4.0 + 1.2 * i, 0.0, 0.12)))  # whole counts: no endless tails
    pm.AddDataSource("hist2d", [ridge, spread])
    # aliases without a palette are drawn in the colours of the 1D gallery
    plain = ("box", "cont", "lego", "lego_noborders", "surf", "surf_shaded", "lego_polar", "surf_polar", "candle", "violin")
    for alias in ALIASES_2D:
        candle = alias.startswith(("candle", "violin"))
        polar = alias.endswith("_polar")
        plot = Plot(alias, "gallery/hist2d", "1d" if candle else "2d")
        if polar:  # the azimuthal map of the example project: angle phi - Psi2, radius pT
            data = plot[1].AddData("flow/azimuthalMap", "heavyion").SetDrawOption(globals()[alias])
        else:
            data = plot[1].AddData("spread" if candle else "ridge", "hist2d").SetDrawOption(globals()[alias])
        if alias in ("text", "colz_text", "box"):  # few large cells, with the mean of the fine cells: readable numbers
            data.RebinXY(4, 6).Scale(1.0 / 24.0)
            if alias != "box":
                data.SetTextFormat(".2f")
        elif alias.startswith("lego") and not polar:
            data.RebinXY(2, 2).Scale(0.25)  # fewer, wider columns with the mean of the fine cells
        if alias.endswith("_clamped"):  # a minimum above the lowest contents: they are drawn in the lowest colour instead of left out
            plot[1]['Z'].SetMinRange(1.0)
        if alias.startswith(plain):
            if candle:
                data.SetColor(kAzure + 2).SetFill(1001, kAzure + 2).SetFillAlpha(0.35)
            else:
                data.SetColor(kAzure + 3).SetFillColor(kAzure - 9)
        if alias.startswith(("lego", "surf")):
            plot[1].SetView(35.0, 225.0)
            plot[1]['Z'].SetTitle("")  # no axis titles in the gallery, as for x and y
            if polar:
                plot[1]['Z'].SetRange(0.6, 1.4)  # the yields relative to their ring: the modulation, not bars from zero
        plot[1]['X'].SetTitle("")
        plot[1]['Y'].SetTitle("")
        pm.AddPlot(plot)
    for alias in ALIASES_FUNC:
        plot = Plot(alias, "gallery/func", "1d")
        plot[1].AddFunction(peak).SetRangeX(0.0, 8.0).SetDrawOption(globals()[alias]).SetColor(kAzure + 2).SetFill(1001, kAzure + 2).SetFillAlpha(0.35)
        plot[1]['X'].SetRange(*frameX).SetTitle("")
        plot[1]['Y'].SetMinRange(0.0).SetTitle("")
        pm.AddPlot(plot)
    # a 2d graph: points scattered over a peak
    graph2d = ROOT.TGraph2D(150)
    graph2d.SetName("g2d")
    for i in range(150):
        px, py = rng.uniform(-2.0, 2.0), rng.uniform(-2.0, 2.0)
        graph2d.SetPoint(i, px, py, 10.0 * (2.718281828 ** (-(px * px + py * py) / 2.0)))
    # the same kind of points in polar coordinates (x the angle, y the radius), for the polar aliases
    polarFunc = ROOT.TF2("polarFunc", POLAR_FUNC, 0.0, 2.0 * ROOT.TMath.Pi(), 0.0, 3.0)
    graph2dPolar = ROOT.TGraph2D()
    graph2dPolar.SetName("g2dPolar")
    for i in range(25):  # a grid including both ends of the angle: the interpolation does not wrap around
        for j in range(13):
            angle, radius = i * 2.0 * ROOT.TMath.Pi() / 24, j * 0.25
            graph2dPolar.AddPoint(angle, radius, polarFunc.Eval(angle, radius))
    pm.AddDataSource("graph2d", graph2d)
    pm.AddDataSource("graph2dPolar", graph2dPolar)
    is3d = ("lego", "surf", "triangles", "points", "line")
    for alias in ALIASES_2D_GRAPH:
        plot = Plot(alias, "gallery/graph2d", "2d")
        data = plot[1].AddData("g2dPolar", "graph2dPolar") if alias.endswith("_polar") else plot[1].AddData("g2d", "graph2d")
        data.SetDrawOption(globals()[alias])
        if alias.startswith(is3d):
            plot[1].SetView(35.0, 225.0)
        if alias == "line":  # the polyline through the points: thin, as the edges of the other 3D views
            data.SetLineWidth(1.0)
        if alias == "triangles":  # painted in the fill colour with edges in the line colour: light, so that the edges show
            data.SetFill(kFSolid, kAzure - 9).SetLineColor(kAzure + 3)
        plot[1]['X'].SetTitle("")
        plot[1]['Y'].SetTitle("")
        pm.AddPlot(plot)
    for alias in ALIASES_2D_FUNC:
        plot = Plot(alias, "gallery/func2d", "2d")
        if alias.endswith("_polar"):
            data = plot[1].AddFunction(POLAR_FUNC).SetRangeX(0.0, 2.0 * ROOT.TMath.Pi()).SetRangeY(0.0, 3.0).SetDrawOption(globals()[alias])
        else:
            data = plot[1].AddFunction("exp(-(x*x+y*y)/2)").SetRangeX(-2.0, 2.0).SetRangeY(-2.0, 2.0).SetDrawOption(globals()[alias])
        if alias.startswith(is3d):
            plot[1].SetView(35.0, 225.0)
        plot[1]['X'].SetTitle("")
        plot[1]['Y'].SetTitle("")
        pm.AddPlot(plot)
    # a 3d histogram: a blob of points around the centre
    hist3d = ROOT.TH3D("h3d", "", 12, -3.0, 3.0, 12, -3.0, 3.0, 12, -3.0, 3.0)
    for _ in range(20000):
        hist3d.Fill(rng.gauss(0.0, 1.0), rng.gauss(0.0, 1.0), rng.gauss(0.0, 1.0))
    pm.AddDataSource("hist3d", hist3d)
    for alias in ALIASES_3D:
        plot = Plot(alias, "gallery/hist3d", "2d")
        plot[1].AddData("h3d", "hist3d").SetDrawOption(globals()[alias])
        plot[1].SetView(35.0, 225.0)
        for axis in "XYZ":
            plot[1][axis].SetTitle("")
        pm.AddPlot(plot)
    # a 3d function: a torus, the surface f = 0 (faces in a light fill colour, the mesh in the data colour)
    torus = ROOT.TF3("torus", "pow(sqrt(x*x+y*y)-1.2,2)+z*z-0.16", -2.0, 2.0, -2.0, 2.0, -1.0, 1.0)
    pm.AddDataSource("func3d", torus)
    plot = Plot("iso", "gallery/func3d", "2d")
    plot[1].AddData("torus", "func3d").SetDrawOption(iso).SetColor(kAzure + 3).SetFillColor(kAzure - 9)
    plot[1].SetView(35.0, 225.0)
    for axis in "XYZ":
        plot[1][axis].SetTitle("")
    pm.AddPlot(plot)
    # the viewing angles of 3D drawings (Pad::SetView), shown below the 2D tabs of the gallery: one 3D drawing per kind of data
    for theta, phi in VIEWS:
        for kind in ["hist2d", "graph2d", "func2d"]:
            plot = Plot(f"{kind}_{theta}_{phi}", "gallery/view", "2d")
            if kind == "hist2d":
                plot[1].AddData("ridge", "hist2d").RebinXY(2, 2).Scale(0.25).SetDrawOption(lego_col)
            elif kind == "graph2d":
                plot[1].AddData("g2d", "graph2d").SetDrawOption(triangles_col)
            else:
                plot[1].AddFunction("exp(-(x*x+y*y)/2)").SetRangeX(-2.0, 2.0).SetRangeY(-2.0, 2.0).SetDrawOption(surf_col)
            plot[1].SetView(float(theta), float(phi))
            plot[1]['Z'].SetTitle("")
            plot[1]['X'].SetTitle("")
            plot[1]['Y'].SetTitle("")
            pm.AddPlot(plot)


def main():
    pm = PlotManager("site")
    DefineTour(pm)
    DefineGallery(pm)
    for name in ["1d", "1d_ratio", "2d"]:
        pm.AddBasePlot(PlotManager.MakeBasePlot(name))
    pm.SaveProject()


if __name__ == "__main__":
    main()

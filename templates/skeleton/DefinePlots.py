from SciRooPlot import *  # pyright: ignore[reportWildcardImportFromLibrary]
from pathlib import Path
import sys

SRC_DIR = str(Path(__file__).resolve().parent) + "/"

# Plots are created with `plot <group> <name> [mode]`, e.g. `plot myGroup myFirstPlot pdf`.
# A project with many commented examples (and example data) is created with `srp example-py <project>`.


def DefineDataSources(pm: PlotManager):
    # pm.AddDataSource("myData", "/path/to/file.root")                     # whole file
    # pm.AddDataSource("myList", "/path/to/file.root:dir/list")            # directory or TList inside the file
    # pm.AddDataSource("merged", ["/path/to/a.root", "/path/to/b.root"]).CombineInputs()  # several files read together (without CombineInputs: the first that holds the data)
    # pm.AddDataSource("table", "/path/to/table.csv")                      # trees and tables work the same way
    # pm.AddDataSource("local", SRC_DIR + "../rel/path/to/file.root")      # relative to this file
    pass


def DefineBasePlots(pm: PlotManager):
    """Base plots: layouts that the plots build upon (third argument of the Plot constructor).
    The name describes the layout: <type>[_wide|_tall][_<columns>x<rows>][_ratio][_gap] with type 1d or 2d
    (see PlotManager.MakeBasePlot for all of them and for how they are made with PanelLayout)."""
    pm.AddBasePlot(PlotManager.MakeBasePlot("1d"))
    pm.AddBasePlot(PlotManager.MakeBasePlot("1d_ratio"))
    pm.AddBasePlot(PlotManager.MakeBasePlot("2d"))


def DefinePlots(pm: PlotManager):
    # -----------------------------------------------------------------------------------
    plot = Plot("myFirstPlot", "myGroup", "1d")
    plot[1].AddFunction("sin(x)/x", "sin(#it{x})/#it{x}")
    # plot[1].AddData("histName", "myData", "label").SetColor(kRed + 1)
    # plot[1].AddData("dir/histName", "myData").Normalize().SetDrawOption(hist)
    # plot[1].AddData("treeName", "myData").Project1D(("pt", 100, [0.0, 10.0])).Filter("abs(eta) < 0.8")
    # plot[1].AddRatio(["numerator", "myData"], ["denominator", "myData"]).SetCorrelated()
    plot[1].AddLegend(0.56, 0.93)  # upper left corner as fractions of the frame, or AddLegend() to place it automatically
    # plot[1].AddText(["My Experiment", "13.6 TeV"])
    plot[1]['X'].SetTitle("#it{x}").SetRange(0.1, 20.0)
    plot[1]['Y'].SetTitle("#it{y}").SetRange(-0.3, 1.1)  # or e.g. .SetLog()
    pm.AddPlot(plot)
    # -----------------------------------------------------------------------------------


def main():
    pm = PlotManager("PROJECT_NAME")
    # own messages in the style of SciRooPlot: logger.print (always shown),
    # logger.info, logger.log, logger.hint, logger.debug, logger.warning, logger.error (shown depending on `srp verbosity`)
    # logger.info(f"Defining the plots in {SRC_DIR}")
    DefineDataSources(pm)
    DefineBasePlots(pm)
    DefinePlots(pm)
    # a non-zero exit code makes plot stop instead of drawing the definitions saved before
    if not pm.SaveProject():
        sys.exit(1)


if __name__ == "__main__":
    main()

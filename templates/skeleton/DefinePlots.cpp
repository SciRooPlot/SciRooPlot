#include "SciRooPlot/Logger.h"
#include "SciRooPlot/PlotManager.h"

#include <filesystem>
#include <string>
#include <vector>
#define SRC_DIR std::filesystem::absolute(__FILE__).parent_path().string() + "/"

using std::string;
using std::vector;
using namespace SciRooPlot;
using Data = Plot::Pad::Data;
using LegendEntry = Plot::Pad::LegendEntry;
using StatsBox = Plot::Pad::StatsBox;

// Plots are created with `plot <group> <name> [mode]`, e.g. `plot myGroup myFirstPlot pdf`.
// A project with many commented examples (and example data) is created with `srp example-cpp <project>`.

void DefineDataSources(PlotManager& pm)
{
  // pm.AddDataSource("myData", "/path/to/file.root");                     // whole file
  // pm.AddDataSource("myList", "/path/to/file.root:dir/list");            // directory or TList inside the file
  // pm.AddDataSource("merged", {"/path/to/a.root", "/path/to/b.root"}).CombineInputs();  // several files read together (without CombineInputs: the first that holds the data)
  // pm.AddDataSource("table", "/path/to/table.csv");                      // trees and tables work the same way
  // pm.AddDataSource("local", SRC_DIR + "../rel/path/to/file.root");      // relative to this file
}

// Base plots: layouts that the plots build upon (third argument of the Plot constructor).
// The name describes the layout: <type>[_wide|_tall][_<columns>x<rows>][_ratio][_gap] with type 1d or 2d
// (see PlotManager::MakeBasePlot for all of them and for how they are made with PanelLayout).
void DefineBasePlots(PlotManager& pm)
{
  pm.AddBasePlot(PlotManager::MakeBasePlot("1d"));
  pm.AddBasePlot(PlotManager::MakeBasePlot("1d_ratio"));
  pm.AddBasePlot(PlotManager::MakeBasePlot("2d"));
}

void DefinePlots(PlotManager& pm)
{
  {  // -----------------------------------------------------------------------------------
    Plot plot("myFirstPlot", "myGroup", "1d");
    plot[1].AddFunction("sin(x)/x", "sin(#it{x})/#it{x}");
    // plot[1].AddData("histName", "myData", "label").SetColor(kRed + 1);
    // plot[1].AddData("dir/histName", "myData").Normalize().SetDrawOption(hist);
    // plot[1].AddData("treeName", "myData").Project1D({"pt", 100, {0.0, 10.0}}).Filter("abs(eta) < 0.8");
    // plot[1].AddRatio({"numerator", "myData"}, {"denominator", "myData"}).SetCorrelated();
    plot[1].AddLegend(0.56, 0.93);  // upper left corner as fractions of the frame, or AddLegend() to place it automatically
    // plot[1].AddText({"My Experiment", "13.6 TeV"});
    plot[1]['X'].SetTitle("#it{x}").SetRange(0.1, 20.0);
    plot[1]['Y'].SetTitle("#it{y}").SetRange(-0.3, 1.1);  // or e.g. .SetLog()
    pm.AddPlot(plot);
  }  // -----------------------------------------------------------------------------------
}

int main(int argc, char* argv[])
{
  PlotManager pm("PROJECT_NAME");
  // own messages in the style of SciRooPlot (Logger.h): logger::print (always shown),
  // logger::info, logger::log, logger::hint, logger::debug, logger::warning, logger::error (shown depending on `srp verbosity`)
  // logger::info("Defining the plots in {}", SRC_DIR);
  DefineDataSources(pm);
  DefineBasePlots(pm);
  DefinePlots(pm);
  // a non-zero exit code makes plot stop instead of drawing the definitions saved before
  return pm.SaveProject() ? 0 : 1;
}

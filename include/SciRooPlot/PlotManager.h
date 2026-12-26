/*
 ******************************************************************************************
 * --------------------------------------- SciRooPlot -------------------------------------
 * Copyright (c) 2019-2026 Mario Krüger
 * Contact: mario.kruger@cern.ch
 * For a full list of contributors please see CONTRIBUTORS.md.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation in version 3 (or later) of the License.
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 * The GNU General Public License can be found here: <https://www.gnu.org/licenses/>.
 ******************************************************************************************
 */

#ifndef INCLUDE_SCIROOPLOT_PLOTMANAGER_H_
#define INCLUDE_SCIROOPLOT_PLOTMANAGER_H_

#include "SciRooPlot/PanelLayout.h"
#include "SciRooPlot/Plot.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

class TObject;

namespace SciRooPlot
{

//**************************************************************************************************
/**
 * Proportions of the panels that PlotManager::MakeBasePlot arranges, in units of the standard panel.
 */
//**************************************************************************************************
class BasePlotShape
{
 public:
  BasePlotShape& SetAspectRatio(double_t ratio);   // longer by shorter side of _wide and _tall panels (default: 1.618)
  BasePlotShape& SetRatioHeight(double_t height);  // height of the ratio panels, 1 is a standard panel (default: 0.37)

 private:
  friend class PlotManager;
  double_t mAspectRatio{1.618};
  double_t mRatioHeight{0.37};
};

//**************************************************************************************************
/**
 * The central object of a program: it holds the data sources and plots, saves them for the command plot and can make the plots itself.
 */
//**************************************************************************************************
class PlotManager
{
 public:
  explicit PlotManager(const std::string& projectName = "");  // name of the project given to srp; without one nothing is saved to a project

  ~PlotManager();
  PlotManager(const PlotManager& other) = delete;
  PlotManager(PlotManager&&) = delete;
  PlotManager& operator=(const PlotManager& other) = delete;
  PlotManager& operator=(PlotManager&& other) = delete;

  bool SaveProject() const;  // saves data sources and plots for the command plot, at the end of the program; false if something could not be saved

  class DataSource;  // what AddDataSource returns, to merge its inputs (see below)
  DataSource AddDataSource(const std::string& dataSource, const std::vector<std::string>& inputs, bool replace = false);
  DataSource AddDataSource(const std::string& dataSource, std::initializer_list<std::string> inputs, bool replace = false);
  // file, folder or wildcard, also a part of a file: "file.root:folder"; replace: removes what was added before instead of adding to it
  DataSource AddDataSource(const std::string& dataSource, const std::string& input, bool replace = false);
  DataSource AddDataSource(const std::string& dataSource, const std::vector<TObject*>& inputs, bool replace = false);  // copies of these ROOT objects, a named list or directory becomes a folder
  DataSource AddDataSource(const std::string& dataSource, std::initializer_list<TObject*> inputs, bool replace = false);
  DataSource AddDataSource(const std::string& dataSource, TObject* input, bool replace = false);  // copy of a ROOT object, a named list or directory becomes a folder

  bool SaveDataSources(const std::optional<std::string>& file = {}) const;                  // default file: that of the project
  void LoadDataSources(const std::optional<std::string>& file = {}, bool replace = false);  // default file: that of the project; replace: removes what was added before instead of adding to it
  std::vector<std::string> ExpandInputs(const std::string& dataSource) const;               // files read for a data source, with folders and wildcards replaced by what they stand for

  void AddPlot(Plot plot);          // needs a group; replaces a plot of the same name and group
  void AddBasePlot(Plot basePlot);  // layout and defaults that plots build on, by its name
  // base plots that look alike: text sizes, distances and line widths are the same in every panel of every layout; the name describes the panels:
  // <type>[_wide|_tall][_<columns>x<rows>][_ratio][_gap], with type 1d, or 2d with room for a colour scale; _wide, _tall: longer panels; a grid of panels sharing their axes; _ratio: a ratio panel below
  // each (only 1d); _gap: space between the panels, each with its own axes; e.g. 1d_ratio, 2d, 1d_wide, 1d_2x1_ratio; pads are numbered row by row;
  // a 2d grid without gaps has one colour scale for all panels, in a pad after the first row (2d_2x2: panels 1, 2, 4, 5);
  // sizes: other text sizes, margins, ..., e.g. PanelLayout().SetTextSize(24) (its panels are not used); shape: other proportions
  static Plot MakeBasePlot(const std::string& name = "1d", const PanelLayout& sizes = PanelLayout(), const BasePlotShape& shape = BasePlotShape());
  void AddColorOverview(const std::string& name, const std::string& group, const std::vector<color_t>& colors = {});  // plot showing these colours with their numbers (default: those the data get)
  void AddColorOverview(const std::string& name, const std::string& group, std::initializer_list<color_t> colors) { AddColorOverview(name, group, std::vector<color_t>(colors)); }
  void AddColorOverview(const std::string& name, const std::string& group, const std::string& basePlot, uint8_t padID = 1);  // plot showing the default colours of this base plot

  // name and group: regular expressions; default file: that of the project
  bool SavePlots(const std::string& name = ".+", const std::string& group = ".+", const std::optional<std::string>& file = {}) const;
  bool LoadPlots(const std::string& name = ".+", const std::string& group = ".+", const std::optional<std::string>& file = {});  // name and group: regular expressions; default file: that of the project
  // mode of the command plot, e.g. "show" or "pdf"; name and group: regular expressions; false if a plot could not be made
  bool GeneratePlots(const std::string& mode = "show", const std::string& name = ".+", const std::string& group = ".+");
  void ListPlots() const;      // prints name, group and description of the plots added
  void ClearDataBuffer();      // forgets the data read, to free memory or read it again
  void ClearCanvasRegistry();  // forgets the plots made, so that they are not written again in mode root+

  // settings of the project, checked and completed by srp set; changing one makes plot run the program again

  bool Setting(const std::string& name, bool defaultValue, const std::string& description = "");      // switch set with srp set <project> <name> on or off, otherwise the default
  int Setting(const std::string& name, int defaultValue, const std::string& description = "");        // number set with srp set <project> <name> <value>, otherwise the default
  double Setting(const std::string& name, double defaultValue, const std::string& description = "");  // number set with srp set <project> <name> <value>, otherwise the default
  // text set with srp set <project> <name> <value>, otherwise the default; choices: the only values allowed
  std::string Setting(const std::string& name, const std::string& defaultValue, const std::string& description = "", const std::vector<std::string>& choices = {});
  // text set with srp set <project> <name> <value>, otherwise the default; choices: the only values allowed
  std::string Setting(const std::string& name, const char* defaultValue, const std::string& description = "", const std::vector<std::string>& choices = {});

  // two choices in the place of the description would be taken as the begin and end of a text: Setting(name, defaultValue, description, choices)
  std::string Setting(const std::string& name, const std::string& defaultValue, std::initializer_list<const char*> choices) = delete;
  std::string Setting(const std::string& name, const char* defaultValue, std::initializer_list<const char*> choices) = delete;

  void SetOutputDirectory(const std::string& path);   // folder the plots are saved in
  void SetDataRootFile(const std::string& fileName);  // name of the ROOT file written in mode data (default: "Data.root")

 private:
  // for Show of the Python module: the plot as png, scale times its size in pixels (empty if it cannot be made), or in a window, without
  // adding it; and the plot of the data given instead of one, made in a manager that is empty before
  friend struct PlotDisplay;
  std::string MakePicture(const Plot& plot, double_t scale);
  bool ShowWindow(const Plot& plot);
  Plot PlotOfData(PlotManager& manager, const std::vector<TObject*>& data, const std::string& layout) const;

  class Impl;           // the state and the work of the manager (src/PlotManagerImpl.h)
  class DataReader;     // its data sources and the reading of their data (src/DataReader.h)
  class OutputWriter;   // its output files (src/OutputWriter.h)
  class WindowBrowser;  // its windows in modes show and spread (src/WindowBrowser.h)
  std::unique_ptr<Impl> mImpl;
};

//**************************************************************************************************
/**
 * A data source as AddDataSource returns it: pm.AddDataSource("data", "run*.root").MergeInputs().
 */
//**************************************************************************************************
class PlotManager::DataSource
{
 public:
  // reads the inputs as if hadd had merged them, instead of only the first input holding the data: trees are chained, rows of tables appended,
  // histograms, profiles and efficiencies added (counts, not normalised ones); graphs and functions still come from the first input
  DataSource& MergeInputs(bool merge = true);

 private:
  friend class PlotManager;
  DataSource(PlotManager& manager, const std::string& name) : mManager(&manager), mName(name) {}
  PlotManager* mManager;
  std::string mName;
};

namespace detail
{
// The layout of the public classes (their sizes and alignments) as the code including these headers sees it. Code compiled against other
// headers than the library it is linked to (one target rebuilt, another not) reads the members at the wrong places and crashes:
// LibraryLayout() is the value the library was compiled with, to compare with this one.
constexpr std::size_t HeaderLayout()
{
  std::size_t layout = 0;
  for (const std::size_t value :
       {sizeof(PlotManager), alignof(PlotManager), sizeof(PlotManager::DataSource), sizeof(BasePlotShape), sizeof(Plot), alignof(Plot), sizeof(Plot::Pad), sizeof(Plot::Pad::Data),
        sizeof(Plot::Pad::Ratio), sizeof(Plot::Pad::Axis), sizeof(Plot::Pad::LegendEntry), sizeof(Plot::Pad::TextBox), sizeof(Plot::Pad::ImageBox),
        sizeof(Plot::Pad::StatsBox), sizeof(Plot::Pad::LegendBox), sizeof(Plot::Pad::Shape), sizeof(Panel), sizeof(PanelLayout)}) {
    layout = layout * 1000003 + value;
  }
  return layout;
}
std::size_t LibraryLayout();
}  // end namespace detail

}  // end namespace SciRooPlot
#endif  // INCLUDE_SCIROOPLOT_PLOTMANAGER_H_

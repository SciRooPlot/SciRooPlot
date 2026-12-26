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
  BasePlotShape& SetAspectRatio(double_t ratio);   // 1.618: width / height of _wide panels, height / width of _tall ones
  BasePlotShape& SetRatioHeight(double_t height);  // 0.37: height of the ratio panels (the same under every kind of panel)

 private:
  friend class PlotManager;
  double_t mAspectRatio{1.618};
  double_t mRatioHeight{0.37};
};

//**************************************************************************************************
/**
 * Central manager class.
 */
//**************************************************************************************************
class PlotManager
{
 public:
  explicit PlotManager(const std::string& projectName = "");

  ~PlotManager();
  PlotManager(const PlotManager& other) = delete;
  PlotManager(PlotManager&&) = delete;
  PlotManager& operator=(const PlotManager& other) = delete;
  PlotManager& operator=(PlotManager&& other) = delete;

  // the save functions return false if something could not be saved (reported as an error)
  bool SaveProject() const;

  class DataSource;  // what AddDataSource returns, to merge its inputs (see below)
  // create or append to a dataSource; replace = true defines it anew (existing entries and MergeInputs are cleared first)
  DataSource AddDataSource(const std::string& dataSource, const std::vector<std::string>& inputs, bool replace = false);
  DataSource AddDataSource(const std::string& dataSource, std::initializer_list<std::string> inputs, bool replace = false);
  DataSource AddDataSource(const std::string& dataSource, const std::string& input, bool replace = false);
  // in-memory objects are copied into the project: a named list or a directory becomes a folder of the dataSource,
  // the contents of a nameless list or of a file are added directly
  DataSource AddDataSource(const std::string& dataSource, const std::vector<TObject*>& inputs, bool replace = false);
  DataSource AddDataSource(const std::string& dataSource, std::initializer_list<TObject*> inputs, bool replace = false);
  DataSource AddDataSource(const std::string& dataSource, TObject* input, bool replace = false);

  bool SaveDataSources(const std::optional<std::string>& file = {}) const;
  void LoadDataSources(const std::optional<std::string>& file = {}, bool replace = false);
  // the inputs of a data source as they are read: wildcards, directories and folder patterns expanded, each input once (srp print)
  std::vector<std::string> ExpandInputs(const std::string& dataSource) const;

  void AddPlot(Plot plot);
  void AddBasePlot(Plot basePlot);
  // Base plots with consistent layout among them: text sizes, tick lengths, distances, line widths and marker sizes are the
  // same in every panel (see PanelLayout.h), so that plots of different layouts look alike. The name describes the layout:
  //   <type>[_wide|_tall][_<columns>x<rows>][_ratio][_gap]
  // type 1d (plain panels) or 2d (panels with colour scale); wide/tall panels (golden ratio unless shape says otherwise); a grid of main panels
  // (default 1x1) that share their axes; below each main panel a ratio panel (a line at 1); gaps between the panels (own axes).
  // E.g. 1d, 1d_ratio, 2d, 1d_wide, 1d_2x1, 1d_3x1, 1d_2x1_ratio, 1d_2x2, 2d_2x1, 1d_2x1_gap. Pads are numbered row by row.
  // Ratio panels exist only for 1d. A 2d grid without gaps shares one colour scale, in a ColorScale() cell after the panels of the first row (2d_2x2: panels 1, 2, 4, 5).
  // The code of this function is the reference for defining further layouts with PanelLayout.
  // Other lengths are taken from sizes (its panels are not used): text and title sizes, tick lengths, margins, line width and
  // marker size in pixels of the plot, e.g. MakeBasePlot("1d_ratio", PanelLayout().SetTextSize(24).SetTitleSize(30)).
  // They are converted for every pad, so they stay equal in all panels; changing the text size of single pads afterwards does not.
  // Other proportions are taken from shape, e.g. MakeBasePlot("1d_wide_ratio", PanelLayout(), BasePlotShape().SetAspectRatio(4. / 3.).SetRatioHeight(0.3)).
  static Plot MakeBasePlot(const std::string& name = "1d", const PanelLayout& sizes = PanelLayout(), const BasePlotShape& shape = BasePlotShape());
  void AddColorOverview(const std::string& name, const std::string& group, const std::vector<color_t>& colors = {});
  void AddColorOverview(const std::string& name, const std::string& group, std::initializer_list<color_t> colors) { AddColorOverview(name, group, std::vector<color_t>(colors)); }
  void AddColorOverview(const std::string& name, const std::string& group, const std::string& basePlot, uint8_t padID = 1);

  bool SavePlots(const std::string& name = ".+", const std::string& group = ".+", const std::optional<std::string>& file = {}) const;
  bool LoadPlots(const std::string& name = ".+", const std::string& group = ".+", const std::optional<std::string>& file = {});
  bool GeneratePlots(const std::string& mode = "show", const std::string& name = ".+", const std::string& group = ".+");
  void ListPlots() const;
  void ClearDataBuffer();
  void ClearCanvasRegistry();

  // A setting of the project: declared here, it is set on the command line (srp set <project> <name> <value>, which checks the value
  // and tab-completes names, on/off and choices) and returned, otherwise its default. Changing it makes plot run the program again.
  // bool: a switch set on or off; choices restrict a text setting to these values.
  bool Setting(const std::string& name, bool defaultValue, const std::string& description = "");
  int Setting(const std::string& name, int defaultValue, const std::string& description = "");
  double Setting(const std::string& name, double defaultValue, const std::string& description = "");
  std::string Setting(const std::string& name, const std::string& defaultValue, const std::string& description = "", const std::vector<std::string>& choices = {});
  std::string Setting(const std::string& name, const char* defaultValue, const std::string& description = "", const std::vector<std::string>& choices = {});

  // two choices in the place of the description would be taken as the begin and end of a text: Setting(name, defaultValue, description, choices)
  std::string Setting(const std::string& name, const std::string& defaultValue, std::initializer_list<const char*> choices) = delete;
  std::string Setting(const std::string& name, const char* defaultValue, std::initializer_list<const char*> choices) = delete;

  void SetOutputDirectory(const std::string& path);
  // name of the ROOT file written to the output directory in mode data (the input data)
  void SetDataRootFile(const std::string& fileName);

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
  // Data is read from the first input holding it; merged, it is read as if hadd had merged the inputs (nothing is written), from all of
  // them holding it at the same path: trees are chained, the rows of tables appended, histograms, profiles and efficiencies added
  // (counts, not normalised histograms); graphs and functions are those of the first input. Set for the data source as a whole, also
  // for inputs added to it later.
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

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

#ifndef SRC_PLOTMANAGERIMPL_H_
#define SRC_PLOTMANAGERIMPL_H_

#include "SciRooPlot/PlotManager.h"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "DataReader.h"
#include "OutputWriter.h"
#include "PlotPainter.h"
#include "WindowBrowser.h"

class TCanvas;
class TObject;
class TVirtualPad;

namespace SciRooPlot
{
class PlotPainter;

//**************************************************************************************************
/**
 * The state and the work of PlotManager, kept out of its public header.
 */
//**************************************************************************************************
class PlotManager::Impl
{
 public:
  explicit Impl(const std::string& projectName);
  ~Impl() = default;
  Impl(const Impl& other) = delete;
  Impl& operator=(const Impl& other) = delete;

  // the public functions of PlotManager (documented there)
  bool SaveProject() const;
  void AddPlot(Plot plot);
  void AddBasePlot(Plot basePlot);
  void AddColorOverview(const std::string& name, const std::string& group, const std::vector<color_t>& colors = {});
  void AddColorOverview(const std::string& name, const std::string& group, std::initializer_list<color_t> colors) { AddColorOverview(name, group, std::vector<color_t>(colors)); }
  void AddColorOverview(const std::string& name, const std::string& group, const std::string& basePlot, uint8_t padID = 1);
  bool SavePlots(const std::string& name = ".+", const std::string& group = ".+", const std::optional<std::string>& file = {}) const;
  bool LoadPlots(const std::string& name = ".+", const std::string& group = ".+", const std::optional<std::string>& file = {});
  bool GeneratePlots(const std::string& mode = "show", const std::string& name = ".+", const std::string& group = ".+");
  void ListPlots() const;
  void ClearCanvasRegistry();
  bool Setting(const std::string& name, bool defaultValue, const std::string& description = "");
  int Setting(const std::string& name, int defaultValue, const std::string& description = "");
  double Setting(const std::string& name, double defaultValue, const std::string& description = "");
  std::string Setting(const std::string& name, const std::string& defaultValue, const std::string& description = "", const std::vector<std::string>& choices = {});
  std::string Setting(const std::string& name, const char* defaultValue, const std::string& description = "", const std::vector<std::string>& choices = {});

 private:
  friend class PlotManager;
  friend class WindowBrowser;
  friend class OutputWriter;
  std::string DeclareSetting(const std::string& name, const std::string& type, const std::string& defaultValue, const std::string& description, const std::vector<std::string>& choices);
  std::optional<Plot> FullPlot(const Plot& plot);
  void WarnReshaped(const Plot& basePlot, const Plot& plot);
  bool GeneratePlot(Plot& plot, const plot_mode_t& mode, std::shared_ptr<TCanvas>* repainted = nullptr);
  std::unique_ptr<TCanvas> Paint(PlotPainter& painter, Plot& toPaint);
  std::unique_ptr<TCanvas> ApplySharedAxes(PlotPainter& painter, Plot& fullPlot, const std::map<char, std::vector<Plot::shared_group_t>>& sharedAxes);
  // the pad in which the range of an axis of a pad is set: pads sharing the axis have one range, the first of them setting it decides
  static uint8_t RangeSetter(const Plot& fullPlot, const std::map<char, std::vector<Plot::shared_group_t>>& sharedAxes, uint8_t padID, char axisLabel);
  Plot* FindBasePlot(const std::string& name);
  void LogCreated(const Plot& plot) const;
  bool ReportHints(bool painted) const;
  bool mPaintedAny{};  // a plot of the run was painted (hints were worked out)
  // the run report (SCIROOPLOT_REPORT): the messages of the run, and a plot made in it with the pads it shows and the file written
  std::vector<logger::detail::reported_message_t> mReportedMessages;
  struct reported_plot_t {
    std::string label;
    std::string name;
    std::string group;
    std::string file;
    std::string pads;
  };
  std::vector<reported_plot_t> mReportedPlots;
  bool WriteReport(bool ok) const;                                           // ok: the run made its plots (and passed SCIROOPLOT_STRICT)
  void HintLooksAcrossPlots() const;                                         // an input with other looks or x titles in the plots of the run
  std::vector<std::pair<std::string, PlotPainter::input_look_t>> mRunLooks;  // the looks of the data of the plots of a run, by plot
  std::optional<std::string> PositionReport(TObject* selected, TVirtualPad* pad) const;
  static std::optional<std::pair<double_t, double_t>> EllipseRadii(const std::vector<std::pair<double_t, double_t>>& points, double_t cx, double_t cy);
  void LogReport(const Plot& plot, TCanvas* canvas, const PlotPainter& painter, std::string* json = nullptr) const;
  static std::function<bool(const std::string&, const std::string&)> PlotMatcher(const std::string& name, const std::string& group);
  static std::pair<std::string, std::string> NameAndGroup(const std::string& uniqueName);
  static bool Remove(std::vector<Plot>& plots, const std::string& uniqueName);
  static std::map<const TObject*, uint64_t>& PaintedCanvases();
  static auto RememberErrors(logger::error_memory_t& memory);
  // deletes a canvas painted unless ROOT deleted it already (see PaintedCanvases)
  struct canvas_deleter_t {
    uint64_t painting;  // the number of the painting of the canvas
    void operator()(TCanvas* canvas) const;
    static bool Exists(const std::shared_ptr<TCanvas>& canvas);
  };
  void RequestDataOf(Plot& plot);
  std::shared_ptr<Plot::Pad::Data> RefFuncDrawnIn(Plot& plot, uint8_t padID);
  std::vector<std::shared_ptr<Plot::Pad::Data>> RefFuncsDrawn(Plot& plot);
  std::vector<std::tuple<std::string, std::string, Plot::Pad::Data::data_info_t>> GetNeededData(Plot& plot);
  std::vector<std::tuple<std::string, std::string, Plot::Pad::Data::data_info_t>> GetMissingData(Plot& plot);
  void ReportMissingData(const std::vector<Plot*>& selectedPlots);
  void ReportFailedPlot(Plot& plot);

  std::string mProjectName;
  DataReader mReader;
  OutputWriter mWriter;
  WindowBrowser mBrowser{*this};
  std::vector<Plot> mPlots;
  std::vector<Plot> mBasePlots;
  boost::property_tree::ptree mSettings;    // declared with Setting, in their order
  std::set<std::string> mMissingBasePlots;  // reported once each
  std::set<std::string> mReshapedPlots;     // plots whose dimensions change the proportions of their base plot: warned once each
  std::optional<double_t> mPictureScale;    // while MakePicture runs: the scale of the bitmap instead of srp bitmapscale
  bool mFurtherMode{};                      // a mode after the first of several given at once (pdf,png): the log lines of the first are not repeated
};

}  // end namespace SciRooPlot
#endif  // SRC_PLOTMANAGERIMPL_H_

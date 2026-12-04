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

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "DataReader.h"
#include "WindowBrowser.h"

class TCanvas;
class TDirectory;
class TFile;
class TChain;
class TKey;
class TObject;
class TTree;
class TVirtualPad;
namespace ROOT
{
class RDataFrame;
}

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
  void SetOutputDirectory(const std::string& path);
  void SetDataRootFile(const std::string& fileName);

 private:
  friend class PlotManager;
  friend class WindowBrowser;
  std::string DeclareSetting(const std::string& name, const std::string& type, const std::string& defaultValue, const std::string& description, const std::vector<std::string>& choices);
  std::optional<Plot> FullPlot(const Plot& plot);
  void WarnReshaped(const Plot& basePlot, const Plot& plot);
  bool GeneratePlot(Plot& plot, const std::string& mode = "pdf", std::shared_ptr<TCanvas>* repainted = nullptr);
  std::unique_ptr<TCanvas> Paint(PlotPainter& painter, Plot& toPaint);
  std::unique_ptr<TCanvas> ApplySharedAxes(PlotPainter& painter, Plot& fullPlot, const std::map<char, std::vector<Plot::shared_group_t>>& sharedAxes);
  Plot* FindBasePlot(const std::string& name);
  void LogCreated(const Plot& plot) const;
  bool WriteOutput(Plot& fullPlot, const std::string& mode, const std::shared_ptr<TCanvas>& canvas, const std::map<uint8_t, std::string>& mapPalettes);
  std::optional<std::string> PositionReport(TObject* selected, TVirtualPad* pad) const;
  void LogReport(const Plot& plot, TCanvas* canvas, const PlotPainter& painter) const;
  bool SavePlotsToRootFile();
  bool CreateOutputDirectory() const;
  static std::function<bool(const std::string&, const std::string&)> PlotMatcher(const std::string& name, const std::string& group);
  static std::string WildcardHint(const std::string& name, const std::string& group);
  static std::map<const TObject*, uint64_t>& PaintedCanvases();
  struct canvas_deleter_t;
  void RequestDataOf(Plot& plot);
  void ReportMissingData(const std::vector<Plot*>& selectedPlots);
  void SetUpJoinedFile(const std::string& mode, const std::vector<Plot*>& selectedPlots);
  std::string InOutputFolder(const std::string& path) const;
  std::string JoinedFile(const std::vector<std::string>& groups, const std::string& ending, std::string* commonGroup = nullptr) const;
  void ReportFailedPlot(Plot& plot);
  bool SaveOutputFile(const std::string& mode, const std::vector<Plot*>& selectedPlots);
  bool SaveDataToRootFile(const std::set<std::pair<std::string, std::string>>& keys) const;
  static bool ReplaceOutputFile(const std::string& tmpPath, const std::string& filePath, bool writeError);

  std::string mProjectName;
  DataReader mReader;
  WindowBrowser mBrowser{*this};
  std::string mDataRootFile{"Data.root"};
  std::map<std::string, std::shared_ptr<TCanvas>> mCanvasRegistry;
  std::string mOutputDirectory;
  const std::string& OutputFolder() const;  // where the files go: SCIROOPLOT_OUTDIR of the process, else mOutputDirectory
  std::vector<Plot> mPlots;
  std::vector<Plot> mBasePlots;
  boost::property_tree::ptree mSettings;    // declared with Setting, in their order
  std::set<std::string> mMissingBasePlots;  // reported once each
  std::set<std::string> mReshapedPlots;     // plots whose dimensions change the proportions of their base plot: warned once each
  std::set<std::string> mNonAsciiTexts;     // reported once each (bitmap modes)
  // the animated gif of mode gif+: its file, the suffixes ROOT reads from the file name of a frame and of the one closing it, and the frame
  // painted last (written once the next one is painted, or at the end closing the gif, so a frame that fails cannot leave it unclosed)
  std::string mGifName;
  std::string mGifFrameSuffix;
  std::string mGifLastFrameSuffix;
  std::shared_ptr<TCanvas> mGifPendingFrame;
  // canvas size of the first frame of a gif (the size of the gif), and whether a frame of another size was reported (once per gif)
  std::optional<std::pair<uint32_t, uint32_t>> mGifSize;
  bool mGifSizeReported{};
  size_t mGifFrames{};
  // the pdf of mode pdf+, a page per plot: its file, the group its pages share (left out of their bookmarks), the number of pages and
  // the canvas of the last one (which closes the file)
  std::string mPdfName;
  std::string mPdfGroup;
  size_t mPdfPages{};
  std::shared_ptr<TCanvas> mPdfLastPage;
  std::map<std::string, std::string> mWrittenFiles;  // output file (lower case) -> group:name of the plot written to it, in the current GeneratePlots call
  // the file of a plot written last (key p reports it)
  std::string mLastWrittenFile;
  bool mFurtherMode{};  // a mode after the first of several given at once (pdf,png): the log lines of the first are not repeated

  std::shared_ptr<Plot::Pad::Data> RefFuncDrawnIn(Plot& plot, uint8_t padID);
  std::vector<std::shared_ptr<Plot::Pad::Data>> RefFuncsDrawn(Plot& plot);
  std::vector<std::tuple<std::string, std::string, Plot::Pad::Data::data_info_t>> GetNeededData(Plot& plot);
  std::vector<std::tuple<std::string, std::string, Plot::Pad::Data::data_info_t>> GetMissingData(Plot& plot);
  static void ReserveColorIndices(TCanvas* canvas);
  static void RepairMacro(const std::string& path);
  void WarnNonAsciiTexts(TVirtualPad* pad);
};

}  // end namespace SciRooPlot
#endif  // SRC_PLOTMANAGERIMPL_H_

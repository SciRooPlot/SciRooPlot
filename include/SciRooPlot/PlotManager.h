/*
 ******************************************************************************************
 * --------------------------------------- SciRooPlot -------------------------------------
 * Copyright (c) 2019-2026 Mario Krüger
 * Contact: mario.kruger@cern.ch
 * For a full list of contributors please see doc/CONTRIBUTORS.md.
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

#include <TApplication.h>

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

  void SaveProject() const;

  // create or append to a dataSource; replace = true clears existing entries from the dataSource first
  void AddDataSource(const std::string& dataSource, const std::vector<std::string>& inputs, bool replace = false);
  void AddDataSource(const std::string& dataSource, std::initializer_list<std::string> inputs, bool replace = false);
  void AddDataSource(const std::string& dataSource, const std::string& input, bool replace = false);
  // in-memory objects are copied into the project: a named list or a directory becomes a folder of the dataSource,
  // the contents of a nameless list or of a file are added directly
  void AddDataSource(const std::string& dataSource, const std::vector<TObject*>& inputs, bool replace = false);
  void AddDataSource(const std::string& dataSource, std::initializer_list<TObject*> inputs, bool replace = false) { AddDataSource(dataSource, std::vector<TObject*>(inputs), replace); }
  void AddDataSource(const std::string& dataSource, TObject* input, bool replace = false);

  void SaveDataSources(const std::optional<std::string>& file = {}) const;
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

  void SavePlots(const std::string& name = ".+", const std::string& group = ".+", const std::optional<std::string>& file = {}) const;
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

  void SetOutputDirectory(const std::string& path);
  // name of the ROOT file written to the output directory in mode data (the input data)
  void SetDataRootFile(const std::string& fileName);

 private:
  std::string DeclareSetting(const std::string& name, const std::string& type, const std::string& defaultValue, const std::string& description, const std::vector<std::string>& choices);
  std::optional<Plot> FullPlot(const Plot& plot);
  void WarnReshaped(const Plot& basePlot, const Plot& plot);
  bool GeneratePlot(Plot& plot, const std::string& mode = "pdf", std::shared_ptr<TCanvas>* repainted = nullptr);
  std::unique_ptr<TCanvas> Paint(PlotPainter& painter, Plot& toPaint);
  std::unique_ptr<TCanvas> ApplySharedAxes(PlotPainter& painter, Plot& fullPlot, const std::map<char, std::vector<Plot::shared_group_t>>& sharedAxes);
  Plot* FindBasePlot(const std::string& name);
  void LogCreated(const Plot& plot) const;
  bool BrowseInteractively(const Plot& fullPlot, const std::string& mode, std::shared_ptr<TCanvas> canvas);
  bool WriteOutput(Plot& fullPlot, const std::string& mode, const std::shared_ptr<TCanvas>& canvas, const std::map<uint8_t, std::string>& mapPalettes);
  static void KeepOnClose(TCanvas* canvas);
  static bool IsClosed(const TCanvas* canvas);
  void ShowAt(TCanvas* canvas, int32_t topX, int32_t topY) const;
  static void Close(TCanvas* canvas);
  static void Hide(TCanvas* canvas);
  void CloseOpenWindows();
  using canvas_event_t = std::tuple<int32_t, int32_t, int32_t>;  // event, x, y
  static canvas_event_t CanvasEvent(const TCanvas* canvas);
  static canvas_event_t ConsumeEvent(TCanvas* canvas);
  void OpenWindow(std::shared_ptr<TCanvas> canvas, std::optional<std::pair<int32_t, int32_t>> followTop = std::nullopt, bool cascade = true);
  void ShowDetached();
  std::optional<size_t> NextBrowseIndex(size_t index, bool forward) const;
  bool HandleOpenWindows(bool& closeAll);
  static void LogWindowKeys();
  std::shared_ptr<TCanvas> SwitchLog(TCanvas* canvas);
  static void CopyToClipboard(TCanvas* canvas);
  void SaveShown(TCanvas* canvas);
  std::optional<std::string> PositionReport(TObject* selected, TVirtualPad* pad) const;
  std::optional<std::string> ClickReport(TCanvas* canvas);
  void LogReport(const Plot& plot, TCanvas* canvas, const PlotPainter& painter) const;
  void WaitForOpenWindows();
  static void SetTerminalKeys(bool on);
  static char TerminalKey();
  bool SavePlotsToRootFile();
  bool CreateOutputDirectory() const;
  std::optional<std::string> InfoFile(const std::optional<std::string>& file, const std::string& projectFile, const std::string& what) const;
  static void WriteInfoFile(const boost::property_tree::ptree& tree, const std::string& path, const std::string& content);
  static std::function<bool(const std::string&, const std::string&)> PlotMatcher(const std::string& name, const std::string& group);
  static std::string WildcardHint(const std::string& name, const std::string& group);
  static std::string UserDataFile(const std::string& projectName, const PlotManager* manager);
  std::string UserDataProcessFile() const;
  static std::map<const TObject*, uint64_t>& PaintedCanvases();
  struct canvas_deleter_t;
  static bool IsValidDataSourceName(const std::string& dataSource);
  void ForgetBufferedData(const std::string& dataSource);
  void ForgetChangedInputs();
  void RequestData(const std::string& dataSource, const std::string& name, const Plot::Pad::Data::data_info_t& info);
  void RequestDataOf(Plot& plot);
  bool ReadsRemoteInputs(const std::set<std::string>& sourcesToRead) const;
  size_t ExpandInputsToRead(const std::set<std::string>& sourcesToRead);
  void ReportMissingData(const std::vector<Plot*>& selectedPlots);
  void SetUpJoinedFile(const std::string& mode, const std::vector<Plot*>& selectedPlots);
  std::string InOutputFolder(const std::string& path) const;
  std::string JoinedFile(const std::vector<std::string>& groups, const std::string& ending, std::string* commonGroup = nullptr) const;
  void ReportFailedPlot(Plot& plot);
  bool SaveOutputFile(const std::string& mode, const std::vector<Plot*>& selectedPlots);
  bool SaveDataToRootFile(const std::set<std::pair<std::string, std::string>>& keys) const;
  static bool ReplaceOutputFile(const std::string& tmpPath, const std::string& filePath, bool writeError);

  std::string mProjectName;
  std::string mDataRootFile{"Data.root"};
  const std::string mUserDataFile;
  std::map<std::string, std::shared_ptr<TCanvas>> mCanvasRegistry;
  std::string mOutputDirectory;
  const std::string& OutputFolder() const;  // where the files go: SCIROOPLOT_OUTDIR of the process, else mOutputDirectory
  std::vector<Plot> mPlots;
  std::vector<Plot> mBasePlots;
  boost::property_tree::ptree mSettings;                       // declared with Setting, in their order
  std::set<std::string> mMissingBasePlots;                     // reported once each
  std::set<std::string> mReshapedPlots;                        // plots whose dimensions change the proportions of their base plot: warned once each
  std::set<std::string> mNonAsciiTexts;                        // reported once each (bitmap modes)
  std::map<std::string, std::set<std::string>> mNotFoundData;  // data source -> names not found in any of its inputs (last reading)
  // data source -> name not found -> names like it in its inputs
  std::map<std::string, std::map<std::string, std::vector<std::string>>> mSimilarNames;
  struct open_window_t {
    std::shared_ptr<TCanvas> canvas;
    canvas_event_t handledEvent;  // the last event handled (it stays the canvas' current one until the next)
  };
  std::vector<open_window_t> mOpenWindows;  // windows open until the user closes them: all plots in mode "spread", plots detached in mode "show"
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
  bool mExitInteractiveBrowsing{false};
  std::optional<std::pair<std::shared_ptr<TCanvas>, std::pair<int32_t, int32_t>>> mDetached;  // in mode "show": plot detached, shown once the browsing window shows another one (with the browsing window's top)
  // mode "show": the selected plots, made when browsing reaches them
  std::vector<std::shared_ptr<TCanvas>> mBrowseCanvases;       // per selected plot, null if not made (or detached)
  std::vector<bool> mBrowseSkip;                               // per selected plot: detached or could not be made
  size_t mBrowseIndex{};                                       // the plot to show next
  bool mBrowseForward{true};                                   // the direction browsing went last
  std::optional<size_t> mShownIndex;                           // the plot in the browsing window
  std::vector<size_t> mBrowseHistory;                          // the plots shown, the one shown last at the end (each once)
  std::optional<std::pair<int32_t, int32_t>> mBrowsePosition;  // the top left corner of the browsing window
  // modes "show" and "spread": plot (unique name) -> the log scales switched in its window with key l, per pad and axis
  std::map<std::string, std::map<std::pair<uint8_t, char>, bool>> mWindowLogScales;
  int32_t mWindowOffsetY{};
  std::optional<bool> mHasDisplay;  // a graphical display is available (required for modes "show", "spread" and "macro"), determined by the first GeneratePlots in such a mode

  std::unordered_map<std::string, std::unordered_map<std::string, std::unique_ptr<TObject>>> mDataBuffer;
  std::unordered_map<std::string, std::unordered_map<std::string, std::vector<Plot::Pad::Data::data_info_t>>> mDataInfoBuffer;
  std::map<std::string, std::vector<std::string>> mInputs;          // dataSource name -> inputs as added (files, file.root:folder, directories, wildcard patterns)
  std::map<std::string, std::vector<std::string>> mExpandedInputs;  // dataSource name -> its expanded inputs, determined once per GeneratePlots call
  std::set<std::string> mWarnedHiddenTrees;                         // data source, file and tree of a tree also in folders not read: warned once per GeneratePlots call
  // data source -> its local input files with their modification times when it was last read: data of a rewritten file is read again
  std::map<std::string, std::map<std::string, std::filesystem::file_time_type>> mInputTimes;
  struct tree_input_t {
    std::string file;      // file containing this part of the tree
    std::string treePath;  // path of the tree within the file
    bool isFolderInput;    // the input is a folder within the file (file.root:folder) rather than the whole file
    bool isRNTuple;        // stored as an RNTuple (ROOT's columnar successor of TTree) rather than as a TTree
  };
  std::map<std::string, std::map<std::string, std::vector<tree_input_t>>> mTreeInputs;  // data source -> tree name -> where it was found in the inputs of the data source currently read
  bool mIsFolderInput{};                                                                // the input currently read is a folder within a file
  std::string mInputFile;                                                               // the file of the input currently read (as given: a URL keeps its query)
  struct container_deleter_t {
    void operator()(TObject* container) const;  // deletes a list or folder read from a file with all objects in it
  };
  using read_cache_t = std::map<TKey*, std::unique_ptr<TObject, container_deleter_t>>;  // lists and folders read from the keys of the input file currently read
  TObject* FindSubDirectory(TObject* folder, const std::vector<std::string>& subDirs, read_cache_t& readCache);
  void WarnHiddenDirectory(TDirectory* directory, const std::string& name);
  std::set<std::string> mHiddenDirectories;  // directories hidden by a list or folder of their name, reported once per FillBuffer
  // the containers ReadData is searching (one inside the other), so a container holding itself is searched once
  std::set<const TObject*> mContainersOnPath;
  std::shared_ptr<Plot::Pad::Data> RefFuncDrawnIn(Plot& plot, uint8_t padID);
  std::vector<std::shared_ptr<Plot::Pad::Data>> RefFuncsDrawn(Plot& plot);
  std::vector<std::tuple<std::string, std::string, Plot::Pad::Data::data_info_t>> GetNeededData(Plot& plot);
  std::vector<std::tuple<std::string, std::string, Plot::Pad::Data::data_info_t>> GetMissingData(Plot& plot);
  void FillBuffer();
  using required_data_t = std::map<std::string, std::unordered_map<std::string, std::set<std::string>>>;  // data source -> folder -> names still to find
  void ReadSourceGroup(const std::string& baseSource, const std::vector<std::string>& dataSources);
  void FindSimilarNames(const std::string& baseSource, const std::vector<std::string>& dataSources);
  // names to suggest from, upper-cased once (whole path and last part) for the comparison with every name not found
  struct name_candidates_t {
    std::vector<std::string> names, upper, leaves;
    explicit name_candidates_t(std::vector<std::string> candidates);
  };
  static std::vector<std::string> SimilarNames(const std::string& wanted, const name_candidates_t& candidates);
  void MakeUserData(const std::string& dataSource, const std::string& dataName, std::unique_ptr<TObject>& dataPtr);
  void ChainTrees(required_data_t& requiredData);
  bool IsBuffered(const std::string& dataSource, const std::string& name) const;
  static std::string SearchedFolder(const std::string& dataSource, const std::string& inputFolder);
  bool IsDataSourceDefined(const std::string& dataSource) const;
  static std::string DataLocation(const std::string& dataSource, const std::string& name);
  static void ReserveColorIndices(TCanvas* canvas);
  static void RepairMacro(const std::string& path);
  void WarnNonAsciiTexts(TVirtualPad* pad);
  static std::vector<std::string> MatchFolders(TDirectory* topDir, const std::string& pattern);
  void ReadData(TObject* folder, std::set<std::string>& dataNames, const std::string& prefix, const std::string& suffix, const std::string& dataSource, read_cache_t& readCache);
  static bool PrepareInput(TObject*& obj, const std::string& location);
  void ReadTableData(const std::string& inputFileName, const std::string& name, const std::string& dataSource);
  // how to tell for a join that keeps rows without a match whether a row has one (defined in the implementation)
  struct join_match_t;
  struct join_attach_t;  // joining a tree to a chain (AttachJoin, PlotManager.cpp)
  void ProcessDataRequests(const std::string& type, const std::string& dataSource, const std::string& name, const std::string& objNameSuffix,
                           const std::function<std::unique_ptr<ROOT::RDataFrame>()>& makeDataFrame, TTree* tree, const std::string& inputsDescription = "",
                           const std::optional<std::vector<Plot::Pad::Data::data_info_t::join_t>>& joins = std::nullopt,
                           const std::vector<std::shared_ptr<join_match_t>>& joinMatches = {});
  void WarnTreeInOtherFolders(const std::string& dataSource, const std::string& fileName, const std::string& treeName, const std::string& inFolder, const std::vector<std::string>& folders);
  std::vector<tree_input_t> FindTreeInputs(const std::string& dataSource, const std::string& treeName);
  // an input file opened for reading; a remote one is opened once per reading of the data (each open costs a round trip, on the grid
  // a catalogue lookup) and kept open until it ends, also if it cannot be opened
  std::shared_ptr<TFile> OpenInput(const std::string& fileName) const;
  mutable std::map<std::string, std::shared_ptr<TFile>> mRemoteFiles;  // remote input -> its file while the data is read (null: cannot be opened)
  std::optional<std::string> AttachJoin(TChain& chain, const std::string& treeName, const std::vector<tree_input_t>& treeInputs,
                                        const Plot::Pad::Data::data_info_t::join_t& join, std::vector<std::shared_ptr<TChain>>& joinedChains,
                                        std::vector<std::shared_ptr<join_match_t>>& joinMatches, std::vector<std::string>& joinedFiles);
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
       {sizeof(PlotManager), alignof(PlotManager), sizeof(BasePlotShape), sizeof(Plot), alignof(Plot), sizeof(Plot::Pad), sizeof(Plot::Pad::Data),
        sizeof(Plot::Pad::Ratio), sizeof(Plot::Pad::Axis), sizeof(Plot::Pad::LegendEntry), sizeof(Plot::Pad::TextBox), sizeof(Plot::Pad::ImageBox),
        sizeof(Plot::Pad::StatsBox), sizeof(Plot::Pad::LegendBox), sizeof(Plot::Pad::Shape), sizeof(Panel), sizeof(PanelLayout)}) {
    layout = layout * 1000003 + value;
  }
  return layout;
}
std::size_t LibraryLayout();
}  // namespace detail

}  // end namespace SciRooPlot
#endif  // INCLUDE_SCIROOPLOT_PLOTMANAGER_H_

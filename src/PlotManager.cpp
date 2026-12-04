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

#include "SciRooPlot/PlotManager.h"

#include "SciRooPlot/Logger.h"
#include "SciRooPlot/PanelLayout.h"

#include <ROOT/RCsvDS.hxx>
#include <ROOT/RDFHelpers.hxx>
#include <ROOT/RDataFrame.hxx>
#if __has_include(<ROOT/RVersion.hxx>)  // RVersion.h is deprecated where it exists
#include <ROOT/RVersion.hxx>
#else
#include <RVersion.h>
#endif
#include <TApplication.h>
#include <TBox.h>
#include <TCanvas.h>
#include <TColor.h>
#include <TEllipse.h>
#include <TError.h>
#include <TExec.h>
#include <TFile.h>
#include <TGClient.h>
#include <TGaxis.h>
#include <TH1.h>
#include <TLegend.h>
#include <TLegendEntry.h>
#include <TLine.h>
#include <TList.h>
#include <TMath.h>
#include <TNamed.h>
#include <TPave.h>
#include <TPaveText.h>
#include <TPolyLine.h>
#include <TROOT.h>
#include <TRootCanvas.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TText.h>
#include <TVirtualX.h>
#include <termios.h>

#include <boost/property_tree/info_parser.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <clocale>
#include <cmath>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fnmatch.h>
#include <fstream>
#include <functional>
#include <glob.h>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <tuple>
#include <unistd.h>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Config.h"
#include "DataFrameRequest.h"
#include "DataReader.h"
#include "PlotManagerImpl.h"
#include "PlotPainter.h"
#include "Validation.h"
#include "util/HepData.h"
#include "util/Paths.h"
#include "util/PropertyTree.h"
#include "util/Regex.h"
#include "util/RootContainers.h"
#include "util/ScopeGuard.h"
#include "util/Strings.h"
#include "util/Tables.h"

using boost::property_tree::ptree;
using std::map;
using std::nullopt;
using std::optional;
using std::set;
using std::shared_ptr;
using std::string;
using std::tuple;
using std::unordered_map;
using std::vector;

namespace SciRooPlot
{
using util::expand_path;
using util::filter_root_messages;
using util::ignore_root_messages_below;
using util::is_blank;
using util::join_strings;
using util::make_scope_guard;
using util::plural;
using util::RegexMatcher;
using util::split_string;
using util::str_contains;
using util::str_ends_with;
using util::str_starts_with;

//**************************************************************************************************
/**
 * PlotManager hands its work over to its implementation.
 */
//**************************************************************************************************
PlotManager::PlotManager(const string& projectName) : mImpl(std::make_unique<Impl>(projectName)) {}
PlotManager::~PlotManager() = default;
bool PlotManager::SaveProject() const { return mImpl->SaveProject(); }
void PlotManager::AddDataSource(const string& dataSource, const vector<string>& inputs, bool replace) { mImpl->mReader.AddDataSource(dataSource, inputs, replace); }
void PlotManager::AddDataSource(const string& dataSource, std::initializer_list<string> inputs, bool replace) { mImpl->mReader.AddDataSource(dataSource, inputs, replace); }
void PlotManager::AddDataSource(const string& dataSource, const string& input, bool replace) { mImpl->mReader.AddDataSource(dataSource, input, replace); }
void PlotManager::AddDataSource(const string& dataSource, const vector<TObject*>& inputs, bool replace) { mImpl->mReader.AddDataSource(dataSource, inputs, replace); }
void PlotManager::AddDataSource(const string& dataSource, TObject* input, bool replace) { mImpl->mReader.AddDataSource(dataSource, input, replace); }
bool PlotManager::SaveDataSources(const optional<string>& file) const { return mImpl->mReader.SaveDataSources(file); }
void PlotManager::LoadDataSources(const optional<string>& file, bool replace) { mImpl->mReader.LoadDataSources(file, replace); }
vector<string> PlotManager::ExpandInputs(const string& dataSource) const { return mImpl->mReader.ExpandInputs(dataSource); }
void PlotManager::AddPlot(Plot plot) { mImpl->AddPlot(std::move(plot)); }
void PlotManager::AddBasePlot(Plot basePlot) { mImpl->AddBasePlot(std::move(basePlot)); }
void PlotManager::AddColorOverview(const string& name, const string& group, const vector<color_t>& colors) { mImpl->AddColorOverview(name, group, colors); }
void PlotManager::AddColorOverview(const string& name, const string& group, const string& basePlot, uint8_t padID) { mImpl->AddColorOverview(name, group, basePlot, padID); }
bool PlotManager::SavePlots(const string& name, const string& group, const optional<string>& file) const { return mImpl->SavePlots(name, group, file); }
bool PlotManager::LoadPlots(const string& name, const string& group, const optional<string>& file) { return mImpl->LoadPlots(name, group, file); }
bool PlotManager::GeneratePlots(const string& mode, const string& name, const string& group) { return mImpl->GeneratePlots(mode, name, group); }
void PlotManager::ListPlots() const { mImpl->ListPlots(); }
void PlotManager::ClearDataBuffer() { mImpl->mReader.ClearDataBuffer(); }
void PlotManager::ClearCanvasRegistry() { mImpl->ClearCanvasRegistry(); }
bool PlotManager::Setting(const string& name, bool defaultValue, const string& description) { return mImpl->Setting(name, defaultValue, description); }
int PlotManager::Setting(const string& name, int defaultValue, const string& description) { return mImpl->Setting(name, defaultValue, description); }
double PlotManager::Setting(const string& name, double defaultValue, const string& description) { return mImpl->Setting(name, defaultValue, description); }
string PlotManager::Setting(const string& name, const string& defaultValue, const string& description, const vector<string>& choices) { return mImpl->Setting(name, defaultValue, description, choices); }
string PlotManager::Setting(const string& name, const char* defaultValue, const string& description, const vector<string>& choices) { return mImpl->Setting(name, defaultValue, description, choices); }
void PlotManager::SetOutputDirectory(const string& path) { mImpl->SetOutputDirectory(path); }
void PlotManager::SetDataRootFile(const string& fileName) { mImpl->SetDataRootFile(fileName); }

//**************************************************************************************************
/**
 * The implementation of a manager of the project (none if the name is empty).
 */
//**************************************************************************************************
PlotManager::Impl::Impl(const string& projectName) : mProjectName(projectName), mReader(projectName)
{
  // the name is a folder of the config path, as for srp add
  if (auto illegal = find_illegal_name_char(projectName)) logger::throw_invalid_argument("Project name '{}' contains illegal character '{}'.", projectName, *illegal);
  if (projectName == "cache") logger::throw_invalid_argument("Project name 'cache' is taken: the config folder keeps the local copies of remote files under it.");
  if (!gApplication) {
    new TApplication("MainApp", 0, nullptr);
  }

  if (!projectName.empty() && Config::Get().Exists(projectName)) {
    mOutputDirectory = Config::Get().OutputDir(projectName);
  }
}

//**************************************************************************************************
/**
 * The canvases painted that still exist: ROOT deletes a canvas when another one of its name is drawn (e.g. one read back from the file of mode root+),
 * which a canvas kept for mode root+ must then neither be written nor deleted again. ROOT tells its cleanups about every canvas deleted.
 */
//**************************************************************************************************
map<const TObject*, uint64_t>& PlotManager::Impl::PaintedCanvases()
{
  struct watcher_t : public TObject {
    map<const TObject*, uint64_t> canvases;  // -> the number of the painting (another canvas may be made at the address of a deleted one)
    void RecursiveRemove(TObject* object) override { canvases.erase(object); }
  };
  static watcher_t* watcher = []() {
    auto* created = new watcher_t;  // never deleted: ROOT deletes the canvases left at the end of the process
    gROOT->GetListOfCleanups()->Add(created);
    return created;
  }();
  return watcher->canvases;
}

struct PlotManager::Impl::canvas_deleter_t {
  uint64_t painting;  // the number of the painting of the canvas
  void operator()(TCanvas* canvas) const
  {
    if (auto painted = PaintedCanvases().find(canvas); painted != PaintedCanvases().end() && painted->second == painting) {
      PaintedCanvases().erase(painted);
      delete canvas;
    }
  }
  static bool Exists(const shared_ptr<TCanvas>& canvas)
  {
    const auto* deleter = std::get_deleter<canvas_deleter_t>(canvas);
    auto painted = PaintedCanvases().find(canvas.get());
    return deleter && painted != PaintedCanvases().end() && painted->second == deleter->painting;
  }
};

//**************************************************************************************************
/**
 * Save stored plots to .root file.
 */
//**************************************************************************************************
bool PlotManager::Impl::SavePlotsToRootFile()
{
  if (!mCanvasRegistry.empty()) {
    if (!CreateOutputDirectory()) return false;
    vector<string> groups;
    for (const auto& [uniqueName, canvas] : mCanvasRegistry) {
      groups.push_back(uniqueName.substr(uniqueName.find(":") + 1));
    }
    string filePath = JoinedFile(groups, ".root");
    // plots of a group named as the file of mode data would replace that file
    // compared as on a case-insensitive file system (macOS): data.root is the file Data.root there
    if (util::str_lower(std::filesystem::path(filePath).lexically_normal().string()) == util::str_lower(std::filesystem::path(OutputFolder() + "/" + mDataRootFile).lexically_normal().string())) {
      filePath.insert(filePath.size() - 5, "_plots");
      logger::warning("The plots are saved to {}: {} is the file of mode data.", InOutputFolder(filePath), mDataRootFile);
    }
    const string fileName = std::filesystem::path(filePath).filename().string();
    std::error_code folderError;
    std::filesystem::create_directories(std::filesystem::path(filePath).parent_path(), folderError);
    const string tmpPath = util::temporary_file(filePath);
    TFile outputFile(tmpPath.data(), "RECREATE");
    if (outputFile.IsZombie()) {
      logger::error("Could not create output file {}.", filePath);
      return false;
    }
    outputFile.cd();
    // the custom colours a canvas uses are defined by its first TExec, which also reserves the colour indices of all canvases of the file;
    // ROOT's own colour list is saved with the first canvas as usual
    auto joinPath = [](const string& folder, const string& name) { return (folder.empty()) ? name : folder + "/" + name; };
    // a ROOT directory cannot hold an object and a subdirectory of the same name: a plot named like a subgroup of its group gets a suffix
    set<string> directories;
    set<string> plotPaths;
    // a canvas ROOT deleted (another one of its name was drawn, e.g. one read back from the file) is lost: said once, then forgotten
    for (auto it = mCanvasRegistry.begin(); it != mCanvasRegistry.end();) {
      if (canvas_deleter_t::Exists(it->second)) {
        ++it;
        continue;
      }
      const size_t delimiterPos = it->first.find(":");
      logger::warning("Plot {} is left out of {}: ROOT deleted its canvas when another one of its name was drawn; plot it again to store it.",
                      Plot::Label(it->first.substr(0, delimiterPos), it->first.substr(delimiterPos + 1)), fileName);
      it = mCanvasRegistry.erase(it);
    }
    for (const auto& [uniqueName, canvas] : mCanvasRegistry) {
      const size_t delimiterPos = uniqueName.find(":");
      const string subfolder = uniqueName.substr(delimiterPos + 1);
      plotPaths.insert(joinPath(subfolder, uniqueName.substr(0, delimiterPos)));
      for (size_t pos = subfolder.find('/');; pos = subfolder.find('/', pos + 1)) {
        directories.insert(subfolder.substr(0, pos));
        if (pos == string::npos) break;
      }
    }
    uint32_t nPlots{0u};
    for (const auto& [uniqueName, canvas] : mCanvasRegistry) {
      size_t delimiterPos = uniqueName.find(":");
      string plotName = uniqueName.substr(0, delimiterPos);
      string subfolder = uniqueName.substr(delimiterPos + 1);
      string keyName = plotName;
      while (directories.count(joinPath(subfolder, keyName)) || (keyName != plotName && plotPaths.count(joinPath(subfolder, keyName)))) {
        keyName += "_plot";
      }
      if (keyName != plotName) {
        logger::warning("Plot {} is stored as {} in {}, since the group has a subgroup of the same name.", Plot::Label(plotName, subfolder), keyName, fileName);
      }
      if (!outputFile.GetDirectory(subfolder.data(), kFALSE, "cd")) {
        outputFile.mkdir(subfolder.data());
      }
      outputFile.cd(subfolder.data());
      ReserveColorIndices(canvas.get());
      canvas->Write(keyName.data());
      ++nPlots;
    }
    outputFile.Close();
    if (!ReplaceOutputFile(tmpPath, filePath, outputFile.TestBit(TFile::kWriteError))) return false;
    logger::log("Saved {} to {}.", plural(nPlots, "plot"), InOutputFolder(filePath));
  }
  return true;
}

//**************************************************************************************************
/**
 * Lets a canvas read back from a file reserve the colour indices of the session that wrote it: all colours it (and every canvas
 * written before it) uses have indices up to the highest one existing now. The first TExec of the canvas creates a colour at this
 * index if there is none, so that whatever canvas of the file is drawn first, the colours the reading session creates afterwards
 * (e.g. for a palette) get higher indices and are not overwritten by the colour definitions of the canvases drawn later.
 */
//**************************************************************************************************
void PlotManager::Impl::ReserveColorIndices(TCanvas* canvas)
{
  const int32_t highestColor = gROOT->GetListOfColors()->GetLast();
  const string reservation = fmt::format("if (!gROOT->GetColor({0})) new TColor({0}, 1, 1, 1);", highestColor);
  auto* colorExec = dynamic_cast<TExec*>(canvas->GetListOfPrimitives()->FindObject("define_colors"));
  if (!colorExec) {
    colorExec = new TExec("define_colors", "");
    colorExec->SetBit(kCanDelete);
    canvas->GetListOfPrimitives()->AddFirst(colorExec);
  }
  const string action = colorExec->GetTitle();
  if (str_starts_with(action, "if (!gROOT->GetColor(")) {
    colorExec->SetAction((reservation + action.substr(action.find(';') + 1)).data());  // written before: replace the reservation
  } else {
    colorExec->SetAction((reservation + action).data());
  }
}

//**************************************************************************************************
/**
 * Save the buffered data of the selected plots (keys: data source and name with the suffix of its request) to the data .root file.
 */
//**************************************************************************************************
bool PlotManager::Impl::SaveDataToRootFile(const set<std::pair<string, string>>& keys) const
{
  // none of the data was read (every plot lacks its data): nothing is written, an earlier file of the name stays (as for the file of mode root+)
  const bool anyData = std::any_of(keys.begin(), keys.end(), [&](const auto& key) {
    auto source = mReader.Buffer().find(key.first);
    if (source == mReader.Buffer().end()) return false;
    auto data = source->second.find(key.second);
    return data != source->second.end() && data->second;
  });
  if (!anyData) return true;
  if (!CreateOutputDirectory()) return false;
  const string filePath = OutputFolder() + "/" + mDataRootFile;
  const string tmpPath = util::temporary_file(filePath);
  TFile outputFile(tmpPath.data(), "RECREATE");
  if (outputFile.IsZombie()) {
    logger::error("Could not create output file {}.", filePath);
    return false;
  }
  // written in a fixed order (by name), so the same data always gives the same file
  auto sorted = [](const auto& unorderedMap) {
    map<string, const typename std::decay_t<decltype(unorderedMap)>::mapped_type*> view;
    for (const auto& [key, value] : unorderedMap)
      view.emplace(key, &value);
    return view;
  };
  set<string> written;  // an object asked for with its folder in the name and in the data source (src:folder) is one key
  for (const auto& [dataSource, buffer] : sorted(mReader.Buffer())) {
    // the folder of a restricted data source (dataSource:some/folder) becomes subdirectories (an empty or trailing folder adds none)
    string sourcePath = dataSource;
    std::replace(sourcePath.begin(), sourcePath.end(), ':', '/');
    while (!sourcePath.empty() && sourcePath.back() == '/')
      sourcePath.pop_back();
    TDirectory* sourceDir = nullptr;
    const bool isUserDefined = is_user_defined(dataSource);
    for (const auto& [dataName, dataPtr] : sorted(*buffer)) {
      if (!*dataPtr || !keys.count({dataSource, dataName}) || !written.insert(sourcePath + "/" + dataName).second) continue;
      if (!sourceDir) {
        sourceDir = outputFile.mkdir(sourcePath.data(), "", true);
        if (!sourceDir) {
          logger::error("Could not create directory {} in {}.", sourcePath, mDataRootFile);
          break;
        }
      }
      // the name is the path of the data within its source, for tree projections followed by the request {...};
      // only that path becomes subdirectories, since request expressions and user-defined functions may contain '/' and ':'
      const size_t pathEnd = (isUserDefined) ? string::npos : dataName.rfind('/', dataName.find('{'));
      TDirectory* dir = sourceDir;
      if (pathEnd != string::npos) {
        dir = sourceDir->mkdir(dataName.substr(0, pathEnd).data(), "", true);
        if (!dir) {
          logger::error("Could not create directory {} for {} in {}.", dataName.substr(0, pathEnd), dataName, mDataRootFile);
          continue;
        }
      }
      dir->cd();
      const string keyName = (pathEnd == string::npos) ? dataName : dataName.substr(pathEnd + 1);
      // the object is written under the key's name as well (its name in memory carries the internal index and data source)
      if (auto* named = dynamic_cast<TNamed*>(dataPtr->get())) {
        const string internalName = named->GetName();
        named->SetName(keyName.data());
        named->Write(keyName.data());
        named->SetName(internalName.data());
      } else {
        (*dataPtr)->Write(keyName.data());
      }
    }
  }
  outputFile.Close();
  if (!ReplaceOutputFile(tmpPath, filePath, outputFile.TestBit(TFile::kWriteError))) return false;
  logger::info("Saved data to {}.", InOutputFolder(filePath));
  return true;
}

//**************************************************************************************************
/**
 * Moves a ROOT file written to a temporary path into place (an earlier file of that name stays if writing failed).
 */
//**************************************************************************************************
bool PlotManager::Impl::ReplaceOutputFile(const string& tmpPath, const string& filePath, bool writeError)
{
  std::error_code ec;
  if (writeError) {
    std::filesystem::remove(tmpPath, ec);
    logger::error("Could not write output file {}.", filePath);
    return false;
  }
  if (!util::replace_file(tmpPath, filePath, ec)) {
    logger::error("Could not write output file {}: {}.", filePath, ec.message());
    return false;
  }
  return true;
}

//**************************************************************************************************
/**
 * Create the output directory if needed; like for the other output modes, its parent must already exist.
 */
//**************************************************************************************************
bool PlotManager::Impl::CreateOutputDirectory() const
{
  if (Config::Get().OutputDirOverride() && OutputFolder().empty()) {
    if (const string& unset = Config::Get().OutputDirUnsetVariable(); unset.empty()) {
      logger::error("No files are written: SCIROOPLOT_OUTDIR ({}) names no folder.", gSystem->Getenv("SCIROOPLOT_OUTDIR"));
    } else {
      logger::error("No files are written: SCIROOPLOT_OUTDIR ({}) uses the variable {}, which is not set.", gSystem->Getenv("SCIROOPLOT_OUTDIR"), unset);
    }
    return false;
  }
  if (OutputFolder().empty()) {
    logger::error("No output directory was specified: set one with {}.", (mProjectName.empty()) ? "SetOutputDirectory" : fmt::format("srp set {} outdir <folder> (or SetOutputDirectory in the program)", mProjectName));
    return false;
  }
  std::filesystem::path outputDir = std::filesystem::path(OutputFolder()).lexically_normal();
  if (!outputDir.has_filename()) outputDir = outputDir.parent_path();  // strip trailing slash
  std::error_code ec;
  if (!std::filesystem::exists(outputDir.parent_path(), ec)) {
    logger::error("Parent path {} of output directory does not exist{}.", outputDir.parent_path().string(), ec ? " or cannot be read (" + ec.message() + ")" : "");
    return false;
  }
  std::filesystem::create_directory(outputDir, ec);
  if (ec) {
    logger::error("Could not create output directory {}: {}.", outputDir.string(), ec.message());
    return false;
  }
  return true;
}

//**************************************************************************************************
/**
 * The folder the files are written to: SCIROOPLOT_OUTDIR of the process if set (a check that must not overwrite the user's files),
 * else the output directory (stored with the project or set by the program).
 */
//**************************************************************************************************
const string& PlotManager::Impl::OutputFolder() const
{
  const auto& processFolder = Config::Get().OutputDirOverride();
  return (processFolder) ? *processFolder : mOutputDirectory;
}

//**************************************************************************************************
/**
 * Sets path for output files. Plots will be stored in hierarchical structure according to defined groups.
 */
//**************************************************************************************************
void PlotManager::Impl::SetOutputDirectory(const string& path)
{
  const auto expandedPath = expand_path(path);
  if (!expandedPath) return;
  // a relative path is taken relative to the current directory, so that it can be stored with the project
  mOutputDirectory = (expandedPath->empty()) ? "" : std::filesystem::absolute(*expandedPath).lexically_normal().string();
}

//**************************************************************************************************
/**
 * Set the name of the ROOT file that mode data writes to the output directory (default: Data.root).
 */
//**************************************************************************************************
void PlotManager::Impl::SetDataRootFile(const string& fileName)
{
  if (is_blank(fileName) || fileName.find('/') != string::npos) {
    logger::warning("The file name '{}' of the data is ignored: it must be a name within the output directory.", fileName);
    return;
  }
  mDataRootFile = fileName;
}

//**************************************************************************************************
/**
 * Add plot to the manager.
 */
//**************************************************************************************************
void PlotManager::Impl::AddPlot(Plot plot)
{
  if (plot.GetGroup().empty()) {
    logger::error("Cannot add plot ({}) that does not belong to a group.", plot.GetName());
    return;
  } else if (plot.GetGroup() == "BASE_PLOTS") {
    logger::error("You cannot use reserved group name 'BASE_PLOTS'.");
    return;
  }
  // pad 0 only holds the defaults for all pads, nothing added to it is drawn
  if (auto pad0 = plot.GetPads().find(0); pad0 != plot.GetPads().end() && (!pad0->second.GetData().empty() || pad0->second.GetFrame() || !pad0->second.GetLegendBoxes().empty() || !pad0->second.GetTextBoxes().empty() || !pad0->second.GetImageBoxes().empty() || !pad0->second.GetShapes().empty())) {
    logger::warning("Plot {}: data, frames, legends, texts, images and shapes added to pad 0 are not drawn (pad 0 holds the defaults for all pads, the pads are counted from 1).", Plot::Label(plot));
  }
  // Filter, Define, Join and Entries select the rows of a tree or table: without Project*, Profile* or Scatter nothing is requested from it
  auto warnUnusedRequest = [&plot](const Plot::Pad::Data::data_info_t& info, const string& name) {
    if (!info.dataDims.empty()) return;
    if (info.filters || info.definitions.keys || info.joins || info.entries.min || info.entries.max) {
      logger::warning("Plot {}: Filter, Define, Join and Entries of {} have no effect without Project, Profile, Scatter or Efficiency.", Plot::Label(plot), name);
    }
  };
  for (auto& [padID, pad] : plot.GetPads()) {
    for (const auto& data : pad.GetData()) {
      data->CheckLegendEntry();  // an entry set through GetLegendEntry
      warnUnusedRequest(data->GetDataInfo(), data->GetName());
      if (auto ratio = std::dynamic_pointer_cast<Plot::Pad::Ratio>(data)) warnUnusedRequest(ratio->GetDenomDataInfo(), ratio->GetDenomName());
    }
  }
  mPlots.erase(std::remove_if(mPlots.begin(), mPlots.end(),
                              [&plot](const Plot& curPlot) {
                                bool removePlot = curPlot.GetUniqueName() == plot.GetUniqueName();
                                if (removePlot) logger::warning("Plot {} already exists and will be replaced.", Plot::Label(curPlot));
                                return removePlot;
                              }),
               mPlots.end());
  mPlots.push_back(std::move(plot));
}

BasePlotShape& BasePlotShape::SetAspectRatio(double_t ratio)
{
  if (!std::isfinite(ratio) || ratio <= 0.) {
    logger::warning("BasePlotShape::SetAspectRatio({}) is ignored: it needs a positive finite value.", ratio);
    return *this;
  }
  mAspectRatio = ratio;
  return *this;
}

BasePlotShape& BasePlotShape::SetRatioHeight(double_t height)
{
  if (!std::isfinite(height) || height <= 0.) {
    logger::warning("BasePlotShape::SetRatioHeight({}) is ignored: it needs a positive finite value.", height);
    return *this;
  }
  mRatioHeight = height;
  return *this;
}

//**************************************************************************************************
/**
 * Base plots with consistent layout among them (see PlotManager.h). The name describes the layout:
 * <type>[_wide|_tall][_<columns>x<rows>][_ratio][_gap]. The geometry and the sizes come from the PanelLayout
 * (its defaults are the proportions of the 788 x 788 pixel standard plot, or the lengths of sizes; the proportions of
 * wide, tall and ratio panels come from shape), the look is set with the ordinary plot setters, and the conventions
 * of the ratio pads are added afterwards.
 */
//**************************************************************************************************
Plot PlotManager::MakeBasePlot(const string& name, const PanelLayout& sizes, const BasePlotShape& shape)
{
  static const std::regex pattern(R"(^(1d|2d)(?:_(wide|tall))?(?:_([1-9]\d*)x([1-9]\d*))?(_ratio)?(_gap)?$)");
  std::smatch match;
  if (!std::regex_match(name, match, pattern)) {
    logger::error("Unknown base plot {}: the name must follow <type>[_wide|_tall][_<columns>x<rows>][_ratio][_gap] with type 1d or 2d (e.g. 1d, 1d_ratio, 2d, 1d_wide, 1d_3x1, 1d_2x1_ratio).", name);
    return Plot();
  }
  const bool zAxis = (match[1] == "2d");
  const string form = match[2];
  // more than 3 digits (no leading zeros) is more than 255 pads, and could overflow std::stoi
  if (match[3].length() > 3 || match[4].length() > 3) {
    logger::error("Base plot {} would have more than 255 pads.", name);
    return Plot();
  }
  const int32_t nCols = match[3].matched ? std::stoi(match[3]) : 1;
  const int32_t nRows = match[4].matched ? std::stoi(match[4]) : 1;
  const bool ratio = match[5].matched;
  const bool gap = match[6].matched;
  if (zAxis && ratio) {
    logger::error("Unknown base plot {}: ratio panels exist only for 1d base plots.", name);
    return Plot();
  }
  // touching 2d panels have one more pad, the shared colour scale
  const bool sharedScale = zAxis && nCols * nRows > 1 && !gap;
  if (int64_t{nCols} * nRows * (ratio ? 2 : 1) + (sharedScale ? 1 : 0) > 255) {
    logger::error("Base plot {} would have more than 255 pads.", name);
    return Plot();
  }

  // the arrangement of the panels, in units of the standard panel; a grid of 2d panels touching each other shares one colour scale,
  // in a cell right of the first row spanning all rows (its pad follows the panels of the first row)
  const double_t width = (form == "wide") ? shape.mAspectRatio : 1.;
  const double_t height = (form == "tall") ? shape.mAspectRatio : 1.;
  vector<vector<Panel>> rows;
  vector<uint8_t> ratioPads;
  vector<uint8_t> panelPads;
  uint8_t padID = 1;
  for (int32_t row = 0; row < nRows; ++row) {
    if (row > 0 && gap) rows.push_back({Gap()});
    vector<Panel> mainRow;
    for (int32_t col = 0; col < nCols; ++col) {
      if (col > 0 && gap) mainRow.push_back(Gap());
      mainRow.push_back((zAxis && !sharedScale) ? Panel(width, height).ColorScale() : Panel(width, height));
      panelPads.push_back(padID++);
    }
    if (sharedScale && row == 0) {
      mainRow.push_back(ColorScale().Span(1, static_cast<uint8_t>(nRows)));
      ++padID;
    }
    rows.push_back(mainRow);
    if (ratio) {
      vector<Panel> ratioRow;
      for (int32_t col = 0; col < nCols; ++col) {
        if (col > 0 && gap) ratioRow.push_back(Gap());
        ratioRow.push_back(Panel(width, shape.mRatioHeight));
        ratioPads.push_back(padID++);
      }
      rows.push_back(ratioRow);
    }
  }

  Plot plot(name, PanelLayout(sizes, rows));                            // with the look of the shipped plots (see PanelLayout::ApplyTo)
  if (sharedScale) plot.mSharedAxes.push_back({'Z', panelPads, true});  // part of the layout, like the axes of touching panels

  // conventions of the ratio pads: a line at 1, few divisions, the title in the middle of the short axis
  for (uint8_t ratioPad : ratioPads) {
    plot[ratioPad].SetRefFunc("1");
    plot[ratioPad]['Y'].SetNumDivisions(305).SetTitleCenter();
  }
  return plot;
}

//**************************************************************************************************
/**
 * Add base plot to the manager.
 */
//**************************************************************************************************
void PlotManager::Impl::AddBasePlot(Plot basePlot)
{
  if (basePlot.GetName().empty()) {
    // the empty plot MakeBasePlot returns for a name it cannot make was reported there
    if (!basePlot.GetPads().empty()) logger::error("Cannot add base plot without a name.");
    return;
  }
  // base plots are found by their name alone
  if (!basePlot.GetGroup().empty() && basePlot.GetGroup() != "BASE_PLOTS") logger::warning("The group {} of base plot {} is ignored: base plots have no group.", basePlot.GetGroup(), basePlot.GetName());
  basePlot.SetGroup("BASE_PLOTS");
  // base plots define the layout: their data would never be read (only the data of the plots is), and would define the frame,
  // take the first default styles and the first data numbers of every plot built on them
  for (auto& [padID, pad] : basePlot.GetPads()) {
    if (pad.GetData().empty() && !pad.GetFrame()) continue;
    logger::warning("The data or frame in pad {} of base plot {} is ignored: data belongs into the plots (shared data e.g. via a loop or a data template).", padID, basePlot.GetName());
    pad.GetData().clear();
    pad.mFrame.reset();
  }
  mBasePlots.erase(std::remove_if(mBasePlots.begin(), mBasePlots.end(),
                                  [&basePlot](const Plot& curBasePlot) {
                                    bool removePlot = curBasePlot.GetUniqueName() == basePlot.GetUniqueName();
                                    if (removePlot) logger::warning("Base plot {} already exists and will be replaced.", curBasePlot.GetName());
                                    return removePlot;
                                  }),
                   mBasePlots.end());
  mBasePlots.push_back(std::move(basePlot));
}

//**************************************************************************************************
/**
 * The base plot of the name (null if there is none).
 */
//**************************************************************************************************
Plot* PlotManager::Impl::FindBasePlot(const string& name)
{
  auto basePlot = std::find_if(mBasePlots.begin(), mBasePlots.end(), [&](const Plot& curBasePlot) { return curBasePlot.GetName() == name; });
  return (basePlot != mBasePlots.end()) ? &*basePlot : nullptr;
}

//**************************************************************************************************
/**
 * Add a plot showing the colours the data of a pad of a base plot gets when it sets none, in this order: the pad's own colour list
 * or gradient, else that of pad 0, else SciRooPlot's (as the painter takes them; the marker colours, which SetDefaultColors sets too).
 * A gradient is shown with its number of colours, or with 8 when that depends on the data.
 */
//**************************************************************************************************
void PlotManager::Impl::AddColorOverview(const string& name, const string& group, const string& basePlot, uint8_t padID)
{
  Plot* base = FindBasePlot(basePlot);
  if (!base) {
    logger::error("Colour overview {}: there is no base plot {} (add it with AddBasePlot before).", name, basePlot);
    return;
  }
  auto& pads = base->GetPads();
  if (padID == 0 || pads.find(padID) == pads.end()) {
    logger::error("Colour overview {}: base plot {} has no pad {}.", name, basePlot, padID);
    return;
  }
  auto colorsOf = [](const Plot::Pad& pad) -> optional<vector<color_t>> {
    if (pad.GetDefaultMarkerColors()) return pad.GetDefaultMarkerColors();
    const auto& gradient = pad.GetDefaultMarkerColorsGradient();
    if (!gradient.rgbEndpoints) return {};
    vector<color_t> colors;
    for (const auto& [r, g, b] : PlotPainter::GradientRGB(gradient.nColors.value_or(8), *gradient.rgbEndpoints))
      colors.emplace_back(r, g, b);
    return colors;
  };
  const auto padZero = pads.find(0);
  optional<vector<color_t>> colors = colorsOf(pads[padID]);
  if (!colors && padZero != pads.end()) colors = colorsOf(padZero->second);
  AddColorOverview(name, group, colors.value_or(PlotPainter::DefaultColors()));
}

//**************************************************************************************************
/**
 * Add a plot showing the given colours, by default those SciRooPlot gives to data without a colour of its own, each with its name and index.
 */
//**************************************************************************************************
void PlotManager::Impl::AddColorOverview(const string& name, const string& group, const vector<color_t>& colors)
{
  const vector<color_t>& shown = colors.empty() ? PlotPainter::DefaultColors() : colors;
  Plot plot(name, group);
  plot.SetDimensions(800, 800, true);
  plot[1].SetPosition(0., 0., 1., 1.);
  int32_t bestRows = 1;
  size_t bestCols = shown.size();
  double_t bestScore = -1;
  for (int32_t rows = 1; rows <= static_cast<int32_t>(shown.size()); ++rows) {
    size_t cols = (shown.size() + rows - 1) / rows;
    double_t cellW = 1.0 / cols;
    double_t cellH = 1.0 / rows;
    double_t area = cellW * cellH;
    double_t aspectPenalty = fabs(cellW - cellH);
    double_t score = area - 0.3 * aspectPenalty;
    if (score > bestScore) {
      bestScore = score;
      bestRows = rows;
      bestCols = cols;
    }
  }
  for (size_t i = 0; i < shown.size(); ++i) {
    size_t r = i / bestCols;
    size_t c = i % bestCols;
    double_t x = static_cast<double_t>(c) / bestCols;
    double_t y = 1.0 - static_cast<double_t>(r) / bestRows;
    double_t w = 1.0 / bestCols;
    double_t h = 1.0 / bestRows;
    // ROOT names the colours of its wheel (kRed+1) and calls 0 and 1 white and black; the others are known by their index only
    string label = shown[i].ToString();  // the index, or #rrggbb
    const auto [red, green, blue] = shown[i].ToFractions();
    if (const auto index = shown[i].GetIndex()) {
      if (const TColor* color = gROOT->GetColor(*index)) {
        string colorName = (*index == kWhite) ? "kWhite" : ((*index == kBlack) ? "kBlack" : color->GetName());
        if (str_starts_with(colorName, "k")) label = fmt::format("#splitline{{{}}}{{{}}}", colorName, *index);
      }
    }
    const bool dark = 0.299 * red + 0.587 * green + 0.114 * blue < 0.5;
    plot[1]
      .AddText(x, y, label)
      .SetSize(w, h)
      .SetFillStyle(1001)
      .SetFillColor(shown[i])
      .SetTextColor(dark ? kWhite : kBlack);
  }
  AddPlot(std::move(plot));
}

//**************************************************************************************************
/**
 * Whether a plot of the name and group matches the requested name and group regex (empty for an invalid expression, which is reported).
 */
//**************************************************************************************************
std::function<bool(const string&, const string&)> PlotManager::Impl::PlotMatcher(const string& name, const string& group)
{
  // groups are stored without trailing slashes: in a group copied from a path (group/sub/) the slash says where the group name ends
  string groupPattern = group;
  while (groupPattern.size() > 1 && groupPattern.back() == '/' && groupPattern[groupPattern.size() - 2] != '\\') {
    groupPattern.pop_back();
  }
  const bool endsHere = (groupPattern != group);
  if (endsHere) logger::info("Reading group '{}' as '{}' (the slash ends the group name).", group, groupPattern);
  const bool contains = Config::Get().MatchContains();
  const bool ignoreCase = Config::Get().MatchCaseInsensitive();
  // exact mode matches whole names anyway; contains mode must not take group/ for groupx
  RegexMatcher groupRegex = (endsHere && contains && RegexMatcher(groupPattern, contains, ignoreCase).IsValid())
                              ? RegexMatcher("(?:" + groupPattern + ")(?=/|$)", contains, ignoreCase)
                              : RegexMatcher::WithSubpaths(groupPattern, contains, ignoreCase);
  RegexMatcher nameRegex(name, contains, ignoreCase);
  if (!groupRegex.IsValid() || !nameRegex.IsValid()) {
    logger::error("'{}' is not a valid {} pattern{}.", groupRegex.IsValid() ? name : group, groupRegex.IsValid() ? "name" : "group", WildcardHint(name, group));
    return {};
  }
  return [groupRegex, nameRegex](const string& plotName, const string& plotGroup) { return groupRegex.Matches(plotGroup) && nameRegex.Matches(plotName); };
}

//**************************************************************************************************
/**
 * Hint for patterns written as shell wildcards (QA* instead of QA.*), empty if there are none.
 */
//**************************************************************************************************
string PlotManager::Impl::WildcardHint(const string& name, const string& group)
{
  const string groupPattern = RegexMatcher::FromWildcards(group);
  const string namePattern = RegexMatcher::FromWildcards(name);
  if (groupPattern.empty() && namePattern.empty()) return "";
  string suggestion = groupPattern.empty() ? "" : "group '" + groupPattern + "'";
  if (!namePattern.empty()) suggestion += (suggestion.empty() ? "name '" : " and name '") + namePattern + "'";
  return " (patterns are regular expressions: did you mean " + suggestion + "?)";
}

//**************************************************************************************************
/**
 * Save plots matching name and group regex to file.
 */
//**************************************************************************************************
bool PlotManager::Impl::SavePlots(const string& name, const string& group, const optional<string>& file) const
{
  ptree plotTree;
  const auto matches = PlotMatcher(name, group);
  if (!matches) return false;

  for (const vector<Plot>& plots : {std::ref(mBasePlots), std::ref(mPlots)}) {
    for (const Plot& plot : plots) {
      if (plot.GetGroup() != "BASE_PLOTS" && !matches(plot.GetName(), plot.GetGroup())) continue;
      plotTree.put_child(plot.GetUniqueName(), plot.GetPropertyTree());
    }
  }
  const auto path = Config::InfoFile(file, mProjectName, Config::Get().PlotsFile(mProjectName), "save the plots");
  return path && Config::WriteInfoFile(*path, plotTree, "the plots");
}

//**************************************************************************************************
/**
 * Function to load plots matching name and group regex from file.
 */
//**************************************************************************************************
bool PlotManager::Impl::LoadPlots(const string& name, const string& group, const optional<string>& file)
{
  uint32_t nMatched{};
  uint32_t nLoaded{};

  const auto matches = PlotMatcher(name, group);
  if (!matches) return false;

  const auto path = Config::InfoFile(file, mProjectName, Config::Get().PlotsFile(mProjectName), "load the plots");
  if (!path) return false;
  ptree fileTree;
  const string plotsFile = expand_path(*path).value_or("");
  if (std::error_code ec; !file && !std::filesystem::exists(plotsFile, ec)) {
    logger::error("No plots are saved for project {} yet: run its program first (it saves them with SaveProject).", mProjectName);
    return false;
  }
  try {
    using boost::property_tree::read_info;
    read_info(plotsFile, fileTree);
  } catch (const std::exception& e) {
    logger::error("Cannot load the plots: {}.", util::without_final_period(e.what()));
    return false;
  }

  // keys of the file that a plot does not read (misspelt, a part without its number, renamed in another version) are named: those the plot
  // written again does not hold (a file written by SciRooPlot holds no others)
  auto reportUnknownKeys = [&](const Plot& plot, const ptree& read) {
    vector<string> unknown;
    std::function<void(const ptree&, const ptree&, const string&)> compare = [&](const ptree& readNode, const ptree& writtenNode, const string& path) {
      std::map<string, size_t> occurrence;  // repeated keys (the rows of a legend) are compared in their order
      for (const auto& [key, child] : readNode) {
        auto [written, end] = writtenNode.equal_range(key);
        for (size_t i = occurrence[key]++; i > 0 && written != end; --i)
          ++written;
        if (written == end) {
          unknown.push_back(path + key);
        } else if (!child.empty()) {
          compare(child, written->second, path + key + ".");
        }
      }
    };
    compare(read, plot.GetPropertyTree(), "");
    if (unknown.empty()) return;
    const string what = (plot.GetGroup() == "BASE_PLOTS") ? fmt::format("Base plot {}", plot.GetName()) : "Plot " + Plot::Label(plot);
    logger::warning("{} ignores what it does not know in {}: {}.", what, plotsFile, util::join_strings(unknown, ", "));
  };

  uint32_t nPlotsInFile{};
  uint32_t nBasePlotsLoaded{};
  for (const auto& plotTree : fileTree) {
    // an entry without group or name (a damaged or hand-edited file) is skipped, the other plots are still loaded
    const auto curGroupValue = plotTree.second.get_optional<string>("group");
    const auto curNameValue = plotTree.second.get_optional<string>("name");
    if (!curGroupValue || !curNameValue) {
      logger::error("Could not load plot {} from file: it has no {}.", plotTree.first, curGroupValue ? "name" : "group");
      continue;
    }
    const string& curGroup = *curGroupValue;
    if (curGroup == "BASE_PLOTS") {
      try {
        Plot basePlot(plotTree.second);
        reportUnknownKeys(basePlot, plotTree.second);
        // loaded again by every call (e.g. group by group): replaced without the warning of AddBasePlot
        mBasePlots.erase(std::remove_if(mBasePlots.begin(), mBasePlots.end(), [&basePlot](const Plot& curBasePlot) { return curBasePlot.GetUniqueName() == basePlot.GetUniqueName(); }),
                         mBasePlots.end());
        AddBasePlot(std::move(basePlot));
        ++nBasePlotsLoaded;
      } catch (const std::exception& e) {
        logger::error("Could not load base plot {} from file: {}.", *curNameValue, util::without_final_period(e.what()));
      }
      continue;
    }
    ++nPlotsInFile;
    if (!matches(*curNameValue, curGroup)) continue;

    ++nMatched;
    try {
      Plot plot(plotTree.second);
      reportUnknownKeys(plot, plotTree.second);
      AddPlot(std::move(plot));
      ++nLoaded;
    } catch (const std::exception& e) {
      logger::error("Could not load plot {} from file: {}.", Plot::Label(*curNameValue, curGroup), util::without_final_period(e.what()));
    }
  }
  if (nPlotsInFile == 0 && nBasePlotsLoaded > 0) {
    // file containing only base plots
    logger::info("Loaded {}.", plural(nBasePlotsLoaded, "base plot"));
    return true;
  }
  if (nMatched == 0) {
    const string hint = WildcardHint(name, group);
    logger::error("Found no plots matching the request {}{}{} in {}{}{}{}.", logger::begin_color(logger::Color::Green), name, logger::end_color(), logger::begin_color(logger::Color::Yellow), group, logger::end_color(), hint.empty() ? " (plot .+ .+ list shows all plots of the project)" : hint);
  } else if (nLoaded == 0) {
    logger::error("{} matched the request but none could be loaded.", plural(nMatched, "plot"));
  } else if (nLoaded > 1) {
    logger::info("Found {} matching the request.", plural(nLoaded, "plot"));
  }
  return nLoaded != 0;
}

//**************************************************************************************************
/**
 * Generates plots matching name and group regex.
 */
//**************************************************************************************************
bool PlotManager::Impl::GeneratePlots(const string& mode, const string& name, const string& group)
{
  if (mode == "list") {
    logger::error("Mode 'list' exists only for the plot command: in a program, ListPlots() lists the plots.");
    return false;
  }
  if (!is_valid_plot_mode(mode)) {
    logger::error("{}", invalid_plot_mode_message(mode));
    return false;
  }
  // several modes at once (pdf,png): the data is read once, the plots are painted for each mode (bitmaps have their own scale);
  // what the first one reports is not repeated
  if (const auto modes = combined_plot_modes(mode); !modes.empty()) {
    bool allCreated = true;
    // the errors of the first mode (SciRooPlot's and ROOT's: data that cannot be read, plots that cannot be painted) are not repeated
    logger::error_memory_t firstErrors;
    firstErrors.outer = logger::error_memory();
    logger::error_memory() = &firstErrors;
    auto repeatedErrorsGuard = filter_root_messages([](Int_t level, Bool_t abort, const char* location, const char* msg) {
      return level >= kError && !abort && logger::error_memory() && !logger::error_memory()->Pass(fmt::format("{}: {}", location, msg));
    });
    auto restore = make_scope_guard([this, wasMuted = logger::muted(), outer = firstErrors.outer]() {
      logger::muted() = wasMuted;
      logger::error_memory() = outer;
      mFurtherMode = false;
    });
    for (const auto& single : modes) {
      allCreated = GeneratePlots(single, name, group) && allCreated;
      // a mode refused before anything was read or reported (html below) leaves the next one to say it all
      if (ROOT_VERSION_CODE < ROOT_VERSION(6, 42, 0) && single == "html") continue;
      logger::muted() = true;
      firstErrors.muteRecorded = true;
      mFurtherMode = true;
    }
    return allCreated;
  }
  // ROOT writes html files from 6.42 on; before, TPad::SaveAs does not know the ending and writes PostScript
  if constexpr (ROOT_VERSION_CODE < ROOT_VERSION(6, 42, 0)) {
    if (mode == "html") {
      logger::error("Mode html needs ROOT 6.42 or newer: ROOT {} cannot write html files.", gROOT->GetVersion());
      return false;
    }
  }
  // numbers are read (tables) and written (axis labels, values drawn as text, statistics boxes) by C functions following LC_NUMERIC:
  // in a program that set a locale with a decimal comma (Python's locale.setlocale) ROOT writes "0,5" beside "0.5" of fmt, and the
  // label "0," at the end of an axis; the plots are made with the C locale, the program keeps its own
  const string numericLocale = std::setlocale(LC_NUMERIC, nullptr);
  std::setlocale(LC_NUMERIC, "C");
  auto localeGuard = make_scope_guard([&numericLocale]() { std::setlocale(LC_NUMERIC, numericLocale.data()); });
  if (!mFurtherMode) mMissingBasePlots.clear();  // a missing base plot is reported once per call
  const bool isInteractiveMode = (mode == "show" || mode == "spread");
  const bool needsDisplay = isInteractiveMode || mode == "macro";
  // said once for all plots (a program plotting in memory has no project directory unless it sets one); print writes nothing
  if (!isInteractiveMode && mode != "print" && OutputFolder().empty() && !Config::Get().OutputDirOverride()) {
    // in a project (the plot command) the folder is set with srp, in a program with SetOutputDirectory
    const string how = (mProjectName.empty()) ? "SetOutputDirectory" : fmt::format("srp set {} outdir <folder> (or SetOutputDirectory in the program)", mProjectName);
    logger::error("No output directory was specified: set one with {} before writing plots in mode '{}'.", how, mode);
    return false;
  }
  // likewise a missing parent of the output directory, before anything is painted
  if (!isInteractiveMode && mode != "print" && !CreateOutputDirectory()) return false;
  // plotting uses multi-threading, the classic canvas and fewer ROOT messages; the settings of the calling program are restored afterwards
  const bool wasMTEnabled = ROOT::IsImplicitMTEnabled();
  const bool wasWebDisplay = gROOT->IsWebDisplay();
  const TString webDisplay = gROOT->GetWebDisplay();
  auto globalsGuard = make_scope_guard([wasMTEnabled, wasWebDisplay, webDisplay, wasBatch = gROOT->IsBatch()]() {
    gROOT->SetBatch(wasBatch);
    if (wasWebDisplay) gROOT->SetWebDisplay(webDisplay.Data());
    if (!wasMTEnabled) ROOT::DisableImplicitMT();
  });
  // gStyle keeps the scaled sizes while canvases are on screen; a program drawing on after writing files gets its own back
  auto styleGuard = make_scope_guard([isInteractiveMode]() {
    if (!isInteractiveMode) PlotPainter::RestoreStyle();
  });
  if (!wasMTEnabled) ROOT::EnableImplicitMT();
  gROOT->SetWebDisplay("off");
  auto quiet = ignore_root_messages_below(kWarning);
  // ROOT's "Something strange: num. of critical sectors not equal 2" for the empty lego plot that draws the frame of every 3d view, in
  // spherical coordinates over a narrow range (ROOT bug 66): the picture is the same as without it
  auto sectorsGuard = filter_root_messages([](Int_t, Bool_t, const char* location, const char*) { return TString(location) == "TView3D::FindThetaSectors"; });
  // the files opened and closed while plotting would leave gDirectory at gROOT: objects the caller makes afterwards
  // would no longer go into the file it had open
  TDirectory::TContext keepCurrentDirectory;
  mWrittenFiles.clear();

  // a caller that set ROOT's batch mode (gROOT->SetBatch) gets no windows; a canvas made then would still paint through gVirtualX,
  // which is the display interface once ROOT's graphics were initialised, and crash
  if (gROOT->IsBatch()) {
    if (needsDisplay) {
      logger::error("Mode '{}' needs a graphical display, but ROOT runs in batch mode (is DISPLAY set, or was gROOT->SetBatch called?).", mode);
      return false;
    }
  } else if (needsDisplay && !mHasDisplay) {
    // only the modes with windows probe the display: the probe maps a window, which takes the focus
    // determine OS dependent offset between window and frame
    // (GetWindowTopY gives the current coordinates of the window, but SetWindowPosition moves the frame instead of the window)
    mHasDisplay = false;
    TCanvas dummyCanvas("dummyCanvas", "dummyCanvas", 1, 1);
    if (auto canvasImp = dynamic_cast<TRootCanvas*>(dummyCanvas.GetCanvasImp())) {
      mHasDisplay = true;
      canvasImp->UnmapWindow();
      dummyCanvas.SetCanvasSize(1, 1);
      dummyCanvas.SetWindowPosition(50, 50);
      mWindowOffsetY = dummyCanvas.GetWindowTopY() - canvasImp->GetY();
    }
  }
  if (needsDisplay && !*mHasDisplay) {
    logger::error("Mode '{}' needs a graphical display (is DISPLAY set?).", mode);
    return false;
  }
  // all other modes draw in batch mode, which needs ROOT's batch graphics: once a window was opened (e.g. by the display check above),
  // gVirtualX is the interface to the display, and since ROOT 6.40 painting a batch canvas through it crashes
  TVirtualX* const displayGraphics = gVirtualX;
  if (!needsDisplay) gVirtualX = gGXBatch;
  auto graphicsGuard = make_scope_guard([displayGraphics]() { gVirtualX = displayGraphics; });
  // first determine which data needs to be loaded
  vector<Plot*> selectedPlots;

  const auto matches = PlotMatcher(name, group);
  if (!matches) return false;

  // only what the selected plots need is read: the requests of earlier calls and what they could not read are dropped (data read stays buffered)
  mReader.StartRequests();
  for (auto& plot : mPlots) {
    if (!matches(plot.GetName(), plot.GetGroup())) continue;
    selectedPlots.push_back(&plot);
    if (mode == "print") continue;  // printing the definitions needs no data

    RequestDataOf(plot);
  }

  if (selectedPlots.empty()) {
    logger::error("No plots were created: found no plots matching the request {}{}{} in {}{}{}{}.", logger::begin_color(logger::Color::Green), name, logger::end_color(), logger::begin_color(logger::Color::Yellow), group, logger::end_color(), WildcardHint(name, group));
    return false;
  }
  if (mode == "print") {
    bool allPrinted = true;
    for (auto plot : selectedPlots) {
      allPrinted = GeneratePlot(*plot, mode) && allPrinted;
    }
    return allPrinted;
  }

  set<string> sourcesToRead;
  // several modes at once: what the first mode could not read is not tried again
  const size_t nItemsToRead = (mFurtherMode) ? 0 : mReader.ItemsToRead(sourcesToRead);
  mReader.StartReading();
  auto remoteFilesGuard = make_scope_guard([this]() { mReader.CloseRemoteFiles(); });  // closed when the data is read
  // remote inputs are read from local copies (srp cache on), copied when first read and again when the remote file changed: every remote
  // open, also those of RDataFrame; afterwards ROOT reads through the cache only when asked to again (its default)
  // (set up only if an input to read is remote)
  const bool readsRemote = mReader.ReadsRemoteInputs(sourcesToRead);
  const string cacheDir = (readsRemote && Config::Get().CacheOn()) ? Config::Get().CacheFolder() : "";
  std::error_code cacheError;
  const bool useCache = !cacheDir.empty() && util::make_cache_folder(cacheDir, cacheError) && [&cacheDir]() {
    auto quiet = ignore_root_messages_below(kFatal);  // said below
    return TFile::SetCacheFileDir(cacheDir, false, true);
  }();
  if (!cacheDir.empty() && !useCache) logger::warning("Cannot use the cache folder {} (srp cache): it cannot be created or written. Reading remote inputs directly.", cacheDir);
  auto cacheGuard = make_scope_guard([useCache]() {
    if (useCache) TFile::SetCacheFileDir(TFile::GetCacheFileDir(), true, false);
  });
  auto cacheNoteGuard = filter_root_messages([](Int_t level, Bool_t, const char* location, const char*) { return level < kWarning && location && string(location) == "TFile::OpenFromCache"; });
  const size_t nInputs = mReader.ExpandInputsToRead(sourcesToRead);
  if (nItemsToRead) {
    logger::info("Reading {} from {}{}.", plural(nItemsToRead, "data item"), (nInputs) ? plural(nInputs, "input") + " in " : "", plural(sourcesToRead.size(), "data source"));
  }
  try {
    if (!mFurtherMode) mReader.FillBuffer();
    ReportMissingData(selectedPlots);
    SetUpJoinedFile(mode, selectedPlots);
    mExitInteractiveBrowsing = false;
    mDetached.reset();
    mBrowseCanvases.clear();
    mWindowLogScales.clear();
    if (isInteractiveMode) SetTerminalKeys(true);
    auto terminalKeysGuard = make_scope_guard([]() { SetTerminalKeys(false); });

    // generate plots
    bool allCreated = true;
    auto reportFailure = [&](Plot* plot) {
      ReportFailedPlot(*plot);
      allCreated = false;
    };
    if (mode == "show") {
      // plots are made when browsing reaches them (GeneratePlot browses through the ones made and returns when another one is needed)
      mBrowseCanvases.assign(selectedPlots.size(), nullptr);
      mBrowseSkip.assign(selectedPlots.size(), false);
      mBrowseIndex = 0;
      mBrowseForward = true;
      mShownIndex.reset();
      mBrowseHistory.clear();
      mBrowsePosition.reset();
      while (!mExitInteractiveBrowsing) {
        if (!GeneratePlot(*selectedPlots[mBrowseIndex], mode)) {
          reportFailure(selectedPlots[mBrowseIndex]);
          mBrowseSkip[mBrowseIndex] = true;  // continue in the direction browsing went
          auto next = NextBrowseIndex(mBrowseIndex, mBrowseForward);
          if (!next) break;
          mBrowseIndex = *next;
        }
      }
    } else {
      for (auto plot : selectedPlots) {
        if (!GeneratePlot(*plot, mode)) reportFailure(plot);
        if (mExitInteractiveBrowsing) break;
      }
    }
    if (isInteractiveMode) {
      ShowDetached();
      // the browsing window is hidden once browsing has ended, windows kept open stay until the user closes them
      for (const auto& browsed : mBrowseCanvases) {
        if (!browsed) continue;
        Hide(browsed.get());
      }
      WaitForOpenWindows();
    }
    bool closed = true;
    if (mGifPendingFrame) {
      mGifPendingFrame->SaveAs((mGifName + mGifLastFrameSuffix).data());
      mGifPendingFrame.reset();
      std::error_code gifError;
      closed = std::filesystem::is_regular_file(mGifName, gifError);
      if (closed) {
        logger::log("Saved {} to {}.", plural(mGifFrames, "plot"), InOutputFolder(mGifName));
      } else {
        logger::error("Could not write {}.", mGifName);
      }
    } else if (mPdfLastPage) {
      mPdfLastPage->Print((mPdfName + "]").data());  // closes the file without another page
      mPdfLastPage.reset();
      std::error_code pdfError;
      closed = std::filesystem::is_regular_file(mPdfName, pdfError);
      if (closed) {
        logger::log("Saved {} to {}.", plural(mPdfPages, "plot"), InOutputFolder(mPdfName));
      } else {
        logger::error("Could not write {}.", mPdfName);
      }
    }
    const bool saved = SaveOutputFile(mode, selectedPlots);
    return allCreated && saved && closed;
  } catch (const std::exception& e) {
    logger::error("An unexpected error occurred: {}.", util::without_final_period(e.what()));
    return false;
  }
}

//**************************************************************************************************
/**
 * The input data a plot needs.
 */
//**************************************************************************************************
void PlotManager::Impl::RequestDataOf(Plot& plot)
{
  for (const auto& refFunc : RefFuncsDrawn(plot))
    mReader.RequestData(refFunc->GetDataSource(), refFunc->GetName());
  for (auto& [padID, pad] : plot.GetPads()) {
    if (padID == 0) continue;  // data and frame of pad 0 are not drawn (AddPlot warns about the data), so they are not read either
    auto padData = pad.GetData();
    if (pad.GetFrame()) padData.push_back(pad.GetFrame());  // the frame of a pad is read like its data
    for (const auto& data : padData) {
      mReader.RequestData(data->GetDataSource(), data->GetName(), data->GetDataInfo());
      if (data->GetType() == "ratio") {
        const auto& ratio = std::dynamic_pointer_cast<Plot::Pad::Ratio>(data);
        mReader.RequestData(ratio->GetDenomDataSource(), ratio->GetDenomName(), ratio->GetDenomDataInfo());
      }
    }
  }
}

//**************************************************************************************************
/**
 * The summary of the data the plots cannot get, whether not found or failed to read (its details come with each plot).
 */
//**************************************************************************************************
void PlotManager::Impl::ReportMissingData(const vector<Plot*>& selectedPlots)
{
  if (mFurtherMode) return;  // several modes at once: the data is read once, its report given with the first mode
  uint32_t nAffectedPlots{};
  set<std::pair<string, string>> missingItems;  // (dataSource, name+suffix)
  for (auto plot : selectedPlots) {
    auto missing = GetMissingData(*plot);
    if (!missing.empty()) {
      ++nAffectedPlots;
      for (const auto& [dataSource, name, dataInfo] : missing) {
        missingItems.emplace(dataSource, name + dataInfo.GetNameSuffix());
      }
    }
  }
  if (nAffectedPlots > 0) {
    logger::error("{} of {} plots cannot be created due to {}.", nAffectedPlots, selectedPlots.size(), plural(missingItems.size(), "missing data item"));
  }
}

//**************************************************************************************************
/**
 * A written file or folder as the messages name it: by its path within the output directory (users know where that is).
 */
//**************************************************************************************************
string PlotManager::Impl::InOutputFolder(const string& path) const
{
  return std::filesystem::path(path).lexically_relative(OutputFolder()).string();
}

//**************************************************************************************************
/**
 * The file of a mode joining plots (pdf+, gif+, root+): named after the deepest group all its plots are in, next to the folder of that
 * group (plots of animations/legoRotation: animations/legoRotation.gif); plots without a common group: named after the project (plots
 * in a program without one), in the output directory. commonGroup: gets that group.
 */
//**************************************************************************************************
string PlotManager::Impl::JoinedFile(const vector<string>& groups, const string& ending, string* commonGroup) const
{
  optional<vector<string>> common;
  for (const auto& group : groups) {
    const vector<string> parts = split_string(group, '/');
    if (!common) {
      common = parts;
      continue;
    }
    common->erase(std::mismatch(common->begin(), common->end(), parts.begin(), parts.end()).first, common->end());
  }
  if (!common) common.emplace();
  string folder = OutputFolder();
  for (size_t i = 0; i + 1 < common->size(); ++i)
    folder += "/" + (*common)[i];
  if (commonGroup) *commonGroup = join_strings(*common, "/");
  const string base = common->empty() ? (mProjectName.empty() ? string("plots") : mProjectName) : common->back();
  const string file = folder + "/" + base + ending;
  // another output at that path (compared as on a case-insensitive file system): the file of a plot named like the common group in its
  // parent group (plot sub of group g: g/sub.pdf) in the mode writing a file per plot
  // the plots of the project (plot loads only those selected: the others from the list of the tab completion) and those defined here
  set<std::pair<string, string>> plots;
  for (const auto& plot : mPlots)
    plots.emplace(plot.GetName(), plot.GetGroup());
  if (!mProjectName.empty()) {
    std::ifstream tabComp(Config::Get().ProjectPath(mProjectName) / "tabcomp.csv");
    for (string line; std::getline(tabComp, line);) {
      if (const size_t comma = line.find(','); comma != string::npos) {
        plots.emplace(line.substr(0, comma), line.substr(comma + 1));
      }
    }
  }
  for (const auto& [name, group] : plots) {
    if (util::str_lower(OutputFolder() + "/" + group + "/" + name + ending) == util::str_lower(file)) {
      logger::warning("{} is also the file of plot {} in mode {}: the later run replaces the other.", InOutputFolder(file), Plot::Label(name, group), ending.substr(1));
      break;
    }
  }
  return file;
}

//**************************************************************************************************
/**
 * The frames of the gif of mode gif+ and the pages of the pdf of mode pdf+ are the plots that can be made, in the order they were
 * defined; the last frame closes a gif (its file name tells ROOT how the animation repeats).
 */
//**************************************************************************************************
void PlotManager::Impl::SetUpJoinedFile(const string& mode, const vector<Plot*>& selectedPlots)
{
  mGifName.clear();
  mGifPendingFrame.reset();
  mGifSize.reset();
  mGifSizeReported = false;
  mGifFrames = 0;
  mPdfName.clear();
  mPdfGroup.clear();
  mPdfPages = 0;
  mPdfLastPage.reset();
  const bool isPdf = (mode == "pdf+");
  const bool isGif = str_starts_with(mode, "gif+");
  if (!isGif && !isPdf) return;
  // plots that cannot be made are left out of the name here already (missing data, a missing base plot)
  auto hasBasePlot = [this](const Plot& plot) {
    return !plot.GetBasePlotName() || FindBasePlot(*plot.GetBasePlotName());
  };
  vector<string> groups;
  for (auto plot : selectedPlots) {
    if (!GetMissingData(*plot).empty() || plot->GetGroup().empty() || !hasBasePlot(*plot)) continue;
    groups.push_back(plot->GetGroup());
  }
  if (groups.empty()) return;
  if (isPdf) {
    mPdfName = JoinedFile(groups, ".pdf", &mPdfGroup);
    return;
  }
  // ROOT's syntax: +<centiseconds a frame is shown>; the last frame +NN plays the animation once, ++NN++ loops endlessly, +NN++RR repeats
  // it RR times (mode gif+[<centiseconds>[++[<repeats>]]], checked by is_valid_plot_mode)
  const size_t loopPos = mode.find("++");
  const string delay = (mode.size() > 4) ? mode.substr(4, (loopPos == string::npos) ? string::npos : loopPos - 4) : "50";
  const string repeats = (loopPos == string::npos) ? "" : mode.substr(loopPos + 2);
  mGifFrameSuffix = "+" + delay;
  mGifLastFrameSuffix = (loopPos == string::npos) ? mGifFrameSuffix : (repeats.empty() ? "++" + delay + "++" : "+" + delay + "++" + repeats);
  mGifName = JoinedFile(groups, ".gif");
}

//**************************************************************************************************
/**
 * What a plot that could not be made misses, with names close to those not found.
 */
//**************************************************************************************************
void PlotManager::Impl::ReportFailedPlot(Plot& plot)
{
  auto missingData = GetMissingData(plot);
  string message = fmt::format("Plot {} could not be created.", Plot::Label(plot));
  for (const auto& [dataSource, name, dataInfo] : missingData) {
    message += "\n         - missing " + DataReader::DataLocation(dataSource, name);
    if (!dataInfo.dataDims.empty()) message += " [" + dataInfo.GetDescription() + "]";
    message += mReader.MissingReason(dataSource, name);
  }
  logger::error("{}", message);
}

//**************************************************************************************************
/**
 * Modes root+ and data: the plots or their data in one ROOT file.
 */
//**************************************************************************************************
bool PlotManager::Impl::SaveOutputFile(const string& mode, const vector<Plot*>& selectedPlots)
{
  bool saved = true;
  if (mode == "root+") {
    saved = SavePlotsToRootFile();
  } else if (mode == "data") {
    set<std::pair<string, string>> keys;
    for (auto plot : selectedPlots) {
      for (const auto& [dataSource, name, dataInfo] : GetNeededData(*plot))
        keys.emplace(dataSource, name + dataInfo.GetNameSuffix());
    }
    saved = SaveDataToRootFile(keys);
  }
  return saved;
}

//**************************************************************************************************
/**
 * Reference function the painter draws in a pad of a plot, as merged with its base plot in GeneratePlot:
 * the pad's own, else the one of the base plot's pad, else the one of pad 0 of the plot, else of pad 0 of the base plot.
 * It is drawn in pads with data or a frame (it is read for every pad: a function costs nothing to make). An empty one (SetRefFunc(""))
 * means none and hides those further down the list.
 */
//**************************************************************************************************
shared_ptr<Plot::Pad::Data> PlotManager::Impl::RefFuncDrawnIn(Plot& plot, uint8_t padID)
{
  if (padID == 0) return nullptr;
  Plot* basePlot = (plot.GetBasePlotName()) ? FindBasePlot(*plot.GetBasePlotName()) : nullptr;
  auto refFuncOf = [](Plot* curPlot, uint8_t curPadID) -> shared_ptr<Plot::Pad::Data> {
    if (!curPlot) return nullptr;
    auto curPadIt = curPlot->GetPads().find(curPadID);
    return (curPadIt != curPlot->GetPads().end()) ? curPadIt->second.GetRefFunc() : nullptr;
  };
  for (const uint8_t curPadID : {padID, uint8_t{0}}) {
    if (auto refFunc = refFuncOf(&plot, curPadID)) return refFunc->GetName().empty() ? nullptr : refFunc;
    if (auto refFunc = refFuncOf(basePlot, curPadID)) return refFunc->GetName().empty() ? nullptr : refFunc;
  }
  return nullptr;
}

//**************************************************************************************************
/**
 * The reference functions of all pads of a plot: its own pads and those only its base plot has (such a pad gets an empty frame, and
 * with it its reference function, when the ranges of both axes are set for all pads).
 */
//**************************************************************************************************
vector<shared_ptr<Plot::Pad::Data>> PlotManager::Impl::RefFuncsDrawn(Plot& plot)
{
  vector<shared_ptr<Plot::Pad::Data>> refFuncs;
  for (auto& [padID, pad] : plot.GetPads()) {
    if (auto refFunc = RefFuncDrawnIn(plot, padID)) refFuncs.push_back(refFunc);
  }
  if (Plot* basePlot = (plot.GetBasePlotName()) ? FindBasePlot(*plot.GetBasePlotName()) : nullptr) {
    for (auto& [padID, pad] : basePlot->GetPads()) {
      if (plot.GetPads().count(padID)) continue;
      if (auto refFunc = RefFuncDrawnIn(plot, padID)) refFuncs.push_back(refFunc);
    }
  }
  return refFuncs;
}

//**************************************************************************************************
/**
 * The data a plot needs: reference functions, frames, data and the denominators of ratios.
 */
//**************************************************************************************************
vector<tuple<string, string, Plot::Pad::Data::data_info_t>> PlotManager::Impl::GetNeededData(Plot& plot)
{
  vector<tuple<string, string, Plot::Pad::Data::data_info_t>> needed;
  for (const auto& refFunc : RefFuncsDrawn(plot))
    needed.emplace_back(refFunc->GetDataSource(), refFunc->GetName(), refFunc->GetDataInfo());
  for (auto& [padID, pad] : plot.GetPads()) {
    if (padID != 0 && pad.GetFrame()) {
      needed.emplace_back(pad.GetFrame()->GetDataSource(), pad.GetFrame()->GetName(), pad.GetFrame()->GetDataInfo());
    }
    if (padID == 0) continue;  // data of pad 0 is not drawn (AddPlot warns about it), so it is not needed either
    for (const auto& data : pad.GetData()) {
      needed.emplace_back(data->GetDataSource(), data->GetName(), data->GetDataInfo());
      if (data->GetType() == "ratio") {
        const auto& ratio = std::dynamic_pointer_cast<Plot::Pad::Ratio>(data);
        needed.emplace_back(ratio->GetDenomDataSource(), ratio->GetDenomName(), ratio->GetDenomDataInfo());
      }
    }
  }
  return needed;
}

//**************************************************************************************************
/**
 * Determine which of a plot's required data entries are missing from the buffer.
 */
//**************************************************************************************************
vector<tuple<string, string, Plot::Pad::Data::data_info_t>> PlotManager::Impl::GetMissingData(Plot& plot)
{
  vector<tuple<string, string, Plot::Pad::Data::data_info_t>> missing;
  for (auto& item : GetNeededData(plot)) {
    const auto& [dataSource, name, dataInfo] = item;
    auto sourceIt = mReader.Buffer().find(dataSource);
    if (sourceIt != mReader.Buffer().end()) {
      auto nameIt = sourceIt->second.find(name + dataInfo.GetNameSuffix());
      if (nameIt != sourceIt->second.end() && nameIt->second) continue;  // found and not null
    }
    missing.push_back(std::move(item));
  }
  return missing;
}

//**************************************************************************************************
/**
 * The plot on top of its base plot, with the log scales switched in its window (key l); nothing if its base plot is missing.
 */
//**************************************************************************************************
optional<Plot> PlotManager::Impl::FullPlot(const Plot& plot)
{
  Plot fullPlot;
  if (plot.GetBasePlotName()) {
    const string& basePlotName = *plot.GetBasePlotName();
    if (const Plot* basePlot = FindBasePlot(basePlotName)) {
      fullPlot = *basePlot;
    } else {
      if (mMissingBasePlots.insert(basePlotName).second) {
        // MakeBasePlot is the way out only for a name it knows (2d ratio panels it refuses itself)
        static const std::regex shipped(R"(^(1d|2d)(?:_(wide|tall))?(?:_[1-9]\d*x[1-9]\d*)?(?:_ratio)?(?:_gap)?$)");
        if (std::regex_match(basePlotName, shipped)) {
          logger::error("Could not find base plot {}: add it with AddBasePlot(PlotManager::MakeBasePlot(\"{}\")) or define it yourself.", basePlotName, basePlotName);
        } else {
          logger::error("Could not find base plot {}: add a plot of that name with AddBasePlot (MakeBasePlot makes the layouts 1d, 1d_ratio, 2d, 1d_2x1, ...).", basePlotName);
        }
      }
      return nullopt;
    }
  }
  WarnReshaped(fullPlot, plot);
  fullPlot += plot;
  if (auto switched = mWindowLogScales.find(fullPlot.GetUniqueName()); switched != mWindowLogScales.end()) {
    for (const auto& [axis, isLog] : switched->second) {
      fullPlot[axis.first][axis.second].SetLog(isLog);
    }
  }
  return fullPlot;
}

//**************************************************************************************************
/**
 * A plot whose own width or height changes the width / height ratio of its base plot by more than 2%: the margins, tick lengths and
 * text sizes of the base plot are made for its proportions, so they come out squeezed or stretched (warned once per plot). A base plot
 * made for the proportions keeps them right: the _wide or _tall form of a shipped one, a BasePlotShape, or a plot of the same ratio,
 * only larger.
 */
//**************************************************************************************************
void PlotManager::Impl::WarnReshaped(const Plot& basePlot, const Plot& plot)
{
  if (!plot.GetBasePlotName() || (!plot.GetWidth() && !plot.GetHeight()) || !basePlot.GetWidth() || !basePlot.GetHeight()) return;
  const int32_t baseWidth = *basePlot.GetWidth(), baseHeight = *basePlot.GetHeight();
  const int32_t width = plot.GetWidth().value_or(baseWidth), height = plot.GetHeight().value_or(baseHeight);
  const double_t baseRatio = static_cast<double_t>(baseWidth) / baseHeight, ratio = static_cast<double_t>(width) / height;
  if (std::abs(ratio / baseRatio - 1.) <= 0.02 || !mReshapedPlots.insert(plot.GetUniqueName()).second) return;
  // the forms of a shipped base plot nearer to the proportions: the next one of tall, plain and wide, or one with its own aspect ratio
  const string& baseName = *plot.GetBasePlotName();
  static const std::regex shipped(R"(^(1d|2d)(?:_(wide|tall))?((?:_[1-9]\d*x[1-9]\d*)?(?:_ratio)?(?:_gap)?)$)");
  std::smatch parts;
  string fitting;
  if (std::regex_match(baseName, parts, shipped)) {
    const string form = (ratio > baseRatio) ? "wide" : "tall";
    const string shape = fmt::format("MakeBasePlot(\"{}_{}{}\", PanelLayout(), BasePlotShape().SetAspectRatio(...))", parts[1].str(), form, parts[3].str());
    if (parts[2].str() == form) {
      fitting = ": " + shape;
    } else if (parts[2].matched) {  // from wide towards tall or back: the plain form lies between them
      fitting = fmt::format(": MakeBasePlot(\"{}{}\"), or {}", parts[1].str(), parts[3].str(), shape);
    } else {
      fitting = fmt::format(": MakeBasePlot(\"{}_{}{}\"), or {}", parts[1].str(), form, parts[3].str(), shape);
    }
  }
  logger::warning(
    "Plot {}: its dimensions {} x {} change the proportions of its base plot {} ({} x {}), whose margins, tick lengths and text "
    "sizes are made for those: they come out distorted. A base plot made for the new proportions keeps them right{}; to make "
    "the plot larger, keep the width / height ratio of its base plot.",
    Plot::Label(plot), width, height, baseName, baseWidth, baseHeight, fitting);
}

//**************************************************************************************************
/**
 * Generates plot. With repainted, a plot of an interactive mode is handed back instead of being shown.
 */
//**************************************************************************************************
bool PlotManager::Impl::GeneratePlot(Plot& plot, const string& mode, shared_ptr<TCanvas>* repainted)
{
  const bool isInteractiveMode = (mode == "show" || mode == "spread");

  if (plot.GetGroup().empty()) {
    logger::error("No group was specified for plot {}.", plot.GetName());
    return false;
  }
  if (mode == "data") return GetMissingData(plot).empty();  // the input data is written as read: nothing is painted, no base plot needed
  auto withBasePlot = FullPlot(plot);
  if (!withBasePlot) return false;
  Plot& fullPlot = *withBasePlot;
  if (mode == "print") {
    logger::print("Settings of plot {}:", Plot::Label(fullPlot));
    Plot::Print(fullPlot.GetPropertyTree(), "");
    return true;
  }

  // a range whose ends were set one by one (SetMinRange, SetMaxRange, also one in the base plot and one in the plot) can end up inverted:
  // it is ignored, as SetRange ignores an inverted one
  for (auto& [padID, pad] : fullPlot.mPads) {
    for (auto& [axisLabel, axis] : pad.mAxes) {
      if (axis.mRange.min && axis.mRange.max && *axis.mRange.min >= *axis.mRange.max) {
        logger::warning("Plot {}: the range [{}, {}] of axis {} in pad {} is ignored: its minimum is not below its maximum.", Plot::Label(fullPlot), *axis.mRange.min, *axis.mRange.max, axisLabel, padID);
        axis.mRange = {};
      }
    }
    for (auto& data : pad.mData) {
      for (auto [range, axisName] : {std::pair{&data->mRangeX, 'x'}, std::pair{&data->mRangeY, 'y'}}) {
        if (range->min && range->max && *range->min >= *range->max) {
          logger::warning("Plot {}: the {} range [{}, {}] of {} is ignored: its minimum is not below its maximum.", Plot::Label(fullPlot), axisName, *range->min, *range->max, DataReader::DataLocation(data->GetDataSource(), data->GetName()));
          *range = {};
        }
      }
    }
  }

  // the personal scale settings only change the number of pixels of plots on screen and of bitmap files, vector files do not depend on them
  const bool isBitmapMode = (mode == "png") || (mode == "jpg") || str_starts_with(mode, "gif");
  PlotPainter painter(isInteractiveMode ? Config::Get().ScreenScale() : (isBitmapMode ? Config::Get().BitmapScale() : 1.), isInteractiveMode);
  gROOT->SetBatch(!isInteractiveMode && mode != "macro");
  auto sharedAxes = fullPlot.GetSharedAxes();
  // a pad named by ShareAxis that the plot does not define is left out (it would otherwise be created, covering the whole canvas)
  for (auto& [axisLabel, axisGroups] : sharedAxes) {
    for (auto& group : axisGroups) {
      auto undefined = [&, axisLabel = axisLabel](uint8_t padID) {
        if (fullPlot.GetPads().count(padID)) return false;
        logger::warning("Plot {}: pad {} is left out of the pads sharing the {} axis: the plot has no pad {}.", Plot::Label(fullPlot), padID, axisLabel, padID);
        return true;
      };
      group.pads.erase(std::remove_if(group.pads.begin(), group.pads.end(), undefined), group.pads.end());
    }
    axisGroups.erase(std::remove_if(axisGroups.begin(), axisGroups.end(), [](const auto& group) { return group.pads.size() < 2; }), axisGroups.end());
  }
  for (auto it = sharedAxes.begin(); it != sharedAxes.end();) {
    it = (it->second.empty()) ? sharedAxes.erase(it) : std::next(it);
  }
  // labels and titles a layout hides towards touching panels: shown where a panel has no flat frame, which is known after a first paint
  const auto& pads = fullPlot.GetPads();
  const bool hidesLabels = std::any_of(pads.begin(), pads.end(), [](const auto& pad) { return !pad.second.GetHiddenNextTo().empty(); });
  static uint64_t nPainted{};
  shared_ptr<TCanvas> canvas((sharedAxes.empty() && !hidesLabels) ? Paint(painter, fullPlot).release() : ApplySharedAxes(painter, fullPlot, sharedAxes).release(), canvas_deleter_t{++nPainted});
  if (!canvas) return false;
  PaintedCanvases()[canvas.get()] = nPainted;
  if (isBitmapMode) WarnNonAsciiTexts(canvas.get());
  // at verbosity debug: what the plot shows, pad by pad (for scripts and agents)
  if (!logger::muted() && logger::detail::verbosity() >= logger::detail::level::debug) LogReport(fullPlot, canvas.get(), painter);

  if (TColor::GetFreeColorIndex() > std::numeric_limits<int16_t>::max()) {
    // ROOT colour indices are of type short, which limits the number of custom colours
    logger::throw_out_of_range("Too many custom colours in one session.");
  }
  // if interactive mode is specified, open window instead of saving the plot
  if (repainted) {
    *repainted = canvas;
    return true;
  }
  if (isInteractiveMode) return BrowseInteractively(fullPlot, mode, canvas);

  return WriteOutput(fullPlot, mode, canvas, painter.GetMapPalettes());
}

//**************************************************************************************************
/**
 * Logs that the plot was made.
 */
//**************************************************************************************************
void PlotManager::Impl::LogCreated(const Plot& plot) const
{
  if (!mFurtherMode) logger::log("Created plot {}.", Plot::Label(plot));
}

//**************************************************************************************************
/**
 * Shows the plot in a window instead of saving it: in mode spread next to the others, in mode show in the browsing window, where
 * the keys move to other plots until the window is closed.
 */
//**************************************************************************************************
bool PlotManager::Impl::BrowseInteractively(const Plot& fullPlot, const string& mode, shared_ptr<TCanvas> canvas)
{
  LogCreated(fullPlot);
  if (mode == "spread") {
    OpenWindow(canvas);
    gSystem->ProcessEvents();  // draws the window, and the windows already open react while the next plot is made
    const char terminalKey = TerminalKey();
    if (terminalKey == 'q' || terminalKey == 'x') {
      CloseOpenWindows();
      mExitInteractiveBrowsing = true;  // no further plots
    }
    if (terminalKey == 'h') LogWindowKeys();
    return true;
  }
  KeepOnClose(canvas.get());
  // the plot is shown in the browsing window (where the previous plot was), which keeps it until browsing moves on
  size_t current = mBrowseIndex;
  // made before when browsing comes back to it past a plot that failed: replaced by the new one
  shared_ptr<TCanvas> previous = mBrowseCanvases[current];
  mBrowseCanvases[current] = canvas;
  if (mBrowsePosition) {
    ShowAt(canvas.get(), mBrowsePosition->first, mBrowsePosition->second);
  } else {
    canvas->Show();
  }
  if (previous) {
    Hide(previous.get());
    previous.reset();
  }
  if (mShownIndex && *mShownIndex != current && mBrowseCanvases[*mShownIndex]) Hide(mBrowseCanvases[*mShownIndex].get());
  mShownIndex = current;
  // the plots under the one shown, as on a stack: detaching the plot uncovers the one shown before it
  auto putOnTop = [this](size_t index) {
    mBrowseHistory.erase(std::remove(mBrowseHistory.begin(), mBrowseHistory.end(), index), mBrowseHistory.end());
    mBrowseHistory.push_back(index);
  };
  putOnTop(current);
  ShowDetached();
  bool boxClicked = false;
  // an event stays the canvas' current one until the next: the one a canvas has when it is shown again is old (e.g. the key that left it)
  auto oldEvent = CanvasEvent(canvas.get());
  // browsing moves on to plot target, at mBrowsePosition: shown at once if it was made already, otherwise GeneratePlots makes it (returns true)
  auto browseTo = [&](size_t target) {
    mBrowseIndex = target;
    if (!mBrowseCanvases[target]) return true;
    if (mShownIndex) Hide(canvas.get());
    current = target;
    canvas = mBrowseCanvases[current];
    ShowAt(canvas.get(), mBrowsePosition->first, mBrowsePosition->second);
    mShownIndex = current;
    putOnTop(current);
    oldEvent = CanvasEvent(canvas.get());
    ShowDetached();
    return false;
  };
  while (!gSystem->ProcessEvents() && gROOT->GetSelectedPad()) {
    bool closeAll = false;
    HandleOpenWindows(closeAll);
    const char terminalKey = TerminalKey();
    const bool newEvent = (CanvasEvent(canvas.get()) != oldEvent);
    const char windowKey = (newEvent && canvas->GetEvent() == kKeyPress) ? static_cast<char>(canvas->GetEventX()) : 0;
    const char key = (terminalKey) ? terminalKey : windowKey;
    if (closeAll || key == 'x' || terminalKey == 'q') {
      CloseOpenWindows();
      mExitInteractiveBrowsing = true;
      break;
    }
    if (IsClosed(canvas.get()) || windowKey == 'q') {
      mExitInteractiveBrowsing = true;
      break;
    }
    if (key == 'h') {
      // asked for: shown at any verbosity
      logger::print("Keys in the window or the terminal: s next plot, a previous plot, d moves the plot into a window of its own, c copies the plot to the clipboard, p saves it (as pdf, or in the mode of srp plotmode), q quits, x closes all windows.");
      logger::print("In the window: l with the pointer on an axis switches its log scale.");
      logger::print("A double-click on the right or left half browses as well, one on a box or shape reports its position, one on an axis or colour scale its range.");
      oldEvent = ConsumeEvent(canvas.get());
      gSystem->Sleep(20);
      continue;
    }
    if (key == 'c' || key == 'p' || windowKey == 'l') {
      if (key == 'c') {
        CopyToClipboard(canvas.get());
      } else if (key == 'p') {
        SaveShown(canvas.get());
      } else if (auto repainted = SwitchLog(canvas.get())) {
        // the plot painted again takes the place of the one shown
        KeepOnClose(repainted.get());
        ShowAt(repainted.get(), canvas->GetWindowTopX(), canvas->GetWindowTopY());
        Hide(canvas.get());
        mBrowseCanvases[current] = repainted;
        canvas = repainted;
      }
      oldEvent = ConsumeEvent(canvas.get());
      gSystem->Sleep(20);
      continue;
    }
    bool isClick = newEvent && canvas->GetEvent() == kButton1Double;
    bool isValidKey = (key == 'a' || key == 's');
    bool isDetachKey = (key == 'd');
    if (isDetachKey && *NextBrowseIndex(current, true) == current) {
      oldEvent = CanvasEvent(canvas.get());  // the last plot left to browse stays in the browsing window
    } else if (isDetachKey) {
      // the plot moves into a window of its own, one step right and down from the browsing window, and is in front;
      // the browsing window shows the plot shown before it (the next one if there was none). Window managers put the window mapped last in front:
      // the plot is hidden and shown in its window only after the browsing window shows the other plot (ShowDetached)
      const int32_t browseX = canvas->GetWindowTopX();
      const int32_t browseY = canvas->GetWindowTopY();
      Hide(canvas.get());
      mDetached = {canvas, {browseX, browseY}};
      mBrowsePosition = std::make_pair(browseX, browseY);
      const string uniqueName = canvas->GetTitle();  // <name>:<group>
      const size_t separator = uniqueName.rfind(':');
      logger::log("Detached plot {}.", Plot::Label(uniqueName.substr(0, separator), uniqueName.substr(separator + 1)));
      mBrowseSkip[current] = true;  // no longer browsed
      mBrowseCanvases[current] = nullptr;
      mShownIndex.reset();
      mBrowseHistory.pop_back();
      mBrowseForward = true;
      if (browseTo((mBrowseHistory.empty()) ? *NextBrowseIndex(current, true) : mBrowseHistory.back())) break;
    } else if (auto report = (isClick) ? ClickReport(canvas.get()) : nullopt) {
      if (!boxClicked) logger::print("{}", *report);  // asked for: shown at any verbosity
      boxClicked = true;
    } else if (isClick || isValidKey) {
      // browsing goes round: after the last plot comes the first one, before the first one the last one (plots in between are not made)
      mBrowseForward = (isValidKey) ? (key == 's') : ((double_t)canvas->GetEventX() / (double_t)canvas->GetWw() > 0.5);
      auto target = NextBrowseIndex(current, mBrowseForward);
      if (target && *target != current) {
        mBrowsePosition = std::make_pair(canvas->GetWindowTopX(), canvas->GetWindowTopY());
        if (browseTo(*target)) break;
      } else {
        oldEvent = CanvasEvent(canvas.get());  // a single plot: nothing to change to
      }
    } else {
      boxClicked = false;
    }
    gSystem->Sleep(20);
  }
  return true;
}

//**************************************************************************************************
/**
 * Writes the plot to its file in the output directory, or a frame of the gif or a page of the pdf being made (mode root+ keeps the canvas for the ROOT file
 * written at the end of the run, mode data writes no file per plot). mapPalettes: the pads drawing a map with the commands setting their palettes.
 */
//**************************************************************************************************
bool PlotManager::Impl::WriteOutput(Plot& fullPlot, const string& mode, const shared_ptr<TCanvas>& canvas, const map<uint8_t, string>& mapPalettes)
{
  if (!CreateOutputDirectory()) return false;
  const bool isMacroMode = (mode == "macro");
  const bool isGifMode = str_starts_with(mode, "gif+");

  // a histogram drawn more than once in a pad (the axis histogram for the axes and again for the grid) is one object with several
  // entries in the pad: where the canvas itself is stored, each entry gets its own copy, since a macro would declare the object twice
  // (for 2D histograms this does not compile) and a canvas read back from a file and deleted without being drawn would delete it twice
  if (mode == "root+" || mode == "macro" || mode == "root" || mode == "xml") {
    std::function<void(TPad*)> cloneRedrawnHistograms;
    cloneRedrawnHistograms = [&](TPad* pad) {
      set<TObject*> drawnObjects;
      int32_t nClones{};
      for (auto link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
        TObject* object = link->GetObject();
        if (auto subPad = dynamic_cast<TPad*>(object)) {
          cloneRedrawnHistograms(subPad);
        } else if (!drawnObjects.insert(object).second && object->InheritsFrom(TH1::Class())) {
          auto clone = static_cast<TH1*>(object->Clone((string(object->GetName()) + "_" + std::to_string(++nClones)).data()));
          clone->SetDirectory(nullptr);
          clone->SetBit(kCanDelete);
          clone->SetBit(kCannotPick);  // only repaints axes or grid: a click goes to the objects below it
          link->SetObject(clone);
        }
      }
    };
    cloneRedrawnHistograms(canvas.get());
  }
  // the setup of a pad (palette, text format, kept axis ranges ...) is a TExec before its frame; a macro draws them in that order, and the
  // frame drawn without SAME clears the pad, setup included: a copy drawn right before the pad in the pad holding it runs before it is painted
  if (isMacroMode) {
    std::function<void(TPad*)> copySetups;
    copySetups = [&](TPad* pad) {
      for (auto link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
        auto subPad = dynamic_cast<TPad*>(link->GetObject());
        if (!subPad) continue;
        copySetups(subPad);
        // not always the first primitive: a colour-scale cell gets it once its scale is drawn, and painting on a display puts the frame in front
        TExec* setup{nullptr};
        for (auto* primitive : *subPad->GetListOfPrimitives()) {
          if (primitive->InheritsFrom(TExec::Class()) && str_starts_with(primitive->GetName(), "setup_pad_")) {
            setup = static_cast<TExec*>(primitive);
            break;
          }
        }
        if (!setup) continue;
        auto copy = new TExec(setup->GetName(), setup->GetTitle());
        copy->SetBit(kCanDelete);
        pad->GetListOfPrimitives()->AddBefore(link, copy);
      }
    };
    copySetups(canvas.get());
  }

  if (mode == "root+") {
    mCanvasRegistry[fullPlot.GetUniqueName()] = canvas;
    LogCreated(fullPlot);
    return true;
  }
  if (isGifMode && !mGifName.empty()) {
    // ROOT appends every frame at its own size, but the gif has the size of the first: viewers cut larger frames
    const std::pair<uint32_t, uint32_t> size{canvas->GetWw(), canvas->GetWh()};
    if (!mGifSize) {
      const string folderName = std::filesystem::path(mGifName).parent_path().string();
      std::error_code ec;
      std::filesystem::create_directories(folderName, ec);
      if (ec) {
        logger::error("Could not create output directory {}: {}.", folderName, ec.message());
        return false;
      }
      // the frames are appended to the file: a gif of an earlier run goes now that there is a first frame (it stays if no plot can be made)
      gSystem->Unlink(mGifName.data());
      mGifSize = size;
    } else if (size != *mGifSize && !mGifSizeReported) {
      logger::warning("The frames of {} differ in size: plot {} is {}x{}, the first frame {}x{}. Viewers show every frame in the size of the first.", InOutputFolder(mGifName), Plot::Label(fullPlot), size.first, size.second, mGifSize->first, mGifSize->second);
      mGifSizeReported = true;
    }
    // the frame before is written now that this one is painted; this one waits for the next (or closes the gif at the end)
    if (mGifPendingFrame) mGifPendingFrame->SaveAs((mGifName + mGifFrameSuffix).data());
    mGifPendingFrame = canvas;
    ++mGifFrames;
    LogCreated(fullPlot);
    return true;
  }

  float_t previousLineScalePS = gStyle->GetLineScalePS();
  auto lineScaleGuard = make_scope_guard([previousLineScalePS]() { gStyle->SetLineScalePS(previousLineScalePS); });
  if ((mode == "pdf") || (mode == "pdf+") || (mode == "eps") || (mode == "ps")) {
    float_t paperWidthCm{};
    float_t paperHeightCm{};
    gStyle->GetPaperSize(paperWidthCm, paperHeightCm);
    double_t canvasWidthPx = canvas->GetWw();
    double_t canvasHeightPx = canvas->GetWh();
    double_t aspectRatio = canvasHeightPx / canvasWidthPx;
    double_t pageWidthCm = (aspectRatio <= paperHeightCm / paperWidthCm) ? paperWidthCm : paperHeightCm / aspectRatio;
    double_t pageWidthPt = pageWidthCm / 2.54 * 72.;
    gStyle->SetLineScalePS(4. * pageWidthPt / canvasWidthPx);
  }
  // ROOT writes images into PDF files only from version 6.42 on: before, they are missing there. Said once per run (a logo is usually
  // on every plot), instead of ROOT's own warning for every image, which is silenced when the file is written
  bool silenceNoPdfImages = false;
  if constexpr (ROOT_VERSION_CODE < ROOT_VERSION(6, 42, 0)) {
    static bool warnedNoPdfImages = false;
    auto hasImages = [](auto& pad) {
      return pad.first != 0 && !pad.second.GetImageBoxes().empty();  // pad 0 is not drawn
    };
    silenceNoPdfImages = (mode == "pdf" || mode == "pdf+") && std::any_of(fullPlot.GetPads().begin(), fullPlot.GetPads().end(), hasImages);
    if (silenceNoPdfImages && !warnedNoPdfImages) {
      logger::warning("Images are missing in the pdf files: ROOT {} cannot write them there (from 6.42 on it can). Use eps or png for plots with images.", gROOT->GetVersion());
      warnedNoPdfImages = true;
    }
  }
  // only ROOT's "PDF not implemented yet" of TASImage::Paint is dropped (SciRooPlot warned above), every other message passes
  auto noPdfImagesGuard = filter_root_messages([silenceNoPdfImages](Int_t, Bool_t, const char* location, const char* msg) {
    return silenceNoPdfImages && TString(location) == "TASImage::Paint" && TString(msg).Contains("PDF");
  });
  if (mode == "pdf+") {
    if (mPdfName.empty()) return false;
    // the first page opens the file ('[' writes no page); every plot is a page with a bookmark: its name, with the groups below the one all share
    if (!mPdfPages) {
      const string folderName = std::filesystem::path(mPdfName).parent_path().string();
      std::error_code ec;
      std::filesystem::create_directories(folderName, ec);
      if (ec) {
        logger::error("Could not create output directory {}: {}.", folderName, ec.message());
        return false;
      }
      std::error_code writtenError;
      if (std::filesystem::is_regular_file(mPdfName, writtenError) && gSystem->AccessPathName(mPdfName.data(), kWritePermission)) {
        logger::error("Could not write {}.", mPdfName);
        mPdfName.clear();  // said once
        return false;
      }
      canvas->Print((mPdfName + "[").data());
    }
    const string& group = fullPlot.GetGroup();
    const string below = (group.size() > mPdfGroup.size()) ? group.substr(mPdfGroup.empty() ? 0 : mPdfGroup.size() + 1) + "/" : "";
    canvas->Print(mPdfName.data(), ("Title:" + below + fullPlot.GetName()).data());
    mPdfLastPage = canvas;
    ++mPdfPages;
    LogCreated(fullPlot);
    return true;
  }

  // names that become C++ identifiers in macros must not contain special characters and must not be keywords (a plot named "auto")
  auto sanitize = [](string s) {
    for (auto& c : s) {
      if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') c = '_';
    }
    if (!s.empty() && std::isdigit(static_cast<unsigned char>(s.front()))) s = "_" + s;
    static const set<string> keywords = {
      "alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor", "bool", "break", "case", "catch", "char", "char8_t", "char16_t", "char32_t", "class", "compl", "concept", "const", "consteval", "constexpr", "constinit", "const_cast", "continue", "co_await", "co_return", "co_yield", "decltype", "default", "delete", "do", "double", "dynamic_cast", "else", "enum", "explicit", "export", "extern", "false", "float", "for", "friend", "goto", "if", "inline", "int", "long", "mutable", "namespace", "new", "noexcept", "not", "not_eq", "nullptr", "operator", "or", "or_eq", "private", "protected", "public", "register", "reinterpret_cast", "requires", "return", "short", "signed", "sizeof", "static", "static_assert", "static_cast", "struct", "switch", "template", "this", "thread_local", "throw", "true", "try", "typedef", "typeid", "typename", "union", "unsigned", "using", "virtual", "void", "volatile", "wchar_t", "while", "xor", "xor_eq"};
    // nor names ROOT's interpreter knows as a type (std::ratio, std::vector, TH1, ...) or a function of the C library (rand, abort, ...):
    // the macro function would be ambiguous; nor main, which must return int
    if (keywords.count(s) || s == "main" || gInterpreter->CheckClassInfo(s.data(), false, false) || gInterpreter->CheckClassTemplate(s.data()) ||
        gROOT->GetGlobalFunction(s.data(), nullptr, false)) {
      s += "_";
    }
    return s;
  };

  // the ending is the mode (the modes without a file per plot returned before)
  const string fileEnding = (isMacroMode) ? ".C" : ((isGifMode) ? ".gif" : "." + mode);
  // ROOT converts the names of all drawn objects to valid variable names, but not the one of the canvas itself
  if (isMacroMode) canvas->SetName(sanitize(canvas->GetName()).data());

  string fileName = fullPlot.GetName();
  // ROOT names the macro function after the file, so it must be a valid identifier as well
  if (isMacroMode) fileName = sanitize(fileName);

  // create output folders and files
  string folderName = OutputFolder() + "/" + fullPlot.GetGroup();
  string fullName = folderName + "/" + fileName + fileEnding;
  // names that would give the same file, as the sanitised macro names (eff-pi and eff_pi) or names differing only in case on a
  // case-insensitive file system (Eff and eff, the default of macOS): the later plot gets a number, so it does not replace the earlier one
  const string plotID = Plot::Label(fullPlot);
  auto fileKey = [&](const string& name) {
    return util::str_lower(folderName + "/" + name + fileEnding);
  };
  string uniqueName = fileName;
  for (int32_t n = 2; mWrittenFiles.count(fileKey(uniqueName)) && mWrittenFiles[fileKey(uniqueName)] != plotID; ++n) {
    uniqueName = fileName + "_" + std::to_string(n);
  }
  if (uniqueName != fileName) {
    logger::warning("Plot {} is saved as {}{}, since plot {} has the same file name.", plotID, uniqueName, fileEnding, mWrittenFiles[fileKey(fileName)]);
    fileName = uniqueName;
    fullName = folderName + "/" + fileName + fileEnding;
  }
  mWrittenFiles[fileKey(fileName)] = plotID;

  std::error_code ec;
  std::filesystem::create_directories(folderName, ec);
  if (ec) {
    logger::error("Could not create output directory {}: {}.", folderName, ec.message());
    return false;
  }
  if (mode == "root" || mode == "xml") ReserveColorIndices(canvas.get());
  // JSROOT runs no TExec: a json file holds the colours and one palette, the one current when it is written, with which JSROOT colours
  // every map: that of the first pad drawing a map. ROOT stores both with a canvas only if colours were defined since the canvas it wrote
  // last: they are stored with every json file
  const bool setsJsonPalette = (mode == "json" && !mapPalettes.empty());
  auto jsonColorsGuard = make_scope_guard([&mode, setsJsonPalette]() {
    if (mode == "json") TColor::DefinedColors(-1);
    if (setsJsonPalette) gStyle->SetPalette(kBird);  // as after painting
  });
  if (mode == "json") TColor::DefinedColors(1);
  if (setsJsonPalette) {
    const auto& [firstPad, firstPalette] = *mapPalettes.begin();
    vector<string> otherPads;
    for (const auto& [padID, palette] : mapPalettes) {
      if (palette != firstPalette) otherPads.push_back(std::to_string(padID));
    }
    if (!otherPads.empty()) {
      logger::warning("Plot {}: a json file holds one palette, the maps of {} {} are coloured with the palette of pad {} in JSROOT.", Plot::Label(fullPlot),
                      (otherPads.size() > 1) ? "pads" : "pad", util::join_strings(otherPads, ", "), firstPad);
    }
    gROOT->ProcessLine(firstPalette.data());
  }
  // written: the file exists and, if one was there before, it could be written over (a failed write leaves the earlier file; its time
  // cannot tell, file systems with timestamps in seconds keep it for a picture written again within the same second)
  std::error_code writtenError;
  const bool writable = !std::filesystem::is_regular_file(fullName, writtenError) || !gSystem->AccessPathName(fullName.data(), kWritePermission);
  canvas->SaveAs(fullName.data());
  if (!writable || !std::filesystem::is_regular_file(fullName, writtenError)) {
    logger::error("Could not write {}.", fullName);
    return false;
  }
  mLastWrittenFile = fullName;
  if (isMacroMode) RepairMacro(fullName);
  LogCreated(fullPlot);
  return true;
}

//**************************************************************************************************
/**
 * Paints the plot; an exception while painting (thrown by ROOT for data it cannot paint) loses only this plot, not the rest of the run.
 */
//**************************************************************************************************
std::unique_ptr<TCanvas> PlotManager::Impl::Paint(PlotPainter& painter, Plot& toPaint)
{
  try {
    return painter.GeneratePlot(toPaint, mReader.Buffer());
  } catch (const std::length_error& e) {
    // ROOT's axis painter reserves room for a number of ticks that overflows for an axis spanning less than about 1e-196, or too many decades of a log scale
    logger::error("Plot {} could not be painted: ROOT cannot draw one of its axes, spanning less than about 1e-196 or too many decades on a log scale ({}).", Plot::Label(toPaint),
                  util::without_final_period(e.what()));
    return nullptr;
  } catch (const std::exception& e) {
    logger::error("Plot {} could not be painted: {}.", Plot::Label(toPaint), util::without_final_period(e.what()));
    return nullptr;
  }
}

//**************************************************************************************************
/**
 * Paints a plot with shared axes, or with labels a layout hides towards touching panels: a first paint gives the ranges the pads get
 * on their own, the plot is painted again with the common ones if a pad got another range (null if a paint failed).
 */
//**************************************************************************************************
std::unique_ptr<TCanvas> PlotManager::Impl::ApplySharedAxes(PlotPainter& painter, Plot& fullPlot, const map<char, vector<Plot::shared_group_t>>& sharedAxes)
{
  const auto& pads = fullPlot.GetPads();
  // the colour axis shared by a z group is z, for a 3d histogram its contents (C): its range is shared, a log scale and time format are not
  // (ROOT colours the boxes linearly)
  set<uint8_t> contentPads;
  if (sharedAxes.count('Z')) {
    for (const auto& [padID, pad] : pads) {
      if (padID != 0 && PlotPainter::IsContentScale(pad, mReader.Buffer())) contentPads.insert(padID);
    }
  }
  auto axisOf = [&](char axisLabel, uint8_t padID) { return (axisLabel == 'Z' && contentPads.count(padID)) ? 'C' : axisLabel; };
  // pads sharing an axis: a log scale, time format or range set in one of them (else in pad 0) holds for all of them
  map<char, vector<vector<uint8_t>>> groups;
  for (const auto& [axisLabel, axisGroups] : sharedAxes) {
    for (const auto& group : axisGroups) {
      groups[axisLabel].push_back(group.pads);
      // contents: the setting of a z group holds for the contents of its 3d histograms too (their range, not a log scale or time format)
      auto common = [&, axisLabel = axisLabel](const char* what, auto get, auto set, bool contents) {
        optional<std::decay_t<decltype(*get(std::declval<const Plot::Pad::Axis&>()))>> value;
        uint8_t valuePad{};  // the first pad of the group setting it, whose value is used
        for (uint8_t padID : group.pads) {
          if (!contents && axisOf(axisLabel, padID) == 'C') continue;
          const auto& axes = fullPlot[padID].GetAxes();
          auto axis = axes.find(axisOf(axisLabel, padID));
          if (axis == axes.end() || !get(axis->second)) continue;
          if (!value) {
            value = get(axis->second);
            valuePad = padID;
          } else if (*value != *get(axis->second)) {
            logger::warning("Plot {}: the pads sharing the {} axis with pad {} set different {}: the one of pad {} is used.", Plot::Label(fullPlot), axisLabel, padID, what, valuePad);
          }
        }
        if (!value) return;
        for (uint8_t padID : group.pads) {
          if (contents || axisOf(axisLabel, padID) != 'C') set(fullPlot[padID][axisOf(axisLabel, padID)], *value);
        }
      };
      common("log scales", [](const Plot::Pad::Axis& axis) { return axis.GetLog(); }, [](Plot::Pad::Axis& axis, bool isLog) { axis.SetLog(isLog); }, false);
      common("time formats", [](const Plot::Pad::Axis& axis) { return axis.GetTimeFormat(); }, [](Plot::Pad::Axis& axis, const string& format) { axis.SetTimeFormat(format); }, false);
      common("minima", [](const Plot::Pad::Axis& axis) { return axis.GetMinRange(); }, [](Plot::Pad::Axis& axis, double_t min) { axis.SetMinRange(min); }, true);
      common("maxima", [](const Plot::Pad::Axis& axis) { return axis.GetMaxRange(); }, [](Plot::Pad::Axis& axis, double_t max) { axis.SetMaxRange(max); }, true);
      if (axisLabel == 'Z') {
        auto isLog = [&](uint8_t padID) {  // its own setting, else that of pad 0
          if (contentPads.count(padID)) return false;
          for (uint8_t from : {padID, uint8_t{0}}) {
            auto pad = pads.find(from);
            auto axis = (pad != pads.end()) ? pad->second.GetAxes().find('Z') : std::map<char, Plot::Pad::Axis>::const_iterator{};
            if (pad != pads.end() && axis != pad->second.GetAxes().end() && axis->second.GetLog()) return *axis->second.GetLog();
          }
          return false;
        };
        auto content = std::find_if(group.pads.begin(), group.pads.end(), [&](uint8_t padID) { return contentPads.count(padID) > 0; });
        if (content != group.pads.end() && std::any_of(group.pads.begin(), group.pads.end(), isLog)) {
          logger::warning("Plot {}: pad {} draws a 3d histogram, whose boxes ROOT colours linearly: they do not follow the log scale of its z group.", Plot::Label(fullPlot), *content);
        }
        // one colour scale for the group, but each pad is painted with its own palette: the scale fits only some of them
        auto ownPalette = [](const Plot::Pad& p) { return p.GetPalette() || p.GetPaletteGradient().rgbEndpoints; };
        // the palette the painter makes of the settings: a gradient (255 colours unless given) or a ROOT palette (kBird unless given), alpha 1 unless given
        auto palette = [](const Plot::Pad& p) {
          const auto& gradient = p.GetPaletteGradient();
          const bool isGradient = gradient.rgbEndpoints.has_value();
          return std::make_tuple((isGradient) ? 0 : p.GetPalette().value_or(kBird), gradient.rgbEndpoints, gradient.alpha.value_or(1.f), (isGradient) ? gradient.nColors.value_or(255) : 0);
        };
        const Plot::Pad* first{nullptr};
        uint8_t firstPad{};
        for (uint8_t padID : group.pads) {
          auto pad = pads.find(padID);
          if (pad == pads.end()) continue;
          const Plot::Pad* used = &pad->second;  // the palette a pad is painted with: its own, else the one of pad 0
          const bool own = ownPalette(*used);
          if (!own && pads.count(0)) used = &pads.at(0);
          if (!first) {
            first = used;
            firstPad = padID;
          } else if (palette(*first) != palette(*used)) {
            // named: the pad that sets its own palette (the first one painted differently from the others may take pad 0's)
            logger::warning("Plot {}: pad {} sets another palette than the pads it shares one colour scale with; separate the panels with a gap for own scales.", Plot::Label(fullPlot), (own) ? padID : firstPad);
            break;
          }
        }
      }
    }
  }
  painter.SetSharedAxes(groups);
  // the errors of the first paint (SciRooPlot's and ROOT's) are not repeated by a second one, new ones are given
  logger::error_memory_t firstErrors;
  firstErrors.outer = logger::error_memory();  // a further mode of a run in several modes: nor those of the first mode
  logger::error_memory() = &firstErrors;
  auto repeatedErrorsGuard = filter_root_messages([](Int_t level, Bool_t abort, const char* location, const char* msg) {
    return level >= kError && !abort && logger::error_memory() && !logger::error_memory()->Pass(fmt::format("{}: {}", location, msg));
  });
  auto forgetErrors = make_scope_guard([outer = firstErrors.outer]() { logger::error_memory() = outer; });
  // the automatic ranges: the union of the ranges the pads get on their own (with their room), known after a first paint;
  // the plot is painted again only if a pad got another range than the union
  Plot firstPlot = fullPlot;  // painting changes the plot (e.g. the legend rows of the data)
  std::unique_ptr<TCanvas> firstCanvas = Paint(painter, firstPlot);
  if (!firstCanvas) return nullptr;
  const auto ranges = painter.GetFrameRanges();
  set<std::pair<uint8_t, char>> commonRanges;
  set<std::pair<uint8_t, char>> unsharedAxes;  // axes with bin labels left out of their groups
  bool paintAgain{};
  for (const auto& [axisLabel, axisGroups] : sharedAxes) {
    for (const auto& group : axisGroups) {
      vector<uint8_t> members;
      double_t min = std::numeric_limits<double_t>::infinity();
      double_t max = -min;
      for (uint8_t padID : group.pads) {
        auto range = ranges.find({padID, axisLabel});
        if (range == ranges.end()) {
          if (!group.fromLayout && pads.count(padID)) {
            const auto& pad = pads.at(padID);
            const bool drawsNothing = pad.GetData().empty() && !pad.GetFrame();  // a reference function alone needs a frame
            logger::warning("Plot {}: pad {} is left out of the pads sharing the {} axis: {}.", Plot::Label(fullPlot), padID, axisLabel,
                            (drawsNothing) ? "it draws nothing" : ((axisLabel == 'Z') ? "it draws no 2d histogram, graph or function and no 3d histogram (or a polar drawing)" : "it has no flat axis frame (a 3d view or a polar drawing)"));
          }
          continue;
        }
        members.push_back(padID);
      }
      // an axis with bin labels cannot be widened: it shares the range of the group only if it shows it already, else it keeps its own
      // (and its labels); the others share the union of theirs
      auto unionOf = [&ranges](const vector<uint8_t>& pads, char axis) {
        std::pair<double_t, double_t> u{std::numeric_limits<double_t>::infinity(), -std::numeric_limits<double_t>::infinity()};
        for (uint8_t padID : pads) {
          const auto& [padMin, padMax] = ranges.at({padID, axis});
          u = {std::min(u.first, padMin), std::max(u.second, padMax)};
        }
        return u;
      };
      for (bool changed = true; changed;) {
        changed = false;
        const auto [unionMin, unionMax] = unionOf(members, axisLabel);
        for (auto it = members.begin(); it != members.end(); ++it) {
          const auto& [padMin, padMax] = ranges.at({*it, axisLabel});
          if (!painter.GetLabelledAxes().count({*it, axisLabel}) || (TMath::AreEqualRel(padMin, unionMin, 1e-9) && TMath::AreEqualRel(padMax, unionMax, 1e-9))) continue;
          if (!group.fromLayout) logger::warning("Plot {}: pad {} is left out of the pads sharing the {} axis: its axis has bin labels, which cannot be widened to a common range.", Plot::Label(fullPlot), *it, axisLabel);
          unsharedAxes.insert({*it, axisLabel});
          members.erase(it);
          changed = true;
          break;
        }
      }
      std::tie(min, max) = unionOf(members, axisLabel);
      if (members.size() < 2) continue;
      for (uint8_t padID : members) {
        const auto& [padMin, padMax] = ranges.at({padID, axisLabel});
        if (!TMath::AreEqualRel(padMin, min, 1e-9) || !TMath::AreEqualRel(padMax, max, 1e-9)) paintAgain = true;
        const char padAxis = (axisLabel == 'Z' && painter.GetContentScales().count(padID)) ? 'C' : axisLabel;
        Plot::Pad::Axis& axis = fullPlot[padID][padAxis];
        const auto& defaults = fullPlot[0].GetAxes();
        auto setting = [&](auto get) {  // of the pad, else of pad 0
          auto value = get(axis);
          if (!value && defaults.count(padAxis)) value = get(defaults.at(padAxis));
          return value;
        };
        // a range end a log scale cannot show is ignored by the painter (it warns): the pads then get their common automatic one
        const bool isLog = setting([](const Plot::Pad::Axis& from) { return from.GetLog(); }).value_or(false);
        const auto givenMin = setting([](const Plot::Pad::Axis& from) { return from.GetMinRange(); });
        const auto givenMax = setting([](const Plot::Pad::Axis& from) { return from.GetMaxRange(); });
        // a panel whose own range is a small part of the common one shows its data squeezed
        if (axisLabel != 'Z' && !isLog && !givenMin && !givenMax && (padMax - padMin) < 0.1 * (max - min)) {
          logger::hint("Plot {}: pad {} shares its {} axis with other pads, and its own range ({:.4g} to {:.4g}) is {:.2g}% of the common one ({:.4g} to {:.4g}): its data are squeezed; a Gap() between the panels gives each its own axis.",
                       Plot::Label(fullPlot), padID, static_cast<char>(std::tolower(axisLabel)), padMin, padMax, 100. * (padMax - padMin) / (max - min), min, max);
        }
        if (!givenMin || (isLog && *givenMin <= 0.)) axis.SetMinRange(min);
        if (!givenMax || (isLog && *givenMax <= 0.)) axis.SetMaxRange(max);
        commonRanges.insert({padID, padAxis});
      }
    }
  }
  // a 3D view or polar drawing shows the labels and title the layout hides (painted again); a flat panel beside one keeps them hidden,
  // though the axis is not shared: it has no room for them
  const auto flatPads = painter.GetFlatPads();
  auto isFlat = [&](uint8_t padID) { return flatPads.count(padID) > 0; };
  for (const auto& [padID, pad] : pads) {
    for (const auto& [axisLabel, touching] : pad.GetHiddenNextTo()) {
      if (!isFlat(padID) || unsharedAxes.count({padID, axisLabel})) {  // (an axis left out of its group shows them)
        paintAgain = true;
        continue;
      }
      // (a touching panel that draws nothing has no frame either)
      auto drawsView = [&](uint8_t other) {
        auto found = pads.find(other);
        return !isFlat(other) && found != pads.end() && (!found->second.GetData().empty() || found->second.GetFrame());
      };
      auto unshared = std::find_if(touching.begin(), touching.end(), drawsView);
      const auto axis = pad.GetAxes().find(axisLabel);
      const bool ownLabels = axis != pad.GetAxes().end() && axis->second.GetLabelSize();
      if (unshared != touching.end() && !ownLabels) {
        logger::hint("Plot {}: the {} labels and title of pad {} are hidden beside pad {}, which shares no axis with it (a 3D view or a polar drawing); separate them with a Gap() to show them.",
                     Plot::Label(fullPlot), static_cast<char>(std::tolower(axisLabel)), padID, *unshared);
      }
    }
  }
  if (!paintAgain) return firstCanvas;
  // the messages of the first paint are not repeated
  firstCanvas.reset();
  painter.SetFlatPads(flatPads, unsharedAxes);
  painter.SetSharedAxes(groups, commonRanges);
  auto quiet = ignore_root_messages_below(kError);
  firstErrors.muteRecorded = true;
  auto unmute = make_scope_guard([wasMuted = logger::muted()]() { logger::muted() = wasMuted; });
  logger::muted() = true;
  return Paint(painter, fullPlot);
}

//**************************************************************************************************
/**
 * Adds to a macro written by ROOT what its SavePrimitive leaves out: the max digits of an axis, which ROOT writes into SetNdivisions
 * (n / 1000000) but drops when the macro calls it, so the divisions are no longer scaled by the pad width (crowded labels in narrow
 * panels), and line colour 1 of histograms, which ROOT leaves out as default while a histogram made by the macro takes the colour of the
 * style (black histograms came back blue). The added lines change nothing where ROOT restores both itself.
 */
//**************************************************************************************************
void PlotManager::Impl::RepairMacro(const string& path)
{
  vector<string> lines;
  {
    std::ifstream in(path);
    for (string line; std::getline(in, line);)
      lines.push_back(line);
  }
  static const std::regex newHist(R"(^\s*(TH[123][A-Z]\w*|TProfile\w*)\s*\*\s*(\w+)\s*=\s*new\s)");
  static const std::regex divisions(R"(^(\s*)(\S+->Get[XYZ]axis\(\))->SetNdivisions\((\d+)\);\s*$)");
  auto indent = [](const string& line) { return line.substr(0, line.find_first_not_of(' ')); };
  set<string> withoutColor;
  std::smatch match;
  for (const auto& line : lines) {
    if (str_contains(line, " = new ") && std::regex_search(line, match, newHist)) withoutColor.insert(match[2]);
  }
  for (const auto& line : lines) {
    const size_t call = line.find("->SetLineColor(");
    if (call != string::npos) withoutColor.erase(line.substr(indent(line).size(), call - indent(line).size()));
  }
  std::ofstream out(path);
  string made;  // a histogram without line colour, whose constructor statement has not ended yet
  string madeIndent;
  for (const auto& line : lines) {
    out << line << '\n';
    if (str_contains(line, " = new ") && std::regex_search(line, match, newHist) && withoutColor.count(match[2])) {
      made = match[2];
      madeIndent = indent(line);
    }
    // right after the statement making it: ROOT writes loops without braces, so not before the first call on it
    if (!made.empty() && !line.empty() && line.back() == ';' && indent(line) == madeIndent) {
      out << madeIndent << made << "->SetLineColor(1);\n";
      made.clear();
    }
    if (str_contains(line, "->SetNdivisions(") && std::regex_match(line, match, divisions) && std::stoll(match[3]) >= 1000000) {
      out << match[1] << match[2] << "->SetMaxDigits(" << std::stoll(match[3]) / 1000000 << ");\n";
    }
  }
  if (!out) logger::warning("Could not complete the macro {}.", path);
}

//**************************************************************************************************
/**
 * Windows closed by the user are only hidden and marked as closed: the canvases stay owned by SciRooPlot, which deletes them.
 * (By default ROOT deletes a closed canvas itself.) The mark is the unique ID, which canvases do not use otherwise.
 */
//**************************************************************************************************
void PlotManager::Impl::KeepOnClose(TCanvas* canvas)
{
  canvas->SetUniqueID(0);
  if (auto rc = dynamic_cast<TRootCanvas*>(canvas->GetCanvasImp())) {
    rc->DontCallClose();
    rc->Connect("CloseWindow()", "TCanvas", canvas, "SetUniqueID(=1)");
    rc->Connect("CloseWindow()", "TRootCanvas", rc, "UnmapWindow()");
  }
}
bool PlotManager::Impl::IsClosed(const TCanvas* canvas)
{
  return canvas->GetUniqueID() == 1;
}
void PlotManager::Impl::Close(TCanvas* canvas)
{
  canvas->SetUniqueID(1);
  Hide(canvas);
}
void PlotManager::Impl::Hide(TCanvas* canvas)
{
  if (auto rc = dynamic_cast<TRootCanvas*>(canvas->GetCanvasImp())) rc->UnmapWindow();
}
void PlotManager::Impl::CloseOpenWindows()
{
  for (auto& window : mOpenWindows) {
    if (!IsClosed(window.canvas.get())) Close(window.canvas.get());
  }
}
// an event stays the canvas' current one until the next: comparing with the one handled tells whether there is a new one
PlotManager::Impl::canvas_event_t PlotManager::Impl::CanvasEvent(const TCanvas* canvas)
{
  return {canvas->GetEvent(), canvas->GetEventX(), canvas->GetEventY()};
}
// a key that was handled is no longer the canvas' current event: the same key pressed again is a new one
PlotManager::Impl::canvas_event_t PlotManager::Impl::ConsumeEvent(TCanvas* canvas)
{
  canvas->HandleInput(kNoEvent, 0, 0);
  return CanvasEvent(canvas);
}

//**************************************************************************************************
/**
 * Shows a window with the top left corner of its drawing area at the given screen position (as GetWindowTopX/Y give it).
 * Window managers add a decoration and may place a window by their own rules when it is mapped: the window is moved until it is
 * where it should be (at most three corrections, waiting at most 0.5 s for the window to be mapped).
 */
//**************************************************************************************************
void PlotManager::Impl::ShowAt(TCanvas* canvas, int32_t topX, int32_t topY) const
{
  int32_t x = topX;
  int32_t y = topY - mWindowOffsetY;  // first guess, SetWindowPosition places the window frame
  canvas->SetWindowPosition(x, y);
  canvas->Show();
  auto canvasImp = dynamic_cast<TRootCanvas*>(canvas->GetCanvasImp());
  for (int32_t i = 0; i < 25 && canvasImp && !canvasImp->IsMapped(); ++i) {
    gSystem->ProcessEvents();
    gSystem->Sleep(20);
  }
  gSystem->ProcessEvents();
  for (int32_t correction = 0; correction < 3; ++correction) {
    const int32_t shownX = canvas->GetWindowTopX();
    const int32_t shownY = canvas->GetWindowTopY();
    if (shownX == topX && shownY == topY) break;
    x += topX - shownX;
    y += topY - shownY;
    canvas->SetWindowPosition(x, y);
    // the window manager moves the window asynchronously: wait until it has (at most 0.2 s)
    for (int32_t i = 0; i < 10 && canvas->GetWindowTopX() == shownX && canvas->GetWindowTopY() == shownY; ++i) {
      gSystem->Sleep(20);
      gSystem->ProcessEvents();
    }
  }
}

//**************************************************************************************************
/**
 * Opens a window that stays open until the user closes it. The windows are placed as a cascade, each shifted by one step to the right
 * and down from where the previous one is, so the titles of the ones below stay visible; the first one is placed in the top left
 * corner of the screen (as far as the window manager allows, e.g. below a panel), or one step from the window at followTop (the top
 * left corner of its drawing area, as GetWindowTopX/Y give it). Without cascade, the window is always placed one step from followTop. A window reaching beyond the bottom of the screen starts a new cascade
 * at the height of the first window (shifted to the right), one beyond the right edge starts at its left edge. The cascade follows
 * where the windows actually are.
 */
//**************************************************************************************************
void PlotManager::Impl::OpenWindow(shared_ptr<TCanvas> canvas, optional<std::pair<int32_t, int32_t>> followTop, bool cascade)
{
  KeepOnClose(canvas.get());
  constexpr int32_t step = 30;
  auto previous = std::find_if(mOpenWindows.rbegin(), mOpenWindows.rend(), [](const auto& window) { return !IsClosed(window.canvas.get()); });
  if (cascade && previous != mOpenWindows.rend()) followTop = std::make_pair(previous->canvas->GetWindowTopX(), previous->canvas->GetWindowTopY());
  if (!followTop) {
    // the first window goes to the top left corner, where the window manager allows it (e.g. below a panel)
    canvas->SetWindowPosition(0, 0);
    canvas->Show();
    const auto event = CanvasEvent(canvas.get());
    mOpenWindows.push_back({std::move(canvas), event});
    return;
  }
  int32_t topX = followTop->first + step;
  int32_t topY = followTop->second + step;
  auto first = std::find_if(mOpenWindows.begin(), mOpenWindows.end(), [](const auto& window) { return !IsClosed(window.canvas.get()); });
  if (first != mOpenWindows.end()) {
    if (topY + static_cast<int32_t>(canvas->GetWindowHeight()) > static_cast<int32_t>(gClient->GetDisplayHeight())) topY = first->canvas->GetWindowTopY();
    if (topX + static_cast<int32_t>(canvas->GetWindowWidth()) > static_cast<int32_t>(gClient->GetDisplayWidth())) topX = first->canvas->GetWindowTopX();
  }
  ShowAt(canvas.get(), topX, topY);
  const auto event = CanvasEvent(canvas.get());  // e.g. the key that detached it
  mOpenWindows.push_back({std::move(canvas), event});
}

//**************************************************************************************************
/**
 * Shows the plot detached last in its own window, one step right and down from where the browsing window was.
 */
//**************************************************************************************************
void PlotManager::Impl::ShowDetached()
{
  if (!mDetached) return;
  auto [canvas, browseTop] = *mDetached;
  mDetached.reset();
  OpenWindow(canvas, browseTop, false);
}

//**************************************************************************************************
/**
 * The plot browsing moves on to from plot index (circular, skipping detached plots and those that could not be made).
 */
//**************************************************************************************************
optional<size_t> PlotManager::Impl::NextBrowseIndex(size_t index, bool forward) const
{
  const size_t nPlots = mBrowseSkip.size();
  for (size_t step = 1; step <= nPlots; ++step) {
    const size_t candidate = (forward) ? (index + step) % nPlots : (index + nPlots - step) % nPlots;
    if (!mBrowseSkip[candidate]) return candidate;
  }
  return nullopt;
}

//**************************************************************************************************
/**
 * Logs (verbosity debug) what the painted plot shows, pad by pad, for scripts and agents that cannot look at it: the frame (axis ranges,
 * log), each data item as drawn (class, drawing option, marker, line and fill, and for 1d data in a flat pad how many values within the
 * x range of the frame lie above or below it), the line a double-click in show mode prints for each legend, text, statistics box, image
 * and shape, and the rows of each legend (labels with their placeholders filled in).
 */
//**************************************************************************************************
void PlotManager::Impl::LogReport(const Plot& plot, TCanvas* canvas, const PlotPainter& painter) const
{
  const string plotLabel = Plot::Label(plot);
  auto colorText = [](Color_t index) {
    const TColor* color = gROOT->GetColor(index);
    if (!color) return fmt::format("colour {}", index);
    auto component = [](float_t value) { return static_cast<int32_t>(value * 255.f + 0.5f); };
    const string rgb = fmt::format("#{:02x}{:02x}{:02x}", component(color->GetRed()), component(color->GetGreen()), component(color->GetBlue()));
    return (color->GetAlpha() < 1.f) ? fmt::format("{} alpha {:.2g}", rgb, color->GetAlpha()) : rgb;
  };
  for (auto* padObj : *canvas->GetListOfPrimitives()) {
    auto* pad = dynamic_cast<TPad*>(padObj);
    if (!pad || !str_starts_with(pad->GetName(), "Pad_")) continue;
    vector<string> lines;  // a shape drawn as two objects (a region and its outline) is reported once
    auto add = [&](const string& what, const string& text) {
      lines.push_back(fmt::format("{}Pad {}, {}{}: {}", logger::begin_color(logger::Color::Yellow), pad->GetNumber(), what, logger::end_color(), text));
    };
    bool polar{};
    for (auto* obj : *pad->GetListOfPrimitives())
      polar = polar || obj->InheritsFrom("TGraphPolargram");
    const bool flat = !pad->GetView() && !polar;
    // the colour range of 2d data is the one of the frame the data is drawn on (the data keeps its own minimum and maximum)
    const TH1* frameHist = dynamic_cast<TH1*>(pad->GetListOfPrimitives()->FindObject(fmt::format("axis_hist_pad_{}", pad->GetNumber()).data()));
    // a ColorScale() cell draws the scale of another pad, with a frame of its own that shows nothing
    const auto padSettings = plot.GetPads().find(static_cast<uint8_t>(pad->GetNumber()));
    const int32_t scaleOf = (padSettings != plot.GetPads().end()) ? padSettings->second.GetColorScaleOf().value_or(0) : 0;
    const TH1* cellScale = dynamic_cast<TH1*>(pad->GetListOfPrimitives()->FindObject(fmt::format("color_scale_pad_{}", pad->GetNumber()).data()));
    if (scaleOf > 0 && cellScale) {
      add("colour scale", fmt::format("of pad {}, z {:.4g} to {:.4g}{}", scaleOf, cellScale->GetMinimum(), cellScale->GetMaximum(), (pad->GetLogz()) ? " (log)" : ""));
    } else if (pad->GetView()) {
      add("frame", "a 3d view");
    } else if (polar) {
      add("frame", "polar");
    } else if (!frameHist) {
      add("frame", "none");
    } else {
      auto range = [](char axis, double_t low, double_t high, bool log) { return fmt::format("{} {:.4g} to {:.4g}{}", axis, (log) ? std::pow(10., low) : low, (log) ? std::pow(10., high) : high, (log) ? " (log)" : ""); };
      add("frame", range('x', pad->GetUxmin(), pad->GetUxmax(), pad->GetLogx()) + ", " + range('y', pad->GetUymin(), pad->GetUymax(), pad->GetLogy()));
    }
    // the data, named <number>:<name> (0: the reference function); the frame drawn by a copy of the first data (AXIS) is not data
    vector<TLegend*> legends;
    for (TObjLink* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
      TObject* obj = link->GetObject();
      if (auto* legend = dynamic_cast<TLegend*>(obj); legend && str_starts_with(legend->GetName(), "LegendBox_")) {
        legends.push_back(legend);
      }
      const string name = obj->GetName();
      const size_t colon = name.find(':');
      const bool isData = colon != string::npos && colon != 0 && colon <= 5 && std::all_of(name.begin(), name.begin() + colon, [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
      TString option = link->GetOption();
      option.ToUpper();
      option.ReplaceAll("SAME", "");
      option = option.Strip(TString::kBoth);
      if (!isData || option.Contains("AXIS")) continue;
      string look = fmt::format("{} drawn \"{}\"", obj->ClassName(), option.Data());
      const auto* hist = dynamic_cast<TH1*>(obj);
      if (const auto* marker = dynamic_cast<TAttMarker*>(obj)) look += fmt::format(", marker {} {} size {:.3g}", marker->GetMarkerStyle(), colorText(marker->GetMarkerColor()), marker->GetMarkerSize());
      if (const auto* line = dynamic_cast<TAttLine*>(obj)) look += fmt::format(", line {} {} width {}", line->GetLineStyle(), colorText(line->GetLineColor()), line->GetLineWidth());
      if (const auto* fill = dynamic_cast<TAttFill*>(obj)) look += (fill->GetFillStyle() == 0) ? ", no fill" : fmt::format(", fill {} {}", fill->GetFillStyle(), colorText(fill->GetFillColor()));
      if (hist && hist->GetDimension() == 2 && !pad->GetView()) {
        const TH1* zHist = (frameHist && frameHist->GetDimension() == 2) ? frameHist : hist;
        look += fmt::format(", z {:.4g} to {:.4g}{}", zHist->GetMinimum(), zHist->GetMaximum(), (pad->GetLogz()) ? " (log)" : "");
      }
      // a histogram drawn with HBAR has its bins along y and its values along x
      const bool hbar = hist && option.Contains("HBAR");
      if (auto counted = (flat) ? PlotPainter::CountInFrame(obj, pad, hbar) : nullopt) {
        look += fmt::format("; {} {} within the {} range of the frame", counted->values, (hist) ? "bins" : "points", (hbar) ? 'y' : 'x');
        if (counted->above) look += fmt::format(", {} {} it", counted->above, (hbar) ? "right of" : "above");
        if (counted->below) look += fmt::format(", {} {} it", counted->below, (hbar) ? "left of" : "below");
      }
      const string number = name.substr(0, colon);
      const string dataLabel = painter.DataLabel(obj);
      add((number == "0") ? "reference function" : "data " + number + " (" + ((dataLabel.empty()) ? name.substr(colon + 1) : dataLabel) + ")", look);
    }
    for (auto* obj : *pad->GetListOfPrimitives()) {
      auto* imagePad = dynamic_cast<TPad*>(obj);  // an image is drawn in a sub-pad of its pad
      const auto report = (imagePad && str_starts_with(imagePad->GetName(), "ImageBox_")) ? PositionReport(imagePad, imagePad) : PositionReport(obj, pad);
      if (report && std::find(lines.begin(), lines.end(), *report) == lines.end()) lines.push_back(*report);
    }
    // the rows of each legend: label (placeholders filled in) and symbol
    for (auto* legend : legends) {
      size_t row = 0;
      for (auto* entryObj : *legend->GetListOfPrimitives()) {
        const auto* entry = static_cast<TLegendEntry*>(entryObj);
        // the title (TLegend::SetHeader) is an entry of its own, not a row the user added
        if (TString(entry->GetOption()).EqualTo("h", TString::kIgnoreCase)) {
          add(fmt::format("legend {}, title", string(legend->GetName()).substr(10)), fmt::format("\"{}\"", entry->GetLabel()));
          continue;
        }
        const string symbol = (std::strlen(entry->GetOption())) ? fmt::format("symbol \"{}\"", entry->GetOption()) : "no symbol";
        add(fmt::format("legend {}, row {}", string(legend->GetName()).substr(10), ++row), fmt::format("\"{}\" ({})", entry->GetLabel(), symbol));
      }
    }
    for (const auto& line : lines) {
      logger::debug("Plot {}: {}", plotLabel, line);
    }
  }
}

//**************************************************************************************************
/**
 * The line a double-click in show mode prints for a legend, text, statistics box, image or shape: what was clicked, named as the user
 * added it ("Pad 1, arrow 3": the nth of its kind in the pad), in yellow, and its
 * position in green, written in brackets as the arguments of the call that sets it (AddText(x, y, ...), AddArrow(pos1, pos2), ...) in the
 * language of the project's program and in the coordinates the user gave, so that it can be copied into the code.
 * Nothing for other objects (a click there browses).
 */
//**************************************************************************************************
optional<string> PlotManager::Impl::PositionReport(TObject* selected, TVirtualPad* pad) const
{
  if (!selected || !pad) return nullopt;
  // an image is drawn in a sub-pad of the pad it belongs to
  TVirtualPad* imagePad = (str_starts_with(pad->GetName(), "ImageBox_") && pad->GetMother() != pad) ? pad : nullptr;
  if (imagePad) pad = imagePad->GetMother();
  const bool isPython = str_ends_with(Config::Get().Program(mProjectName), ".py");
  // always with the pad, so that the line reads the same in every plot
  const string padName = pad->GetName();
  const string padLabel = (str_starts_with(padName, "Pad_")) ? "Pad " + padName.substr(4) + ", " : "";
  // axis values from pad coordinates (log10 on a log axis), fractions of the pad from axis values
  auto axisValue = [&](double_t fraction, bool isX) {
    const double_t lo = (isX) ? pad->GetX1() : pad->GetY1(), hi = (isX) ? pad->GetX2() : pad->GetY2();
    const double_t padCoord = lo + fraction * (hi - lo);
    return ((isX) ? pad->GetLogx() : pad->GetLogy()) ? std::pow(10., padCoord) : padCoord;
  };
  auto fraction = [&](double_t value, bool isX) {
    const double_t lo = (isX) ? pad->GetX1() : pad->GetY1(), hi = (isX) ? pad->GetX2() : pad->GetY2();
    const double_t padCoord = ((isX) ? pad->GetLogx() : pad->GetLogy()) ? std::log10(value) : value;
    return (padCoord - lo) / (hi - lo);
  };
  // a position in NDC in the coordinate system it was given in: fractions of the pad or the frame, or axis values
  const auto frame = PlotPainter::FrameInPad(pad);
  auto given = [&](double_t ndc, bool isX, coordinates_t coordinates) {
    if (coordinates == user_coordinates) return axisValue(ndc, isX);
    if (coordinates == frame_coordinates) return (isX) ? (ndc - frame[0]) / (frame[2] - frame[0]) : (ndc - frame[1]) / (frame[3] - frame[1]);
    return ndc;
  };
  // the coordinate system a box was drawn with (TObject::SetUniqueID)
  auto boxCoordinates = [](uint32_t uniqueID) {
    uniqueID &= ~PlotPainter::kAlignedAtPosition;
    return (uniqueID <= static_cast<uint32_t>(user_coordinates)) ? static_cast<coordinates_t>(uniqueID) : pad_coordinates;
  };
  // fractions with 3 digits, axis values with 4
  auto number = [](double_t value, coordinates_t coordinates) { return (coordinates == user_coordinates) ? fmt::format("{:.4g}", value) : fmt::format("{:.3g}", value); };
  // a hint at the content: the start of the first line or row
  auto excerpt = [](string first, bool more) {
    if (first.size() > 20) {
      size_t cut = 19;
      while (cut > 0 && (static_cast<unsigned char>(first[cut]) & 0xC0) == 0x80)
        --cut;  // not inside a UTF-8 character
      first.resize(cut);
      more = true;
    }
    return fmt::format(" \"{}{}\"", first, (more) ? "…" : "");
  };
  auto line = [&](const string& what, const string& position) {
    return fmt::format("{}{}{}{}: {}({}){}", logger::begin_color(logger::Color::Yellow), padLabel, what, logger::end_color(), logger::begin_color(logger::Color::Green), position, logger::end_color());
  };

  if (imagePad) {
    // the upper left corner, as AddImage(x, y, ...) and SetPosition(x, y) take it, and the file name as hint
    const auto coordinates = boxCoordinates(imagePad->GetUniqueID());
    const double_t x = given(imagePad->GetXlowNDC(), true, coordinates);
    const double_t y = given(imagePad->GetYlowNDC() + imagePad->GetHNDC(), false, coordinates);
    const string what = "image " + string(imagePad->GetName()).substr(9) + excerpt(std::filesystem::path(imagePad->GetTitle()).filename().string(), false);
    return line(what, number(x, coordinates) + ", " + number(y, coordinates));
  }

  if (auto* box = dynamic_cast<TPave*>(selected)) {
    const string name = box->GetName();
    string what;
    if (auto* legend = dynamic_cast<TLegend*>(box); legend && str_starts_with(name, "LegendBox_")) {
      what = "legend " + name.substr(10);
      TList* rows = legend->GetListOfPrimitives();
      if (rows && rows->GetSize() > 0) what += excerpt(static_cast<TLegendEntry*>(rows->First())->GetLabel(), rows->GetSize() > 1);
    } else if (auto* text = dynamic_cast<TPaveText*>(box); text && str_starts_with(name, "TextBox_")) {
      what = "text " + name.substr(8);
      if (text->GetSize() > 0) what += excerpt(text->GetLine(0)->GetTitle(), text->GetSize() > 1);
    } else if (str_starts_with(name, "stats_")) {
      what = "statistics box of data " + name.substr(6);
    } else {
      return nullopt;  // e.g. the colour scale
    }
    // the upper left corner, as AddText(x, y, ...), AddLegend(x, y) and SetPosition(x, y) take it; for a single-line text aligned at
    // its position (SetTextAlign) the alignment point
    const auto coordinates = boxCoordinates(box->GetUniqueID());
    double_t xNDC = box->GetX1NDC();
    double_t yNDC = box->GetY2NDC();
    if (auto* text = dynamic_cast<TPaveText*>(box); text && (box->GetUniqueID() & PlotPainter::kAlignedAtPosition)) {
      const int16_t align = text->GetTextAlign();
      xNDC += 0.5 * (std::clamp(align / 10, 1, 3) - 1) * (box->GetX2NDC() - box->GetX1NDC());
      yNDC -= 0.5 * (3 - std::clamp(align % 10, 1, 3)) * (box->GetY2NDC() - box->GetY1NDC());
    }
    const double_t x = given(xNDC, true, coordinates);
    const double_t y = given(yNDC, false, coordinates);
    return line(what, number(x, coordinates) + ", " + number(y, coordinates));
  }

  using Shape = Plot::Pad::Shape;
  using kind_t = Shape::kind_t;
  const auto id = Shape::DecodeDrawnID(selected->GetUniqueID());
  if (!id) return nullopt;
  // positions as given (axis values or fractions of the pad or the frame), points as the user's language writes a pair
  const bool isUser = (id->coordinates == user_coordinates);
  auto nx = [&](double_t x) { return number((isUser) ? x : given(fraction(x, true), true, id->coordinates), id->coordinates); };
  auto ny = [&](double_t y) { return number((isUser) ? y : given(fraction(y, false), false, id->coordinates), id->coordinates); };
  auto point = [&](double_t x, double_t y) { return (isPython) ? "(" + nx(x) + ", " + ny(y) + ")" : "{" + nx(x) + ", " + ny(y) + "}"; };
  string position;
  if (auto* drawnLine = dynamic_cast<TLine*>(selected)) {  // also arrows
    if (id->kind == kind_t::vertical_line) {
      position = nx(drawnLine->GetX1());
    } else if (id->kind == kind_t::horizontal_line) {
      position = ny(drawnLine->GetY1());
    } else {
      position = point(drawnLine->GetX1(), drawnLine->GetY1()) + ", " + point(drawnLine->GetX2(), drawnLine->GetY2());
    }
  } else if (auto* region = dynamic_cast<TBox*>(selected)) {
    if (id->kind == kind_t::region_x) {
      position = nx(region->GetX1()) + ", " + nx(region->GetX2());
    } else if (id->kind == kind_t::region_y) {
      position = ny(region->GetY1()) + ", " + ny(region->GetY2());
    } else {
      position = point(region->GetX1(), region->GetY1()) + ", " + point(region->GetX2(), region->GetY2());
    }
  } else if (auto* ellipse = dynamic_cast<TEllipse*>(selected)) {
    // the radii are in pad coordinates: as fractions of the pad (or the frame) divided by its extent
    const bool inFrame = (id->coordinates == frame_coordinates);
    const double_t rx = (isUser) ? ellipse->GetR1() : ellipse->GetR1() / (pad->GetX2() - pad->GetX1()) / ((inFrame) ? frame[2] - frame[0] : 1.);
    const double_t ry = (isUser) ? ellipse->GetR2() : ellipse->GetR2() / (pad->GetY2() - pad->GetY1()) / ((inFrame) ? frame[3] - frame[1] : 1.);
    position = point(ellipse->GetX1(), ellipse->GetY1()) + ", " + number(rx, id->coordinates) + ", " + number(ry, id->coordinates);
  } else if (auto* drawnEllipse = dynamic_cast<TPolyLine*>(selected); drawnEllipse && id->kind == kind_t::ellipse) {
    // an ellipse in fractions on a log pad or rotated, drawn as the polygon of its perimeter (an arc: the centre before and after it): the
    // centre and the radii of the ellipse through the points, fitted in pixels (where it was rotated), as fractions of the pad width and
    // height (the radius along x: that of the axis nearer to x)
    const double_t width = pad->GetAbsWNDC() * pad->GetWw(), height = pad->GetAbsHNDC() * pad->GetWh();
    const int32_t n = drawnEllipse->GetN();
    const bool isArc = (n == PlotPainter::kEllipseSteps + 3);
    const int32_t first = (isArc) ? 1 : 0, last = (isArc) ? n - 2 : n - 1;  // a full turn: the last point closes it
    vector<std::pair<double_t, double_t>> points;
    for (int32_t i = first; i < last; ++i) {
      points.emplace_back(fraction(drawnEllipse->GetX()[i], true) * width, fraction(drawnEllipse->GetY()[i], false) * height);
    }
    if (points.size() < 3) return nullopt;
    double_t cx{}, cy{};
    if (isArc) {
      cx = fraction(drawnEllipse->GetX()[0], true) * width, cy = fraction(drawnEllipse->GetY()[0], false) * height;
    } else {
      for (const auto& [px, py] : points) {
        cx += px / points.size(), cy += py / points.size();
      }
    }
    // the centred conic a u^2 + b u v + c v^2 = 1 through the points (least squares)
    double_t m[3][4]{};
    for (const auto& [px, py] : points) {
      const double_t row[3] = {(px - cx) * (px - cx), (px - cx) * (py - cy), (py - cy) * (py - cy)};
      for (int32_t i = 0; i < 3; ++i) {
        for (int32_t j = 0; j < 3; ++j)
          m[i][j] += row[i] * row[j];
        m[i][3] += row[i];
      }
    }
    for (int32_t i = 0; i < 3; ++i) {  // Gauss-Jordan
      for (int32_t k = 0; k < 3; ++k) {
        if (k == i || m[i][i] == 0.) continue;
        const double_t f = m[k][i] / m[i][i];
        for (int32_t j = i; j < 4; ++j)
          m[k][j] -= f * m[i][j];
      }
    }
    if (m[0][0] == 0. || m[1][1] == 0. || m[2][2] == 0.) return nullopt;
    const double_t a = m[0][3] / m[0][0], b = m[1][3] / m[1][1], c = m[2][3] / m[2][2];
    const double_t t = 0.5 * std::atan2(b, a - c);  // direction of a principal axis
    const double_t alongT = a * std::cos(t) * std::cos(t) + b * std::sin(t) * std::cos(t) + c * std::sin(t) * std::sin(t);
    const double_t acrossT = a + c - alongT;
    if (!(alongT > 0.) || !(acrossT > 0.)) return nullopt;
    const bool tNearX = std::abs(t) <= 0.25 * TMath::Pi();
    const double_t rx = 1. / std::sqrt((tNearX) ? alongT : acrossT) / width, ry = 1. / std::sqrt((tNearX) ? acrossT : alongT) / height;
    const bool inFrame = (id->coordinates == frame_coordinates);
    position = point(axisValue(cx / width, true), axisValue(cy / height, false)) + ", " + number(rx / ((inFrame) ? frame[2] - frame[0] : 1.), id->coordinates) + ", " +
               number(ry / ((inFrame) ? frame[3] - frame[1] : 1.), id->coordinates);
  } else if (auto* polygon = dynamic_cast<TPolyLine*>(selected)) {
    for (int32_t i = 0; i + 1 < polygon->GetN(); ++i) {  // the last point closes the polygon
      position += ((i) ? ", " : "") + point(polygon->GetX()[i], polygon->GetY()[i]);
    }
    position = (isPython) ? "[" + position + "]" : "{" + position + "}";
  } else {
    return nullopt;
  }
  return line(Shape::KindLabel(id->kind) + " " + std::to_string(id->number), position);
}

//**************************************************************************************************
/**
 * The line a double-click in show mode prints: for a legend, text, statistics box, image or shape its position (PositionReport), for an
 * axis of a flat frame or a colour scale the range shown (zooms made by hand included), as the call that sets it, to be copied into the
 * code: "Pad 1, x axis: plot[1]['X'].SetRange(0.5, 20)". Pads sharing the axis have one range: the line names the first of them setting
 * it in the code (as key l does for the log scale). Nothing elsewhere, nor on the axes of a 3d view (a click there browses).
 */
//**************************************************************************************************
optional<string> PlotManager::Impl::ClickReport(TCanvas* canvas)
{
  TObject* selected = canvas->GetSelected();
  TVirtualPad* pad = canvas->GetSelectedPad();
  if (auto report = PositionReport(selected, pad)) return report;
  const auto* axis = dynamic_cast<TAxis*>(selected);
  const string axisName = (axis) ? axis->GetName() : "";
  const bool isScale = selected && selected->InheritsFrom("TPaletteAxis");
  if ((axisName != "xaxis" && axisName != "yaxis" && !isScale) || !pad || pad->GetView() || !str_starts_with(pad->GetName(), "Pad_")) return nullopt;
  const string uniqueName = canvas->GetTitle();  // <name>:<group>
  auto plot = std::find_if(mPlots.begin(), mPlots.end(), [&](const Plot& candidate) { return candidate.GetUniqueName() == uniqueName; });
  auto fullPlot = (plot != mPlots.end()) ? FullPlot(*plot) : nullopt;
  if (!fullPlot) return nullopt;
  // the axis as the pad shows it and the code sets it: with hbars the x axis of the histogram is the vertical one (Y)
  char axisLabel = (isScale) ? 'Z' : PlotPainter::PadAxis(pad, axis);
  double_t min{}, max{};
  if (isScale) {
    // the ends of the scale as TPaletteAxis::Paint takes them, with its floor of a log scale, from the histogram of the pad holding
    // the scale (TPaletteAxis lives in libHistPainter, which is not linked: not asked for its histogram)
    const TH1* hist{};
    for (TObject* primitive : *pad->GetListOfPrimitives()) {
      const auto* candidate = dynamic_cast<TH1*>(primitive);
      if (candidate && candidate->GetListOfFunctions()->FindObject(selected)) hist = candidate;
    }
    if (!hist) return nullopt;
    min = hist->GetMinimum(), max = hist->GetMaximum();
    if (pad->GetLogz() && min <= 0. && max > 0.) min = std::min(1., 0.001 * max);
  } else {
    const bool isX = (axisLabel == 'X');
    min = (isX) ? pad->GetUxmin() : pad->GetUymin(), max = (isX) ? pad->GetUxmax() : pad->GetUymax();
    if ((isX) ? pad->GetLogx() : pad->GetLogy()) min = std::pow(10., min), max = std::pow(10., max);
  }
  // a ColorScale() cell shows the scale of another pad, the scale of a 3d histogram is its contents (C)
  auto padID = static_cast<uint8_t>(pad->GetNumber());
  const auto& pads = fullPlot->GetPads();
  if (auto cell = pads.find(padID); isScale && cell != pads.end() && cell->second.GetColorScaleOf().value_or(0) > 0) {
    padID = static_cast<uint8_t>(*cell->second.GetColorScaleOf());
  }
  if (auto scalePad = pads.find(padID); isScale && scalePad != pads.end() && PlotPainter::IsContentScale(scalePad->second, mReader.Buffer())) {
    axisLabel = 'C';
  }
  // pads sharing the axis have one range: the first of them setting it decides (ApplySharedAxes), else the pad itself
  uint8_t setterPad = padID;
  const auto sharedAxes = fullPlot->GetSharedAxes();
  if (auto shared = sharedAxes.find((axisLabel == 'C') ? 'Z' : axisLabel); shared != sharedAxes.end()) {
    auto setsRange = [&](uint8_t member) {
      auto memberPad = pads.find(member);
      if (memberPad == pads.end()) return false;
      auto memberAxis = memberPad->second.GetAxes().find(axisLabel);
      return memberAxis != memberPad->second.GetAxes().end() && (memberAxis->second.GetMinRange() || memberAxis->second.GetMaxRange());
    };
    for (const auto& group : shared->second) {
      if (std::find(group.pads.begin(), group.pads.end(), padID) == group.pads.end()) continue;
      if (auto first = std::find_if(group.pads.begin(), group.pads.end(), setsRange); first != group.pads.end()) {
        setterPad = *first;
      }
    }
  }
  // four digits, more where the range is narrow against its values (so that its ends stay apart)
  const double_t largest = std::max(std::abs(min), std::abs(max));
  const int32_t digits = std::min(15, 4 + ((max > min && largest > 0.) ? std::max(0, static_cast<int32_t>(std::ceil(std::log10(largest / (max - min))))) : 0));
  return fmt::format("{}Pad {}, {} axis{}: {}plot[{}]['{}'].SetRange({:.{}g}, {:.{}g}){}", logger::begin_color(logger::Color::Yellow), pad->GetNumber(), static_cast<char>(std::tolower(axisLabel)),
                     logger::end_color(), logger::begin_color(logger::Color::Green), setterPad, axisLabel, min, digits, max, digits, logger::end_color());
}

//**************************************************************************************************
/**
 * Handles the pending events of the windows kept open ('q' closes one, 'x' all of them, a double-click reports a position or a range); returns whether any is still open.
 */
//**************************************************************************************************
bool PlotManager::Impl::HandleOpenWindows(bool& closeAll)
{
  bool anyOpen = false;
  for (auto& window : mOpenWindows) {
    TCanvas* canvas = window.canvas.get();
    if (IsClosed(canvas)) continue;
    if (auto event = CanvasEvent(canvas); event != window.handledEvent) {  // each event is handled once
      window.handledEvent = event;
      if (canvas->GetEvent() == kKeyPress) {
        const char key = static_cast<char>(canvas->GetEventX());
        window.handledEvent = ConsumeEvent(canvas);
        if (key == 'q') {
          Close(canvas);
          continue;
        }
        if (key == 'x') closeAll = true;
        if (key == 'h') LogWindowKeys();
        if (key == 'c') CopyToClipboard(canvas);
        if (key == 'p') SaveShown(canvas);
        if (auto repainted = (key == 'l') ? SwitchLog(canvas) : nullptr) {
          // the plot painted again takes the place of the one shown
          KeepOnClose(repainted.get());
          ShowAt(repainted.get(), canvas->GetWindowTopX(), canvas->GetWindowTopY());
          Hide(canvas);
          window.canvas = repainted;
          window.handledEvent = CanvasEvent(repainted.get());
        }
      } else if (auto report = (canvas->GetEvent() == kButton1Double) ? ClickReport(canvas) : nullopt) {
        logger::print("{}", *report);  // asked for: shown at any verbosity
      }
    }
    anyOpen = true;
  }
  return anyOpen;
}

//**************************************************************************************************
/**
 * Lists the keys of the windows kept open (key h in such a window, or in the terminal while they are open).
 */
//**************************************************************************************************
void PlotManager::Impl::LogWindowKeys()
{
  // asked for: shown at any verbosity
  logger::print("Keys: q closes the window, x closes all windows (q or x in the terminal: all), c copies the plot to the clipboard, p saves it (as pdf, or in the mode of srp plotmode), l with the pointer on an axis switches its log scale.");
  logger::print("A double-click on a box or shape reports its position, one on an axis or colour scale its range.");
}

//**************************************************************************************************
/**
 * Key l in a window: switches the log scale of the axis under the pointer (an x, y or z axis, or a colour scale) and gives the plot
 * painted with it, as GeneratePlot paints it with that setting (ranges, boxes and shapes follow); null if the pointer is on no axis or
 * the plot could not be painted. Prints the line that sets the scale shown, to be copied into the code (as a double-click does for a
 * position). Pads sharing the axis switch together, and the line names the pad of them whose setting the code has to change.
 */
//**************************************************************************************************
shared_ptr<TCanvas> PlotManager::Impl::SwitchLog(TCanvas* canvas)
{
  // the object the pointer is on: the axis of a histogram (the frame, or data drawn in a 3d view), or the colour scale of 2d data
  TObject* selected = canvas->GetSelected();
  TVirtualPad* selectedPad = canvas->GetSelectedPad();
  const string padName = (selectedPad) ? selectedPad->GetName() : "";
  const auto* axisObject = dynamic_cast<TAxis*>(selected);
  const string axisName = (axisObject) ? axisObject->GetName() : "";
  char axisLabel{};
  if (selectedPad && (axisName == "xaxis" || axisName == "yaxis" || axisName == "zaxis")) {
    axisLabel = PlotPainter::PadAxis(selectedPad, axisObject);  // as the pad shows it: with hbars the x axis of the histogram is Y
  } else if (selected && selected->InheritsFrom("TPaletteAxis")) {
    axisLabel = 'Z';
  }
  const string uniqueName = canvas->GetTitle();  // <name>:<group>
  auto plot = std::find_if(mPlots.begin(), mPlots.end(), [&](const Plot& candidate) { return candidate.GetUniqueName() == uniqueName; });
  auto fullPlot = (axisLabel && str_starts_with(padName, "Pad_") && plot != mPlots.end()) ? FullPlot(*plot) : nullopt;
  if (!fullPlot) {
    // asked for: shown at any verbosity (not in a 3d view, which ROOT turns with this key)
    if (!selectedPad || !selectedPad->GetView()) logger::print("Key l switches the log scale of the axis under the pointer: move the pointer onto an axis.");
    return nullptr;
  }
  auto padID = static_cast<uint8_t>(selectedPad->GetNumber());
  const bool isLog = !((axisLabel == 'X') ? selectedPad->GetLogx() : (axisLabel == 'Y') ? selectedPad->GetLogy()
                                                                                        : selectedPad->GetLogz());
  // a ColorScale() cell shows the scale of another pad
  const auto& pads = fullPlot->GetPads();
  if (auto pad = pads.find(padID); axisLabel == 'Z' && pad != pads.end() && pad->second.GetColorScaleOf().value_or(0) > 0) {
    padID = static_cast<uint8_t>(*pad->second.GetColorScaleOf());
  }
  // pads sharing the axis have one scale: the first of them setting it in the code decides (ApplySharedAxes), else the pad itself
  vector<uint8_t> group{padID};
  const auto sharedAxes = fullPlot->GetSharedAxes();
  if (auto shared = sharedAxes.find(axisLabel); shared != sharedAxes.end()) {
    for (const auto& candidate : shared->second) {
      if (std::find(candidate.pads.begin(), candidate.pads.end(), padID) != candidate.pads.end()) group = candidate.pads;
    }
  }
  auto& switched = mWindowLogScales[uniqueName];
  const auto switchedBefore = switched;
  uint8_t setterPad = padID;
  for (auto member = group.rbegin(); member != group.rend(); ++member) {
    auto pad = pads.find(*member);
    auto axis = (pad != pads.end()) ? pad->second.GetAxes().find(axisLabel) : std::map<char, Plot::Pad::Axis>::const_iterator{};
    if (pad != pads.end() && axis != pad->second.GetAxes().end() && axis->second.GetLog() && !switched.count({*member, axisLabel})) setterPad = *member;
  }
  for (uint8_t member : group) {
    switched[{member, axisLabel}] = isLog;
  }
  shared_ptr<TCanvas> repainted;
  if (!GeneratePlot(*plot, "show", &repainted) || !repainted) {
    ReportFailedPlot(*plot);
    mWindowLogScales[uniqueName] = switchedBefore;  // the plot shown stays
    return nullptr;
  }
  const bool isPython = str_ends_with(Config::Get().Program(mProjectName), ".py");
  const string argument = (isLog) ? "" : (isPython) ? "False"
                                                    : "false";
  // asked for: shown at any verbosity
  logger::print("{}Pad {}, {} axis{}: {}plot[{}]['{}'].SetLog({}){}", logger::begin_color(logger::Color::Yellow), selectedPad->GetNumber(), static_cast<char>(std::tolower(axisLabel)), logger::end_color(),
                logger::begin_color(logger::Color::Green), setterPad, axisLabel, argument, logger::end_color());
  // the pointer is still on the axis: the next key l switches it back without moving the pointer first
  if (auto* pad = dynamic_cast<TPad*>(repainted->GetListOfPrimitives()->FindObject(padName.data()))) {
    const TObject* parent = (axisObject) ? axisObject->GetParent() : nullptr;
    TObject* onAxis{nullptr};
    for (auto* primitive : *pad->GetListOfPrimitives()) {
      auto* hist = dynamic_cast<TH1*>(primitive);
      if (!hist || onAxis) continue;
      if (!axisObject) {
        onAxis = hist->GetListOfFunctions()->FindObject("palette");
      } else if (parent && string(parent->GetName()) == hist->GetName()) {
        onAxis = (axisName == "xaxis") ? hist->GetXaxis() : (axisName == "yaxis") ? hist->GetYaxis()
                                                                                  : hist->GetZaxis();
      }
    }
    if (onAxis) {
      repainted->SetSelected(onAxis);
      repainted->SetSelectedPad(pad);
    }
  }
  return repainted;
}

//**************************************************************************************************
/**
 * Key c in a window: copies the plot as shown to the clipboard, as a png picture (to be pasted into slides, mails or chats), with the
 * tool of the system: osascript on macOS, wl-copy on Wayland, else xclip.
 */
//**************************************************************************************************
void PlotManager::Impl::CopyToClipboard(TCanvas* canvas)
{
  const string uniqueName = canvas->GetTitle();  // <name>:<group>
  const size_t separator = uniqueName.rfind(':');
  const string label = Plot::Label(uniqueName.substr(0, separator), uniqueName.substr(separator + 1));
  std::error_code ec;
  const string file = (std::filesystem::temp_directory_path(ec) / fmt::format("scirooplot_clipboard_{}.png", gSystem->GetPid())).string();
#ifdef __APPLE__
  const string command = fmt::format("osascript -e 'set the clipboard to (read (POSIX file \"{}\") as «class PNGf»)' >/dev/null 2>&1", file);
#else
  auto available = [](const char* tool) { return gSystem->Exec(fmt::format("command -v {} >/dev/null 2>&1", tool).data()) == 0; };
  const char* tool = (gSystem->Getenv("WAYLAND_DISPLAY") && available("wl-copy")) ? "wl-copy" : "xclip";
  if (!available(tool)) {
    logger::warning("Plot {} was not copied to the clipboard: this needs xclip (on Wayland wl-copy).", label);
    return;
  }
  const string command = (string(tool) == "xclip") ? fmt::format("xclip -selection clipboard -t image/png -i '{}' >/dev/null 2>&1", file) : fmt::format("wl-copy --type image/png < '{}' >/dev/null 2>&1", file);
#endif
  // the picture as mode png writes it (ROOT takes one of a canvas on screen from the window system instead)
  {
    const bool wasBatch = gROOT->IsBatch();
    gROOT->SetBatch(true);
    auto batchGuard = make_scope_guard([wasBatch]() { gROOT->SetBatch(wasBatch); });
    auto infoGuard = filter_root_messages([](Int_t level, Bool_t, const char*, const char*) { return level <= kInfo; });
    canvas->Print(file.data());
  }
  const bool copied = std::filesystem::exists(file, ec) && gSystem->Exec(command.data()) == 0;
  std::filesystem::remove(file, ec);
  if (copied) {
    logger::print("Copied plot {} to the clipboard.", label);  // asked for: shown at any verbosity
  } else {
    logger::warning("Plot {} could not be copied to the clipboard.", label);
  }
}

//**************************************************************************************************
/**
 * Key p in a window: saves the plot shown in the output directory, as the mode stored with srp plotmode writes it if that mode writes a
 * file per plot (also several, pdf,png), else as a pdf. The plot is painted for the file as in a run of that mode, with the log scales
 * switched in its window (key l), without zooms made by hand. What the plot reports was said when it was shown: only errors are given.
 */
//**************************************************************************************************
void PlotManager::Impl::SaveShown(TCanvas* canvas)
{
  const string uniqueName = canvas->GetTitle();  // <name>:<group>
  auto plot = std::find_if(mPlots.begin(), mPlots.end(), [&](const Plot& candidate) { return candidate.GetUniqueName() == uniqueName; });
  if (plot == mPlots.end()) return;
  const string label = Plot::Label(*plot);
  if (OutputFolder().empty() && !Config::Get().OutputDirOverride()) {
    const string how = (mProjectName.empty()) ? "SetOutputDirectory" : fmt::format("srp set {} outdir <folder> (or SetOutputDirectory in the program)", mProjectName);
    logger::error("Plot {} was not saved: no output directory was specified (set one with {}).", label, how);
    return;
  }
  const string& stored = Config::Get().PlotMode();
  vector<string> modes = combined_plot_modes(stored);
  if (modes.empty()) {
    const auto& fileModes = file_per_plot_modes();
    modes = {(std::find(fileModes.begin(), fileModes.end(), stored) != fileModes.end()) ? stored : "pdf"};
  }
  // ROOT writes html files from 6.42 on (GeneratePlots refuses the mode before)
  if constexpr (ROOT_VERSION_CODE < ROOT_VERSION(6, 42, 0)) {
    if (std::find(modes.begin(), modes.end(), "html") != modes.end()) {
      logger::error("Plot {} was not saved: mode html (srp plotmode) needs ROOT 6.42 or newer.", label);
      return;
    }
  }
  // painted as for files (batch graphics, the scale of files); ROOT paints the plots on screen with the sizes of gStyle of now
  auto styleGuard = make_scope_guard(PlotPainter::StyleSetter());
  TVirtualX* const displayGraphics = gVirtualX;
  gVirtualX = gGXBatch;
  auto graphicsGuard = make_scope_guard([displayGraphics, wasBatch = gROOT->IsBatch()]() {
    gVirtualX = displayGraphics;
    gROOT->SetBatch(wasBatch);
  });
  auto quietGuard = make_scope_guard([this, wasMuted = logger::muted(), wasFurther = mFurtherMode]() {
    logger::muted() = wasMuted;
    mFurtherMode = wasFurther;
  });
  logger::muted() = true;
  mFurtherMode = true;  // no "Created plot"
  vector<string> files;
  for (const auto& mode : modes) {
    mLastWrittenFile.clear();
    if (GeneratePlot(*plot, mode) && !mLastWrittenFile.empty()) files.push_back(InOutputFolder(mLastWrittenFile));
  }
  canvas->cd();
  if (files.empty()) {
    logger::error("Plot {} could not be saved.", label);
    return;
  }
  logger::print("Saved plot {} to {}.", label, util::join_strings(files, ", "));  // asked for: shown at any verbosity
}

//**************************************************************************************************
/**
 * Waits until the user has closed all windows kept open ('q' closes one, 'x' all of them).
 */
//**************************************************************************************************
void PlotManager::Impl::WaitForOpenWindows()
{
  const bool anyOpen = std::any_of(mOpenWindows.begin(), mOpenWindows.end(), [](const auto& window) { return !IsClosed(window.canvas.get()); });
  if (!anyOpen) {
    mOpenWindows.clear();
    return;
  }
  logger::info("Waiting until all windows are closed (key q closes one, x all of them; q or x in the terminal closes all).");
  while (!gSystem->ProcessEvents()) {
    bool closeAll = false;
    const char terminalKey = TerminalKey();
    if (!HandleOpenWindows(closeAll) || closeAll || terminalKey == 'q' || terminalKey == 'x') break;
    if (terminalKey == 'h') LogWindowKeys();
    gSystem->Sleep(20);
  }
  mOpenWindows.clear();
}

//**************************************************************************************************
/**
 * Keys typed in the terminal steer the windows as well: while windows are open, the terminal delivers single keys without echo.
 * Only for a terminal of a process in the foreground (a process in the background reading the terminal would be stopped).
 * The settings are restored when the windows are closed, at exit, and on the signals that end the program (e.g. Ctrl-C).
 */
//**************************************************************************************************
static termios sSavedTerminal{};  // the settings before the keys were switched on (static: the signal handler restores them)
static bool sTerminalKeysOn{false};
static std::array<struct sigaction, 4> sSavedSignalActions{};
static constexpr std::array<int, 4> sTerminatingSignals{SIGINT, SIGTERM, SIGHUP, SIGQUIT};
void PlotManager::Impl::SetTerminalKeys(bool on)
{
  if (!on) {
    if (!sTerminalKeysOn) return;
    tcsetattr(STDIN_FILENO, TCSANOW, &sSavedTerminal);
    sTerminalKeysOn = false;
    for (size_t i = 0; i < sTerminatingSignals.size(); ++i) {
      sigaction(sTerminatingSignals[i], &sSavedSignalActions[i], nullptr);
    }
    return;
  }
  if (sTerminalKeysOn || !isatty(STDIN_FILENO) || tcgetpgrp(STDIN_FILENO) != getpgrp() || tcgetattr(STDIN_FILENO, &sSavedTerminal) != 0) return;
  termios keys = sSavedTerminal;
  keys.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO);
  keys.c_cc[VMIN] = 0;  // read() returns at once, also without a key
  keys.c_cc[VTIME] = 0;
  if (tcsetattr(STDIN_FILENO, TCSANOW, &keys) != 0) return;
  sTerminalKeysOn = true;
  static bool atExitRegistered{false};
  if (!atExitRegistered) {
    std::atexit([]() { SetTerminalKeys(false); });
    atExitRegistered = true;
  }
  struct sigaction restoreAndEnd{};
  restoreAndEnd.sa_handler = [](int signal) {
    tcsetattr(STDIN_FILENO, TCSANOW, &sSavedTerminal);
    std::signal(signal, SIG_DFL);
    std::raise(signal);
  };
  for (size_t i = 0; i < sTerminatingSignals.size(); ++i) {
    sigaction(sTerminatingSignals[i], &restoreAndEnd, &sSavedSignalActions[i]);
  }
}
char PlotManager::Impl::TerminalKey()
{
  char key{};
  if (!sTerminalKeysOn || tcgetpgrp(STDIN_FILENO) != getpgrp() || read(STDIN_FILENO, &key, 1) != 1) return 0;
  return key;
}

//**************************************************************************************************
/**
 * Show which plots are currently loaded in the framework.
 */
//**************************************************************************************************
void PlotManager::Impl::ListPlots() const
{
  for (const auto& plot : mPlots) {
    logger::print(" - {}", Plot::Label(plot));
    if (plot.GetDescription() && !plot.GetDescription()->empty()) logger::print("     {}", *plot.GetDescription());
  }
}

//**************************************************************************************************
/**
 * Clear the canvas registry of already produced canvases that would all be saved in mode root+.
 */
//**************************************************************************************************
void PlotManager::Impl::ClearCanvasRegistry()
{
  mCanvasRegistry.clear();
  mBrowseCanvases.clear();
}

//**************************************************************************************************
/**
 * ROOT's bitmap output (png, jpg, gif) draws a character beyond ASCII (ü, Δφ, π⁰) as its bytes, one wrong glyph each (vector formats
 * draw it): each such text drawn on the canvas is reported once per run, pointing to ROOT's # syntax.
 */
//**************************************************************************************************
void PlotManager::Impl::WarnNonAsciiTexts(TVirtualPad* pad)
{
  auto check = [this](const char* text) {
    const bool isAscii = !text || std::all_of(text, text + strlen(text), [](char c) { return static_cast<unsigned char>(c) < 0x80; });
    if (isAscii || !mNonAsciiTexts.insert(text).second) return;
    logger::warning("The text \"{}\" has characters beyond ASCII, which ROOT draws wrongly in png, jpg and gif files: write them with ROOT's # syntax (#Delta#phi, #pi^{{0}}, #ddot{{u}}).", text);
  };
  TIter next(pad->GetListOfPrimitives());
  while (TObject* obj = next()) {
    if (auto* subPad = dynamic_cast<TVirtualPad*>(obj)) {
      WarnNonAsciiTexts(subPad);
    } else if (auto* legend = dynamic_cast<TLegend*>(obj)) {
      for (TObject* entry : *legend->GetListOfPrimitives()) {
        check(static_cast<TLegendEntry*>(entry)->GetLabel());
      }
    } else if (auto* pave = dynamic_cast<TPaveText*>(obj)) {
      for (TObject* line : *pave->GetListOfLines()) {
        check(line->GetTitle());
      }
    } else if (auto* text = dynamic_cast<TText*>(obj)) {
      check(text->GetTitle());
    } else if (auto* axis = dynamic_cast<TGaxis*>(obj)) {
      check(axis->GetTitle());
    } else if (auto* hist = dynamic_cast<TH1*>(obj); hist && !TString(next.GetOption()).Contains("same", TString::kIgnoreCase)) {
      // the axes drawn with the frame: titles and alphanumeric labels
      for (TAxis* histAxis : {hist->GetXaxis(), hist->GetYaxis(), hist->GetZaxis()}) {
        check(histAxis->GetTitle());
        for (int32_t bin = 1; histAxis->IsAlphanumeric() && bin <= histAxis->GetNbins(); ++bin) {
          check(histAxis->GetBinLabel(bin));
        }
      }
    }
  }
}

//**************************************************************************************************
/**
 * Declare a setting of the project and get its value: the one set via 'srp set <project> <name> <value>', otherwise the default.
 * SaveProject saves the declarations, so that srp can check and complete the values.
 */
//**************************************************************************************************
bool PlotManager::Impl::Setting(const string& name, bool defaultValue, const string& description)
{
  return DeclareSetting(name, "switch", defaultValue ? "on" : "off", description, {}) == "on";
}

int PlotManager::Impl::Setting(const string& name, int defaultValue, const string& description)
{
  return Config::ParseInteger(DeclareSetting(name, "integer", std::to_string(defaultValue), description, {})).value_or(defaultValue);
}

double PlotManager::Impl::Setting(const string& name, double defaultValue, const string& description)
{
  return Config::ParseNumber(DeclareSetting(name, "number", util::number_to_string(defaultValue), description, {})).value_or(defaultValue);
}

string PlotManager::Impl::Setting(const string& name, const string& defaultValue, const string& description, const vector<string>& choices)
{
  return DeclareSetting(name, "text", defaultValue, description, choices);
}

string PlotManager::Impl::Setting(const string& name, const char* defaultValue, const string& description, const vector<string>& choices)
{
  return Setting(name, string(defaultValue ? defaultValue : ""), description, choices);
}

// the value set for the project if the declaration allows it, otherwise the default; a declaration that is not valid is reported and not saved
string PlotManager::Impl::DeclareSetting(const string& name, const string& type, const string& defaultValue, const string& description, const vector<string>& choices)
{
  if (auto illegal = find_illegal_name_char(name); illegal || name.empty()) {
    logger::error("Setting name '{}' {}: the setting is not declared.", name, illegal ? "contains illegal character '" + *illegal + "'" : "is empty");
    return defaultValue;
  }
  if (Config::kReservedNames.count(name)) {
    logger::error("Setting name {} is reserved for srp: the setting is not declared.", name);
    return defaultValue;
  }
  ptree declaration;
  declaration.put("type", type);
  declaration.put("default", defaultValue);
  if (!description.empty()) declaration.put("description", description);
  for (const auto& choice : choices)
    declaration.add("choice", choice);
  if (const string allowed = Config::AllowedSettingValues(declaration, defaultValue); !allowed.empty()) {
    logger::error("The default '{}' of setting {} is not {}: the setting is not declared.", defaultValue, name, allowed);
    return defaultValue;
  }
  if (auto declared = mSettings.find(name); declared != mSettings.not_found()) {
    if (declared->second != declaration) logger::warning("Setting {} is declared again, differently: the last declaration is saved.", name);
    declared->second = declaration;
  } else {
    mSettings.push_back({name, declaration});
  }
  const string value = mProjectName.empty() ? "" : Config::Get().Property(mProjectName, name);
  if (value.empty()) return defaultValue;
  if (const string allowed = Config::AllowedSettingValues(declaration, value); !allowed.empty()) {
    logger::warning("The value '{}' set for setting {} of project {} is not {}: the default '{}' is used.", value, name, mProjectName, allowed, defaultValue);
    return defaultValue;
  }
  return value;
}

//**************************************************************************************************
/**
 * Saves all required plot definitions and input file locations of the project.
 */
//**************************************************************************************************
bool PlotManager::Impl::SaveProject() const
{
  if (mProjectName.empty()) {
    logger::error("No project given; cannot save the project.");
    return false;
  }
  if (Config::Get().Path().empty()) {
    logger::error("No valid config path; cannot save project {}.", mProjectName);
    return false;
  }
  namespace fs = std::filesystem;

  std::error_code ec;
  if (fs::create_directories(Config::Get().ProjectPath(mProjectName), ec)) {
    logger::info("Created config folder for project {}: {}.", mProjectName, Config::Get().ProjectPath(mProjectName).string());
  } else if (ec) {
    logger::error("Cannot create config folder {} of project {}: {}.", Config::Get().ProjectPath(mProjectName).string(), mProjectName, ec.message());
    return false;
  }

  // everything is saved that can be, a failure leaves out only the message that the plots were saved
  bool saved = mReader.SaveDataSources();
  saved = SavePlots() && saved;
  // the settings declared, for srp (none: a file from an earlier run is removed)
  if (!mSettings.empty()) {
    saved = Config::WriteInfoFile(Config::Get().SettingsFile(mProjectName), mSettings, "the settings") && saved;
  } else if (fs::remove(Config::Get().SettingsFile(mProjectName), ec); ec) {
    logger::warning("Cannot remove {}: srp still offers the settings the program no longer declares.", Config::Get().SettingsFile(mProjectName));
  }

  if (!Config::Get().Exists(mProjectName)) {
    // not registered yet (e.g. the program was run before srp add): a project without program would block the registration
    logger::info("Project {} is not registered yet{}: srp add {} <program> [<outdir>] to plot it with plot.", mProjectName,
                 (mOutputDirectory.empty()) ? "" : ", the output directory is not stored", mProjectName);
  } else if (!mOutputDirectory.empty() && mOutputDirectory != Config::Get().OutputDir(mProjectName)) {
    saved = Config::GetMutable().SetProperty(mProjectName, "outdir", mOutputDirectory) && saved;
    saved = Config::GetMutable().Save() && saved;
  }

  // the plot names for the tab completion of plot
  const auto tabCompPath = Config::Get().ProjectPath(mProjectName) / "tabcomp.csv";
  std::ofstream tabCompFile(tabCompPath);
  for (const auto& plot : mPlots) {
    tabCompFile << plot.GetName() << "," << plot.GetGroup() << "\n";
  }
  tabCompFile.close();
  if (!tabCompFile) logger::warning("Cannot write {}: the tab completion of plot misses the plots of project {}.", tabCompPath.string(), mProjectName);

  // a program run by hand says what it did and how the plots are made (plot and srp init-* run it with SCIROOPLOT_RUN_BY_PLOT)
  if (saved && !std::getenv("SCIROOPLOT_RUN_BY_PLOT") && Config::Get().Exists(mProjectName)) {
    set<string> groups;
    for (const auto& plot : mPlots)
      groups.insert(plot.GetGroup());
    // with the project of one process (SCIROOPLOT_PROJECT) set, the selection is not what is meant to change
    const bool processProject = std::getenv("SCIROOPLOT_PROJECT") && *std::getenv("SCIROOPLOT_PROJECT");
    const string select = (Config::Get().CurrentProject() == mProjectName) ? "" : (processProject) ? fmt::format("SCIROOPLOT_PROJECT={} ", mProjectName)
                                                                                                   : fmt::format("srp select {}, then ", mProjectName);
    logger::log("Saved {} in {} of project {}: {}plot <group> <name> [<mode>] makes them.", plural(mPlots.size(), "plot"), plural(groups.size(), "group"), mProjectName, select);
  }
  return saved;
}

// compiled with the headers of the library (see HeaderLayout)
std::size_t detail::LibraryLayout()
{
  return HeaderLayout();
}
}  // end namespace SciRooPlot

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
#include <TArrow.h>
#include <TBox.h>
#include <TBranch.h>
#include <TCanvas.h>
#include <TChain.h>
#include <TChainElement.h>
#include <TClass.h>
#include <TClonesArray.h>
#include <TCollection.h>
#include <TColor.h>
#include <TEllipse.h>
#include <TError.h>
#include <TExec.h>
#include <TF1.h>
#include <TF2.h>
#include <TF3.h>
#include <TFile.h>
#include <TFolder.h>
#include <TFriendElement.h>
#include <TGClient.h>
#include <TGaxis.h>
#include <TGraph2D.h>
#include <TGraphErrors.h>
#include <TGraphMultiErrors.h>
#include <TH1.h>
#include <THStack.h>
#include <THnBase.h>
#include <TKey.h>
#include <TLeaf.h>
#include <TLeafC.h>
#include <TLegend.h>
#include <TLegendEntry.h>
#include <TLine.h>
#include <TList.h>
#include <TMap.h>
#include <TMath.h>
#include <TMultiGraph.h>
#include <TNamed.h>
#include <TPave.h>
#include <TPaveText.h>
#include <TPolyLine.h>
#include <TROOT.h>
#include <TRefArray.h>
#include <TRootCanvas.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TText.h>
#include <TTree.h>
#include <TTreeFormula.h>
#include <TTreeIndex.h>
#include <TUrl.h>
#include <TVirtualIndex.h>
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
using util::disable_implicit_mt;
using util::edit_distance;
using util::expand_path;
using util::filter_root_messages;
using util::find_container_key;
using util::for_each_item;
using util::has_root_ending;
using util::ignore_root_messages_below;
using util::input_file_name;
using util::is_blank;
using util::is_container;
using util::is_missing_local_file;
using util::is_remote;
using util::is_root_input;
using util::join_strings;
using util::key_inherits;
using util::make_scope_guard;
using util::open_directory;
using util::open_input_file;
using util::path_levels;
using util::plural;
using util::readable_class;
using util::RegexMatcher;
using util::split_input_path;
using util::split_path;
using util::split_string;
using util::str_contains;
using util::str_ends_with;
using util::str_starts_with;
using util::str_upper;

//**************************************************************************************************
/**
 * PlotManager hands its work over to its implementation.
 */
//**************************************************************************************************
PlotManager::PlotManager(const string& projectName) : mImpl(std::make_unique<Impl>(projectName)) {}
PlotManager::~PlotManager() = default;
bool PlotManager::SaveProject() const { return mImpl->SaveProject(); }
void PlotManager::AddDataSource(const string& dataSource, const vector<string>& inputs, bool replace) { mImpl->AddDataSource(dataSource, inputs, replace); }
void PlotManager::AddDataSource(const string& dataSource, std::initializer_list<string> inputs, bool replace) { mImpl->AddDataSource(dataSource, inputs, replace); }
void PlotManager::AddDataSource(const string& dataSource, const string& input, bool replace) { mImpl->AddDataSource(dataSource, input, replace); }
void PlotManager::AddDataSource(const string& dataSource, const vector<TObject*>& inputs, bool replace) { mImpl->AddDataSource(dataSource, inputs, replace); }
void PlotManager::AddDataSource(const string& dataSource, TObject* input, bool replace) { mImpl->AddDataSource(dataSource, input, replace); }
bool PlotManager::SaveDataSources(const optional<string>& file) const { return mImpl->SaveDataSources(file); }
void PlotManager::LoadDataSources(const optional<string>& file, bool replace) { mImpl->LoadDataSources(file, replace); }
vector<string> PlotManager::ExpandInputs(const string& dataSource) const { return mImpl->ExpandInputs(dataSource); }
void PlotManager::AddPlot(Plot plot) { mImpl->AddPlot(std::move(plot)); }
void PlotManager::AddBasePlot(Plot basePlot) { mImpl->AddBasePlot(std::move(basePlot)); }
void PlotManager::AddColorOverview(const string& name, const string& group, const vector<color_t>& colors) { mImpl->AddColorOverview(name, group, colors); }
void PlotManager::AddColorOverview(const string& name, const string& group, const string& basePlot, uint8_t padID) { mImpl->AddColorOverview(name, group, basePlot, padID); }
bool PlotManager::SavePlots(const string& name, const string& group, const optional<string>& file) const { return mImpl->SavePlots(name, group, file); }
bool PlotManager::LoadPlots(const string& name, const string& group, const optional<string>& file) { return mImpl->LoadPlots(name, group, file); }
bool PlotManager::GeneratePlots(const string& mode, const string& name, const string& group) { return mImpl->GeneratePlots(mode, name, group); }
void PlotManager::ListPlots() const { mImpl->ListPlots(); }
void PlotManager::ClearDataBuffer() { mImpl->ClearDataBuffer(); }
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
PlotManager::Impl::Impl(const string& projectName) : mProjectName(projectName), mUserDataFile(UserDataFile(projectName, this))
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
 * The file keeping the in-memory inputs of AddDataSource: UserData.root of the project, without a project a file of this manager in the
 * config path (removed with it); empty without a valid config path.
 */
//**************************************************************************************************
string PlotManager::Impl::UserDataFile(const string& projectName, const Impl* manager)
{
  const auto& configPath = Config::Get().Path();
  if (configPath.empty()) return "";
  if (!projectName.empty()) return (Config::Get().ProjectPath(projectName) / "UserData.root").string();
  return (configPath / fmt::format("UserData_{}_{}_{}.root", gSystem->HostName(), gSystem->GetPid(), reinterpret_cast<std::uintptr_t>(manager))).string();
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
 * The file this process writes the in-memory inputs to: for a project one of the process in the config path, copied to its UserData.root
 * by SaveDataSources (two runs of the program at the same time each write their own), without a project the manager's file.
 */
//**************************************************************************************************
string PlotManager::Impl::UserDataProcessFile() const
{
  if (mProjectName.empty() || mUserDataFile.empty()) return mUserDataFile;
  return (Config::Get().Path() / fmt::format("UserData_{}_{}_{}.root", gSystem->HostName(), gSystem->GetPid(), mProjectName)).string();
}

//**************************************************************************************************
/**
 * Removes the file of the in-memory inputs of a manager without project.
 */
//**************************************************************************************************
PlotManager::Impl::~Impl()
{
  std::error_code ec;  // a destructor must not throw (no permission, a vanished folder)
  if (mProjectName.empty()) std::filesystem::remove(mUserDataFile, ec);
}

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
    auto source = mDataBuffer.find(key.first);
    if (source == mDataBuffer.end()) return false;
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
  for (const auto& [dataSource, buffer] : sorted(mDataBuffer)) {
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
 * Whether a data source can be named so (an empty or illegal name is reported).
 */
//**************************************************************************************************
bool PlotManager::Impl::IsValidDataSourceName(const string& dataSource)
{
  if (dataSource.empty()) {
    logger::error("Specify a name for the data source.");
    return false;
  }
  if (auto illegal = find_illegal_name_char(dataSource)) {
    logger::error("Data source '{}' contains illegal character '{}'.", dataSource, *illegal);
    return false;
  }
  return true;
}

//**************************************************************************************************
/**
 * Define the inputs of a data source: files, folders within files (file.root:folder), directories or wildcard patterns.
 */
//**************************************************************************************************
void PlotManager::Impl::AddDataSource(const string& dataSource, const vector<string>& inputs, bool replace)
{
  if (!IsValidDataSourceName(dataSource)) return;
  if (replace) mInputs.erase(dataSource);
  // data read before is read again from the changed inputs (a tree is then chained over the added file too)
  if (replace || !inputs.empty()) ForgetBufferedData(dataSource);
  for (const auto& input : inputs) {
    string unsetVariable;
    const auto expandedInput = expand_path(input, &unsetVariable);
    if (!expandedInput) {
      // kept as written, so that the data source stays defined: reported where its inputs are expanded for a plot that needs them
      auto& inputsOfDataSource = mInputs[dataSource];
      if (std::find(inputsOfDataSource.begin(), inputsOfDataSource.end(), input) == inputsOfDataSource.end()) inputsOfDataSource.push_back(input);
      continue;
    }
    if (expandedInput->empty()) {
      logger::warning("Skipping input '{}' (data source {}): the path is empty.", input, dataSource);
      continue;
    }
    // a relative path is taken relative to the current directory (as the output directory), so that it can be stored with the project
    const bool relative = !is_remote(*expandedInput) && !util::is_hepdata_input(*expandedInput) && std::filesystem::path(*expandedInput).is_relative();
    // the scheme of a remote input followed by one slash (root:/host/file) is a path below the current directory as written
    if (const size_t schemeEnd = expandedInput->find(":/"); relative && schemeEnd != string::npos) {
      const string scheme = expandedInput->substr(0, schemeEnd);
      if (util::is_common_remote_scheme(scheme)) {
        logger::warning("Input '{}' (data source {}) is taken as a path below the current directory: a remote input has two slashes after its scheme ({}://).", input, dataSource, scheme);
      }
    }
    string stored = (relative) ? std::filesystem::absolute(*expandedInput).lexically_normal().string() : input;
    // a downloaded HEPData file (hepdata:<file>) relative to the current directory as well, where it exists (else it is reported as given)
    if (util::is_hepdata_input(*expandedInput)) {
      const auto [recordOrFile, folderPart] = util::split_hepdata_input(*expandedInput);
      std::error_code existsError;
      if (!util::is_hepdata_record_id(recordOrFile) && std::filesystem::path(recordOrFile).is_relative() && std::filesystem::is_regular_file(recordOrFile, existsError)) {
        stored = string("hepdata:") + std::filesystem::absolute(recordOrFile).lexically_normal().string() + ((folderPart.empty()) ? "" : ":" + folderPart);
      }
    }
    auto& inputsOfDataSource = mInputs[dataSource];
    if (std::find(inputsOfDataSource.begin(), inputsOfDataSource.end(), stored) == inputsOfDataSource.end()) {
      inputsOfDataSource.push_back(stored);
    }
  }
}
void PlotManager::Impl::AddDataSource(const string& dataSource, std::initializer_list<string> inputs, bool replace)
{
  AddDataSource(dataSource, vector<string>(inputs), replace);
}
void PlotManager::Impl::AddDataSource(const string& dataSource, const string& input, bool replace)
{
  AddDataSource(dataSource, {input}, replace);
}

//**************************************************************************************************
/**
 * Define the inputs of a data source by objects in memory: they are copied into the user data file, which becomes an input of it.
 */
//**************************************************************************************************
void PlotManager::Impl::AddDataSource(const string& dataSource, const vector<TObject*>& inputs, bool replace)
{
  if (!IsValidDataSourceName(dataSource)) return;
  if (mUserDataFile.empty()) {
    logger::error("No valid config path; cannot store the objects of data source {}.", dataSource);
    return;
  }
  const string userDataFile = UserDataProcessFile();
  // started fresh once per process: a second PlotManager of the same project keeps the data the first one stored
  static std::set<string> startedFiles;
  const string mode = (startedFiles.count(userDataFile)) ? "UPDATE" : "RECREATE";
  // the folder of the file: the config path, which does not exist before srp first ran
  std::error_code dirError;
  std::filesystem::create_directories(std::filesystem::path(userDataFile).parent_path(), dirError);
  if (!startedFiles.count(userDataFile)) {
    // the files of processes of this host that ended without removing theirs (ended by a signal, e.g. a batch time limit); the config
    // path may be shared with other hosts (a home on a network file system), whose processes this host cannot see
    const string ownHost = fmt::format("UserData_{}_", gSystem->HostName());
    static const std::regex processFile(R"((\d{1,9})_.+\.root)");
    std::error_code listError;
    for (const auto& entry : std::filesystem::directory_iterator(Config::Get().Path(), listError)) {
      const string fileName = entry.path().filename().string();
      if (fileName.compare(0, ownHost.size(), ownHost) != 0) continue;
      const string rest = fileName.substr(ownHost.size());
      std::smatch match;
      if (std::regex_match(rest, match, processFile) && kill(static_cast<pid_t>(std::stol(match[1])), 0) != 0 && errno == ESRCH) {
        std::filesystem::remove(entry.path(), listError);
      }
    }
  }
  // the file of this process is removed when the process ends (SaveDataSources copied that of a project to its UserData.root; that of
  // a manager without project goes with the manager, which Python does not always destroy at exit)
  static struct remove_at_exit_t {
    std::set<string> files;
    ~remove_at_exit_t()
    {
      std::error_code ec;
      for (const auto& file : files)
        std::filesystem::remove(file, ec);
    }
  } removeAtExit;
  removeAtExit.files.insert(userDataFile);

  TDirectory::TContext keepCurrentDirectory;  // the calling program's current directory stays as it is
  TFile file(userDataFile.data(), mode.data());
  if (file.IsZombie()) {
    logger::error("Could not save ROOT data to data source {}.", dataSource);
    return;
  }
  startedFiles.insert(userDataFile);

  TDirectory* dir = file.GetDirectory(dataSource.data());
  if (dir && replace) {
    file.rmdir(dataSource.data());
    dir = nullptr;
  }
  if (!dir) {
    dir = file.mkdir(dataSource.data());
  }
  if (!dir) {
    logger::error("Could not create directory {} in {}.", dataSource, userDataFile);
    return;
  }
  // Lists and directories become folders of the data source (a list without a name, for which ROOT reports its class name,
  // and a file are added item by item), so their items are addressed by path and stored like objects given directly.
  // Folders of the same name are merged; an object replaces one of the same name in its folder.
  set<const TObject*> listsOnPath;  // the lists being added (one inside the other), so a list holding itself is added once
  std::function<void(TObject*, TDirectory*, const string&)> add = [&](TObject* object, TDirectory* target, const string& folder) {
    const string name = object->GetName();
    if (name.empty()) {
      logger::warning("Cannot add nameless object of type {} to data source {}.", object->ClassName(), dataSource);
      return;
    }
    auto* list = (object->InheritsFrom(TMap::Class())) ? nullptr : dynamic_cast<TCollection*>(object);
    auto* directory = dynamic_cast<TDirectory*>(object);
    if (list && listsOnPath.count(list)) {
      logger::warning("Data source {}: the list {}{} contains itself, the repeated one is left out.", dataSource, folder, name);
      return;
    }
    if (list || directory) {
      TDirectory* subDir = target;
      string subFolder = folder;
      if (!dynamic_cast<TFile*>(object) && !(list && name == object->ClassName())) {
        subDir = target->GetDirectory(name.data());
        if (!subDir && target->FindKey(name.data())) {
          // an object of that name is stored there already: a folder cannot be made beside it (ROOT's mkdir would refuse with an error)
          logger::warning("Data source {}: the list {}{} cannot be stored beside the object of the same name, its items are left out (names inside a list must be unique).", dataSource, folder, name);
          return;
        }
        if (!subDir) subDir = target->mkdir(name.data());
        if (!subDir) {
          logger::error("Could not create folder {} in data source {}.", folder + name, dataSource);
          return;
        }
        subFolder += name + "/";
      }
      if (list) {
        listsOnPath.insert(list);
        for (TObject* item : *list) {
          if (item) add(item, subDir, subFolder);
        }
        listsOnPath.erase(list);
        return;
      }
      // a directory: the objects in memory (possibly newer than what is written), then the latest cycle of each key
      set<string> added;
      for (TObject* item : *directory->GetList()) {
        if (item && added.insert(item->GetName()).second) add(item, subDir, subFolder);
      }
      for (auto* key : TRangeDynCast<TKey>(directory->GetListOfKeys())) {
        if (!key || directory->FindKey(key->GetName()) != key || !added.insert(key->GetName()).second) continue;
        if (key_inherits(key, TDirectory::Class())) {
          if (auto* keyDir = directory->GetDirectory(key->GetName())) add(keyDir, subDir, subFolder);  // owned by the file
        } else if (!readable_class(key)) {
          // ReadObj would return an object that is no TObject (e.g. an RNTuple, whose data stays in its file anyway)
          logger::warning("Cannot add {} of class {} from {} (data source {}): {}.", key->GetName(), key->GetClassName(), directory->GetPath(), dataSource,
                          (std::string_view(key->GetClassName()) == "ROOT::RNTuple") ? "give the file by its path to read an RNTuple" : "only TObjects whose class is known can be added");
        } else if (std::unique_ptr<TObject, container_deleter_t> item{key->ReadObj()}) {
          // read from the file: deleted after writing it (a list with all its items)
          add(item.get(), subDir, subFolder);
        } else {
          logger::warning("Could not read {} of class {} from {} (data source {}).", key->GetName(), key->GetClassName(), directory->GetPath(), dataSource);
        }
      }
      return;
    }
    // a name with slashes is a path, as the names of objects in files: the object goes into those folders, where AddData finds it by it
    TDirectory* objectDir = target;
    string storedName = name;
    if (name.find('/') != string::npos) {
      auto parts = path_levels(name);
      if (parts.empty()) {
        logger::warning("Cannot add object {} of type {} to data source {}: its name holds no more than slashes.", name, object->ClassName(), dataSource);
        return;
      }
      storedName = parts.back();
      parts.pop_back();
      for (const auto& part : parts) {
        TDirectory* subDir = objectDir->GetDirectory(part.data());
        if (!subDir && objectDir->FindKey(part.data())) {
          logger::warning("Data source {}: {}{} cannot be stored in folder {}, an object of that name is stored there already.", dataSource, folder, name, part);
          return;
        }
        if (!subDir) subDir = objectDir->mkdir(part.data());
        if (!subDir) {
          logger::error("Could not create folder {} in data source {}.", part, dataSource);
          return;
        }
        objectDir = subDir;
      }
    }
    TKey* storedKey = objectDir->FindKey(storedName.data());
    if (storedKey && key_inherits(storedKey, TDirectory::Class())) {
      logger::warning("Data source {}: {}{} cannot be stored, a folder of that name is stored there already.", dataSource, folder, name);
      return;
    }
    if (storedKey) {
      logger::warning("Data source {} receives a second object named {}{}: it replaces the first one.", dataSource, folder, name);
    }
    objectDir->cd();
    // a tree read from a file keeps its entries in that file, writing it would only store the header: store a copy of all entries
    // (GetDirectory()->GetFile() of a tree in memory is the file opened last, here the one written to)
    if (auto* tree = dynamic_cast<TTree*>(object); tree && tree->GetCurrentFile()) {
      TTree* copy = tree->CloneTree(-1, "fast");  // created in the current directory, i.e. in the target folder
      copy->Write(storedName.data(), TObject::kWriteDelete);
      delete copy;
      return;
    }
    object->Write(storedName.data(), TObject::kSingleKey | TObject::kWriteDelete);  // single key: a map stays one object
  };
  for (auto object : inputs) {
    if (object) add(object, dir, "");
  }
  file.Close();
  AddDataSource(dataSource, {userDataFile + ":" + dataSource}, replace);
}

void PlotManager::Impl::AddDataSource(const string& dataSource, TObject* input, bool replace)
{
  AddDataSource(dataSource, vector<TObject*>{input}, replace);
}

//**************************************************************************************************
/**
 * Data read from the inputs of a data source (also of its folders, dataSource:folder) is read again by the next GeneratePlots.
 */
//**************************************************************************************************
void PlotManager::Impl::ForgetBufferedData(const string& dataSource)
{
  auto isPart = [&](const string& source) { return source == dataSource || str_starts_with(source, dataSource + ":"); };
  // tree requests of other data sources joining a tree of this one: the join is in the name suffix as {...@join=tree|source|keys|alias}
  auto joinsIt = [&](const string& name) {
    return str_contains(name, "join=") && (str_contains(name, "|" + dataSource + "|") || str_contains(name, "|" + dataSource + ":"));
  };
  for (auto it = mInputTimes.begin(); it != mInputTimes.end();)
    it = isPart(it->first) ? mInputTimes.erase(it) : std::next(it);
  for (auto it = mDataBuffer.begin(); it != mDataBuffer.end();) {
    if (isPart(it->first)) {
      it = mDataBuffer.erase(it);
      continue;
    }
    for (auto data = it->second.begin(); data != it->second.end();)
      data = joinsIt(data->first) ? it->second.erase(data) : std::next(data);
    ++it;
  }
  for (auto it = mDataInfoBuffer.begin(); it != mDataInfoBuffer.end();) {
    it = (isPart(it->first)) ? mDataInfoBuffer.erase(it) : std::next(it);
  }
}

//**************************************************************************************************
/**
 * Save dataSource properties currently defined in the manager to a config file.
 */
//**************************************************************************************************
bool PlotManager::Impl::SaveDataSources(const optional<string>& file) const
{
  bool saved = true;
  ptree dataSourcesTree;
  // the in-memory inputs this process wrote are stored as those of the project's UserData.root, to which they are copied (replaced at once)
  const string processFile = UserDataProcessFile();
  bool hasProcessFile{};
  vector<string> unsaved;  // without a project the objects given in memory live in a file removed with the manager
  for (const auto& [dataSource, inputs] : mInputs) {
    ptree inputsOfDataSource;
    for (const auto& input : inputs) {
      if (mProjectName.empty() && !mUserDataFile.empty() && str_starts_with(input, mUserDataFile + ":")) {
        if (unsaved.empty() || unsaved.back() != dataSource) unsaved.push_back(dataSource);
        continue;
      }
      const bool inProcessFile = processFile != mUserDataFile && str_starts_with(input, processFile + ":");
      hasProcessFile = hasProcessFile || inProcessFile;
      inputsOfDataSource.add("INPUT", (inProcessFile) ? mUserDataFile + input.substr(processFile.size()) : input);
    }
    dataSourcesTree.put_child(dataSource, inputsOfDataSource);
  }
  for (const auto& dataSource : unsaved) {
    logger::warning("The objects given in memory for data source {} are not saved: without a project they are kept only while the program runs.", dataSource);
  }
  if (hasProcessFile) {
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(mUserDataFile).parent_path(), ec);
    const string tmpFile = util::temporary_file(mUserDataFile);
    if (!std::filesystem::copy_file(processFile, tmpFile, std::filesystem::copy_options::overwrite_existing, ec) || !util::replace_file(tmpFile, mUserDataFile, ec)) {
      logger::error("Cannot write the in-memory inputs to {}: {}.", mUserDataFile, ec.message());
      saved = false;
    }
  }
  const auto path = InfoFile(file, Config::Get().DataSourcesFile(mProjectName), "save the data sources");
  return path && Config::WriteInfoFile(*path, dataSourcesTree, "the data sources") && saved;
}

//**************************************************************************************************
/**
 * The file to read or write plots or data sources from: the one given, otherwise the one of the project (an error if there is none).
 */
//**************************************************************************************************
optional<string> PlotManager::Impl::InfoFile(const optional<string>& file, const string& projectFile, const string& what) const
{
  if (file) return file;
  if (mProjectName.empty()) {
    logger::error("No project and no file given; cannot {}.", what);
    return std::nullopt;
  }
  if (projectFile.empty()) {
    logger::error("No valid config path; cannot {} of project {}.", what, mProjectName);
    return std::nullopt;
  }
  return projectFile;
}

//**************************************************************************************************
/**
 * Load dataSource properties from config file into manager.
 */
//**************************************************************************************************
void PlotManager::Impl::LoadDataSources(const optional<string>& file, bool replace)
{
  const auto path = InfoFile(file, Config::Get().DataSourcesFile(mProjectName), "load the data sources");
  if (!path) return;
  ptree dataSourcesTree;
  try {
    using boost::property_tree::read_info;
    read_info(expand_path(*path).value_or(""), dataSourcesTree);
  } catch (const std::exception& e) {
    logger::error("Cannot load the data sources: {}.", util::without_final_period(e.what()));
    return;
  }
  for (const auto& [dataSource, inputsTree] : dataSourcesTree) {
    vector<string> inputs;  // as they were added (directories and wildcards are expanded when reading)
    for (const auto& input : inputsTree) {
      inputs.push_back(input.second.get_value<string>());
    }
    AddDataSource(dataSource, inputs, replace);
  }
}

//**************************************************************************************************
/**
 * Paths of the folders matching a (wildcard) path within a directory, e.g. DF_* (in the order of the file).
 */
//**************************************************************************************************
vector<string> PlotManager::Impl::MatchFolders(TDirectory* topDir, const string& pattern)
{
  vector<string> folders;
  std::function<void(TDirectory*, const vector<string>&, size_t, const string&)> match;
  match = [&](TDirectory* dir, const vector<string>& levels, size_t level, const string& path) {
    if (level == levels.size()) {
      folders.push_back(path);
      return;
    }
    set<string> visited;  // keys can appear in several cycles: the latest directory of a name (newer data of the name does not hide it)
    for (auto* key : TRangeDynCast<TKey>(dir->GetListOfKeys())) {
      if (!key || !key_inherits(key, TDirectory::Class()) || !visited.insert(key->GetName()).second) continue;
      if (fnmatch(levels[level].data(), key->GetName(), 0) != 0) continue;
      if (auto* subDir = open_directory(dir, key)) {
        match(subDir, levels, level + 1, path.empty() ? key->GetName() : path + "/" + key->GetName());
      }
    }
  };
  match(topDir, path_levels(pattern), 0, "");
  return folders;
}

//**************************************************************************************************
/**
 * Resolve the inputs of a data source as added into the list of inputs to be searched (files or folders within files):
 * - files keep the order in which they were added, directories are replaced by the files they contain
 *   (recursively, in alphabetical order since directory iteration order is unspecified),
 * - wildcards (*, ?, [...]) in file paths are expanded to all matching files (alphabetical order),
 * - wildcards in the folder after the file name (file.root:DF_*) are expanded to all matching folders (order in the file).
 * Inputs reached more than once are only kept at their first position.
 * A data source restricted to a folder (dataSource:some/folder) consists of that folder within each root file input of the data source
 * (the folder may contain wildcards as well; tables have no folders and are skipped).
 */
//**************************************************************************************************
vector<string> PlotManager::Impl::ExpandInputs(const string& dataSource) const
{
  vector<string> inputs;
  const bool isRestricted = (dataSource.find(':') != string::npos);
  auto inputsIt = mInputs.find(dataSource.substr(0, dataSource.find(':')));
  if (inputsIt == mInputs.end()) return inputs;

  auto hasWildcard = [](const string& str) { return str.find_first_of("*?[") != string::npos; };
  // an input is a file (device and inode, so the same file reached via a symlink, a hard link or "/./" counts once) plus a folder in it;
  // a file that cannot be found keeps its path as identity (it is reported where it is opened)
  using InputID = tuple<dev_t, ino_t, string>;
  map<InputID, string> seen;  // first spelling of each input
  auto fileID = [](const string& filePart) {
    struct stat info{};
    const string path = expand_path(filePart).value_or("");
    return (!is_remote(path) && stat(path.data(), &info) == 0) ? InputID{info.st_dev, info.st_ino, ""} : InputID{0, 0, path};
  };
  auto addInput = [&](const InputID& file, const string& filePart, const string& folder) {
    const string input = folder.empty() ? filePart : filePart + ":" + folder;
    auto [it, isNew] = seen.try_emplace({std::get<0>(file), std::get<1>(file), std::get<2>(file) + ":" + folder}, input);
    if (isNew) {
      inputs.push_back(input);
    } else if (expand_path(it->second) != expand_path(input)) {
      logger::warning("Skipping input {} of data source {}: same file as input {}.", input, dataSource, it->second);
    }
  };

  // folders matching the (wildcard) path within a root file, e.g. DF_* or run*/sub
  // (nullopt for a file that cannot be opened, reported here, ROOT's own messages left out)
  auto expandFolders = [&](const string& fileName, const string& folderPattern) -> std::optional<vector<string>> {
    std::shared_ptr<TFile> file;
    {
      auto quiet = ignore_root_messages_below(kFatal);
      file = OpenInput(fileName);
    }
    if (!file || file->IsZombie()) {
      logger::warning("Cannot open input file {} (data source {}){}.", fileName, dataSource, util::open_failure_reason(fileName));
      return std::nullopt;
    }
    return MatchFolders(file.get(), folderPattern);
  };

  auto addFile = [&](const string& filePart, const string& folderPart) {
    const bool isRootFile = is_root_input(filePart);
    if (isRestricted && !isRootFile) return;  // tables have no folders
    if (!isRootFile && is_remote(filePart)) {
      logger::warning("Skipping table {} (data source {}): tables can only be read from local files.", filePart, dataSource);
      return;
    }
    const string folderPath = SearchedFolder(dataSource, folderPart);
    const InputID file = fileID(filePart);
    if (hasWildcard(folderPath)) {
      const auto folders = expandFolders(expand_path(filePart).value_or(""), folderPath);
      if (!folders) return;
      // inputs that do not contain the folder of a restricted data source are simply not part of it
      if (folders->empty() && !isRestricted) logger::warning("No folders match {} in {} (data source {}).", folderPath, filePart, dataSource);
      for (const auto& folder : *folders) {
        addInput(file, filePart, folder);
      }
    } else {
      addInput(file, filePart, folderPath);
    }
  };

  // remote directories are listed through ROOT's system plugins (XRootD, AliEn): the sorted names in one, nullopt if it is none or cannot be listed
  auto listRemote = [](const string& dir) -> std::optional<vector<string>> {
    if (util::is_grid_path(dir)) return util::list_grid_directory(dir);  // JAliEn lists no directories as a file system
    FileStat_t info;
    if (gSystem->GetPathInfo(dir.data(), info) != 0 || !R_ISDIR(info.fMode)) return std::nullopt;
    void* handle = gSystem->OpenDirectory(dir.data());
    if (!handle) return std::nullopt;
    vector<string> names;
    while (const char* name = gSystem->GetDirEntry(handle)) {
      if (strcmp(name, ".") != 0 && strcmp(name, "..") != 0) names.emplace_back(name);
    }
    gSystem->FreeDirectory(handle);
    std::sort(names.begin(), names.end());
    return names;
  };
  // the remote paths matching a pattern level by level as glob does (* and [...]; ? starts the query of a URL); from: where wildcards may start
  std::function<void(const string&, size_t, vector<string>&)> matchRemote;
  matchRemote = [&](const string& pattern, size_t from, vector<string>& matches) {
    const size_t wildcard = pattern.find_first_of("*[", from);
    if (wildcard == string::npos) {
      FileStat_t info;
      const bool exists = (util::is_grid_path(pattern)) ? util::grid_path_exists(pattern) : gSystem->GetPathInfo(pattern.data(), info) == 0;
      if (from == pattern.size() || exists) matches.push_back(pattern);
      return;
    }
    const size_t levelStart = pattern.rfind('/', wildcard) + 1;
    const size_t levelEnd = std::min(pattern.find('/', wildcard), pattern.size());
    const string level = pattern.substr(levelStart, levelEnd - levelStart);
    for (const auto& name : listRemote(pattern.substr(0, levelStart)).value_or(vector<string>{})) {
      if (fnmatch(level.data(), name.data(), FNM_PERIOD) == 0) matchRemote(pattern.substr(0, levelStart) + name + pattern.substr(levelEnd), levelStart + name.size(), matches);
    }
  };
  // the ROOT files below a remote directory (false if it is none)
  std::function<bool(const string&, vector<string>&)> walkRemote;
  walkRemote = [&](const string& dir, vector<string>& files) {
    const auto names = listRemote(dir);
    if (!names) return false;
    const string base = str_ends_with(dir, "/") ? dir : dir + "/";
    for (const auto& name : *names) {
      if (has_root_ending(name)) {
        files.push_back(base + name);
      } else {
        walkRemote(base + name, files);  // a file is no directory: nothing to list
      }
    }
    return true;
  };

  // literal: a match of a pattern is a path, not a pattern again (a file b?.root would match itself forever, run[1]/ no longer match)
  std::function<void(const string&, bool)> addEntry;
  addEntry = [&](const string& entry, bool literal) {
    // a record of hepdata.net (hepdata:<record>[:folder]): its local copy, downloaded when missing, in the cache folder (srp cache), also
    // with the cache off (a record is downloaded whole in any case)
    if (util::is_hepdata_input(entry)) {
      const auto [recordOrFile, folderPart] = util::split_hepdata_input(entry);
      if (const auto file = util::hepdata_copy(recordOrFile, Config::Get().CacheFolder())) addFile(*file, util::hepdata_table_name(folderPart));
      return;
    }
    auto fileAndFolder = split_input_path(entry);
    // a directory with a folder (dir/:folder, or dir:folder of an existing local directory): that folder in each of its ROOT files
    if (const size_t colon = entry.rfind(':'); fileAndFolder.size() == 1 && colon != string::npos && colon > 0) {
      std::error_code dirError;
      const string dirPart = entry.substr(0, colon);
      if (is_remote(entry)) {
        if (str_ends_with(dirPart, "/")) fileAndFolder = {dirPart, entry.substr(colon + 1)};
      } else if (!std::filesystem::exists(expand_path(entry).value_or(""), dirError) &&
                 (str_ends_with(dirPart, "/") || std::filesystem::is_directory(expand_path(dirPart).value_or(""), dirError))) {
        fileAndFolder = {dirPart, entry.substr(colon + 1)};
      }
    }
    const string& filePart = fileAndFolder[0];
    const string folderPart = (fileAndFolder.size() > 1) ? fileAndFolder[1] : "";

    if (is_remote(filePart)) {
      const string url = expand_path(filePart).value_or("");
      const string path = input_file_name(url);
      const string query = url.substr(path.size());  // kept for every file found
      const string folderSuffix = (fileAndFolder.size() > 1) ? ":" + folderPart : "";
      if (!literal && path.find_first_of("*[") != string::npos) {
        vector<string> matches;
        matchRemote(path, 0, matches);
        if (matches.empty()) logger::warning("No files match {} (data source {}){}.", filePart, dataSource, (util::connect_grid_for(url)) ? "" : util::grid_failure_reason(url));
        for (const auto& match : matches) {
          addEntry(match + query + folderSuffix, true);
        }
        return;
      }
      if (has_root_ending(path) || str_ends_with(path, util::kTableFileEndings)) {
        addFile(filePart, folderPart);
        return;
      }
      vector<string> dirFileNames;
      if (!walkRemote(path, dirFileNames)) {
        logger::warning("Data source entry {} (data source {}) is neither a recognized file type nor a directory that can be listed{}. Skipping.", entry, dataSource, (util::connect_grid_for(url)) ? "" : util::grid_failure_reason(url));
        return;
      }
      if (dirFileNames.empty()) logger::warning("No ROOT files found in directory {} (data source {}).", entry, dataSource);
      std::sort(dirFileNames.begin(), dirFileNames.end());
      for (const auto& fileName : dirFileNames) {
        addFile(fileName + query, folderPart);
      }
      return;
    }

    // a path that exists as written is taken as it is, even with [ ? * in its name
    std::error_code existsError;
    if (!literal && hasWildcard(filePart) && !std::filesystem::exists(expand_path(filePart).value_or(""), existsError)) {
      glob_t matches{};
      const bool found = (glob(expand_path(filePart).value_or("").data(), 0, nullptr, &matches) == 0);
      if (!found) logger::warning("No files match {} (data source {}).", filePart, dataSource);
      // in the order of the bytes, as the files of a directory (glob orders by the collation of the locale the program set)
      vector<string> matchedPaths(matches.gl_pathv, matches.gl_pathv + ((found) ? matches.gl_pathc : 0));
      globfree(&matches);
      std::sort(matchedPaths.begin(), matchedPaths.end());
      for (const auto& matchedPath : matchedPaths) {
        addEntry(matchedPath + ((fileAndFolder.size() > 1) ? ":" + folderPart : ""), true);
      }
      return;
    }
    if (has_root_ending(filePart) || str_ends_with(entry, util::kTableFileEndings)) {
      addFile(filePart, folderPart);
      return;
    }
    string path = expand_path(filePart).value_or("");
    std::error_code dirError;
    if (!std::filesystem::is_directory(path, dirError)) {
      logger::warning("Data source entry {} (data source {}) is neither a recognized file type nor an existing directory. Skipping.", entry, dataSource);
      return;
    }
    // directories that cannot be read are skipped with a warning: their files are missing then (and reported as such where they are needed)
    auto isReadable = [](const std::filesystem::path& dir) { return access(dir.c_str(), R_OK | X_OK) == 0; };
    if (!isReadable(path)) {
      logger::warning("Cannot read directory {} (data source {}). Skipping.", entry, dataSource);
      return;
    }
    vector<string> dirFileNames;
    std::error_code error;
    std::filesystem::recursive_directory_iterator file(path, std::filesystem::directory_options::skip_permission_denied, error);
    for (; !error && file != std::filesystem::recursive_directory_iterator(); file.increment(error)) {
      // hidden files and directories are left out, as a wildcard leaves them out (.ipynb_checkpoints, the ._<name> files of macOS)
      if (file->path().filename().string().front() == '.') {
        if (file->is_directory()) file.disable_recursion_pending();
        continue;
      }
      // linked directories are not followed (they could form cycles or contain the same files twice)
      if (file->is_symlink() && file->is_directory()) {
        logger::warning("Skipping symlinked directory {} (data source {}). Add it as its own entry to include it.", file->path().string(), dataSource);
        continue;
      }
      if (file->is_directory()) {
        if (!isReadable(file->path())) {
          logger::warning("Cannot read directory {} (data source {}). Skipping.", file->path().string(), dataSource);
          file.disable_recursion_pending();
        }
        continue;
      }
      if (has_root_ending(file->path().string()) || str_ends_with(file->path().string(), util::kTableFileEndings)) {
        dirFileNames.push_back(file->path().string());
      }
    }
    // any other error ends the walk (the directory iterator cannot continue after it)
    if (error) logger::warning("Could not read all of directory {} (data source {}): {}.", entry, dataSource, error.message());
    if (dirFileNames.empty()) logger::warning("No ROOT or table files found in directory {} (data source {}).", entry, dataSource);
    std::sort(dirFileNames.begin(), dirFileNames.end());
    for (const auto& fileName : dirFileNames) {
      addFile(fileName, (is_root_input(fileName)) ? folderPart : "");
    }
  };
  for (const auto& entry : inputsIt->second) {
    // a variable set when the input was added and no longer: said once, here, not by everything that would open the input
    if (string unsetVariable; !expand_path(entry, &unsetVariable)) {
      logger::error("Skipping input '{}' (data source {}): the environment variable {} is not set.", entry, dataSource, unsetVariable);
      continue;
    }
    addEntry(entry, false);
  }
  return inputs;
}

//**************************************************************************************************
/**
 * The folder searched in an input of a data source: the folder of the input (inputFolder, empty for a whole file), for a data source
 * restricted to a folder (dataSource:some/folder) that folder within it (either may contain wildcards).
 */
//**************************************************************************************************
string PlotManager::Impl::SearchedFolder(const string& dataSource, const string& inputFolder)
{
  const size_t subFolderPos = dataSource.find(':');
  if (subFolderPos == string::npos) return inputFolder;
  const string subFolder = dataSource.substr(subFolderPos + 1);
  return (inputFolder.empty()) ? subFolder : inputFolder + "/" + subFolder;
}

//**************************************************************************************************
/**
 * Whether a data source is defined (for one restricted to a folder: dataSource:some/folder, the data source it is part of).
 * The data sources of functions and points defined in the plots (AddFunction, AddPoints) always are.
 */
//**************************************************************************************************
bool PlotManager::Impl::IsDataSourceDefined(const string& dataSource) const
{
  if (is_user_defined(dataSource)) return true;
  return mInputs.find(dataSource.substr(0, dataSource.find(':'))) != mInputs.end();
}

//**************************************************************************************************
/**
 * How data is referred to in messages: dataSource:name, or dataSource:folder/name for a data source restricted to a folder.
 */
//**************************************************************************************************
string PlotManager::Impl::DataLocation(const string& dataSource, const string& name)
{
  return dataSource + ((dataSource.find(':') == string::npos) ? ":" : "/") + name;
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
  const auto path = InfoFile(file, Config::Get().PlotsFile(mProjectName), "save the plots");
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

  const auto path = InfoFile(file, Config::Get().PlotsFile(mProjectName), "load the plots");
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
  mDataInfoBuffer.clear();
  ForgetChangedInputs();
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

  size_t nItemsToRead{};
  set<string> sourcesToRead;
  for (const auto& [dataSource, buffer] : mDataBuffer) {
    if (mFurtherMode) break;                    // several modes at once: what the first mode could not read is not tried again
    if (is_user_defined(dataSource)) continue;  // defined in the plots, nothing to read
    for (const auto& [dataName, dataPtr] : buffer) {
      if (IsBuffered(dataSource, dataName)) continue;
      ++nItemsToRead;
      sourcesToRead.insert(dataSource);
    }
  }
  mExpandedInputs.clear();
  mWarnedHiddenTrees.clear();
  mRemoteFiles.clear();
  auto remoteFilesGuard = make_scope_guard([this]() { mRemoteFiles.clear(); });  // closed when the data is read
  // remote inputs are read from local copies (srp cache on), copied when first read and again when the remote file changed: every remote
  // open, also those of RDataFrame; afterwards ROOT reads through the cache only when asked to again (its default)
  // (set up only if an input to read is remote)
  const bool readsRemote = ReadsRemoteInputs(sourcesToRead);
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
  const size_t nInputs = ExpandInputsToRead(sourcesToRead);
  if (nItemsToRead) {
    logger::info("Reading {} from {}{}.", plural(nItemsToRead, "data item"), (nInputs) ? plural(nInputs, "input") + " in " : "", plural(sourcesToRead.size(), "data source"));
  }
  try {
    if (!mFurtherMode) FillBuffer();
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
 * Data sources whose input files were rewritten (or removed) since they were read are read again (one stat per input file;
 * files added since to a directory or wildcard input are not noticed); the data they could not read before is dropped.
 */
//**************************************************************************************************
void PlotManager::Impl::ForgetChangedInputs()
{
  vector<string> rewritten;
  for (const auto& [dataSource, times] : mInputTimes) {
    const bool changed = std::any_of(times.begin(), times.end(), [](const auto& fileTime) {
      std::error_code timeError;
      return std::filesystem::last_write_time(fileTime.first, timeError) != fileTime.second || timeError;
    });
    if (changed) rewritten.push_back(dataSource);
  }
  for (const auto& dataSource : rewritten) {
    logger::info("Inputs of data source {} changed since they were read: they are read again where a plot needs them.", dataSource);
    ForgetBufferedData(dataSource);
  }
  for (auto& [dataSource, buffer] : mDataBuffer) {
    for (auto it = buffer.begin(); it != buffer.end();) {
      it = (it->second) ? std::next(it) : buffer.erase(it);
    }
  }
}

//**************************************************************************************************
/**
 * A data item the plots need: also requests without projection info are registered (trees and tables then report that they cannot
 * be plotted directly).
 */
//**************************************************************************************************
void PlotManager::Impl::RequestData(const string& dataSource, const string& name, const Plot::Pad::Data::data_info_t& info)
{
  mDataBuffer[dataSource][name];
  auto& dataInfos = mDataInfoBuffer[dataSource][name];
  const string nameSuffix = info.GetNameSuffix();
  auto known = std::find_if(dataInfos.begin(), dataInfos.end(), [&](const auto& dataInfo) { return dataInfo.GetNameSuffix() == nameSuffix; });
  if (known == dataInfos.end()) dataInfos.push_back(info);
}

//**************************************************************************************************
/**
 * The input data a plot needs.
 */
//**************************************************************************************************
void PlotManager::Impl::RequestDataOf(Plot& plot)
{
  for (const auto& refFunc : RefFuncsDrawn(plot))
    mDataBuffer[refFunc->GetDataSource()][refFunc->GetName()];
  for (auto& [padID, pad] : plot.GetPads()) {
    if (padID == 0) continue;  // data and frame of pad 0 are not drawn (AddPlot warns about the data), so they are not read either
    auto padData = pad.GetData();
    if (pad.GetFrame()) padData.push_back(pad.GetFrame());  // the frame of a pad is read like its data
    for (const auto& data : padData) {
      RequestData(data->GetDataSource(), data->GetName(), data->GetDataInfo());
      if (data->GetType() == "ratio") {
        const auto& ratio = std::dynamic_pointer_cast<Plot::Pad::Ratio>(data);
        RequestData(ratio->GetDenomDataSource(), ratio->GetDenomName(), ratio->GetDenomDataInfo());
      }
    }
  }
}

//**************************************************************************************************
/**
 * Whether a data source to read or one of the trees joined to its data has a remote input.
 */
//**************************************************************************************************
bool PlotManager::Impl::ReadsRemoteInputs(const set<string>& sourcesToRead) const
{
  auto isRemoteSource = [this](const string& dataSource) {
    auto inputs = mInputs.find(dataSource.substr(0, dataSource.find(':')));
    return inputs != mInputs.end() && std::any_of(inputs->second.begin(), inputs->second.end(), [](const string& input) {
             string unsetVariable;  // reported where the inputs are expanded
             return is_remote(expand_path(input, &unsetVariable).value_or(input));
           });
  };
  bool readsRemote = std::any_of(sourcesToRead.begin(), sourcesToRead.end(), isRemoteSource);
  for (const auto& source : sourcesToRead) {  // and the data sources of joined trees
    auto infos = mDataInfoBuffer.find(source);
    if (infos == mDataInfoBuffer.end()) continue;
    for (const auto& [name, dataInfos] : infos->second) {
      for (const auto& dataInfo : dataInfos) {
        if (!dataInfo.joins) continue;
        for (const auto& join : *dataInfo.joins) {
          readsRemote = readsRemote || (!join.dataSource.empty() && isRemoteSource(join.dataSource));
        }
      }
    }
  }
  return readsRemote;
}

//**************************************************************************************************
/**
 * The inputs of the data sources to read, with the times their files were written (to notice them rewritten); returns their number.
 */
//**************************************************************************************************
size_t PlotManager::Impl::ExpandInputsToRead(const set<string>& sourcesToRead)
{
  size_t nInputs{};
  for (const auto& dataSource : sourcesToRead) {
    // data sources restricted to a folder are read together with the data source they are part of
    const string baseSource = dataSource.substr(0, dataSource.find(':'));
    if (mExpandedInputs.find(baseSource) != mExpandedInputs.end()) continue;
    nInputs += (mExpandedInputs[baseSource] = ExpandInputs(baseSource)).size();
    // UserData.root holds the in-memory inputs of all data sources: AddDataSource already makes their data be read again
    auto& times = mInputTimes[baseSource];
    for (const auto& input : mExpandedInputs[baseSource]) {
      const string fileName = split_input_path(expand_path(input).value_or(""))[0];
      std::error_code timeError;
      const auto time = std::filesystem::last_write_time(fileName, timeError);
      if (!timeError && !is_remote(fileName) && fileName != mUserDataFile && fileName != UserDataProcessFile()) times[fileName] = time;
    }
  }
  return nInputs;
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
    message += "\n         - missing " + DataLocation(dataSource, name);
    if (!dataInfo.dataDims.empty()) message += " [" + dataInfo.GetDescription() + "]";
    if (!IsDataSourceDefined(dataSource)) {
      vector<string> sources;
      for (const auto& [source, inputs] : mInputs)
        sources.push_back(source);
      const auto similar = SimilarNames(dataSource.substr(0, dataSource.find(':')), name_candidates_t(std::move(sources)));
      message += (similar.empty()) ? " (data source not defined)" : " (data source not defined; did you mean " + join_strings(similar, ", ") + "?)";
    } else if (auto it = mNotFoundData.find(dataSource); it != mNotFoundData.end() && it->second.count(name)) {
      string suggestion;
      if (auto similar = mSimilarNames.find(dataSource); similar != mSimilarNames.end()) {
        if (auto names = similar->second.find(name); names != similar->second.end()) {
          suggestion = "; did you mean " + join_strings(names->second, ", ") + "?";
        }
      }
      message += " (not found in the inputs of " + dataSource + suggestion + ")";
    }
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
 * Whether data is already read (in this or a previous GeneratePlots() call). The results of tree and table requests are
 * stored under the name with the suffix of the request, while the entry of the name itself stays empty.
 */
//**************************************************************************************************
bool PlotManager::Impl::IsBuffered(const string& dataSource, const string& name) const
{
  const auto& buffer = mDataBuffer.at(dataSource);
  if (buffer.at(name)) return true;
  auto sourceInfos = mDataInfoBuffer.find(dataSource);
  if (sourceInfos == mDataInfoBuffer.end()) return false;
  auto infos = sourceInfos->second.find(name);
  if (infos == sourceInfos->second.end() || infos->second.empty()) return false;
  return std::all_of(infos->second.begin(), infos->second.end(), [&](const auto& dataInfo) {
    const string nameSuffix = dataInfo.GetNameSuffix();
    if (nameSuffix.empty()) return false;
    auto result = buffer.find(name + nameSuffix);
    return result != buffer.end() && result->second;
  });
}

//**************************************************************************************************
/**
 * Fills all the nodes defined in buffer hash map with data read from files (what is not found is left empty, see GetMissingData).
 */
//**************************************************************************************************
void PlotManager::Impl::FillBuffer()
{
  // data sources restricted to a folder (dataSource:some/folder) are read in the same pass as the data source they are part of,
  // so each input file is opened only once
  mNotFoundData.clear();
  mSimilarNames.clear();
  mHiddenDirectories.clear();
  map<string, vector<string>> sourceGroups;  // data source -> requested data sources that are part of it (itself or restricted to a folder)
  for (const auto& [dataSource, buffer] : mDataBuffer) {
    sourceGroups[dataSource.substr(0, dataSource.find(':'))].push_back(dataSource);
  }
  for (const auto& [baseSource, dataSources] : sourceGroups) {
    ReadSourceGroup(baseSource, dataSources);
  }
}

//**************************************************************************************************
/**
 * Reads the data requested from a data source and from its folders (dataSource:some/folder) in one pass over its inputs; what is not
 * found is noted in mNotFoundData.
 */
//**************************************************************************************************
void PlotManager::Impl::ReadSourceGroup(const string& baseSource, const vector<string>& dataSources)
{
  required_data_t requiredData;
  for (const auto& dataSource : dataSources) {
    for (auto& [dataName, dataPtr] : mDataBuffer[dataSource]) {
      if (IsBuffered(dataSource, dataName)) continue;

      if (is_user_defined(dataSource)) {
        MakeUserData(dataSource, dataName, dataPtr);
        continue;
      }
      auto [path, name] = split_path(dataName);
      requiredData[dataSource][std::move(path)].insert(std::move(name));
    }
  }
  auto allFound = [&]() { return std::all_of(requiredData.begin(), requiredData.end(), [](const auto& entry) { return entry.second.empty(); }); };

  if (allFound()) return;  // nothing left to read, e.g. read by a previous GeneratePlots call

  // open all input files belonging to the data source and extract the data
  mTreeInputs.clear();
  // consecutive inputs in the same file (e.g. its expanded folders) share one open file: the cache of the lists and folders
  // read from it is cleared before the file is closed
  struct open_file_t {
    shared_ptr<TFile> file;  // a remote one is shared with the expansion of the inputs (opened once per reading)
    string name;
    read_cache_t readCache;
    void Close()
    {
      readCache.clear();
      file.reset();
      name.clear();
    }
    ~open_file_t() { Close(); }
  } openFile;
  for (const auto& inputRaw : mExpandedInputs[baseSource]) {
    if (allFound()) break;
    string input = expand_path(inputRaw).value_or("");
    if (str_ends_with(input, util::kTableFileEndings)) {
      // tables have no folders: only part of the data source itself, and only read if requested
      // (a directory source also contains tables nobody asked for, or text files that are no tables at all)
      if (auto it = requiredData.find(baseSource); it != requiredData.end()) {
        if (auto wantedIt = it->second.find(""); wantedIt != it->second.end()) {
          set<string>& wantedNames = wantedIt->second;
          const string name = std::filesystem::path(input).stem().string();
          if (wantedNames.erase(name)) {
            ReadTableData(input, name, baseSource);
            if (wantedNames.empty()) it->second.erase(wantedIt);
          }
        }
      }
    }
    // check if only a sub-folder in input file should be searched
    auto fileNamePath = split_input_path(input);
    string& fileName = fileNamePath[0];
    if (!is_root_input(fileName)) continue;

    if (fileName != openFile.name) {
      openFile.Close();
      std::error_code existsError;
      if (is_missing_local_file(fileName, existsError)) {
        logger::warning("Input file {} not found{} (data source {}).", fileName, existsError ? " (" + existsError.message() + ")" : "", baseSource);
        continue;
      }
      {
        auto quiet = ignore_root_messages_below(kFatal);  // reported below, ROOT's own messages left out
        openFile.file = OpenInput(fileName);
      }
      if (!openFile.file || openFile.file->IsZombie()) {
        logger::warning("Cannot open input file {} (data source {}){}.", fileName, baseSource, util::open_failure_reason(fileName));
        openFile.file.reset();
        continue;
      }
      openFile.name = fileName;
    }
    TFile& inputFile = *openFile.file;
    read_cache_t& readCache = openFile.readCache;

    for (auto& [dataSource, required] : requiredData) {
      if (required.empty()) continue;
      const bool isRestricted = (dataSource.find(':') != string::npos);
      const string folderPath = SearchedFolder(dataSource, (fileNamePath.size() > 1) ? fileNamePath[1] : "");
      const vector<string> folderPaths = (isRestricted && folderPath.find_first_of("*?[") != string::npos) ? MatchFolders(&inputFile, folderPath) : vector<string>{folderPath};
      for (const auto& folderPath : folderPaths) {
        mIsFolderInput = !folderPath.empty();
        mInputFile = fileName;
        TObject* folder = &inputFile;

        // find top level entry point for this input file
        if (!folderPath.empty()) {
          folder = FindSubDirectory(folder, path_levels(folderPath), readCache);
          if (!folder) {
            // inputs that do not contain the folder of a restricted data source (dataSource:some/folder) are simply not part of it
            if (isRestricted) continue;
            // a table missing in the copy of a HEPData record or downloaded file: srp print lists its tables with their data names (named
            // by the file the user gave, not by its copy)
            const std::filesystem::path copy(fileName);
            const bool isRecord = (copy.parent_path() == std::filesystem::path(Config::Get().CacheFolder()) / "hepdata");
            const auto downloaded = util::hepdata_file_of_copy(fileName);
            string hint;
            if (isRecord) hint = " (its tables: srp print hepdata:" + copy.stem().string() + ")";
            if (downloaded) hint = " (its tables: srp print hepdata:" + *downloaded + ")";
            logger::error("Subdirectory {} not found in file {} (data source {}){}.", folderPath, downloaded.value_or(fileName), baseSource, hint);
            continue;
          }
        }

        vector<string> emptySubDirs;
        for (auto& [pathStr, names] : required) {
          if (TObject* subfolder = FindSubDirectory(folder, path_levels(pathStr), readCache)) {
            // recursively traverse the file and look for input files
            string prefix = (pathStr.empty()) ? "" : pathStr + "/";
            string suffix = ":" + dataSource;
            ReadData(subfolder, names, prefix, suffix, dataSource, readCache);
          }
          if (names.empty()) emptySubDirs.push_back(pathStr);
        }

        for (const auto& pathStr : emptySubDirs) {
          required.erase(pathStr);
        }
        // a tree found in a folder of a whole file: the folders beside it that hold the tree too are not read (said once per file);
        // not for a tree asked for with its folder (reco/events): that folder is the one meant
        for (const auto& [treeName, treeInputs] : mTreeInputs[dataSource]) {
          const auto& found = treeInputs.back();
          if (found.file != fileName || found.isFolderInput || found.isRNTuple || treeName.find('/') != string::npos) continue;
          const auto [treeDir, treeLeaf] = split_path(found.treePath);
          if (treeDir.empty()) continue;
          const auto [parentPath, folderName] = split_path(treeDir);
          TDirectory* parent = (parentPath.empty()) ? static_cast<TDirectory*>(&inputFile) : inputFile.GetDirectory(parentPath.data());
          if (!parent) continue;
          vector<string> siblings{folderName};
          set<string> visited{folderName};
          for (auto* key : TRangeDynCast<TKey>(parent->GetListOfKeys())) {
            if (!key || !key_inherits(key, TDirectory::Class()) || !visited.insert(key->GetName()).second) continue;
            auto* sibling = open_directory(parent, key);
            auto* treeKey = (sibling) ? sibling->GetKey(treeLeaf.data()) : nullptr;
            if (treeKey && key_inherits(treeKey, TTree::Class())) siblings.emplace_back(key->GetName());
          }
          if (siblings.size() > 1) WarnTreeInOtherFolders(dataSource, fileName, treeName, (parentPath.empty()) ? "" : parentPath + "/", siblings);
        }
        // trees can also be in further inputs: keep looking for them
        for (const auto& [treeName, treeInputs] : mTreeInputs[dataSource]) {
          auto [path, name] = split_path(treeName);
          required[path].insert(std::move(name));
        }
      }
    }
  }
  ChainTrees(requiredData);
  bool notFound{};
  for (const auto& [dataSource, required] : requiredData) {
    for (const auto& [path, names] : required) {
      for (const auto& name : names) {
        mNotFoundData[dataSource].insert((path.empty()) ? name : path + "/" + name);
        notFound = true;
      }
    }
  }
  if (notFound) FindSimilarNames(baseSource, dataSources);
}

//**************************************************************************************************
/**
 * For the names a data source and its folders (dataSource:some/folder) did not find: the names like them in its inputs, as suggestions in
 * the report of the plots that cannot be made. Only after something was not found: the inputs are walked again, every directory and
 * collection in them (at most 100000 names per data source).
 */
//**************************************************************************************************
void PlotManager::Impl::FindSimilarNames(const string& baseSource, const vector<string>& dataSources)
{
  constexpr size_t kMaxNames = 100000;
  // the inputs were read before: what cannot be opened or looked into has been reported
  auto quiet = ignore_root_messages_below(kFatal);
  auto unmute = make_scope_guard([wasMuted = std::exchange(logger::muted(), true)]() { logger::muted() = wasMuted; });
  for (const auto& dataSource : dataSources) {
    auto notFound = mNotFoundData.find(dataSource);
    if (notFound == mNotFoundData.end()) continue;
    vector<string> names;
    // the names below a folder: the data in directories and collections, by its path from the folder searched
    std::function<void(TObject*, const string&, int32_t)> collect = [&](TObject* folder, const string& prefix, int32_t depth) {
      if (names.size() >= kMaxNames || depth > 20) return;  // a collection may hold itself
      if (auto* directory = dynamic_cast<TDirectory*>(folder)) {
        set<string> seen;  // the latest cycle of a name
        for (auto* key : TRangeDynCast<TKey>(directory->GetListOfKeys())) {
          if (!key || !seen.insert(key->GetName()).second || names.size() >= kMaxNames) continue;
          TClass* keyClass = readable_class(key);
          const string path = prefix + key->GetName();
          if (!keyClass) {
            if (std::string_view(key->GetClassName()) == "ROOT::RNTuple") names.push_back(path);  // read without a class of its own
            continue;
          }
          if (keyClass->InheritsFrom(TDirectory::Class())) {
            if (auto* sub = open_directory(directory, key)) collect(sub, path + "/", depth + 1);
          } else if (is_container(keyClass)) {
            std::unique_ptr<TObject, container_deleter_t> container(key->ReadObj());
            if (container) collect(container.get(), path + "/", depth + 1);
          } else {
            names.push_back(path);
          }
        }
        return;
      }
      for_each_item(folder, [&](const string& name, TObject* item) {
        if (is_container(item->IsA())) {
          collect(item, prefix + name + "/", depth + 1);
        } else {
          names.push_back(prefix + name);
        }
        return names.size() >= kMaxNames;
      });
    };
    for (const auto& inputRaw : mExpandedInputs[baseSource]) {
      if (names.size() >= kMaxNames) break;
      const string input = expand_path(inputRaw).value_or("");
      if (str_ends_with(input, util::kTableFileEndings)) {
        if (dataSource == baseSource) names.push_back(std::filesystem::path(input).stem().string());
        continue;
      }
      // the inputs as they were read: a remote one is opened once per reading, a missing one not tried again
      const auto fileNamePath = split_input_path(input);
      std::error_code existsError;
      if (!is_root_input(fileNamePath[0]) || is_missing_local_file(fileNamePath[0], existsError)) continue;
      auto file = OpenInput(fileNamePath[0]);
      if (!file || file->IsZombie()) continue;
      const string folderPath = SearchedFolder(dataSource, (fileNamePath.size() > 1) ? fileNamePath[1] : "");
      const bool isRestricted = (dataSource.find(':') != string::npos);
      read_cache_t readCache;  // lists and folders on the way to the folder searched
      for (const auto& folder : (isRestricted && folderPath.find_first_of("*?[") != string::npos) ? MatchFolders(file.get(), folderPath) : vector<string>{folderPath}) {
        TObject* searched = (folder.empty()) ? file.get() : FindSubDirectory(file.get(), path_levels(folder), readCache);
        if (searched) collect(searched, "", 0);
      }
    }
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    const name_candidates_t candidates(std::move(names));
    for (const auto& name : notFound->second) {
      auto similar = SimilarNames(name, candidates);
      if (!similar.empty()) mSimilarNames[dataSource][name] = std::move(similar);
    }
  }
}

//**************************************************************************************************
/**
 * Names to suggest from: each upper-cased once, as a whole path and its last part.
 */
//**************************************************************************************************
PlotManager::Impl::name_candidates_t::name_candidates_t(vector<string> candidates) : names(std::move(candidates))
{
  upper.reserve(names.size());
  leaves.reserve(names.size());
  for (const auto& name : names) {
    upper.push_back(str_upper(name));
    leaves.push_back(str_upper(split_path(name).second));
  }
}

//**************************************************************************************************
/**
 * The candidates like a name that was not found, best first and at most three: the same name in other case, the same name in another
 * folder, then names a few typos away (case ignored; one for names of up to 4 characters, two up to 10, else three); among equally good
 * ones those whose whole path is closer (e.g. in the same folder) first.
 */
//**************************************************************************************************
vector<string> PlotManager::Impl::SimilarNames(const string& wanted, const name_candidates_t& candidates)
{
  const string wantedUpper = str_upper(wanted);
  const string wantedLeaf = str_upper(split_path(wanted).second);
  const size_t allowed = (wantedLeaf.size() <= 4) ? 1 : ((wantedLeaf.size() <= 10) ? 2 : 3);
  // at least as many typos as the lengths differ: most names are left out without comparing them
  auto apart = [allowed](const string& a, const string& b) { return std::max(a.size(), b.size()) - std::min(a.size(), b.size()) > allowed; };
  vector<std::tuple<size_t, size_t, string>> ranked;  // how alike, distance of the whole paths, the name
  for (size_t i = 0; i < candidates.names.size(); ++i) {
    const string& candidate = candidates.names[i];
    const string& upper = candidates.upper[i];
    const string& leaf = candidates.leaves[i];
    if (candidate == wanted) continue;  // found, but not readable as data: reported where it was read
    if (upper == wantedUpper) {
      ranked.emplace_back(0, 0, candidate);
      continue;
    }
    if (leaf != wantedLeaf && apart(leaf, wantedLeaf) && apart(upper, wantedUpper)) continue;
    const size_t pathDistance = edit_distance(upper, wantedUpper);
    if (leaf == wantedLeaf) {
      ranked.emplace_back(1, pathDistance, candidate);
    } else if (const size_t distance = std::min(pathDistance, edit_distance(leaf, wantedLeaf)); distance <= allowed) {
      ranked.emplace_back(1 + distance, pathDistance, candidate);
    }
  }
  std::stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) { return std::tie(std::get<0>(a), std::get<1>(a)) < std::tie(std::get<0>(b), std::get<1>(b)); });
  vector<string> similar;
  for (size_t i = 0; i < ranked.size() && i < 3; ++i)
    similar.push_back(std::get<2>(ranked[i]));
  return similar;
}

//**************************************************************************************************
/**
 * Makes the functions and points defined in the plots (AddFunction, AddPoints): nothing is read for them.
 */
//**************************************************************************************************
void PlotManager::Impl::MakeUserData(const string& dataSource, const string& dataName, std::unique_ptr<TObject>& dataPtr)
{
  if (dataSource == kUserGraphs) {
    auto strs = split_string(dataName, ';');
    if (strs.size() == 2) {
      auto xStrs = split_string(strs[0], ',');
      auto yStrs = split_string(strs[1], ',');
      if (!xStrs.size() || xStrs.size() != yStrs.size()) {
        logger::error("Incompatible number of points.");
      } else {
        vector<double_t> x;
        vector<double_t> y;
        try {  // independent of the locale, and subnormal values (1e-310) are numbers, not an error as for std::stod
          for (size_t i = 0; i < xStrs.size(); ++i) {
            x.push_back(util::string_to_type<double_t>(xStrs[i]));
            y.push_back(util::string_to_type<double_t>(yStrs[i]));
          }
          dataPtr.reset(new TGraph(static_cast<int32_t>(x.size()), x.data(), y.data()));
          static_cast<TGraph*>(dataPtr.get())->SetName(dataName.data());
        } catch (const std::invalid_argument& e) {
          logger::error("Cannot read the points {}: {}.", dataName, util::without_final_period(e.what()));
        }
      }
    }
    return;
  }
  // a function is given as formula ("[0] * sin(x)") or as C++ lambda ("[](double* x, double* p) { return std::sin(x[0]); }"):
  // a lambda has no parameters that could be set, its dimension is that of the variables it uses (x[0], x[1], x[2])
  static const std::regex lambdaStart(R"(^\s*\[[^\]]*\]\s*\()");
  const bool isLambda = std::regex_search(dataName, lambdaStart);
  int32_t dim{};
  if (isLambda) {
    static const std::regex signature(R"(^\s*\[\s*\]\s*\(\s*(?:const\s+)?(?:double|Double_t)\s*\*\s*(\w+)\s*,\s*(?:const\s+)?(?:double|Double_t)\s*\*\s*(\w*)\s*\))");
    std::smatch names;
    if (!std::regex_search(dataName, names, signature)) {
      logger::error("Function '{}' needs the form [](double* x, double* p) {{ ... }}.", dataName);
      return;
    }
    const string body = names.suffix();
    const string var = names[1];
    const std::regex variableUse("\\b" + var + "\\b(\\s*\\[\\s*([0-9]+)\\s*\\])?");
    bool isIndexed = true;
    dim = 1;
    for (auto use = std::sregex_iterator(body.begin(), body.end(), variableUse); use != std::sregex_iterator(); ++use) {
      isIndexed = isIndexed && (*use)[2].matched;
      if ((*use)[2].matched) dim = std::max(dim, std::stoi((*use)[2]) + 1);
    }
    if (!isIndexed || dim > 3) {
      logger::error("Function '{}' has to use its variables as {}[0], {}[1] or {}[2].", dataName, var, var, var);
      return;
    }
    if (const string par = names[2]; !par.empty() && std::regex_search(body, std::regex("\\b" + par + "\\b"))) {
      logger::error("Function '{}' uses parameters, which cannot be set: write their values into the function.", dataName);
      return;
    }
  }
  bool isValid{};
  int32_t nParameters{};
  {
    auto quiet = ignore_root_messages_below(kFatal);
    if (isLambda) {
      isValid = TFormula("tmp", dataName.data(), dim, 0, false).IsValid();
    } else {
      TFormula formula("tmp", dataName.data(), false);
      isValid = formula.IsValid();
      dim = formula.GetNdim();
      nParameters = formula.GetNpar();
    }
  }
  if (!isValid) {
    logger::error("'{}' is not a valid function expression.", dataName);
    return;
  }
  // parameters ([0], [a], or those of predefined functions like gaus and pol2) cannot be set and would all be 0
  if (nParameters > 0) {
    logger::error("Function '{}' uses parameters, which cannot be set: write their values into the function.", dataName);
    return;
  }
  // the lambda constructors of ROOT take the number of parameters and dimensions
  constexpr int32_t nPar = 0;
  if (dim <= 1) {
    auto* func = (isLambda) ? new TF1(dataName.data(), dataName.data(), 0., 1., nPar, 1) : new TF1(dataName.data(), dataName.data());
    func->SetNpx(1000);  // drawn across the whole frame, where ROOT's default of 100 points looks angular
    dataPtr.reset(func);
  } else if (dim == 2) {
    dataPtr.reset((isLambda) ? new TF2(dataName.data(), dataName.data(), 0., 1., 0., 1., nPar, 2) : new TF2(dataName.data(), dataName.data()));
  } else if (dim == 3) {
    dataPtr.reset((isLambda) ? new TF3(dataName.data(), dataName.data(), 0., 1., 0., 1., 0., 1., nPar, 3) : new TF3(dataName.data(), dataName.data()));
  } else {
    logger::error("Cannot create function {}.", dataName);
  }
}

//**************************************************************************************************
/**
 * Reads the trees and RNTuples found in the inputs of a data source (mTreeInputs), each over all inputs that contain it, and forgets
 * where they were found.
 */
//**************************************************************************************************
void PlotManager::Impl::ChainTrees(required_data_t& requiredData)
{
  // what a chained tree is made of in words, e.g. "3 files" or "412 folders in 3 files" (empty if it has only one input)
  auto describeInputs = [](const vector<tree_input_t>& treeInputs) -> string {
    if (treeInputs.size() < 2) return "";
    set<string> wholeFiles;
    set<string> filesWithFolders;
    size_t nFolders{};
    for (const auto& treeInput : treeInputs) {
      if (treeInput.isFolderInput) {
        ++nFolders;
        filesWithFolders.insert(treeInput.file);
      } else {
        wholeFiles.insert(treeInput.file);
      }
    }
    vector<string> descriptions;
    if (!wholeFiles.empty()) descriptions.push_back(plural(wholeFiles.size(), "file"));
    if (nFolders) descriptions.push_back(plural(nFolders, "folder") + " in " + plural(filesWithFolders.size(), "file"));
    return (descriptions.size() == 1) ? descriptions[0] : descriptions[0] + " and " + descriptions[1];
  };
  // process the trees found: chained over all inputs of the data source that contain them
  for (const auto& [dataSource, treesInputs] : mTreeInputs) {
    auto& required = requiredData[dataSource];
    for (const auto& [treeName, treeInputs] : treesInputs) {
      const auto [path, name] = split_path(treeName);
      if (auto it = required.find(path); it != required.end()) {
        auto& names = it->second;
        names.erase(name);
        if (names.empty()) required.erase(it);
      }
      // requests that join the same trees share one chain
      using join_t = Plot::Pad::Data::data_info_t::join_t;
      vector<vector<join_t>> joinGroups;
      for (const auto& dataInfo : mDataInfoBuffer[dataSource][treeName]) {
        auto joins = dataInfo.joins.value_or(vector<join_t>{});
        if (std::find(joinGroups.begin(), joinGroups.end(), joins) == joinGroups.end()) joinGroups.push_back(std::move(joins));
      }
      // RNTuples are read by RDataFrame from their files directly; ROOT can chain them only under the same path and cannot join them
      const bool isRNTuple = treeInputs.front().isRNTuple;
      const bool isMixed = std::any_of(treeInputs.begin(), treeInputs.end(), [isRNTuple](const tree_input_t& treeInput) { return treeInput.isRNTuple != isRNTuple; });
      if (isMixed) {
        logger::error("Cannot read {}: it is a TTree in some inputs and an RNTuple in others.", DataLocation(dataSource, treeName));
        continue;
      }
      if (isRNTuple) {
        const string& ntuplePath = treeInputs.front().treePath;
        auto other = std::find_if(treeInputs.begin(), treeInputs.end(), [&ntuplePath](const tree_input_t& treeInput) { return treeInput.treePath != ntuplePath; });
        if (other != treeInputs.end()) {
          logger::error("Cannot read RNTuple {}: ROOT chains RNTuples only under the same path, but it is {} in {} and {} in {}.", DataLocation(dataSource, treeName),
                        ntuplePath, treeInputs.front().file, other->treePath, other->file);
          continue;
        }
        vector<string> files;
        for (const auto& treeInput : treeInputs)
          files.push_back(treeInput.file);
        for (const auto& joins : joinGroups) {
          if (!joins.empty()) {
            logger::error("Cannot join {} to RNTuple {}: ROOT cannot join RNTuples.", joins.front().GetDescription(), DataLocation(dataSource, treeName));
            continue;
          }
          ProcessDataRequests("tree", dataSource, treeName, ":" + dataSource, [ntuplePath, files]() { return std::make_unique<ROOT::RDataFrame>(ntuplePath, files); }, nullptr, describeInputs(treeInputs), joins);
        }
        continue;
      }
      set<string> failedJoins;  // reported already
      for (const auto& joins : joinGroups) {
        auto chain = std::make_shared<TChain>(treeInputs.front().treePath.data());
        for (const auto& treeInput : treeInputs) {
          chain->AddFile(treeInput.file.data(), TTree::kMaxEntries, treeInput.treePath.data());
        }
        vector<shared_ptr<TChain>> joinedChains;
        vector<shared_ptr<join_match_t>> joinMatches;
        bool isJoined = true;
        for (const auto& join : joins) {
          if (failedJoins.count(join.ToString())) {
            isJoined = false;
          } else if (vector<string> joinedFiles; auto error = AttachJoin(*chain, treeName, treeInputs, join, joinedChains, joinMatches, joinedFiles)) {
            logger::error("Cannot join {} to tree {}: {}.", join.GetDescription(), DataLocation(dataSource, treeName), *error);
            failedJoins.insert(join.ToString());
            isJoined = false;
          } else {
            // a tree of another data source (also one without rows): its inputs rewritten make this data source be read again too
            auto& times = mInputTimes[dataSource.substr(0, dataSource.find(':'))];
            for (const auto& fileName : joinedFiles) {
              std::error_code timeError;
              const auto time = std::filesystem::last_write_time(fileName, timeError);
              if (!timeError && !is_remote(fileName) && fileName != mUserDataFile && fileName != UserDataProcessFile()) times[fileName] = time;
            }
          }
          if (!isJoined) break;
        }
        if (!isJoined) continue;
        // an input whose tree has no rows is read as such, as without joins (ROOT warns for it when the chain of a joined tree is split
        // up for the threads of the event loop)
        auto noEmptyTreeWarning = filter_root_messages([](Int_t, Bool_t, const char* location, const char* msg) {
          return TString(location) == "TChain::AddFile" && TString(msg).BeginsWith("Adding tree with no entries");
        });
        ProcessDataRequests("tree", dataSource, treeName, ":" + dataSource, [chain, joinedChains]() { return std::make_unique<ROOT::RDataFrame>(*chain); /* joinedChains: keeps the joined trees alive */ }, chain.get(), describeInputs(treeInputs), joins, joinMatches);
      }
    }
  }
  mTreeInputs.clear();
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
    auto sourceIt = mDataBuffer.find(dataSource);
    if (sourceIt != mDataBuffer.end()) {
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
          logger::warning("Plot {}: the {} range [{}, {}] of {} is ignored: its minimum is not below its maximum.", Plot::Label(fullPlot), axisName, *range->min, *range->max, DataLocation(data->GetDataSource(), data->GetName()));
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
    return painter.GeneratePlot(toPaint, mDataBuffer);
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
      if (padID != 0 && PlotPainter::IsContentScale(pad, mDataBuffer)) contentPads.insert(padID);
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
  if (auto scalePad = pads.find(padID); isScale && scalePad != pads.end() && PlotPainter::IsContentScale(scalePad->second, mDataBuffer)) {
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
 * Clear the data loaded for plots of previous GeneratePlots() calls.
 */
//**************************************************************************************************
void PlotManager::Impl::ClearDataBuffer()
{
  mDataBuffer.clear();
  mDataInfoBuffer.clear();
  mInputTimes.clear();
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
 * Delete a list or folder read from a file with everything in it. Each object is deleted exactly once, also if it is in several lists
 * (ROOT restores objects shared by several lists as shared), independent of the ownership settings of the collections.
 */
//**************************************************************************************************
void PlotManager::Impl::container_deleter_t::operator()(TObject* container) const
{
  vector<TObject*> objects;
  set<TObject*> found;
  std::function<void(TObject*)> collect = [&](TObject* obj) {
    if (!found.insert(obj).second) return;
    objects.push_back(obj);
    if (dynamic_cast<TClonesArray*>(obj) || dynamic_cast<TRefArray*>(obj)) return;  // own their content in a special way, do not own references
    if (auto* stack = dynamic_cast<THStack*>(obj)) {
      // a stack does not delete its histograms
      if (stack->GetHists()) {
        for (TObject* hist : *stack->GetHists())
          collect(hist);
      }
      return;
    }
    if (auto* multiGraph = dynamic_cast<TMultiGraph*>(obj)) {
      // a multigraph deletes its graphs: they are taken out of it and deleted with the rest
      if (auto* graphs = multiGraph->GetListOfGraphs()) {
        for (TObject* graph : *graphs)
          collect(graph);
        graphs->Clear("nodelete");
      }
      return;
    }
    if (auto* map = dynamic_cast<TMap*>(obj)) {
      for (TObject* item : *map) {
        if (auto* pair = dynamic_cast<TPair*>(item)) {
          if (pair->Key()) collect(pair->Key());
          if (pair->Value()) collect(pair->Value());
        }
      }
      map->SetOwnerKeyValue(false, false);
      map->Clear();  // deletes the pairs only
      return;
    }
    TCollection* items = (dynamic_cast<TFolder*>(obj)) ? static_cast<TFolder*>(obj)->GetListOfFolders() : dynamic_cast<TCollection*>(obj);
    if (!items) return;
    for (TObject* item : *items) {
      if (item) collect(item);
    }
    items->SetOwner(false);
    items->Clear("nodelete");
  };
  collect(container);
  for (TObject* obj : objects) {
    delete obj;
  }
}

//**************************************************************************************************
/**
 * Recursively reads data from a directory, folder or collection and adds it to the data buffer. Found dataNames are removed from the set.
 * The first match is the one in the current level; deeper levels are searched only for names not found there.
 * Nothing is taken out of the containers searched (data is read from a file key or copied), so they can be searched again for other names.
 * Lists and folders read from the file are deleted after searching them, unless they are in readCache (then they live as long as the input file).
 */
//**************************************************************************************************
void PlotManager::Impl::ReadData(TObject* folder, set<string>& dataNames, const string& prefix, const string& suffix, const string& dataSource, read_cache_t& readCache)
{
  // store data found (owned: read from a file key, otherwise it belongs to an in-memory container and is copied)
  auto store = [&](TObject* obj, const string& dataName, bool isOwned) {
    dataNames.erase(dataName);
    const string fullName = prefix + dataName;
    if (auto* tree = dynamic_cast<TTree*>(obj)) {
      mDataBuffer[dataSource][fullName].reset(nullptr);
      if (mTreeInputs[dataSource].find(fullName) != mTreeInputs[dataSource].end()) {
        logger::warning("Ignoring tree {} (data source {}) in a list: a tree stored in a list cannot be chained with the same tree in other inputs.", fullName, dataSource);
      } else {
        // trees in lists live in memory only, which RDataFrame can process only single-threaded
        auto mtGuard = disable_implicit_mt();
        ProcessDataRequests("tree", dataSource, fullName, suffix, [tree]() { return std::make_unique<ROOT::RDataFrame>(*tree); }, tree);
      }
      if (isOwned) delete tree;
      return;
    }
    // requests (Project, Profile, Scatter, Efficiency) need a tree or table: otherwise the data would only be reported missing
    if (auto infos = mDataInfoBuffer[dataSource].find(fullName); infos != mDataInfoBuffer[dataSource].end()) {
      for (const auto& info : infos->second) {
        if (info.dataDims.empty()) continue;
        logger::error("Cannot read {} ({}): it is a {}, Project, Profile, Scatter and Efficiency apply to trees and tables only.", DataLocation(dataSource, fullName), info.GetDescription(), obj->ClassName());
      }
    }
    if (!dynamic_cast<TNamed*>(obj)) {
      logger::error("Input data {} (data source {}) is of unsupported type {}.", fullName, dataSource, obj->ClassName());
      if (isOwned) delete obj;
      return;
    }
    if (!isOwned && !(obj = obj->Clone())) {
      logger::error("Could not copy input data {} (data source {}).", fullName, dataSource);
      return;
    }
    // detach from the directory ROOT attached it to (e.g. histograms read from a file or cloned)
    if (auto addToDirectory = obj->IsA()->GetDirectoryAutoAdd()) addToDirectory(obj, nullptr);
    if (!PrepareInput(obj, DataLocation(dataSource, fullName))) {
      delete obj;
      return;
    }
    static_cast<TNamed*>(obj)->SetName((fullName + suffix).data());
    mDataBuffer[dataSource][fullName].reset(obj);
  };

  if (auto* directory = dynamic_cast<TDirectory*>(folder)) {
    for (bool traverse : {false, true}) {
      set<string> visited;  // lists and folders can appear in several cycles: only the latest one (first in the keys) is searched
      for (auto* key : TRangeDynCast<TKey>(directory->GetListOfKeys())) {
        if (dataNames.empty()) return;
        if (!key) continue;
        const string name = key->GetName();
        if (!traverse && !dataNames.count(name)) continue;
        TClass* keyClass = readable_class(key);
        if (traverse) {
          if (!is_container(keyClass)) continue;
          if (!visited.insert(name).second) {
            if (keyClass->InheritsFrom(TDirectory::Class())) WarnHiddenDirectory(directory, name);
            continue;
          }
          if (keyClass->InheritsFrom(TDirectory::Class())) {
            if (auto* subDir = open_directory(directory, key)) {
              ReadData(subDir, dataNames, prefix, suffix, dataSource, readCache);
            }
          } else if (auto cached = readCache.find(key); cached != readCache.end()) {
            ReadData(cached->second.get(), dataNames, prefix, suffix, dataSource, readCache);
          } else if (std::unique_ptr<TObject, container_deleter_t> container{key->ReadObj()}) {
            ReadData(container.get(), dataNames, prefix, suffix, dataSource, readCache);
          }
          continue;
        }
        if (is_container(keyClass)) continue;
        // an RNTuple is no TObject: it has no readable class, but RDataFrame reads it like a tree
        const bool isRNTuple = !keyClass && std::string_view(key->GetClassName()) == "ROOT::RNTuple";
        if (!keyClass && !isRNTuple) {
          logger::warning("Skipping {} (data source {}): unknown or unsupported class {}.", name, dataSource, key->GetClassName());
          continue;
        }
        if (isRNTuple || (keyClass->InheritsFrom(TTree::Class()) && !keyClass->InheritsFrom(TChain::Class()))) {
          // trees stored in files are chained over all files of the data source (processed once all files are searched)
          dataNames.erase(name);
          mDataBuffer[dataSource][prefix + name].reset(nullptr);
          string dirPath = directory->GetPath();  // file.root:/some/folder
          dirPath.erase(0, strlen(directory->GetFile()->GetPath()));
          mTreeInputs[dataSource][prefix + name].push_back({mInputFile, (dirPath.empty() ? "" : dirPath + "/") + name, mIsFolderInput, isRNTuple});
          continue;
        }
        if (TObject* obj = key->ReadObj()) {
          store(obj, name, true);
        } else {
          logger::warning("Could not read {} of class {} (data source {}); the file may be corrupted.", name, key->GetClassName(), dataSource);
        }
      }
    }
  } else if (is_container(folder->IsA())) {
    // a container holding itself (directly or through another one) would be searched forever: the repeated one is left out
    if (!mContainersOnPath.insert(folder).second) {
      logger::warning("{} (data source {}) contains itself: the repeated one is not searched.", folder->GetName(), dataSource);
      return;
    }
    auto onPathGuard = make_scope_guard([this, folder]() { mContainersOnPath.erase(folder); });
    for (bool traverse : {false, true}) {
      for_each_item(folder, [&](const string& name, TObject* obj) {
        if (traverse && is_container(obj->IsA())) {
          ReadData(obj, dataNames, prefix, suffix, dataSource, readCache);
        } else if (!traverse && dataNames.count(name) && !is_container(obj->IsA())) {
          store(obj, name, false);
        }
        return dataNames.empty();
      });
      if (dataNames.empty()) return;
    }
  } else {
    logger::error("Data format {} not supported.", folder->ClassName());
  }
}

//**************************************************************************************************
/**
 * Prepares an object read from an input for plotting (it may be replaced); returns false if it cannot be plotted.
 * Display settings stored with a histogram or graph (axis ranges, minimum and maximum) are kept with the object: the painter applies them
 * only where the object defines the frame of a pad and discards them everywhere else (see PlotPainter::GetDataClone).
 * A function given by a formula has to compile: one calling C++ code unknown to ROOT's interpreter crashes when it is evaluated.
 */
//**************************************************************************************************
bool PlotManager::Impl::PrepareInput(TObject*& obj, const string& location)
{
  // ROOT crashes making the histogram of a TGraphMultiErrors without y error sets (ROOT bug): its points are drawn as a TGraph
  if (auto* multi = dynamic_cast<TGraphMultiErrors*>(obj); multi && !multi->GetNYErrors()) {
    logger::warning("{} is a TGraphMultiErrors without y errors, which ROOT cannot draw: it is drawn as a TGraph.", location);
    auto* graph = new TGraph(static_cast<const TGraph&>(*multi));
    delete obj;
    obj = graph;
    return true;
  }
  if (auto* func = dynamic_cast<TF1*>(obj); func && func->GetFormula()) {
    const TString expression = func->GetFormula()->GetExpFormula();
    bool isValid{};
    {
      auto quiet = ignore_root_messages_below(kFatal);
      // a C++ lambda given as text (TF1 f("f", "[](double* x, double* p) {...}", xmin, xmax, npar)) is compiled as such
      isValid = (func->GetFormula()->TestBit(TFormula::kLambda)) ? TFormula("probe", expression, func->GetNdim(), func->GetNpar(), false).IsValid()
                                                                 : TFormula("probe", expression, false).IsValid();
    }
    if (!isValid) {
      logger::error("Function {} cannot be evaluated: its formula '{}' does not compile. If it calls C++ code of your own, declare that code to ROOT's interpreter before generating the plots (gInterpreter->Declare).",
                    location, expression.Data());
    }
    return isValid;
  }

  return true;
}

//**************************************************************************************************
/**
 * Read table data from file (how: util::table_options).
 */
//**************************************************************************************************
void PlotManager::Impl::ReadTableData(const string& inputFileName, const string& name, const string& dataSource)
{
  const optional<ROOT::RDF::RCsvDS::ROptions> options = util::table_options(inputFileName);
  if (!options) return;
  ProcessDataRequests("table", dataSource, name, ":" + dataSource, [&]() { return std::make_unique<ROOT::RDataFrame>(ROOT::RDF::FromCSV(inputFileName, *options)); }, nullptr);
}

//**************************************************************************************************
/**
 * Find the directory, folder or collection at the path below folder (folder itself for an empty path).
 * Nothing is taken out of the structure, so further paths can be looked up in it. Directories belong to their file,
 * lists and folders read from file keys are kept in readCache (shared by all paths into them while the file is read).
 */
//**************************************************************************************************
TObject* PlotManager::Impl::FindSubDirectory(TObject* folder, const vector<string>& subDirs, read_cache_t& readCache)
{
  for (const auto& subDir : subDirs) {
    TObject* subFolder{nullptr};
    if (auto* directory = dynamic_cast<TDirectory*>(folder)) {
      TKey* key = find_container_key(directory, subDir);
      TClass* keyClass = (key) ? readable_class(key) : nullptr;
      if (key && !keyClass) {
        logger::warning("Cannot look into {} in {}: objects of class {} cannot be read (no dictionary loaded or not a TObject).", subDir, directory->GetPath(), key->GetClassName());
      } else if (keyClass && keyClass->InheritsFrom(TDirectory::Class())) {
        subFolder = open_directory(directory, key);
      } else if (is_container(keyClass)) {
        WarnHiddenDirectory(directory, subDir);
        auto& container = readCache[key];
        if (!container) container.reset(key->ReadObj());
        subFolder = container.get();
      }
    } else {
      // a container of this name (there could also be data of the same name)
      for_each_item(folder, [&](const string& name, TObject* item) {
        if (name == subDir && is_container(item->IsA())) subFolder = item;
        return subFolder != nullptr;
      });
    }
    if (!subFolder) return nullptr;
    folder = subFolder;
  }
  return (folder && is_container(folder->IsA())) ? folder : nullptr;
}

//**************************************************************************************************
/**
 * A directory with a list or folder of its name written after it (ROOT allows only that order) is hidden: paths and the search find the
 * latest key of the name, so nothing in the directory can be read. Reported once per reading of the inputs.
 */
//**************************************************************************************************
void PlotManager::Impl::WarnHiddenDirectory(TDirectory* directory, const string& name)
{
  TKey* latest = find_container_key(directory, name);
  if (!latest || key_inherits(latest, TDirectory::Class())) return;
  for (auto* key : TRangeDynCast<TKey>(directory->GetListOfKeys())) {
    if (!key || name != key->GetName() || !key_inherits(key, TDirectory::Class())) continue;
    string path = directory->GetPath();  // file.root:/some/folder
    path += (path.back() == '/' ? "" : "/") + name;
    if (mHiddenDirectories.insert(path).second) {
      logger::warning("Directory {} cannot be read: a {} of the same name written after it hides it (rename one of them).", path, latest->GetClassName());
    }
    return;
  }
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
 * Warns (once per GeneratePlots call) that a tree of a whole file is read only from the first of the folders holding it (folders: that one
 * first, then the others beside it; inFolder: the path of the folder they are in, with a trailing '/').
 */
//**************************************************************************************************
void PlotManager::Impl::WarnTreeInOtherFolders(const string& dataSource, const string& fileName, const string& treeName, const string& inFolder, const vector<string>& folders)
{
  if (folders.size() < 2 || !mWarnedHiddenTrees.insert(dataSource + "\n" + fileName + "\n" + treeName).second) return;
  // the folders to name instead: the common start of their names and a wildcard (DF_*)
  string common = folders[0];
  for (const auto& folder : folders) {
    common.resize(std::mismatch(common.begin(), common.end(), folder.begin(), folder.end()).first - common.begin());
  }
  logger::warning("Tree {} is in {} folders of {} ({}, {}{}): only the one in {} is read (data source {}). To read all of them, give the folders in the data source, e.g. {}:{}{}*.",
                  treeName, folders.size(), fileName, folders[0], folders[1], (folders.size() > 2) ? ", ..." : "", folders[0], dataSource, fileName, inFolder, common);
}

//**************************************************************************************************
/**
 * Find a tree in the inputs of a data source (the same way as when reading the data source).
 */
//**************************************************************************************************
vector<PlotManager::Impl::tree_input_t> PlotManager::Impl::FindTreeInputs(const string& dataSource, const string& treeName)
{
  vector<tree_input_t> treeInputs;
  string path;
  string name;
  std::tie(path, name) = split_path(treeName);  // not a structured binding: the lambda below captures them
  // first match should be the one in the current folder; traverse deeper only if not found; the folders beside the one the tree is found in
  // that hold it too are not read (siblings: their names, for the warning below)
  vector<string> siblings;
  std::function<optional<string>(TDirectory*)> find;
  find = [&](TDirectory* dir) -> optional<string> {
    if (auto* key = dir->GetKey(name.data()); key && key_inherits(key, TTree::Class())) {
      string dirPath = dir->GetPath();  // file.root:/some/folder
      dirPath.erase(0, strlen(dir->GetFile()->GetPath()));
      return (dirPath.empty() ? "" : dirPath + "/") + name;
    }
    set<string> visited;  // keys can appear in several cycles: the latest directory of a name (newer data of the name does not hide it)
    vector<TKey*> dirKeys;
    for (auto* key : TRangeDynCast<TKey>(dir->GetListOfKeys())) {
      if (key && key_inherits(key, TDirectory::Class()) && visited.insert(key->GetName()).second) dirKeys.push_back(key);
    }
    for (size_t k = 0; k < dirKeys.size(); ++k) {
      auto* subDir = open_directory(dir, dirKeys[k]);
      if (!subDir) continue;
      auto treePath = find(subDir);
      if (!treePath) continue;
      if (siblings.empty() && treePath->find('/') == strlen(subDir->GetName())) {
        for (size_t other = k + 1; other < dirKeys.size(); ++other) {
          auto* otherDir = open_directory(dir, dirKeys[other]);
          auto* key = (otherDir) ? otherDir->GetKey(name.data()) : nullptr;
          if (key && key_inherits(key, TTree::Class())) siblings.emplace_back(dirKeys[other]->GetName());
        }
        if (!siblings.empty()) siblings.insert(siblings.begin(), dirKeys[k]->GetName());
      }
      return treePath;
    }
    return nullopt;
  };
  // the directory at a path below dir, level by level as when reading
  auto subDirectory = [](TDirectory* dir, const string& subPath) -> TDirectory* {
    for (const auto& level : path_levels(subPath)) {
      TKey* key = (dir) ? find_container_key(dir, level) : nullptr;
      dir = (key && key_inherits(key, TDirectory::Class())) ? open_directory(dir, key) : nullptr;
    }
    return dir;
  };
  // a data source only joined is expanded once per GeneratePlots call too (its warnings said once)
  auto expandedIt = mExpandedInputs.find(dataSource);
  if (expandedIt == mExpandedInputs.end()) expandedIt = mExpandedInputs.emplace(dataSource, ExpandInputs(dataSource)).first;
  for (const auto& inputRaw : expandedIt->second) {
    const auto fileNamePath = split_input_path(expand_path(inputRaw).value_or(""));
    const string& fileName = fileNamePath[0];
    std::error_code existsError;
    if (!is_root_input(fileName) || is_missing_local_file(fileName, existsError)) continue;
    auto file = OpenInput(fileName);
    if (!file || file->IsZombie()) continue;
    TDirectory* dir = file.get();
    if (fileNamePath.size() > 1) dir = subDirectory(dir, fileNamePath[1]);
    if (dir && !path.empty()) dir = subDirectory(dir, path);
    if (!dir) continue;
    siblings.clear();
    if (auto treePath = find(dir)) treeInputs.push_back({fileName, *treePath, fileNamePath.size() > 1, false});
    if (!siblings.empty()) WarnTreeInOtherFolders(dataSource, fileName, treeName, (fileNamePath.size() > 1) ? fileNamePath[1] + "/" : "", siblings);
  }
  return treeInputs;
}

//**************************************************************************************************
/**
 * Joins that keep rows without a match: what tells whether a row has one, and the values of the joined columns in rows without (with the
 * column helpers of the join code).
 */
//**************************************************************************************************
struct PlotManager::Impl::join_match_t {
  string alias;                                                     // of a join keeping rows without a match (empty for requiredMatch)
  std::function<ROOT::RDF::RNode(ROOT::RDF::RNode)> defineMatched;  // defines SRP_MATCHED_<alias> (reads the input of a row from SRP_SAMPLE)
  // SRP_MATCHED_<alias> a row needs: a join without rows without a match reads its index from that joined tree
  string requiredMatch;
  // a joined tree without rows: its columns (alias.column, column) defined in every row
  vector<std::pair<string, string>> renames;

  // the types of basic columns as RDataFrame names them (branches as ROOT does, defined columns as C++ does), with the value of each in rows
  // without a match: NaN for floating point, 0 for integers and bool, empty for strings and arrays (and calls f with that value)
  template <typename F>
  static bool WithDefaultOf(const string& type, F&& f)
  {
    auto as = [&](auto value, std::initializer_list<const char*> names) {
      using T = decltype(value);
      for (const char* name : names) {
        if (type == name) return f(std::numeric_limits<T>::has_quiet_NaN ? std::numeric_limits<T>::quiet_NaN() : T{}), true;
        if (type == string("ROOT::VecOps::RVec<") + name + ">") return f(ROOT::RVec<T>{}), true;
        if (type == string("vector<") + name + ">" || type == string("std::vector<") + name + ">") return f(vector<T>{}), true;
      }
      return false;
    };
    return as(Float_t{}, {"Float_t", "float", "Float16_t"}) || as(Double_t{}, {"Double_t", "double", "Double32_t"}) || as(Int_t{}, {"Int_t", "int"}) || as(UInt_t{}, {"UInt_t", "unsigned int"}) ||
           as(Short_t{}, {"Short_t", "short"}) || as(UShort_t{}, {"UShort_t", "unsigned short"}) || as(Char_t{}, {"Char_t", "char"}) ||
           as(UChar_t{}, {"UChar_t", "unsigned char"}) || as(static_cast<signed char>(0), {"signed char"}) || as(Long64_t{}, {"Long64_t", "long long"}) ||
           as(ULong64_t{}, {"ULong64_t", "unsigned long long"}) || as(Long_t{}, {"Long_t", "long"}) || as(ULong_t{}, {"ULong_t", "unsigned long"}) ||
           as(Bool_t{}, {"Bool_t", "bool"}) || as(string{}, {"string", "std::string"});
  }
  // a joined column with its default value in rows without a match (whose joined row is only a stand-in: ROOT cannot read arrays with a separate
  // size column in a missing row); false if its type has no default
  static bool MaskUnmatched(ROOT::RDF::RNode& node, const string& column, const string& matchedColumn)
  {
    return WithDefaultOf(node.GetColumnType(column), [&](auto value) {
      using T = decltype(value);
      node = node.Redefine(column, [value](bool matched, const T& joined) { return (matched) ? joined : value; }, {matchedColumn, column});
    });
  }
  // a copy of an integer column as Long64_t (compiled, without the interpreter)
  static ROOT::RDF::RNode DefineAsLong64(ROOT::RDF::RNode node, const string& name, const string& column)
  {
    std::optional<ROOT::RDF::RNode> result;
    WithDefaultOf(node.GetColumnType(column), [&](auto value) {
      using T = decltype(value);
      if constexpr (std::is_integral_v<T>) {
        result = node.Define(name, [](T v) { return static_cast<Long64_t>(v); }, {column});
      }
    });
    if (!result) throw std::runtime_error(fmt::format("column {} of type {} is no integer", column, node.GetColumnType(column)));
    return *result;
  }
};

//**************************************************************************************************
/**
 * Input file opened for reading: a remote one once per reading of the data.
 */
//**************************************************************************************************
shared_ptr<TFile> PlotManager::Impl::OpenInput(const string& fileName) const
{
  const bool remote = is_remote(fileName);
  auto opened = (remote) ? mRemoteFiles.find(fileName) : mRemoteFiles.end();
  if (opened != mRemoteFiles.end()) return opened->second;
  TDirectory::TContext keepDirectory;  // histograms made later must not end up in a file that stays open
  // a cached copy (srp cache on) whose remote file changed: ROOT copies the file again, but keeps the old copy if one exists (ROOT bug 86);
  // the old copy (ROOT names it by the path of the URL) is removed when ROOT finds it outdated, so that the new copy takes its place (the
  // first open of a remote file in a reading is this one)
  const string cachedCopy = (remote && !string(TFile::GetCacheFileDir()).empty()) ? TFile::GetCacheFileDir() + string(TUrl(fileName.data()).GetFile()) : "";
  auto cacheUpdateGuard = filter_root_messages([&cachedCopy](Int_t level, Bool_t, const char* location, const char* msg) {
    if (cachedCopy.empty() || level != kWarning || !location || string(location) != "TFile::OpenFromCache" || !str_contains(msg, "forcing an update")) return false;
    std::error_code ec;
    std::filesystem::remove(cachedCopy, ec);
    return true;
  });
  shared_ptr<TFile> file = open_input_file(fileName);
  if (remote) mRemoteFiles[fileName] = (file && !file->IsZombie()) ? file : nullptr;
  return file;
}

//**************************************************************************************************
/**
 * Joining a tree to a chain (AttachJoin): the trees joined beside each part of the chain, and the index that gives their rows.
 */
//**************************************************************************************************
struct PlotManager::Impl::join_attach_t {
  // rows of the joined chain within the joined tree beside the chain's current tree: the row number an index column of the chain holds,
  // or the row with the same values of key columns (keys are unique only within one input, e.g. per AO2D DF_ folder; TTreeIndex can only
  // look up values in the whole chain); trees are recognised by file and path, since a multi-threaded RDataFrame rebuilds both chains
  // without empty trees
  using key_t = std::pair<Long64_t, Long64_t>;
  using rows_by_key_t = map<string, map<key_t, Long64_t>>;  // joined tree as file|path -> its row of each key (second key 0 if there is one key)
  class RowIndex : public TVirtualIndex
  {
   public:
    RowIndex(TTree* joinedChain, vector<string> columns, map<string, string> joinedTreeOf, std::shared_ptr<const rows_by_key_t> rowsByKey, bool keepUnmatched)
      : mColumns(std::move(columns)), mJoinedTreeOf(std::move(joinedTreeOf)), mRowsByKey(std::move(rowsByKey)), mKeepUnmatched(keepUnmatched)
    {
      fTree = joinedChain;
    }
    RowIndex(const RowIndex& other) : TVirtualIndex(), mColumns(other.mColumns), mJoinedTreeOf(other.mJoinedTreeOf), mRowsByKey(other.mRowsByKey), mKeepUnmatched(other.mKeepUnmatched)
    {
      fTree = other.fTree;
    }
    RowIndex& operator=(const RowIndex&) = delete;
    ~RowIndex() override
    {
      for (auto* formula : mFormulas)
        delete formula;
    }
    TObject* Clone(const char*) const override { return new RowIndex(*this); }  // RDataFrame copies the index for each thread
    Long64_t GetEntryNumberFriend(const TTree* parent) override
    {
      if (!parent) return -3;
      if (parent->GetReadEntry() >= parent->GetEntriesFast()) return -2;
      if (mFormulas.empty() || mFormulas[0]->GetTree() != parent) {
        for (auto* formula : mFormulas)
          delete formula;
        mFormulas.clear();
        for (const auto& column : mColumns) {
          mFormulas.push_back(new TTreeFormula("RowIndex", column.data(), const_cast<TTree*>(parent)));
          mFormulas.back()->SetQuickLoad(true);
        }
        mTreeNumber = -1;
      }
      // where the rows of the joined tree beside the current tree of the chain start in the joined chain
      if (parent->GetTreeNumber() != mTreeNumber) {
        mTreeNumber = parent->GetTreeNumber();
        mOffset = 0;
        mNRows = 0;
        mRows = nullptr;
        auto* chain = dynamic_cast<const TChain*>(parent);
        auto* joinedChain = dynamic_cast<TChain*>(fTree);
        auto* element = (chain && joinedChain) ? chain->GetListOfFiles()->At(mTreeNumber) : nullptr;
        auto joinedTree = (element) ? mJoinedTreeOf.find(string(element->GetTitle()) + "|" + element->GetName()) : mJoinedTreeOf.end();
        if (joinedTree != mJoinedTreeOf.end()) {
          Long64_t offset = 0;
          for (auto* joinedElement : *joinedChain->GetListOfFiles()) {
            const Long64_t nRows = static_cast<TChainElement*>(joinedElement)->GetEntries();
            if (string(joinedElement->GetTitle()) + "|" + joinedElement->GetName() == joinedTree->second) {
              mOffset = offset;
              mNRows = nRows;
              if (mRowsByKey) {
                auto rows = mRowsByKey->find(joinedTree->second);
                mRows = (rows != mRowsByKey->end()) ? &rows->second : nullptr;
              }
              break;
            }
            offset += nRows;
          }
        }
      }
      Long64_t row = -1;
      if (!mRowsByKey) {
        row = mFormulas[0]->EvalInstance64();
      } else if (mRows) {
        auto match = mRows->find({mFormulas[0]->EvalInstance64(), (mFormulas.size() > 1) ? mFormulas[1]->EvalInstance64() : 0});
        if (match != mRows->end()) row = match->second;
      }
      if (row >= 0 && row < mNRows) return mOffset + row;
      // a join keeping rows without a match gives them a stand-in row (masked when reading), the first one beside or of the joined chain
      if (mKeepUnmatched) return (mNRows > 0) ? mOffset : 0;
      // no match: the joined chain must still have a tree loaded, since the chain attaches it to its current tree only then
      // (otherwise its columns are unknown to the reader of that tree, e.g. if the first row has no match); it keeps the tree
      // when it is asked for the invalid entry
      if (fTree && (!fTree->GetTree() || fTree->GetChainOffset() != mOffset)) fTree->LoadTree((mNRows > 0) ? mOffset : 0);
      return -1;
    }
    void UpdateFormulaLeaves(const TTree* parent) override
    {
      for (auto* formula : mFormulas) {
        formula->SetTree(const_cast<TTree*>(parent));
        formula->UpdateFormulaLeaves();
      }
    }
    void SetTree(TTree* tree) override
    {
      fTree = tree;
      mTreeNumber = -1;
    }
    void Append(const TVirtualIndex*, bool) override {}
    Long64_t GetEntryNumberWithIndex(Long64_t, Long64_t) const override { return -1; }
    Long64_t GetEntryNumberWithBestIndex(Long64_t, Long64_t) const override { return -1; }
    const char* GetMajorName() const override { return mColumns[0].data(); }
    const char* GetMinorName() const override { return (mColumns.size() > 1) ? mColumns[1].data() : ""; }
    bool IsValidFor(const TTree*) override { return true; }
    Long64_t GetN() const override { return 0; }

   private:
    vector<string> mColumns;                          // the index column, or the key columns
    map<string, string> mJoinedTreeOf;                // tree -> its joined tree, each as file|path
    std::shared_ptr<const rows_by_key_t> mRowsByKey;  // null: joined by an index column
    bool mKeepUnmatched{};
    vector<TTreeFormula*> mFormulas;
    Int_t mTreeNumber{-1};
    Long64_t mOffset{};
    Long64_t mNRows{};
    const map<key_t, Long64_t>* mRows{};  // rows by key of the joined tree beside the current tree
  };
  // an index by keys of the whole joined chain that gives rows without a match the stand-in row 0 (masked when reading)
  class KeepingIndex : public TVirtualIndex
  {
   public:
    explicit KeepingIndex(TVirtualIndex* index) : mIndex(index) { fTree = index->GetTree(); }
    KeepingIndex& operator=(const KeepingIndex&) = delete;
    ~KeepingIndex() override { delete mIndex; }
    TObject* Clone(const char* name) const override { return new KeepingIndex(static_cast<TVirtualIndex*>(mIndex->Clone(name))); }
    Long64_t GetEntryNumberFriend(const TTree* parent) override
    {
      const Long64_t entry = mIndex->GetEntryNumberFriend(parent);
      return (entry == -1) ? 0 : entry;  // -1: no match (-2, -3: no entry of the parent)
    }
    void UpdateFormulaLeaves(const TTree* parent) override { mIndex->UpdateFormulaLeaves(parent); }
    void SetTree(TTree* tree) override
    {
      fTree = tree;
      mIndex->SetTree(tree);
    }
    void Append(const TVirtualIndex* index, bool delaySort) override { mIndex->Append(index, delaySort); }
    Long64_t GetEntryNumberWithIndex(Long64_t major, Long64_t minor) const override { return mIndex->GetEntryNumberWithIndex(major, minor); }
    Long64_t GetEntryNumberWithBestIndex(Long64_t major, Long64_t minor) const override { return mIndex->GetEntryNumberWithBestIndex(major, minor); }
    const char* GetMajorName() const override { return mIndex->GetMajorName(); }
    const char* GetMinorName() const override { return mIndex->GetMinorName(); }
    bool IsValidFor(const TTree* parent) override { return mIndex->IsValidFor(parent); }
    Long64_t GetN() const override { return mIndex->GetN(); }

   private:
    TVirtualIndex* mIndex;
  };

  Impl& manager;
  TChain& chain;
  const string treeName;
  const vector<tree_input_t>& treeInputs;
  const Plot::Pad::Data::data_info_t::join_t& join;
  vector<shared_ptr<TChain>>& joinedChains;
  vector<shared_ptr<join_match_t>>& joinMatches;
  vector<string>& joinedFiles;
  map<string, shared_ptr<TFile>> openFiles{};  // each file is opened only once for the checks
  TTree* firstTree{};
  shared_ptr<TChain> joinedChain{};
  const TTree* firstJoinedTree{};
  map<string, string> joinedTreeOf{};    // join by an index column: part of the chain -> its joined tree, each as file|path
  map<string, Long64_t> rowsOfJoined{};  // joined tree as file|path -> its number of rows
  bool joinsNoTree{};                    // no row has a match: the columns are defined in every row, no tree is joined (KeepAllUnmatched)

  // joins the tree to the chain; why this is not possible (if so)
  optional<string> Attach()
  {
    firstTree = GetTree(treeInputs.front().file, treeInputs.front().treePath);
    // a branch of the tree with sub-columns (leaflist, split object) named like the alias would make alias.column ambiguous
    if (auto* branch = (firstTree) ? firstTree->GetBranch(join.GetAlias().data()) : nullptr; branch && (branch->GetNleaves() > 1 || branch->GetListOfBranches()->GetEntries() > 0)) {
      return fmt::format("{} has a branch {}, please specify a different alias", treeName, join.GetAlias());
    }
    // joined by an index column only the order of the joined tree matters
    if (auto error = (join.indexColumn.empty()) ? Reshuffled(firstTree, treeName) : nullopt) return error;
    joinedChain = std::make_shared<TChain>(join.GetAlias().data());
    if (auto error = CollectJoinedTrees()) return error;
    optional<string> error;
    if (!join.indexColumn.empty()) {
      error = IndexByColumn();
    } else if (!join.keys.empty()) {
      error = IndexByKeys();
    }
    if (error || joinsNoTree) return error;  // (KeepAllUnmatched joins no tree)
    chain.AddFriend(joinedChain.get(), join.GetAlias().data());
    joinedChains.push_back(joinedChain);
    return nullopt;
  }
  TTree* GetTree(const string& fileName, const string& treePath)
  {
    auto& file = openFiles[fileName];
    if (!file) file = manager.OpenInput(fileName);
    if (!file || file->IsZombie()) return nullptr;
    return file->Get<TTree>(treePath.data());
  }
  // the entries of a tree written in parallel (multi-threaded Snapshot) are not in their original order: ROOT refuses to match them row by row
  optional<string> Reshuffled(const TTree* tree, const string& description) const
  {
    if (!join.keys.empty() || !tree || !tree->TestBit(TTree::kEntriesReshuffled)) return nullopt;
    return fmt::format("the entries of {} were reshuffled when it was written (multi-threaded Snapshot), it can only be joined by key", description);
  }
  // the leaf of a top-level column with a single value per row, or of a leaf of a leaflist branch (branch.leaf; null if the tree has
  // none), and whether it holds floating-point values
  static TLeaf* ColumnLeaf(const TTree* tree, const string& column)
  {
    auto* branch = (tree) ? const_cast<TTree*>(tree)->GetBranch(column.data()) : nullptr;
    if (branch) return (branch->GetNleaves() == 1) ? static_cast<TLeaf*>(branch->GetListOfLeaves()->At(0)) : nullptr;
    const auto dot = column.find('.');
    auto* leaflist = (tree && dot != string::npos) ? const_cast<TTree*>(tree)->GetBranch(column.substr(0, dot).data()) : nullptr;
    return (leaflist && leaflist->GetListOfBranches()->GetEntries() == 0) ? leaflist->GetLeaf(column.substr(dot + 1).data()) : nullptr;
  }
  static bool IsFloating(const TLeaf* leaf)
  {
    const string type = leaf->GetTypeName();
    return str_contains(type, "Float") || str_contains(type, "Double") || str_contains(type, "float") || str_contains(type, "double");
  }
  // RDataFrame names the input of a row file/path: the inputs of the chain by that name, as file|path
  // (a remote file read from its local copy, srp cache, by the path of the copy: the cache folder followed by the path of the url)
  static vector<string> SamplesOf(const string& part)
  {
    const string file = part.substr(0, part.find('|'));
    const string treePath = part.substr(part.find('|') + 1);
    vector<string> samples{file + "/" + treePath};
    if (is_remote(file) && !string(TFile::GetCacheFileDir()).empty()) samples.push_back(TFile::GetCacheFileDir() + string(TUrl(file.data()).GetFile()) + "/" + treePath);
    return samples;
  }
  // a join keeping rows without a match to a tree without rows in any input: no row has a match, and the columns of the tree have their
  // values for that in every row (no tree is joined)
  optional<string> KeepAllUnmatched()
  {
    const string matchedColumn = "SRP_MATCHED_" + join.GetAlias();
    auto match = std::make_shared<join_match_t>(join_match_t{join.GetAlias()});
    vector<std::pair<string, string>> columns;  // defined column -> type
    for (auto* leaf : TRangeDynCast<TLeaf>(const_cast<TTree*>(firstJoinedTree)->GetListOfLeaves())) {
      auto* branch = (leaf) ? leaf->GetBranch() : nullptr;
      if (!branch || branch->GetMother() != branch || branch->GetListOfBranches()->GetEntries() > 0) continue;  // top-level branches only
      const string column = (branch->GetNleaves() == 1) ? string(branch->GetName()) : string(branch->GetName()) + "." + leaf->GetName();
      string type = leaf->GetTypeName();
      if (dynamic_cast<TLeafC*>(leaf)) {
        type = "std::string";  // a C string, read as a string by RDataFrame
      } else if (leaf->GetLenStatic() > 1 || leaf->GetLeafCount()) {
        type = "ROOT::VecOps::RVec<" + type + ">";
      }
      if (!join_match_t::WithDefaultOf(type, [](auto) {})) {
        logger::warning("Column {}.{} of type {} has no value for rows without a match: it is left out, the joined tree has no rows in any input of {}.", join.GetAlias(), column, type, treeName);
        continue;
      }
      const string defined = "SRP_UNMATCHED_" + join.GetAlias() + "_" + std::to_string(columns.size());
      columns.emplace_back(defined, type);
      match->renames.emplace_back(join.GetAlias() + "." + column, defined);
      if (column.find('.') == string::npos) match->renames.emplace_back(column, defined);
    }
    match->defineMatched = [matchedColumn, columns](ROOT::RDF::RNode node) {
      node = node.Define(matchedColumn, []() { return false; });
      for (const auto& [column, type] : columns) {
        join_match_t::WithDefaultOf(type, [&node, &column = column](auto value) { node = node.Define(column, [value]() { return value; }); });
      }
      return node;
    };
    joinMatches.push_back(match);
    joinsNoTree = true;
    return nullopt;
  }
  // the joined trees: beside each input of the tree (no data source given), or those of the data source
  optional<string> CollectJoinedTrees()
  {
    if (join.dataSource.empty()) {
      // taken from each input of the tree: the name of the joined tree starts where the name of the tree starts
      const auto nLevels = std::count(treeName.begin(), treeName.end(), '/') + 1;
      for (const auto& treeInput : treeInputs) {
        string basePath = treeInput.treePath;
        for (int64_t level = 0; level < nLevels; ++level) {
          basePath = split_path(basePath).first;
        }
        const string path = (basePath.empty()) ? join.tree : basePath + "/" + join.tree;
        auto* joinedTree = GetTree(treeInput.file, path);
        if (!joinedTree) return fmt::format("{}:{} does not exist", treeInput.file, path);
        if (!firstJoinedTree) firstJoinedTree = joinedTree;
        if (!join.indexColumn.empty() || !join.keys.empty()) {
          // an index column or keys give the row within the joined tree of the same input: an empty one is left out (ROOT skips it with a warning)
          if (auto error = Reshuffled(joinedTree, treeInput.file + ":" + path)) return error;
          if (const Long64_t nRows = joinedTree->GetEntries(); nRows > 0) {
            joinedChain->AddFile(treeInput.file.data(), nRows, path.data());
            joinedTreeOf[treeInput.file + "|" + treeInput.treePath] = treeInput.file + "|" + path;
            rowsOfJoined[treeInput.file + "|" + path] = nRows;
          }
          continue;
        }
        // without keys the rows of the trees in each input belong together
        if (join.keys.empty()) {
          auto* tree = GetTree(treeInput.file, treeInput.treePath);
          const Long64_t nRows = (tree) ? tree->GetEntries() : 0;
          if (joinedTree->GetEntries() != nRows) return fmt::format("{}:{} has {} rows, {} has {}", treeInput.file, path, joinedTree->GetEntries(), treeInput.treePath, nRows);
          if (auto error = Reshuffled(tree, treeInput.file + ":" + treeInput.treePath)) return error;
          if (auto error = Reshuffled(joinedTree, treeInput.file + ":" + path)) return error;
        }
        joinedChain->AddFile(treeInput.file.data(), TTree::kMaxEntries, path.data());
      }
    } else {
      if (!manager.IsDataSourceDefined(join.dataSource)) return fmt::format("data source {} is not defined", join.dataSource);
      const auto joinedInputs = manager.FindTreeInputs(join.dataSource, join.tree);
      if (joinedInputs.empty()) return fmt::format("it was not found in data source {}", join.dataSource);
      for (const auto& joinedInput : joinedInputs) {
        joinedChain->AddFile(joinedInput.file.data(), TTree::kMaxEntries, joinedInput.treePath.data());
        joinedFiles.push_back(joinedInput.file);
      }
      firstJoinedTree = GetTree(joinedInputs.front().file, joinedInputs.front().treePath);
      if (auto error = Reshuffled(firstJoinedTree, join.tree)) return error;
      // without keys the rows of all inputs are matched in the order of the inputs
      if (join.keys.empty() && joinedChain->GetEntries() != chain.GetEntries()) {
        return fmt::format("it has {} rows, {} has {}", joinedChain->GetEntries(), treeName, chain.GetEntries());
      }
    }
    return nullopt;
  }
  // the index by the row number an index column of the chain (or of a tree joined before) holds
  optional<string> IndexByColumn()
  {
    const string matchedColumn = "SRP_MATCHED_" + join.GetAlias();
    // the index column is one of the tree or of a tree joined before (alias.column, or column if the tree has none of that name):
    // the chain loads its joined trees in the order of the joins, so the row of an earlier one is known when the index is evaluated
    const string treeAlias = split_path(treeName).second;
    // a column whose name has a dot itself (a branch of a split object, event.fIndex) is taken whole
    const bool wholeName = ColumnLeaf(firstTree, join.indexColumn) || std::any_of(joinedChains.begin(), joinedChains.end(), [&](const auto& other) { return ColumnLeaf(other.get(), join.indexColumn); });
    const auto dot = (wholeName) ? string::npos : join.indexColumn.find('.');
    const string qualifier = (dot == string::npos) ? "" : join.indexColumn.substr(0, dot);
    const string column = join.indexColumn.substr((dot == string::npos) ? 0 : dot + 1);
    const TTree* indexTree = (qualifier.empty() || qualifier == treeAlias) ? firstTree : nullptr;
    string indexExpression = column;
    string indexTreeDescription = treeName;
    if (!indexTree || !ColumnLeaf(indexTree, column)) {
      vector<string> holders;  // aliases of the joined trees that have the column
      for (const auto& other : joinedChains) {
        if ((qualifier.empty() || qualifier == other->GetName()) && ColumnLeaf(other.get(), column)) holders.push_back(other->GetName());
      }
      const bool isJoinedAlias = std::any_of(joinedChains.begin(), joinedChains.end(), [&](const auto& other) { return qualifier == other->GetName(); });
      // a tree joined before without rows in any input, keeping every row without a match (its columns are defined, alias.column and
      // column): no row has a match here either
      const auto noRows = std::find_if(joinMatches.begin(), joinMatches.end(), [&](const auto& match) {
        if (match->renames.empty()) return false;
        if (!qualifier.empty()) return match->alias == qualifier;
        return holders.empty() && std::any_of(match->renames.begin(), match->renames.end(), [&](const auto& rename) { return rename.first == column; });
      });
      if (noRows != joinMatches.end() && !isJoinedAlias) {
        if (join.keepUnmatched && firstJoinedTree) return KeepAllUnmatched();
        return fmt::format("index column {}: {} has no rows in any input of {}, so no row has a match", join.indexColumn, (*noRows)->alias, treeName);
      }
      if (!qualifier.empty() && qualifier != treeAlias && !isJoinedAlias) {
        return fmt::format("index column {}: {} is neither {} nor a tree joined before", join.indexColumn, qualifier, treeAlias);
      }
      if (holders.empty()) {
        if (!qualifier.empty()) return fmt::format("{} has no column {}", (qualifier == treeAlias) ? treeName : qualifier, column);
        return (joinedChains.empty()) ? fmt::format("{} has no column {}", treeName, column) : fmt::format("neither {} nor a tree joined before has a column {}", treeName, column);
      }
      if (holders.size() > 1) return fmt::format("index column {} exists in {}, please write alias.column, e.g. {}.{}", column, util::join_strings(holders, " and "), holders[0], column);
      indexExpression = holders[0] + "." + column;
      indexTreeDescription = holders[0];
      indexTree = std::find_if(joinedChains.begin(), joinedChains.end(), [&](const auto& other) { return holders[0] == other->GetName(); })->get();
    }
    // the index column holds a single integer per row
    auto* leaf = ColumnLeaf(indexTree, column);
    if (IsFloating(leaf) || leaf->GetLenStatic() > 1 || leaf->GetLeafCount()) {
      return fmt::format("index column {} of {} is of type {}, but it must hold one integer per row", column, indexTreeDescription, leaf->GetTypeName());
    }
    if (joinedTreeOf.empty()) return (join.keepUnmatched) ? KeepAllUnmatched() : fmt::format("it has no rows in any input of {}", treeName);
    // an index read from a tree joined before that keeps rows without a match is only one if that tree has a match
    const string holder = (indexTree != firstTree) ? indexTreeDescription : "";
    const bool holderKeeps = std::any_of(joinMatches.begin(), joinMatches.end(), [&](const auto& match) { return match->alias == holder; });
    const string holderMatched = (holderKeeps) ? "SRP_MATCHED_" + holder : "";
    if (!join.keepUnmatched && holderKeeps) joinMatches.push_back(std::make_shared<join_match_t>(join_match_t{"", nullptr, holderMatched}));
    if (join.keepUnmatched) {
      // a row has its match if its index is a row of the joined tree beside it (and the tree holding the index has its match)
      auto nRowsOf = std::make_shared<std::unordered_map<string, Long64_t>>();
      for (const auto& [part, joined] : joinedTreeOf) {
        for (const auto& sample : SamplesOf(part)) {
          (*nRowsOf)[sample] = rowsOfJoined[joined];
        }
      }
      const string indexColumn = "SRP_INDEX_" + join.GetAlias();
      auto defineMatched = [=](ROOT::RDF::RNode node) {
        node = join_match_t::DefineAsLong64(node, indexColumn, indexExpression);
        auto isRow = [nRowsOf](const string& sample, Long64_t row) {
          auto nRows = nRowsOf->find(sample);
          return nRows != nRowsOf->end() && row >= 0 && row < nRows->second;
        };
        node = node.Define(matchedColumn, isRow, {"SRP_SAMPLE", indexColumn});
        if (!holderMatched.empty()) {
          node = node.Redefine(matchedColumn, [](bool matched, bool holderMatched) { return matched && holderMatched; }, {matchedColumn, holderMatched});
        }
        return node;
      };
      joinMatches.push_back(std::make_shared<join_match_t>(join_match_t{join.GetAlias(), defineMatched}));
    }
    joinedChain->SetTreeIndex(new RowIndex(joinedChain.get(), {indexExpression}, std::move(joinedTreeOf), nullptr, join.keepUnmatched));  // owned by the chain
    return nullopt;
  }
  // the index by the values of key columns
  optional<string> IndexByKeys()
  {
    const string matchedColumn = "SRP_MATCHED_" + join.GetAlias();
    for (const auto& key : join.keys) {
      for (const auto* tree : {static_cast<const TTree*>(firstTree), firstJoinedTree}) {
        // keys are top-level columns with a single value, the join filter addresses the first one as alias.key
        auto* leaf = ColumnLeaf(tree, key);
        const string treeDescription = (tree == firstTree) ? treeName : join.tree;
        if (!leaf) return fmt::format("{} has no column {}", treeDescription, key);
        // the values are compared as integers
        if (IsFloating(leaf)) return fmt::format("key column {} of {} is of type {}, but keys must be integers", key, treeDescription, leaf->GetTypeName());
      }
    }
    // a tree of the same data source: its keys are matched within the joined tree beside each input (e.g. per AO2D DF_ folder)
    if (join.dataSource.empty()) {
      if (joinedTreeOf.empty()) return (join.keepUnmatched) ? KeepAllUnmatched() : fmt::format("it has no rows in any input of {}", treeName);
      auto rowsByKey = std::make_shared<rows_by_key_t>();
      for (const auto& [part, joined] : joinedTreeOf) {
        if (rowsByKey->count(joined)) continue;
        const auto bar = joined.find('|');
        auto* joinedTree = GetTree(joined.substr(0, bar), joined.substr(bar + 1));
        if (!joinedTree) return fmt::format("{} cannot be read", joined.substr(0, bar) + ":" + joined.substr(bar + 1));
        vector<std::unique_ptr<TTreeFormula>> keyFormulas;
        for (const auto& key : join.keys) {
          keyFormulas.push_back(std::make_unique<TTreeFormula>("key", key.data(), joinedTree));
        }
        auto& rows = (*rowsByKey)[joined];
        for (Long64_t row = 0; row < joinedTree->GetEntries(); ++row) {
          joinedTree->LoadTree(row);
          const key_t key{keyFormulas[0]->EvalInstance64(), (keyFormulas.size() > 1) ? keyFormulas[1]->EvalInstance64() : 0};
          // each key may appear only once in a joined tree, otherwise it is undefined which of the rows is matched
          if (!rows.emplace(key, row).second) {
            const string where = joined.substr(0, bar) + ":" + joined.substr(bar + 1);
            return (join.keys.size() > 1) ? fmt::format("{} = {} and {} = {} appears in more than one row of {}", join.keys[0], key.first, join.keys[1], key.second, where)
                                          : fmt::format("{} = {} appears in more than one row of {}", join.keys[0], key.first, where);
          }
        }
      }
      if (join.keepUnmatched) {
        // a row has its match if its keys are in the joined tree beside it
        auto rowsOfSample = std::make_shared<std::unordered_map<string, const map<key_t, Long64_t>*>>();
        for (const auto& [part, joined] : joinedTreeOf) {
          for (const auto& sample : SamplesOf(part)) {
            (*rowsOfSample)[sample] = &rowsByKey->at(joined);
          }
        }
        const vector<string> keys = join.keys;
        const string alias = join.GetAlias();
        std::shared_ptr<const rows_by_key_t> rows = rowsByKey;  // kept alive with the lookup
        auto defineMatched = [=](ROOT::RDF::RNode node) {
          auto has = [rowsOfSample, rows](const string& sample, Long64_t major, Long64_t minor) {
            auto rowsOf = rowsOfSample->find(sample);
            return rowsOf != rowsOfSample->end() && rowsOf->second->count({major, minor}) > 0;
          };
          node = join_match_t::DefineAsLong64(node, "SRP_KEY0_" + alias, keys[0]);
          if (keys.size() > 1) {
            node = join_match_t::DefineAsLong64(node, "SRP_KEY1_" + alias, keys[1]);
            return node.Define(matchedColumn, has, {"SRP_SAMPLE", "SRP_KEY0_" + alias, "SRP_KEY1_" + alias});
          }
          return node.Define(matchedColumn, [has](const string& sample, Long64_t major) { return has(sample, major, 0); }, {"SRP_SAMPLE", "SRP_KEY0_" + alias});
        };
        joinMatches.push_back(std::make_shared<join_match_t>(join_match_t{alias, defineMatched}));
      }
      joinedChain->SetTreeIndex(new RowIndex(joinedChain.get(), join.keys, std::move(joinedTreeOf), std::move(rowsByKey), join.keepUnmatched));  // owned by the chain
      return nullopt;
    }
    if (join.keepUnmatched && joinedChain->GetEntries() == 0) return KeepAllUnmatched();
    auto index = [&]() {
      auto quiet = ignore_root_messages_below(kFatal);  // duplicates and keys that are too large are reported below
      return std::make_unique<TTreeIndex>(joinedChain.get(), join.keys[0].data(), (join.keys.size() > 1) ? join.keys[1].data() : "0");
    }();
    if (index->IsZombie()) return (joinedChain->GetEntries() == 0) ? fmt::format("it has no rows in data source {}", join.dataSource) : "cannot build an index of its keys";
    const Long64_t* major = index->GetIndexValues();
    const Long64_t* minor = index->GetIndexValuesMinor();
    // ROOT looks up the keys of the tree as double, which holds integers exactly only below 2^53
    constexpr Long64_t maxKey = Long64_t{1} << 53;
    auto isTooLarge = [](Long64_t value) { return value >= maxKey || value <= -maxKey; };
    for (Long64_t i = 0; i < index->GetN(); ++i) {
      for (size_t k = 0; k < join.keys.size(); ++k) {
        const Long64_t value = (k == 0) ? major[i] : minor[i];
        if (isTooLarge(value)) return fmt::format("{} = {} cannot be matched exactly, keys must be below 2^53", join.keys[k], value);
      }
      // each key may appear only once, otherwise it is undefined which of the rows is matched
      if (i > 0 && major[i] == major[i - 1] && minor[i] == minor[i - 1]) {
        return (join.keys.size() > 1) ? fmt::format("{} = {} and {} = {} appears in more than one row", join.keys[0], major[i], join.keys[1], minor[i]) : fmt::format("{} = {} appears in more than one row", join.keys[0], major[i]);
      }
    }
    if (join.keepUnmatched) {
      // a row has its match if its keys are in the index of the joined tree (owned by the joined chain, which the reading keeps alive)
      const TTreeIndex* keyIndex = index.get();
      const vector<string> keys = join.keys;
      const string alias = join.GetAlias();
      auto defineMatched = [=](ROOT::RDF::RNode node) {
        node = join_match_t::DefineAsLong64(node, "SRP_KEY0_" + alias, keys[0]);
        if (keys.size() > 1) {
          node = join_match_t::DefineAsLong64(node, "SRP_KEY1_" + alias, keys[1]);
          auto has = [keyIndex](Long64_t major, Long64_t minor) { return keyIndex->GetEntryNumberWithIndex(major, minor) >= 0; };
          return node.Define(matchedColumn, has, {"SRP_KEY0_" + alias, "SRP_KEY1_" + alias});
        }
        return node.Define(matchedColumn, [keyIndex](Long64_t major) { return keyIndex->GetEntryNumberWithIndex(major, 0) >= 0; }, {"SRP_KEY0_" + alias});
      };
      joinMatches.push_back(std::make_shared<join_match_t>(join_match_t{alias, defineMatched}));
    }
    if (join.keepUnmatched) {
      joinedChain->SetTreeIndex(new KeepingIndex(index.release()));  // owned by the chain
    } else {
      joinedChain->SetTreeIndex(index.release());  // owned by the chain
    }
    return nullopt;
  }
};

//**************************************************************************************************
/**
 * Join a tree to a chain: its rows are matched with the rows of the chain either by their number, by the values of key columns
 * or by the row number an index column of the chain holds (counted within the joined tree beside each part of the chain).
 * Returns why this is not possible (if so).
 */
//**************************************************************************************************
optional<string> PlotManager::Impl::AttachJoin(TChain& chain, const string& treeName, const vector<tree_input_t>& treeInputs,
                                               const Plot::Pad::Data::data_info_t::join_t& join, vector<shared_ptr<TChain>>& joinedChains,
                                               vector<shared_ptr<join_match_t>>& joinMatches, vector<string>& joinedFiles)
{
  if (const string treeAlias = split_path(treeName).second; join.GetAlias() == treeAlias) {
    return fmt::format("the columns of both would be called {}.column, please specify an alias", treeAlias);
  }
  join_attach_t attach{*this, chain, treeName, treeInputs, join, joinedChains, joinMatches, joinedFiles};
  return attach.Attach();
}

//**************************************************************************************************
/**
 * Helpers of ProcessDataRequests.
 */
//**************************************************************************************************
namespace
{
// the reason for a failed data query: the first compiler error or error of ROOT's tree reader (if any) in what ROOT wrote
string first_error(const string& rootOutput, bool withReader)
{
  std::istringstream lines(rootOutput);
  for (string line; std::getline(lines, line);) {
    const auto compilerError = line.find("error: ");
    const auto readerError = (withReader && str_starts_with(line, "Error in <TTreeReader")) ? line.find(">: ") : string::npos;
    if (compilerError != string::npos || readerError != string::npos) {
      string reason = line.substr((compilerError != string::npos) ? compilerError + 7 : readerError + 3);
      if (str_ends_with(reason, ".")) reason.pop_back();
      return reason;
    }
  }
  return "";
}
// ... or else the exception message
string error_reason(const std::exception& exception, const string& rootOutput)
{
  string reason = first_error(rootOutput, true);
  if (!reason.empty()) return reason;
  reason = exception.what();
  reason.erase(0, reason.find_first_not_of(" \n"));
  reason = reason.substr(0, reason.find('\n'));
  if (str_ends_with(reason, ".")) reason.pop_back();
  return reason;
}

// the columns of C strings of a tree and its friends (by their RDataFrame names)
vector<string> c_string_columns(TTree* tree)
{
  vector<string> cStringColumns;
  if (!tree) return cStringColumns;
  tree->LoadTree(0);  // a chain has no leaves before its first tree is loaded
  auto collect = [&cStringColumns](TTree* leavesTree, const string& prefix) {
    if (!leavesTree || !leavesTree->GetListOfLeaves()) return;
    for (auto* obj : *leavesTree->GetListOfLeaves()) {
      auto* leaf = static_cast<TLeaf*>(obj);
      if (leaf->IsA() != TLeafC::Class()) continue;
      auto* branch = leaf->GetBranch();
      cStringColumns.push_back(prefix + ((branch->GetNleaves() == 1) ? branch->GetFullName() : leaf->GetFullName()).Data());
    }
  };
  collect(tree->GetTree(), "");
  if (auto* friends = tree->GetListOfFriends()) {
    for (auto* obj : *friends) {
      auto* friendElement = static_cast<TFriendElement*>(obj);
      collect(friendElement->GetTree(), string(friendElement->GetName()) + ".");
    }
  }
  return cStringColumns;
}

// the aliases stored with a tree (a chain's own and those stored with its trees): name, expression
vector<std::pair<string, string>> tree_aliases(TTree* tree)
{
  vector<std::pair<string, string>> aliases;
  if (!tree) return aliases;
  for (TTree* aliasTree : {tree, tree->GetTree()}) {  // a chain's own aliases and those stored with its trees
    if (!aliasTree || !aliasTree->GetListOfAliases()) continue;
    for (auto* alias : *aliasTree->GetListOfAliases()) {
      const string aliasName = alias->GetName();
      const bool isNew = std::none_of(aliases.begin(), aliases.end(), [&](const auto& known) { return known.first == aliasName; });
      if (isNew) aliases.emplace_back(aliasName, alias->GetTitle());
    }
  }
  return aliases;
}

// captures what ROOT writes to std::cerr
class OutputCapture : public std::streambuf
{
 public:
  string Text()
  {
    std::lock_guard<std::mutex> lock(mMutex);
    return mText;
  }

 protected:
  int_type overflow(int_type ch) override
  {
    if (!traits_type::eq_int_type(ch, traits_type::eof())) {
      std::lock_guard<std::mutex> lock(mMutex);
      mText += traits_type::to_char_type(ch);
    }
    return traits_type::not_eof(ch);
  }
  std::streamsize xsputn(const char_type* text, std::streamsize count) override
  {
    std::lock_guard<std::mutex> lock(mMutex);
    mText.append(text, static_cast<size_t>(count));
    return count;
  }

 private:
  std::mutex mMutex;
  string mText;
};
// defines the aliases the expressions of a request name (the aliases they name first); false if RDataFrame cannot read one of them (reported)
bool define_aliases(ROOT::RDF::RNode& node, const vector<string>& expressions, const vector<std::pair<string, string>>& aliases, const string& what)
{
  if (aliases.empty()) return true;
  set<string> defined;
  std::function<bool(const string&)> defineNamed = [&](const string& expression) {
    for (size_t pos = 0; pos < expression.size();) {
      if (!std::isalpha(static_cast<unsigned char>(expression[pos])) && expression[pos] != '_') {
        ++pos;
        continue;
      }
      size_t end = pos;
      while (end < expression.size() && (std::isalnum(static_cast<unsigned char>(expression[end])) || expression[end] == '_'))
        ++end;
      const string word = expression.substr(pos, end - pos);
      pos = end;
      auto alias = std::find_if(aliases.begin(), aliases.end(), [&](const auto& known) { return known.first == word; });
      if (alias == aliases.end() || defined.count(word) || node.HasColumn(word)) continue;
      defined.insert(word);
      if (!defineNamed(alias->second)) return false;
      try {
        node = node.Define(alias->first, alias->second);
      } catch (const std::runtime_error&) {
        logger::error("Cannot use alias {} of {}: RDataFrame cannot read its expression {}.", alias->first, what, alias->second);
        return false;
      }
    }
    return true;
  };
  return std::all_of(expressions.begin(), expressions.end(), defineNamed);
}
// rows without a matching row in a joined tree are skipped (its columns have no values for them): a column of each tree joined by key or
// by an index column whose value is missing for those rows (a template: the joins are types of the plots, the matches of the manager)
template <typename Join, typename Match>
vector<string> match_columns(ROOT::RDataFrame& df, const vector<Join>& joins, const vector<shared_ptr<Match>>& joinMatches)
{
  vector<string> matchColumns;
  for (const auto& match : joinMatches) {
    if (!match->requiredMatch.empty()) matchColumns.push_back(match->requiredMatch);
  }
  for (const auto& join : joins) {
    if (join.keepUnmatched) continue;
    if (!join.keys.empty()) matchColumns.push_back(join.GetAlias() + "." + join.keys[0]);
    // joined by an index column: a column of the joined tree has no value without a match (a single value: RDataFrame takes an array
    // with a size column for missing in every row, ROOT bug 85)
    if (!join.indexColumn.empty()) {
      const string prefix = join.GetAlias() + ".";
      string first;
      for (const auto& column : df.GetColumnNames()) {
        if (!str_starts_with(column, prefix)) continue;
        if (first.empty()) first = column;
        if (!str_contains(df.GetColumnType(column), "RVec") && !str_contains(df.GetColumnType(column), "vector")) {
          first = column;
          break;
        }
      }
      if (!first.empty()) matchColumns.push_back(first);
    }
  }
  return matchColumns;
}
// joins keeping rows without a match: their columns have a value in those rows (as alias.column, and by the bare name unless the tree has
// a column of that name), alias.matched tells whether a row has one (RDataFrame allows no '.' in a defined name: the renames returned)
template <typename Join, typename Match>
vector<std::pair<string, string>> joined_values(ROOT::RDF::RNode& base, ROOT::RDataFrame& df, const vector<Join>& joins, const vector<shared_ptr<Match>>& joinMatches,
                                                TTree* tree, const string& what)
{
  vector<std::pair<string, string>> renames;
  base = base.DefinePerSample("SRP_SAMPLE", [](unsigned int, const ROOT::RDF::RSampleInfo& sample) { return sample.AsString(); });
  for (const auto& match : joinMatches) {
    if (match->defineMatched) base = match->defineMatched(base);
  }
  // a bare name stands for a joined column if the tree itself has none of that name: RDataFrame takes it from the first joined tree
  // that has it
  map<string, string> firstJoinedWith;  // bare name -> alias
  for (const auto& join : joins) {
    const string prefix = join.GetAlias() + ".";
    for (const auto& column : df.GetColumnNames()) {
      if (str_starts_with(column, prefix)) firstJoinedWith.emplace(column.substr(prefix.size()), join.GetAlias());
    }
  }
  for (const auto& join : joins) {
    if (!join.keepUnmatched) continue;
    const string prefix = join.GetAlias() + ".";
    const string matchedColumn = "SRP_MATCHED_" + join.GetAlias();
    for (const auto& column : df.GetColumnNames()) {
      if (!str_starts_with(column, prefix)) continue;
      if (!Match::MaskUnmatched(base, column, matchedColumn)) {
        logger::warning("Column {} of type {} for {} has no value for rows without a match: they read the value of another row (filter on {}matched).", column,
                        df.GetColumnType(column), what, prefix);
        continue;
      }
      const string bare = column.substr(prefix.size());
      const bool isOwn = tree && tree->GetListOfBranches() && tree->GetListOfBranches()->FindObject(bare.data());
      if (!isOwn && bare.find('.') == string::npos && firstJoinedWith[bare] == join.GetAlias() && df.HasColumn(bare)) Match::MaskUnmatched(base, bare, matchedColumn);
    }
    renames.emplace_back(prefix + "matched", matchedColumn);
  }
  for (const auto& match : joinMatches) {
    for (const auto& [column, defined] : match->renames) {
      if (!df.HasColumn(column)) renames.emplace_back(column, defined);
    }
  }
  return renames;
}
}  // namespace

//**************************************************************************************************
/**
 * Process all requests (projections, profiles, scatter plots) of one tree or table.
 * The requests are booked together, so the data is read in one go (plus one pass for requests that auto-detect their axis ranges).
 * Requests that must be processed sequentially (scatter plots, entry ranges) share a separate single-threaded pass.
 */
//**************************************************************************************************
void PlotManager::Impl::ProcessDataRequests(const string& type, const string& dataSource, const string& name, const string& objNameSuffix,
                                            const std::function<std::unique_ptr<ROOT::RDataFrame>()>& makeDataFrame, TTree* tree, const string& inputsDescription,
                                            const optional<vector<Plot::Pad::Data::data_info_t::join_t>>& joins, const vector<shared_ptr<join_match_t>>& joinMatches)
{
  using data_info_t = Plot::Pad::Data::data_info_t;
  auto start = std::chrono::steady_clock::now();

  const auto getCompilerError = [](const string& rootOutput) { return first_error(rootOutput, false); };

  vector<const data_info_t*> parallelInfos;
  vector<const data_info_t*> sequentialInfos;
  const auto& buffer = mDataBuffer[dataSource];
  for (auto& dataInfo : mDataInfoBuffer[dataSource][name]) {
    // results of an earlier GeneratePlots() call are kept until ClearDataBuffer(), like all other data
    if (auto result = buffer.find(name + dataInfo.GetNameSuffix()); result != buffer.end() && result->second) {
      continue;
    }
    // requests with other joins are processed on another data frame
    if (joins && dataInfo.joins.value_or(vector<Plot::Pad::Data::data_info_t::join_t>{}) != *joins) continue;
    if (dataInfo.dataDims.empty()) {
      logger::error("Cannot plot {} {} directly, specify what to extract from it (Project, Profile, Scatter or Efficiency).", type, DataLocation(dataSource, name));
      continue;
    }
    if (dataInfo.joins && !joins) {
      logger::error("Cannot join trees to {} {} ({}): only trees stored in files can be joined.", type, DataLocation(dataSource, name), dataInfo.GetDescription());
      continue;
    }
    (dataInfo.singleProc() ? sequentialInfos : parallelInfos).push_back(&dataInfo);
  }
  if (parallelInfos.empty() && sequentialInfos.empty()) return;

  // C strings (leaves of type C, e.g. Branch("name", buffer, "name/C") or uproot's mktree) are read by RDataFrame as RVec<Char_t>
  // padded with null characters, which cannot be compared with a string: they are given to the requests as string
  // (a redefined column is only evaluated where a request reads it)
  const vector<string> cStringColumns = c_string_columns(tree);

  // aliases stored with a tree (TTree::SetAlias) are no columns for RDataFrame: those a request names, directly or through other aliases,
  // are defined for it (the aliases they name first); a column of the same name is kept
  const auto aliases = tree_aliases(tree);  // name, expression
  // defines the aliases the expressions of a request name; false if RDataFrame cannot read one of them (reported)
  auto defineAliases = [&](ROOT::RDF::RNode& node, const data_info_t& info) {
    if (aliases.empty()) return true;
    vector<string> expressions{info.weight.value_or("")};
    for (const auto& dim : info.dataDims)
      expressions.push_back(dim.var);
    for (const auto& list : {info.filters, info.definitions.values}) {
      if (list) expressions.insert(expressions.end(), list->begin(), list->end());
    }
    return define_aliases(node, expressions, aliases, fmt::format("{} {}", type, DataLocation(dataSource, name)));
  };

  // errors that only show up while reading may come from inputs of a chained tree with a different structure
  const string chainHint = (inputsDescription.empty()) ? "" : fmt::format(" (the tree is chained from {}: do all inputs of the data source have the same columns?)", inputsDescription);
  optional<ULong64_t> nEntries;
  optional<ULong64_t> nUnmatched;  // rows skipped since a joined tree has no matching row
  uint32_t nPasses{};
  uint32_t nRequests{};
  vector<std::pair<const data_info_t*, std::pair<optional<ULong64_t>, ULong64_t>>> entryCounts;  // (entries before filter, after filter)

  // process a group of requests on a common data frame
  std::function<void(const vector<const data_info_t*>&, bool)> processGroup;
  processGroup = [&](const vector<const data_info_t*>& infos, bool sequential) {
    OutputCapture rootOutput;
    // errors of ROOT's tree reader (a column of another type in one of the chained inputs) go there too: they are the reason given below
    // (a group processed while another one is takes them)
    auto readerGuard = filter_root_messages([&rootOutput](Int_t level, Bool_t, const char* location, const char* msg) {
      if (level < kError || !location || !str_starts_with(location, "TTreeReader")) return false;
      std::ostream(&rootOutput) << "Error in <" << location << ">: " << msg << '\n';
      return true;
    });
    vector<DataFrameRequest<data_info_t>> requests;  // successfully booked requests
    vector<const data_info_t*> rejected;             // requests already reported as invalid while preparing them
    try {
      auto* cerrBuffer = std::cerr.rdbuf(&rootOutput);  // capture ROOT output, only shown if something goes wrong
      auto cerrGuard = make_scope_guard([cerrBuffer]() { std::cerr.rdbuf(cerrBuffer); });
      auto mtGuard = disable_implicit_mt(sequential);
      auto df = makeDataFrame();
      auto nEntriesTotal = df->Count();
      auto passGuard = make_scope_guard([&]() { nPasses += df->GetNRuns(); });

      const vector<string> matchColumns = (joins) ? match_columns(*df, *joins, joinMatches) : vector<string>{};
      ROOT::RDF::RNode base = *df;
      // joins keeping rows without a match: their columns have a value in those rows (see joined_values)
      vector<std::pair<string, string>> renames;
      if (joins && !joinMatches.empty()) renames = joined_values(base, *df, *joins, joinMatches, tree, DataLocation(dataSource, name));
      // with joins the columns of the tree itself can be named <tree>.column too, as those of a joined tree (e.g. to tell one apart from a
      // joined column of the same name)
      if (joins && !joins->empty() && tree && tree->GetListOfBranches()) {
        const string prefix = split_path(name).second + ".";
        for (const auto* branch : *tree->GetListOfBranches()) {
          const string column = branch->GetName();
          if (column.find('.') == string::npos) renames.emplace_back(prefix + column, column);
        }
      }
      for (const auto& column : cStringColumns) {
        if (!df->HasColumn(column) || df->GetColumnType(column) != "ROOT::VecOps::RVec<Char_t>") continue;
        base = base.Redefine(column, [](const ROOT::RVec<Char_t>& chars) { return string(chars.data(), strnlen(chars.data(), chars.size())); }, {column});
      }
      ROOT::RDF::RNode matched = base;
      optional<ROOT::RDF::RResultPtr<ULong64_t>> nMatched;
      if (!matchColumns.empty()) {
        for (const auto& column : matchColumns) {
          matched = DataFrameRequest<data_info_t>::FilterMatched(matched, column);
        }
        nMatched = matched.Count();
      }

      for (auto info : infos) {
        DataFrameRequest<data_info_t> request(info, fmt::format("{} {}", type, DataLocation(dataSource, name)), name + info->GetNameSuffix() + objNameSuffix);
        request.SetRenames(renames);
        auto outputStart = rootOutput.Text().size();  // only consider ROOT output caused by this request
        try {
          // the requests share the filter on the matching rows (evaluated once per row), except those with an entry range:
          // their range refers to all rows of the tree, so they apply the filter after it
          const bool hasEntryRange = info->entries.max.has_value();
          ROOT::RDF::RNode node = (hasEntryRange) ? base : matched;
          // only a compiler error is a reason: RDataFrame's own message just points to it
          auto reasonOf = [&](const std::exception&) { return getCompilerError(rootOutput.Text().substr(outputStart)); };
          if (defineAliases(node, *info) && request.Prepare(node, (hasEntryRange) ? matchColumns : vector<string>{}, reasonOf)) {
            requests.push_back(std::move(request));
          } else {
            rejected.push_back(info);
          }
        } catch (const std::exception& e) {
          if (type == "table" && dynamic_cast<const std::invalid_argument*>(&e)) throw;  // the csv reader or an expression: handled below
          rejected.push_back(info);
          logger::error("Invalid query for {} {} ({}): {}.", type, DataLocation(dataSource, name), info->GetDescription(), error_reason(e, rootOutput.Text().substr(outputStart)));
        }
      }
      // a pass to determine the axis ranges is only required if some request wants them to be auto-detected
      for (auto& request : requests) {
        if (request.NeedsAutoRange()) {
          *nEntriesTotal;  // starts the event loop for everything booked so far
          break;
        }
      }
      vector<ROOT::RDF::RResultHandle> handles;
      for (auto& request : requests) {
        if (request.Book()) {
          for (auto& handle : request.GetHandles())
            handles.push_back(handle);
        }
      }
      if (handles.empty()) return;
      handles.emplace_back(nEntriesTotal);
      vector<ROOT::RDF::RResultHandle> pendingHandles;
      for (auto& handle : handles) {
        if (!handle.IsReady()) pendingHandles.push_back(handle);
      }
      if (!pendingHandles.empty()) ROOT::RDF::RunGraphs(pendingHandles);

      nEntries = *nEntriesTotal;
      if (nMatched && !nUnmatched) nUnmatched = *nEntriesTotal - **nMatched;
      for (auto& request : requests) {
        if (!request.IsBooked()) continue;
        TObject* result = request.GetResult();
        if (!result) continue;  // reported by the request
        mDataBuffer[dataSource][name + request.GetInfo()->GetNameSuffix()].reset(result);
        entryCounts.push_back({request.GetInfo(), {request.GetEntriesPreFilter(), request.GetEntriesPostFilter()}});
        ++nRequests;
      }
    } catch (const std::exception& e) {
      if (type == "table" && dynamic_cast<const std::invalid_argument*>(&e)) {
        // thrown by the csv reader if a value does not match the column type deduced from the first lines, but just as well by an
        // expression of a request (e.g. std::stod): only one by one the requests that are fine are kept
        if (infos.size() > 1) {
          for (auto info : infos) {
            if (std::find(rejected.begin(), rejected.end(), info) == rejected.end()) processGroup({info}, sequential);
          }
        } else {
          logger::error("Cannot read {} {} ({}): it contains a value that does not match the type of its column, or an expression failed ({}).", type, DataLocation(dataSource, name), infos[0]->GetDescription(), util::without_final_period(e.what()));
        }
      } else if (requests.size() > 1) {
        // an invalid expression only shows up when the event loop starts and then spoils all requests of this data frame: process them one by one
        for (auto& request : requests) {
          processGroup({request.GetInfo()}, sequential);
        }
      } else if (requests.size() == 1) {
        logger::error("Invalid query for {} {} ({}): {}{}.", type, DataLocation(dataSource, name), requests[0].GetInfo()->GetDescription(), error_reason(e, rootOutput.Text()), chainHint);
      } else {
        logger::error("Cannot read {} {}: {}{}.", type, DataLocation(dataSource, name), error_reason(e, rootOutput.Text()), chainHint);
      }
    }
  };
  // files on the grid (alien://) are read in one thread: ROOT's JAliEn plugin crashes when several threads open them at once
  bool onGrid = false;
  if (auto* chain = dynamic_cast<TChain*>(tree)) {
    for (auto* element : *chain->GetListOfFiles()) {
      onGrid = onGrid || str_starts_with(element->GetTitle(), "alien:");  // the title of a chain element is its file
    }
  }
  if (!parallelInfos.empty()) processGroup(parallelInfos, onGrid);
  if (!sequentialInfos.empty()) processGroup(sequentialInfos, true);
  if (!nRequests) return;

  double_t seconds = std::chrono::duration<double_t>(std::chrono::steady_clock::now() - start).count();
  string joinsDescription;
  if (joins) {
    for (const auto& join : *joins) {
      joinsDescription += ((joinsDescription.empty()) ? ", joined " : ", ") + join.GetDescription();
    }
  }
  if (nUnmatched && *nUnmatched) joinsDescription += fmt::format(", {} without a match skipped", plural(*nUnmatched, "row"));
  string message = fmt::format(" - {} {} entries{}{}, {}, {}, {:.1f} s", DataLocation(dataSource, name), nEntries.value_or(0), (inputsDescription.empty()) ? "" : " from " + inputsDescription, joinsDescription, plural(nRequests, "request"), plural(nPasses, "pass", "es"), seconds);
  logger::info("{}", message);
  for (const auto& [info, counts] : entryCounts) {
    if (!counts.second) logger::warning("No entries selected in {} {} ({}).", type, DataLocation(dataSource, name), info->GetDescription());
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
  bool saved = SaveDataSources();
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

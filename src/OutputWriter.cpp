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

#include "SciRooPlot/Logger.h"
#include "SciRooPlot/PanelLayout.h"

#if __has_include(<ROOT/RVersion.hxx>)  // RVersion.h is deprecated where it exists
#include <ROOT/RVersion.hxx>
#else
#include <RVersion.h>
#endif
#include <RStipples.h>
#include <TAttFill.h>
#include <TBufferJSON.h>
#include <TCanvas.h>
#include <TColor.h>
#include <TExec.h>
#include <TF1.h>
#include <TF3.h>
#include <TFile.h>
#include <TGaxis.h>
#include <TGraph.h>
#include <TGraph2D.h>
#include <TGraphPolargram.h>
#include <TH1.h>
#include <TH2.h>
#include <TImage.h>
#include <TImageDump.h>
#include <TLegend.h>
#include <TLegendEntry.h>
#include <TNamed.h>
#include <TPDF.h>
#include <TPave.h>
#include <TPaveText.h>
#include <TPostScript.h>
#include <TROOT.h>
#include <TSVG.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TText.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <csignal>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <unistd.h>
#include <utility>
#include <vector>

#include "Config.h"
#include "DataReader.h"
#include "DataTransforms.h"
#include "OutputWriter.h"
#include "PlotManagerImpl.h"
#include "PlotPainter.h"
#include "Validation.h"
#include "util/Paths.h"
#include "util/ScopeGuard.h"
#include "util/Strings.h"

using std::map;
using std::optional;
using std::set;
using std::shared_ptr;
using std::string;
using std::vector;

namespace SciRooPlot
{
using util::expand_path;
using util::filter_root_messages;
using util::is_blank;
using util::join_strings;
using util::make_scope_guard;
using util::plural;
using util::split_string;
using util::str_contains;
using util::str_starts_with;

namespace
{
// a joined file is written page by page during the whole run: when the run is ended by a signal meanwhile (Ctrl-C), the part written is
// removed (only calls allowed in a signal handler; signals somebody handles already, as python does with Ctrl-C, are left to them)
constexpr std::array<int, 3> kEndingSignals{SIGINT, SIGTERM, SIGHUP};
std::array<char, 4096> sPartFile{};
void remove_part_and_end(int signal)
{
  if (sPartFile[0]) unlink(sPartFile.data());
  std::signal(signal, SIG_DFL);
  std::raise(signal);
}
void remove_at_signal(const string& partFile)
{
  if (partFile.size() >= sPartFile.size()) return;
  partFile.copy(sPartFile.data(), partFile.size());
  sPartFile[partFile.size()] = 0;
  for (const int signal : kEndingSignals) {
    struct sigaction current{};
    if (sigaction(signal, nullptr, &current) == 0 && current.sa_handler == SIG_DFL) std::signal(signal, remove_part_and_end);
  }
}
// ROOT writes the path of the file into a pdf as its title: that of the finished one, with spaces up to the same length, as a pdf holds
// the positions of its parts; the name alone where a parenthesis or backslash in the path would end or change the title
void name_final_file(const string& writtenFile, const string& file)
{
  std::fstream stream(writtenFile, std::ios::in | std::ios::out | std::ios::binary);
  string head(1024 + writtenFile.size(), '\0');
  stream.read(head.data(), static_cast<std::streamsize>(head.size()));
  stream.clear();
  const string title = "(" + writtenFile + ")";
  const size_t position = head.find(title);
  if (position == string::npos) return;
  string finalTitle = "(" + ((file.find_first_of("()\\") == string::npos) ? file : std::filesystem::path(file).filename().string()) + ")";
  if (finalTitle == title) return;
  finalTitle.resize(title.size(), ' ');
  stream.seekp(static_cast<std::streamoff>(position));
  stream << finalTitle;
}
void keep_at_signal()
{
  sPartFile[0] = 0;
  for (const int signal : kEndingSignals) {
    struct sigaction current{};
    if (sigaction(signal, nullptr, &current) == 0 && current.sa_handler == remove_part_and_end) std::signal(signal, SIG_DFL);
  }
}
}  // end anonymous namespace

//**************************************************************************************************
/**
 * Whether a file can be written at the path: there is a file there that may be written over, or none in a folder that may be written to
 * (ROOT crashes painting a pdf it could not open).
 */
//**************************************************************************************************
bool PlotManager::OutputWriter::CanWrite(const string& path)
{
  std::error_code error;
  if (std::filesystem::exists(path, error)) return std::filesystem::is_regular_file(path, error) && !gSystem->AccessPathName(path.data(), kWritePermission);
  return !gSystem->AccessPathName(std::filesystem::path(path).parent_path().string().data(), kWritePermission);
}

//**************************************************************************************************
/**
 * Whether ROOT can write a file of its own at the path (reported otherwise): it takes a path for a URL, drops what comes after a # or ? and would delete
 * the file at what is left.
 */
//**************************************************************************************************
bool PlotManager::OutputWriter::IsRootPath(const string& path) const
{
  if (path.find_first_of("#?") == string::npos) return true;
  logger::error("Nothing is written to {}: ROOT cannot write its files to a path with # or ?. Set another output folder with {}.", path, HowToSetOutputDirectory());
  return false;
}

//**************************************************************************************************
/**
 * Whether no input of the data sources is written over with the file (reported otherwise): with the output folder set to that of the
 * data, a group or plot named like an input file would replace it.
 */
//**************************************************************************************************
bool PlotManager::OutputWriter::IsFreeOfInputs(const string& path) const
{
  const string dataSource = mManager.mReader.SourceWithInput(path);
  if (dataSource.empty()) return true;
  logger::error("Nothing is written to {}: it is an input of data source {}. Set another output folder with {}.", path, dataSource, HowToSetOutputDirectory());
  return false;
}

//**************************************************************************************************
/**
 * The file the plots joined into one file are written to until it is complete, so that the file of an earlier run stays if this one is
 * interrupted or fails. The file itself where none can be made beside it (a folder that may not be written to, too long a name).
 */
//**************************************************************************************************
string PlotManager::OutputWriter::StartPartFile(const string& file)
{
  DropPartFile();
  const string partFile = util::temporary_file(file) + std::filesystem::path(file).extension().string();
  const bool isPossible = std::ofstream(partFile).good();
  std::error_code error;
  std::filesystem::remove((isPossible) ? partFile : file, error);  // (frames are appended to a gif)
  if (!isPossible) return file;
  mPartFile = partFile;
  remove_at_signal(partFile);
  return partFile;
}

//**************************************************************************************************
/**
 * Removes what was written of a joined file that is not completed.
 */
//**************************************************************************************************
void PlotManager::OutputWriter::DropPartFile()
{
  if (mPartFile.empty()) return;
  std::error_code error;
  std::filesystem::remove(mPartFile, error);
  mPartFile.clear();
  keep_at_signal();
}

//**************************************************************************************************
/**
 * The gif of mode gif+ and the pdf of mode pdf+ are closed once all plots are painted: the last frame or page written then.
 */
//**************************************************************************************************
bool PlotManager::OutputWriter::CloseJoinedFile()
{
  auto finish = [this](const string& file, size_t nPlots) {
    auto dropGuard = make_scope_guard([this]() { DropPartFile(); });
    const string written = (mPartFile.empty()) ? file : mPartFile;
    std::error_code error;
    if (!std::filesystem::is_regular_file(written, error)) {
      logger::error("Could not write {}.", file);
      return false;
    }
    if (!util::is_complete_file(written)) {
      logger::error("Could not write all of {} (is the disk or quota full?).", file);
      return false;
    }
    if (!mPartFile.empty() && !util::replace_file(mPartFile, file, error)) {
      logger::error("Could not write {}: {}.", file, error.message());
      return false;
    }
    NoteWritten(file);
    logger::info("Saved {} to {}.", plural(nPlots, "plot"), InOutputFolder(file));
    return true;
  };
  if (mGifPendingFrame) {
    SaveBitmap(mGifPendingFrame.get(), mJoinedFile + mGifLastFrameSuffix);
    mGifPendingFrame.reset();
    return finish(mGifName, mGifFrames);
  }
  if (mPdfLastPage) {
    mPdfLastPage->Print((mJoinedFile + "]").data());  // closes the file without another page
    mPdfLastPage.reset();
    if (mPartFile.empty() || mPartFile.size() > mPdfName.size()) name_final_file(mPartFile.empty() ? mPdfName : mPartFile, mPdfName);
    return finish(mPdfName, mPdfPages);
  }
  return true;
}

//**************************************************************************************************
/**
 * A file written in this run, for the run report (once, also when a later mode writes it again).
 */
//**************************************************************************************************
void PlotManager::OutputWriter::NoteWritten(const string& path)
{
  if (std::find(mFilesOfRun.begin(), mFilesOfRun.end(), path) == mFilesOfRun.end()) mFilesOfRun.push_back(path);
}

//**************************************************************************************************
/**
 * Saves stored plots to .root file.
 */
//**************************************************************************************************
bool PlotManager::OutputWriter::SavePlotsToRootFile()
{
  if (!mCanvasRegistry.empty()) {
    if (!CreateOutputDirectory()) return false;
    vector<string> groups;
    for (const auto& [uniqueName, canvas] : mCanvasRegistry) {
      groups.push_back(Impl::NameAndGroup(uniqueName).second);
    }
    string filePath = JoinedFile(groups, ".root");
    // plots of a group named as the file of mode data would replace that file
    // compared as on a case-insensitive file system (macOS): data.root is the file Data.root there
    if (util::str_lower(std::filesystem::path(filePath).lexically_normal().string()) == util::str_lower(std::filesystem::path(OutputFolder() + "/" + mDataRootFile).lexically_normal().string())) {
      filePath.insert(filePath.size() - 5, "_plots");
      logger::warning("The plots are saved to {}: {} is the file of mode data.", InOutputFolder(filePath), mDataRootFile);
    }
    const string fileName = std::filesystem::path(filePath).filename().string();
    if (!IsRootPath(filePath) || !IsFreeOfInputs(filePath)) return false;
    if (!CreateFolder(std::filesystem::path(filePath).parent_path().string())) return false;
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
      if (Impl::canvas_deleter_t::Exists(it->second)) {
        ++it;
        continue;
      }
      const auto [plotName, group] = Impl::NameAndGroup(it->first);
      logger::warning("Plot {} is left out of {}: ROOT deleted its canvas when another one of its name was drawn; plot it again to store it.", Plot::Label(plotName, group), fileName);
      it = mCanvasRegistry.erase(it);
    }
    for (const auto& [uniqueName, canvas] : mCanvasRegistry) {
      const auto [plotName, subfolder] = Impl::NameAndGroup(uniqueName);
      plotPaths.insert(joinPath(subfolder, plotName));
      for (size_t pos = subfolder.find('/');; pos = subfolder.find('/', pos + 1)) {
        directories.insert(subfolder.substr(0, pos));
        if (pos == string::npos) break;
      }
    }
    uint32_t nPlots{0u};
    for (const auto& [uniqueName, canvas] : mCanvasRegistry) {
      const auto [plotName, subfolder] = Impl::NameAndGroup(uniqueName);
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
    NoteWritten(filePath);
    logger::info("Saved {} to {}.", plural(nPlots, "plot"), InOutputFolder(filePath));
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
void PlotManager::OutputWriter::ReserveColorIndices(TCanvas* canvas)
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
 * Saves the buffered data of the selected plots (keys: data source and name with the suffix of its request) to the data .root file.
 */
//**************************************************************************************************
bool PlotManager::OutputWriter::SaveDataToRootFile(const set<std::pair<string, string>>& keys)
{
  // none of the data was read (every plot lacks its data): nothing is written, an earlier file of the name stays (as for the file of mode root+)
  const bool anyData = std::any_of(keys.begin(), keys.end(), [&](const auto& key) { return mManager.mReader.Has(key.first, key.second); });
  if (!anyData) return true;
  if (!CreateOutputDirectory()) return false;
  const string filePath = OutputFolder() + "/" + mDataRootFile;
  if (!IsRootPath(filePath) || !IsFreeOfInputs(filePath)) return false;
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
  for (const auto& [dataSource, buffer] : sorted(mManager.mReader.Buffer())) {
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
  NoteWritten(filePath);
  logger::info("Saved data to {}.", InOutputFolder(filePath));
  return true;
}

//**************************************************************************************************
/**
 * Moves a ROOT file written to a temporary path into place (an earlier file of that name stays if writing failed).
 */
//**************************************************************************************************
bool PlotManager::OutputWriter::ReplaceOutputFile(const string& tmpPath, const string& filePath, bool writeError)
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
 * Creates the output directory if needed, with the folders above it.
 */
//**************************************************************************************************
bool PlotManager::OutputWriter::CreateOutputDirectory() const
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
    logger::error("No output directory was specified: set one with {}.", HowToSetOutputDirectory());
    return false;
  }
  std::filesystem::path outputDir = std::filesystem::path(OutputFolder()).lexically_normal();
  if (!outputDir.has_filename()) outputDir = outputDir.parent_path();  // strip trailing slash
  return CreateFolder(outputDir.string());
}

//**************************************************************************************************
/**
 * Creates the folder of an output file and those above it (reported if it cannot be).
 */
//**************************************************************************************************
bool PlotManager::OutputWriter::CreateFolder(const string& folderName)
{
  std::error_code ec;
  std::filesystem::create_directories(folderName, ec);
  if (ec) {
    logger::error("Could not create output directory {}: {}.", folderName, ec.message());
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
const string& PlotManager::OutputWriter::OutputFolder() const
{
  if (!mPictureFolder.empty()) return mPictureFolder;
  const auto& processFolder = Config::Get().OutputDirOverride();
  return (processFolder) ? *processFolder : mOutputDirectory;
}

//**************************************************************************************************
/**
 * How to set the output directory, for the errors when none is set: in a project (the plot command) with srp, in a program with
 * SetOutputDirectory.
 */
//**************************************************************************************************
string PlotManager::OutputWriter::HowToSetOutputDirectory() const
{
  return (mManager.mProjectName.empty()) ? "SetOutputDirectory" : fmt::format("srp set {} outdir <folder> (or SetOutputDirectory in the program)", mManager.mProjectName);
}

//**************************************************************************************************
/**
 * Sets path for output files. Plots will be stored in hierarchical structure according to defined groups.
 */
//**************************************************************************************************
void PlotManager::OutputWriter::SetOutputDirectory(const string& path)
{
  const auto expandedPath = expand_path(path);
  if (!expandedPath) return;
  // a relative path is taken relative to the current directory, so that it can be stored with the project
  mOutputDirectory = (expandedPath->empty()) ? "" : std::filesystem::absolute(*expandedPath).lexically_normal().string();
}

//**************************************************************************************************
/**
 * Sets the name of the ROOT file that mode data writes to the output directory (default: Data.root).
 */
//**************************************************************************************************
void PlotManager::OutputWriter::SetDataRootFile(const string& fileName)
{
  if (is_blank(fileName) || fileName.find('/') != string::npos) {
    logger::warning("The file name '{}' of the data is ignored: it must be a name within the output directory.", fileName);
    return;
  }
  mDataRootFile = fileName;
}

//**************************************************************************************************
/**
 * A written file or folder as the messages name it: by its path within the output directory (users know where that is).
 */
//**************************************************************************************************
string PlotManager::OutputWriter::InOutputFolder(const string& path) const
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
string PlotManager::OutputWriter::JoinedFile(const vector<string>& groups, const string& ending, string* commonGroup) const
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
  const string base = common->empty() ? (mManager.mProjectName.empty() ? string("plots") : mManager.mProjectName) : common->back();
  const string file = folder + "/" + base + ending;
  // another output at that path (compared as on a case-insensitive file system): the file of a plot named like the common group in its
  // parent group (plot sub of group g: g/sub.pdf) in the mode writing a file per plot
  // the plots of the project (plot loads only those selected: the others from the list of the tab completion) and those defined here
  set<std::pair<string, string>> plots;
  for (const auto& plot : mManager.mPlots)
    plots.emplace(plot.GetName(), plot.GetGroup());
  if (!mManager.mProjectName.empty()) {
    std::ifstream tabComp(Config::Get().ProjectPath(mManager.mProjectName) / "tabcomp.csv");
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
void PlotManager::OutputWriter::SetUpJoinedFile(const plot_mode_t& mode, const vector<Plot*>& selectedPlots)
{
  DropPartFile();
  mGifName.clear();
  mGifPendingFrame.reset();
  mGifSize.reset();
  mGifSizeReported = false;
  mGifFrames = 0;
  mPdfName.clear();
  mPdfGroup.clear();
  mPdfPages = 0;
  mPdfLastPage.reset();
  const bool isPdf = (mode == plot_mode_t::pdf_joined);
  const bool isGif = (mode == plot_mode_t::gif_joined);
  if (!isGif && !isPdf) return;
  // plots that cannot be made are left out of the name here already (missing data, a missing base plot)
  auto hasBasePlot = [this](const Plot& plot) {
    return !plot.GetBasePlotName() || mManager.FindBasePlot(*plot.GetBasePlotName());
  };
  vector<string> groups;
  for (auto plot : selectedPlots) {
    if (!mManager.GetMissingData(*plot).empty() || plot->GetGroup().empty() || !hasBasePlot(*plot)) continue;
    groups.push_back(plot->GetGroup());
  }
  if (groups.empty()) return;
  if (isPdf) {
    mPdfName = JoinedFile(groups, ".pdf", &mPdfGroup);
    return;
  }
  // ROOT's syntax: +<centiseconds a frame is shown>; the last frame +NN plays the animation once, ++NN++ loops endlessly, +NN++RR repeats
  // it RR times (mode gif+[<centiseconds>[++[<repeats>]]], checked by is_valid_plot_mode)
  const string& delay = mode.gifDelay;
  mGifFrameSuffix = "+" + delay;
  mGifLastFrameSuffix = (!mode.gifLoops) ? mGifFrameSuffix : (mode.gifRepeats.empty() ? "++" + delay + "++" : "+" + delay + "++" + mode.gifRepeats);
  mGifName = JoinedFile(groups, ".gif");
}

//**************************************************************************************************
/**
 * Modes root+ and data: the plots or their data in one ROOT file.
 */
//**************************************************************************************************
bool PlotManager::OutputWriter::SaveOutputFile(const plot_mode_t& mode, const vector<Plot*>& selectedPlots)
{
  bool saved = true;
  if (mode == plot_mode_t::root_joined) {
    saved = SavePlotsToRootFile();
  } else if (mode == plot_mode_t::data) {
    set<std::pair<string, string>> keys;
    for (auto plot : selectedPlots) {
      for (const auto& [dataSource, name, dataInfo] : mManager.GetNeededData(*plot))
        keys.emplace(dataSource, name + dataInfo.GetNameSuffix());
    }
    saved = SaveDataToRootFile(keys);
  }
  return saved;
}

//**************************************************************************************************
/**
 * Adds the plot as a frame to the gif of mode gif+.
 */
//**************************************************************************************************
bool PlotManager::OutputWriter::AddGifFrame(Plot& fullPlot, const shared_ptr<TCanvas>& canvas)
{
  // ROOT appends every frame at its own size, but the gif has the size of the first: viewers cut larger frames
  const std::pair<uint32_t, uint32_t> size{canvas->GetWw(), canvas->GetWh()};
  if (!mGifSize) {
    const string folderName = std::filesystem::path(mGifName).parent_path().string();
    if (!CreateFolder(folderName)) return false;
    mJoinedFile = StartPartFile(mGifName);
    mGifSize = size;
  } else if (size != *mGifSize && !mGifSizeReported) {
    logger::warning("The frames of {} differ in size: plot {} is {}x{}, the first frame {}x{}. Viewers show every frame in the size of the first.", InOutputFolder(mGifName), Plot::Label(fullPlot), size.first, size.second, mGifSize->first, mGifSize->second);
    mGifSizeReported = true;
  }
  // the frame before is written now that this one is painted; this one waits for the next (or closes the gif at the end)
  if (mGifPendingFrame) SaveBitmap(mGifPendingFrame.get(), mJoinedFile + mGifFrameSuffix);
  mGifPendingFrame = canvas;
  ++mGifFrames;
  mManager.LogCreated(fullPlot);
  return true;
}

//**************************************************************************************************
/**
 * ROOT's writer of pdf files, giving every page the size, orientation and line widths its plot has in a file of its own: ROOT makes all pages
 * as wide as the first, turns them if that one is wide, which cuts tall plots off, and scales their lines as those of the first.
 */
//**************************************************************************************************
class PlotManager::OutputWriter::PagesWriter : public TPDF
{
 public:
  void NewPage() override
  {
    if (gPad) {
      float_t width{}, height{};
      gStyle->GetPaperSize(width, height);
      const float_t ratio = static_cast<float_t>(gPad->GetWh()) / static_cast<float_t>(gPad->GetWw());
      Range(std::min(width, height / ratio), std::min(height, width * ratio));
      SetLineScale(gStyle->GetLineScalePS() / 4.f);  // (as TPDF::Open takes it)
      fPageOrientation = (ratio < 1.f) ? 2 : 1;      // (landscape, portrait)
    }
    TPDF::NewPage();
  }
};

//**************************************************************************************************
/**
 * Adds the plot as a page to the pdf of mode pdf+.
 */
//**************************************************************************************************
bool PlotManager::OutputWriter::AddPdfPage(Plot& fullPlot, const shared_ptr<TCanvas>& canvas)
{
  if (mPdfName.empty()) return false;
  // the first page opens the file; every plot is a page with a bookmark: its name, with the groups below the one all share
  if (!mPdfPages) {
    const string folderName = std::filesystem::path(mPdfName).parent_path().string();
    if (!CreateFolder(folderName)) return false;
    if (!CanWrite(mPdfName)) {
      logger::error("Could not write {}.", mPdfName);
      mPdfName.clear();  // said once
      return false;
    }
    mJoinedFile = StartPartFile(mPdfName);
    constexpr int32_t kPortrait{111};
    canvas->cd();
    auto* writer = new PagesWriter;  // (deleted by ROOT once the file is closed)
    writer->SetName(mJoinedFile.data());
    writer->Open(mJoinedFile.data(), kPortrait);
    writer->SetBit(TPad::kPrintingPS);
    gROOT->GetListOfSpecials()->Add(writer);  // TPad::Print draws with the writer it finds by the name of the file
    gVirtualPS = nullptr;
  }
  const string& group = fullPlot.GetGroup();
  const string below = (group.size() > mPdfGroup.size()) ? group.substr(mPdfGroup.empty() ? 0 : mPdfGroup.size() + 1) + "/" : "";
  auto linesGuard = KeepCandleLines(canvas.get());
  canvas->Print(mJoinedFile.data(), ("Title:" + below + fullPlot.GetName()).data());
  mPdfLastPage = canvas;
  ++mPdfPages;
  mManager.LogCreated(fullPlot);
  return true;
}

//**************************************************************************************************
/**
 * Makes room for markers that would reach over the lower or left edge of a picture (points at the end of an axis in a pad without margin):
 * ROOT crashes painting filled ones other than circles and squares over the lower edge and ones with a thick outline over the left edge.
 */
//**************************************************************************************************
void PlotManager::OutputWriter::KeepMarkersInPicture(TCanvas* canvas)
{
  for (TPad* pad : PadsOf(canvas)) {
    double_t below{}, left{};  // the room needed there in pixels
    // the distance of the lower and the left end of the frame from those of the picture in pixels
    const double_t frameBelow = canvas->GetWh() * (pad->GetAbsYlowNDC() + pad->GetBottomMargin() * pad->GetAbsHNDC());
    const double_t frameLeft = canvas->GetWw() * (pad->GetAbsXlowNDC() + pad->GetLeftMargin() * pad->GetAbsWNDC());
    for (auto* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
      auto* graph = dynamic_cast<TGraph*>(link->GetObject());
      auto* hist = dynamic_cast<TH1*>(link->GetObject());
      auto* marker = dynamic_cast<TAttMarker*>(link->GetObject());
      if (!marker || (!graph && (!hist || hist->GetDimension() != 1))) continue;
      const int32_t style = marker->GetMarkerStyle();
      static const set<int32_t> filled{kFullTriangleUp, kFullTriangleDown, kFullStar, kFullDiamond, kFullCross, kFullThreeTriangles, kFullDoubleDiamond,
                                       kFullFourTrianglesX, kFullFourTrianglesPlus, kFullCrossX, kFourSquaresX, kFourSquaresPlus};
      const bool isFilled = filled.count(style);
      const double_t outline = TAttMarker::GetMarkerLineWidth(style);
      if (!isFilled && outline < 2) continue;
      // (a marker of half the picture and more leaves no room for a frame)
      if (const double_t largest = std::min(canvas->GetWw(), canvas->GetWh()) / 16.; marker->GetMarkerSize() > largest) {
        logger::warning("Markers of pad {} larger than half of the picture, which ROOT cannot draw, are made that size.", pad->GetNumber());
        marker->SetMarkerSize(static_cast<float_t>(largest));
      }
      const double_t reach = 4. * marker->GetMarkerSize() + outline + 1.;
      if (((isFilled) ? frameBelow : frameLeft) >= reach) continue;
      const int32_t nPoints = (graph) ? graph->GetN() : hist->GetNbinsX();
      for (int32_t i = 0; i < nPoints; ++i) {
        const double_t x = pad->XtoPad((graph) ? graph->GetX()[i] : hist->GetBinCenter(i + 1));
        const double_t y = pad->YtoPad((graph) ? graph->GetY()[i] : hist->GetBinContent(i + 1));
        if (x < pad->GetUxmin() || x > pad->GetUxmax() || y < pad->GetUymin() || y > pad->GetUymax()) continue;
        if (isFilled && canvas->GetWh() - pad->YtoAbsPixel(y) < reach) below = std::max(below, reach);
        if (!isFilled && pad->XtoAbsPixel(x) < reach) left = std::max(left, reach);
      }
    }
    if (below > 0.) pad->SetBottomMargin((below / canvas->GetWh() - pad->GetAbsYlowNDC()) / pad->GetAbsHNDC());
    if (left > 0.) pad->SetLeftMargin((left / canvas->GetWw() - pad->GetAbsXlowNDC()) / pad->GetAbsWNDC());
    if (below > 0. || left > 0.) {
      logger::warning("Markers of pad {} would reach over the {} edge of the picture, which ROOT cannot draw: the {} margin is made as large as they need. SetRoomBelowMin or a larger margin keeps them inside.",
                      pad->GetNumber(), (below > 0.) ? "lower" : "left", (below > 0.) ? "bottom" : "left");
      pad->Modified();
    }
  }
}

//**************************************************************************************************
/**
 * ROOT's writer of bitmaps (png, jpg, gif), drawing dashed and transparent lines itself: ROOT starts the dashes again at every point of a curve, so a
 * dashed curve is solid and a dotted one invisible, paints a transparent line several times at the same place, which makes it opaque, and draws the
 * outlines of boxes without dashes.
 */
//**************************************************************************************************
class PlotManager::OutputWriter::BitmapWriter : public TImageDump
{
 public:
  // TPad::Print draws with the writer it finds by the name of the file
  explicit BitmapWriter(const string& file)
  {
    Open(file.data());
    gROOT->GetListOfSpecials()->Add(this);
  }
  BitmapWriter(const BitmapWriter&) = delete;
  BitmapWriter& operator=(const BitmapWriter&) = delete;
  ~BitmapWriter() override { gROOT->GetListOfSpecials()->Remove(this); }

  void DrawPS(Int_t n, Float_t* x, Float_t* y) override { TImageDump::DrawPS(n, x, y); }
  void DrawPS(Int_t n, double_t* x, double_t* y) override
  {
    // (a single horizontal or vertical line is drawn as it should be)
    const bool straight = n == 2 && (XtoPixel(x[0]) == XtoPixel(x[1]) || YtoPixel(y[0]) == YtoPixel(y[1]));
    if (n < 2 || straight || !IsDashedOrTransparent()) {
      TImageDump::DrawPS(n, x, y);
      return;
    }
    // the position in the picture: whole pixels along horizontal and vertical lines, as ROOT places them, else exact (rounded points would make a curve
    // of many points uneven)
    const bool isClosed = n > 2 && x[0] == x[n - 1] && y[0] == y[n - 1];
    auto position = [n, isClosed](const double_t* values, int32_t i, int32_t pixel, double_t exact) {
      const int32_t before = (i > 0) ? i - 1 : (isClosed ? n - 2 : i + 1);
      const int32_t after = (i + 1 < n) ? i + 1 : (isClosed ? 1 : i - 1);
      const bool aligned = values[before] == values[i] || values[after] == values[i];
      return (aligned) ? static_cast<double_t>(pixel) : exact;
    };
    const double_t scale = gStyle->GetImageScaling();
    const double_t perX = scale * gPad->GetWw() * gPad->GetAbsWNDC() / (gPad->GetX2() - gPad->GetX1());
    const double_t perY = scale * gPad->GetWh() * gPad->GetAbsHNDC() / (gPad->GetY2() - gPad->GetY1());
    const double_t left = scale * gPad->GetWw() * gPad->GetAbsXlowNDC();
    const double_t bottom = scale * gPad->GetWh() * (1. - gPad->GetAbsYlowNDC());
    vector<point_t> points;
    for (int32_t i = 0; i < n; ++i) {
      const point_t point{position(x, i, XtoPixel(x[i]), left + (x[i] - gPad->GetX1()) * perX), position(y, i, YtoPixel(y[i]), bottom - (y[i] - gPad->GetY1()) * perY)};
      if (points.empty() || std::hypot(point.x - points.back().x, point.y - points.back().y) > 1e-3) points.push_back(point);
    }
    if (points.size() > 1) DrawLine(points);
  }
  void DrawBox(double_t x1, double_t y1, double_t x2, double_t y2) override
  {
    if (GetFillStyle() / 1000 != 0 || !IsDashedOrTransparent()) {
      TImageDump::DrawBox(x1, y1, x2, y2);
      return;
    }
    std::array<double_t, 5> x{x1, x2, x2, x1, x1};
    std::array<double_t, 5> y{y1, y1, y2, y2, y1};
    DrawPS(static_cast<Int_t>(x.size()), x.data(), y.data());
  }

 private:
  struct point_t {
    double_t x, y;
  };
  bool IsDashedOrTransparent() const
  {
    const TColor* color = gROOT->GetColor(GetLineColor());
    return fImage && GetLineWidth() > 0 && color && (GetLineStyle() > 1 || (color->GetAlpha() > 0.f && color->GetAlpha() < 1.f));
  }
  // how much of each pixel the line covers is collected first, so that no pixel is painted twice
  void DrawLine(const vector<point_t>& points)
  {
    fImage->BeginPaint();
    UInt_t* pixels = fImage->GetArgbArray();
    const TColor* color = gROOT->GetColor(GetLineColor());
    if (!pixels || !color) return;
    const double_t half = 0.5 * GetLineWidth();
    const double_t shift = (GetLineWidth() % 2 == 0) ? 0.5 : 0.;  // as ROOT places lines of an even width
    const auto [minX, maxX] = std::minmax_element(points.begin(), points.end(), [](const point_t& a, const point_t& b) { return a.x < b.x; });
    const auto [minY, maxY] = std::minmax_element(points.begin(), points.end(), [](const point_t& a, const point_t& b) { return a.y < b.y; });
    const double_t margin = 2. * half + 2.;  // (reached by the corners)
    const auto left = static_cast<int32_t>(std::clamp<double_t>(minX->x - margin, 0., fImage->GetWidth()));
    const auto right = static_cast<int32_t>(std::clamp<double_t>(maxX->x + margin, 0., fImage->GetWidth()));
    const auto top = static_cast<int32_t>(std::clamp<double_t>(minY->y - margin, 0., fImage->GetHeight()));
    const auto bottom = static_cast<int32_t>(std::clamp<double_t>(maxY->y + margin, 0., fImage->GetHeight()));
    if (left >= right || top >= bottom) return;
    const auto width = static_cast<size_t>(right - left);
    vector<float_t> covered(width * static_cast<size_t>(bottom - top));

    // the part of a segment between two distances from its start
    auto cover = [&](const point_t& start, const point_t& direction, double_t from, double_t to) {
      const double_t reach = half + 1.;
      const double_t x1 = start.x + from * direction.x, x2 = start.x + to * direction.x;
      const double_t y1 = start.y + from * direction.y, y2 = start.y + to * direction.y;
      const auto firstY = static_cast<int32_t>(std::max<double_t>(top, std::floor(std::min(y1, y2) - reach)));
      const auto lastY = static_cast<int32_t>(std::min<double_t>(bottom - 1, std::ceil(std::max(y1, y2) + reach)));
      for (int32_t y = firstY; y <= lastY; ++y) {
        double_t firstX = std::min(x1, x2) - reach, lastX = std::max(x1, x2) + reach;
        if (std::abs(direction.y) > 1e-3) {
          const double_t center = start.x + (y - start.y) * direction.x / direction.y;
          firstX = std::max(firstX, center - reach / std::abs(direction.y));
          lastX = std::min(lastX, center + reach / std::abs(direction.y));
        }
        const auto endX = static_cast<int32_t>(std::min<double_t>(right - 1, std::ceil(lastX)));
        for (auto x = static_cast<int32_t>(std::max<double_t>(left, std::floor(firstX))); x <= endX; ++x) {
          const double_t along = (x - start.x) * direction.x + (y - start.y) * direction.y;
          const double_t across = std::abs((x - start.x) * direction.y - (y - start.y) * direction.x);
          const double_t part = std::clamp(half + 0.5 - across, 0., 1.) * std::clamp(std::min(along - from, to - along) + 0.5, 0., 1.);
          float_t& pixel = covered[static_cast<size_t>(y - top) * width + static_cast<size_t>(x - left)];
          pixel = std::max(pixel, static_cast<float_t>(part));
        }
      }
    };

    vector<double_t> dashes;  // dash, gap, dash, ... in pixels
    if (GetLineStyle() > 1) {
      std::istringstream lengths(gStyle->GetLineStyleString(GetLineStyle()));
      for (int32_t length{}; lengths >> length;)
        dashes.push_back(std::max(1, length / 4));
    }
    // how far the segments before and after a point reach beyond it to fill the corner between them, at least half a pixel
    const bool isClosed = points.size() > 2 && points.front().x == points.back().x && points.front().y == points.back().y;
    auto corner = [&points, isClosed, half](size_t i) {
      if (!isClosed && (i == 0 || i + 1 == points.size())) return 0.5;
      const point_t& before = points[(i == 0) ? points.size() - 2 : i - 1];
      const point_t& after = points[(i + 1 == points.size()) ? 1 : i + 1];
      const point_t in{points[i].x - before.x, points[i].y - before.y}, out{after.x - points[i].x, after.y - points[i].y};
      const double_t cosine = (in.x * out.x + in.y * out.y) / (std::hypot(in.x, in.y) * std::hypot(out.x, out.y));
      return std::max(0.5, half * std::sqrt(std::clamp((1. - cosine) / std::max(1. + cosine, 1e-9), 0., 1.)));
    };
    // (a function is drawn in pieces of 50 points, each beginning at the end of the one before: the dashes go on there, and its end is not painted again)
    const std::tuple look{GetLineStyle(), GetLineWidth(), GetLineColor()};
    const bool isContinued = !isClosed && look == mLook && std::hypot(points.front().x - mEnd.x, points.front().y - mEnd.y) < 1e-3;
    if (!isContinued) {
      mDash = 0;
      mDashLeft = (dashes.empty()) ? 0. : dashes.front();
    }
    mLook = look;
    mEnd = points.back();
    for (size_t i = 0; i + 1 < points.size(); ++i) {
      const point_t start{points[i].x - shift, points[i].y - shift};
      const double_t length = std::hypot(points[i + 1].x - points[i].x, points[i + 1].y - points[i].y);
      const point_t direction{(points[i + 1].x - points[i].x) / length, (points[i + 1].y - points[i].y) / length};
      const double_t before = (i == 0 && isContinued) ? 0.5 : -corner(i), after = length + corner(i + 1);
      if (dashes.empty()) {
        cover(start, direction, before, after);
        continue;
      }
      for (double_t position = 0.; position < length;) {
        const double_t dashEnd = position + mDashLeft;
        const double_t dashStart = dashEnd - dashes[mDash];
        if (mDash % 2 == 0) cover(start, direction, std::max(before, dashStart - 0.5), std::min(after, dashEnd - 0.5));
        const double_t end = std::min(length, dashEnd);
        mDashLeft -= end - position;
        position = end;
        if (mDashLeft <= 1e-9) {
          mDash = (mDash + 1) % dashes.size();
          mDashLeft = dashes[mDash];
        }
      }
    }

    const std::array<float_t, 3> line{255.f * color->GetRed(), 255.f * color->GetGreen(), 255.f * color->GetBlue()};
    for (int32_t y = top; y < bottom; ++y) {
      for (int32_t x = left; x < right; ++x) {
        const float_t part = covered[static_cast<size_t>(y - top) * width + static_cast<size_t>(x - left)] * color->GetAlpha();
        if (part <= 0.f) continue;
        UInt_t& pixel = pixels[static_cast<size_t>(y) * fImage->GetWidth() + static_cast<size_t>(x)];
        const auto alpha = static_cast<float_t>(pixel >> 24);
        auto mixed = static_cast<UInt_t>(std::lround(alpha + part * (255.f - alpha))) << 24;
        for (size_t channel = 0; channel < line.size(); ++channel) {
          const size_t bits = 16 - 8 * channel;
          const auto below = static_cast<float_t>((pixel >> bits) & 0xFF);
          mixed |= static_cast<UInt_t>(std::lround(below + part * (line[channel] - below))) << bits;
        }
        pixel = mixed;
      }
    }
  }
  // the end of the last line drawn here, its look (style, width, colour) and the dash it ended in
  point_t mEnd{-1e9, -1e9};
  std::tuple<Style_t, Width_t, Color_t> mLook{};
  size_t mDash{};
  double_t mDashLeft{};
};

//**************************************************************************************************
/**
 * Writes the canvas as a bitmap (png, jpg, gif or a frame of an animated gif, by the ending of the file). ROOT is in batch mode, else it would take the
 * picture from the window system.
 */
//**************************************************************************************************
void PlotManager::OutputWriter::SaveBitmap(TCanvas* canvas, const string& file)
{
  BitmapWriter writer(file);
  canvas->SaveAs(file.data());
}

//**************************************************************************************************
/**
 * ROOT's writer of eps and ps (TPostScript) or svg files (TSVG), drawing the outlines of boxes (frames, legends, texts, regions, option BOX) as lines:
 * ROOT gives them the width and dashes of whichever line was drawn last in PostScript, and none at all in svg files.
 */
//**************************************************************************************************
template <typename writer_t>
class PlotManager::OutputWriter::OutlineWriter : public writer_t
{
 public:
  // TPad::Print draws with the writer it finds by the name of the file
  explicit OutlineWriter(const string& file)
  {
    this->SetName(file.data());
    gROOT->GetListOfSpecials()->Add(this);
  }
  OutlineWriter(const OutlineWriter&) = delete;
  OutlineWriter& operator=(const OutlineWriter&) = delete;
  ~OutlineWriter() override { gROOT->GetListOfSpecials()->Remove(this); }

  void DrawBox(double_t x1, double_t y1, double_t x2, double_t y2) override
  {
    if (this->GetFillStyle() / 1000 != 0) {
      writer_t::DrawBox(x1, y1, x2, y2);
      return;
    }
    // from the middle of a side, so that every corner is joined
    const double_t middle = 0.5 * (x1 + x2);
    std::array<double_t, 6> x{middle, x2, x2, x1, x1, middle};
    std::array<double_t, 6> y{y1, y1, y2, y2, y1, y1};
    this->DrawPS(static_cast<Int_t>(x.size()), x.data(), y.data());
  }
};

//**************************************************************************************************
/**
 * Writes the plot to its file in the output directory, or a frame of the gif or a page of the pdf being made (mode root+ keeps the canvas for the ROOT file
 * written at the end of the run, mode data writes no file per plot). mapPalettes: the pads drawing a map with the commands setting their palettes;
 * webAdaptation: the code adapting the canvas to JSROOT.
 */
//**************************************************************************************************
bool PlotManager::OutputWriter::WriteOutput(Plot& fullPlot, const plot_mode_t& mode, const shared_ptr<TCanvas>& canvas, const map<uint8_t, string>& mapPalettes, const string& webAdaptation)
{
  if (!CreateOutputDirectory()) return false;
  const bool isMacroMode = (mode == plot_mode_t::macro);
  const bool isGifMode = (mode == plot_mode_t::gif_joined);

  // a histogram drawn more than once in a pad (the axis histogram for the axes and again for the grid) is one object with several
  // entries in the pad: where the canvas itself is stored, each entry gets its own copy, since a macro would declare the object twice
  // (for 2d histograms this does not compile) and a canvas read back from a file and deleted without being drawn would delete it twice
  if (mode == plot_mode_t::root_joined || mode == plot_mode_t::macro || mode == plot_mode_t::root || mode == plot_mode_t::xml) {
    for (TPad* pad : PadsOf(canvas.get())) {
      set<TObject*> drawnObjects;
      int32_t nClones{};
      for (auto link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
        TObject* object = link->GetObject();
        if (object->InheritsFrom(TPad::Class()) || drawnObjects.insert(object).second || !object->InheritsFrom(TH1::Class())) continue;
        auto* clone = static_cast<TH1*>(object->Clone((string(object->GetName()) + "_" + std::to_string(++nClones)).data()));
        clone->SetDirectory(nullptr);
        clone->SetBit(kCanDelete);
        clone->SetBit(kCannotPick);  // only repaints axes or grid: a click goes to the objects below it
        link->SetObject(clone);
      }
    }
  }
  if (isMacroMode) PrepareMacro(canvas.get());
  if (mode.IsBitmap()) KeepMarkersInPicture(canvas.get());

  if (mode == plot_mode_t::root_joined) {
    mCanvasRegistry[fullPlot.GetUniqueName()] = canvas;
    mManager.LogCreated(fullPlot);
    return true;
  }
  if (isGifMode && !mGifName.empty()) return AddGifFrame(fullPlot, canvas);

  float_t previousLineScalePS = gStyle->GetLineScalePS();
  float_t previousPaperWidthCm{};
  float_t previousPaperHeightCm{};
  gStyle->GetPaperSize(previousPaperWidthCm, previousPaperHeightCm);
  auto pageGuard = make_scope_guard([previousLineScalePS, previousPaperWidthCm, previousPaperHeightCm]() {
    gStyle->SetLineScalePS(previousLineScalePS);
    gStyle->SetPaperSize(previousPaperWidthCm, previousPaperHeightCm);
  });
  // ROOT writes the widths of lines, the lengths of dashes and the outlines of markers into a svg file in units of the picture, of which there are
  // 72 per inch of the paper: with paper as large as the canvas in these units a unit is a pixel of the canvas, as in a bitmap
  if (mode == plot_mode_t::svg) {
    constexpr double_t kUnitCm{2.54 / 72.};
    gStyle->SetPaperSize(static_cast<float_t>(canvas->GetWw() * kUnitCm), static_cast<float_t>((canvas->GetWh() + 1) * kUnitCm));  // (its width decides)
  }
  if (mode.IsPdf() || mode == plot_mode_t::eps || mode == plot_mode_t::ps) {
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
  // what only the format of this mode has to say is heard also from a mode after the first of several (pdf,png), whose other messages
  // the first one gave
  const bool mutesFormat = logger::muted() && !mManager.mFurtherMode;
  // ROOT writes images into PDF files only from version 6.42 on: before, they are missing there. Said once per run (a logo is usually
  // on every plot), instead of ROOT's own warning for every image, which is silenced when the file is written
  bool silenceNoPdfImages = false;
  if constexpr (ROOT_VERSION_CODE < ROOT_VERSION(6, 42, 0)) {
    static bool warnedNoPdfImages = false;
    auto hasImages = [](auto& pad) {
      return pad.first != 0 && !pad.second.GetImageBoxes().empty();  // pad 0 is not drawn
    };
    silenceNoPdfImages = mode.IsPdf() && std::any_of(fullPlot.GetPads().begin(), fullPlot.GetPads().end(), hasImages);
    if (silenceNoPdfImages && !warnedNoPdfImages) {
      logger::mute_scope heard(mutesFormat);
      logger::warning("Images are missing in the pdf files: ROOT {} cannot write them there (from 6.42 on it can). Use eps or png for plots with images.", gROOT->GetVersion());
      warnedNoPdfImages = true;
    }
  }
  // PostScript knows no transparency: ROOT paints everything opaque in eps and ps files, over what lies below. Said once per run
  if ((mode == plot_mode_t::eps || mode == plot_mode_t::ps) && !mWarnedOpaque) {
    auto isTransparent = [](int32_t index) {
      const TColor* color = gROOT->GetColor(index);
      return color && color->GetAlpha() > 0.f && color->GetAlpha() < 1.f;
    };
    const vector<TAttFill*> fills = FillsOf(canvas.get());
    bool hasTransparent = std::any_of(fills.begin(), fills.end(), [&isTransparent](const TAttFill* fill) {
      return fill->GetFillStyle() > 0 && fill->GetFillStyle() < 4000 && isTransparent(fill->GetFillColor());
    });
    for (const auto& [padID, palette] : mapPalettes) {
      gROOT->ProcessLine(palette.data());
      hasTransparent |= isTransparent(gStyle->GetColorPalette(0));
    }
    if (!mapPalettes.empty()) gStyle->SetPalette(kBird);  // as after painting
    if (hasTransparent) {
      logger::mute_scope heard(mutesFormat);
      logger::warning("Transparent fills are opaque in the {} files, where they may hide data: PostScript has no transparency. Use pdf for plots with transparent fills.", mode.name);
      mWarnedOpaque = true;
    }
  }
  // only ROOT's "PDF not implemented yet" of TASImage::Paint is dropped (SciRooPlot warned above), every other message passes
  auto noPdfImagesGuard = filter_root_messages([silenceNoPdfImages](Int_t, Bool_t, const char* location, const char* msg) {
    return silenceNoPdfImages && TString(location) == "TASImage::Paint" && TString(msg).Contains("PDF");
  });
  if (mode == plot_mode_t::pdf_joined) return AddPdfPage(fullPlot, canvas);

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
  const string fileEnding = (isMacroMode) ? ".C" : ((isGifMode) ? ".gif" : "." + mode.name);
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

  if (!CreateFolder(folderName)) return false;
  if (mode == plot_mode_t::root || mode == plot_mode_t::xml) ReserveColorIndices(canvas.get());
  // JSROOT runs no TExec: a json file holds the colours and one palette, the one current when it is written, with which JSROOT colours
  // every map: that of the first pad drawing a map. ROOT stores both with a canvas only if colours were defined since the canvas it wrote
  // last: they are stored with every json file
  const bool setsJsonPalette = (mode == plot_mode_t::json && !mapPalettes.empty());
  auto jsonColorsGuard = make_scope_guard([&mode, setsJsonPalette]() {
    if (mode == plot_mode_t::json) TColor::DefinedColors(-1);
    if (setsJsonPalette) gStyle->SetPalette(kBird);  // as after painting
  });
  if (mode == plot_mode_t::json) TColor::DefinedColors(1);
  if (setsJsonPalette) {
    const auto& [firstPad, firstPalette] = *mapPalettes.begin();
    vector<string> otherPads;
    for (const auto& [padID, palette] : mapPalettes) {
      if (palette != firstPalette) otherPads.push_back(std::to_string(padID));
    }
    if (!otherPads.empty()) {
      logger::mute_scope heard(mutesFormat);
      logger::warning("A json file holds one palette, the maps of {} {} are coloured with the palette of pad {} in JSROOT.",
                      (otherPads.size() > 1) ? "pads" : "pad", util::join_strings(otherPads, ", "), firstPad);
    }
    gROOT->ProcessLine(firstPalette.data());
  }
  // written: the file exists and, if one was there before, it could be written over (a failed write leaves the earlier file; its time
  // cannot tell, file systems with timestamps in seconds keep it for a picture written again within the same second)
  if ((mode == plot_mode_t::root || mode == plot_mode_t::xml) && !IsRootPath(fullName)) return false;
  if (mode == plot_mode_t::root && !IsFreeOfInputs(fullName)) return false;
  if (!CanWrite(fullName)) {
    logger::error("Could not write {}.", fullName);
    return false;
  }
  {
    auto linesGuard = KeepCandleLines((mode.IsPdf()) ? canvas.get() : nullptr);
    vector<fill_pattern_t> patterns;
    auto patternsGuard = (mode == plot_mode_t::svg) ? MarkFillPatterns(canvas.get(), patterns) : nullptr;
    if (mode == plot_mode_t::json) {
      // JSROOT runs none of the commands in a canvas, so the canvas is adapted to it before it is written (as the web canvas does itself)
      const TVirtualPad::TContext keepPad(canvas.get(), true);
      const int32_t maxDigits = TGaxis::GetMaxDigits();
      gROOT->ProcessLine(webAdaptation.data());
      TGaxis::SetMaxDigits(maxDigits);
      vector<std::unique_ptr<TGraph2D>> graphs;  // the ones replaced below (a legend may point to them)
      // it draws a 2d graph only as points or triangles: one drawn as a map or surface is written as the histogram ROOT draws it with
      for (TPad* pad : PadsOf(canvas.get())) {
        for (auto* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
          auto* graph = dynamic_cast<TGraph2D*>(link->GetObject());
          TString option = link->GetOption();
          option.ToUpper();
          static const std::regex asHistogram("COL|CONT[0-4Z]|CONT($| )|SURF|LEGO|BOX|ARR");
          if (!graph || !std::regex_search(option.Data(), asHistogram) || option.Contains("TRI")) continue;
          auto* hist = static_cast<TH2D*>(graph->GetHistogram()->Clone(graph->GetName()));
          hist->SetDirectory(nullptr);
          hist->SetStats(false);
          hist->SetBit(kCanDelete);
          link->SetObject(hist);
          graphs.emplace_back(graph);
        }
      }
      TBufferJSON::ExportToFile(fullName.data(), canvas.get());
    } else if (mode == plot_mode_t::root || mode == plot_mode_t::xml) {
      // by the name of the plot: its unique name holds the group, whose slashes TFile::Get takes for folders of the file
      TDirectory::TContext keepCurrentDirectory;
      const std::unique_ptr<TFile> file(TFile::Open(fullName.data(), "RECREATE"));
      if (file && !file->IsZombie()) canvas->Write(fullPlot.GetName().data());
    } else if (mode == plot_mode_t::eps || mode == plot_mode_t::ps) {
      constexpr int32_t kPortrait{111}, kLandscape{112}, kEps{113};
      OutlineWriter<TPostScript> writer(fullName);
      const int32_t orientation = (canvas->GetWh() < canvas->GetWw()) ? kLandscape : kPortrait;
      writer.Open(fullName.data(), (mode == plot_mode_t::eps) ? kEps : orientation);
      writer.SetBit(TPad::kPrintingPS);
      canvas->Print(fullName.data(), mode.name.data());
      gVirtualPS = &writer;  // (it only closes the current one)
      writer.Close();
      gVirtualPS = nullptr;
    } else if (mode.IsBitmap()) {
      SaveBitmap(canvas.get(), fullName);
    } else {
      if (mode == plot_mode_t::svg) new OutlineWriter<TSVG>(fullName);  // (deleted by ROOT once the file is written)
      canvas->SaveAs(fullName.data());
    }
    if (mode == plot_mode_t::svg && util::is_complete_file(fullName)) RepairSvg(fullName, patterns);
    if (mode == plot_mode_t::pdf) name_final_file(fullName, fullName);
  }
  std::error_code writtenError;
  if (!std::filesystem::is_regular_file(fullName, writtenError)) {
    logger::error("Could not write {}.", fullName);
    return false;
  }
  if (!util::is_complete_file(fullName)) {
    logger::error("Could not write all of {} (is the disk or quota full?).", fullName);
    return false;
  }
  if (mPictureFolder.empty()) {
    mLastWrittenFile = fullName;
    NoteWritten(fullName);
  }
  if (isMacroMode) RepairMacro(fullName, canvas.get());
  mManager.LogCreated(fullPlot);
  return true;
}

//**************************************************************************************************
/**
 * The canvas and all pads in it, each before the pads it holds.
 */
//**************************************************************************************************
vector<TPad*> PlotManager::OutputWriter::PadsOf(TPad* canvas)
{
  vector<TPad*> pads{canvas};
  for (size_t i = 0; i < pads.size(); ++i) {
    for (TObject* object : *pads[i]->GetListOfPrimitives()) {
      if (auto* pad = dynamic_cast<TPad*>(object)) pads.push_back(pad);
    }
  }
  return pads;
}

//**************************************************************************************************
/**
 * What is drawn with a fill on the canvas and in its pads: data, boxes, shapes and the symbols of the legends.
 */
//**************************************************************************************************
vector<TAttFill*> PlotManager::OutputWriter::FillsOf(TPad* canvas)
{
  vector<TAttFill*> fills;
  auto add = [&fills](TObject* object) {
    auto* fill = dynamic_cast<TAttFill*>(object);
    if (fill && std::find(fills.begin(), fills.end(), fill) == fills.end()) fills.push_back(fill);
  };
  for (TPad* pad : PadsOf(canvas)) {
    add(pad);
    for (TObject* object : *pad->GetListOfPrimitives()) {
      add(object);
      if (auto* legend = dynamic_cast<TLegend*>(object)) {
        for (TObject* entry : *legend->GetListOfPrimitives())
          add(entry);
      }
    }
  }
  return fills;
}

//**************************************************************************************************
/**
 * ROOT draws the fill patterns 3001 to 3025 solid into svg files, over what lies below: while a svg file is written (the guard returned) such fills have
 * a colour nothing else has, by which RepairSvg finds them in the file.
 */
//**************************************************************************************************
std::shared_ptr<void> PlotManager::OutputWriter::MarkFillPatterns(TPad* canvas, vector<fill_pattern_t>& patterns)
{
  // a colour as ROOT writes it into a svg file
  auto written = [](const TColor& color) {
    return fmt::format("#{:02x}{:02x}{:02x}", static_cast<int32_t>(255.f * color.GetRed()), static_cast<int32_t>(255.f * color.GetGreen()), static_cast<int32_t>(255.f * color.GetBlue()));
  };
  struct marked_t {
    TAttFill* fill;
    int16_t style, color;
  };
  auto marked = std::make_shared<vector<marked_t>>();
  auto marks = std::make_shared<map<std::pair<int16_t, int16_t>, std::unique_ptr<TColor>>>();  // by style and colour
  set<string> used;
  for (TAttFill* fill : FillsOf(canvas)) {
    const std::pair key{fill->GetFillStyle(), fill->GetFillColor()};
    const TColor* color = gROOT->GetColor(key.second);
    if (key.first <= 3000 || key.first > 3025 || !color) continue;
    auto& mark = (*marks)[key];
    if (!mark) {
      if (used.empty()) {
        for (TObject* defined : *gROOT->GetListOfColors()) {
          if (defined) used.insert(written(*static_cast<TColor*>(defined)));
        }
      }
      auto part = [](uint32_t value) { return static_cast<float_t>((value % 256 + 0.5) / 255.); };
      uint32_t rgb{0x010203};
      while (used.count(fmt::format("#{:06x}", rgb)))
        rgb += 0x10;
      mark = std::make_unique<TColor>(TColor::GetFreeColorIndex(), part(rgb >> 16), part(rgb >> 8), part(rgb), "", color->GetAlpha());
      used.insert(written(*mark));
      patterns.push_back({key.first - 3000, written(*mark), written(*color)});
    }
    marked->push_back({fill, key.first, key.second});
    fill->SetFillStyle(kSolidFill);
    fill->SetFillColor(static_cast<Color_t>(mark->GetNumber()));
  }
  return {nullptr, [marked, marks](void*) {
            for (const auto& [fill, style, color] : *marked) {
              fill->SetFillStyle(style);
              fill->SetFillColor(color);
            }
          }};
}

//**************************************************************************************************
/**
 * Changes what ROOT writes wrongly into a svg file: the characters & and < in the path of the file, its title, are escaped (nothing could read the file),
 * and what was marked is filled with its pattern: the 16 x 16 pixels ROOT fills bitmaps with, neighbouring ones joined by lines.
 */
//**************************************************************************************************
void PlotManager::OutputWriter::RepairSvg(const string& path, const vector<fill_pattern_t>& patterns)
{
  if (patterns.empty() && path.find_first_of("&<") == string::npos) return;
  constexpr int32_t kSize{16};
  string text;
  {
    std::ifstream in(path, std::ios::binary);
    text.assign(std::istreambuf_iterator<char>(in), {});
  }
  if (const size_t position = text.find(path); position != string::npos) {
    string title;
    for (const char c : path) {
      if (c == '&') {
        title += "&amp;";
      } else if (c == '<') {
        title += "&lt;";
      } else {
        title += c;
      }
    }
    text.replace(position, path.size(), title);
  }
  string definitions;
  for (const auto& [style, mark, color] : patterns) {
    auto isSet = [pixels = gStipples[style]](int32_t x, int32_t y) {
      const int32_t bit = ((y + kSize) % kSize) * kSize + (x + kSize) % kSize;
      return ((pixels[bit / 8] >> (bit % 8)) & 1) != 0;
    };
    // (joined diagonally as well, the pixels of a pattern with every second one set would fill it)
    int32_t nSet{};
    for (int32_t i = 0; i < kSize * kSize; ++i)
      nSet += isSet(i % kSize, i / kSize);
    const bool isDense = 5 * nSet > 2 * kSize * kSize;
    string lines;
    for (int32_t y = -1; y < kSize; ++y) {
      for (int32_t x = -1; x < kSize; ++x) {
        const bool right = isSet(x + 1, y);
        const bool down = isSet(x, y + 1);
        if (isSet(x, y)) {
          lines += fmt::format("M{},{}h{}", x + 0.5, y + 0.5, (right) ? 1 : 0);
          if (down) lines += fmt::format("M{},{}v1", x + 0.5, y + 0.5);
          if (!isDense && !right && !down && isSet(x + 1, y + 1)) lines += fmt::format("M{},{}l1,1", x + 0.5, y + 0.5);
        } else if (!isDense && right && down && !isSet(x + 1, y + 1)) {
          lines += fmt::format("M{},{}l-1,1", x + 1.5, y + 0.5);
        }
      }
    }
    const string id = fmt::format("fill_{}_{}", 3000 + style, color.substr(1));
    definitions += fmt::format("<pattern id=\"{}\" width=\"{}\" height=\"{}\" patternUnits=\"userSpaceOnUse\"><path d=\"{}\" fill=\"none\" stroke=\"{}\" stroke-linecap=\"round\"/></pattern>\n",
                               id, kSize, kSize, lines, color);
    const string solid = "fill=\"" + mark + "\"";
    const string pattern = "fill=\"url(#" + id + ")\"";
    for (size_t position = text.find(solid); position != string::npos; position = text.find(solid, position + pattern.size()))
      text.replace(position, solid.size(), pattern);
  }
  const string begin = "<defs>\n";
  const size_t start = text.find(begin);
  if (start != string::npos) text.insert(start + begin.size(), definitions);
  if (!util::write_file(path, text)) logger::warning("Could not complete the picture {}.", path);
}

//**************************************************************************************************
/**
 * Changes what ROOT would write into a macro in a way that draws something else (see also RepairMacro).
 */
//**************************************************************************************************
void PlotManager::OutputWriter::PrepareMacro(TCanvas* canvas)
{
  const vector<TPad*> pads = PadsOf(canvas);
  // the setup of a pad (palette, text format, kept axis ranges ...) is a TExec before its frame; a macro draws them in that order, and the
  // frame drawn without SAME clears the pad, setup included: a copy drawn right before the pad in the pad holding it runs before it is painted
  for (TPad* pad : pads) {
    for (auto link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
      auto* subPad = dynamic_cast<TPad*>(link->GetObject());
      if (!subPad) continue;
      // not always the first primitive: a colour-scale cell gets it once its scale is drawn, and painting on a display puts the frame in front
      for (auto* primitive : *subPad->GetListOfPrimitives()) {
        if (!primitive->InheritsFrom(TExec::Class()) || !str_starts_with(primitive->GetName(), PlotPainter::kPadSetupPrefix)) continue;
        auto* copy = new TExec(primitive->GetName(), primitive->GetTitle());
        copy->SetBit(kCanDelete);
        pad->GetListOfPrimitives()->AddBefore(link, copy);
        break;
      }
    }
  }
  // a macro sets every colour by its rgb value, for which ROOT makes indices of its own in the session running it: the definitions by the
  // indices of this session, kept for a canvas read from a file, would change those colours
  if (auto* colors = canvas->GetListOfPrimitives()->FindObject("define_colors")) delete canvas->GetListOfPrimitives()->Remove(colors);
  set<TObject*> placed;                 // the colour scales (a frame drawn twice is one object)
  map<TObject*, TList*> symbolHolders;  // the graphs of legend rows and the list holding them
  for (TPad* pad : pads) {
    for (TObject* object : *pad->GetListOfPrimitives()) {
      TList* functions{nullptr};
      if (auto* hist = dynamic_cast<TH1*>(object)) {
        functions = hist->GetListOfFunctions();
        // a 3d histogram is written with the edges of its bins on the axes where they vary, but ROOT makes one only with those of all axes or none
        const std::array<TAxis*, 3> axes{hist->GetXaxis(), hist->GetYaxis(), hist->GetZaxis()};
        const bool isVariable = std::any_of(axes.begin(), axes.end(), [](const TAxis* axis) { return axis->IsVariableBinSize(); });
        if (hist->GetDimension() == 3 && isVariable) {
          for (TAxis* axis : axes) {
            if (axis->IsVariableBinSize()) continue;
            vector<double_t> edges;
            for (int32_t bin = 1; bin <= axis->GetNbins() + 1; ++bin)
              edges.push_back(axis->GetBinLowEdge(bin));
            axis->Set(axis->GetNbins(), edges.data());
          }
        }
        // a colour scale is written at its place in pad coordinates, which on a log axis are decades, but a pave made by a macro is given
        // in the values of the axes
        if (auto* palette = dynamic_cast<TPave*>(functions->FindObject("palette")); palette && placed.insert(palette).second) {
          palette->SetX1(PlotPainter::FromPad(palette->GetX1(), pad->GetLogx()));
          palette->SetX2(PlotPainter::FromPad(palette->GetX2(), pad->GetLogx()));
          palette->SetY1(PlotPainter::FromPad(palette->GetY1(), pad->GetLogy()));
          palette->SetY2(PlotPainter::FromPad(palette->GetY2(), pad->GetLogy()));
        }
      } else if (auto* graph = dynamic_cast<TGraph*>(object)) {
        functions = graph->GetListOfFunctions();
      } else if (auto* func = dynamic_cast<TF1*>(object); func && func->GetFormula()) {
        func->SetTitle(func->GetFormula()->GetTitle());  // ROOT writes the title of a function as its formula
      }
      if (!functions) continue;
      for (TObject* function : *functions) {
        if (function->IsA() == TGraph::Class() && string(function->GetName()) == "legend_symbol") symbolHolders[function] = functions;
      }
    }
  }
  // the graph a legend row takes the ends of its error bars from is kept with its data (in the list of functions), which a macro
  // adds there by a name it does not declare, and finds for the row by a name all of them share: each is drawn in the pad of its
  // legend, before it, under its own name (its single point lies far outside any frame)
  int32_t nSymbols{};
  for (TPad* pad : pads) {
    // the list is filled anew, the symbols before their legends: ROOT before 6.38 cannot add before a link with a drawing option
    vector<std::pair<TObject*, string>> primitives;
    bool hasSymbols{};
    for (auto link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
      if (auto* legend = dynamic_cast<TLegend*>(link->GetObject())) {
        for (TObject* entry : *legend->GetListOfPrimitives()) {
          auto holder = symbolHolders.find(static_cast<TLegendEntry*>(entry)->GetObject());
          if (holder == symbolHolders.end()) continue;
          auto* symbol = static_cast<TGraph*>(holder->first);
          holder->second->Remove(symbol);
          symbol->SetName(("legend_symbol_" + std::to_string(++nSymbols)).data());
          symbol->SetBit(kCanDelete);
          primitives.emplace_back(symbol, "P");
          hasSymbols = true;
          symbolHolders.erase(holder);
        }
      }
      primitives.emplace_back(link->GetObject(), link->GetOption());
    }
    if (!hasSymbols) continue;
    pad->GetListOfPrimitives()->Clear("nodelete");
    for (auto& [object, option] : primitives)
      pad->GetListOfPrimitives()->AddLast(object, option.data());
  }
}

//**************************************************************************************************
/**
 * Writes the statements making a 3d function from its values on the grid ROOT paints it with (linear in between) into a macro: variable is its name there,
 * constructor the beginning of the statement making it up to its first argument.
 */
//**************************************************************************************************
void PlotManager::OutputWriter::WriteSamples(std::ostream& out, const TF3& function, const string& indent, const string& variable, const string& constructor)
{
  std::array<double_t, 3> min{}, max{};
  function.GetRange(min[0], min[1], min[2], max[0], max[1], max[2]);
  const std::array<int32_t, 3> n{function.GetNpx(), function.GetNpy(), function.GetNpz()};
  auto position = [&](size_t axis, int32_t i) { return min[axis] + (max[axis] - min[axis]) * i / n[axis]; };
  out << indent << "std::vector<double> " << variable << "_values{";
  for (int32_t k = 0, count = 0; k <= n[2]; ++k) {
    for (int32_t j = 0; j <= n[1]; ++j) {
      for (int32_t i = 0; i <= n[0]; ++i, ++count) {
        const double_t value = function.Eval(position(0, i), position(1, j), position(2, k));
        if (count) out << ((count % 12) ? ", " : ",\n" + indent);
        out << ((std::isfinite(value)) ? fmt::format("{:.6g}", value) : "NAN");
      }
    }
  }
  const string sizes = fmt::format("{}, {}, {}", n[0], n[1], n[2]);
  const string from = fmt::format("{}, {}, {}", min[0], min[1], min[2]);
  const string to = fmt::format("{}, {}, {}", max[0], max[1], max[2]);
  out << "};\n"
      << indent << "auto " << variable << "_function = [values = " << variable << "_values](double* x, double*) {\n"
      << indent << "   const int n[3] = {" << sizes << "};\n"
      << indent << "   const double from[3] = {" << from << "}, to[3] = {" << to << "};\n"
      << indent << "   int bin[3];\n"
      << indent << "   double part[3], sum = 0;\n"
      << indent << "   for (int i = 0; i < 3; i++) {\n"
      << indent << "      const double place = (x[i] - from[i]) / (to[i] - from[i]) * n[i];\n"
      << indent << "      bin[i] = std::max(0, std::min(n[i] - 1, int(place)));\n"
      << indent << "      part[i] = place - bin[i];\n"
      << indent << "   }\n"
      << indent << "   for (int c = 0; c < 8; c++) {\n"
      << indent << "      const int i = c & 1, j = (c >> 1) & 1, k = c >> 2;\n"
      << indent << "      const double weight = (i ? part[0] : 1 - part[0]) * (j ? part[1] : 1 - part[1]) * (k ? part[2] : 1 - part[2]);\n"
      << indent << "      if (weight) sum += weight * values[bin[0] + i + (n[0] + 1) * (bin[1] + j + (n[1] + 1) * (bin[2] + k))];\n"
      << indent << "   }\n"
      << indent << "   return sum;\n"
      << indent << "};\n"
      << constructor << " " << variable << "_function, "
      << fmt::format("{}, {}, {}, {}, {}, {}, 0);\n", min[0], max[0], min[1], max[1], min[2], max[2]);
}

//**************************************************************************************************
/**
 * Adds to a macro written by ROOT what its SavePrimitive leaves out: the max digits of an axis, which ROOT writes into SetNdivisions
 * (n / 1000000) but drops when the macro calls it, so the divisions are no longer scaled by the pad width (crowded labels in narrow
 * panels), the columns of a legend and the width of its symbols, and line colour 1 of histograms, which ROOT leaves out as default while
 * a histogram made by the macro takes the colour of the style (black histograms came back blue). The added lines change nothing where
 * ROOT restores both itself. The canvas gets its size: ROOT writes the size of its window, which is a dummy as the
 * canvas is never shown.
 * The grid of polar graphs is drawn: ROOT writes it as the grid of each graph but draws none
 * of them, so that the first graph painted made a grid of its own, with ROOT's ranges, divisions and fonts instead of those of the plot.
 * The kind of the errors of histograms (Poisson errors, errors of 0, which would become the roots of the contents) and the values of 3d functions without a formula of their own (compiled or scaled ones) are added: ROOT writes the title of
 * such a function as its formula.
 */
//**************************************************************************************************
void PlotManager::OutputWriter::RepairMacro(const string& path, TCanvas* canvas)
{
  vector<const TLegend*> legends;  // in the order they are written
  vector<TF3*> functions;          // likewise
  map<string, string> polarGrids;  // the option of the polar grid drawn in a pad, by the name of the pad
  // the calls giving histograms their kind of errors, by the names of pad and histogram, to be made before their contents are set
  map<std::pair<string, string>, vector<string>> errorCalls;
  for (TPad* pad : PadsOf(canvas)) {
    for (auto* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
      TObject* object = link->GetObject();
      if (auto* legend = dynamic_cast<TLegend*>(object)) legends.push_back(legend);
      if (auto* function = dynamic_cast<TF3*>(object)) functions.push_back(function);
      if (object->InheritsFrom(TGraphPolargram::Class())) polarGrids.emplace(pad->GetName(), link->GetOption());
      auto* hist = dynamic_cast<TH1*>(object);
      if (!hist || str_starts_with(hist->ClassName(), "TProfile")) continue;
      vector<string> calls;
      if (hist->GetSumw2N()) calls.push_back("Sumw2()");
      std::array<double_t, TH1::kNstat> sums{};
      hist->GetStats(sums.data());
      const bool isWeighted = hist->GetSumw2N() && sums[0] != sums[1];  // (shows the errors of its weights)
      if (hist->GetBinErrorOption() != TH1::kNormal && !isWeighted) {
        calls.push_back((hist->GetBinErrorOption() == TH1::kPoisson) ? "SetBinErrorOption(TH1::kPoisson)" : "SetBinErrorOption(TH1::kPoisson2)");
      }
      if (!calls.empty()) errorCalls.emplace(std::pair{string(pad->GetName()), string(hist->GetName())}, calls);
    }
  }
  vector<string> lines;
  {
    std::ifstream in(path);
    for (string line; std::getline(in, line);)
      lines.push_back(line);
  }
  static const std::regex newHist(R"rx(^\s*(TH[123][A-Z]\w*|TProfile\w*|TF3)\s*\*\s*(\w+)\s*=\s*new\s+\w+\(\s*"([^"]*)")rx");
  static const std::regex newFunction(R"rx(^(\s*TF3\s*\*\s*(\w+)\s*=\s*new TF3\("[^"]*",).*$)rx");
  static const std::regex divisions(R"(^(\s*)(\S+->Get[XYZ]axis\(\))->SetNdivisions\((\d+)\);\s*$)");
  static const std::regex newCanvas(R"(^(\s*TCanvas\s*\*\s*\w+\s*=\s*new TCanvas\(.*,)\s*\d+,\s*\d+\);\s*$)");
  static const std::regex newLegend(R"(^\s*(?:TLegend\s*\*\s*)?(\w+)\s*=\s*new\s+TLegend\(.*;\s*$)");
  // a map drawn with a projection is in its pad without SAME (ROOT projects its range only then): drawn so, it would clear the pad of its
  // frame and colour scale
  static const std::regex projected(R"(^(\s*)(?!axis_hist_pad_)(\w+)->Draw\((?!.*SAME)(".*(?:AITOFF|MERCATOR|SINUSOIDAL|PARABOLIC|MOLLWEIDE).*")\);\s*$)", std::regex::icase);
  static const std::regex newPad(R"rx(^\s*TPad\s*\*\s*\w+\s*=\s*new TPad\("([^"]*)".*$)rx");
  static const std::regex gridOfGraph(R"(^(\s*)\w+->SetPolargram\((\w+)\);\s*$)");
  auto indent = [](const string& line) { return line.substr(0, line.find_first_not_of(' ')); };
  // left out by ROOT as the defaults of a line, but histograms and functions take theirs from the style
  set<string> withoutColor;  // line colour 1
  set<string> withoutWidth;  // line width 4 of a TF3
  std::smatch match;
  for (const auto& line : lines) {
    if (str_contains(line, " = new ") && std::regex_search(line, match, newHist)) {
      withoutColor.insert(match[2]);
      if (match[1] == "TF3") withoutWidth.insert(match[2]);
    }
  }
  for (const auto& line : lines) {
    const string object = line.substr(indent(line).size(), line.find("->") - indent(line).size());
    if (str_contains(line, "->SetLineColor(")) withoutColor.erase(object);
    if (str_contains(line, "->SetLineWidth(")) withoutWidth.erase(object);
  }
  std::ostringstream out;
  string made;  // a histogram or function some setting of which is left out, whose constructor statement has not ended yet
  vector<string> madeCalls;
  string padName;  // the pad being written
  string madeIndent;
  bool hasCanvas{};
  size_t nLegends{};
  size_t nFunctions{};
  string polarGrid;  // the option of the grid of the pad being written, if it has one
  bool hasGrid{};    // none of its graphs has drawn it yet
  for (const auto& line : lines) {
    if (str_contains(line, " = new TPad(") && std::regex_match(line, match, newPad)) {
      padName = match[1];
      const auto grid = polarGrids.find(padName);
      hasGrid = grid != polarGrids.end();
      if (hasGrid) polarGrid = grid->second;
    }
    if (!hasCanvas && str_contains(line, " = new TCanvas(") && std::regex_match(line, match, newCanvas)) {
      hasCanvas = true;
      // a canvas is 4 x 28 pixels smaller than the size given to its constructor
      out << match[1] << " " << canvas->GetWw() + 4 << ", " << canvas->GetWh() + 28 << ");\n";
      continue;
    }
    if (str_contains(line, "->Draw(") && std::regex_match(line, match, projected)) {
      out << match[1] << "gPad->GetListOfPrimitives()->Add(" << match[2] << ", " << match[3] << ");\n";
      continue;
    }
    const TF3* sampled{nullptr};
    if (str_contains(line, " = new TF3(") && nFunctions < functions.size() && std::regex_match(line, match, newFunction)) {
      TF3* function = functions[nFunctions++];
      if (!function->GetFormula()) sampled = function;
    }
    if (sampled) {
      WriteSamples(out, *sampled, indent(line), match[2], match[1]);
    } else {
      out << line << '\n';
    }
    // the grid of the first graph of the pad: the later graphs find it in the pad and take it for their own
    if (hasGrid && str_contains(line, "->SetPolargram(") && std::regex_match(line, match, gridOfGraph)) {
      out << match[1] << match[2] << "->Draw(\"" << polarGrid << "\");\n";
      hasGrid = false;
    }
    if (str_contains(line, "new TLegend(") && nLegends < legends.size() && std::regex_match(line, match, newLegend)) {
      const TLegend* legend = legends[nLegends++];
      out << indent(line) << match[1] << "->SetNColumns(" << legend->GetNColumns() << ");\n"
          << indent(line) << match[1] << "->SetMargin(" << legend->GetMargin() << ");\n"
          << indent(line) << match[1] << "->SetColumnSeparation(" << legend->GetColumnSeparation() << ");\n";
    }
    if (str_contains(line, " = new ") && std::regex_search(line, match, newHist) && (withoutColor.count(match[2]) || withoutWidth.count(match[2]) || errorCalls.count({padName, match[3]}))) {
      made = match[2];
      const auto calls = errorCalls.find({padName, match[3]});
      madeCalls = (calls == errorCalls.end()) ? vector<string>{} : calls->second;
      madeIndent = indent(line);
    }
    // right after the statement making it: ROOT writes loops without braces, so not before the first call on it
    if (!made.empty() && !line.empty() && line.back() == ';' && indent(line) == madeIndent) {
      if (withoutColor.count(made)) out << madeIndent << made << "->SetLineColor(1);\n";
      if (withoutWidth.count(made)) out << madeIndent << made << "->SetLineWidth(4);\n";
      for (const auto& call : madeCalls)
        out << madeIndent << made << "->" << call << ";\n";
      made.clear();
    }
    if (str_contains(line, "->SetNdivisions(") && std::regex_match(line, match, divisions) && std::stoll(match[3]) >= 1000000) {
      out << match[1] << match[2] << "->SetMaxDigits(" << std::stoll(match[3]) / 1000000 << ");\n";
    }
  }
  if (!util::write_file(path, out.str())) logger::warning("Could not complete the macro {}.", path);
}

//**************************************************************************************************
/**
 * ROOT writes candles without a fill (style 0) into pdf files with hairlines, whatever their line width: while a pdf is
 * written (the guard returned) they have an invisible fill instead, with which it keeps their lines.
 */
//**************************************************************************************************
std::shared_ptr<void> PlotManager::OutputWriter::KeepCandleLines(TPad* pad)
{
  vector<TH1*> hollow;
  for (TPad* parent : (pad) ? PadsOf(pad) : vector<TPad*>{}) {
    TIter next(parent->GetListOfPrimitives());
    while (TObject* obj = next()) {
      const TString option = util::str_upper(next.GetOption());
      auto* hist = dynamic_cast<TH2*>(obj);
      if (hist && hist->GetFillStyle() == 0 && option.Contains("CANDLE")) hollow.push_back(hist);
    }
  }
  vector<Color_t> colors;
  for (TH1* hist : hollow) {
    colors.push_back(hist->GetFillColor());
    hist->SetFillColor(TColor::GetColorTransparent(kWhite, 0.f));
    hist->SetFillStyle(1001);
  }
  return {nullptr, [hollow, colors](void*) {
            for (size_t i = 0; i < hollow.size(); ++i) {
              hollow[i]->SetFillColor(colors[i]);
              hollow[i]->SetFillStyle(0);
            }
          }};
}

//**************************************************************************************************
/**
 * ROOT's bitmap output (png, jpg, gif) draws a character beyond ASCII (ü, Δφ, π⁰) as its bytes, one wrong glyph each (vector formats
 * draw it): each such text drawn on the canvas is reported once per run, pointing to ROOT's # syntax.
 */
//**************************************************************************************************
void PlotManager::OutputWriter::WarnNonAsciiTexts(TVirtualPad* pad)
{
  auto check = [this](const char* text) {
    const bool isAscii = !text || std::all_of(text, text + strlen(text), [](char c) { return static_cast<unsigned char>(c) < 0x80; });
    if (isAscii || !mNonAsciiTexts.insert(text).second) return;
    // only bitmaps have this to say: heard also from a mode after the first of several (pdf,png), whose other messages the first one gave
    logger::mute_scope heard(logger::muted() && !mManager.mFurtherMode);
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

}  // end namespace SciRooPlot

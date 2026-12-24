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

#include "DataReader.h"

#include "SciRooPlot/Logger.h"
#include "SciRooPlot/PanelLayout.h"

#include <ROOT/RCsvDS.hxx>
#include <ROOT/RDFHelpers.hxx>
#include <ROOT/RDataFrame.hxx>
#include <TChain.h>
#include <TChainElement.h>
#include <TClass.h>
#include <TClonesArray.h>
#include <TCollection.h>
#include <TEfficiency.h>
#include <TError.h>
#include <TF1.h>
#include <TF2.h>
#include <TF3.h>
#include <TFile.h>
#include <TFolder.h>
#include <TFriendElement.h>
#include <TGraph2D.h>
#include <TGraphMultiErrors.h>
#include <TH1.h>
#include <THStack.h>
#include <THnBase.h>
#include <TKey.h>
#include <TLeaf.h>
#include <TLeafC.h>
#include <TMD5.h>
#include <TMap.h>
#include <TMultiGraph.h>
#include <TNamed.h>
#include <TProfile.h>
#include <TProfile2D.h>
#include <TROOT.h>
#include <TRefArray.h>
#include <TSystem.h>
#include <TTree.h>
#include <TTreeFormula.h>
#include <TTreeIndex.h>
#include <TUrl.h>
#include <TVirtualIndex.h>

#include <boost/property_tree/info_parser.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstring>
#include <dlfcn.h>
#include <filesystem>
#include <fnmatch.h>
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
#include <stdexcept>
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
#include "DataSum.h"
#include "PlotPainter.h"
#include "Validation.h"
#include "util/HepData.h"
#include "util/Paths.h"
#include "util/PropertyTree.h"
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
using util::has_table_ending;
using util::ignore_root_messages_below;
using util::input_file_name;
using util::is_container;
using util::is_missing_local_file;
using util::is_ntuple;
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
using util::split_input_path;
using util::split_path;
using util::split_string;
using util::str_contains;
using util::str_ends_with;
using util::str_starts_with;
using util::str_upper;

//**************************************************************************************************
/**
 * The data sources of a project (none if the name is empty).
 */
//**************************************************************************************************
PlotManager::DataReader::DataReader(const string& projectName) : mProjectName(projectName), mUserDataFile(UserDataFile(projectName, this)) {}

//**************************************************************************************************
/**
 * Removes the file of the in-memory inputs of a manager without project.
 */
//**************************************************************************************************
PlotManager::DataReader::~DataReader()
{
  std::error_code ec;  // a destructor must not throw (no permission, a vanished folder)
  if (mProjectName.empty()) std::filesystem::remove(mUserDataFile, ec);
}

//**************************************************************************************************
/**
 * Only what the selected plots need is read: the requests of earlier calls and what they could not read are dropped (data read stays
 * buffered).
 */
//**************************************************************************************************
void PlotManager::DataReader::StartRequests()
{
  mDataInfoBuffer.clear();
  ForgetChangedInputs();
}

//**************************************************************************************************
/**
 * The data items requested that are not read yet (data defined in the plots is not read).
 */
//**************************************************************************************************
size_t PlotManager::DataReader::ItemsToRead(set<string>& dataSources) const
{
  size_t nItems{};
  for (const auto& [dataSource, buffer] : mDataBuffer) {
    if (is_user_defined(dataSource)) continue;  // defined in the plots, nothing to read
    for (const auto& [dataName, dataPtr] : buffer) {
      if (IsBuffered(dataSource, dataName)) continue;
      ++nItems;
      dataSources.insert(dataSource);
    }
  }
  return nItems;
}

//**************************************************************************************************
/**
 * The inputs are expanded once per reading (their warnings said once), remote files opened once.
 */
//**************************************************************************************************
void PlotManager::DataReader::StartReading()
{
  mExpandedInputs.clear();
  mWarnedHiddenTrees.clear();
  mRemoteFiles.clear();
}

//**************************************************************************************************
/**
 * Names to suggest from: each upper-cased once, as a whole path and its last part.
 */
//**************************************************************************************************
PlotManager::DataReader::name_candidates_t::name_candidates_t(vector<string> candidates) : names(std::move(candidates))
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
 * The file keeping the in-memory inputs of AddDataSource: UserData.root of the project, without a project a file of this manager in the
 * config path (removed with it); empty without a valid config path.
 */
//**************************************************************************************************
string PlotManager::DataReader::UserDataFile(const string& projectName, const DataReader* reader)
{
  const auto& configPath = Config::Get().Path();
  if (configPath.empty()) return "";
  if (!projectName.empty()) return (Config::Get().ProjectPath(projectName) / "UserData.root").string();
  return (configPath / fmt::format("UserData_{}_{}_{}.root", gSystem->HostName(), gSystem->GetPid(), reinterpret_cast<std::uintptr_t>(reader))).string();
}

//**************************************************************************************************
/**
 * The file this process writes the in-memory inputs to: for a project one of the process in the config path, copied to its UserData.root
 * by SaveDataSources (two runs of the program at the same time each write their own), without a project the manager's file.
 */
//**************************************************************************************************
string PlotManager::DataReader::UserDataProcessFile() const
{
  if (mProjectName.empty() || mUserDataFile.empty()) return mUserDataFile;
  return (Config::Get().Path() / fmt::format("UserData_{}_{}_{}.root", gSystem->HostName(), gSystem->GetPid(), mProjectName)).string();
}

//**************************************************************************************************
/**
 * Whether a data source can be named so (an empty or illegal name is reported).
 */
//**************************************************************************************************
bool PlotManager::DataReader::IsValidDataSourceName(const string& dataSource)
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
 * Defines the inputs of a data source: files, folders within files (file.root:folder), directories or wildcard patterns.
 */
//**************************************************************************************************
void PlotManager::DataReader::AddDataSource(const string& dataSource, const vector<string>& inputs, bool replace)
{
  if (!IsValidDataSourceName(dataSource)) return;
  if (replace) {
    mInputs.erase(dataSource);
    mMergeInputs.erase(dataSource);
  }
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
void PlotManager::DataReader::AddDataSource(const string& dataSource, std::initializer_list<string> inputs, bool replace)
{
  AddDataSource(dataSource, vector<string>(inputs), replace);
}
void PlotManager::DataReader::AddDataSource(const string& dataSource, const string& input, bool replace)
{
  AddDataSource(dataSource, {input}, replace);
}

//**************************************************************************************************
/**
 * Defines the inputs of a data source by objects in memory: they are copied into the user data file, which becomes an input of it.
 */
//**************************************************************************************************
void PlotManager::DataReader::AddDataSource(const string& dataSource, const vector<TObject*>& inputs, bool replace)
{
  if (!IsValidDataSourceName(dataSource)) return;
  if (mUserDataFile.empty()) {
    logger::error("No valid config path; cannot store the objects of data source {}.", dataSource);
    return;
  }
  const string userDataFile = UserDataProcessFile();
  // started fresh once per process: a second PlotManager of the same project keeps the data the first one stored
  static set<string> startedFiles;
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
      if (!str_starts_with(fileName, ownHost)) continue;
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
    set<string> files;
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
                          (is_ntuple(key)) ? "give the file by its path to read an RNTuple" : "only TObjects whose class is known can be added");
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
    if (object) {
      add(object, dir, "");
    } else {
      logger::warning("Data source {}: a ROOT object is null (a name not found by Get?), it is left out.", dataSource);
    }
  }
  file.Close();
  AddDataSource(dataSource, {userDataFile + ":" + dataSource}, replace);
}

void PlotManager::DataReader::AddDataSource(const string& dataSource, TObject* input, bool replace)
{
  AddDataSource(dataSource, vector<TObject*>{input}, replace);
}

//**************************************************************************************************
/**
 * Whether data is merged from all inputs of a data source or read from the first one that holds it.
 */
//**************************************************************************************************
void PlotManager::DataReader::MergeInputs(const string& dataSource, bool merge)
{
  if (!IsValidDataSourceName(dataSource)) return;
  auto [setting, isNew] = mMergeInputs.try_emplace(dataSource, merge);
  if (!isNew && setting->second == merge) return;
  setting->second = merge;
  ForgetBufferedData(dataSource);
}

//**************************************************************************************************
/**
 * Data read from the inputs of a data source (also of its folders, dataSource:folder) is read again by the next GeneratePlots.
 */
//**************************************************************************************************
void PlotManager::DataReader::ForgetBufferedData(const string& dataSource)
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
 * Saves dataSource properties currently defined in the manager to a config file.
 */
//**************************************************************************************************
bool PlotManager::DataReader::SaveDataSources(const optional<string>& file) const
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
    const auto setting = mMergeInputs.find(dataSource);
    if (setting != mMergeInputs.end()) inputsOfDataSource.put("MERGE_INPUTS", setting->second);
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
      logger::error("Could not write the in-memory inputs to {}: {}.", mUserDataFile, ec.message());
      saved = false;
    }
  }
  const auto path = Config::InfoFile(file, mProjectName, Config::Get().DataSourcesFile(mProjectName), "save the data sources");
  return path && Config::WriteInfoFile(*path, dataSourcesTree, "the data sources") && saved;
}

//**************************************************************************************************
/**
 * Loads dataSource properties from config file into manager.
 */
//**************************************************************************************************
void PlotManager::DataReader::LoadDataSources(const optional<string>& file, bool replace)
{
  const auto path = Config::InfoFile(file, mProjectName, Config::Get().DataSourcesFile(mProjectName), "load the data sources");
  if (!path) return;
  ptree dataSourcesTree;
  try {
    using boost::property_tree::read_info;
    read_info(expand_path(*path).value_or(""), dataSourcesTree);
  } catch (const std::exception& e) {
    logger::error("Could not load the data sources: {}.", util::without_final_period(e.what()));
    return;
  }
  for (const auto& [dataSource, inputsTree] : dataSourcesTree) {
    vector<string> inputs;  // as they were added (directories and wildcards are expanded when reading)
    for (const auto& [key, input] : inputsTree) {
      if (key == "INPUT") inputs.push_back(input.get_value<string>());
    }
    AddDataSource(dataSource, inputs, replace);
    if (auto merge = inputsTree.get_optional<bool>("MERGE_INPUTS")) MergeInputs(dataSource, *merge);
  }
}

//**************************************************************************************************
/**
 * Paths of the folders matching a (wildcard) path within a directory, e.g. DF_* (in the order of the file).
 */
//**************************************************************************************************
vector<string> PlotManager::DataReader::MatchFolders(TDirectory* topDir, const string& pattern)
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
 * Resolves the inputs of a data source as added into the list of inputs to be searched (files or folders within files):
 * - files keep the order in which they were added, directories are replaced by the files they contain
 *   (recursively, in alphabetical order since directory iteration order is unspecified),
 * - wildcards (*, ?, [...]) in file paths are expanded to all matching files (alphabetical order),
 * - wildcards in the folder after the file name (file.root:DF_*) are expanded to all matching folders (order in the file).
 * Inputs reached more than once are only kept at their first position.
 * A data source restricted to a folder (dataSource:some/folder) consists of that folder within each root file input of the data source
 * (the folder may contain wildcards as well; tables have no folders and are skipped).
 */
//**************************************************************************************************
vector<string> PlotManager::DataReader::ExpandInputs(const string& dataSource) const
{
  vector<string> inputs;
  const bool isRestricted = (dataSource.find(':') != string::npos);
  auto inputsIt = mInputs.find(BaseSource(dataSource));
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
  // (nullopt for a file that cannot be opened, reported)
  auto expandFolders = [&](const string& fileName, const string& folderPattern) -> optional<vector<string>> {
    shared_ptr<TFile> file = OpenInputOrWarn(fileName, dataSource);
    if (!file) return nullopt;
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
        MatchRemotePaths(path, 0, matches);
        if (matches.empty()) logger::warning("No files match {} (data source {}){}.", filePart, dataSource, (util::connect_grid_for(url)) ? "" : util::grid_failure_reason(url));
        for (const auto& match : matches) {
          addEntry(match + query + folderSuffix, true);
        }
        return;
      }
      if (has_root_ending(path) || has_table_ending(path)) {
        addFile(filePart, folderPart);
        return;
      }
      vector<string> dirFileNames;
      if (!RemoteRootFiles(path, dirFileNames)) {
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

    // a path that exists as written is taken as it is, even with [ ? * in its name (ROOT still reads a ? in it as the start of the options
    // of a URL: the file cannot be opened, see util::open_failure_reason)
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
    if (has_root_ending(filePart) || has_table_ending(entry)) {
      addFile(filePart, folderPart);
      return;
    }
    string path = expand_path(filePart).value_or("");
    std::error_code dirError;
    if (!std::filesystem::is_directory(path, dirError)) {
      logger::warning("Data source entry {} (data source {}) is neither a recognized file type nor an existing directory. Skipping.", entry, dataSource);
      return;
    }
    for (const auto& fileName : LocalDirectoryFiles(path, entry, dataSource)) {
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
 * The ROOT files and tables in a local directory (path, the entry as given), in its subdirectories too, sorted: hidden files and
 * directories and linked directories are left out, directories that cannot be read skipped (each with a warning).
 */
//**************************************************************************************************
vector<string> PlotManager::DataReader::LocalDirectoryFiles(const string& path, const string& entry, const string& dataSource)
{
  // directories that cannot be read are skipped with a warning: their files are missing then (and reported as such where they are needed)
  auto isReadable = [](const std::filesystem::path& dir) { return access(dir.c_str(), R_OK | X_OK) == 0; };
  if (!isReadable(path)) {
    logger::warning("Could not read directory {} (data source {}). Skipping.", entry, dataSource);
    return {};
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
        logger::warning("Could not read directory {} (data source {}). Skipping.", file->path().string(), dataSource);
        file.disable_recursion_pending();
      }
      continue;
    }
    if (has_root_ending(file->path().string()) || has_table_ending(file->path().string())) {
      dirFileNames.push_back(file->path().string());
    }
  }
  // any other error ends the walk (the directory iterator cannot continue after it)
  if (error) logger::warning("Could not read all of directory {} (data source {}): {}.", entry, dataSource, error.message());
  if (dirFileNames.empty()) logger::warning("No ROOT or table files found in directory {} (data source {}).", entry, dataSource);
  std::sort(dirFileNames.begin(), dirFileNames.end());
  return dirFileNames;
}

//**************************************************************************************************
/**
 * The sorted names in a remote directory, listed through ROOT's system plugins (XRootD, AliEn); nullopt if it is none or cannot be listed.
 */
//**************************************************************************************************
optional<vector<string>> PlotManager::DataReader::ListRemoteDirectory(const string& dir)
{
  if (util::is_grid_path(dir)) return util::list_grid_directory(dir);  // JAliEn lists no directories as a file system
  FileStat_t info;
  if (gSystem->GetPathInfo(dir.data(), info) != 0 || !R_ISDIR(info.fMode)) return nullopt;
  void* handle = gSystem->OpenDirectory(dir.data());
  if (!handle) return nullopt;
  vector<string> names;
  while (const char* name = gSystem->GetDirEntry(handle)) {
    if (strcmp(name, ".") != 0 && strcmp(name, "..") != 0) names.emplace_back(name);
  }
  gSystem->FreeDirectory(handle);
  std::sort(names.begin(), names.end());
  return names;
}

//**************************************************************************************************
/**
 * The remote paths matching a pattern level by level as glob does (* and [...]; ? starts the query of a URL); from: where wildcards may start.
 */
//**************************************************************************************************
void PlotManager::DataReader::MatchRemotePaths(const string& pattern, size_t from, vector<string>& matches)
{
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
  for (const auto& name : ListRemoteDirectory(pattern.substr(0, levelStart)).value_or(vector<string>{})) {
    if (fnmatch(level.data(), name.data(), FNM_PERIOD) == 0) MatchRemotePaths(pattern.substr(0, levelStart) + name + pattern.substr(levelEnd), levelStart + name.size(), matches);
  }
}

//**************************************************************************************************
/**
 * The ROOT files below a remote directory, added to files; false if it is none.
 */
//**************************************************************************************************
bool PlotManager::DataReader::RemoteRootFiles(const string& dir, vector<string>& files)
{
  const auto names = ListRemoteDirectory(dir);
  if (!names) return false;
  const string base = str_ends_with(dir, "/") ? dir : dir + "/";
  for (const auto& name : *names) {
    if (has_root_ending(name)) {
      files.push_back(base + name);
    } else {
      RemoteRootFiles(base + name, files);  // a file is no directory: nothing to list
    }
  }
  return true;
}

//**************************************************************************************************
/**
 * The data source a data source restricted to a folder (dataSource:some/folder) is part of; any other data source itself.
 */
//**************************************************************************************************
string PlotManager::DataReader::BaseSource(const string& dataSource)
{
  return dataSource.substr(0, dataSource.find(':'));
}

//**************************************************************************************************
/**
 * The folder searched in an input of a data source: the folder of the input (inputFolder, empty for a whole file), for a data source
 * restricted to a folder (dataSource:some/folder) that folder within it (either may contain wildcards).
 */
//**************************************************************************************************
string PlotManager::DataReader::SearchedFolder(const string& dataSource, const string& inputFolder)
{
  const size_t subFolderPos = dataSource.find(':');
  if (subFolderPos == string::npos) return inputFolder;
  const string subFolder = dataSource.substr(subFolderPos + 1);
  return (inputFolder.empty()) ? subFolder : inputFolder + "/" + subFolder;
}

//**************************************************************************************************
/**
 * The folders searched in an opened input (file and folder, see split_input_path) of a data source: the folder of SearchedFolder, for a
 * data source restricted to folders matching a wildcard path the folders of the file that match it.
 */
//**************************************************************************************************
vector<string> PlotManager::DataReader::SearchedFolders(TDirectory* file, const string& dataSource, const vector<string>& fileNamePath)
{
  const string folderPath = SearchedFolder(dataSource, (fileNamePath.size() > 1) ? fileNamePath[1] : "");
  const bool isRestricted = (dataSource.find(':') != string::npos);
  return (isRestricted && folderPath.find_first_of("*?[") != string::npos) ? MatchFolders(file, folderPath) : vector<string>{folderPath};
}

//**************************************************************************************************
/**
 * Whether a data source is defined (for one restricted to a folder: dataSource:some/folder, the data source it is part of).
 * The data sources of functions and points defined in the plots (AddFunction, AddPoints) always are.
 */
//**************************************************************************************************
bool PlotManager::DataReader::IsDataSourceDefined(const string& dataSource) const
{
  if (is_user_defined(dataSource)) return true;
  return mInputs.find(BaseSource(dataSource)) != mInputs.end();
}

//**************************************************************************************************
/**
 * How data is referred to in messages: dataSource:name, or dataSource:folder/name for a data source restricted to a folder.
 */
//**************************************************************************************************
string PlotManager::DataReader::DataLocation(const string& dataSource, const string& name)
{
  return dataSource + ((dataSource.find(':') == string::npos) ? ":" : "/") + name;
}

//**************************************************************************************************
/**
 * Data sources whose input files were rewritten (or removed) since they were read are read again (one stat per input file;
 * files added since to a directory or wildcard input are not noticed); the data they could not read before is dropped.
 */
//**************************************************************************************************
void PlotManager::DataReader::ForgetChangedInputs()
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
    logger::log("Inputs of data source {} changed since they were read: they are read again where a plot needs them.", dataSource);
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
void PlotManager::DataReader::RequestData(const string& dataSource, const string& name)
{
  mDataBuffer[dataSource][name];
}
void PlotManager::DataReader::RequestData(const string& dataSource, const string& name, const Plot::Pad::Data::data_info_t& info)
{
  mDataBuffer[dataSource][name];
  auto& dataInfos = mDataInfoBuffer[dataSource][name];
  const string nameSuffix = info.GetNameSuffix();
  auto known = std::find_if(dataInfos.begin(), dataInfos.end(), [&](const auto& dataInfo) { return dataInfo.GetNameSuffix() == nameSuffix; });
  if (known == dataInfos.end()) dataInfos.push_back(info);
}

//**************************************************************************************************
/**
 * Whether a data source to read or one of the trees joined to its data has a remote input.
 */
//**************************************************************************************************
bool PlotManager::DataReader::ReadsRemoteInputs(const set<string>& sourcesToRead) const
{
  auto isRemoteSource = [this](const string& dataSource) {
    auto inputs = mInputs.find(BaseSource(dataSource));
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
size_t PlotManager::DataReader::ExpandInputsToRead(const set<string>& sourcesToRead)
{
  size_t nInputs{};
  for (const auto& dataSource : sourcesToRead) {
    // data sources restricted to a folder are read together with the data source they are part of
    const string baseSource = BaseSource(dataSource);
    if (mExpandedInputs.find(baseSource) != mExpandedInputs.end()) continue;
    nInputs += (mExpandedInputs[baseSource] = ExpandInputs(baseSource)).size();
    // UserData.root holds the in-memory inputs of all data sources: AddDataSource already makes their data be read again
    auto& times = mInputTimes[baseSource];
    for (const auto& input : mExpandedInputs[baseSource]) {
      NoteInputTime(times, split_input_path(expand_path(input).value_or(""))[0]);
    }
  }
  return nInputs;
}

//**************************************************************************************************
/**
 * The data source a file is an input of (empty: none), for the modes writing ROOT files: they do not write over it. Files a folder or
 * wildcard given as input finds do not count: those may be plots of an earlier run.
 */
//**************************************************************************************************
string PlotManager::DataReader::SourceWithInput(const string& path) const
{
  std::error_code ec;
  if (!std::filesystem::is_regular_file(path, ec)) return "";
  for (const auto& [dataSource, inputs] : mInputs) {
    for (const auto& input : inputs) {
      if (is_remote(input)) continue;
      string unsetVariable;  // no word about it: this data source may not be needed
      const string file = split_input_path(expand_path(input, &unsetVariable).value_or(""))[0];
      if (std::filesystem::is_regular_file(file, ec) && std::filesystem::equivalent(file, path, ec)) return dataSource;
    }
  }
  return "";
}

//**************************************************************************************************
/**
 * Notes the time an input file of a data source was written, to notice it rewritten: only for a local file other than the user data.
 */
//**************************************************************************************************
void PlotManager::DataReader::NoteInputTime(map<string, std::filesystem::file_time_type>& times, const string& fileName) const
{
  std::error_code timeError;
  const auto time = std::filesystem::last_write_time(fileName, timeError);
  if (!timeError && !is_remote(fileName) && fileName != mUserDataFile && fileName != UserDataProcessFile()) times[fileName] = time;
}

//**************************************************************************************************
/**
 * Why data that could not be read is missing, for the report of a plot that could not be created (empty if no reason is known).
 */
//**************************************************************************************************
string PlotManager::DataReader::MissingReason(const string& dataSource, const string& name) const
{
  if (!IsDataSourceDefined(dataSource)) {
    // AddDataSource refused such a name: another data source like it is not what was meant
    if (auto illegal = find_illegal_name_char(BaseSource(dataSource))) return fmt::format(" (data source not defined: its name contains illegal character '{}')", *illegal);
    vector<string> sources;
    for (const auto& [source, inputs] : mInputs)
      sources.push_back(source);
    const auto similar = SimilarNames(BaseSource(dataSource), name_candidates_t(std::move(sources)));
    return (similar.empty()) ? " (data source not defined)" : " (data source not defined; did you mean " + join_strings(similar, ", ") + "?)";
  }
  if (auto it = mNotFoundData.find(dataSource); it != mNotFoundData.end() && it->second.count(name)) {
    // data named after a file that is not there: the name is not the mistake
    if (auto inputs = mExpandedInputs.find(BaseSource(dataSource)); inputs != mExpandedInputs.end()) {
      for (const auto& input : inputs->second) {
        std::error_code ec;
        const string fileName = split_input_path(expand_path(input).value_or(""))[0];
        if (!fileName.empty() && is_missing_local_file(fileName, ec)) return fmt::format(" (not found in the inputs of {}: file {} does not exist)", dataSource, fileName);
      }
    }
    string suggestion;
    if (auto similar = mSimilarNames.find(dataSource); similar != mSimilarNames.end()) {
      if (auto names = similar->second.find(name); names != similar->second.end()) {
        const bool isFolder = str_contains("/" + names->second.front(), "/" + name + "/");
        suggestion = (isFolder) ? fmt::format("; {} is a folder or list there, holding {}", name, join_strings(names->second, ", ")) : "; did you mean " + join_strings(names->second, ", ") + "?";
      }
    }
    return " (not found in the inputs of " + dataSource + suggestion + ")";
  }
  return "";
}

//**************************************************************************************************
/**
 * Whether data is already read (in this or a previous GeneratePlots() call). The results of tree and table requests are
 * stored under the name with the suffix of the request, while the entry of the name itself stays empty.
 */
//**************************************************************************************************
bool PlotManager::DataReader::IsBuffered(const string& dataSource, const string& name) const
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
void PlotManager::DataReader::FillBuffer()
{
  // data sources restricted to a folder (dataSource:some/folder) are read in the same pass as the data source they are part of,
  // so each input file is opened only once
  mNotFoundData.clear();
  mSimilarNames.clear();
  mHiddenDirectories.clear();
  mInOtherFolders.clear();
  map<string, vector<string>> sourceGroups;  // data source -> requested data sources that are part of it (itself or restricted to a folder)
  for (const auto& [dataSource, buffer] : mDataBuffer) {
    sourceGroups[BaseSource(dataSource)].push_back(dataSource);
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
void PlotManager::DataReader::ReadSourceGroup(const string& baseSource, const vector<string>& dataSources)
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
  mNoTrees.clear();
  mFound.clear();
  mSearchedInputs.clear();
  map<string, vector<string>> mergedTables;  // name -> the tables of that name, for data merged from all inputs
  // whether data found before is still looked for in further inputs
  auto isIncomplete = [&](const string& dataSource) {
    auto found = mFound.find(dataSource);
    return MergesInputs(dataSource) && found != mFound.end() && std::any_of(found->second.begin(), found->second.end(), [&](const auto& entry) { return !entry.second.isComplete; });
  };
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
    if (allFound() && mergedTables.empty() && std::none_of(dataSources.begin(), dataSources.end(), isIncomplete)) break;
    string input = expand_path(inputRaw).value_or("");
    if (has_table_ending(input)) {
      // tables have no folders: only part of the data source itself, and only read if requested
      // (a directory source also contains tables nobody asked for, or text files that are no tables at all)
      const string name = std::filesystem::path(input).stem().string();
      const auto table = mergedTables.find(name);
      if (table != mergedTables.end()) table->second.push_back(input);
      if (auto it = requiredData.find(baseSource); it != requiredData.end()) {
        if (auto wantedIt = it->second.find(""); wantedIt != it->second.end()) {
          set<string>& wantedNames = wantedIt->second;
          if (wantedNames.erase(name)) {
            if (MergesInputs(baseSource)) {
              mergedTables[name].push_back(input);
            } else {
              ReadTableData({input}, name, baseSource);
            }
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
      openFile.file = OpenInputOrWarn(fileName, baseSource);
      if (!openFile.file) continue;
      openFile.name = fileName;
    }
    TFile& inputFile = *openFile.file;
    read_cache_t& readCache = openFile.readCache;

    for (auto& [dataSource, required] : requiredData) {
      if (required.empty() && !isIncomplete(dataSource)) continue;
      const bool isRestricted = (dataSource.find(':') != string::npos);
      for (const auto& folderPath : SearchedFolders(&inputFile, dataSource, fileNamePath)) {
        mIsFolderInput = !folderPath.empty();
        mInputFile = fileName;
        TObject* folder = &inputFile;
        auto& found = mFound[dataSource];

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

        mSearchedInputs[dataSource].push_back((folderPath.empty()) ? fileName : fileName + ":" + folderPath);
        // data found in an input before: looked for at the same path only
        for (auto& [name, first] : found) {
          if (first.isComplete || !MergesInputs(dataSource)) continue;
          const string leaf = split_path(name).second;
          if (TObject* subfolder = FindSubDirectory(folder, first.folders, readCache)) {
            mSearchedFolder = subfolder;
            mAddsToFound = true;
            auto addGuard = make_scope_guard([this]() { mAddsToFound = false; });
            set<string> names{leaf};
            ReadData(subfolder, names, name.substr(0, name.size() - leaf.size()), ":" + dataSource, dataSource, readCache);
          }
        }

        vector<string> emptySubDirs;
        for (auto& [pathStr, names] : required) {
          if (TObject* subfolder = FindSubDirectory(folder, path_levels(pathStr), readCache)) {
            // recursively traverse the file and look for input files
            string prefix = (pathStr.empty()) ? "" : pathStr + "/";
            string suffix = ":" + dataSource;
            mSearchedFolder = subfolder;
            mFoldersOnPath = path_levels(pathStr);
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
          const auto& treeInput = treeInputs.back();
          if (treeInputs.size() > 1 || treeInput.file != fileName || treeInput.isFolderInput || treeInput.isRNTuple || treeName.find('/') != string::npos) continue;
          const auto [treeDir, treeLeaf] = split_path(treeInput.treePath);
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
      }
    }
  }
  for (const auto& [name, tables] : mergedTables) {
    ReadTableData(tables, name, baseSource);
  }
  for (const auto& dataSource : dataSources) {
    ReportInputs(dataSource);
  }
  for (const auto& dataSource : dataSources) {
    const auto names = mInOtherFolders.find(dataSource);
    if (names == mInOtherFolders.end()) continue;
    const auto& [name, found] = *names->second.begin();
    constexpr size_t kMaxListed = 5;
    const vector<string> listed(found.begin(), found.begin() + std::min(found.size(), kMaxListed));
    const string more = (names->second.size() > 1) ? fmt::format(" (likewise {})", plural(names->second.size() - 1, "other name")) : "";
    logger::warning("{} of data source {} is in several folders: {}{}. The first is taken{}; ask for the one meant by its path.", name, dataSource, util::join_strings(listed, ", "), (found.size() > kMaxListed) ? " and more" : "", more);
  }
  ChainTrees(requiredData);
  bool notFound{};
  for (const auto& [dataSource, required] : requiredData) {
    for (const auto& [path, names] : required) {
      for (const auto& name : names) {
        const string fullName = (path.empty()) ? name : path + "/" + name;
        if (auto noTree = mNoTrees[dataSource].find(fullName); noTree != mNoTrees[dataSource].end()) {
          ReportNoTree(dataSource, fullName, noTree->second);
          continue;
        }
        mNotFoundData[dataSource].insert(fullName);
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
void PlotManager::DataReader::FindSimilarNames(const string& baseSource, const vector<string>& dataSources)
{
  constexpr size_t kMaxNames = 100000;
  // the inputs were read before: what cannot be opened or looked into has been reported
  auto quiet = ignore_root_messages_below(kFatal);
  logger::mute_scope muted;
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
            if (is_ntuple(key)) names.push_back(path);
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
      if (has_table_ending(input)) {
        if (dataSource == baseSource) names.push_back(std::filesystem::path(input).stem().string());
        continue;
      }
      // the inputs as they were read: a remote one is opened once per reading, a missing one not tried again
      const auto fileNamePath = split_input_path(input);
      std::error_code existsError;
      if (!is_root_input(fileNamePath[0]) || is_missing_local_file(fileNamePath[0], existsError)) continue;
      auto file = OpenInput(fileNamePath[0]);
      if (!file || file->IsZombie()) continue;
      read_cache_t readCache;  // lists and folders on the way to the folder searched
      for (const auto& folder : SearchedFolders(file.get(), dataSource, fileNamePath)) {
        TObject* searched = (folder.empty()) ? file.get() : FindSubDirectory(file.get(), path_levels(folder), readCache);
        if (searched) collect(searched, "", 0);
      }
    }
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    // the name of a folder or list (a THStack, a TMultiGraph, ...): the first data in it is what can be drawn
    map<string, vector<string>> held;
    for (const auto& name : notFound->second) {
      for (size_t i = 0; i < names.size() && held[name].size() < 3; ++i) {
        if (str_contains("/" + names[i], "/" + name + "/")) held[name].push_back(names[i]);
      }
    }
    const name_candidates_t candidates(std::move(names));
    for (const auto& name : notFound->second) {
      auto similar = (held[name].empty()) ? SimilarNames(name, candidates) : held[name];
      if (!similar.empty()) mSimilarNames[dataSource][name] = std::move(similar);
    }
  }
}

//**************************************************************************************************
/**
 * The candidates like a name that was not found, best first and at most three: the same name in other case, the same name in another
 * folder, then names a few typos away (case ignored; one for names of up to 4 characters, two up to 10, else three); among equally good
 * ones those whose whole path is closer (e.g. in the same folder) first.
 */
//**************************************************************************************************
vector<string> PlotManager::DataReader::SimilarNames(const string& wanted, const name_candidates_t& candidates)
{
  const string wantedUpper = str_upper(wanted);
  const string wantedLeaf = str_upper(split_path(wanted).second);
  const size_t allowed = (wantedLeaf.size() <= 4) ? 1 : ((wantedLeaf.size() <= 10) ? 2 : 3);
  // at least as many typos as the lengths differ: most names are left out without comparing them
  auto apart = [allowed](const string& a, const string& b) { return std::max(a.size(), b.size()) - std::min(a.size(), b.size()) > allowed; };
  vector<tuple<size_t, size_t, string>> ranked;  // how alike, distance of the whole paths, the name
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
void PlotManager::DataReader::MakeUserData(const string& dataSource, const string& dataName, std::unique_ptr<TObject>& dataPtr)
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
          logger::error("Could not read the points {}: {}.", dataName, util::without_final_period(e.what()));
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
  const string formulaError = (isLambda) ? "" : util::formula_error(dataName);
  {
    auto quiet = ignore_root_messages_below(kFatal);
    if (!formulaError.empty()) {
      isValid = false;
    } else if (isLambda) {
      isValid = TFormula("tmp", dataName.data(), dim, 0, false).IsValid();
    } else {
      TFormula formula("tmp", dataName.data(), false);
      isValid = formula.IsValid();
      dim = formula.GetNdim();
      nParameters = formula.GetNpar();
    }
  }
  if (!isValid) {
    logger::error("'{}' is not a valid function expression{}.", dataName, (formulaError.empty()) ? "" : ": " + formulaError);
    return;
  }
  if (const string pitfall = (isLambda) ? "" : util::expression_pitfall(dataName); !pitfall.empty()) {
    logger::warning("Function '{}' may not mean what it says: {}.", dataName, pitfall);
  }
  // parameters ([0], [a], or those of predefined functions like gaus and pol2) cannot be set and would all be 0
  if (nParameters > 0) {
    logger::error("Function '{}' uses parameters, which cannot be set: write their values into the function.", dataName);
    return;
  }
  // the lambda constructors of ROOT take the number of parameters and dimensions
  constexpr int32_t nPar = 0;
  if (dim <= 1) {
    // a constant ROOT knows by name (pi, e): in the formula of a function of the same name ROOT takes it for that function, without end
    static const std::regex word(R"(\s*[A-Za-z_]\w*\s*)");
    const bool isConstant = (dim == 0 && std::regex_match(dataName, word));
    const string formula = (isConstant) ? fmt::format("{:.17g}", TFormula("tmp", dataName.data(), false).Eval(0.)) : dataName;
    auto* func = (isLambda) ? new TF1(dataName.data(), dataName.data(), 0., 1., nPar, 1) : new TF1(dataName.data(), formula.data());
    func->SetTitle(dataName.data());
    func->SetNpx(1000);  // drawn across the whole frame, where ROOT's default of 100 points looks angular
    dataPtr.reset(func);
  } else if (dim == 2) {
    dataPtr.reset((isLambda) ? new TF2(dataName.data(), dataName.data(), 0., 1., 0., 1., nPar, 2) : new TF2(dataName.data(), dataName.data()));
  } else if (dim == 3) {
    dataPtr.reset((isLambda) ? new TF3(dataName.data(), dataName.data(), 0., 1., 0., 1., 0., 1., nPar, 3) : new TF3(dataName.data(), dataName.data()));
  } else {
    logger::error("Could not create function {}.", dataName);
  }
}

//**************************************************************************************************
/**
 * Reads the trees and RNTuples found in the inputs of a data source (mTreeInputs), each over all inputs that contain it, and forgets
 * where they were found.
 */
//**************************************************************************************************
void PlotManager::DataReader::ChainTrees(required_data_t& requiredData)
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
          ProcessDataRequests("tree", dataSource, treeName, ":" + dataSource, [ntuplePath, files]() { return std::make_unique<ROOT::RDataFrame>(ntuplePath, files); }, nullptr, describeInputs(treeInputs), joins, {}, InputsState(treeInputs));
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
            auto& times = mInputTimes[BaseSource(dataSource)];
            for (const auto& fileName : joinedFiles) {
              NoteInputTime(times, fileName);
            }
          }
          if (!isJoined) break;
        }
        if (!isJoined) continue;
        // an input whose tree has no rows is read as such, as without joins (ROOT warns for it when the chain of a joined tree is split
        // up for the threads of the event loop)
        auto noEmptyTreeWarning = filter_root_messages([](Int_t, Bool_t, const char* location, const char* msg) {
          return TString(location) == "TChain::AddFile" && str_starts_with(msg, "Adding tree with no entries");
        });
        ProcessDataRequests("tree", dataSource, treeName, ":" + dataSource, [chain, joinedChains]() { return std::make_unique<ROOT::RDataFrame>(*chain); /* joinedChains: keeps the joined trees alive */ }, chain.get(), describeInputs(treeInputs), joins, joinMatches, (joins.empty() && !HasFriends(*chain)) ? InputsState(treeInputs) : "");
      }
    }
  }
  mTreeInputs.clear();
}

//**************************************************************************************************
/**
 * Clears the data loaded for plots of previous GeneratePlots() calls.
 */
//**************************************************************************************************
void PlotManager::DataReader::ClearDataBuffer()
{
  mDataBuffer.clear();
  mDataInfoBuffer.clear();
  mInputTimes.clear();
}

//**************************************************************************************************
/**
 * Deletes a list or folder read from a file with everything in it. Each object is deleted exactly once, also if it is in several lists
 * (ROOT restores objects shared by several lists as shared), independent of the ownership settings of the collections.
 */
//**************************************************************************************************
void PlotManager::DataReader::container_deleter_t::operator()(TObject* container) const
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
 * Reports the requests that need a tree or table where the data of their name is something else.
 */
//**************************************************************************************************
void PlotManager::DataReader::ReportNoTree(const string& dataSource, const string& name, const string& className) const
{
  const auto startsWith = [&](std::initializer_list<const char*> starts) { return std::any_of(starts.begin(), starts.end(), [&](const char* start) { return str_starts_with(className, start); }); };
  const string advice = (startsWith({"TH2", "TH3", "THn", "TProfile2D", "TProfile3D"})) ? " (of a histogram: ProjectX(), ProjectY(), ProfileX() ...)" : (startsWith({"TH1", "TProfile", "TGraph"}) ? " (it is drawn without them)" : "");
  for (const auto& info : mDataInfoBuffer.at(dataSource).at(name)) {
    if (info.dataDims.empty()) continue;
    logger::error("Cannot read {} ({}): it is a {}, Project1D(), Profile1D(), Scatter() and Efficiency1D() apply to trees and tables only{}.", DataLocation(dataSource, name), info.GetDescription(), className, advice);
  }
}

//**************************************************************************************************
/**
 * Whether data is merged from all inputs of a data source rather than read from the first one that holds it.
 */
//**************************************************************************************************
bool PlotManager::DataReader::MergesInputs(const string& dataSource) const
{
  auto setting = mMergeInputs.find(BaseSource(dataSource));
  return setting != mMergeInputs.end() && setting->second;
}

//**************************************************************************************************
/**
 * Notes that the input currently read holds the data, the first time with its path in it: further inputs are searched at that path only.
 */
//**************************************************************************************************
void PlotManager::DataReader::NoteFound(const string& dataSource, const string& name)
{
  auto [found, isNew] = mFound[dataSource].try_emplace(name);
  if (isNew) found->second.folders = mFoldersOnPath;
  found->second.places.push_back(mSearchedInputs[dataSource].size() - 1);
}

//**************************************************************************************************
/**
 * Adds data of the input currently read to that of the inputs before it (reported if it cannot be added: the data is then missing).
 */
//**************************************************************************************************
void PlotManager::DataReader::AddToFound(const string& dataSource, const string& name, TObject& further)
{
  auto& sum = mDataBuffer[dataSource][name];
  const string storedName = sum->GetName();
  if (auto reason = add_data(sum, further)) {
    CannotMerge(dataSource, name, *reason);
    return;
  }
  static_cast<TNamed*>(sum.get())->SetName(storedName.data());
  NoteFound(dataSource, name);
}
void PlotManager::DataReader::CannotMerge(const string& dataSource, const string& name, const string& reason)
{
  auto& found = mFound[dataSource][name];
  const auto& inputs = mSearchedInputs[dataSource];
  logger::error("Cannot merge {} from all inputs: in {} {} (first found in {}).", DataLocation(dataSource, name), inputs.back(), reason, inputs[found.places.front()]);
  found.isComplete = true;
  mDataBuffer[dataSource][name].reset(nullptr);
}

void PlotManager::DataReader::ReportTreeInList(const string& dataSource, const string& name)
{
  mFound[dataSource][name].isComplete = true;
  logger::warning("Cannot merge tree {} (data source {}) from all inputs: a tree stored in a list cannot be chained; it is read from {}.", name, dataSource,
                  (mTreeInputs[dataSource].count(name)) ? "the inputs holding it outside of a list" : "the first input holding it");
}

//**************************************************************************************************
/**
 * Says which data merged from several inputs of a data source others do not hold (data in one of them only is meant to be there).
 */
//**************************************************************************************************
void PlotManager::DataReader::ReportInputs(const string& dataSource) const
{
  auto foundIt = mFound.find(dataSource);
  if (foundIt == mFound.end() || foundIt->second.empty()) return;
  constexpr size_t kMaxListed = 3;
  const auto& inputs = mSearchedInputs.at(dataSource);
  vector<string> descriptions;
  size_t nIncomplete{};
  for (const auto& [name, found] : foundIt->second) {
    if (found.isComplete || !MergesInputs(dataSource) || found.places.size() == 1 || found.places.size() == inputs.size()) continue;
    if (++nIncomplete > kMaxListed) continue;
    size_t missing{};  // the first input without it
    while (missing < found.places.size() && found.places[missing] == missing)
      ++missing;
    descriptions.push_back(fmt::format("{} in {} of {} (not in {}{})", name, found.places.size(), plural(inputs.size(), "input"), inputs[missing], (inputs.size() - found.places.size() > 1) ? ", ..." : ""));
  }
  if (nIncomplete) logger::info("Data source {}: found {}{}.", dataSource, join_strings(descriptions, ", "), (nIncomplete > kMaxListed) ? fmt::format(" and {}", plural(nIncomplete - kMaxListed, "other name")) : "");
}

//**************************************************************************************************
/**
 * Recursively reads data from a directory, folder or collection and adds it to the data buffer. Found dataNames are removed from the set.
 * The first match is the one in the current level; deeper levels are searched only for names not found there.
 * Nothing is taken out of the containers searched (data is read from a file key or copied), so they can be searched again for other names.
 * Lists and folders read from the file are deleted after searching them, unless they are in readCache (then they live as long as the input file).
 */
//**************************************************************************************************
void PlotManager::DataReader::ReadData(TObject* folder, set<string>& dataNames, const string& prefix, const string& suffix, const string& dataSource, read_cache_t& readCache)
{
  // store data found (owned: read from a file key, otherwise it belongs to an in-memory container and is copied)
  auto store = [&](TObject* obj, const string& dataName, bool isOwned) {
    dataNames.erase(dataName);
    const string fullName = prefix + dataName;
    if (auto* tree = dynamic_cast<TTree*>(obj)) {
      if (mAddsToFound && mDataBuffer[dataSource][fullName]) {
        AddToFound(dataSource, fullName, *tree);
        if (isOwned) delete tree;
        return;
      }
      mDataBuffer[dataSource][fullName].reset(nullptr);
      if (mAddsToFound) {
        ReportTreeInList(dataSource, fullName);
      } else {
        NoteFound(dataSource, fullName);
        // trees in lists live in memory only, which RDataFrame can process only single-threaded
        auto mtGuard = disable_implicit_mt();
        ProcessDataRequests("tree", dataSource, fullName, suffix, [tree]() { return std::make_unique<ROOT::RDataFrame>(*tree); }, tree);
      }
      if (isOwned) delete tree;
      return;
    }
    // requests (Project, Profile, Scatter, Efficiency) need a tree or table: another object of that name is passed over if nothing else is
    // asked of the name (reported if no input holds a tree or table)
    auto infos = mDataInfoBuffer[dataSource].find(fullName);
    if (infos != mDataInfoBuffer[dataSource].end() && !infos->second.empty()) {
      const bool isRequestedOnly = std::none_of(infos->second.begin(), infos->second.end(), [](const auto& info) { return info.dataDims.empty(); });
      if (isRequestedOnly) {
        mNoTrees[dataSource].emplace(fullName, obj->ClassName());
        dataNames.insert(dataName);
        if (isOwned) delete obj;
        return;
      }
      if (!mAddsToFound) ReportNoTree(dataSource, fullName, obj->ClassName());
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
    if (mAddsToFound) {
      if (mDataBuffer[dataSource][fullName]) AddToFound(dataSource, fullName, *obj);
      delete obj;
      return;
    }
    static_cast<TNamed*>(obj)->SetName((fullName + suffix).data());
    mDataBuffer[dataSource][fullName].reset(obj);
    NoteFound(dataSource, fullName);
    // graphs and functions cannot be added: those of the first input are taken
    mFound[dataSource][fullName].isComplete = !(obj->InheritsFrom(TH1::Class()) || obj->InheritsFrom(THnBase::Class()) || obj->InheritsFrom(TEfficiency::Class()));
  };

  if (auto* directory = dynamic_cast<TDirectory*>(folder)) {
    vector<string> foundHere;
    auto warnGuard = make_scope_guard([&]() {
      if (directory != mSearchedFolder && !foundHere.empty()) NoteOtherFolders(directory, foundHere, prefix, dataSource);
    });
    for (bool traverse : {false, true}) {
      if (traverse && mAddsToFound) break;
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
          mFoldersOnPath.push_back(name);
          auto pathGuard = make_scope_guard([this]() { mFoldersOnPath.pop_back(); });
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
        const bool isRNTuple = is_ntuple(key);
        if (!keyClass && !isRNTuple) {
          logger::warning("Skipping {} (data source {}): unknown or unsupported class {}.", name, dataSource, key->GetClassName());
          continue;
        }
        if (isRNTuple || (keyClass->InheritsFrom(TTree::Class()) && !keyClass->InheritsFrom(TChain::Class()))) {
          // trees stored in files are processed once all inputs are searched, chained where the inputs are merged
          dataNames.erase(name);
          if (mAddsToFound && mDataBuffer[dataSource][prefix + name]) {
            CannotMerge(dataSource, prefix + name, fmt::format("it is a {} instead of a {}", key->GetClassName(), mDataBuffer[dataSource][prefix + name]->ClassName()));
            continue;
          }
          if (mAddsToFound && !mTreeInputs[dataSource].count(prefix + name)) {  // that of the first input is in a list
            ReportTreeInList(dataSource, prefix + name);
            continue;
          }
          NoteFound(dataSource, prefix + name);
          mDataBuffer[dataSource][prefix + name].reset(nullptr);
          string dirPath = directory->GetPath();  // file.root:/some/folder
          dirPath.erase(0, strlen(directory->GetFile()->GetPath()));
          mTreeInputs[dataSource][prefix + name].push_back({mInputFile, (dirPath.empty() ? "" : dirPath + "/") + name, mIsFolderInput, isRNTuple});
          continue;
        }
        if (TObject* obj = key->ReadObj()) {
          store(obj, name, true);
          if (!dataNames.count(name)) foundHere.push_back(name);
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
      if (traverse && mAddsToFound) break;
      for_each_item(folder, [&](const string& name, TObject* obj) {
        if (traverse && is_container(obj->IsA())) {
          mFoldersOnPath.push_back(name);
          auto pathGuard = make_scope_guard([this]() { mFoldersOnPath.pop_back(); });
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
 * Notes data asked for by its name alone and found in a folder while another folder holds data of that name at the same place too (data/hPt
 * and mc/hPt, or data/spectra/hPt and mc/spectra/hPt): the first one is taken, warned about once the data source is read. Looks into the
 * directories beside those on the way to the data, no more than 100 of them.
 */
//**************************************************************************************************
void PlotManager::DataReader::NoteOtherFolders(TDirectory* directory, const vector<string>& names, const string& prefix, const string& dataSource)
{
  constexpr size_t kMaxFolders = 100;
  constexpr size_t kMaxListed = 5;
  size_t nSearched{};
  string below;  // the path from the folder with the neighbours down to the data
  for (TDirectory* level = directory; level != mSearchedFolder && level->GetMotherDir() && nSearched < kMaxFolders; level = level->GetMotherDir()) {
    TDirectory* parent = level->GetMotherDir();
    string above = prefix;  // the path from the folder searched to the neighbours
    for (TDirectory* folder = parent; folder != mSearchedFolder && folder->GetMotherDir(); folder = folder->GetMotherDir())
      above.insert(prefix.size(), string(folder->GetName()) + "/");
    for (const auto& name : names) {
      vector<string> found{above + level->GetName() + "/" + below + name};
      set<string> visited{level->GetName()};
      nSearched = 0;
      for (auto* key : TRangeDynCast<TKey>(parent->GetListOfKeys())) {
        if (nSearched >= kMaxFolders || found.size() > kMaxListed) break;
        if (!key || !key_inherits(key, TDirectory::Class()) || !visited.insert(key->GetName()).second) continue;
        ++nSearched;
        TDirectory* other = open_directory(parent, key);
        if (other && !below.empty()) other = other->GetDirectory(below.substr(0, below.size() - 1).data());
        auto* otherKey = (other) ? other->GetKey(name.data()) : nullptr;
        if (otherKey && !is_container(readable_class(otherKey))) found.push_back(above + key->GetName() + "/" + below + name);
      }
      if (found.size() > 1) mInOtherFolders[dataSource].try_emplace(prefix + name, std::move(found));
    }
    below.insert(0, string(level->GetName()) + "/");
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
bool PlotManager::DataReader::PrepareInput(TObject*& obj, const string& location)
{
  // entries a histogram still holds in its buffer (automatic range, SetBuffer) are filled now: ROOT fills them when the contents are first
  // read, which may be after its axes were read or scaled
  if (auto* hist = dynamic_cast<TH1*>(obj)) hist->BufferEmpty(1);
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
 * Reads a table, or the rows of several with the same columns one after the other (how: util::open_table).
 */
//**************************************************************************************************
void PlotManager::DataReader::ReadTableData(const vector<string>& inputFileNames, const string& name, const string& dataSource)
{
  const auto table = util::open_table(inputFileNames);
  if (!table) return;
  ProcessDataRequests("table", dataSource, name, ":" + dataSource, [&]() { return std::make_unique<ROOT::RDataFrame>(ROOT::RDF::FromCSV(table->fileName, table->options)); }, nullptr, (inputFileNames.size() > 1) ? plural(inputFileNames.size(), "file") : "");
}

//**************************************************************************************************
/**
 * Finds the directory, folder or collection at the path below folder (folder itself for an empty path).
 * Nothing is taken out of the structure, so further paths can be looked up in it. Directories belong to their file,
 * lists and folders read from file keys are kept in readCache (shared by all paths into them while the file is read).
 */
//**************************************************************************************************
TObject* PlotManager::DataReader::FindSubDirectory(TObject* folder, const vector<string>& subDirs, read_cache_t& readCache)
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
void PlotManager::DataReader::WarnHiddenDirectory(TDirectory* directory, const string& name)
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
 * Warns (once per GeneratePlots call) that a tree of a whole file is read only from the first of the folders holding it (folders: that one
 * first, then the others beside it; inFolder: the path of the folder they are in, with a trailing '/').
 */
//**************************************************************************************************
void PlotManager::DataReader::WarnTreeInOtherFolders(const string& dataSource, const string& fileName, const string& treeName, const string& inFolder, const vector<string>& folders)
{
  if (folders.size() < 2 || !mWarnedHiddenTrees.insert(dataSource + "\n" + fileName + "\n" + treeName).second) return;
  // the folders to name instead: the common start of their names and a wildcard (DF_*)
  string common = folders[0];
  for (const auto& folder : folders) {
    common.resize(std::mismatch(common.begin(), common.end(), folder.begin(), folder.end()).first - common.begin());
  }
  logger::warning("Tree {} is in {} folders of {} ({}, {}{}): only the one in {} is read (data source {}). To read all of them, give the folders in the data source, e.g. {}:{}{}*{}.",
                  treeName, folders.size(), fileName, folders[0], folders[1], (folders.size() > 2) ? ", ..." : "", folders[0], dataSource, fileName, inFolder, common, (MergesInputs(dataSource)) ? "" : ", and merge them: AddDataSource(...).MergeInputs()");
}

//**************************************************************************************************
/**
 * Finds a tree in the inputs of a data source (the same way as when reading the data source).
 */
//**************************************************************************************************
vector<PlotManager::DataReader::tree_input_t> PlotManager::DataReader::FindTreeInputs(const string& dataSource, const string& treeName)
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
  optional<string> foundPath;  // the folder below the input the tree was first found in
  for (const auto& inputRaw : expandedIt->second) {
    const auto fileNamePath = split_input_path(expand_path(inputRaw).value_or(""));
    const string& fileName = fileNamePath[0];
    std::error_code existsError;
    if (!is_root_input(fileName) || is_missing_local_file(fileName, existsError)) continue;
    auto file = OpenInput(fileName);
    if (!file || file->IsZombie()) continue;
    TDirectory* dir = file.get();
    if (fileNamePath.size() > 1) dir = subDirectory(dir, fileNamePath[1]);
    // as when reading: searched for below the path given, in further inputs only at the path it was first found at
    if (dir && !foundPath.value_or(path).empty()) dir = subDirectory(dir, foundPath.value_or(path));
    if (!dir) continue;
    siblings.clear();
    if (foundPath) {
      auto* key = dir->GetKey(name.data());
      if (key && key_inherits(key, TTree::Class())) treeInputs.push_back({fileName, ((fileNamePath.size() > 1) ? fileNamePath[1] + "/" : "") + ((foundPath->empty()) ? "" : *foundPath + "/") + name, fileNamePath.size() > 1, false});
      continue;
    }
    if (auto treePath = find(dir)) {
      auto levels = path_levels(split_path(*treePath).first);
      if (fileNamePath.size() > 1) levels.erase(levels.begin(), levels.begin() + path_levels(fileNamePath[1]).size());
      foundPath = join_strings(levels, "/");
      treeInputs.push_back({fileName, *treePath, fileNamePath.size() > 1, false});
    }
    if (!siblings.empty()) WarnTreeInOtherFolders(dataSource, fileName, treeName, (fileNamePath.size() > 1) ? fileNamePath[1] + "/" : "", siblings);
    if (foundPath && !MergesInputs(dataSource)) break;
  }
  return treeInputs;
}

//**************************************************************************************************
/**
 * Joins that keep rows without a match: what tells whether a row has one, and the values of the joined columns in rows without (with the
 * column helpers of the join code).
 */
//**************************************************************************************************
struct PlotManager::DataReader::join_match_t {
  string alias;                                                     // of a join keeping rows without a match (empty for requiredMatch)
  std::function<ROOT::RDF::RNode(ROOT::RDF::RNode)> defineMatched;  // defines SRP_MATCHED_<alias> (reads the input of a row from SRP_SAMPLE)
  // SRP_MATCHED_<alias> a row needs: a join without rows without a match reads its index from that joined tree
  string requiredMatch;
  // a joined tree without rows: its columns (alias.column, column) defined in every row
  vector<std::pair<string, string>> renames;

  // the types of basic columns, strings and collections of them (RVec, vector) as RDataFrame names them (see with_basic_type), with the value of
  // each in rows without a match: NaN for floating point, 0 for integers and bool, empty for strings and arrays (and calls f with that value)
  template <typename F>
  static bool WithDefaultOf(const string& type, F&& f)
  {
    // the element type of a collection, and the collection of that type
    for (const string collection : {"ROOT::VecOps::RVec<", "vector<", "std::vector<"}) {
      if (!str_starts_with(type, collection) || !str_ends_with(type, ">")) continue;
      const string element = type.substr(collection.size(), type.size() - collection.size() - 1);
      auto empty = [&](auto value) {
        using T = decltype(value);
        if (collection == "ROOT::VecOps::RVec<") {
          f(ROOT::RVec<T>{});
        } else {
          f(vector<T>{});
        }
      };
      if (element == "string" || element == "std::string") return empty(string{}), true;
      return with_basic_type(element, empty);
    }
    if (type == "string" || type == "std::string") return f(string{}), true;
    return with_basic_type(type, [&](auto value) {
      using T = decltype(value);
      f(std::numeric_limits<T>::has_quiet_NaN ? std::numeric_limits<T>::quiet_NaN() : T{});
    });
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
    optional<ROOT::RDF::RNode> result;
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
 * The local copy of a remote file read with srp cache on: the cache folder followed by the path of the url; empty for a local file or
 * without the cache.
 */
//**************************************************************************************************
string PlotManager::DataReader::CachedCopy(const string& fileName)
{
  if (!is_remote(fileName) || string(TFile::GetCacheFileDir()).empty()) return "";
  return TFile::GetCacheFileDir() + string(TUrl(fileName.data()).GetFile());
}

//**************************************************************************************************
/**
 * Input file opened for reading: a remote one once per reading of the data.
 */
//**************************************************************************************************
shared_ptr<TFile> PlotManager::DataReader::OpenInput(const string& fileName) const
{
  const bool remote = is_remote(fileName);
  auto opened = (remote) ? mRemoteFiles.find(fileName) : mRemoteFiles.end();
  if (opened != mRemoteFiles.end()) return opened->second;
  TDirectory::TContext keepDirectory;  // histograms made later must not end up in a file that stays open
  // a cached copy (srp cache on) whose remote file changed: ROOT copies the file again, but keeps the old copy if one exists;
  // the old copy (ROOT names it by the path of the URL) is removed when ROOT finds it outdated, so that the new copy takes its place (the
  // first open of a remote file in a reading is this one)
  const string cachedCopy = CachedCopy(fileName);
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
 * Input file of a data source opened for reading (see OpenInput), null if it cannot be opened: reported, ROOT's own messages left out.
 */
//**************************************************************************************************
shared_ptr<TFile> PlotManager::DataReader::OpenInputOrWarn(const string& fileName, const string& dataSource) const
{
  shared_ptr<TFile> file;
  {
    auto quiet = ignore_root_messages_below(kFatal);
    file = OpenInput(fileName);
  }
  if (file && !file->IsZombie()) return file;
  logger::warning("Could not open input file {} (data source {}){}.", fileName, dataSource, util::open_failure_reason(fileName));
  return nullptr;
}

//**************************************************************************************************
/**
 * Joining a tree to a chain (AttachJoin): the trees joined beside each part of the chain, and the index that gives their rows.
 */
//**************************************************************************************************
struct PlotManager::DataReader::join_attach_t {
  // rows of the joined chain within the joined tree beside the chain's current tree: the row number an index column of the chain holds,
  // or the row with the same values of key columns (keys are unique only within one input, e.g. per AO2D DF_ folder; TTreeIndex can only
  // look up values in the whole chain); trees are recognised by file and path, since a multi-threaded RDataFrame rebuilds both chains
  // without empty trees
  using key_t = std::pair<Long64_t, Long64_t>;
  using rows_by_key_t = map<string, map<key_t, Long64_t>>;  // joined tree as file|path -> its row of each key (second key 0 if there is one key)
  class RowIndex : public TVirtualIndex
  {
   public:
    RowIndex(TTree* joinedChain, vector<string> columns, map<string, string> joinedTreeOf, shared_ptr<const rows_by_key_t> rowsByKey, bool keepUnmatched)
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
    vector<string> mColumns;                     // the index column, or the key columns
    map<string, string> mJoinedTreeOf;           // tree -> its joined tree, each as file|path
    shared_ptr<const rows_by_key_t> mRowsByKey;  // null: joined by an index column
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

  DataReader& reader;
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
    if (!file) file = reader.OpenInput(fileName);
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
    if (const string copy = CachedCopy(file); !copy.empty()) {
      samples.push_back(copy + "/" + treePath);
    }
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
      if (!reader.IsDataSourceDefined(join.dataSource)) return fmt::format("data source {} is not defined", join.dataSource);
      const auto joinedInputs = reader.FindTreeInputs(join.dataSource, join.tree);
      if (joinedInputs.empty()) {
        for (const auto& input : reader.mExpandedInputs[join.dataSource]) {
          if (has_table_ending(input) && std::filesystem::path(input).stem() == join.tree) return fmt::format("{} is a table, only trees stored in files can be joined", input);
        }
        return fmt::format("it was not found in data source {}", join.dataSource);
      }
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
      auto nRowsOf = std::make_shared<unordered_map<string, Long64_t>>();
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
        auto rowsOfSample = std::make_shared<unordered_map<string, const map<key_t, Long64_t>*>>();
        for (const auto& [part, joined] : joinedTreeOf) {
          for (const auto& sample : SamplesOf(part)) {
            (*rowsOfSample)[sample] = &rowsByKey->at(joined);
          }
        }
        const vector<string> keys = join.keys;
        const string alias = join.GetAlias();
        shared_ptr<const rows_by_key_t> rows = rowsByKey;  // kept alive with the lookup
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
 * Joins a tree to a chain: its rows are matched with the rows of the chain either by their number, by the values of key columns
 * or by the row number an index column of the chain holds (counted within the joined tree beside each part of the chain).
 * Returns why this is not possible (if so).
 */
//**************************************************************************************************
optional<string> PlotManager::DataReader::AttachJoin(TChain& chain, const string& treeName, const vector<tree_input_t>& treeInputs,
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
      return util::without_final_period(line.substr((compilerError != string::npos) ? compilerError + 7 : readerError + 3));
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
  // once ROOT failed to compile an action or a column (e.g. of an expression without a value) it compiles no other one in this process
  if (reason == "unordered_map::at" || reason == "_Map_base::at") return "ROOT compiles no further expression after one that failed: correct the one reported before";
  // (of RDataFrame, with the advice to call one of its functions)
  static const std::regex unreadable(R"(could not retrieve value for column '([^']+)' for entry (\d+))");
  if (std::smatch match; std::regex_search(reason, match, unreadable)) {
    return fmt::format("the value of column {} in row {} cannot be read, the file is probably damaged (copy it again)", match[1].str(), match[2].str());
  }
  return util::without_final_period(reason.substr(0, reason.find('\n')));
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
    // with a size column for missing in every row)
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
// a column of that name), alias.matched tells whether a row has one (RDataFrame allows no '.' in a defined name: the renames returned);
// reported: the columns without such a value said already
template <typename Join, typename Match>
vector<std::pair<string, string>> joined_values(ROOT::RDF::RNode& base, ROOT::RDataFrame& df, const vector<Join>& joins, const vector<shared_ptr<Match>>& joinMatches,
                                                TTree* tree, const string& what, set<string>& reported)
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
        if (reported.insert(column).second) {
          logger::warning("Column {} of type {} for {} has no value for rows without a match: they read the value of another row (filter on {}matched).", column,
                          df.GetColumnType(column), what, prefix);
        }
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
// the bare names of joined columns, renamed to alias.column of the first joined tree that has the column, unless the tree itself has a
// column of that name or the name is that of a tree (a column of the same name as an alias would turn alias.column into another name)
template <typename Join>
void rename_joined_columns(vector<std::pair<string, string>>& renames, ROOT::RDataFrame& df, const vector<Join>& joins, TTree* tree, const string& treeAlias)
{
  set<string> taken{treeAlias};
  for (const auto& join : joins) {
    taken.insert(join.GetAlias());
  }
  for (const auto& [name, column] : renames) {
    taken.insert(name);
  }
  const auto isOwn = [tree](const string& column) {
    if (!tree) return false;
    return (tree->GetListOfBranches() && tree->GetListOfBranches()->FindObject(column.data())) || (tree->GetListOfLeaves() && tree->GetListOfLeaves()->FindObject(column.data()));
  };
  const auto columns = df.GetColumnNames();
  for (const auto& join : joins) {
    const string prefix = join.GetAlias() + ".";
    for (const auto& column : columns) {
      if (!str_starts_with(column, prefix)) continue;
      const string bare = column.substr(prefix.size());
      if (bare.find('.') != string::npos || taken.count(bare) || isOwn(bare)) continue;
      taken.insert(bare);
      renames.emplace_back(bare, column);
    }
  }
}
}  // end namespace

//**************************************************************************************************
/**
 * The state of the inputs of a tree (its files with their size and time of the last change, and its path in them) and of the library that
 * reads them, empty if results of trees are not kept (srp cache results) or one of them is not known.
 */
//**************************************************************************************************
string PlotManager::DataReader::InputsState(const vector<tree_input_t>& treeInputs)
{
  if (!Config::Get().KeepsResults()) return "";
  Dl_info library;
  if (dladdr(reinterpret_cast<const void*>(&KeptResult), &library) == 0 || !library.dli_fname) return "";
  std::error_code libraryError;
  const auto libraryTime = std::filesystem::last_write_time(library.dli_fname, libraryError);
  if (libraryError) return "";
  string state = fmt::format("SciRooPlot {}, ROOT {}\n", libraryTime.time_since_epoch().count(), gROOT->GetVersion());
  for (const auto& treeInput : treeInputs) {
    std::error_code sizeError;
    std::error_code timeError;
    const auto size = std::filesystem::file_size(treeInput.file, sizeError);
    const auto time = std::filesystem::last_write_time(treeInput.file, timeError);
    if (!sizeError && !timeError) {
      state += fmt::format("{}|{}|{}|{}\n", treeInput.file, treeInput.treePath, size, time.time_since_epoch().count());
      continue;
    }
    FileStat_t remote;  // whole seconds
    if (gSystem->GetPathInfo(treeInput.file.data(), remote) != 0 || remote.fMtime <= 0) return "";
    state += fmt::format("{}|{}|{}|{}\n", treeInput.file, treeInput.treePath, remote.fSize, remote.fMtime);
  }
  return state;
}

//**************************************************************************************************
/**
 * Whether a tree was stored with friends: their files are not among its inputs, so a change of them would not be noticed.
 */
//**************************************************************************************************
bool PlotManager::DataReader::HasFriends(TChain& chain)
{
  if (!Config::Get().KeepsResults() || chain.LoadTree(0) < 0) return false;
  const auto* friends = chain.GetTree()->GetListOfFriends();
  return friends && !friends->IsEmpty();
}

//**************************************************************************************************
/**
 * Whether the expressions of a request call only functions of C++ and ROOT: the code of any other function (declared to the interpreter
 * by the program) may be another one in the next run, without a change of the request.
 */
//**************************************************************************************************
bool PlotManager::DataReader::CallsOnlyKnownFunctions(const Plot::Pad::Data::data_info_t& dataInfo)
{
  static const std::set<string> known{"abs", "fabs", "sqrt", "cbrt", "exp", "exp2", "expm1", "log", "log2", "log10", "log1p", "pow", "hypot", "sin", "cos", "tan", "asin", "acos", "atan", "atan2",
                                      "sinh", "cosh", "tanh", "asinh", "acosh", "atanh", "floor", "ceil", "round", "trunc", "fmod", "min", "max", "erf", "erfc", "tgamma", "lgamma", "isnan", "isinf", "isfinite",
                                      "Sum", "Mean", "Var", "StdDev", "Min", "Max", "ArgMin", "ArgMax", "Any", "All", "Nonzero", "Take", "Sort", "Reverse", "Argsort", "Where", "Dot", "DeltaPhi", "DeltaR", "InvariantMass",
                                      "int", "float", "double", "bool", "unsigned", "long", "char", "string", "Double_t", "Float_t", "Int_t", "and", "or", "not", "if", "while", "for", "return", "sizeof", "size"};
  static const std::regex call("(\\.\\s*|->\\s*)?((?:::)?[A-Za-z_]\\w*(?:::[A-Za-z_]\\w*)*)\\s*\\(");
  auto isKnown = [](const string& code) {
    for (std::sregex_iterator it(code.begin(), code.end(), call), end; it != end; ++it) {
      if ((*it)[1].matched) continue;  // of an object
      const string name = (*it)[2].str();
      if (!known.count(name) && !str_starts_with(name, "TMath::") && !str_starts_with(name, "std::") && !str_starts_with(name, "ROOT::")) return false;
    }
    return true;
  };
  auto areKnown = [&isKnown](const optional<vector<string>>& codes) { return !codes || std::all_of(codes->begin(), codes->end(), isKnown); };
  return std::all_of(dataInfo.dataDims.begin(), dataInfo.dataDims.end(), [&isKnown](const auto& dim) { return isKnown(dim.var); }) &&
         isKnown(dataInfo.weight.value_or("")) && areKnown(dataInfo.definitions.values) && areKnown(dataInfo.filters);
}

//**************************************************************************************************
/**
 * The file a result is kept in and the text it is kept under.
 */
//**************************************************************************************************
std::pair<string, string> PlotManager::DataReader::KeptResult(const string& inputsState, const string& request)
{
  const string key = inputsState + request;
  TMD5 hash;
  hash.Update(reinterpret_cast<const UChar_t*>(key.data()), static_cast<UInt_t>(key.size()));
  hash.Final();
  return {Config::Get().CacheFolder() + "/results/" + hash.AsString() + ".root", key};
}

//**************************************************************************************************
/**
 * The result of a request from an earlier run, null if there is none of these inputs.
 */
//**************************************************************************************************
TObject* PlotManager::DataReader::ReadKeptResult(const string& inputsState, const string& request)
{
  if (inputsState.empty()) return nullptr;
  const auto [fileName, key] = KeptResult(inputsState, request);
  std::error_code ec;
  if (!std::filesystem::exists(fileName, ec)) return nullptr;
  auto quiet = ignore_root_messages_below(kFatal);
  TDirectory::TContext keepDirectory;
  std::unique_ptr<TFile> file(TFile::Open(fileName.data(), "READ"));
  if (!file || file->IsZombie()) return nullptr;
  std::unique_ptr<TNamed> keptKey(file->Get<TNamed>("key"));
  if (!keptKey || key != keptKey->GetTitle()) return nullptr;
  auto* result = file->Get("result");
  if (!result) return nullptr;
  if (auto* hist = dynamic_cast<TH1*>(result)) hist->SetDirectory(nullptr);
  if (auto* efficiency = dynamic_cast<TEfficiency*>(result)) efficiency->SetDirectory(nullptr);
  if (auto* graph = dynamic_cast<TGraph2D*>(result)) graph->SetDirectory(nullptr);
  std::filesystem::last_write_time(fileName, std::filesystem::file_time_type::clock::now(), ec);  // used last
  return result;
}

//**************************************************************************************************
/**
 * Keeps the result of a request for later runs; results not used for a month are removed.
 */
//**************************************************************************************************
void PlotManager::DataReader::KeepResult(const string& inputsState, const string& request, const TObject& result)
{
  if (inputsState.empty()) return;
  const auto [fileName, key] = KeptResult(inputsState, request);
  const auto folder = std::filesystem::path(fileName).parent_path();
  std::error_code ec;
  std::filesystem::create_directories(folder, ec);
  static bool isTidied = false;
  if (!isTidied) {
    isTidied = true;
    const auto now = std::filesystem::file_time_type::clock::now();
    for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
      std::error_code entryError;
      const auto lastUsed = entry.last_write_time(entryError);
      if (!entryError && now - lastUsed > std::chrono::hours(24 * 30)) std::filesystem::remove(entry.path(), entryError);
    }
  }
  auto quiet = ignore_root_messages_below(kFatal);
  const string tmpFile = util::temporary_file(fileName);
  {
    TDirectory::TContext keepDirectory;
    TFile file(tmpFile.data(), "RECREATE");
    if (file.IsZombie()) return;
    file.WriteTObject(&result, "result");
    TNamed keptKey("key", key.data());
    file.WriteTObject(&keptKey, "key");
  }
  util::replace_file(tmpFile, fileName, ec);
}

//**************************************************************************************************
/**
 * Process all requests (projections, profiles, scatter plots) of one tree or table.
 * The requests are booked together, so the data is read in one go (plus one pass for requests that auto-detect their axis ranges).
 * Requests that must be processed sequentially (scatter plots, entry ranges) share a separate single-threaded pass.
 */
//**************************************************************************************************
void PlotManager::DataReader::ProcessDataRequests(const string& type, const string& dataSource, const string& name, const string& objNameSuffix,
                                                  const std::function<std::unique_ptr<ROOT::RDataFrame>()>& makeDataFrame, TTree* tree, const string& inputsDescription,
                                                  const optional<vector<Plot::Pad::Data::data_info_t::join_t>>& joins, const vector<shared_ptr<join_match_t>>& joinMatches, const string& inputsState)
{
  using data_info_t = Plot::Pad::Data::data_info_t;
  auto start = std::chrono::steady_clock::now();

  // ROOT keeps the profiles it fills in its current directory, and warns of each that it replaces the one before
  auto directoryGuard = make_scope_guard([registers = TH1::AddDirectoryStatus()]() { TH1::AddDirectory(registers); });
  TH1::AddDirectory(false);
  const string what = fmt::format("{} {}", type, DataLocation(dataSource, name));  // the tree or table in messages

  vector<const data_info_t*> parallelInfos;
  vector<const data_info_t*> sequentialInfos;
  const auto& buffer = mDataBuffer[dataSource];
  size_t nKept{};
  for (auto& dataInfo : mDataInfoBuffer[dataSource][name]) {
    // results of an earlier GeneratePlots() call are kept until ClearDataBuffer(), like all other data
    if (auto result = buffer.find(name + dataInfo.GetNameSuffix()); result != buffer.end() && result->second) {
      continue;
    }
    // requests with other joins are processed on another data frame
    if (joins && dataInfo.joins.value_or(vector<data_info_t::join_t>{}) != *joins) continue;
    if (dataInfo.dataDims.empty()) {
      logger::error("Cannot plot {} directly, specify what to extract from it, e.g. Project1D(\"x\"), Profile1D(\"x\", \"y\") or Scatter(\"x\", \"y\") with its columns (ProjectX() and ProfileX() are for histograms).", what);
      continue;
    }
    if (dataInfo.joins && !joins) {
      logger::error("Cannot join trees to {} ({}): only trees stored in files can be joined.", what, dataInfo.GetDescription());
      continue;
    }
    if (TObject* result = (CallsOnlyKnownFunctions(dataInfo)) ? ReadKeptResult(inputsState, name + dataInfo.GetNameSuffix() + objNameSuffix) : nullptr) {
      mDataBuffer[dataSource][name + dataInfo.GetNameSuffix()].reset(result);
      ++nKept;
      continue;
    }
    (dataInfo.IsSingleProc() ? sequentialInfos : parallelInfos).push_back(&dataInfo);
  }
  if (nKept) logger::log("{} {} of data source {}: {} kept from an earlier run", type, name, dataSource, plural(nKept, "data item"));
  if (parallelInfos.empty() && sequentialInfos.empty()) return;

  // C strings (leaves of type C, e.g. Branch("name", buffer, "name/C") or uproot's mktree) are read by RDataFrame as RVec<Char_t>
  // padded with null characters, which cannot be compared with a string: they are given to the requests as string
  // (a redefined column is only evaluated where a request reads it)
  const vector<string> cStringColumns = c_string_columns(tree);

  // TTree::Draw multiplies by the weight stored with a tree, RDataFrame does not know it; of a chain the first tree is looked at (its
  // weight is 1 until that is loaded), requests with a weight of their own can hold it already
  if (tree) {
    auto isUnweighted = [](const data_info_t* info) { return info->isProfileNoScatter.value_or(true) && !info->weight; };
    const double treeWeight = (tree->GetTree()) ? tree->GetTree()->GetWeight() : tree->GetWeight();
    if (treeWeight != 1. && (std::any_of(parallelInfos.begin(), parallelInfos.end(), isUnweighted) || std::any_of(sequentialInfos.begin(), sequentialInfos.end(), isUnweighted))) {
      logger::warning("The {} has a weight of {} stored with it (TTree::SetWeight), which is not applied; give it as the weight of the request to get what TTree::Draw gives.", what, treeWeight);
    }
  }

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
    return define_aliases(node, expressions, aliases, what);
  };

  // errors that only show up while reading may come from inputs of a chained tree with a different structure
  const string chainHint = (inputsDescription.empty()) ? "" : fmt::format(" (the tree is chained from {}: do all inputs of the data source have the same columns?)", inputsDescription);
  optional<ULong64_t> nEntries;
  optional<ULong64_t> nUnmatched;  // rows skipped since a joined tree has no matching row
  uint32_t nPasses{};
  uint32_t nFrames{};  // data frames looping over the rows (requests read on several threads and those on one, one by one after a failed expression)
  uint32_t nRequests{};
  bool autoRange{};                                                                              // a pass of its own found the axis ranges
  vector<std::pair<const data_info_t*, std::pair<optional<ULong64_t>, ULong64_t>>> entryCounts;  // (entries before filter, after filter)
  set<const data_info_t*> rangesReported;                                                        // requests that got their automatic ranges: their messages are not given anew when a group that failed is read again one by one

  set<string> columnsReported;  // joined columns whose warning was given: every group of requests joins them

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
    vector<const data_info_t*> rejected;             // requests already reported as invalid while preparing or booking them
    try {
      auto* cerrBuffer = std::cerr.rdbuf(&rootOutput);  // capture ROOT output, only shown if something goes wrong
      auto cerrGuard = make_scope_guard([cerrBuffer]() { std::cerr.rdbuf(cerrBuffer); });
      // (an RNTuple without rows, the only tree that has no TTree, always on several threads: ROOT crashes reading it on one)
      const bool isRNTuple = (type == "tree" && !tree);
      if (sequential && isRNTuple && !nEntries) nEntries = *makeDataFrame()->Count();
      auto mtGuard = disable_implicit_mt(sequential && nEntries != 0u);
      auto df = makeDataFrame();
      auto nEntriesTotal = df->Count();
      auto passGuard = make_scope_guard([&]() {
        nPasses += df->GetNRuns();
        if (df->GetNRuns()) ++nFrames;
      });

      const vector<string> matchColumns = (joins) ? match_columns(*df, *joins, joinMatches) : vector<string>{};
      ROOT::RDF::RNode base = *df;
      // joins keeping rows without a match: their columns have a value in those rows (see joined_values)
      vector<std::pair<string, string>> renames;
      if (joins && !joinMatches.empty()) renames = joined_values(base, *df, *joins, joinMatches, tree, DataLocation(dataSource, name), columnsReported);
      // with joins the columns of the tree itself can be named <tree>.column too, as those of a joined tree (e.g. to tell one apart from a
      // joined column of the same name)
      if (joins && !joins->empty() && tree && tree->GetListOfBranches()) {
        const string prefix = split_path(name).second + ".";
        for (const auto* branch : *tree->GetListOfBranches()) {
          const string column = branch->GetName();
          if (column.find('.') == string::npos) renames.emplace_back(prefix + column, column);
        }
      }
      // a joined column is read as alias.column only, also where it is named by its bare name: ROOT's reader writes into freed memory when
      // it is done with a chain of several files whose joined column it read by both names, which with several threads can
      // corrupt the memory of another one
      if (joins && !joins->empty()) rename_joined_columns(renames, *df, *joins, tree, split_path(name).second);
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

      shared_nodes_t sharedNodes;
      for (auto info : infos) {
        DataFrameRequest<data_info_t> request(info, what, name + info->GetNameSuffix() + objNameSuffix);
        request.SetRenames(renames);
        auto outputStart = rootOutput.Text().size();  // only consider ROOT output caused by this request
        try {
          // the requests share the filter on the matching rows (evaluated once per row), except those with an entry range:
          // their range refers to all rows of the tree, so they apply the filter after it
          const bool hasEntryRange = info->entries.max.has_value();
          ROOT::RDF::RNode node = (hasEntryRange) ? base : matched;
          // only a compiler error is a reason: RDataFrame's own message just points to it (a range_error comes from the check of the request)
          auto reasonOf = [&](const std::exception& e) -> string {
            if (dynamic_cast<const std::range_error*>(&e)) return e.what();
            return first_error(rootOutput.Text().substr(outputStart), false);
          };
          if (defineAliases(node, *info) && request.Prepare(node, sharedNodes, (hasEntryRange) ? matchColumns : vector<string>{}, reasonOf)) {
            requests.push_back(std::move(request));
          } else {
            rejected.push_back(info);
          }
        } catch (const std::exception& e) {
          if (type == "table" && (dynamic_cast<const std::invalid_argument*>(&e) || dynamic_cast<const std::out_of_range*>(&e))) throw;  // the csv reader or an expression: handled below
          rejected.push_back(info);
          logger::error("Invalid query for {} ({}): {}.", what, info->GetDescription(), error_reason(e, rootOutput.Text().substr(outputStart)));
        }
      }
      // a pass to determine the axis ranges is only required if some request wants them to be auto-detected
      for (auto& request : requests) {
        if (request.NeedsAutoRange()) {
          autoRange = true;
          *nEntriesTotal;  // starts the event loop for everything booked so far
          break;
        }
      }
      vector<ROOT::RDF::RResultHandle> handles;
      for (auto& request : requests) {
        if (request.Book(rangesReported.insert(request.GetInfo()).second)) {
          for (auto& handle : request.GetHandles())
            handles.push_back(handle);
        } else {
          rejected.push_back(request.GetInfo());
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
        // what comes with a message is not kept: the message is given again
        if (!request.HasWarned() && request.GetEntriesPostFilter() > 0 && CallsOnlyKnownFunctions(*request.GetInfo())) KeepResult(inputsState, result->GetName(), *result);
        entryCounts.push_back({request.GetInfo(), {request.GetEntriesPreFilter(), request.GetEntriesPostFilter()}});
        ++nRequests;
      }
    } catch (const std::exception& e) {
      const bool beyondRange = dynamic_cast<const std::out_of_range*>(&e);
      if (type == "table" && (dynamic_cast<const std::invalid_argument*>(&e) || beyondRange)) {
        // thrown by the csv reader if a value does not match the column type deduced from the first lines (std::invalid_argument) or is
        // a number a double cannot hold (std::out_of_range), but just as well by an expression of a request (e.g. std::stod): only one
        // by one the requests that are fine are kept
        if (infos.size() > 1) {
          for (auto info : infos) {
            if (std::find(rejected.begin(), rejected.end(), info) == rejected.end()) processGroup({info}, sequential);
          }
        } else if (beyondRange) {
          logger::error("Could not read {} ({}): it contains a number beyond the range of floating point numbers (above 1.8e308, or closer to zero than 2.2e-308), or an expression failed ({}).", what, infos[0]->GetDescription(), util::without_final_period(e.what()));
        } else {
          logger::error("Could not read {} ({}): it contains a value that does not match the type of its column, or an expression failed ({}).", what, infos[0]->GetDescription(), util::without_final_period(e.what()));
        }
      } else if (requests.size() > 1) {
        // an invalid expression only shows up when the event loop starts and then spoils all requests of this data frame: process them one by one
        for (auto& request : requests) {
          if (std::find(rejected.begin(), rejected.end(), request.GetInfo()) == rejected.end()) processGroup({request.GetInfo()}, sequential);
        }
      } else if (requests.size() == 1) {
        logger::error("Invalid query for {} ({}): {}{}.", what, requests[0].GetInfo()->GetDescription(), error_reason(e, rootOutput.Text()), chainHint);
      } else {
        logger::error("Could not read {}: {}{}.", what, error_reason(e, rootOutput.Text()), chainHint);
      }
    }
  };
  // files on the grid (alien://) are read in one thread: ROOT's JAliEn plugin crashes when several threads open them at once;
  // so are files with * [ ] in their path: ROOT's threads take these for wildcards, find no file and crash
  bool oneThread = false;
  if (auto* chain = dynamic_cast<TChain*>(tree)) {
    for (auto* element : *chain->GetListOfFiles()) {
      const string file = element->GetTitle();  // the title of a chain element is its file
      oneThread = oneThread || str_starts_with(file, "alien:") || file.find_first_of("*[]") != string::npos;
    }
  }
  set<string> expressionsReported;
  for (const auto& group : {parallelInfos, sequentialInfos}) {
    for (const auto* info : group) {
      vector<string> expressions{info->weight.value_or("")};
      for (const auto& dim : info->dataDims)
        expressions.push_back(dim.var);
      for (const auto& list : {info->filters, info->definitions.values}) {
        if (list) expressions.insert(expressions.end(), list->begin(), list->end());
      }
      for (const auto& expression : expressions) {
        string pitfall = util::expression_pitfall(expression);
        // the ratio of two columns of whole numbers (passed/total of a table) loses its decimals; not after a factor: x*passed/total
        static const std::regex columnRatio(R"((?:^|[^\w.*/)\]\s])\s*([A-Za-z_]\w*)\s*/\s*([A-Za-z_]\w*)(?![\w.(:]))");
        if (std::smatch match; pitfall.empty() && std::regex_search(expression, match, columnRatio)) {
          auto df = makeDataFrame();
          auto isWhole = [&](const string& column) {
            if (!df->HasColumn(column)) return false;
            static const set<string> types{"int", "unsigned int", "long", "unsigned long", "long long", "unsigned long long", "short", "unsigned short", "Int_t", "UInt_t", "Long64_t", "ULong64_t", "Long_t", "ULong_t", "Short_t", "UShort_t", "std::int32_t", "std::uint32_t", "std::int64_t", "std::uint64_t"};
            return types.count(df->GetColumnType(column)) > 0;
          };
          if (isWhole(match[1]) && isWhole(match[2])) pitfall = fmt::format("{0}/{1} is a division of whole numbers, which drops the decimals (write double({0})/{1})", match[1].str(), match[2].str());
        }
        if (pitfall.empty() || !expressionsReported.insert(expression).second) continue;
        if (!makeDataFrame()->HasColumn(expression)) logger::warning("Expression {} for {} may not mean what it says: {}.", expression, what, pitfall);
      }
    }
  }
  if (!parallelInfos.empty()) processGroup(parallelInfos, oneThread);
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
  const string frames = (nFrames > 1) ? fmt::format(" in {} data frames", nFrames) : "";
  const string loops = plural(nPasses, "loop") + " over the rows" + frames + ((autoRange && nPasses > nFrames) ? " (a first one finds the axis ranges)" : "");
  string message = fmt::format("{} {} of data source {}: {}{}{}, {}, {}, {:.1f} s", type, name, dataSource, plural(nEntries.value_or(0), "row"), (inputsDescription.empty()) ? "" : " from " + inputsDescription, joinsDescription, plural(nRequests, "data item"), loops, seconds);
  logger::log("{}", message);  // the details of reading
  for (const auto& [info, counts] : entryCounts) {
    const string description = info->GetDescription();
    if (counts.second) {
      // every entry is beside the bins given (e.g. GeV and MeV mixed up): an empty frame would not say so
      const auto result = mDataBuffer[dataSource].find(name + info->GetNameSuffix());
      const auto* hist = (result != mDataBuffer[dataSource].end()) ? dynamic_cast<const TH1*>(result->second.get()) : nullptr;
      if (!hist) continue;
      auto isFilled = [hist](int32_t cell) {
        if (const auto* profile = dynamic_cast<const TProfile*>(hist)) return profile->GetBinEntries(cell) != 0.;
        if (const auto* profile = dynamic_cast<const TProfile2D*>(hist)) return profile->GetBinEntries(cell) != 0.;
        return hist->GetBinContent(cell) != 0. || hist->GetBinError(cell) != 0.;
      };
      bool inside = false;  // found with the first filled bin
      bool beside = false;
      for (int32_t cell = 0; cell < hist->GetNcells() && !inside; ++cell) {
        if (!isFilled(cell)) continue;
        (hist->IsBinUnderflow(cell) || hist->IsBinOverflow(cell) ? beside : inside) = true;
      }
      if (beside && !inside) {
        const bool isOneDim = hist->GetDimension() == 1;
        const string side = (isOneDim && !isFilled(0)) ? ": all above it" : (isOneDim && !isFilled(hist->GetNbinsX() + 1)) ? ": all below it"
                                                                                                                           : "";
        logger::warning("No entries of {} ({}) are within the range of the bins{} (is the range in the unit of the data?).", what, description, side);
      }
      continue;
    }
    // valid C++ (a number made of the characters), written by users of Python
    // (a single character in single quotes is one, and what stands between two of them is no text: a == 'x' || a == 'y')
    static const std::regex quoted(R"("(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*')");
    string hint;
    for (std::sregex_iterator text(description.begin(), description.end(), quoted), end; text != end && hint.empty(); ++text) {
      const string literal = text->str();
      if (literal[0] == '\'' && literal.size() > 3 && literal[1] != '\\') hint = fmt::format(": text needs double quotes, {0} in single quotes is a number", literal);
    }
    logger::warning("No entries selected in {} ({}){}.", what, description, hint);
  }
}

}  // end namespace SciRooPlot

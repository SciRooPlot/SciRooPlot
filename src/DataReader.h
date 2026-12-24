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

#ifndef SRC_DATAREADER_H_
#define SRC_DATAREADER_H_

#include "SciRooPlot/PlotManager.h"

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

class TChain;
class TDirectory;
class TFile;
class TKey;
class TObject;
class TTree;
namespace ROOT
{
class RDataFrame;
}

namespace SciRooPlot
{
//**************************************************************************************************
/**
 * The data sources of PlotManager and the reading of their data: inputs expanded, files, trees, joins and tables read into the buffer.
 */
//**************************************************************************************************
class PlotManager::DataReader
{
 public:
  // data source -> name with the suffix of its request -> the data read (null: not read or not found)
  using data_buffer_t = std::unordered_map<std::string, std::unordered_map<std::string, std::unique_ptr<TObject>>>;

  explicit DataReader(const std::string& projectName);
  ~DataReader();
  DataReader(const DataReader& other) = delete;
  DataReader& operator=(const DataReader& other) = delete;

  // the functions of PlotManager (documented there)
  void AddDataSource(const std::string& dataSource, const std::vector<std::string>& inputs, bool replace = false);
  void AddDataSource(const std::string& dataSource, std::initializer_list<std::string> inputs, bool replace = false);
  void AddDataSource(const std::string& dataSource, const std::string& input, bool replace = false);
  void AddDataSource(const std::string& dataSource, const std::vector<TObject*>& inputs, bool replace = false);
  void AddDataSource(const std::string& dataSource, std::initializer_list<TObject*> inputs, bool replace = false) { AddDataSource(dataSource, std::vector<TObject*>(inputs), replace); }
  void AddDataSource(const std::string& dataSource, TObject* input, bool replace = false);
  void MergeInputs(const std::string& dataSource, bool merge = true);
  bool SaveDataSources(const std::optional<std::string>& file = {}) const;
  void LoadDataSources(const std::optional<std::string>& file = {}, bool replace = false);
  std::vector<std::string> ExpandInputs(const std::string& dataSource) const;
  void ClearDataBuffer();
  std::string SourceWithInput(const std::string& path) const;

  const data_buffer_t& Buffer() const { return mDataBuffer; }
  // whether data was read under the key (the name with the suffix of its request)
  bool Has(const std::string& dataSource, const std::string& key) const
  {
    auto source = mDataBuffer.find(dataSource);
    if (source == mDataBuffer.end()) return false;
    auto data = source->second.find(key);
    return data != source->second.end() && data->second;
  }
  // a request of the data a plot needs: data read as it is (a function drawn in a reference) or as info asks for it
  void RequestData(const std::string& dataSource, const std::string& name);
  void RequestData(const std::string& dataSource, const std::string& name, const Plot::Pad::Data::data_info_t& info);
  // the requests of an earlier GeneratePlots call are dropped, and the data of inputs rewritten since they were read
  void StartRequests();
  // the number of data items requested and not read yet, and their data sources
  size_t ItemsToRead(std::set<std::string>& dataSources) const;
  bool ReadsRemoteInputs(const std::set<std::string>& sourcesToRead) const;
  // the inputs expanded and the remote files opened by a reading of the data before are forgotten
  void StartReading();
  void CloseRemoteFiles() { mRemoteFiles.clear(); }
  size_t ExpandInputsToRead(const std::set<std::string>& sourcesToRead);
  void FillBuffer();
  // why data is missing that could not be read, for the report of a plot that could not be created (empty if no reason is known)
  std::string MissingReason(const std::string& dataSource, const std::string& name) const;
  static std::string DataLocation(const std::string& dataSource, const std::string& name);

 private:
  void ForgetChangedInputs();
  bool MergesInputs(const std::string& dataSource) const;
  const std::string mProjectName;
  static std::string UserDataFile(const std::string& projectName, const DataReader* reader);
  std::string UserDataProcessFile() const;
  static bool IsValidDataSourceName(const std::string& dataSource);
  void ForgetBufferedData(const std::string& dataSource);
  const std::string mUserDataFile;
  std::map<std::string, std::set<std::string>> mNotFoundData;  // data source -> names not found in any of its inputs (last reading)
  // data source -> name not found -> names like it in its inputs
  std::map<std::string, std::map<std::string, std::vector<std::string>>> mSimilarNames;
  data_buffer_t mDataBuffer;
  std::unordered_map<std::string, std::unordered_map<std::string, std::vector<Plot::Pad::Data::data_info_t>>> mDataInfoBuffer;
  std::map<std::string, std::vector<std::string>> mInputs;          // dataSource name -> inputs as added (files, file.root:folder, directories, wildcard patterns)
  std::map<std::string, bool> mMergeInputs;                         // dataSource name -> whether its inputs are merged, if that was set
  std::map<std::string, std::vector<std::string>> mExpandedInputs;  // dataSource name -> its expanded inputs, determined once per GeneratePlots call
  std::set<std::string> mWarnedHiddenTrees;                         // data source, file and tree of a tree also in folders not read: warned once per GeneratePlots call
  // data source -> its local input files with their modification times when it was last read: data of a rewritten file is read again
  std::map<std::string, std::map<std::string, std::filesystem::file_time_type>> mInputTimes;
  void NoteInputTime(std::map<std::string, std::filesystem::file_time_type>& times, const std::string& fileName) const;
  struct tree_input_t {
    std::string file;      // file containing this part of the tree
    std::string treePath;  // path of the tree within the file
    bool isFolderInput;    // the input is a folder within the file (file.root:folder) rather than the whole file
    bool isRNTuple;        // stored as an RNTuple (ROOT's columnar successor of TTree) rather than as a TTree
  };
  std::map<std::string, std::map<std::string, std::vector<tree_input_t>>> mTreeInputs;  // data source -> tree name -> where it was found in the inputs of the data source currently read
  std::map<std::string, std::map<std::string, std::string>> mNoTrees;                   // data source -> name requested as a tree -> class of the first object of that name that is none (inputs currently read)
  bool mIsFolderInput{};                                                                // the input currently read is a folder within a file
  std::string mInputFile;                                                               // the file of the input currently read (as given: a URL keeps its query)
  // where data was found in the inputs currently read
  struct found_t {
    std::vector<std::string> folders;  // the folders and lists from the input to the data
    std::vector<size_t> places;        // the inputs holding it (positions in mSearchedInputs)
    bool isComplete{};                 // not looked for in further inputs, though they are merged
  };
  std::map<std::string, std::map<std::string, found_t>> mFound;     // data source -> name -> where it was found
  std::map<std::string, std::vector<std::string>> mSearchedInputs;  // data source -> its inputs searched so far (file or file:folder)
  std::vector<std::string> mFoldersOnPath;                          // the folders and lists from the input to the one ReadData searches
  bool mAddsToFound{};                                              // ReadData looks for data found before, only in the folder given
  void NoteFound(const std::string& dataSource, const std::string& name);
  void AddToFound(const std::string& dataSource, const std::string& name, TObject& further);
  void CannotMerge(const std::string& dataSource, const std::string& name, const std::string& reason);
  void ReportTreeInList(const std::string& dataSource, const std::string& name);
  void ReportInputs(const std::string& dataSource) const;
  struct container_deleter_t {
    void operator()(TObject* container) const;  // deletes a list or folder read from a file with all objects in it
  };
  using read_cache_t = std::map<TKey*, std::unique_ptr<TObject, container_deleter_t>>;  // lists and folders read from the keys of the input file currently read
  TObject* FindSubDirectory(TObject* folder, const std::vector<std::string>& subDirs, read_cache_t& readCache);
  void WarnHiddenDirectory(TDirectory* directory, const std::string& name);
  void NoteOtherFolders(TDirectory* directory, const std::vector<std::string>& names, const std::string& prefix, const std::string& dataSource);
  const TObject* mSearchedFolder{};                                                        // the folder whose data is asked for: what ReadData finds below it was not asked for by its folder
  std::map<std::string, std::map<std::string, std::vector<std::string>>> mInOtherFolders;  // data source -> name asked for -> its paths, the one taken first
  std::set<std::string> mHiddenDirectories;                                                // directories hidden by a list or folder of their name, reported once per FillBuffer
  // the containers ReadData is searching (one inside the other), so a container holding itself is searched once
  std::set<const TObject*> mContainersOnPath;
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
  static std::string BaseSource(const std::string& dataSource);
  static std::string SearchedFolder(const std::string& dataSource, const std::string& inputFolder);
  static std::vector<std::string> SearchedFolders(TDirectory* file, const std::string& dataSource, const std::vector<std::string>& fileNamePath);
  bool IsDataSourceDefined(const std::string& dataSource) const;
  static std::vector<std::string> MatchFolders(TDirectory* topDir, const std::string& pattern);
  static std::vector<std::string> LocalDirectoryFiles(const std::string& path, const std::string& entry, const std::string& dataSource);
  static std::optional<std::vector<std::string>> ListRemoteDirectory(const std::string& dir);
  static void MatchRemotePaths(const std::string& pattern, size_t from, std::vector<std::string>& matches);
  static bool RemoteRootFiles(const std::string& dir, std::vector<std::string>& files);
  void ReadData(TObject* folder, std::set<std::string>& dataNames, const std::string& prefix, const std::string& suffix, const std::string& dataSource, read_cache_t& readCache);
  void ReportNoTree(const std::string& dataSource, const std::string& name, const std::string& className) const;
  static bool PrepareInput(TObject*& obj, const std::string& location);
  void ReadTableData(const std::vector<std::string>& inputFileNames, const std::string& name, const std::string& dataSource);
  // how to tell for a join that keeps rows without a match whether a row has one (defined in the implementation)
  struct join_match_t;
  struct join_attach_t;  // joining a tree to a chain (AttachJoin, defined in the implementation)
  void ProcessDataRequests(const std::string& type, const std::string& dataSource, const std::string& name, const std::string& objNameSuffix,
                           const std::function<std::unique_ptr<ROOT::RDataFrame>()>& makeDataFrame, TTree* tree, const std::string& inputsDescription = "",
                           const std::optional<std::vector<Plot::Pad::Data::data_info_t::join_t>>& joins = std::nullopt,
                           const std::vector<std::shared_ptr<join_match_t>>& joinMatches = {}, const std::string& inputsState = "");
  // results of trees kept from one run to the next (srp cache results): the state of the inputs is part of what a result is kept under
  static std::string InputsState(const std::vector<tree_input_t>& treeInputs);
  static bool HasFriends(TChain& chain);
  static bool CallsOnlyKnownFunctions(const Plot::Pad::Data::data_info_t& dataInfo);
  static std::pair<std::string, std::string> KeptResult(const std::string& inputsState, const std::string& request);
  static TObject* ReadKeptResult(const std::string& inputsState, const std::string& request);
  static void KeepResult(const std::string& inputsState, const std::string& request, const TObject& result);
  void WarnTreeInOtherFolders(const std::string& dataSource, const std::string& fileName, const std::string& treeName, const std::string& inFolder, const std::vector<std::string>& folders);
  std::vector<tree_input_t> FindTreeInputs(const std::string& dataSource, const std::string& treeName);
  // an input file opened for reading; a remote one is opened once per reading of the data (each open costs a round trip, on the grid
  // a catalogue lookup) and kept open until it ends, also if it cannot be opened
  std::shared_ptr<TFile> OpenInput(const std::string& fileName) const;
  // null if it cannot be opened (reported)
  std::shared_ptr<TFile> OpenInputOrWarn(const std::string& fileName, const std::string& dataSource) const;
  // the local copy of a remote file (srp cache on)
  static std::string CachedCopy(const std::string& fileName);
  mutable std::map<std::string, std::shared_ptr<TFile>> mRemoteFiles;  // remote input -> its file while the data is read (null: cannot be opened)
  std::optional<std::string> AttachJoin(TChain& chain, const std::string& treeName, const std::vector<tree_input_t>& treeInputs,
                                        const Plot::Pad::Data::data_info_t::join_t& join, std::vector<std::shared_ptr<TChain>>& joinedChains,
                                        std::vector<std::shared_ptr<join_match_t>>& joinMatches, std::vector<std::string>& joinedFiles);
};

}  // end namespace SciRooPlot
#endif  // SRC_DATAREADER_H_

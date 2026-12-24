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

#ifndef SRC_CONFIG_H_
#define SRC_CONFIG_H_

#include "SciRooPlot/Logger.h"

#include <boost/property_tree/info_parser.hpp>

#include <algorithm>
#include <array>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace SciRooPlot
{

class Config
{
 public:
  static Config& GetMutable();
  static const Config& Get();

  using LogLevel = logger::detail::level;
  static std::string LogLevelName(int level);
  static std::string LogLevelNames();  // all, from the most verbose one: debug | hint | ... | silent

  using ColorMode = logger::detail::color_mode;
  static std::string ColorModeName(int mode);
  static std::string ColorModeNames();  // bright | dark | off

  int Verbosity() const { return (mStrict) ? std::max<int>(mLogLevelOverride.value_or(mLogLevel), LogLevel::hint) : mLogLevelOverride.value_or(mLogLevel); }
  bool Strict() const { return mStrict; }                        // SCIROOPLOT_STRICT: a hint fails the run (and the hints are shown)
  const std::string& ReportFile() const { return mReportFile; }  // SCIROOPLOT_REPORT: the json file a run reports its plots to (empty: none)
  void RemoveEarlierReport() const;                              // called where a run starts
  int VerbositySetting() const { return mLogLevel; }             // srp verbosity, without SCIROOPLOT_VERBOSITY
  int Color() const { return mColorMode; }
  const std::string& PlotMode() const { return mPlotMode; }
  bool MatchCaseInsensitive() const { return mMatchCaseInsensitive; }
  bool MatchContains() const { return mMatchContains; }
  double ScreenScale() const { return mScreenScale; }
  double BitmapScale() const { return mBitmapScale; }
  // srp cache: whether remote input files are read from local copies, and the folder of all local copies (remote files, HEPData records),
  // also with the cache off: <config folder>/cache, or <folder>/SciRooPlot for srp cache on <folder>
  bool CacheOn() const { return mCacheOn; }
  bool KeepsResults() const { return mKeepResults; }  // srp cache results: the results of trees kept from one run to the next instead
  std::string CacheFolder() const;
  std::string CacheSettingValue() const;
  const std::filesystem::path& Path() const { return mPath; }

  const std::string& ProjectsFile() const { return mProjectsFile; }
  const std::string& SettingsFile() const { return mSettingsFile; }

  bool Exists(const std::string& projectName) const;
  void ReportUnknown(const std::string& projectName) const;  // the error for a project that is not registered
  std::vector<std::string> ProjectNames() const;
  std::map<std::string, std::string> Properties(const std::string& projectName) const;  // as stored (unexpanded)
  std::string Property(const std::string& projectName, const std::string& property) const;
  std::string Program(const std::string& projectName) const;
  std::string OutputDir(const std::string& projectName) const;

  std::filesystem::path ProjectPath(const std::string& projectName) const;
  std::string PlotsFile(const std::string& projectName) const;
  std::string DataSourcesFile(const std::string& projectName) const;
  std::string SettingsFile(const std::string& projectName) const;

  // the settings the program of a project declares (PlotManager::Setting), saved with its plot definitions: per name its
  // type (switch, integer, number or text), default, description and choices
  std::optional<boost::property_tree::ptree> DeclaredSettings(const std::string& projectName) const;  // empty if there are none, nullopt for an unreadable file (reported)
  std::optional<boost::property_tree::ptree> DeclaredSetting(const std::string& projectName, const std::string& name, bool report = true) const;
  static std::string AllowedSettingValues(const boost::property_tree::ptree& declaration, const std::string& value);  // empty if the value is one of them
  static std::optional<int> ParseInteger(const std::string& value);
  static std::optional<double> ParseNumber(const std::string& value);  // finite
  // names a setting cannot have: the properties of every project and the rows srp projects adds
  inline static const std::set<std::string> kReservedNames{"program", "outdir", "plots"};

  // the selected project, or the one SCIROOPLOT_PROJECT names for this process (empty if that one is not registered)
  const std::string& CurrentProject() const { return (mCurrentOverride) ? *mCurrentOverride : mCurrentProject; }
  // where this process writes the files of every project (SCIROOPLOT_OUTDIR), instead of their output directories
  const std::optional<std::string>& OutputDirOverride() const { return mOutputDirOverride; }
  const std::string& OutputDirUnsetVariable() const { return mOutputDirUnsetVariable; }
  bool ProjectsFileUnreadable() const { return mProjectsUnreadable; }  // projects.info exists but could not be read

  bool SetSetting(const std::string& key, const std::string& value);  // as the srp command of its name (false for a bad value, which is reported)
  bool SetProperty(const std::string& projectName, const std::string& property, const std::string& value);

  bool Reset();  // false if a project could not be removed
  bool Clean();
  bool Add(const std::string& projectName, const std::string& program, const std::string& outputDir = "");
  bool Remove(const std::string& projectName);
  bool Rename(const std::string& projectName, const std::string& newProjectName);
  bool Select(const std::string& projectName);

  bool Save();
  // writes a file of SciRooPlot (creating its folder if needed); false with an error naming what (e.g. "the plots") and the file
  static bool WriteInfoFile(const std::string& file, const boost::property_tree::ptree& tree, const std::string& what);
  // the file to read or write plots or data sources from: the one given, otherwise the one of the project (projectFile); nullopt with an
  // error naming what is to be done if there is no project or no config path
  static std::optional<std::string> InfoFile(const std::optional<std::string>& file, const std::string& projectName, const std::string& projectFile, const std::string& what);

 private:
  Config();
  static Config& Instance();
  void LoadConfig();
  // the names of the verbosity levels and of the colour modes, at the place of their value
  static constexpr std::array<std::string_view, LogLevel::debug + 1> kLogLevelNames{"silent", "error", "warning", "info", "log", "hint", "debug"};
  static constexpr std::array<std::string_view, ColorMode::off + 1> kColorModeNames{"bright", "dark", "off"};
  static std::optional<int> ParseLogLevel(const std::string& name);
  static std::optional<int> ParseColorMode(const std::string& name);
  static std::optional<double> ParseScale(const std::string& value);  // a screen or bitmap scale: a finite positive number
  std::optional<bool> ApplySetting(const std::string& key, const std::string& value);
  bool CheckProjectDir(const std::string& projectName) const;  // true if the project's directory is inside the config path
  bool DeleteProjectDir(const std::string& projectName) const;
  static std::string ForeignEntries(const std::filesystem::path& projectPath);  // names in it SciRooPlot did not write, comma separated
  // the files SciRooPlot writes into a project's directory, and the one macOS adds
  inline static const std::set<std::string> kProjectFiles{"plots.info", "dataSources.info", "settings.info", "tabcomp.csv", "UserData.root", "program.sums", ".DS_Store"};
  std::vector<std::string> RemoveProjects(const std::vector<std::string>& projectNames, const std::string& nextCurrent);
  bool SaveProjects();  // writes the projects at once (before the files of a project are changed on disk)
  bool ProjectsReadable() const;
  static bool CheckProjectName(const std::string& projectName);
  static bool CheckPath(const std::string& path);
  static bool CheckProgram(const std::string& program);

  struct Lock {
    explicit Lock(const std::filesystem::path& path);
    ~Lock();
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;
    int mFd;
  };

  // what this process changed, the only parts written back (the files are read again first)
  std::set<std::string> mChangedSettings;
  bool mRewriteSettings{false};                                     // settings.info had bad entries
  std::set<std::string> mTouchedProjects;                           // added, renamed or removed: written as a whole
  std::map<std::string, std::set<std::string>> mTouchedProperties;  // set by SetProperty: only these properties are written
  bool mCurrentTouched{false};
  bool mProjectsUnreadable{false};  // projects.info exists but could not be read
  int mLogLevel{LogLevel::info};
  std::optional<int> mLogLevelOverride;  // SCIROOPLOT_VERBOSITY: for this process only, never saved
  bool mStrict{false};                   // SCIROOPLOT_STRICT: for this process only
  std::string mReportFile;               // SCIROOPLOT_REPORT: for this process only
  int mColorMode{ColorMode::bright};
  std::string mPlotMode{"show"};
  bool mMatchCaseInsensitive{false};
  bool mMatchContains{false};
  double mScreenScale{1.};     // size factor for plots shown on screen
  double mBitmapScale{1.};     // resolution factor for bitmap files (png, jpg, gif)
  bool mCacheOn{false};        // remote input files read from local copies
  bool mKeepResults{false};    // the results of trees kept in the cache folder
  std::string mCacheLocation;  // the folder of srp cache on <folder>, which holds the folder SciRooPlot of the copies (empty: the config folder)
  std::filesystem::path mPath;
  std::string mProjectsFile;
  std::string mSettingsFile;

  struct Project {
    Project() = default;
    explicit Project(const boost::property_tree::ptree& tree);
    boost::property_tree::ptree GetTree() const;
    std::string Property(const std::string& property) const;
    std::map<std::string, std::string> mProperties;
  };
  // the projects and the current project in projects.info (throws if it cannot be read); report: names the projects left out for their name
  boost::property_tree::ptree ReadSettings(std::string* readError = nullptr) const;
  void ReadProjects(std::map<std::string, Project>& projects, std::string& current, bool report) const;

  std::map<std::string, Project> mProjects;
  std::string mCurrentProject;
  std::optional<std::string> mCurrentOverride;    // SCIROOPLOT_PROJECT: the current project of this process only, never saved
  std::optional<std::string> mOutputDirOverride;  // SCIROOPLOT_OUTDIR: where this process writes its files, never saved
  std::string mOutputDirUnsetVariable;            // a variable SCIROOPLOT_OUTDIR names that is not set (then it is empty)
};

}  // end namespace SciRooPlot

#endif  // SRC_CONFIG_H_

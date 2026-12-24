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

#include "Config.h"

#include "SciRooPlot/Logger.h"

#include <TSystem.h>

#include <boost/property_tree/info_parser.hpp>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/file.h>
#include <unistd.h>
#include <utility>
#include <utime.h>
#include <vector>

#include "Validation.h"
#include "util/Paths.h"
#include "util/PropertyTree.h"
#include "util/Strings.h"

using boost::property_tree::ptree;
using boost::property_tree::read_info;
using std::optional;
using std::string;
using std::vector;

namespace SciRooPlot
{
using util::expand_home;
using util::expand_path;

//**************************************************************************************************
/**
 * The name of a verbosity level, as srp verbosity takes it.
 */
//**************************************************************************************************
string Config::LogLevelName(int level)
{
  return (level >= 0 && level < static_cast<int>(kLogLevelNames.size())) ? string(kLogLevelNames[level]) : "unknown";
}

//**************************************************************************************************
/**
 * The names of all verbosity levels, from the most verbose one (debug | hint | ... | silent).
 */
//**************************************************************************************************
string Config::LogLevelNames()
{
  return util::join_strings(vector<string>(kLogLevelNames.rbegin(), kLogLevelNames.rend()), " | ");
}

//**************************************************************************************************
/**
 * The verbosity level of a name (nullopt for an unknown one).
 */
//**************************************************************************************************
optional<int> Config::ParseLogLevel(const string& name)
{
  const auto level = std::find(kLogLevelNames.begin(), kLogLevelNames.end(), name);
  if (level == kLogLevelNames.end()) return std::nullopt;
  return static_cast<int>(level - kLogLevelNames.begin());
}

//**************************************************************************************************
/**
 * The name of a colour mode of the terminal output, as srp color takes it.
 */
//**************************************************************************************************
string Config::ColorModeName(int mode)
{
  return (mode >= 0 && mode < static_cast<int>(kColorModeNames.size())) ? string(kColorModeNames[mode]) : "unknown";
}

//**************************************************************************************************
/**
 * The names of all colour modes (bright | dark | off).
 */
//**************************************************************************************************
string Config::ColorModeNames()
{
  return util::join_strings(vector<string>(kColorModeNames.begin(), kColorModeNames.end()), " | ");
}

//**************************************************************************************************
/**
 * The colour mode of a name (nullopt for an unknown one).
 */
//**************************************************************************************************
optional<int> Config::ParseColorMode(const string& name)
{
  const auto mode = std::find(kColorModeNames.begin(), kColorModeNames.end(), name);
  if (mode == kColorModeNames.end()) return std::nullopt;
  return static_cast<int>(mode - kColorModeNames.begin());
}

//**************************************************************************************************
/**
 * A screen or bitmap scale: a finite positive number (nullopt otherwise).
 */
//**************************************************************************************************
optional<double> Config::ParseScale(const string& value)
{
  try {  // independent of the locale (std::stod follows LC_NUMERIC, which a Python program may set)
    const double scale = util::string_to_type<double>(value);
    // a picture has the scale squared times the pixels of the plot: 300 (taken for dpi) needs more memory than any computer has
    constexpr double kMaxScale{20.};
    if (std::isfinite(scale) && scale > 0. && scale <= kMaxScale) return scale;
  } catch (const std::exception&) {
  }
  return std::nullopt;
}

//**************************************************************************************************
/**
 * Reads the configuration, with the overrides of this process from the environment; it is saved at exit.
 */
//**************************************************************************************************
Config::Config()
{
  LoadConfig();
  // the verbosity of this process alone (e.g. hints for a program reading the output), stored settings untouched
  if (const char* verbosity = gSystem->Getenv("SCIROOPLOT_VERBOSITY"); verbosity && *verbosity) {
    mLogLevelOverride = ParseLogLevel(verbosity);
    if (!mLogLevelOverride) std::cerr << "Ignoring invalid SCIROOPLOT_VERBOSITY '" << verbosity << "' (debug | hint | log | info | warning | error | silent)." << std::endl;
  }
  // a run that fails on any hint (e.g. for a program fixing its plots until none is left); a value saying no, or nothing, leaves it off
  if (const char* strict = gSystem->Getenv("SCIROOPLOT_STRICT"); strict && *strict) {
    const string value = util::str_lower(strict);
    mStrict = value == "1" || value == "on" || value == "true" || value == "yes";
    if (!mStrict && value != "0" && value != "off" && value != "false" && value != "no") {
      std::cerr << "Ignoring invalid SCIROOPLOT_STRICT '" << strict << "' (1 | on | true | yes | 0 | off | false | no)." << std::endl;
    }
  }
  // a run that writes what its plots show and the messages about them to a json file, for a program that cannot look at the plots
  if (const char* report = gSystem->Getenv("SCIROOPLOT_REPORT"); report && *report) {
    // the file is replaced: one that is no report (a table, the program) is not touched
    if (std::filesystem::path(report).extension() == ".json") {
      mReportFile = std::filesystem::absolute(report).lexically_normal().string();
    } else {
      std::cerr << "Ignoring SCIROOPLOT_REPORT '" << report << "': the name of the report must end in .json." << std::endl;
    }
  }
  // the current project of this process alone (e.g. for a program working beside the user's shells), the selection untouched; an
  // unknown name selects none rather than falling back to the selected project
  if (const char* project = gSystem->Getenv("SCIROOPLOT_PROJECT"); project && *project) {
    mCurrentOverride = (mProjects.count(project)) ? project : "";
    if (mCurrentOverride->empty()) std::cerr << "SCIROOPLOT_PROJECT names project '" << project << "', which is not registered (srp projects lists them): no project is current." << std::endl;
  }
  // the folder this process writes its files to (e.g. a check that must not overwrite the user's output), the stored ones untouched
  // (an empty value is the shell's way of not setting it for one command: SCIROOPLOT_OUTDIR= plot …)
  if (const char* outdir = gSystem->Getenv("SCIROOPLOT_OUTDIR"); outdir && *outdir) {
    if (auto expanded = expand_path(outdir, &mOutputDirUnsetVariable); !expanded || expanded->empty()) {
      // an unset variable in it, or one that leaves nothing: no fallback to the stored folders, the files the variable keeps from being
      // overwritten would be (said where files are written)
      mOutputDirOverride = "";
    } else {
      mOutputDirOverride = std::filesystem::absolute(*expanded).lexically_normal().string();
    }
  }
  std::atexit([] { Instance().Save(); });
}

//**************************************************************************************************
/**
 * The configuration of the process.
 */
//**************************************************************************************************
Config& Config::Instance()
{
  // never destroyed: a destructor would write the files during static destruction, where a failure can neither be reported nor handled
  static Config* config = new Config();
  return *config;
}

//**************************************************************************************************
/**
 * The configuration of the process, to change it.
 */
//**************************************************************************************************
Config& Config::GetMutable()
{
  return Instance();
}

//**************************************************************************************************
/**
 * The configuration of the process, to read it.
 */
//**************************************************************************************************
const Config& Config::Get()
{
  return Instance();
}

//**************************************************************************************************
/**
 * Reads the settings and projects from the config path (SCIROOPLOT_CONFIG_PATH, default ~/.SciRooPlot).
 */
//**************************************************************************************************
void Config::LoadConfig()
{
  const char* envPath = gSystem->Getenv("SCIROOPLOT_CONFIG_PATH");
  // a leading ~ is the home folder, also where the shell did not expand it (SCIROOPLOT_CONFIG_PATH='~/cfg'), as in the paths of projects
  // (variables are not expanded: an unset one would be reported by the logger, which needs this configuration)
  string configPath = (envPath) ? envPath : "~/.SciRooPlot";
  configPath = expand_home(configPath);
  if (configPath.empty()) {
    std::cerr << "SCIROOPLOT_CONFIG_PATH must not be empty." << std::endl;
    return;
  }
  // normalized (no trailing slash, '.' or '..'), so that paths derived from it can be compared with it
  mPath = std::filesystem::path(configPath).lexically_normal();
  if (!mPath.has_filename() && mPath.has_relative_path()) mPath = mPath.parent_path();
  if (mPath.is_relative()) {
    std::cerr << "SCIROOPLOT_CONFIG_PATH must not be relative." << std::endl;
    mPath = "";
    return;
  }

  mProjectsFile = mPath / "projects.info";
  mSettingsFile = mPath / "settings.info";

  // read global settings: the keys and values are those of the srp commands; a bad value is ignored on its own
  std::error_code existsError;  // a config path that cannot be checked (a symlink loop, no permission) counts as empty instead of aborting
  if (std::filesystem::exists(mSettingsFile, existsError)) {
    string readError;
    const ptree settingsTree = ReadSettings(&readError);
    if (!readError.empty()) {
      std::cerr << "Could not load settings file " << mSettingsFile << ": " << readError << ". " << ((settingsTree.empty()) ? "Using default settings." : "Only its lines that can be read are used.") << std::endl;
    }
    for (const auto& [key, node] : settingsTree) {
      const auto valid = ApplySetting(key, node.data());
      if (!valid) {
        std::cerr << "Ignoring unknown setting " << key << " in " << mSettingsFile << "." << std::endl;
      } else if (!*valid) {
        std::cerr << "Ignoring invalid " << key << " '" << node.data() << "' in " << mSettingsFile << " (srp " << key << " sets it)." << std::endl;
      }
      if (!valid.value_or(false)) mRewriteSettings = true;  // the file is written again without it (or with the default)
    }
  }

  // read project settings
  if (std::filesystem::exists(mProjectsFile, existsError)) {
    try {
      ReadProjects(mProjects, mCurrentProject, true);
    } catch (const std::exception& e) {
      std::cerr << "Could not load projects file " << mProjectsFile << ": " << util::without_final_period(e.what()) << ". No projects loaded." << std::endl;
      mProjectsUnreadable = true;
    }
  }
}

//**************************************************************************************************
/**
 * Reads settings.info. In a file that cannot be read as a whole (a stray brace or quotation mark typed into it) every line is read on its
 * own, a setting each, and those that cannot be are left out.
 */
//**************************************************************************************************
ptree Config::ReadSettings(string* readError) const
{
  ptree settings;
  try {
    read_info(mSettingsFile, settings);
    return settings;
  } catch (const std::exception& e) {
    if (readError) *readError = util::without_final_period(e.what());
  }
  settings.clear();
  std::ifstream file(mSettingsFile);
  for (string line; std::getline(file, line);) {
    try {
      std::istringstream text(line);
      ptree setting;
      read_info(text, setting);
      settings.insert(settings.end(), setting.begin(), setting.end());
    } catch (const std::exception&) {
    }
  }
  return settings;
}

//**************************************************************************************************
/**
 * Reads projects.info into the given projects and current project.
 */
//**************************************************************************************************
void Config::ReadProjects(std::map<string, Project>& projects, string& current, bool report) const
{
  ptree projectsTree;
  std::ifstream file(mProjectsFile);
  if (!file) throw std::runtime_error(std::strerror(errno));
  // a byte order mark written by an editor would become part of the first name
  if (string mark(3, ' '); !file.read(mark.data(), 3) || mark != "\xEF\xBB\xBF") {
    file.clear();
    file.seekg(0);
  }
  read_info(file, projectsTree);
  for (const auto& [name, node] : projectsTree) {
    if (name == "@current") {
      current = node.data();
      continue;
    }
    // text that is no project (also a file saved as UTF-16): the file is not taken for an empty one, which the next command would write
    if (node.empty() && (!node.data().empty() || find_illegal_name_char(name))) throw std::runtime_error("it holds text that is no project");
    if (node.empty()) continue;
    // the name is a directory in the config path: one written by hand could be '..' or '.',
    // and remove, clean and reset would then delete the folder above the config path or the config path itself
    if (name.empty() || find_illegal_name_char(name)) {
      if (report) std::cerr << "Ignoring project '" << name << "' in " << mProjectsFile << ": the name may contain only letters, digits, _ and -." << std::endl;
      continue;
    }
    projects.insert_or_assign(name, Project(node));
  }
}

//**************************************************************************************************
/**
 * Sets a setting from its value in settings.info (those of the srp commands); nullopt for an unknown key, false for a bad value.
 */
//**************************************************************************************************
optional<bool> Config::ApplySetting(const string& key, const string& value)
{
  if (key == "verbosity") {
    if (auto level = ParseLogLevel(value)) mLogLevel = *level;
    return ParseLogLevel(value).has_value();
  }
  if (key == "color") {
    if (auto mode = ParseColorMode(value)) mColorMode = *mode;
    return ParseColorMode(value).has_value();
  }
  if (key == "plotmode") {
    const bool valid = (value == "list" || is_valid_plot_mode(value));
    if (valid) mPlotMode = value;
    return valid;
  }
  if (key == "matchmode") {
    const bool valid = (value == "exact" || value == "contains");
    if (valid) mMatchContains = (value == "contains");
    return valid;
  }
  if (key == "matchcase") {
    const bool valid = (value == "sensitive" || value == "insensitive");
    if (valid) mMatchCaseInsensitive = (value == "insensitive");
    return valid;
  }
  if (key == "screenscale" || key == "bitmapscale") {
    auto scale = ParseScale(value);
    if (scale) (key == "screenscale" ? mScreenScale : mBitmapScale) = *scale;
    return scale.has_value();
  }
  if (key == "cache") {
    // off, on, or on <absolute folder> (a leading ~ is the home folder; srp makes a relative one absolute)
    string state = value;
    string dir;
    if (const auto space = value.find(' '); space != string::npos) {
      state = value.substr(0, space);
      dir = value.substr(space + 1);
    }
    dir = expand_home(dir);
    const bool valid = (state == "off" && dir.empty() && value.find(' ') == string::npos) || ((state == "on" || state == "results") && (dir.empty() || std::filesystem::path(dir).is_absolute()));
    if (valid) {
      mCacheOn = (state == "on");
      mKeepResults = (state == "results");
      mCacheLocation = (dir.empty()) ? "" : std::filesystem::path(dir).lexically_normal().string();
    }
    return valid;
  }
  return std::nullopt;
}

//**************************************************************************************************
/**
 * Removes the report of an earlier run where a run starts (plot, GeneratePlots): a run that ends before writing its own (no plot
 * found) leaves none. Commands that make no plots keep the report.
 */
//**************************************************************************************************
void Config::RemoveEarlierReport() const
{
  std::error_code ec;
  if (!mReportFile.empty() && std::filesystem::is_regular_file(mReportFile, ec)) std::filesystem::remove(mReportFile, ec);  // (not a folder of that name)
}

//**************************************************************************************************
/**
 * An exclusive lock of the config path for reading and writing its files: other srp commands and programs wait meanwhile (without
 * the lock file, e.g. in a read-only config path, the files are written unlocked).
 */
//**************************************************************************************************
Config::Lock::Lock(const std::filesystem::path& path) : mFd(open((path / ".lock").c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0644))
{
  if (mFd >= 0) flock(mFd, LOCK_EX);
}

//**************************************************************************************************
/**
 * Releases the lock.
 */
//**************************************************************************************************
Config::Lock::~Lock()
{
  if (mFd >= 0) close(mFd);  // releases the lock
}

//**************************************************************************************************
/**
 * The file to read or write plots or data sources from: the one given, otherwise the one of the project (an error if there is none).
 */
//**************************************************************************************************
optional<string> Config::InfoFile(const optional<string>& file, const string& projectName, const string& projectFile, const string& what)
{
  if (file) return file;
  if (projectName.empty()) {
    logger::error("No project and no file given; cannot {}.", what);
    return std::nullopt;
  }
  if (projectFile.empty()) {
    logger::error("No valid config path; cannot {} of project {}.", what, projectName);
    return std::nullopt;
  }
  return projectFile;
}

//**************************************************************************************************
/**
 * Writes a file of SciRooPlot, creating its folder if needed (false with an error naming what and the file).
 */
//**************************************************************************************************
bool Config::WriteInfoFile(const string& file, const ptree& tree, const string& what)
{
  const std::filesystem::path path = expand_path(file).value_or("");
  if (path.empty()) {
    logger::error("Cannot save {}: the file name is empty.", what);
    return false;
  }
  std::error_code ec;
  if (path.has_parent_path() && std::filesystem::create_directories(path.parent_path(), ec)) {
    logger::info("Created folder: {}.", path.parent_path().string());
  }
  try {
    util::write_info_file(path.string(), tree);
  } catch (const std::exception& e) {
    logger::error("Could not save {} to {}: {}.", what, path.string(), util::without_final_period(e.what()));
    return false;
  }
  return true;
}

//**************************************************************************************************
/**
 * The files are read again under the lock and only the settings and projects this process changed are written, so that srp
 * commands and programs running at the same time do not undo each other's changes.
 */
//**************************************************************************************************
bool Config::Save()
{
  const bool settingsChanged = !mChangedSettings.empty() || mRewriteSettings;
  if (!settingsChanged && mTouchedProjects.empty() && mTouchedProperties.empty() && !mCurrentTouched) return true;
  if (mPath.empty()) {
    logger::error("No valid config path; cannot save the configuration.");
    return false;
  }
  bool savedSettings = true;
  if (settingsChanged) {
    Lock lock(mPath);
    std::error_code existsError;
    if (std::filesystem::exists(mSettingsFile, existsError)) {
      for (const auto& [key, node] : ReadSettings()) {
        if (!mChangedSettings.count(key)) ApplySetting(key, node.data());  // bad entries were reported at start and are dropped
      }
    }
    ptree tree;
    tree.add("verbosity", LogLevelName(mLogLevel));
    tree.add("color", ColorModeName(mColorMode));
    tree.add("plotmode", mPlotMode);
    tree.add("matchmode", mMatchContains ? "contains" : "exact");
    tree.add("matchcase", mMatchCaseInsensitive ? "insensitive" : "sensitive");
    tree.add("screenscale", mScreenScale);
    tree.add("bitmapscale", mBitmapScale);
    string cache = "off";
    if (mCacheOn || mKeepResults) cache = string((mCacheOn) ? "on" : "results") + ((mCacheLocation.empty()) ? "" : " " + mCacheLocation);
    tree.add("cache", cache);
    // a failed write is reported once and not repeated at exit
    mChangedSettings.clear();
    mRewriteSettings = false;
    savedSettings = WriteInfoFile(SettingsFile(), tree, "the settings");
  }
  const bool savedProjects = SaveProjects();
  return savedSettings && savedProjects;
}

//**************************************************************************************************
/**
 * A projects file that could not be read is never written over (it would lose every project): changes to projects fail until it
 * is fixed.
 */
//**************************************************************************************************
bool Config::ProjectsReadable() const
{
  if (mProjectsUnreadable) logger::error("Cannot change projects: {} could not be read. Fix or remove it.", mProjectsFile);
  return !mProjectsUnreadable;
}

//**************************************************************************************************
/**
 * Writes the projects this process changed at once, before the files of a project are changed on disk.
 */
//**************************************************************************************************
bool Config::SaveProjects()
{
  if (mProjectsUnreadable) return true;  // nothing was changed (ProjectsReadable)
  if (mTouchedProjects.empty() && mTouchedProperties.empty() && !mCurrentTouched) return true;
  if (mPath.empty()) {
    logger::error("No valid config path; cannot save the configuration.");
    return false;
  }
  // the projects as they are on disk now, with the ones this process added, changed or removed (and its current project) replaced
  Lock lock(mPath);
  std::map<string, Project> projects;
  string current;
  std::error_code existsError;
  if (std::filesystem::exists(mProjectsFile, existsError)) {
    try {
      ReadProjects(projects, current, false);
    } catch (const std::exception& e) {
      logger::error("Cannot save the configuration: {} could not be read ({}). Fix or remove it.", mProjectsFile, util::without_final_period(e.what()));
      mProjectsUnreadable = true;  // reported once: not repeated at exit, later changes fail (ProjectsReadable)
      return false;
    }
  }
  for (const auto& name : mTouchedProjects) {
    if (auto it = mProjects.find(name); it != mProjects.end()) {
      projects.insert_or_assign(name, it->second);
    } else {
      projects.erase(name);
    }
  }
  // a property set here replaces only that property: another process may have set others of the same project meanwhile
  for (const auto& [name, properties] : mTouchedProperties) {
    auto it = mProjects.find(name);
    if (mTouchedProjects.count(name) || it == mProjects.end()) continue;
    auto [target, added] = projects.try_emplace(name, it->second);  // removed meanwhile: written as known here
    if (added) continue;
    for (const auto& property : properties) {
      target->second.mProperties[property] = it->second.Property(property);
    }
  }
  if (mCurrentTouched || !projects.count(current)) current = (mCurrentTouched || projects.count(mCurrentProject)) ? mCurrentProject : "";
  if (!current.empty() && !projects.count(current)) current = projects.empty() ? "" : projects.begin()->first;
  mProjects = std::move(projects);
  mCurrentProject = current;
  mTouchedProjects.clear();
  mTouchedProperties.clear();
  mCurrentTouched = false;

  ptree projectsTree;
  for (const auto& [projectName, project] : mProjects) {
    projectsTree.put_child(projectName, project.GetTree());
  }
  projectsTree.add("@current", mCurrentProject);
  return WriteInfoFile(ProjectsFile(), projectsTree, "the projects");
}

//**************************************************************************************************
/**
 * Whether a project is registered.
 */
//**************************************************************************************************
bool Config::Exists(const string& projectName) const
{
  return mProjects.find(projectName) != mProjects.end();
}

//**************************************************************************************************
/**
 * The names of the registered projects.
 */
//**************************************************************************************************
vector<string> Config::ProjectNames() const
{
  vector<string> names;
  names.reserve(mProjects.size());
  for (const auto& [projectName, project] : mProjects)
    names.push_back(projectName);
  return names;
}

//**************************************************************************************************
/**
 * srp rename: renames a project and its directory in the config path.
 */
//**************************************************************************************************
bool Config::Rename(const string& projectName, const string& newProjectName)
{
  if (!ProjectsReadable()) return false;
  if (mPath.empty()) {
    logger::error("No valid config path; cannot rename.");
    return false;
  }
  if (projectName.empty()) {
    logger::error("Specify project to rename.");
    return false;
  }
  if (!Exists(projectName)) {
    ReportUnknown(projectName);
    return false;
  }
  if (newProjectName.empty()) {
    logger::error("Specify new name for {}.", projectName);
    return false;
  }
  if (!CheckProjectName(newProjectName)) return false;
  if (Exists(newProjectName)) {
    logger::error("Project {} already exists.", newProjectName);
    return false;
  }

  const std::filesystem::path projectPath = ProjectPath(projectName);
  const std::filesystem::path newProjectPath = ProjectPath(newProjectName);
  // definitions a program saved under the new name before the project got it (changed and run first, or renamed back): replaced
  std::error_code newPathError;
  const auto newPathStatus = std::filesystem::symlink_status(newProjectPath, newPathError);
  const bool replaces = newPathStatus.type() == std::filesystem::file_type::directory && ForeignEntries(newProjectPath).empty();
  if (!replaces && newPathStatus.type() != std::filesystem::file_type::not_found) {
    logger::error("Cannot rename {} to {}: {} already exists.", projectName, newProjectName, newProjectPath.string());
    return false;
  }
  if (!CheckProjectDir(projectName)) return false;
  if (const string foreign = ForeignEntries(projectPath); !foreign.empty()) {
    logger::error("Cannot rename {}: it also holds {} (not written by this version of SciRooPlot).", projectPath.string(), foreign);
    return false;
  }

  // the configuration is saved first: if that fails nothing has changed on disk, and projects.info never names a directory that is gone
  const string previousCurrent = mCurrentProject;
  auto renameEntry = [this](const string& from, const string& to) {
    auto node = mProjects.extract(from);
    node.key() = to;
    mProjects.insert(std::move(node));
    mTouchedProjects.insert({from, to});
    if (mCurrentProject == from) {
      mCurrentProject = to;
      mCurrentTouched = true;
    }
  };
  renameEntry(projectName, newProjectName);
  if (!SaveProjects()) {
    renameEntry(newProjectName, projectName);
    mCurrentProject = previousCurrent;
    // as on disk again: nothing is left to save at exit, which would fail and say so once more
    mTouchedProjects.erase(projectName);
    mTouchedProjects.erase(newProjectName);
    mCurrentTouched = false;
    return false;
  }
  std::error_code existsError;
  if (std::filesystem::exists(projectPath, existsError)) {
    if (replaces) DeleteProjectDir(newProjectName);
    std::error_code ec;
    std::filesystem::rename(projectPath, newProjectPath, ec);
    if (ec) {
      logger::error("Could not rename {} to {}: {}.", projectPath.string(), newProjectPath.string(), ec.message());
      renameEntry(newProjectName, projectName);
      SaveProjects();
      return false;
    }
  }
  // the inputs of in-memory data sources are the UserData.root of the project's folder: they move with it
  // (compared as resolved paths: the program may have spelled the configuration path differently, e.g. through a symlink)
  if (const string dataSources = DataSourcesFile(newProjectName); std::filesystem::exists(dataSources, existsError)) {
    Lock lock(mPath);
    ptree tree;
    try {
      read_info(dataSources, tree);
    } catch (const std::exception& e) {
      logger::warning("Could not update the in-memory data sources in {} ({}): run the program of {} again.", dataSources, util::without_final_period(e.what()), newProjectName);
      tree.clear();
    }
    std::error_code ec;
    const auto oldUserData = std::filesystem::weakly_canonical(projectPath / "UserData.root", ec);
    const string newUserData = (newProjectPath / "UserData.root").string();
    bool changed = false;
    for (auto& [dataSource, inputs] : tree) {
      for (auto& [key, input] : inputs) {
        if (key != "INPUT") continue;
        const string value = input.get_value<string>();
        const string file = util::split_input_path(value)[0];
        if (std::filesystem::weakly_canonical(file, ec) != oldUserData || ec) continue;
        input.put_value(newUserData + value.substr(file.size()));
        changed = true;
      }
    }
    if (changed && !WriteInfoFile(dataSources, tree, "the data sources")) {
      logger::warning("Could not update the in-memory data sources in {}: run the program of {} again.", dataSources, newProjectName);
    }
  }
  logger::print("Renamed project {} to {}. Now write PlotManager(\"{}\") in {}: it still saves its plots to project {}.", projectName, newProjectName, newProjectName, Property(newProjectName, "program"), projectName);
  return true;
}

//**************************************************************************************************
/**
 * False if a project could not be removed (as for srp remove).
 */
//**************************************************************************************************
bool Config::Reset()
{
  if (!ProjectsReadable()) return false;
  if (mPath.empty()) {
    logger::error("No valid config path; refusing to reset.");
    return false;
  }
  vector<string> projectNames;
  for (const auto& [projectName, project] : mProjects) {
    projectNames.push_back(projectName);
  }
  const auto removed = RemoveProjects(projectNames, "");
  for (const auto& projectName : removed) {
    logger::print("- removed project {} (its code is kept)", projectName);
  }
  return removed.size() == projectNames.size();
}

//**************************************************************************************************
/**
 * srp clean: removes the projects whose program is gone (false if one could not be removed).
 */
//**************************************************************************************************
bool Config::Clean()
{
  if (!ProjectsReadable()) return false;
  if (mPath.empty()) {
    logger::error("No valid config path; refusing to clean.");
    return false;
  }
  string firstProject;
  vector<string> inactiveProjects;
  std::map<string, string> gonePrograms;
  for (const auto& [projectName, project] : mProjects) {
    const string rawProgram = project.Property("program");
    bool isStale = false;
    if (rawProgram.empty()) {
      isStale = true;
    } else {
      const auto program = expand_path(rawProgram);
      if (!program) {
        logger::warning("Could not expand program path '{}' of project {}; keeping it.", rawProgram, projectName);
      } else {
        // a folder that cannot be checked (no permission, a symlink loop, a stale mount) is kept, not taken as gone
        // the sources of a C++ project outlive its build folder: kept while the folder above holds a CMakeLists.txt (layout of srp init-cpp)
        std::error_code ec;
        const auto folder = std::filesystem::path(*program).parent_path();
        const bool codeExists = std::filesystem::exists(folder, ec) || (!ec && std::filesystem::exists(folder.parent_path() / "CMakeLists.txt", ec));
        if (ec) {
          logger::warning("Could not check the program folder of project {} ({}); keeping it.", projectName, ec.message());
        } else {
          isStale = !codeExists;
        }
      }
    }
    if (isStale) {
      inactiveProjects.push_back(projectName);
      gonePrograms[projectName] = rawProgram;
    } else if (firstProject.empty()) {
      firstProject = projectName;
    }
  }
  const auto removed = RemoveProjects(inactiveProjects, firstProject);
  for (const auto& projectName : removed) {
    const string& program = gonePrograms[projectName];
    logger::print("- removed project {}: {} (srp add registers it again)", projectName, program.empty() ? "it has no program" : "there is no " + program + " any more");
  }
  return removed.size() == inactiveProjects.size();
}

//**************************************************************************************************
/**
 * The properties of a project, as stored (unexpanded).
 */
//**************************************************************************************************
std::map<string, string> Config::Properties(const string& projectName) const
{
  auto it = mProjects.find(projectName);
  return (it != mProjects.end()) ? it->second.mProperties : std::map<string, string>{};
}

//**************************************************************************************************
/**
 * srp remove: removes a project from the configuration (its code is kept).
 */
//**************************************************************************************************
bool Config::Remove(const string& projectName)
{
  if (!ProjectsReadable()) return false;
  if (projectName.empty()) {
    logger::error("Specify which project to remove.");
    return false;
  }
  if (mPath.empty()) {
    logger::error("No valid config path; refusing to remove.");
    return false;
  }
  if (!Exists(projectName)) {
    ReportUnknown(projectName);
    return false;
  }
  const string otherProject = (mProjects.begin()->first != projectName) ? mProjects.begin()->first : (mProjects.size() > 1 ? std::next(mProjects.begin())->first : "");
  if (RemoveProjects({projectName}, otherProject).empty()) return false;
  logger::print("Removed project {} (its code is kept).", projectName);
  return true;
}

//**************************************************************************************************
/**
 * Removes the projects from the configuration and deletes their directories in the config path; returns the ones removed.
 * The configuration is saved first: if that fails nothing is deleted. A directory that cannot be deleted afterwards
 * keeps its project registered (saved again), so projects.info always matches the directories.
 */
//**************************************************************************************************
vector<string> Config::RemoveProjects(const vector<string>& projectNames, const string& nextCurrent)
{
  std::map<string, Project> removed;
  for (const auto& projectName : projectNames) {
    if (!CheckProjectDir(projectName)) continue;  // stays registered
    auto node = mProjects.extract(projectName);
    if (node) {
      mTouchedProjects.insert(projectName);
      removed.insert(std::move(node));
    }
  }
  if (removed.empty()) return {};
  const string previousCurrent = mCurrentProject;
  if (removed.count(mCurrentProject)) {
    mCurrentProject = mProjects.count(nextCurrent) ? nextCurrent : (mProjects.empty() ? "" : mProjects.begin()->first);
    mCurrentTouched = true;
  }
  auto restore = [&](const string& projectName) {
    mProjects.insert(removed.extract(projectName));
    mTouchedProjects.insert(projectName);
  };
  if (!SaveProjects()) {
    // as on disk again: nothing is left to save at exit, which would fail and say so once more
    while (!removed.empty()) {
      const string projectName = removed.begin()->first;
      restore(projectName);
      mTouchedProjects.erase(projectName);
    }
    mCurrentProject = previousCurrent;
    mCurrentTouched = false;
    return {};
  }
  vector<string> deleted;
  bool restored = false;
  for (auto it = removed.begin(); it != removed.end();) {
    const string projectName = it->first;
    ++it;
    if (DeleteProjectDir(projectName)) {
      deleted.push_back(projectName);
    } else {
      restore(projectName);
      if (projectName == previousCurrent) {
        mCurrentProject = previousCurrent;
        mCurrentTouched = true;
      }
      restored = true;
    }
  }
  if (restored) SaveProjects();
  if (mCurrentProject != previousCurrent && !mCurrentProject.empty()) logger::info("Selecting project {}.", mCurrentProject);
  return deleted;
}

//**************************************************************************************************
/**
 * Whether the directory of a project is inside the config path (reported otherwise): only those are changed or deleted.
 */
//**************************************************************************************************
bool Config::CheckProjectDir(const string& projectName) const
{
  // only the project's directory in the config path (plots.info, dataSources.info, ...), never the user code or the output directory
  const auto projectPath = ProjectPath(projectName);
  // compared after normalising: the parent of config/.. and of config/. is config, but they are not inside it
  if (projectName.empty() || find_illegal_name_char(projectName) || !projectPath.is_absolute() ||
      projectPath.lexically_normal().parent_path() != mPath.lexically_normal()) {
    logger::error("Refusing to change {} for project {}: not inside the config directory.", projectPath.string(), projectName);
    return false;
  }
  return true;
}

//**************************************************************************************************
/**
 * The entries of a project's directory that SciRooPlot did not write there: with a config path that is a general folder
 * (SCIROOPLOT_CONFIG_PATH=$HOME), a project named like a folder of the user (Documents) is that folder.
 */
//**************************************************************************************************
string Config::ForeignEntries(const std::filesystem::path& projectPath)
{
  string foreign;
  std::error_code ec;
  for (std::filesystem::directory_iterator entry(projectPath, ec), end; !ec && entry != end; entry.increment(ec)) {
    const string name = entry->path().filename().string();
    std::error_code typeError;
    if (!entry->is_regular_file(typeError) || !kProjectFiles.count(name)) foreign += (foreign.empty() ? "" : ", ") + name;
  }
  return foreign;
}

//**************************************************************************************************
/**
 * Deletes the directory of a project in the config path (false with an error).
 */
//**************************************************************************************************
bool Config::DeleteProjectDir(const string& projectName) const
{
  if (!CheckProjectDir(projectName)) return false;
  const auto projectPath = ProjectPath(projectName);
  std::error_code ec;
  const auto status = std::filesystem::symlink_status(projectPath, ec);
  if (ec || status.type() == std::filesystem::file_type::not_found) return true;
  if (status.type() != std::filesystem::file_type::directory) {  // a link: removed, not what it points to
    std::filesystem::remove(projectPath, ec);
  } else {
    // only SciRooPlot's files are deleted, the directory only if nothing else is in it
    const string foreign = ForeignEntries(projectPath);
    for (const auto& file : kProjectFiles) {
      if (!ec) std::filesystem::remove(projectPath / file, ec);
    }
    if (!ec && foreign.empty()) std::filesystem::remove(projectPath, ec);
    if (!ec && !foreign.empty()) {
      logger::warning("Kept {}: it also holds {} (not written by this version of SciRooPlot).", projectPath.string(), foreign);
    }
  }
  if (ec) {
    logger::error("Could not delete {}: {}.", projectPath.string(), ec.message());
    return false;
  }
  return true;
}

//**************************************************************************************************
/**
 * srp select: makes a project the current one.
 */
//**************************************************************************************************
bool Config::Select(const string& projectName)
{
  if (!ProjectsReadable()) return false;
  if (projectName.empty()) {
    logger::error("Specify a project to select.");
    return false;
  }
  if (!Exists(projectName)) {
    ReportUnknown(projectName);
    return false;
  }
  mCurrentProject = projectName;
  mCurrentTouched = true;
  return true;
}

//**************************************************************************************************
/**
 * A program can save the definitions of a project before it is registered (its config folder exists then): the error says how to
 * register it.
 */
//**************************************************************************************************
void Config::ReportUnknown(const string& projectName) const
{
  std::error_code ec;
  if (!ProjectPath(projectName).empty() && std::filesystem::exists(PlotsFile(projectName), ec)) {
    logger::error("Project {} is not registered: its program saved its definitions, register it with srp add {} <program> [<outdir>].", projectName, projectName);
  } else {
    logger::error("Could not find project {}. Use srp add or srp init-cpp/init-py to create it.", projectName);
  }
}

//**************************************************************************************************
/**
 * Empty without a project or without a valid config path (nothing is written into the current directory instead).
 */
//**************************************************************************************************
std::filesystem::path Config::ProjectPath(const string& projectName) const
{
  if (projectName.empty() || mPath.empty()) return {};
  return mPath / projectName;
}

//**************************************************************************************************
/**
 * The file of the plot definitions of a project.
 */
//**************************************************************************************************
string Config::PlotsFile(const string& projectName) const
{
  if (projectName.empty() || mPath.empty()) return {};
  return mPath / projectName / "plots.info";
}

//**************************************************************************************************
/**
 * The file of the data sources of a project.
 */
//**************************************************************************************************
string Config::DataSourcesFile(const string& projectName) const
{
  if (projectName.empty() || mPath.empty()) return {};
  return mPath / projectName / "dataSources.info";
}

//**************************************************************************************************
/**
 * The file of the settings a project declares.
 */
//**************************************************************************************************
string Config::SettingsFile(const string& projectName) const
{
  if (projectName.empty() || mPath.empty()) return {};
  return mPath / projectName / "settings.info";
}

//**************************************************************************************************
/**
 * The settings the program of a project declares: empty if there are none, nullopt for an unreadable file (reported).
 */
//**************************************************************************************************
optional<ptree> Config::DeclaredSettings(const string& projectName) const
{
  ptree settings;
  const string file = SettingsFile(projectName);
  if (std::error_code ec; file.empty() || !std::filesystem::exists(file, ec)) {
    return settings;
  }
  try {
    read_info(file, settings);
  } catch (const std::exception& e) {
    logger::error("Could not read {} ({}).", file, util::without_final_period(e.what()));
    return std::nullopt;
  }
  return settings;
}

//**************************************************************************************************
/**
 * The declaration of one setting of a project (nullopt if there is none, reported on request).
 */
//**************************************************************************************************
optional<ptree> Config::DeclaredSetting(const string& projectName, const string& name, bool report) const
{
  const auto declared = DeclaredSettings(projectName);
  if (!declared) return std::nullopt;  // reported
  const ptree& settings = *declared;
  if (const auto declaration = settings.find(name); declaration != settings.not_found()) {
    return declaration->second;
  }
  if (report) {
    vector<string> names;
    for (const auto& [setting, declaration] : settings)
      names.push_back(setting);
    logger::error("Project {} has no setting {}{}.", projectName, name,
                  names.empty() ? ": its program declares none, or has not run yet (plot runs it)" : " (settings: " + util::join_strings(names, ", ") + ")");
  }
  return std::nullopt;
}

//**************************************************************************************************
/**
 * What a declared setting takes when the value is not one of them (empty if it is).
 */
//**************************************************************************************************
string Config::AllowedSettingValues(const ptree& declaration, const string& value)
{
  vector<string> choices;
  for (const auto& [key, choice] : declaration)
    if (key == "choice") choices.push_back(choice.data());
  if (!choices.empty()) return (std::find(choices.begin(), choices.end(), value) == choices.end()) ? "one of " + util::join_strings(choices, ", ") : "";
  const string type = declaration.get<string>("type", "text");
  if (type == "switch") return (value == "on" || value == "off") ? "" : "on or off";
  // (a value with blanks around it would be stored and shown with them)
  const bool blanks = !value.empty() && (std::isspace(static_cast<unsigned char>(value.front())) || std::isspace(static_cast<unsigned char>(value.back())));
  if (type == "integer") return (!blanks && ParseInteger(value)) ? "" : fmt::format("an integer from {} to {}", std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max());
  if (type == "number") return (!blanks && ParseNumber(value)) ? "" : "a number";
  return "";
}

//**************************************************************************************************
/**
 * An integer (nullopt otherwise).
 */
//**************************************************************************************************
optional<int> Config::ParseInteger(const string& value)
{
  try {
    return util::string_to_type<int>(value);
  } catch (const std::exception&) {
  }
  return std::nullopt;
}

//**************************************************************************************************
/**
 * A finite number, independent of the locale (nullopt otherwise).
 */
//**************************************************************************************************
optional<double> Config::ParseNumber(const string& value)
{
  try {  // independent of the locale, as the scales
    const double number = util::string_to_type<double>(value);
    if (std::isfinite(number)) return number;
  } catch (const std::exception&) {
  }
  return std::nullopt;
}

//**************************************************************************************************
/**
 * A project name without illegal characters.
 */
//**************************************************************************************************
bool Config::CheckProjectName(const string& projectName)
{
  if (auto illegal = find_illegal_name_char(projectName)) {
    logger::error("Project name '{}' contains illegal character '{}'.", projectName, *illegal);
    return false;
  }
  if (projectName[0] == '-') {  // an option meant for srp (srp init-py --help), and a folder commands take for an option
    logger::error("Project name '{}' begins with '-' (srp help lists the commands).", projectName);
    return false;
  }
  // the name is that of the project's folder in the config folder
  if (projectName.size() > 255) {
    logger::error("Project name '{}…' is too long ({} characters, at most 255).", projectName.substr(0, 20), projectName.size());
    return false;
  }
  if (projectName == "cache") {
    logger::error("Project name 'cache' is taken: the config folder keeps the local copies of remote files under it.");  // CacheFolder()
    return false;
  }
  return true;
}

//**************************************************************************************************
/**
 * A program or output directory: absolute once ~ and environment variables are expanded.
 */
//**************************************************************************************************
bool Config::CheckPath(const string& path)
{
  const auto expandedPath = expand_path(path);
  if (!expandedPath) return false;
  if (std::filesystem::path(*expandedPath).is_relative()) {
    logger::error("The path {} must not be relative.", path);
    return false;
  }
  return true;
}

//**************************************************************************************************
/**
 * The program of a project: a path as CheckPath, which may not exist yet (srp init-* registers before creating it), but is no
 * folder.
 */
//**************************************************************************************************
bool Config::CheckProgram(const string& program)
{
  if (!CheckPath(program)) return false;
  std::error_code ec;
  if (std::filesystem::is_directory(*expand_path(program), ec)) {
    logger::error("The program {} is a folder: give the program file.", program);
    return false;
  }
  // a Python program is run by the interpreter, any other as it is: a source or data file given by mistake
  const std::filesystem::path file = *expand_path(program);
  if (std::filesystem::is_regular_file(file, ec) && file.extension() != ".py" && access(file.c_str(), X_OK) != 0) {
    static const std::set<string> sources{".cpp", ".cxx", ".cc", ".C", ".h"};
    logger::error("{} is no program: give a Python program (.py) or a compiled one{}.", program, sources.count(file.extension().string()) ? " (srp init-cpp builds build/definePlots)" : "");
    return false;
  }
  // may be written afterwards: stored, but said now rather than at every plot
  if (!std::filesystem::exists(*expand_path(program), ec)) logger::warning("The program {} does not exist (yet): plot runs it to define the plots.", program);
  return true;
}

//**************************************************************************************************
/**
 * srp add: registers a project with its program and output directory.
 */
//**************************************************************************************************
bool Config::Add(const string& projectName, const string& program, const string& outputDir)
{
  if (!ProjectsReadable()) return false;
  if (projectName.empty()) {
    logger::error("Specify project name.");
    return false;
  }
  if (!CheckProjectName(projectName)) return false;
  if (Exists(projectName)) {
    logger::error("Project {} already exists. Use srp set {} program <program> to change its program.", projectName, projectName);
    return false;
  }
  if (program.empty()) {
    logger::error("Specify program for project {}.", projectName);
    return false;
  }
  // checked before anything is stored, so that a failing add leaves no project behind
  if (!CheckProgram(program) || (!outputDir.empty() && !CheckPath(outputDir))) return false;
  auto& properties = mProjects[projectName].mProperties;
  properties["program"] = program;
  if (!outputDir.empty()) properties["outdir"] = outputDir;
  mTouchedProjects.insert(projectName);
  if (mCurrentOverride) return true;  // with SCIROOPLOT_PROJECT set, adding a project leaves the selection alone
  mCurrentProject = projectName;
  mCurrentTouched = true;
  return true;
}

//**************************************************************************************************
/**
 * A property of the project (empty if it has none).
 */
//**************************************************************************************************
string Config::Project::Property(const string& property) const
{
  auto it = mProperties.find(property);
  if (it != mProperties.end()) {
    return it->second;
  }
  return {};
}

//**************************************************************************************************
/**
 * Sets a property of a project (program, outdir), checked as for srp add.
 */
//**************************************************************************************************
bool Config::SetProperty(const string& projectName, const string& property, const string& value)
{
  if (!ProjectsReadable()) return false;
  if (projectName.empty()) {
    logger::error("Specify project or use @current.");
    return false;
  }
  if (!Exists(projectName)) {
    ReportUnknown(projectName);
    return false;
  }
  if (property.empty()) {
    logger::error("Specify a property of {}.", projectName);
    return false;
  }
  if (auto illegal = find_illegal_name_char(property)) {
    logger::error("Property '{}' contains illegal character '{}'.", property, *illegal);
    return false;
  }
  if (property == "program" && value.empty()) {
    logger::error("The program of project {} cannot be unset (srp set {} program <path> changes it, srp remove {} removes the project).", projectName, projectName, projectName);
    return false;
  }
  if (property == "program" && !CheckProgram(value)) return false;
  if (property == "outdir" && !value.empty() && !CheckPath(value)) return false;
  auto& properties = mProjects[projectName].mProperties;
  // the program runs again at the next plot when what it defines changes: its stored definitions are made older than it
  auto markOutdated = [&]() {
    const string plotsFile = PlotsFile(projectName);
    struct utimbuf epoch{};
    if (std::error_code ec; std::filesystem::exists(plotsFile, ec) && utime(plotsFile.c_str(), &epoch) != 0) {
      logger::warning("Could not mark the plots of project {} as outdated: touch its program to run it again at the next plot.", projectName);
    }
  };
  // a project folder moved elsewhere: its plots would go on to the old place (the folder is made again there)
  if (const string output = OutputDir(projectName); property == "program" && !output.empty()) {
    const auto projectFolder = std::filesystem::path(output + "/").lexically_normal().parent_path().parent_path();
    auto isInProject = [&projectFolder](const string& file) {
      const string relative = std::filesystem::path(file).lexically_relative(projectFolder).string();
      return !relative.empty() && !util::str_starts_with(relative, "..");
    };
    if (projectFolder.has_relative_path() && isInProject(Program(projectName)) && !isInProject(expand_path(value).value_or(""))) {
      logger::warning("The plots of project {} are still written to {}, beside its former program: srp set {} outdir <folder> changes it.", projectName, output, projectName);
    }
  }
  // another program may be older than the definitions the former one saved
  if (property == "program" && Property(projectName, property) != value) markOutdated();
  if (property != "program" && property != "outdir") {
    // a setting the program declares; a value left from a setting it no longer declares can still be unset (not while the declarations
    // cannot be read: it may be declared)
    if (!DeclaredSettings(projectName)) return false;  // reported
    const bool leftover = value.empty() && !Property(projectName, property).empty();
    const auto declaration = DeclaredSetting(projectName, property, !leftover);
    if (!declaration && !leftover) return false;
    if (declaration) {
      if (const string allowed = value.empty() ? "" : AllowedSettingValues(*declaration, value); !allowed.empty()) {
        logger::error("Invalid {} '{}' of project {} ({}).", property, value, projectName, allowed);
        return false;
      }
      const string defaultValue = declaration->get<string>("default", "");
      const string previous = Property(projectName, property);
      if ((value.empty() ? defaultValue : value) != (previous.empty() ? defaultValue : previous)) markOutdated();
    }
  }
  properties[property] = value;
  mTouchedProperties[projectName].insert(property);
  return true;
}

//**************************************************************************************************
/**
 * A property of a project, as stored (empty if it has none).
 */
//**************************************************************************************************
string Config::Property(const string& projectName, const string& property) const
{
  auto it = mProjects.find(projectName);
  return (it != mProjects.end()) ? it->second.Property(property) : "";
}

//**************************************************************************************************
/**
 * The program of a project, expanded.
 */
//**************************************************************************************************
string Config::Program(const string& projectName) const
{
  return expand_path(Property(projectName, "program")).value_or("");
}

//**************************************************************************************************
/**
 * The output directory of a project, expanded.
 */
//**************************************************************************************************
string Config::OutputDir(const string& projectName) const
{
  return expand_path(Property(projectName, "outdir")).value_or("");
}

//**************************************************************************************************
/**
 * Reads the properties of a project, skipping those with an empty or illegal name.
 */
//**************************************************************************************************
Config::Project::Project(const ptree& tree)
{
  for (const auto& [key, child] : tree) {
    if (!child.empty()) {
      continue;
    }
    if (key.empty()) {
      std::cerr << "Ignoring property with empty name." << std::endl;
      continue;
    }
    if (auto illegal = find_illegal_name_char(key)) {
      std::cerr << "Ignoring property '" << key << "' with illegal character '" << *illegal << "'." << std::endl;
      continue;
    }
    if (auto value = child.get_value_optional<string>()) {
      mProperties[key] = *value;
    }
  }
}

//**************************************************************************************************
/**
 * The properties of the project to store (empty ones left out).
 */
//**************************************************************************************************
ptree Config::Project::GetTree() const
{
  ptree tree;
  for (const auto& [property, value] : mProperties) {
    if (!value.empty()) {
      tree.add(property, mProperties.at(property));
    }
  }
  return tree;
}

//**************************************************************************************************
/**
 * Sets a setting as the srp command of its name does; a bad value is reported and changes nothing.
 */
//**************************************************************************************************
bool Config::SetSetting(const string& key, const string& value)
{
  static const std::map<string, string> hints{{"verbosity", LogLevelNames()},
                                              {"color", ColorModeNames()},
                                              {"plotmode", "srp help lists the modes"},
                                              {"matchmode", "exact | contains"},
                                              {"matchcase", "sensitive | insensitive"},
                                              {"screenscale", "factor above 0, at most 20, e.g. 1.5"},
                                              {"bitmapscale", "factor above 0, at most 20, e.g. 1.5"},
                                              {"cache", "on | on <folder> | results | results <folder> | off"}};
  if (!ApplySetting(key, value).value_or(false)) {
    if (key == "plotmode" && value.find(',') != string::npos) {
      logger::error("{}", invalid_plot_mode_message(value));  // which modes can be given together
    } else {
      logger::error("Invalid {} '{}' ({}).", key, value, hints.at(key));
    }
    return false;
  }
  mChangedSettings.insert(key);
  return true;
}

//**************************************************************************************************
/**
 * The folder of all local copies (remote files, HEPData records).
 */
//**************************************************************************************************
string Config::CacheFolder() const
{
  return (mCacheLocation.empty()) ? (mPath / "cache").string() : (std::filesystem::path(mCacheLocation) / "SciRooPlot").string();
}

//**************************************************************************************************
/**
 * As srp settings shows it: off, or on with the folder of the copies.
 */
//**************************************************************************************************
string Config::CacheSettingValue() const
{
  return (mCacheOn || mKeepResults) ? string((mCacheOn) ? "on" : "results") + " (" + CacheFolder() + ")" : "off";
}

//**************************************************************************************************
/**
 * The verbosity of the process, for the logger (the public headers get the settings they need without the configuration itself).
 */
//**************************************************************************************************
int logger::detail::verbosity()
{
  return Config::Get().Verbosity();
}

//**************************************************************************************************
/**
 * The colour mode of the terminal output, for the logger.
 */
//**************************************************************************************************
int logger::detail::color()
{
  return Config::Get().Color();
}

}  // end namespace SciRooPlot

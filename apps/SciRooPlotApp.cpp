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
#include "SciRooPlot/Plot.h"
#include "SciRooPlot/PlotManager.h"

#include <ROOT/RCsvDS.hxx>
#include <ROOT/RDataFrame.hxx>
#include <TApplication.h>
#include <TBranch.h>
#include <TBrowser.h>
#include <TCanvas.h>
#include <TCanvasImp.h>
#include <TChain.h>
#include <TClass.h>
#include <TColorWheel.h>
#include <TDataType.h>
#include <TEfficiency.h>
#include <TF2.h>
#include <TF3.h>
#include <TFile.h>
#include <TGraph.h>
#include <TGraph2D.h>
#include <TH1.h>
#include <TH2.h>
#include <TH2Poly.h>
#include <TH3.h>
#include <THashList.h>
#include <THnBase.h>
#include <TKey.h>
#include <TQObject.h>
#include <TROOT.h>
#include <TSystem.h>
#include <TTree.h>

#include <boost/property_tree/info_parser.hpp>
#include <boost/version.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <sys/file.h>
#include <tuple>
#include <unistd.h>
#include <vector>

#include "Config.h"
#include "SciRooPlotVersion.h"  // generated at build time (cmake/GitVersion.cmake)
#include "Validation.h"
#include "util/HepData.h"
#include "util/Paths.h"
#include "util/Regex.h"
#include "util/RootContainers.h"
#include "util/ScopeGuard.h"
#include "util/Strings.h"
#include "util/Tables.h"

using boost::property_tree::ptree;
using std::string;
using std::vector;

using namespace SciRooPlot;

// the exit status of srp for a command line it cannot take (no or an unknown command, too few or too many words), as shells use it
constexpr int kUsageError = 2;

int command_help(const vector<string>& words);
int command_info(const vector<string>& words);
int command_settings(const vector<string>& words);
int command_setting(const string& setting, const vector<string>& words);
int command_projects(const vector<string>& words);
int command_confdir(const vector<string>& words);
int command_get(const vector<string>& words);
int command_set(const vector<string>& words);
int command_add(const vector<string>& words);
int command_print(const vector<string>& words);
int command_plot(const vector<string>& words);
int command_compare(const vector<string>& words);
int command_open(const vector<string>& words);
int command_colorwheel(const vector<string>& words);
int command_lock_stdin(const vector<string>& words);
int saved(bool changed);
string setting_value(const string& setting);
std::unique_ptr<TFile> open_root_file(const string& fileName, const string& reads);
bool print_root_file_contents(const string& inputPath, const string& shownPath = "");
bool print_table_contents(const string& fileName);
bool print_data_source(const string& dataSource, const string& path);
std::optional<ptree> stored_data_source(const string& project, const string& dataSource);
TObject* find_in_file(TObject* root, const string& path);
bool is_ntuple_in_file(TObject* root, const string& path);
void walk_contents(TObject* object, const string& path, const std::function<void(const string&, const string&, TObject*)>& onObject, bool readData = true);
std::unique_ptr<TApplication> open_window_application(const string& command);
vector<string> distinguishing_labels(const vector<string>& inputs);

//**************************************************************************************************
/**
 * The srp commands: the words each takes after its name (fewest and most, -1: any number) as srp help shows them, and what runs it
 * (with the words after the name). The settings in the order srp settings shows them; the commands of env.sh only name it.
 */
//**************************************************************************************************
struct command_t {
  enum class Kind {
    Program,  // run by srp
    Setting,  // srp <setting> [<value>]
    Shell     // a function of env.sh
  };
  string name;
  Kind kind;
  int minWords;
  int maxWords;
  string usage;
  std::function<int(const vector<string>&)> run;
};

const vector<command_t>& commands()
{
  using Kind = command_t::Kind;
  auto setting = [](const string& name, int maxWords, const string& usage) { return command_t{name, Kind::Setting, 0, maxWords, usage, [name](const vector<string>& words) { return command_setting(name, words); }}; };
  auto shell = [](const string& name) { return command_t{name, Kind::Shell, 0, -1, "", nullptr}; };
  static const vector<command_t> table{
    {"help", Kind::Program, 0, 0, "", command_help},
    {"info", Kind::Program, 0, 0, "", command_info},
    {"settings", Kind::Program, 0, 0, "", command_settings},
    {"projects", Kind::Program, 0, 1, "[<project>]", command_projects},
    {"select", Kind::Program, 1, 1, "<project>", [](const vector<string>& words) { return saved(Config::GetMutable().Select(words[0])); }},
    {"rename", Kind::Program, 2, 2, "<project> <name>", [](const vector<string>& words) { return saved(Config::GetMutable().Rename(words[0], words[1])); }},
    {"remove", Kind::Program, 1, 1, "<project>", [](const vector<string>& words) { return saved(Config::GetMutable().Remove(words[0])); }},
    {"add", Kind::Program, 1, 3, "<project> <program> [<outdir>] (or srp add <folder>)", command_add},
    {"get", Kind::Program, 2, 2, "<project> <property>", command_get},
    {"set", Kind::Program, 3, 3, "<project> <property> <value>", command_set},
    {"unset", Kind::Program, 2, 2, "<project> <property>", [](const vector<string>& words) { return saved(Config::GetMutable().SetProperty(words[0], words[1], "")); }},
    {"confdir", Kind::Program, 0, 1, "[<project>]", command_confdir},
    {"clean", Kind::Program, 0, 0, "", [](const vector<string>&) { return saved(Config::GetMutable().Clean()); }},
    {"reset", Kind::Program, 0, 0, "", [](const vector<string>&) { return saved(Config::GetMutable().Reset()); }},
    setting("verbosity", 1, "[<level>]"),
    setting("color", 1, "[" + Config::ColorModeNames() + "]"),
    setting("plotmode", 1, "[<mode>]"),
    setting("matchmode", 1, "[exact | contains]"),
    setting("matchcase", 1, "[sensitive | insensitive]"),
    setting("screenscale", 1, "[<factor>]"),
    setting("bitmapscale", 1, "[<factor>]"),
    setting("cache", 2, "[on [<folder>] | results [<folder>] | off]"),
    {"print", Kind::Program, 1, 1, "<file>[:<path>]", command_print},
    {"plot", Kind::Program, 1, -1, "(<file>[:<path>] <pattern> | <file>:<object> ...)", command_plot},
    {"compare", Kind::Program, 2, 3, "<file>[:<path>] <file>[:<path>] [<pattern>]", command_compare},
    {"open", Kind::Program, 1, 1, "<file>", command_open},
    {"colorwheel", Kind::Program, 0, 1, "[<file>]", command_colorwheel},
    {"lock-stdin", Kind::Program, 0, 0, "", command_lock_stdin},  // for env.sh (not in srp help)
    shell("update"),
    shell("reinstall"),
    shell("init-cpp"),
    shell("init-py"),
    shell("example-cpp"),
    shell("example-py"),
    shell("cd"),
    shell("edit"),
    shell("out"),
  };
  return table;
}

//**************************************************************************************************
/**
 * srp: reads the command and its arguments, then runs it.
 */
//**************************************************************************************************
int main(int argc, char* argv[])
{
  // the commands too: an unreadable or looping config folder makes the file system calls throw
  try {
    string configPath = Config::Get().Path();
    if (configPath.empty()) {
      logger::error("No usable config path; check SCIROOPLOT_CONFIG_PATH.");
      return 1;
    }
    std::error_code configError;
    if (std::filesystem::create_directories(configPath, configError)) {
      logger::info("Created config folder: {}.", configPath);
    } else if (configError || !std::filesystem::is_directory(configPath, configError)) {
      logger::error("The config folder {} cannot be used (it is no folder, or cannot be made); check SCIROOPLOT_CONFIG_PATH.", configPath);
      return 1;
    }

    if (argc < 2) {
      logger::error("Not enough arguments (srp help lists the commands).");
      return kUsageError;
    }
    const string name = argv[1];
    const auto command = std::find_if(commands().begin(), commands().end(), [&name](const command_t& c) { return c.name == name; });
    if (command == commands().end()) {
      logger::error("Unknown command {} (srp help lists the commands).", name);
      return kUsageError;
    }
    if (command->kind == command_t::Kind::Shell) {
      logger::error("Source environment script to use this feature.");
      return 1;
    }
    // no options: a word starting with a dash (e.g. a negative number) is an ordinary argument
    vector<string> words(argv + 2, argv + argc);
    const int nWords = static_cast<int>(words.size());
    const string usage = fmt::format("srp {}{}{}", name, command->usage.empty() ? "" : " ", command->usage);
    if (command->maxWords == 0 && nWords > 0) {
      logger::error("Too many arguments for srp {}: it takes none.", name);
      return kUsageError;
    }
    if (command->maxWords > 0 && nWords > command->maxWords) {
      logger::error("Too many arguments for srp {}: {} (quote a value containing spaces).", name, usage);
      return kUsageError;
    }
    if (nWords < command->minWords) {
      logger::error("Not enough arguments for srp {}: {}.", name, usage);
      return kUsageError;
    }
    // @current: the selected project, where a command takes a project
    const bool takesProject = util::str_starts_with(command->usage, "<project>") || util::str_starts_with(command->usage, "[<project>]");
    if (takesProject && !words.empty() && words[0] == "@current" && name == "add") {
      logger::error("A project cannot be called @current.");
      return 1;
    }
    if (takesProject && !words.empty() && words[0] == "@current") {
      words[0] = Config::Get().CurrentProject();
      if (words[0].empty()) {
        logger::error("No project selected (srp select <project> selects one).");
        return 1;
      }
    }
    return command->run(words);
  } catch (std::exception& e) {
    logger::error(R"(Exception "{}", exiting.)", e.what());
    return 1;
  } catch (...) {
    logger::error("Exception of unknown type, exiting.");
    return 1;
  }
}

//**************************************************************************************************
/**
 * The exit status of a command that changes the configuration: 0 if it did and the configuration is saved, 1 with an error reported.
 */
//**************************************************************************************************
int saved(bool changed)
{
  return (changed && Config::GetMutable().Save()) ? 0 : 1;
}

//**************************************************************************************************
/**
 * Help, info, projects and settings: headings, then names and their explanations in two columns.
 */
//**************************************************************************************************
struct listing_t {
  bool firstHeading = true;
  void Heading(const string& title)
  {
    if (!firstHeading) logger::print("");
    firstHeading = false;
    logger::print("{}{}{}", logger::begin_color(logger::Color::Yellow), title, logger::end_color());
  }
  static std::function<void(const string&, const string&)> Rows(int column)
  {
    return [column](const string& name, const string& text) {
      logger::print("  {}{:<{}}{}  {}", logger::begin_color(logger::Color::Cyan), name, column, logger::end_color(), text);
    };
  }
};

//**************************************************************************************************
/**
 * srp help: lists the commands.
 */
//**************************************************************************************************
int command_help(const vector<string>&)
{
  listing_t listing;
  auto heading = [&listing](const string& title) { listing.Heading(title); };
  const auto rows = &listing_t::Rows;
  const auto row = rows(39);
  heading("Projects");
  row("srp projects [<project>]", "all projects or one: program, folders, plots, inputs");
  row("srp select <project>", "select a project");
  row("srp rename <project> <name>", "rename a project");
  row("srp remove <project>", "remove a project (its code is kept)");
  heading("New projects");
  row("srp init-cpp <project> [<dir>]", "minimal C++ skeleton");
  row("srp init-py <project> [<dir>]", "minimal Python skeleton");
  row("srp example-cpp <project> [<dir>]", "commented C++ examples with data");
  row("srp example-py <project> [<dir>]", "commented Python examples with data");
  row("srp add <project> <program> [<outdir>]", "register an existing program");
  row("srp add <folder>", "register the project in a folder, e.g. one of a colleague");
  heading("Project properties");
  row("srp get <project> <property>", "print a property");
  row("srp set <project> <property> <value>", "set a property");
  row("srp unset <project> <property>", "clear a property (a setting: its default)");
  heading("Project folders");
  row("srp confdir [<project>]", "print the config folder");
  row("srp cd [<project>]", "go to the program folder");
  row("srp edit [<project>]", "open the source files");
  row("srp out [<project>]", "open the output folder");
  heading("Plotting");
  row("plot <group> <name> [<mode>]", "create the matching plots");
  row("plot <group> <name> pdf,png", "modes writing a file per plot, several at once");
  heading("Plot modes");
  row("show", "on screen, one after the other");
  row("spread", "on screen, all at once");
  row("pdf eps ps svg png jpg gif", "one image file per plot");
  row("pdf+", "all plots in one pdf, a page with bookmark per plot");
  row("gif+[<centiseconds>[++[<repeats>]]]", "all plots as one animation, ++ loops it");
  row("root+", "all plots (canvases) in one ROOT file");
  row("root html json xml", "one ROOT or web file per plot");
  row("macro", "one ROOT macro per plot");
  row("data", "all input objects in one ROOT file");
  row("print", "the definitions in the terminal");
  row("list", "the names in the terminal");
  heading("Settings");
  row("srp settings", "show the settings (a setting without value: its value)");
  row("srp plotmode <mode>", "default plot mode (initially show)");
  row("srp color (" + Config::ColorModeNames() + ")", "colours of the messages");
  row("srp verbosity <level>", "lowest level of messages shown");
  row("srp matchmode (exact | contains)", "patterns match whole names or parts");
  row("srp matchcase (sensitive | insensitive)", "case sensitivity of the patterns");
  row("srp screenscale <factor>", "size of plots on screen (default 1)");
  row("srp bitmapscale <factor>", "resolution of png/jpg/gif (default 1)");
  row("srp cache (on [<folder>] | results [<folder>] | off)", "local copies of remote inputs, or kept results of trees (default off)");
  heading("Maintenance");
  row("srp info", "installation and build details");
  row("srp update", "update SciRooPlot");
  row("srp reinstall", "reinstall SciRooPlot from scratch");
  row("srp clean", "remove projects whose code is gone");
  row("srp reset", "remove all projects (their code is kept)");
  row("srp help", "this overview");
  heading("Utilities");
  row("srp print <file>[:<path>]", "objects in a ROOT file (below a path), one object with details");
  row("srp print hepdata:<record>[:<table>]", "data names of a HEPData record (or downloaded file)");
  row("srp print <table file>", "data name, rows and column types of a table");
  row("srp print <data source>[:<path>]", "objects of a data source of the current project as read");
  row("srp plot <file>[:<path>] <pattern>", "show the matching objects of a ROOT file on screen");
  row("srp plot <file>:<object> ...", "show objects (of one or several files) in one frame");
  row("srp compare <file> <file> [<pattern>]", "show the histograms two ROOT files share, with ratio");
  row("srp open <file>", "open a ROOT file in a TBrowser");
  row("srp colorwheel [<file>]", "ROOT's colours with their names");
  heading("Environment");
  row("SCIROOPLOT_CONFIG_PATH", "config folder (default ~/.SciRooPlot)");
  row("SCIROOPLOT_PROJECT", "current project of one command, the selection kept");
  row("SCIROOPLOT_OUTDIR", "output folder of one command, the stored one kept");
  row("SCIROOPLOT_VERBOSITY", "<level> of one command, the setting kept");
  row("SCIROOPLOT_STRICT", "1: a run that gives a hint fails (exit status 1)");
  row("SCIROOPLOT_REPORT", "json file a run writes its plots and messages to");
  row("SCIROOPLOT_HEPDATA_SERVER", "server of hepdata:<record> inputs (default https://www.hepdata.net)");
  heading("Arguments");
  row("<project>", "a project name (@current: selected project)");
  row("<property>", "program | outdir | <setting>");
  row("<setting>", "declared and read by the program with Setting");
  row("<group> <name>", "regular expressions for plot groups and names");
  row("<mode>", "one of the plot modes");
  row("<level>", Config::LogLevelNames());
  return 0;
}

//**************************************************************************************************
/**
 * srp open: shows a ROOT file in the browser of ROOT.
 */
//**************************************************************************************************
int command_open(const vector<string>& words)
{
  // ~ and environment variables as in the inputs of data sources
  const auto expanded = util::expand_path(words[0]);
  if (!expanded) return 1;  // reported
  TFile* file = open_root_file(*expanded, "srp open shows ROOT files").release();
  if (!file) return 1;
  gROOT->SetWebDisplay("off");  // the classic browser, as the plots are shown in classic canvases (closing it ends the program)
  auto app = open_window_application("open");
  if (!app) return 1;
  TBrowser* browser = new TBrowser("TBrowser", file, "SciRooPlot", 1200, 1000);
  if (auto* rb = dynamic_cast<TQObject*>(browser->GetBrowserImp())) {
    rb->Connect("CloseWindow()", "TApplication", gApplication, "Terminate()");
  }
  app->Run();
  return 0;
}

//**************************************************************************************************
/**
 * srp plot: shows objects of ROOT files in the shipped look, without a project.
 */
//**************************************************************************************************
int command_plot(const vector<string>& words)
{
  // objects shown in the shipped look, without a project: a file (or a folder in it) is the data source, the names are paths below it
  const string usage = "srp plot <file>[:<path>] <pattern> (one by one) or srp plot <file>:<object> ... (in one frame)";
  const auto record = std::find_if(words.begin(), words.end(), [](const string& word) { return util::is_hepdata_input(word); });
  if (record != words.end()) {
    logger::error("srp plot shows objects of ROOT files: srp print {} lists the data names of the record, which a plotting program reads from a data source {}.", *record, *record);
    return 1;
  }
  // a word naming a file (with a folder or object in it): file and path below it, as the inputs of data sources
  struct input_t {
    string file;
    string path;
  };
  bool readable = true;
  auto fileOf = [&](const string& word) -> std::optional<input_t> {
    const auto expanded = util::expand_path(word);
    if (!expanded) {  // reported
      readable = false;
      return {};
    }
    const auto fileAndPath = util::split_input_path(*expanded);
    if (!util::is_root_input(fileAndPath[0]) && (words.size() != 2 || &word != &words[0])) return {};
    return input_t{fileAndPath[0], (fileAndPath.size() > 1) ? fileAndPath[1] : ""};
  };
  vector<input_t> inputs;
  for (const auto& word : words) {
    if (const auto input = fileOf(word)) inputs.push_back(*input);
  }
  if (!readable) return 1;
  // a file and a pattern, or objects each with their file
  const bool together = inputs.size() == words.size();
  if (!together && (words.size() != 2 || inputs.size() != 1)) {
    logger::error("Cannot tell the objects to show from '{}': {}.", util::join_strings(words, " "), usage);
    return kUsageError;
  }
  // what the reader takes apart (folders, stacks) or reads through projections (trees, n-dimensional histograms) cannot be shown as is
  auto isShown = [](TObject* object, bool isNtuple, const string& name, const string& printLine, const string& browseLine) {
    if (object && util::is_container(object->IsA())) {
      logger::error("{} holds other objects ({}): {} lists them, {} shows them one by one.", name, object->ClassName(), printLine, browseLine);
      return false;
    }
    if (isNtuple || (object && (object->InheritsFrom(TTree::Class()) || object->InheritsFrom(THnBase::Class())))) {
      logger::error("{} is {}: srp plot shows histograms, graphs and functions; {} lists its {}, and a plotting program projects it (Project1D, ...).", name, (isNtuple) ? string("an RNTuple") : fmt::format("a {}", object->ClassName()), printLine, (!isNtuple && object->InheritsFrom(THnBase::Class())) ? "axes" : "columns");
      return false;
    }
    return true;
  };
  auto openFile = [](const string& fileName) { return open_root_file(fileName, "srp plot shows objects of ROOT files"); };
  // 2d data gets the base plot with colour scale; the dimension of an efficiency is not in its class: it is read
  auto is2d = [](const TClass* cl, TObject* root, const string& path) {
    if (cl->InheritsFrom(TEfficiency::Class())) {
      auto* efficiency = dynamic_cast<TEfficiency*>(find_in_file(root, path));
      return efficiency && efficiency->GetDimension() > 1;
    }
    return cl->InheritsFrom(TH2::Class()) || cl->InheritsFrom(TH3::Class()) || cl->InheritsFrom(TF2::Class()) || cl->InheritsFrom(TGraph2D::Class());
  };
  PlotManager plotManager;
  if (together) {
    // one frame: a data source per file, each object by its path in it
    const auto unnamed = std::find_if(inputs.begin(), inputs.end(), [](const input_t& input) { return input.path.empty(); });
    if (unnamed != inputs.end()) {
      logger::error("Name the object of {} to show ({}:<object>).", unnamed->file, unnamed->file);
      return kUsageError;
    }
    vector<string> files;
    size_t n2d{};
    for (size_t i = 0; i < inputs.size(); ++i) {
      const auto& [fileName, path] = inputs[i];
      if (std::find(files.begin(), files.end(), fileName) == files.end()) files.push_back(fileName);
      const auto file = openFile(fileName);
      if (!file) return 1;
      TObject* object = find_in_file(file.get(), path);
      if (!isShown(object, is_ntuple_in_file(file.get(), path), words[i], fmt::format("srp print {}", words[i]), fmt::format("srp plot {} '.+'", words[i]))) return 1;
      if (object && is2d(object->IsA(), file.get(), path)) ++n2d;
    }
    if (inputs.size() > 1 && n2d) {
      logger::error("{} of the {} objects {} 2d data, which is shown alone: srp plot draws 1d histograms, graphs and functions into one frame.", n2d, inputs.size(), (n2d == 1) ? "is" : "are");
      return 1;
    }
    const auto labels = distinguishing_labels(words);
    auto sourceOf = [&](const string& fileName) { return (files.size() == 1) ? string("file") : fmt::format("file{}", std::find(files.begin(), files.end(), fileName) - files.begin() + 1); };
    for (const auto& fileName : files)
      plotManager.AddDataSource(sourceOf(fileName), fileName);
    const string basePlot = (n2d) ? "2d" : "1d";
    plotManager.AddBasePlot(PlotManager::MakeBasePlot(basePlot));
    // named after the object, where they differ after all of them
    string plotName;
    for (const auto& input : inputs) {
      const string name = util::as_plot_name(input.path);
      if (("_" + plotName + "_").find("_" + name + "_") == string::npos) plotName += (plotName.empty() ? "" : "_") + name;
    }
    Plot plot(plotName, "srp", basePlot);
    for (size_t i = 0; i < inputs.size(); ++i) {
      if (inputs.size() == 1) {
        plot[1].AddData(inputs[i].path, sourceOf(inputs[i].file));
      } else {
        plot[1].AddData(inputs[i].path, sourceOf(inputs[i].file), labels[i]);
      }
    }
    if (inputs.size() > 1) plot[1].AddLegend();
    plotManager.AddPlot(plot);
    if (!plotManager.GeneratePlots("show")) return 1;
    return 0;
  }
  const string& source = words[0];
  const string& nameOrPattern = words[1];
  const string input = inputs[0].file + (inputs[0].path.empty() ? "" : ":" + inputs[0].path);
  // the objects to show: the one of the name, and every histogram, graph and function whose path matches the name as a pattern (as plot
  // matches the names of plots); 2d data gets the base plot with colour scale
  struct shown_t {
    string path;
    bool is2d{};
  };
  vector<shown_t> shown;
  {
    const auto file = openFile(inputs[0].file);
    if (!file) return 1;
    TObject* root = find_in_file(file.get(), inputs[0].path);
    // an object given where its folder is expected (srp plot a.root:hPt hEta: objects for one frame are each given with their file)
    if (root && !util::is_container(root->IsA())) {
      logger::error("{} is no folder of {}: srp print {} lists its contents; objects drawn into one frame are each given as <file>:<object>.", inputs[0].path, inputs[0].file, inputs[0].file);
      return 1;
    }
    TObject* object = (root) ? find_in_file(root, nameOrPattern) : nullptr;
    if (!isShown(object, root && is_ntuple_in_file(root, nameOrPattern), nameOrPattern, fmt::format("srp print {}{}{}", source, inputs[0].path.empty() ? ":" : "/", nameOrPattern), fmt::format("srp plot {} '{}/.+'", source, nameOrPattern))) return 1;
    const util::RegexMatcher pattern(nameOrPattern, Config::Get().MatchContains(), Config::Get().MatchCaseInsensitive());
    if (root && util::is_container(root->IsA()) && pattern.IsValid()) {
      // by the keys of the file: only what is shown is read
      const auto listObject = [&](const string& path, const string& className, TObject*) {
        const TClass* cl = TClass::GetClass(className.data());
        const bool showable = cl && (cl->InheritsFrom(TH1::Class()) || cl->InheritsFrom(TGraph::Class()) || cl->InheritsFrom(TGraph2D::Class()) || cl->InheritsFrom(TF1::Class()) || cl->InheritsFrom(TEfficiency::Class()));
        if (path == nameOrPattern) {
          object = nullptr;  // in its place among the others
          shown.push_back({path, cl && is2d(cl, root, path)});
        } else if (showable && pattern.Matches(path)) {
          shown.push_back({path, is2d(cl, root, path)});
        }
      };
      walk_contents(root, "", listObject, false);
    }
    if (object) shown.insert(shown.begin(), {nameOrPattern, is2d(object->IsA(), root, nameOrPattern)});
    if (shown.empty() && nameOrPattern.find_first_of("*+?()[]{}|^$\\") != string::npos) {
      const string wildcardHint = util::RegexMatcher::WildcardHint({{"", nameOrPattern}});
      const string hint = wildcardHint.empty() ? fmt::format(" (srp print {} lists the objects)", source) : wildcardHint;
      if (pattern.IsValid()) {
        logger::error("No histogram, graph or function of {} matches '{}'{}.", source, nameOrPattern, hint);
      } else {
        logger::error("'{}' is not a valid pattern{}.", nameOrPattern, hint);
      }
      return 1;
    }
    if (shown.empty()) shown.push_back({nameOrPattern, false});  // a name that is not there: reported by the plot
  }
  plotManager.AddDataSource("file", input);
  std::set<string> plotNames, basePlots;
  for (const auto& [path, in2d] : shown) {
    string plotName = util::as_plot_name(path);
    while (!plotNames.insert(plotName).second)
      plotName += "_";
    const string basePlot = (in2d) ? "2d" : "1d";
    if (basePlots.insert(basePlot).second) plotManager.AddBasePlot(PlotManager::MakeBasePlot(basePlot));
    Plot plot(plotName, "srp", basePlot);
    plot[1].AddData(path, "file");
    plotManager.AddPlot(plot);
  }
  if (!plotManager.GeneratePlots("show")) return 1;
  return 0;
}

//**************************************************************************************************
/**
 * srp compare: the histograms of the same name in two files (or folders in them). The 1d ones are shown one by one, both in one frame
 * with the ratio second / first below, those that differ first; a summary in the terminal names what differs and what only one has.
 */
//**************************************************************************************************
int command_compare(const vector<string>& words)
{
  const util::RegexMatcher pattern((words.size() > 2) ? words[2] : ".*", Config::Get().MatchContains(), Config::Get().MatchCaseInsensitive());
  if (!pattern.IsValid()) {
    logger::error("'{}' is not a valid pattern{}.", words[2], util::RegexMatcher::WildcardHint({{"", words[2]}}));
    return 1;
  }
  // the histograms of a file or folder by their paths below it, in the order of the file
  struct side_t {
    string input;
    std::unique_ptr<TFile> file;
    TObject* root{};
    vector<string> paths;
    std::set<string> known;
  };
  side_t sides[2];
  for (size_t i = 0; i < 2; ++i) {
    side_t& side = sides[i];
    const auto expanded = util::expand_path(words[i]);  // as in the inputs of data sources
    if (!expanded) return 1;                            // reported
    side.input = *expanded;
    const auto fileAndFolder = util::split_input_path(side.input);
    side.file = open_root_file(fileAndFolder[0], "srp compare shows histograms of ROOT files");
    if (!side.file) return 1;
    side.root = find_in_file(side.file.get(), (fileAndFolder.size() > 1) ? fileAndFolder[1] : "");
    if (!side.root || !util::is_container(side.root->IsA())) {
      logger::error("{} is no folder of {}: srp print {} lists its contents.", fileAndFolder[1], fileAndFolder[0], fileAndFolder[0]);
      return 1;
    }
    // by the keys of the file: only the histograms both have are read
    const auto listHistogram = [&](const string& path, const string& className, TObject*) {
      const TClass* cl = TClass::GetClass(className.data());
      if (cl && cl->InheritsFrom(TH1::Class()) && pattern.Matches(path) && side.known.insert(path).second) side.paths.push_back(path);
    };
    walk_contents(side.root, "", listHistogram, false);
  }
  // contents and errors of every cell (the under- and overflow too), the binning and the labels of the bins
  auto differ = [](const TH1* first, const TH1* second) {
    if (first->GetDimension() != second->GetDimension() || first->GetNcells() != second->GetNcells()) return true;
    auto same = [](double_t a, double_t b) { return a == b || (std::isnan(a) && std::isnan(b)); };
    const TAxis* axes[2][3] = {{first->GetXaxis(), first->GetYaxis(), first->GetZaxis()}, {second->GetXaxis(), second->GetYaxis(), second->GetZaxis()}};
    for (int32_t dim = 0; dim < first->GetDimension(); ++dim) {
      if (axes[0][dim]->GetNbins() != axes[1][dim]->GetNbins()) return true;
      for (int32_t bin = 1; bin <= axes[0][dim]->GetNbins() + 1; ++bin) {
        if (!same(axes[0][dim]->GetBinLowEdge(bin), axes[1][dim]->GetBinLowEdge(bin))) return true;
      }
      if (!axes[0][dim]->GetLabels() && !axes[1][dim]->GetLabels()) continue;
      for (int32_t bin = 1; bin <= axes[0][dim]->GetNbins(); ++bin) {
        if (std::strcmp(axes[0][dim]->GetBinLabel(bin), axes[1][dim]->GetBinLabel(bin)) != 0) return true;
      }
    }
    for (int32_t cell = 0; cell < first->GetNcells(); ++cell) {
      if (!same(first->GetBinContent(cell), second->GetBinContent(cell)) || !same(first->GetBinError(cell), second->GetBinError(cell))) return true;
    }
    return false;
  };
  struct shared_t {
    string path;
    bool differs{};
    bool is1d{};
  };
  // a histogram by its path: one of a directory is read alone and owned by the caller, one of a collection (a list, a folder, a stack) stays
  // in it; the collection, read as a whole, is kept for its other histograms
  struct folder_t {
    std::optional<string> path;
    TObject* object{};
  };
  folder_t folders[2];
  auto readHistogram = [&](size_t i, const string& path) {
    const auto [folderPath, name] = util::split_path(path);
    folder_t& folder = folders[i];
    if (folder.path != folderPath) folder = {folderPath, find_in_file(sides[i].root, folderPath)};
    std::shared_ptr<TH1> hist(dynamic_cast<TH1*>(find_in_file(folder.object, name)), [isOwned = dynamic_cast<TDirectory*>(folder.object) != nullptr](TH1* h) {
      if (isOwned) delete h;
    });
    return hist;
  };
  vector<shared_t> shared;
  size_t nDiffering{};
  for (const auto& path : sides[0].paths) {
    if (!sides[1].known.count(path)) continue;
    const auto first = readHistogram(0, path);
    const auto second = readHistogram(1, path);
    if (!first || !second) continue;
    shared.push_back({path, differ(first.get(), second.get()), first->GetDimension() == 1 && second->GetDimension() == 1});
    if (shared.back().differs) ++nDiffering;
  }
  const auto labels = distinguishing_labels({words[0], words[1]});
  if (shared.empty()) {
    const string hint = (words.size() > 2) ? fmt::format(" matching '{}'{}", words[2], util::RegexMatcher::WildcardHint({{"", words[2]}})) : "";
    logger::error("{} and {} have no histogram of the same name{}.", words[0], words[1], hint);
    return 1;
  }
  logger::print("{} in both {} and {}: {}", util::plural(shared.size(), "histogram"), labels[0], labels[1], (nDiffering == 0) ? "none differs" : ((nDiffering == 1) ? "1 differs" : fmt::format("{} differ", nDiffering)));
  for (const auto& histogram : shared) {
    if (histogram.differs) logger::print("- differs: {}{}", histogram.path, histogram.is1d ? "" : " (not 1d: not shown)");
  }
  for (size_t i = 0; i < 2; ++i) {
    for (const auto& path : sides[i].paths) {
      if (!sides[1 - i].known.count(path)) logger::print("- only in {}: {}", labels[i], path);
    }
  }
  // those that differ first; the group, shown in the title of the window, says which they are
  PlotManager plotManager;
  plotManager.AddDataSource("first", sides[0].input);
  plotManager.AddDataSource("second", sides[1].input);
  plotManager.AddBasePlot(PlotManager::MakeBasePlot("1d_ratio"));
  std::set<string> plotNames;
  for (const bool differing : {true, false}) {
    for (const auto& histogram : shared) {
      if (histogram.differs != differing || !histogram.is1d) continue;
      string plotName = util::as_plot_name(histogram.path);
      while (!plotNames.insert(plotName).second)
        plotName += "_";
      Plot plot(plotName, (differing) ? "differs" : "identical", "1d_ratio");
      plot[1].AddData(histogram.path, "first", labels[0]);
      plot[1].AddData(histogram.path, "second", labels[1]);
      plot[1].AddLegend();
      plot[2].AddRatio({histogram.path, "second"}, {histogram.path, "first"}).SetColor(kP10Blue);  // as the second histogram above (the second default colour)
      plot[2]['Y'].SetTitle(labels[1] + " / " + labels[0]);
      plotManager.AddPlot(plot);
    }
  }
  if (plotNames.empty()) return 0;  // nothing that can be shown
  if (!plotManager.GeneratePlots("show")) return 1;
  return 0;
}

//**************************************************************************************************
/**
 * srp lock-stdin: waits for the exclusive lock of the file opened as standard input. The shell that opened it holds the lock until it
 * closes the file or ends (plot in env.sh; macOS has no command flock).
 */
//**************************************************************************************************
int command_lock_stdin(const vector<string>&)
{
  return (flock(STDIN_FILENO, LOCK_EX) == 0) ? 0 : 1;
}

//**************************************************************************************************
/**
 * srp colorwheel: shows the colours of ROOT or saves them to a file.
 */
//**************************************************************************************************
int command_colorwheel(const vector<string>& words)
{
  // optional: save the wheel instead of showing it (~ and environment variables expanded, as ROOT would when saving)
  const auto expanded = util::expand_path(words.empty() ? "" : words[0]);
  if (!expanded) return 1;  // reported
  const string fileName = *expanded;
  if (!fileName.empty()) {
    // ROOT writes PostScript for any other ending (it compares them case-sensitively: .PNG too; .tif too, .tiff it cannot write)
    static const std::set<string> imageEndings = {".png", ".jpg", ".jpeg", ".gif", ".bmp", ".xpm", ".svg", ".pdf", ".eps", ".ps"};
    if (!imageEndings.count(std::filesystem::path(fileName).extension().string())) {
      logger::error("Cannot write the colour wheel to {}: give a file name ending in .png, .pdf, .svg, .eps, .jpg or .gif (in lower case).", fileName);
      return 1;
    }
    // said here once: ROOT reports it several times
    const string folder = std::filesystem::path(fileName).parent_path().string();
    if (std::error_code ec; !folder.empty() && !std::filesystem::is_directory(folder, ec)) {
      logger::error("Cannot write the colour wheel to {}: there is no folder {}.", fileName, folder);
      return 1;
    }
  }
  std::unique_ptr<TApplication> app;
  if (fileName.empty()) {
    app = open_window_application("colorwheel");
    if (!app) return 1;
  } else {
    gROOT->SetBatch(true);
  }
  auto* canvas = new TCanvas("colorwheel", "ROOT colour wheel", 800, 800);
  auto* wheel = new TColorWheel();
  wheel->SetCanvas(canvas);
  wheel->Draw();
  canvas->SetFillColor(kWhite);  // instead of the background colour TColorWheel gives the canvas
  canvas->SetFillStyle(1001);
  canvas->Update();
  if (!fileName.empty()) {
    canvas->SetCanvasSize(800, 800);  // the drawing area, without the window frame
    std::error_code removeError;
    std::filesystem::remove(fileName, removeError);  // ROOT reports a failed write but returns nothing: the file must be new
    {
      auto quiet = util::ignore_root_messages_below(kWarning);  // ROOT's "Info in <TCanvas::Print>: ... has been created"
      canvas->SaveAs(fileName.data());
    }
    std::error_code existsError;
    if (!std::filesystem::is_regular_file(fileName, existsError)) {
      logger::error("Could not write the colour wheel to {}.", fileName);
      return 1;
    }
    return 0;
  }
  canvas->ToggleEventStatus();  // the status bar names the colour under the mouse
  if (auto* imp = dynamic_cast<TQObject*>(canvas->GetCanvasImp())) {
    imp->Connect("CloseWindow()", "TApplication", gApplication, "Terminate()");
  }
  app->Run();
  return 0;
}

//**************************************************************************************************
/**
 * The project in a folder made by srp init-* or like it, for srp add <folder>: the name is the one its program passes to PlotManager,
 * the program the Python file doing so, or the executable CMakeLists.txt makes, in build/. Reported if there is none or more than one.
 */
//**************************************************************************************************
std::optional<std::pair<string, string>> project_in_folder(const std::filesystem::path& folder)
{
  auto textOf = [](const std::filesystem::path& file) {
    std::ifstream stream(file);
    std::stringstream text;
    text << stream.rdbuf();
    return text.str();
  };
  // PlotManager("name") at the start of a line or after code, not in a comment
  static const std::regex namePython(R"re(^[^#\n]*\bPlotManager\s*\(\s*["']([^"'\n]+)["'])re", std::regex::multiline);
  static const std::regex nameCpp(R"re(^(?!\s*(//|\*))[^\n]*\bPlotManager\s*\w*\s*[({]\s*"([^"\n]+)")re", std::regex::multiline);
  static const std::regex executable(R"re(^[^#\n]*\badd_(?:plotting_)?executable\s*\(\s*([\w.+-]+))re", std::regex::multiline);
  string cppProgram;
  std::smatch match;
  const string cmake = textOf(folder / "CMakeLists.txt");
  if (std::regex_search(cmake, match, executable)) cppProgram = (folder / "build" / match[1].str()).string();
  std::set<std::pair<string, string>> found;
  std::error_code ec;
  for (std::filesystem::directory_iterator entry(folder, ec), end; !ec && entry != end; entry.increment(ec)) {
    const string ending = entry->path().extension().string();
    const bool isPython = (ending == ".py");
    if (!isPython && (cppProgram.empty() || (ending != ".cpp" && ending != ".cxx" && ending != ".cc"))) continue;
    const string text = textOf(entry->path());
    if (std::regex_search(text, match, isPython ? namePython : nameCpp)) found.emplace(match[isPython ? 1 : 2].str(), isPython ? entry->path().string() : cppProgram);
  }
  if (found.size() == 1) return *found.begin();
  if (found.empty()) {
    logger::error("No program in folder {} names its project (PlotManager(\"<project>\")): register it with srp add <project> <program> [<outdir>].", folder.string());
  } else {
    vector<string> commands;
    for (const auto& [name, program] : found) {
      commands.push_back(fmt::format("srp add {} {}", name, program));
    }
    logger::error("Several programs in folder {}, register the one meant: {}.", folder.string(), util::join_strings(commands, " or "));
  }
  return std::nullopt;
}

//**************************************************************************************************
/**
 * srp add. The new project is the current one, which is said once it is stored. With a folder alone, its project with the output folder
 * srp init-* would give it.
 */
//**************************************************************************************************
int command_add(const vector<string>& words)
{
  string name = words[0], program, outputDir;
  if (words.size() > 1) {
    program = words[1];
    if (words.size() > 2) outputDir = words[2];
  } else {
    const auto expanded = util::expand_path(name);
    if (!expanded) return 1;  // reported
    std::error_code ec;
    if (!std::filesystem::is_directory(*expanded, ec)) {
      logger::error("Not enough arguments for srp add: srp add <project> <program> [<outdir>], or srp add <folder> with the folder of a project.");
      return kUsageError;
    }
    auto folder = std::filesystem::absolute(*expanded).lexically_normal();
    if (!folder.has_filename()) folder = folder.parent_path();  // given with a / at its end
    const auto found = project_in_folder(folder);
    if (!found) return 1;
    std::tie(name, program) = *found;
    outputDir = (folder / "output").string();
  }
  const int status = saved(Config::GetMutable().Add(name, program, outputDir));
  if (status != 0) return status;
  if (words.size() == 1) logger::info("Added project {}: program {}, output folder {}.", name, program, outputDir);
  if (Config::Get().CurrentProject() == name) logger::info("Selecting project {}.", name);
  return status;
}

//**************************************************************************************************
/**
 * srp settings: lists the settings with their current values.
 */
//**************************************************************************************************
int command_settings(const vector<string>&)
{
  listing_t listing;
  auto heading = [&listing](const string& title) { listing.Heading(title); };
  const auto rows = &listing_t::Rows;
  // named as the srp commands that change them
  const auto row = rows(15);
  heading("Settings");
  for (const auto& command : commands()) {
    if (command.kind == command_t::Kind::Setting) row(command.name, setting_value(command.name));
  }
  row("current project", Config::Get().CurrentProject().empty() ? "none" : Config::Get().CurrentProject());
  return 0;
}

//**************************************************************************************************
/**
 * srp info: shows the version, the installation and what it was built with.
 */
//**************************************************************************************************
int command_info(const vector<string>&)
{
  listing_t listing;
  auto heading = [&listing](const string& title) { listing.Heading(title); };
  const auto rows = &listing_t::Rows;
  auto getenv = [](const char* name) {
    const char* value = std::getenv(name);
    return value ? value : "<not set>";
  };
  const auto row = rows(15);
  heading(fmt::format("SciRooPlot {}", SCIROOPLOT_VERSION));
  heading("Installation");
  row("prefix", getenv("SCIROOPLOT_ROOT"));
  row("programs", getenv("SCIROOPLOT_BIN"));
  row("library", getenv("SCIROOPLOT_LIB"));
  const std::filesystem::path sourceDir(getenv("SCIROOPLOT_SOURCE_DIR"));
  if (std::filesystem::exists(sourceDir)) row("source", std::filesystem::canonical(sourceDir).string());
  row("env script", getenv("SCIROOPLOT_ENV"));
  heading("Configuration");
  row("folder", Config::Get().Path().string() + (std::getenv("SCIROOPLOT_CONFIG_PATH") ? "  (SCIROOPLOT_CONFIG_PATH)" : "  (default)"));
  row("current project", Config::Get().CurrentProject().empty() ? "none" : Config::Get().CurrentProject());
  heading("Dependencies");
  row("ROOT", fmt::format("{}  {}", SCIROOPLOT_ROOT_VERSION, SCIROOPLOT_ROOT_EXECUTABLE));
  row("Python", getenv("SCIROOPLOT_PYTHON_EXECUTABLE"));
  string boostVersion = BOOST_LIB_VERSION;
  std::replace(boostVersion.begin(), boostVersion.end(), '_', '.');
  row("Boost", boostVersion);
  row("fmt", fmt::format("{}.{}.{}  {}", FMT_VERSION / 10000, FMT_VERSION / 100 % 100, FMT_VERSION % 100, SCIROOPLOT_FMT_INFO));
  row("pybind11", SCIROOPLOT_PYBIND11_INFO);
  heading("Build");
  row("type", SCIROOPLOT_BUILD_TYPE);
  row("commit", SCIROOPLOT_GIT_DESCRIBE);
  row("compiler", SCIROOPLOT_CXX_COMPILER);
  return 0;
}

//**************************************************************************************************
/**
 * srp projects: lists all projects, or shows one.
 */
//**************************************************************************************************
int command_projects(const vector<string>& words)
{
  const string project = words.empty() ? "" : words[0];
  listing_t listing;
  auto heading = [&listing](const string& title) { listing.Heading(title); };
  const auto rows = &listing_t::Rows;
  if (!project.empty() && !Config::Get().Exists(project)) {
    Config::Get().ReportUnknown(project);
    return 1;
  }
  // without a project: every project, the current one marked
  const vector<string> projects = project.empty() ? Config::Get().ProjectNames() : vector<string>{project};
  if (projects.empty() && Config::Get().ProjectsFileUnreadable()) {
    logger::error("Cannot list the projects: {} could not be read. Fix or remove it.", Config::Get().ProjectsFile());
    return 1;
  }
  if (projects.empty()) {
    logger::print("No projects yet: srp init-py <project>, srp init-cpp <project> or srp add <project> <program>.");
    return 0;
  }
  bool readable = true;
  for (const string& name : projects) {
    // the tab-completion list has one line <name>,<group> per plot
    size_t nPlots = 0;
    std::set<string> groups;
    std::ifstream plotList(Config::Get().ProjectPath(name) / "tabcomp.csv");
    for (string line; std::getline(plotList, line);) {
      if (line.empty()) continue;
      ++nPlots;
      groups.insert(line.substr(line.rfind(',') + 1));
    }
    size_t nDataSources = 0;
    size_t nInputs = 0;
    if (std::filesystem::exists(Config::Get().DataSourcesFile(name))) {
      ptree dataSources;
      try {
        boost::property_tree::read_info(Config::Get().DataSourcesFile(name), dataSources);
        nDataSources = dataSources.size();
        for (const auto& [sourceName, dataSource] : dataSources)
          nInputs += dataSource.count("INPUT");
      } catch (const boost::property_tree::ptree_error& e) {
        logger::error("Could not read {} ({}).", Config::Get().DataSourcesFile(name), util::without_final_period(e.what()));
        readable = false;
      }
    }
    string lastSaved = "never";
    if (FileStat_t fileStat; gSystem->GetPathInfo(Config::Get().PlotsFile(name).data(), fileStat) == 0) {
      const std::time_t time = fileStat.fMtime;
      std::tm localTime{};
      char buffer[32];
      if (time == 0) {  // made older than the program by srp set
        lastSaved = "before a setting or the program was set (plot runs the program again)";
      } else if (localtime_r(&time, &localTime) && std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M", &localTime)) {
        lastSaved = buffer;
      }
    }
    // program and output folder first, then the settings the program declares, values left from settings it no longer declares,
    // then what the program saved
    auto properties = Config::Get().Properties(name);
    const auto declared = Config::Get().DeclaredSettings(name);
    if (!declared) readable = false;
    const ptree settings = declared.value_or(ptree{});
    size_t width = 12;
    for (const auto& [property, value] : properties)
      width = std::max(width, property.size());
    for (const auto& [setting, declaration] : settings)
      width = std::max(width, setting.size());
    const auto row = rows(static_cast<int>(width));
    const bool markCurrent = project.empty() && name == Config::Get().CurrentProject();
    heading(fmt::format("Project {}{}", name, markCurrent ? "  (current)" : ""));
    for (const char* property : {"program", "outdir"}) {
      auto it = properties.find(property);
      row(property, it == properties.end() || it->second.empty() ? "-" : it->second);
      if (it != properties.end()) properties.erase(it);
    }
    // the value (with the default where it differs), the descriptions aligned behind
    vector<std::tuple<string, string, string>> settingRows;
    size_t valueWidth = 0;
    for (const auto& [setting, declaration] : settings) {
      const string defaultValue = declaration.get<string>("default", "");
      auto it = properties.find(setting);
      const string value = (it == properties.end() || it->second.empty()) ? defaultValue : it->second;
      // a value the declaration no longer allows: the program uses the default
      const string allowed = Config::AllowedSettingValues(declaration, value);
      string shown;
      if (!allowed.empty()) {
        shown = (defaultValue.empty() ? "-" : defaultValue) + "  (the value set, " + value + ", is not " + allowed + ")";
      } else {
        shown = (value.empty() ? "-" : value) + ((value == defaultValue) ? "" : "  (default " + (defaultValue.empty() ? "-" : defaultValue) + ")");
      }
      valueWidth = std::max(valueWidth, shown.size());
      settingRows.emplace_back(setting, shown, declaration.get<string>("description", ""));
      if (it != properties.end()) properties.erase(it);
    }
    for (const auto& [setting, shown, description] : settingRows)
      row(setting, description.empty() ? shown : fmt::format("{:<{}}  {}", shown, valueWidth, description));
    for (const auto& [property, value] : properties)
      if (!value.empty()) row(property, value + "  (not a setting of the program: srp unset removes it)");
    row("plots", fmt::format("{} in {}", nPlots, util::plural(groups.size(), "group")));
    row("data sources", fmt::format("{} with {}", nDataSources, util::plural(nInputs, "input")));
    row("last saved", lastSaved);
  }
  if (!readable) return 1;
  return 0;
}

//**************************************************************************************************
/**
 * srp get: prints a property or declared setting of a project.
 */
//**************************************************************************************************
int command_get(const vector<string>& words)
{
  const string& project = words[0];
  const string& property = words[1];
  if (!Config::Get().Exists(project)) {
    Config::Get().ReportUnknown(project);
    return 1;
  }
  if (property == "program" || property == "outdir") {
    const string path = (property == "program") ? Config::Get().Program(project) : Config::Get().OutputDir(project);
    if (path.empty() && !Config::Get().Property(project, property).empty()) return 1;  // the path could not be expanded (reported)
    std::cout << path << std::endl;
  } else {
    const auto declaration = Config::Get().DeclaredSetting(project, property);
    if (!declaration) return 1;
    const string value = Config::Get().Property(project, property);
    const string defaultValue = declaration->get<string>("default", "");
    // a value the declaration no longer allows: the program uses the default
    if (const string allowed = Config::AllowedSettingValues(*declaration, value); !value.empty() && !allowed.empty()) {
      logger::warning("The value '{}' set for setting {} of project {} is not {}: the default '{}' is used.", value, property, project, allowed, defaultValue);
      std::cout << defaultValue << std::endl;
    } else {
      std::cout << (value.empty() ? defaultValue : value) << std::endl;
    }
  }
  return 0;
}

//**************************************************************************************************
/**
 * srp set: changes a property or declared setting of a project.
 */
//**************************************************************************************************
int command_set(const vector<string>& words)
{
  return saved(Config::GetMutable().SetProperty(words[0], words[1], words[2]));
}

//**************************************************************************************************
/**
 * srp confdir: also the folder of a project saved by its program but not yet added (env.sh reads plots.info there).
 */
//**************************************************************************************************
int command_confdir(const vector<string>& words)
{
  const string project = words.empty() ? "" : words[0];
  const bool unknown = find_illegal_name_char(project) || (!Config::Get().Exists(project) && !std::filesystem::is_directory(Config::Get().ProjectPath(project)));
  if (!project.empty() && unknown) {
    Config::Get().ReportUnknown(project);
    return 1;
  }
  std::cout << ((project.empty()) ? Config::Get().Path().string() : Config::Get().ProjectPath(project).string()) << std::endl;
  return 0;
}

//**************************************************************************************************
/**
 * srp <setting> [<value>]: without a value the current one.
 */
//**************************************************************************************************
int command_setting(const string& setting, const vector<string>& words)
{
  if (words.empty()) {
    std::cout << setting_value(setting) << std::endl;
    return 0;
  }
  // srp cache on <folder>: the folder is the argument after on (a relative folder is taken from the working directory, as the paths of
  // srp add and srp set)
  const string& folder = (words.size() > 1) ? words[1] : "";
  const bool relativeFolder = !folder.empty() && folder[0] != '/' && folder[0] != '~';
  const string value = (folder.empty()) ? words[0] : words[0] + " " + ((relativeFolder) ? std::filesystem::absolute(folder).lexically_normal().string() : folder);
  return saved(Config::GetMutable().SetSetting(setting, value));
}

//**************************************************************************************************
/**
 * srp print: a HEPData record, a table, a data source of the current project (unless a file of that name exists) or a ROOT file.
 */
//**************************************************************************************************
int command_print(const vector<string>& words)
{
  const string& input = words[0];
  if (util::is_hepdata_input(input)) {
    // a data name as the listing gives it (Table 1/y1): its details, as those of an object of a ROOT file
    static const std::regex dataName(R"(.+/(y\d+|(Graph|Hist)[123]D_y\d+)[^/]*)");
    const auto [record, name] = util::split_hepdata_input(input);
    if (std::regex_match(name, dataName)) {
      if (const auto copy = util::hepdata_copy(record, Config::Get().CacheFolder())) return print_root_file_contents(*copy + ":" + util::hepdata_table_name(name)) ? 0 : 1;
    }
    return util::print_hepdata(input, Config::Get().CacheFolder()) ? 0 : 1;
  }
  const auto fileName = util::expand_path(input);  // as in the inputs of data sources
  if (util::has_table_ending(input)) return (fileName && print_table_contents(*fileName)) ? 0 : 1;
  const string sourceName = input.substr(0, input.find(':'));
  std::error_code existsError;
  const bool isFile = fileName && !util::split_input_path(*fileName)[0].empty() && std::filesystem::is_regular_file(util::split_input_path(*fileName)[0], existsError);
  if (!isFile && !Config::Get().CurrentProject().empty() && stored_data_source(Config::Get().CurrentProject(), sourceName)) {
    return print_data_source(sourceName, (input.find(':') == string::npos) ? "" : input.substr(input.find(':') + 1)) ? 0 : 1;
  }
  return (fileName && print_root_file_contents(*fileName)) ? 0 : 1;
}

//**************************************************************************************************
/**
 * The current value of a setting, as srp settings shows it.
 */
//**************************************************************************************************
string setting_value(const string& setting)
{
  const Config& config = Config::Get();
  if (setting == "verbosity") return Config::LogLevelName(config.VerbositySetting());
  if (setting == "color") return Config::ColorModeName(config.Color());
  if (setting == "plotmode") return config.PlotMode();
  if (setting == "matchmode") return config.MatchContains() ? "contains" : "exact";
  if (setting == "matchcase") return config.MatchCaseInsensitive() ? "insensitive" : "sensitive";
  if (setting == "screenscale") return fmt::format("{}", config.ScreenScale());
  if (setting == "cache") return config.CacheSettingValue();
  return fmt::format("{}", config.BitmapScale());
}

//**************************************************************************************************
/**
 * srp print <table file>: the data name of a table, its rows, delimiter and each column with the type the reader of the data sources
 * gives it (false with an error).
 */
//**************************************************************************************************
bool print_table_contents(const string& fileName)
{
  std::error_code existsError;
  if (!std::filesystem::exists(fileName, existsError)) {
    logger::error("Could not find file {}.", fileName);
    return false;
  }
  const auto file = util::open_table(fileName);
  if (!file) return false;
  ULong64_t nRows = 0;
  try {
    ROOT::RDataFrame table = ROOT::RDF::FromCSV(file->fileName, file->options);  // throws for a table whose columns it cannot type
    nRows = *table.Count();                                                      // reads every value: a cell not of its column's type throws
  } catch (const std::exception& e) {
    // ROOT's reason is the bare name of the conversion that failed (stoll, stod): left out, it says nothing to a user
    const string reason = util::without_final_period(e.what());
    if (reason.find("infer column types") != string::npos) {
      logger::error("Could not read table {}: the types of its columns cannot be told from its first row.", fileName);
    } else {
      logger::error("Could not read table {}: it contains a value that does not match the type of its column{}.", fileName, (reason.find(' ') == string::npos) ? "" : " (" + reason + ")");
    }
    return false;
  }
  const char delimiter = file->options.fDelimiter;
  const string delimiterName = (delimiter == '\t') ? "tabs" : ((delimiter == ' ') ? "spaces" : fmt::format("'{}'", delimiter));
  logger::print("- [table] {}: {}, separated by {}", std::filesystem::path(fileName).stem().string(), util::plural(nRows, "row"), delimiterName);
  const ROOT::RDF::RCsvDS columns(file->fileName, file->options);  // in the order of the file
  for (const auto& column : columns.GetColumnNames())
    logger::print("  -> {} ({})", column, columns.GetTypeName(column));
  return true;
}

//**************************************************************************************************
/**
 * The object at a path below a file, directory or collection, found as the reader does: the latest directory, folder or collection of a
 * name (a newer key of the name holding data does not hide it), the value of a map under its key (null if there is none).
 */
//**************************************************************************************************
TObject* find_in_file(TObject* root, const string& path)
{
  TObject* current = root;
  for (const string& part : util::path_levels(path)) {
    if (!current) return nullptr;
    if (auto* directory = dynamic_cast<TDirectory*>(current)) {
      TKey* key = util::find_container_key(directory, part);
      TClass* keyClass = (key) ? util::readable_class(key) : nullptr;
      if (!keyClass) return nullptr;
      current = (keyClass->InheritsFrom(TDirectory::Class())) ? static_cast<TObject*>(util::open_directory(directory, key)) : key->ReadObj();
    } else if (util::is_container(current->IsA())) {
      TObject* found{};
      util::for_each_item(current, [&](const string& name, TObject* item) {
        if (name == part) found = item;
        return found != nullptr;
      });
      current = found;
    } else {
      return nullptr;
    }
  }
  return current;
}

//**************************************************************************************************
/**
 * Whether a path below a file or directory names an RNTuple: it is no TObject, so find_in_file has nothing to return for it.
 */
//**************************************************************************************************
bool is_ntuple_in_file(TObject* root, const string& path)
{
  const auto [folder, name] = util::split_path(path);
  auto* directory = dynamic_cast<TDirectory*>(find_in_file(root, folder));
  TKey* key = (directory) ? directory->GetKey(name.data()) : nullptr;
  return key && util::is_ntuple(key);
}

//**************************************************************************************************
/**
 * The objects below a file, directory or collection as the reader sees them: each object that is no container with its path (as stored,
 * the name to access it with) and class, the objects of a level before the contents of its containers; of a directory the latest cycle of
 * a name. The object is null for a key of a class that is no TObject (an RNTuple, a std::vector) and, without readData, for every key
 * holding data (only directories and collections are read then).
 */
//**************************************************************************************************
void walk_contents(TObject* object, const string& path, const std::function<void(const string&, const string&, TObject*)>& onObject, bool readData)
{
  auto pathOf = [&](const string& name) { return path.empty() ? name : path + "/" + name; };
  vector<std::tuple<TObject*, string, bool>> containers;
  auto listItem = [&](TObject* obj, const string& name, bool ownsObj) {
    if (util::is_container(obj->IsA())) {
      containers.emplace_back(obj, name, ownsObj);
      return;
    }
    onObject(pathOf(name), obj->ClassName(), obj);
    if (ownsObj) delete obj;
  };
  if (auto* directory = dynamic_cast<TDirectory*>(object)) {
    // the latest cycle of a name (listed first), as the reader takes it: one for data, one for a directory, list or folder
    std::set<std::tuple<string, bool>> listed;
    for (auto* key : TRangeDynCast<TKey>(directory->GetListOfKeys())) {
      if (!key) continue;
      const string name = key->GetName();
      const TClass* keyClass = TClass::GetClass(key->GetClassName());
      if (!listed.emplace(name, util::is_container(keyClass)).second) continue;
      if (keyClass && (!keyClass->IsTObject() || (!readData && !util::is_container(keyClass)))) {
        onObject(pathOf(name), key->GetClassName(), nullptr);
        continue;
      }
      TObject* obj = key->ReadObj();
      if (!obj) {
        logger::warning("Skipping key {} of type {}; the class is not available.", name, key->GetClassName());
        continue;
      }
      listItem(obj, name, true);
    }
  } else {
    util::for_each_item(object, [&](const string& name, TObject* item) {
      listItem(item, name, false);
      return false;
    });
  }
  for (auto& [container, name, ownsContainer] : containers) {
    walk_contents(container, pathOf(name), onObject, readData);
    if (ownsContainer) delete container;
  }
}

//**************************************************************************************************
/**
 * The stored definition of a data source of a project, none if the project has no data source of this name.
 */
//**************************************************************************************************
std::optional<ptree> stored_data_source(const string& project, const string& dataSource)
{
  std::error_code existsError;
  if (dataSource.empty() || !std::filesystem::exists(Config::Get().DataSourcesFile(project), existsError)) return {};
  ptree dataSources;
  try {
    boost::property_tree::read_info(Config::Get().DataSourcesFile(project), dataSources);
  } catch (const boost::property_tree::ptree_error&) {
    return {};
  }
  const auto stored = dataSources.find(dataSource);
  if (stored == dataSources.not_found()) return {};
  return stored->second;
}

//**************************************************************************************************
/**
 * srp print <data source>[:<path>]: the contents of a data source of the current project as the reader sees them (its inputs expanded as
 * when reading): each object once, with a note where it is in several inputs (the first is read; merged, trees and RNTuples are chained
 * and histograms, profiles and efficiencies added) or not in all; tables by their data name. A path naming one object gives its details
 * as for one file (of the first input holding it; a chained tree with its entries in all). The inputs themselves only at verbosity debug.
 */
//**************************************************************************************************
bool print_data_source(const string& dataSource, const string& path)
{
  PlotManager plotManager(Config::Get().CurrentProject());
  plotManager.LoadDataSources();
  const vector<string> inputs = plotManager.ExpandInputs(dataSource);
  if (inputs.empty()) {
    logger::error("Data source {} has no inputs that can be read.", dataSource);
    return false;
  }
  struct found_t {
    string className;
    vector<string> inputs;  // holding it, in their order
  };
  vector<string> order;
  std::map<string, found_t> found;
  auto record = [&](const string& objectPath, const string& className, const string& input) {
    auto [it, isNew] = found.try_emplace(objectPath, found_t{className, {}});
    if (isNew) order.push_back(objectPath);
    it->second.inputs.push_back(input);
  };
  size_t nRootInputs{};  // the notes count the inputs that can hold ROOT objects
  for (const auto& input : inputs) {
    logger::debug("  input {}", input);
    const string expanded = util::expand_path(input).value_or(input);  // what the details below open again
    const auto fileAndFolder = util::split_input_path(expanded);
    if (util::has_table_ending(fileAndFolder[0])) {
      const string tableName = std::filesystem::path(fileAndFolder[0]).stem().string();
      if (path.empty() || path == tableName) record(tableName, "table", expanded);
      continue;
    }
    ++nRootInputs;
    const auto file = open_root_file(fileAndFolder[0], "");
    if (!file) {
      logger::warning("Could not open input {}.", input);
      continue;
    }
    const string folder = (fileAndFolder.size() > 1) ? fileAndFolder[1] : "";
    TObject* root = find_in_file(file.get(), folder);
    TObject* start = (root && !path.empty()) ? find_in_file(root, path) : root;
    if (!start) {
      if (root && is_ntuple_in_file(root, path)) record(path, "ROOT::RNTuple", expanded);
      continue;
    }
    if (!util::is_container(start->IsA())) {
      record(path, start->ClassName(), expanded);
    } else {
      walk_contents(start, path, [&](const string& objectPath, const string& className, TObject*) { record(objectPath, className, expanded); });
    }
  }
  if (order.empty() && path.empty()) {
    logger::error("None of the inputs of data source {} could be read.", dataSource);
    return false;
  }
  if (order.empty()) {
    logger::error("Path not found in data source {}: {}.", dataSource, path);
    return false;
  }
  const auto stored = stored_data_source(Config::Get().CurrentProject(), dataSource);
  const bool isMerged = stored && stored->get<bool>("MERGE_INPUTS", false);
  auto isChained = [isMerged](const string& className) { return isMerged && (className == "TTree" || className == "TNtuple" || className == "TNtupleD" || className == "ROOT::RNTuple"); };
  auto isAdded = [isMerged](const string& className) { return isMerged && (className.rfind("TH", 0) == 0 || className.rfind("TProfile", 0) == 0 || className == "TEfficiency"); };
  logger::print("data source {}: {}", dataSource, util::plural(inputs.size(), "input"));
  auto note = [&](const found_t& object) -> string {
    const size_t n = object.inputs.size();
    if (nRootInputs <= 1 || object.className == "table") return "";
    if (n == 1) return fmt::format("in 1 of {} inputs", nRootInputs);
    const string where = fmt::format("{}{} inputs", n, (n < nRootInputs) ? fmt::format(" of {}", nRootInputs) : "");
    if (isChained(object.className)) return "chained over " + where;
    if (isAdded(object.className)) return "added from " + where;
    return fmt::format("in {} of {} inputs: read from the first", n, nRootInputs);
  };
  // one object: its details as for one file, then where it is
  if (order.size() == 1 && order[0] == path && !path.empty()) {
    const found_t& object = found[path];
    if (object.className == "table") return print_table_contents(object.inputs.front());
    const auto fileAndFolder = util::split_input_path(object.inputs.front());
    const string first = fileAndFolder[0] + ":" + ((fileAndFolder.size() > 1) ? fileAndFolder[1] + "/" : "") + path;
    if (!print_root_file_contents(first, path)) return false;
    if (isChained(object.className) && object.inputs.size() > 1 && object.className != "ROOT::RNTuple") {
      TChain chain(path.substr(path.rfind('/') + 1).data());
      for (const auto& input : object.inputs) {
        const auto parts = util::split_input_path(input);
        chain.Add((parts[0] + "/" + ((parts.size() > 1) ? parts[1] + "/" : "") + path).data());
      }
      logger::print("  {}: {} entries in all", note(object), chain.GetEntries());
    } else if (const string where = note(object); !where.empty()) {
      logger::print("  {}", where);
    }
    return true;
  }
  // the objects outside folders first, whichever input they are from (after a folder they would read as part of it), then the
  // folders in the order found, each with its objects of all inputs together
  std::map<string, size_t> folderRank{{"", 0}};
  for (const auto& objectPath : order)
    folderRank.try_emplace(util::split_path(objectPath).first, folderRank.size());
  std::stable_sort(order.begin(), order.end(), [&folderRank](const string& a, const string& b) { return folderRank.at(util::split_path(a).first) < folderRank.at(util::split_path(b).first); });
  string printedFolder = "-";
  for (const auto& objectPath : order) {
    const found_t& object = found[objectPath];
    const auto [folderPart, name] = util::split_path(objectPath);
    if (folderPart != printedFolder && !folderPart.empty()) logger::print("{}/", folderPart);
    printedFolder = folderPart;
    const string where = note(object);
    logger::print("- [{}] {}{}", object.className, name, where.empty() ? "" : " (" + where + ")");
  }
  return true;
}

//**************************************************************************************************
/**
 * A ROOT file to read, local or remote (opened through ROOT, as the inputs of data sources), or null with an error that ends saying what
 * the command reads (reads: e.g. "srp open shows ROOT files"; empty: nothing reported).
 */
//**************************************************************************************************
std::unique_ptr<TFile> open_root_file(const string& fileName, const string& reads)
{
  std::error_code existsError;
  if (util::is_missing_local_file(fileName, existsError)) {
    if (!reads.empty()) logger::error("Could not find file {}.", fileName);
    return nullptr;
  }
  std::unique_ptr<TFile> file;
  {
    auto quiet = util::ignore_root_messages_below(kFatal);  // a file that is not a ROOT file is reported below
    file = util::open_input_file(fileName);
  }
  if (!file || file->IsZombie()) {
    if (!reads.empty()) {
      const string reason = util::open_failure_reason(fileName);
      logger::error("Could not read {}{}.", fileName, (reason.empty()) ? ": " + reads : reason + " (" + reads + ")");
    }
    return nullptr;
  }
  return file;
}

//**************************************************************************************************
/**
 * srp print <file>[:<path>]: the contents of a ROOT file (false with an error).
 */
//**************************************************************************************************
bool print_root_file_contents(const string& inputPath, const string& shownPath)
{
  // split after the .root ending, as the inputs of data sources
  const auto fileAndPath = util::split_input_path(inputPath);
  const string fileName = fileAndPath[0];
  string startPath = (fileAndPath.size() > 1) ? fileAndPath[1] : "";
  while (!startPath.empty() && startPath.back() == '/')
    startPath.pop_back();
  if (fileName.empty()) {
    logger::error("Specify a file: srp print <file>[:<path>].");
    return false;
  }
  const auto inputFile = open_root_file(fileName, "srp print lists the contents of ROOT files");
  if (!inputFile) return false;

  // the columns of an RNTuple, which RDataFrame reads from its file (it is no TObject)
  auto printColumns = [&](const string& path, bool withEntries) {
    try {
      ROOT::RDataFrame ntuple(path, inputFile->GetName());
      if (withEntries) logger::print("  entries {}", *ntuple.Count());
      for (const auto& column : ntuple.GetColumnNames())
        logger::print("  -> {} ({})", column, ntuple.GetColumnType(column));
    } catch (const std::exception& e) {
      logger::warning("Could not read the columns of RNTuple {}: {}.", path, util::without_final_period(e.what()));
    }
  };

  TObject* root = inputFile.get();
  if (!startPath.empty()) {
    root = find_in_file(root, startPath);
    if (!root && is_ntuple_in_file(inputFile.get(), startPath)) {
      logger::print("- [ROOT::RNTuple] {}", (shownPath.empty()) ? startPath : shownPath);
      printColumns(startPath, true);
      return true;
    }
    if (!root) {
      logger::error("Path not found: {}.", startPath);
      return false;
    }
  }

  auto printBranches = [](TObject* object) {
    auto* tree = dynamic_cast<TTree*>(object);
    if (!tree) return;
    TIter next(tree->GetListOfBranches());
    while (auto* branch = static_cast<TBranch*>(next())) {
      TClass* branchClass = nullptr;
      EDataType branchType = kOther_t;
      branch->GetExpectedType(branchClass, branchType);
      logger::print("  -> {} ({})", branch->GetName(), branchClass ? branchClass->GetName() : TDataType::GetTypeName(branchType));
    }
  };

  // one object named by its path: besides its class, what choosing ranges, binning and axes needs (no ROOT warnings about the data)
  auto printDetails = [&](TObject* object, const string& path) {
    logger::print("- [{}] {}", object->ClassName(), path);
    if (std::strlen(object->GetTitle())) logger::print("  title \"{}\"", object->GetTitle());
    auto number = [](double_t value) { return fmt::format("{:.4g}", value); };
    auto printAxis = [&](const string& name, const TAxis* axis) {
      string line = fmt::format("  {}: {} {} from {} to {}", name, axis->GetNbins(), (axis->IsVariableBinSize()) ? "variable bins" : "bins", number(axis->GetXmin()), number(axis->GetXmax()));
      if (axis->GetLabels()) line += fmt::format(", {} bin labels", axis->GetLabels()->GetSize());
      if (std::strlen(axis->GetTitle())) line += fmt::format(", title \"{}\"", axis->GetTitle());
      logger::print("{}", line);
    };
    auto printRange = [&](const string& name, double_t low, double_t high) { logger::print("  {}: {} to {}", name, number(low), number(high)); };
    // the binned axes of a histogram: x, y and z as far as it has them
    auto printHistAxes = [&](const TH1* hist) {
      const vector<string> names{"x", "y", "z"};
      const vector<const TAxis*> axes{hist->GetXaxis(), hist->GetYaxis(), hist->GetZaxis()};
      for (int32_t dim = 0; dim < hist->GetDimension(); ++dim)
        printAxis(names[dim], axes[dim]);
    };

    if (auto* hist = dynamic_cast<TH1*>(object)) {
      // the bins inside the axes (a TH2Poly: its polygons); apart from them the under- and overflow, and the smallest content above 0
      // (where a log axis starts)
      double_t integral{}, flows{}, minimum{}, maximum{}, minimumAboveZero{};
      int32_t nBins{}, nFilled{};
      auto count = [&](double_t content) {
        if (nBins++ == 0 || content < minimum) minimum = content;
        if (nBins == 1 || content > maximum) maximum = content;
        if (content > 0. && (minimumAboveZero == 0. || content < minimumAboveZero)) minimumAboveZero = content;
        integral += content;
        if (content != 0.) ++nFilled;
      };
      if (auto* poly = dynamic_cast<TH2Poly*>(hist)) {
        printRange("x", poly->GetXaxis()->GetXmin(), poly->GetXaxis()->GetXmax());
        printRange("y", poly->GetYaxis()->GetXmin(), poly->GetYaxis()->GetXmax());
        for (int32_t bin = 1; bin <= poly->GetNumberOfBins(); ++bin)
          count(poly->GetBinContent(bin));
      } else {
        printHistAxes(hist);
        for (int32_t bin = 0; bin < hist->GetNcells(); ++bin) {
          if (hist->IsBinUnderflow(bin) || hist->IsBinOverflow(bin)) {
            flows += hist->GetBinContent(bin);
          } else {
            count(hist->GetBinContent(bin));
          }
        }
      }
      // a profile holds means: their sum is no integral
      const bool isProfile = util::str_starts_with(hist->ClassName(), "TProfile");
      string statistics = fmt::format("  entries {}", number(hist->GetEntries()));
      if (!isProfile) statistics += fmt::format(", integral {}, under- and overflow {}", number(integral), number(flows));
      logger::print("{}", statistics);
      if (nBins) {
        const string aboveZero = (minimum <= 0. && minimumAboveZero > 0.) ? fmt::format(" (smallest above 0: {})", number(minimumAboveZero)) : "";
        logger::print("  {} {} to {}{}, {} of {} bins not 0", (isProfile) ? "means" : "contents", number(minimum), number(maximum), aboveZero, nFilled, nBins);
      }
    } else if (auto* graph = dynamic_cast<TGraph*>(object)) {
      logger::print("  {} points", graph->GetN());
      if (graph->GetN()) {
        const auto [xMin, xMax] = std::minmax_element(graph->GetX(), graph->GetX() + graph->GetN());
        const auto [yMin, yMax] = std::minmax_element(graph->GetY(), graph->GetY() + graph->GetN());
        printRange("x", *xMin, *xMax);
        printRange("y", *yMin, *yMax);
      }
    } else if (auto* graph2d = dynamic_cast<TGraph2D*>(object)) {
      logger::print("  {} points", graph2d->GetN());
      if (graph2d->GetN()) {
        printRange("x", graph2d->GetXmin(), graph2d->GetXmax());
        printRange("y", graph2d->GetYmin(), graph2d->GetYmax());
        printRange("z", graph2d->GetZmin(), graph2d->GetZmax());
      }
    } else if (auto* function = dynamic_cast<TF1*>(object)) {
      const TString formula = function->GetExpFormula();
      logger::print("  {}, {} parameters", (formula.IsNull()) ? "C++ function" : fmt::format("formula {}", formula.Data()), function->GetNpar());
      printRange("x", function->GetXmin(), function->GetXmax());
      if (auto* function2d = dynamic_cast<TF2*>(function)) printRange("y", function2d->GetYmin(), function2d->GetYmax());
      if (auto* function3d = dynamic_cast<TF3*>(function)) printRange("z", function3d->GetZmin(), function3d->GetZmax());
    } else if (auto* histN = dynamic_cast<THnBase*>(object)) {
      for (int32_t dim = 0; dim < histN->GetNdimensions(); ++dim)
        printAxis(fmt::format("axis {}", dim), histN->GetAxis(dim));
      // a THnSparse holds only the bins filled, a THn every bin (with under- and overflow)
      Long64_t nFilled{};
      for (Long64_t bin = 0; bin < histN->GetNbins(); ++bin) {
        if (histN->GetBinContent(bin) != 0.) ++nFilled;
      }
      logger::print("  entries {}, {} bins filled", number(histN->GetEntries()), nFilled);
    } else if (auto* efficiency = dynamic_cast<TEfficiency*>(object)) {
      const TH1* total = efficiency->GetTotalHistogram();
      printHistAxes(total);
      logger::print("  passed {} of {} entries", number(efficiency->GetPassedHistogram()->GetEntries()), number(total->GetEntries()));
    } else if (auto* tree = dynamic_cast<TTree*>(object)) {
      logger::print("  entries {}", tree->GetEntries());
      printBranches(tree);
    }
  };

  // the folder of a listed object is printed once, before its first object
  string printedFolder = "-";
  auto listObject = [&](const string& path, const string& className, TObject* object) {
    const auto [folder, name] = util::split_path(path);
    if (folder != printedFolder && !folder.empty()) logger::print("{}/", folder);
    printedFolder = folder;
    logger::print("- [{}] {}", className, name);
    if (object) printBranches(object);
    if (className == "ROOT::RNTuple") printColumns(path, false);
  };
  if (!util::is_container(root->IsA())) {
    printDetails(root, (shownPath.empty()) ? startPath : shownPath);
  } else {
    walk_contents(root, startPath, listObject);
  }
  return true;
}

//**************************************************************************************************
/**
 * The application for a command that opens a window, or null (reported) without a graphical display: ROOT then falls back to batch
 * mode after its own errors, and the application would run forever without a window to close.
 */
//**************************************************************************************************
std::unique_ptr<TApplication> open_window_application(const string& command)
{
  gROOT->SetBatch(false);
  std::unique_ptr<TApplication> app;
  {
    auto quiet = util::ignore_root_messages_below(kFatal);
    app = std::make_unique<TApplication>("SciRooPlot", nullptr, nullptr);
  }
  if (gROOT->IsBatch()) {
    logger::error("srp {} needs a graphical display (is DISPLAY set?).", command);
    return nullptr;
  }
  return app;
}

//**************************************************************************************************
/**
 * Labels telling inputs given as <file>[:<path>] apart (legends of srp plot): what is left of each without the leading and
 * trailing parts of file name and path that all share, the file without its ending (a.root:hPt and b.root:hPt: a and b; f.root:hPt and
 * f.root:hEta: hPt and hEta; a.root:hPt and b.root:hEta: "a: hPt" and "b: hEta"). In full where nothing or everything is shared.
 */
//**************************************************************************************************
vector<string> distinguishing_labels(const vector<string>& inputs)
{
  // the parts of the file name, then those of the path below it
  vector<vector<string>> parts;
  vector<size_t> nFileParts;
  for (const auto& input : inputs) {
    const auto fileAndPath = util::split_input_path(input);
    vector<string> split;
    for (size_t i = 0; i < fileAndPath.size(); ++i) {
      std::istringstream stream(fileAndPath[i]);
      for (string part; std::getline(stream, part, '/');) {
        if (!part.empty()) split.push_back(part);
      }
      if (i == 0) nFileParts.push_back(split.size());
    }
    parts.push_back(split);
  }
  auto shared = [&](bool fromEnd) {
    size_t n = 0;
    while (std::all_of(parts.begin(), parts.end(), [&](const vector<string>& p) {
      const auto& first = parts[0];
      return n < p.size() && n < first.size() && (fromEnd ? p[p.size() - 1 - n] == first[first.size() - 1 - n] : p[n] == first[n]);
    })) {
      ++n;
    }
    return n;
  };
  size_t nLeading = shared(false);
  size_t nTrailing = shared(true);
  auto leavesNothing = [&] { return std::any_of(parts.begin(), parts.end(), [&](const vector<string>& p) { return nLeading + nTrailing >= p.size(); }); };
  if (leavesNothing()) nTrailing = 0;
  if (leavesNothing()) nLeading = 0;
  vector<string> labels;
  for (size_t i = 0; i < parts.size(); ++i) {
    string file, path;
    for (size_t j = nLeading; j + nTrailing < parts[i].size(); ++j) {
      string& label = (j < nFileParts[i]) ? file : path;
      label += (label.empty() ? "" : "/") + parts[i][j];
    }
    if (util::has_root_ending(file)) file.erase(file.size() - 5);
    labels.push_back(file + ((file.empty() || path.empty()) ? "" : ": ") + path);
  }
  return labels;
}

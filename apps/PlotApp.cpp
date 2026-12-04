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

#include <boost/program_options.hpp>

#include <filesystem>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "Config.h"
#include "Validation.h"

using std::string;
using std::vector;

using namespace SciRooPlot;
namespace po = boost::program_options;

//**************************************************************************************************
/**
 * plot: generates the plots of the current project that match the given group and name in the given mode.
 */
//**************************************************************************************************
int main(int argc, char* argv[])
{
  // the config folder is read on first use: a folder that cannot be read ends in the message of the exception
  try {
    const string project = Config::Get().CurrentProject();
    if (project.empty()) {
      logger::error("No project selected (srp select <project> selects one).");
      return 1;
    }
    // the plot command of env.sh runs a changed program before this one (and says so when that did not save the definitions); called
    // directly (a script, xvfb-run) the stored definitions are used
    if (!std::getenv("SCIROOPLOT_RUN_BY_PLOT")) {
      std::error_code programError, plotsError;
      const auto programTime = std::filesystem::last_write_time(Config::Get().Program(project), programError);
      const auto plotsTime = std::filesystem::last_write_time(Config::Get().PlotsFile(project), plotsError);
      if (!programError && !plotsError && programTime > plotsTime) {
        // srp set of a declared setting or of the program dates the definitions back to the epoch
        struct stat plotsInfo{};
        const bool settingChanged = stat(Config::Get().PlotsFile(project).c_str(), &plotsInfo) == 0 && plotsInfo.st_mtime == 0;
        logger::warning("The plot definitions of project {} may be outdated: {} after they were saved (the plot command of env.sh runs the program first, {} alone does not).", project, (settingChanged) ? "a setting or the program was set" : "its program changed", argv[0]);
      }
    }

    string group;
    string name;
    string mode;

    // handle user inputs
    po::options_description arguments("positional arguments");
    arguments.add_options()("group", po::value<string>(), "group")("name", po::value<string>(), "name")("mode", po::value<string>(), "mode");
    po::positional_options_description pos;
    pos.add("group", 1);
    pos.add("name", 1);
    pos.add("mode", 1);

    if (argc > 4) {
      logger::error("Too many arguments: plot <group> <name> [<mode>] (quote regular expressions, e.g. plot myGroup '.+' pdf).");
      return 1;
    }
    po::variables_map vm;
    // no options, so an argument starting with a dash is an ordinary positional one
    po::store(po::command_line_parser(argc, argv).options(arguments).positional(pos).style(po::command_line_style::unix_style & ~(po::command_line_style::allow_short | po::command_line_style::allow_long)).run(), vm);
    po::notify(vm);

    if (vm.count("group")) {
      group = vm["group"].as<string>();
    }
    if (vm.count("name")) {
      name = vm["name"].as<string>();
    }
    if (vm.count("mode")) {
      mode = vm["mode"].as<string>();
    }

    if (mode.empty()) mode = Config::Get().PlotMode();
    if (mode != "list" && !is_valid_plot_mode(mode)) {  // before the plots are looked up: also when none match
      logger::error("{}", invalid_plot_mode_message(mode));
      return 1;
    }

    if (group.empty() || name.empty()) {
      logger::error("Specify the group and the name of the plots: plot <group> <name> [<mode>] (e.g. plot myGroup .+ pdf).");
      return 1;
    }

    // create plotting environment
    PlotManager pm(Config::Get().CurrentProject());
    if (!pm.LoadPlots(name, group)) return 1;
    if (mode == "list") {
      pm.ListPlots();
    } else {
      pm.LoadDataSources();
      if (!pm.GeneratePlots(mode)) return 1;
    }
  } catch (std::exception& e) {
    logger::error(R"(Exception "{}", exiting.)", e.what());
    return 1;
  } catch (...) {
    logger::error("Exception of unknown type, exiting.");
    return 1;
  }
  return 0;
}

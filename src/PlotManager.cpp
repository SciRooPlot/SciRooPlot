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

#if __has_include(<ROOT/RVersion.hxx>)  // RVersion.h is deprecated where it exists
#include <ROOT/RVersion.hxx>
#else
#include <RVersion.h>
#endif
#include <TApplication.h>
#include <TArrayI.h>
#include <TBox.h>
#include <TCanvas.h>
#include <TColor.h>
#include <TDirectory.h>
#include <TEllipse.h>
#include <TError.h>
#include <TF1.h>
#include <TFile.h>
#include <TFormula.h>
#include <TGraph.h>
#include <TH1.h>
#include <TLegend.h>
#include <TLegendEntry.h>
#include <TLine.h>
#include <TList.h>
#include <TMath.h>
#include <TPave.h>
#include <TPaveText.h>
#include <TPolyLine.h>
#include <TROOT.h>
#include <TStyle.h>
#include <TVirtualPad.h>

#include <boost/property_tree/info_parser.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <clocale>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <regex>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "Config.h"
#include "DataReader.h"
#include "OutputWriter.h"
#include "PlotHints.h"
#include "PlotManagerImpl.h"
#include "PlotPainter.h"
#include "Validation.h"
#include "WindowBrowser.h"
#include "util/Paths.h"
#include "util/Regex.h"
#include "util/ScopeGuard.h"
#include "util/Strings.h"

using boost::property_tree::ptree;
using std::map;
using std::nullopt;
using std::optional;
using std::set;
using std::shared_ptr;
using std::string;
using std::tuple;
using std::vector;

namespace SciRooPlot
{
using util::expand_path;
using util::filter_root_messages;
using util::ignore_root_messages_below;
using util::join_strings;
using util::json_string;
using util::make_scope_guard;
using util::plural;
using util::RegexMatcher;
using util::set_aside_root_message_handlers;
using util::str_ends_with;
using util::str_starts_with;
using util::use_batch_graphics;

// the group base plots are stored in (reserved)
constexpr const char* kBasePlotGroup{"BASE_PLOTS"};
// the names of the shipped base plots: type, form, and the panels after them with their columns, rows, ratio and gap
const std::regex& shipped_base_plot()
{
  static const std::regex pattern(R"(^(1d|2d)(?:_(wide|tall))?((?:_([1-9]\d*)x([1-9]\d*))?(_ratio)?(_gap)?)$)");
  return pattern;
}

//**************************************************************************************************
/**
 * The public methods of the manager hand their work over to its implementation.
 */
//**************************************************************************************************
PlotManager::PlotManager(const string& projectName) : mImpl(std::make_unique<Impl>(projectName)) {}
PlotManager::~PlotManager() = default;
bool PlotManager::SaveProject() const { return mImpl->SaveProject(); }
PlotManager::DataSource PlotManager::AddDataSource(const string& dataSource, const vector<string>& inputs, bool replace)
{
  mImpl->mReader.AddDataSource(dataSource, inputs, replace);
  return DataSource(*this, dataSource);
}
PlotManager::DataSource PlotManager::AddDataSource(const string& dataSource, std::initializer_list<string> inputs, bool replace)
{
  mImpl->mReader.AddDataSource(dataSource, inputs, replace);
  return DataSource(*this, dataSource);
}
PlotManager::DataSource PlotManager::AddDataSource(const string& dataSource, const string& input, bool replace)
{
  mImpl->mReader.AddDataSource(dataSource, input, replace);
  return DataSource(*this, dataSource);
}
PlotManager::DataSource PlotManager::AddDataSource(const string& dataSource, const vector<TObject*>& inputs, bool replace)
{
  mImpl->mReader.AddDataSource(dataSource, inputs, replace);
  return DataSource(*this, dataSource);
}
PlotManager::DataSource PlotManager::AddDataSource(const string& dataSource, std::initializer_list<TObject*> inputs, bool replace) { return AddDataSource(dataSource, vector<TObject*>(inputs), replace); }
PlotManager::DataSource PlotManager::AddDataSource(const string& dataSource, TObject* input, bool replace)
{
  mImpl->mReader.AddDataSource(dataSource, input, replace);
  return DataSource(*this, dataSource);
}
PlotManager::DataSource& PlotManager::DataSource::MergeInputs(bool merge)
{
  mManager->mImpl->mReader.MergeInputs(mName, merge);
  return *this;
}
bool PlotManager::SaveDataSources(const optional<string>& file) const { return mImpl->mReader.SaveDataSources(file); }
void PlotManager::LoadDataSources(const optional<string>& file, bool replace) { mImpl->mReader.LoadDataSources(file, replace); }
vector<string> PlotManager::ExpandInputs(const string& dataSource) const { return mImpl->mReader.ExpandInputs(dataSource); }
void PlotManager::AddPlot(Plot plot) { mImpl->AddPlot(std::move(plot)); }
void PlotManager::AddBasePlot(Plot basePlot) { mImpl->AddBasePlot(std::move(basePlot)); }
void PlotManager::AddColorOverview(const string& name, const string& group, const vector<color_t>& colors) { mImpl->AddColorOverview(name, group, colors); }
void PlotManager::AddColorOverview(const string& name, const string& group, const string& basePlot, uint8_t padID) { mImpl->AddColorOverview(name, group, basePlot, padID); }
bool PlotManager::SavePlots(const string& name, const string& group, const optional<string>& file) const { return mImpl->SavePlots(name, group, file); }
bool PlotManager::LoadPlots(const string& name, const string& group, const optional<string>& file) { return mImpl->LoadPlots(name, group, file); }

//**************************************************************************************************
/**
 * Generates the plots as GeneratePlots of the implementation, framed by what concerns the whole run: hint count, messages and plots for the
 * run report, hints across plots. Returns false if a plot could not be made, the hints fail the run (strict mode) or the report could not
 * be written.
 */
//**************************************************************************************************
bool PlotManager::GeneratePlots(const string& mode, const string& name, const string& group)
{
  logger::detail::hint_count() = {};
  mImpl->mRunLooks.clear();
  mImpl->mPaintedAny = false;
  // the run report collects the messages of the run and the plots made
  const bool reports = !Config::Get().ReportFile().empty();
  Config::Get().RemoveEarlierReport();
  mImpl->mReportedMessages.clear();
  mImpl->mReportedPlots.clear();
  mImpl->mWriter.ForgetFilesOfRun();
  auto outerReport = std::exchange(logger::detail::reported_messages(), (reports) ? &mImpl->mReportedMessages : nullptr);
  auto reportGuard = make_scope_guard([&outerReport]() { logger::detail::reported_messages() = outerReport; });
  const bool created = mImpl->GeneratePlots(mode, name, group);
  mImpl->HintLooksAcrossPlots();
  const bool passed = mImpl->ReportHints(created && mImpl->mPaintedAny);  // (modes print and data paint nothing to give hints about)
  const bool reported = !reports || mImpl->WriteReport(created && passed);
  return passed && created && reported;
}

//**************************************************************************************************
/**
 * The plot as a png picture of scale times its size in pixels, for showing it in a notebook: made like a plot added to the manager, from its data sources and
 * base plots, but the manager keeps neither the plot nor a file of it. Empty if the plot cannot be made (reported as an error).
 */
//**************************************************************************************************
string PlotManager::MakePicture(const Plot& plot, double_t scale)
{
  std::error_code error;
  string folder = (std::filesystem::temp_directory_path(error) / "scirooplot-picture-XXXXXX").string();
  if (error || !mkdtemp(folder.data())) {
    logger::error("Cannot show plot {}: no folder can be made in the one for temporary files ({}).", Plot::Label(plot), folder);
    return "";
  }
  vector<Plot> plots = std::exchange(mImpl->mPlots, {});
  mImpl->mPictureScale = scale;
  mImpl->mWriter.SetPictureFolder(folder);
  auto guard = make_scope_guard([&]() {
    mImpl->mPlots = std::move(plots);
    mImpl->mPictureScale.reset();
    mImpl->mWriter.SetPictureFolder("");
    std::filesystem::remove_all(folder, error);
  });
  mImpl->AddPlot(plot);
  if (mImpl->mPlots.empty() || !GeneratePlots("png")) return "";  // (not added: AddPlot said why)
  const Plot& added = mImpl->mPlots.front();
  std::ifstream file(folder + "/" + added.GetGroup() + "/" + added.GetName() + ".png", std::ios::binary);
  return {std::istreambuf_iterator<char>(file), {}};
}

//**************************************************************************************************
/**
 * The plot in a window, for showing it from a program or a terminal: made like a plot added to the manager, which does not keep it.
 */
//**************************************************************************************************
bool PlotManager::ShowWindow(const Plot& plot)
{
  vector<Plot> plots = std::exchange(mImpl->mPlots, {});
  auto guard = make_scope_guard([&]() { mImpl->mPlots = std::move(plots); });
  mImpl->AddPlot(plot);
  return !mImpl->mPlots.empty() && GeneratePlots("show");
}

//**************************************************************************************************
/**
 * The plot of histograms, graphs and functions in one frame, as srp plot shows those of files: a legend tells several apart, a layout with
 * ratio shows them divided by the first one. The data and the base plot (the one of this manager, else the shipped one) go to the manager
 * given, so this one stays as it is.
 */
//**************************************************************************************************
Plot PlotManager::PlotOfData(PlotManager& manager, const vector<TObject*>& data, const string& layout) const
{
  const Plot* ownBasePlot = mImpl->FindBasePlot(layout);
  const Plot basePlot = (ownBasePlot) ? *ownBasePlot : MakeBasePlot(layout);
  if (basePlot.GetName().empty()) return Plot();  // reported
  manager.AddBasePlot(basePlot);
  // each in a data source of its own: objects of several files often have the same name
  vector<Plot::Pad::Data> inputs;
  vector<string> names, titles;
  for (TObject* object : data) {
    const string number = std::to_string(names.size() + 1);
    std::unique_ptr<TObject> named;
    if (object->GetName()[0] == '\0') {  // e.g. a graph made without a name: data is found by it
      TDirectory::TContext noDirectory(nullptr);
      named.reset(object->Clone(("data" + number).data()));
      object = named.get();
    }
    manager.AddDataSource("show" + number, object);
    inputs.emplace_back(object->GetName(), "show" + number);
    names.push_back(object->GetName());
    // the title says more than the name, unless there is none or it is the formula of a function (the titles of the axes of a graph follow it)
    string title = object->GetTitle();
    title.resize(std::min(title.find(';'), title.size()));
    const auto* function = dynamic_cast<TF1*>(object);
    titles.push_back((title.empty() || (function && function->GetFormula() && title == function->GetFormula()->GetTitle())) ? names.back() : title);
  }
  // the same title several times (clones, one histogram of several files): the names, if those differ
  auto areDistinct = [](const vector<string>& texts) { return set<string>(texts.begin(), texts.end()).size() == texts.size(); };
  vector<string> labels = (areDistinct(titles) || !areDistinct(names)) ? titles : names;
  if (!areDistinct(labels)) {
    for (size_t i = 0; i < labels.size(); ++i)
      labels[i] += fmt::format(" ({})", i + 1);
  }
  const bool isSeveral = data.size() > 1;
  Plot plot(util::as_plot_name(names.front()), "show", layout);
  for (size_t i = 0; i < inputs.size(); ++i)
    plot[1].AddData(inputs[i], (isSeveral) ? optional<string>(labels[i]) : nullopt);
  if (!isSeveral) return plot;
  const size_t nData = data.size();
  plot[1].AddLegend().SetNumColumns(static_cast<uint8_t>(std::min<size_t>((nData + 11) / 12, 4)));  // twelve rows fit beside the data
  // more data than default colours: the markers of the second round of colours are open circles, those of the next squares
  vector<int16_t> markers;
  const size_t nColors = PlotPainter::DefaultColors().size();
  if (nData > nColors) {
    const std::array<int16_t, 4> markerOfRound{kFullCircle, kOpenCircle, kFullSquare, kOpenSquare};
    for (size_t i = 0; i < nData; ++i)
      markers.push_back(markerOfRound[(i / nColors) % markerOfRound.size()]);
    plot[1].SetDefaultMarkerStyles(markers);
  }
  // the first data alone would decide the ranges and cut off the others: room for all values, for graphs and functions on every side
  // (histograms keep the x axis of the first one, as do the panels of a ratio)
  constexpr double_t room = 0.05;
  const bool hasRatio = str_ends_with(layout, "_ratio");
  plot[1]['Y'].SetRoomAboveMax(room);
  const bool areCurves = std::all_of(data.begin(), data.end(), [](const TObject* object) { return object->InheritsFrom(TGraph::Class()) || object->InheritsFrom(TF1::Class()); });
  if (areCurves && !hasRatio) {
    plot[1]['Y'].SetRoomBelowMin(room);
    plot[1]['X'].SetRoomBelowMin(room).SetRoomAboveMax(room);
  }
  if (hasRatio) {
    vector<color_t> colors = PlotPainter::DefaultColors();
    std::rotate(colors.begin(), colors.begin() + 1, colors.end());
    plot[2].SetDefaultColors(colors);  // each ratio in the look of its numerator above
    if (!markers.empty()) plot[2].SetDefaultMarkerStyles({markers.begin() + 1, markers.end()});
    for (size_t i = 1; i < inputs.size(); ++i)
      plot[2].AddRatio(inputs[i], inputs.front());
    const string title = "ratio to " + labels[0];
    if (title.size() <= 14) plot[2]['Y'].SetTitle(title);  // a longer one does not fit beside the panel
  }
  return plot;
}
void PlotManager::ListPlots() const { mImpl->ListPlots(); }
void PlotManager::ClearDataBuffer() { mImpl->mReader.ClearDataBuffer(); }
void PlotManager::ClearCanvasRegistry() { mImpl->ClearCanvasRegistry(); }
bool PlotManager::Setting(const string& name, bool defaultValue, const string& description) { return mImpl->Setting(name, defaultValue, description); }
int PlotManager::Setting(const string& name, int defaultValue, const string& description) { return mImpl->Setting(name, defaultValue, description); }
double PlotManager::Setting(const string& name, double defaultValue, const string& description) { return mImpl->Setting(name, defaultValue, description); }
string PlotManager::Setting(const string& name, const string& defaultValue, const string& description, const vector<string>& choices) { return mImpl->Setting(name, defaultValue, description, choices); }
string PlotManager::Setting(const string& name, const char* defaultValue, const string& description, const vector<string>& choices) { return mImpl->Setting(name, defaultValue, description, choices); }
void PlotManager::SetOutputDirectory(const string& path) { mImpl->mWriter.SetOutputDirectory(path); }
void PlotManager::SetDataRootFile(const string& fileName) { mImpl->mWriter.SetDataRootFile(fileName); }

//**************************************************************************************************
/**
 * The implementation of a manager of the project (none if the name is empty).
 */
//**************************************************************************************************
PlotManager::Impl::Impl(const string& projectName)
  : mProjectName(projectName), mReader(projectName), mWriter(*this, (!projectName.empty() && Config::Get().Exists(projectName)) ? Config::Get().OutputDir(projectName) : "")
{
  // the name is a folder of the config path, as for srp add
  if (auto illegal = find_illegal_name_char(projectName)) logger::throw_invalid_argument("Project name '{}' contains illegal character '{}'.", projectName, *illegal);
  if (projectName == "cache") logger::throw_invalid_argument("Project name 'cache' is taken: the config folder keeps the local copies of remote files under it.");
  if (!gApplication) {
    new TApplication("MainApp", 0, nullptr);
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

void PlotManager::Impl::canvas_deleter_t::operator()(TCanvas* canvas) const
{
  if (auto painted = PaintedCanvases().find(canvas); painted != PaintedCanvases().end() && painted->second == painting) {
    PaintedCanvases().erase(painted);
    delete canvas;
  }
}
bool PlotManager::Impl::canvas_deleter_t::Exists(const shared_ptr<TCanvas>& canvas)
{
  const auto* deleter = std::get_deleter<canvas_deleter_t>(canvas);
  auto painted = PaintedCanvases().find(canvas.get());
  return deleter && painted != PaintedCanvases().end() && painted->second == deleter->painting;
}

//**************************************************************************************************
/**
 * The errors given (SciRooPlot's and ROOT's) are remembered in memory until the returned guard goes out of scope, so that doing
 * something again gives only new ones: memory lets pass only what the memory in use before does, ROOT's errors it does not pass are dropped.
 */
//**************************************************************************************************
auto PlotManager::Impl::RememberErrors(logger::error_memory_t& memory)
{
  memory.outer = logger::error_memory();
  logger::error_memory() = &memory;
  auto repeatedErrorsGuard = filter_root_messages([](Int_t level, Bool_t abort, const char* location, const char* msg) {
    return level >= kError && !abort && logger::error_memory() && !logger::error_memory()->Pass(fmt::format("{}: {}", location, msg));
  });
  return make_scope_guard([outer = memory.outer, repeatedErrorsGuard = std::move(repeatedErrorsGuard)]() { logger::error_memory() = outer; });
}

//**************************************************************************************************
/**
 * Removes the plot of the unique name from plots; true if there was one.
 */
//**************************************************************************************************
bool PlotManager::Impl::Remove(vector<Plot>& plots, const string& uniqueName)
{
  const auto removed = std::remove_if(plots.begin(), plots.end(), [&uniqueName](const Plot& plot) { return plot.GetUniqueName() == uniqueName; });
  const bool found = removed != plots.end();
  plots.erase(removed, plots.end());
  return found;
}

//**************************************************************************************************
/**
 * Adds a plot to the manager.
 */
//**************************************************************************************************
void PlotManager::Impl::AddPlot(Plot plot)
{
  if (plot.GetGroup().empty()) {
    logger::error("Cannot add plot ({}) that does not belong to a group.", plot.GetName());
    return;
  } else if (plot.GetGroup() == kBasePlotGroup) {
    logger::error("You cannot use reserved group name '{}'.", kBasePlotGroup);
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
      const auto ratio = std::dynamic_pointer_cast<Plot::Pad::Ratio>(data);
      if (ratio && ratio->RefersToData()) continue;  // the request can come from the data it refers to
      warnUnusedRequest(data->GetDataInfo(), data->GetName());
      if (ratio) warnUnusedRequest(ratio->GetDenomDataInfo(), ratio->GetDenomName());
    }
  }
  if (Remove(mPlots, plot.GetUniqueName())) logger::warning("Plot {} already exists and will be replaced.", Plot::Label(plot));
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
  std::smatch match;
  if (!std::regex_match(name, match, shipped_base_plot())) {
    logger::error("Unknown base plot {}: the name must follow <type>[_wide|_tall][_<columns>x<rows>][_ratio][_gap] with type 1d or 2d (e.g. 1d, 1d_ratio, 2d, 1d_wide, 1d_3x1, 1d_2x1_ratio).", name);
    return Plot();
  }
  const bool zAxis = (match[1] == "2d");
  const string form = match[2];
  // more than 3 digits (no leading zeros) is more than 255 pads, and could overflow std::stoi
  if (match[4].length() > 3 || match[5].length() > 3) {
    logger::error("Base plot {} would have more than 255 pads.", name);
    return Plot();
  }
  const int32_t nCols = match[4].matched ? std::stoi(match[4]) : 1;
  const int32_t nRows = match[5].matched ? std::stoi(match[5]) : 1;
  const bool ratio = match[6].matched;
  const bool gap = match[7].matched;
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
 * Adds a base plot to the manager.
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
  if (!basePlot.GetGroup().empty() && basePlot.GetGroup() != kBasePlotGroup) logger::warning("The group {} of base plot {} is ignored: base plots have no group.", basePlot.GetGroup(), basePlot.GetName());
  basePlot.SetGroup(kBasePlotGroup);
  // base plots define the layout: their data would never be read (only the data of the plots is), and would define the frame,
  // take the first default styles and the first data numbers of every plot built on them
  for (auto& [padID, pad] : basePlot.GetPads()) {
    if (pad.GetData().empty() && !pad.GetFrame()) continue;
    logger::warning("The data or frame in pad {} of base plot {} is ignored: data belongs into the plots (shared data e.g. via a loop or a data template).", padID, basePlot.GetName());
    pad.GetData().clear();
    pad.mFrame.reset();
  }
  if (Remove(mBasePlots, basePlot.GetUniqueName())) logger::warning("Base plot {} already exists and will be replaced.", basePlot.GetName());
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
 * Adds a plot showing the colours the data of a pad of a base plot gets when it sets none, in this order: the pad's own colour list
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
 * Adds a plot showing the given colours, by default those SciRooPlot gives to data without a colour of its own, each with its name and index.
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
    logger::error("'{}' is not a valid {} pattern{}.", groupRegex.IsValid() ? name : group, groupRegex.IsValid() ? "name" : "group", RegexMatcher::WildcardHint({{"group", group}, {"name", name}}));
    return {};
  }
  return [groupRegex, nameRegex](const string& plotName, const string& plotGroup) { return groupRegex.Matches(plotGroup) && nameRegex.Matches(plotName); };
}

//**************************************************************************************************
/**
 * The name and the group of a plot from its unique name (<name>:<group>, also the title of its canvas).
 */
//**************************************************************************************************
std::pair<string, string> PlotManager::Impl::NameAndGroup(const string& uniqueName)
{
  const size_t separator = uniqueName.find(':');
  return {uniqueName.substr(0, separator), uniqueName.substr(separator + 1)};
}

//**************************************************************************************************
/**
 * Saves the plots whose name and group match the regular expressions to a file.
 */
//**************************************************************************************************
bool PlotManager::Impl::SavePlots(const string& name, const string& group, const optional<string>& file) const
{
  ptree plotTree;
  const auto matches = PlotMatcher(name, group);
  if (!matches) return false;

  for (const vector<Plot>& plots : {std::ref(mBasePlots), std::ref(mPlots)}) {
    for (const Plot& plot : plots) {
      if (plot.GetGroup() != kBasePlotGroup && !matches(plot.GetName(), plot.GetGroup())) continue;
      plotTree.put_child(plot.GetUniqueName(), plot.GetPropertyTree());
    }
  }
  const auto path = Config::InfoFile(file, mProjectName, Config::Get().PlotsFile(mProjectName), "save the plots");
  return path && Config::WriteInfoFile(*path, plotTree, "the plots");
}

//**************************************************************************************************
/**
 * Loads the plots whose name and group match the regular expressions from a file.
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
    logger::error("Could not load the plots: {}.", util::without_final_period(e.what()));
    return false;
  }

  // keys of the file that a plot does not read (misspelt, a part without its number, renamed in another version) are named: those the plot
  // written again does not hold (a file written by SciRooPlot holds no others)
  auto reportUnknownKeys = [&](const Plot& plot, const ptree& read) {
    vector<string> unknown;
    std::function<void(const ptree&, const ptree&, const string&)> compare = [&](const ptree& readNode, const ptree& writtenNode, const string& path) {
      map<string, size_t> occurrence;  // repeated keys (the rows of a legend) are compared in their order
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
    const string what = (plot.GetGroup() == kBasePlotGroup) ? fmt::format("Base plot {}", plot.GetName()) : "Plot " + Plot::Label(plot);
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
    if (curGroup == kBasePlotGroup) {
      try {
        Plot basePlot(plotTree.second);
        reportUnknownKeys(basePlot, plotTree.second);
        // loaded again by every call (e.g. group by group): replaced without the warning of AddBasePlot, but not a different one (of the
        // program or of another project), which the plots already defined would lose
        if (const Plot* present = FindBasePlot(basePlot.GetName()); present && present->GetPropertyTree() != basePlot.GetPropertyTree()) {
          logger::warning("Base plot {} of {} replaces a different one of the same name, also for the plots already defined with it.", basePlot.GetName(), plotsFile);
        }
        Remove(mBasePlots, basePlot.GetUniqueName());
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
    logger::log("Loaded {}.", plural(nBasePlotsLoaded, "base plot"));
    return true;
  }
  if (nMatched == 0) {
    const string hint = RegexMatcher::WildcardHint({{"group", group}, {"name", name}});
    logger::error("Found no plots matching the request {}{}{} in {}{}{}{}.", logger::begin_color(logger::Color::Green), name, logger::end_color(), logger::begin_color(logger::Color::Yellow), group, logger::end_color(), hint.empty() ? " (plot .+ .+ list shows all plots of the project)" : hint);
  } else if (nLoaded == 0) {
    logger::error("{} matched the request but none could be loaded.", plural(nMatched, "plot"));
  } else if (nLoaded > 1) {
    logger::log("Found {} matching the request.", plural(nLoaded, "plot"));
  }
  return nLoaded != 0;
}

//**************************************************************************************************
/**
 * Generates the plots whose name and group match the regular expressions.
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
    auto forgetErrors = RememberErrors(firstErrors);
    auto restore = make_scope_guard([this, wasMuted = logger::muted()]() {
      logger::muted() = wasMuted;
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
  const plot_mode_t plotMode(mode);
  // numbers are read (tables) and written (axis labels, values drawn as text, statistics boxes) by C functions following LC_NUMERIC:
  // in a program that set a locale with a decimal comma (Python's locale.setlocale) ROOT writes "0,5" beside "0.5" of fmt, and the
  // label "0," at the end of an axis; the plots are made with the C locale, the program keeps its own
  const string numericLocale = std::setlocale(LC_NUMERIC, nullptr);
  std::setlocale(LC_NUMERIC, "C");
  auto localeGuard = make_scope_guard([&numericLocale]() { std::setlocale(LC_NUMERIC, numericLocale.data()); });
  if (!mFurtherMode) mMissingBasePlots.clear();  // a missing base plot is reported once per call
  const bool isInteractiveMode = plotMode.IsInteractive();
  const bool needsDisplay = plotMode.NeedsDisplay();
  // said once for all plots (a program plotting in memory has no project directory unless it sets one); print writes nothing
  if (!isInteractiveMode && plotMode != plot_mode_t::print && mWriter.OutputFolder().empty() && !Config::Get().OutputDirOverride()) {
    logger::error("No output directory was specified: set one with {} before writing plots in mode '{}'.", mWriter.HowToSetOutputDirectory(), mode);
    return false;
  }
  // likewise an output directory that cannot be created, before anything is painted
  if (!isInteractiveMode && plotMode != plot_mode_t::print && !mWriter.CreateOutputDirectory()) return false;
  // plotting uses multi-threading, the classic canvas and fewer ROOT messages; the settings of the calling program are restored afterwards
  const bool wasMTEnabled = ROOT::IsImplicitMTEnabled();
  const bool wasWebDisplay = gROOT->IsWebDisplay();
  const TString webDisplay = gROOT->GetWebDisplay();
  auto globalsGuard = make_scope_guard([wasMTEnabled, wasWebDisplay, webDisplay, wasBatch = gROOT->IsBatch()]() {
    gROOT->SetBatch(wasBatch);
    if (wasWebDisplay) gROOT->SetWebDisplay(webDisplay.Data());
    if (!wasMTEnabled) ROOT::DisableImplicitMT();
  });
  // the look of the plots comes from their definitions only: they are painted with a style of their own, not with what ~/.rootrc
  // (Canvas.Style) or the calling program changed in gStyle; the program gets its style, its palette and ForceStyle back
  TStyle* callersStyle = gStyle;
  TArrayI callersPalette = TColor::GetPalette();
  gStyle = nullptr;  // a new style takes its axes from gStyle, if there is one
  auto plotStyle = std::make_unique<TStyle>("SciRooPlot", "style the plots are painted with");
  {
    TVirtualPad::TContext keepCurrentPad(nullptr);  // some of its setters paint the current pad again, one of the calling program
    plotStyle->Reset("Modern");
  }
  plotStyle->cd();
  auto styleGuard = make_scope_guard([&plotStyle, callersStyle, &callersPalette, wasForced = gROOT->GetForceStyle()]() {
    PlotPainter::RestoreStyle();
    gStyle = callersStyle;
    plotStyle.reset();
    TColor::SetPalette(callersPalette.GetSize(), callersPalette.GetArray());
    gROOT->ForceStyle(wasForced);
  });
  gROOT->ForceStyle(false);
  if (!wasMTEnabled) ROOT::EnableImplicitMT();
  gROOT->SetWebDisplay("off");
  auto quiet = ignore_root_messages_below(kWarning);
  auto handlersGuard = set_aside_root_message_handlers();
  // ROOT's "Something strange: num. of critical sectors not equal 2" for the empty lego plot that draws the frame of every 3d view, in
  // spherical coordinates over a narrow range: the picture is the same as without it
  auto sectorsGuard = filter_root_messages([](Int_t, Bool_t, const char* location, const char*) { return TString(location) == "TView3D::FindThetaSectors"; });
  // the files opened and closed while plotting would leave gDirectory at gROOT: objects the caller makes afterwards
  // would no longer go into the file it had open
  TDirectory::TContext keepCurrentDirectory;
  mWriter.Start();

  // a caller that set ROOT's batch mode (gROOT->SetBatch) gets no windows; a canvas made then would still paint through gVirtualX,
  // which is the display interface once ROOT's graphics were initialised, and crash
  if (gROOT->IsBatch()) {
    if (needsDisplay) {
      logger::error("Mode '{}' needs a graphical display, but ROOT runs in batch mode (is DISPLAY set, or was gROOT->SetBatch called?).", mode);
      return false;
    }
  } else if (needsDisplay && !mBrowser.HasDisplay()) {
    logger::error("Mode '{}' needs a graphical display (is DISPLAY set?).", mode);
    return false;
  }
  // all other modes draw in batch mode, which needs ROOT's batch graphics (a window may have been opened, e.g. by the display check above)
  auto graphicsGuard = use_batch_graphics(!needsDisplay);
  // first determine which data needs to be loaded
  vector<Plot*> selectedPlots;

  const auto matches = PlotMatcher(name, group);
  if (!matches) return false;

  // only what the selected plots need is read: the requests of earlier calls and what they could not read are dropped (data read stays buffered)
  mReader.StartRequests();
  for (auto& plot : mPlots) {
    if (!matches(plot.GetName(), plot.GetGroup())) continue;
    selectedPlots.push_back(&plot);
    if (plotMode == plot_mode_t::print) continue;  // printing the definitions needs no data

    RequestDataOf(plot);
  }

  if (selectedPlots.empty()) {
    logger::error("No plots were created: found no plots matching the request {}{}{} in {}{}{}{}.", logger::begin_color(logger::Color::Green), name, logger::end_color(), logger::begin_color(logger::Color::Yellow), group, logger::end_color(), RegexMatcher::WildcardHint({{"group", group}, {"name", name}}));
    return false;
  }
  if (plotMode == plot_mode_t::print) {
    bool allPrinted = true;
    for (auto plot : selectedPlots) {
      allPrinted = GeneratePlot(*plot, plotMode) && allPrinted;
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
    logger::log("Reading {} from {}{}.", plural(nItemsToRead, "data item"), (nInputs) ? plural(nInputs, "file") + " of " : "", plural(sourcesToRead.size(), "data source"));
  }
  try {
    if (!mFurtherMode) mReader.FillBuffer();
    mWriter.SetUpJoinedFile(plotMode, selectedPlots);
    mBrowser.Start();
    if (isInteractiveMode) WindowBrowser::SetTerminalKeys(true);
    auto terminalKeysGuard = make_scope_guard([]() { WindowBrowser::SetTerminalKeys(false); });

    // generate plots
    bool allCreated = true;
    auto reportFailure = [&](Plot* plot) {
      ReportFailedPlot(*plot);
      allCreated = false;
    };
    if (plotMode == plot_mode_t::show) {
      mBrowser.Browse(selectedPlots, plotMode, reportFailure);
    } else {
      for (auto plot : selectedPlots) {
        if (!GeneratePlot(*plot, plotMode)) reportFailure(plot);
        if (mBrowser.ExitRequested()) break;
      }
    }
    if (isInteractiveMode) mBrowser.Finish();
    ReportMissingData(selectedPlots);
    const bool closed = mWriter.CloseJoinedFile();
    const bool saved = mWriter.SaveOutputFile(plotMode, selectedPlots);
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
  if (plot.RefersToData()) {
    vector<string> problems;  // said when the plot is made
    Plot resolved = plot.WithRatioInputs(problems);
    RequestDataOf(resolved);
    return;
  }
  for (const auto& refFunc : RefFuncsDrawn(plot))
    mReader.RequestData(refFunc->GetDataSource(), refFunc->GetName());
  for (auto& [padID, pad] : plot.GetPads()) {
    if (padID == 0) continue;  // data and frame of pad 0 are not drawn (AddPlot warns about the data), so they are not read either
    auto padData = pad.GetData();
    if (pad.GetFrame()) padData.push_back(pad.GetFrame());  // the frame of a pad is read like its data
    for (const auto& data : padData) {
      mReader.RequestData(data->GetDataSource(), data->GetName(), data->GetDataInfo());
      if (const auto ratio = std::dynamic_pointer_cast<Plot::Pad::Ratio>(data)) {
        mReader.RequestData(ratio->GetDenomDataSource(), ratio->GetDenomName(), ratio->GetDenomDataInfo());
      }
    }
  }
}

//**************************************************************************************************
/**
 * The summary of the data the plots could not get, whether not found or failed to read, at the end of the run (its details came with each plot).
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
    logger::error("{} of {} plots could not be created due to {}.", nAffectedPlots, selectedPlots.size(), plural(missingItems.size(), "missing data item"));
  }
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
  set<string> named;  // the same data can be shown several times (beside its ratio)
  for (const auto& [dataSource, name, dataInfo] : missingData) {
    string missing = "\n         - missing " + DataReader::DataLocation(dataSource, name);
    if (!dataInfo.dataDims.empty()) missing += " [" + dataInfo.GetDescription() + "]";
    if (!named.insert(missing).second) continue;
    message += missing + mReader.MissingReason(dataSource, name);
  }
  // the message names the plot itself: a line of its own, below no line naming a plot; in the run report it is about the plot
  logger::plot_scope aboutNone("");
  auto* reported = logger::detail::reported_messages();
  const size_t nReported = (reported) ? reported->size() : 0u;
  logger::error("{}", message);
  if (reported && reported->size() > nReported) reported->back().plot = Plot::Label(plot);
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
  if (plot.RefersToData()) {
    vector<string> problems;  // said when the plot is made
    Plot resolved = plot.WithRatioInputs(problems);
    return GetNeededData(resolved);
  }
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
      if (const auto ratio = std::dynamic_pointer_cast<Plot::Pad::Ratio>(data)) {
        needed.emplace_back(ratio->GetDenomDataSource(), ratio->GetDenomName(), ratio->GetDenomDataInfo());
      }
    }
  }
  return needed;
}

//**************************************************************************************************
/**
 * Determines which of a plot's required data entries are missing from the buffer.
 */
//**************************************************************************************************
vector<tuple<string, string, Plot::Pad::Data::data_info_t>> PlotManager::Impl::GetMissingData(Plot& plot)
{
  vector<tuple<string, string, Plot::Pad::Data::data_info_t>> missing;
  for (auto& item : GetNeededData(plot)) {
    const auto& [dataSource, name, dataInfo] = item;
    if (!mReader.Has(dataSource, name + dataInfo.GetNameSuffix())) missing.push_back(std::move(item));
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
        if (std::regex_match(basePlotName, shipped_base_plot())) {
          logger::error("Could not find base plot {}: add it with pm.AddBasePlot(pm.MakeBasePlot(\"{}\")) or define it yourself.", basePlotName, basePlotName);
        } else {
          logger::error("Could not find base plot {}: add a plot of that name with AddBasePlot (MakeBasePlot makes the layouts 1d, 1d_ratio, 2d, 1d_2x1, ...).", basePlotName);
        }
      }
      return nullopt;
    }
  }
  WarnReshaped(fullPlot, plot);
  if (plot.RefersToData()) {
    vector<string> problems;
    fullPlot += plot.WithRatioInputs(problems);
    for (const string& problem : problems)
      logger::error("{}", problem);
    if (!problems.empty()) return nullopt;
  } else {
    fullPlot += plot;
  }
  mBrowser.ApplyLogScales(fullPlot);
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
  std::smatch parts;
  string fitting;
  if (std::regex_match(baseName, parts, shipped_base_plot())) {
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
    "Its dimensions {} x {} change the proportions of its base plot {} ({} x {}), whose margins, tick lengths and text "
    "sizes are made for those: they come out distorted. A base plot made for the new proportions keeps them right{}; to make "
    "the plot larger, keep the width / height ratio of its base plot.",
    width, height, baseName, baseWidth, baseHeight, fitting);
}

//**************************************************************************************************
/**
 * Generates plot. With repainted, a plot of an interactive mode is handed back instead of being shown.
 */
//**************************************************************************************************
bool PlotManager::Impl::GeneratePlot(Plot& plot, const plot_mode_t& mode, shared_ptr<TCanvas>* repainted)
{
  const bool isInteractiveMode = mode.IsInteractive();

  if (plot.GetGroup().empty()) {
    logger::error("No group was specified for plot {}.", plot.GetName());
    return false;
  }
  if (mode == plot_mode_t::data) return GetMissingData(plot).empty();  // the input data is written as read: nothing is painted, no base plot needed
  // a plot in a window remembers its warnings, so that painting it again there on another scale (key l) gives only new ones
  auto* outerWarnings = std::exchange(logger::warning_memory(), (isInteractiveMode) ? &mBrowser.GivenWarnings(plot) : nullptr);
  auto forgetWarnings = make_scope_guard([outerWarnings]() { logger::warning_memory() = outerWarnings; });
  // the messages from here on are about this plot, until the plot is shown in a window (browsing gives messages of other plots)
  std::optional<logger::plot_scope> aboutPlot{std::in_place, Plot::Label(plot)};
  auto withBasePlot = FullPlot(plot);
  if (!withBasePlot) return false;
  Plot& fullPlot = *withBasePlot;
  // the hints the plot accepts (AcceptHint) are not given while it is painted
  std::map<int, std::set<string, std::less<>>> accepted;
  for (const auto& [padID, pad] : fullPlot.GetPads()) {
    for (const string& id : pad.GetAcceptedHints().value_or(vector<string>{})) {
      accepted[padID].insert(id);
    }
  }
  auto outerAccepted = std::exchange(logger::detail::accepted_hints(), std::move(accepted));
  auto acceptedGuard = make_scope_guard([&outerAccepted]() { logger::detail::accepted_hints() = std::move(outerAccepted); });
  if (mode == plot_mode_t::print) {
    logger::plot_scope namesPlot("");  // the listing names its plot itself
    logger::print("Settings of plot {}:", Plot::Label(fullPlot));
    Plot::Print(fullPlot.GetPropertyTree(), "");
    return true;
  }

  // a range whose ends were set one by one (SetMinRange, SetMaxRange, also one in the base plot and one in the plot) can end up inverted:
  // it is ignored, as SetRange ignores an inverted one
  for (auto& [padID, pad] : fullPlot.mPads) {
    for (auto& [axisLabel, axis] : pad.mAxes) {
      if (axis.mRange.min && axis.mRange.max && *axis.mRange.min >= *axis.mRange.max) {
        logger::warning("The range [{}, {}] of axis {} in pad {} is ignored: its minimum is not below its maximum.", *axis.mRange.min, *axis.mRange.max, axisLabel, padID);
        axis.mRange = {};
      }
    }
    for (auto& data : pad.mData) {
      for (auto [range, axisName] : {std::pair{&data->mRangeX, 'x'}, std::pair{&data->mRangeY, 'y'}}) {
        if (range->min && range->max && *range->min >= *range->max) {
          logger::warning("The {} range [{}, {}] of {} is ignored: its minimum is not below its maximum.", axisName, *range->min, *range->max, DataReader::DataLocation(data->GetDataSource(), data->GetName()));
          *range = {};
        }
      }
    }
  }

  // the personal scale settings only change the number of pixels of plots on screen and of bitmap files, vector files do not depend on them
  const bool isBitmapMode = mode.IsBitmap();
  PlotPainter painter(isInteractiveMode ? Config::Get().ScreenScale() : (isBitmapMode ? mPictureScale.value_or(Config::Get().BitmapScale()) : 1.), isInteractiveMode);
  gROOT->SetBatch(!isInteractiveMode && mode != plot_mode_t::macro);
  auto sharedAxes = fullPlot.GetSharedAxes();
  // a pad named by ShareAxis that the plot does not define is left out (it would otherwise be created, covering the whole canvas)
  for (auto& [axisLabel, axisGroups] : sharedAxes) {
    for (auto& group : axisGroups) {
      auto undefined = [&, axisLabel = axisLabel](uint8_t padID) {
        if (fullPlot.GetPads().count(padID)) return false;
        logger::warning("Pad {} is left out of the pads sharing the {} axis: the plot has no pad {}.", padID, axisLabel, padID);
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
  mPaintedAny = true;
  if (isBitmapMode || mode.IsPdf() || mode == plot_mode_t::eps || mode == plot_mode_t::ps) mWriter.WarnNonAsciiTexts(canvas.get());
  // the looks of its data, compared with those of the other plots of the run at its end
  if (!logger::muted() && !mFurtherMode && logger::detail::hints_wanted()) {
    for (const auto& look : painter.GetInputLooks()) {
      mRunLooks.emplace_back(Plot::Label(fullPlot), look);
    }
  }
  // at verbosity debug and in the run report: what the plot shows, pad by pad (for scripts and agents)
  string reportedPads;
  const bool reports = !logger::muted() && logger::detail::reported_messages();
  if (!logger::muted() && (reports || logger::detail::verbosity() >= logger::detail::level::debug)) LogReport(fullPlot, canvas.get(), painter, (reports) ? &reportedPads : nullptr);

  if (TColor::GetFreeColorIndex() > std::numeric_limits<int16_t>::max()) {
    // ROOT colour indices are of type short, which limits the number of custom colours
    logger::throw_out_of_range("Too many custom colours in one session.");
  }
  // if interactive mode is specified, open window instead of saving the plot
  if (repainted) {
    *repainted = canvas;
    return true;
  }
  if (isInteractiveMode) {
    if (reports) mReportedPlots.push_back({Plot::Label(fullPlot), fullPlot.GetName(), fullPlot.GetGroup(), "", std::move(reportedPads)});
    aboutPlot.reset();
    logger::warning_memory() = outerWarnings;
    return mBrowser.BrowseInteractively(fullPlot, mode, canvas);
  }

  mWriter.ForgetLastWrittenFile();  // a file of its own is reported (a plot added to a gif or pdf of several plots has none)
  const bool written = mWriter.WriteOutput(fullPlot, mode, canvas, painter.GetMapPalettes(), painter.GetWebAdaptation());
  if (reports) mReportedPlots.push_back({Plot::Label(fullPlot), fullPlot.GetName(), fullPlot.GetGroup(), (written) ? mWriter.LastWrittenFile() : "", std::move(reportedPads)});
  return written;
}

//**************************************************************************************************
/**
 * Logs that the plot was made.
 */
//**************************************************************************************************
void PlotManager::Impl::LogCreated(const Plot& plot) const
{
  if (mFurtherMode) return;
  logger::plot_scope namesPlot("");  // the line names its plot itself
  logger::log("Created plot {}.", Plot::Label(plot));
}

//**************************************************************************************************
/**
 * Hints at an input shown in several plots of a run beside the same inputs with looks set in their definitions that differ (colour or marker), or as the first
 * data of its pad with different x axis titles: in a series of figures the same data keeps its look and the same quantity its title.
 */
//**************************************************************************************************
void PlotManager::Impl::HintLooksAcrossPlots() const
{
  std::map<string, vector<const std::pair<string, PlotPainter::input_look_t>*>> byInput;
  for (const auto& entry : mRunLooks) {
    byInput[entry.second.input].push_back(&entry);
  }
  for (const auto& [input, shown] : byInput) {
    // the first pair of plots whose set looks differ, and the first whose titles differ
    bool lookSaid{}, titleSaid{};
    for (size_t i = 0; i < shown.size(); ++i) {
      for (size_t j = i + 1; j < shown.size(); ++j) {
        const auto& [plotA, a] = *shown[i];
        const auto& [plotB, b] = *shown[j];
        if (plotA == plotB) continue;
        const bool otherColor = a.colorOf == b.colorOf && !PlotHints::Alike(a.color, b.color), otherMarker = a.markerStyle && b.markerStyle && *a.markerStyle != *b.markerStyle;
        // (only beside the same inputs: among other data a colour may well tell apart something else, an energy or a centrality)
        if (!lookSaid && a.comparesLook && b.comparesLook && a.set && b.set && a.padInputs == b.padInputs && (otherColor || otherMarker)) {
          lookSaid = true;
          logger::hint({"look-across-plots", 0}, "Input {} is drawn with another {} in plot {} (pad {}) than in plot {} (pad {}), both set in the definitions: the same data keeps its look across figures, one Data template for it gives it in both.",
                       input, (otherColor && otherMarker) ? "colour and marker" : ((otherColor) ? "colour" : "marker"), plotB, b.pad, plotA, a.pad);
        }
        if (!titleSaid && a.xTitle && b.xTitle && !a.xTitle->empty() && !b.xTitle->empty() && *a.xTitle != *b.xTitle) {
          titleSaid = true;
          logger::hint({"title-across-plots", 0}, "Input {} gives the frame of plot {} (pad {}) with the x axis title '{}' and of plot {} (pad {}) with '{}': the same quantity keeps its title across figures.", input, plotA, a.pad, *a.xTitle,
                       plotB, b.pad, *b.xTitle);
        }
      }
    }
  }
}

//**************************************************************************************************
/**
 * Counts the hints of a run (from verbosity hint on; none only for plots painted); with SCIROOPLOT_STRICT a hint fails the run.
 */
//**************************************************************************************************
bool PlotManager::Impl::ReportHints(bool painted) const
{
  logger::plot_scope aboutRun("");  // the count is about the run, below no plot
  const auto& [hints, plots] = logger::detail::hint_count();
  if (hints) {
    const size_t hintedPlots = plots.size() - plots.count("");  // (hints comparing plots belong to none)
    logger::detail::hint_summary("{}{}.", plural(hints, "hint"), (hintedPlots) ? " in " + plural(hintedPlots, "plot") : "");
  } else if (painted) {
    logger::detail::hint_summary("No hints.");
  }
  if (!Config::Get().Strict() || !hints) return true;
  logger::error("SCIROOPLOT_STRICT is set and the run gave {}: fix what {} at, or accept a hint whose flaw is meant with Pad::AcceptHint(<id>).", plural(hints, "hint"), (hints == 1) ? "it points" : "they point");
  return false;
}

//**************************************************************************************************
/**
 * Writes the run report (SCIROOPLOT_REPORT) as json: each plot made with the pads it shows (as at verbosity debug), the file written and
 * the messages about it, then the messages about none of them and the number of hints, warnings and errors of the run; false if it cannot be written.
 */
//**************************************************************************************************
bool PlotManager::Impl::WriteReport(bool ok) const
{
  auto jsonMessage = [](const logger::detail::reported_message_t& message) {
    const string about = (message.level == "hint") ? fmt::format(R"(, "id": {}, "pad": {})", json_string(message.id), message.pad) : "";
    return fmt::format(R"({{"level": "{}"{}, "text": {}}})", message.level, about, json_string(message.text));
  };
  std::map<string, size_t> counts;
  vector<bool> placed(mReportedMessages.size());
  vector<string> plots;
  for (const auto& plot : mReportedPlots) {
    vector<string> messages;
    for (size_t i = 0; i < mReportedMessages.size(); ++i) {
      if (placed[i] || mReportedMessages[i].plot != plot.label) continue;
      placed[i] = true;
      messages.push_back(jsonMessage(mReportedMessages[i]));
    }
    plots.push_back(fmt::format(R"({{"plot": {}, "name": {}, "group": {}, "file": {}, "pads": {}, "messages": [{}]}})", json_string(plot.label), json_string(plot.name), json_string(plot.group),
                                (plot.file.empty()) ? "null" : json_string(plot.file), (plot.pads.empty()) ? "[]" : plot.pads, join_strings(messages, ", ")));
  }
  vector<string> others;  // about no plot made (a plot that failed, or the run as a whole)
  for (size_t i = 0; i < mReportedMessages.size(); ++i) {
    ++counts[mReportedMessages[i].level];
    if (placed[i]) continue;
    // a message about a plot that was not made names it
    string message = jsonMessage(mReportedMessages[i]);
    if (!mReportedMessages[i].plot.empty()) message.insert(message.size() - 1, R"(, "plot": )" + json_string(mReportedMessages[i].plot));
    others.push_back(std::move(message));
  }
  // written as the other output files: through a temporary file, into a folder made for it
  const string& file = Config::Get().ReportFile();
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(file).parent_path(), ec);
  vector<string> files;  // every file the run wrote: also those of later modes (pdf,png), of several plots (pdf+, root+) and of mode data
  for (const auto& written : mWriter.FilesOfRun())
    files.push_back(json_string(written));
  const string report = fmt::format(R"({{"ok": {}, "hints": {}, "warnings": {}, "errors": {}, "files": [{}], "plots": [{}], "messages": [{}]}})", ok, counts["hint"], counts["warning"], counts["error"], join_strings(files, ", "),
                                    join_strings(plots, ",\n "), join_strings(others, ",\n "));
  if (!util::write_file(file, report + "\n")) {
    logger::error("Could not write the run report {} (SCIROOPLOT_REPORT).", file);
    return false;
  }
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
  map<PlotPainter::pad_axis_t, uint8_t> rangeSetters;  // as the plot sets its ranges, before the pads of a group get the one of their first
  for (const auto& [axisLabel, axisGroups] : sharedAxes) {
    for (const auto& group : axisGroups) {
      for (uint8_t padID : group.pads) {
        rangeSetters[{padID, axisLabel}] = RangeSetter(fullPlot, sharedAxes, padID, axisLabel);
      }
    }
  }
  painter.SetRangeSetters(std::move(rangeSetters));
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
            logger::warning("The pads sharing the {} axis with pad {} set different {}: the one of pad {} is used.", axisLabel, padID, what, valuePad);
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
            auto axis = (pad != pads.end()) ? pad->second.GetAxes().find('Z') : map<char, Plot::Pad::Axis>::const_iterator{};
            if (pad != pads.end() && axis != pad->second.GetAxes().end() && axis->second.GetLog()) return *axis->second.GetLog();
          }
          return false;
        };
        auto content = std::find_if(group.pads.begin(), group.pads.end(), [&](uint8_t padID) { return contentPads.count(padID) > 0; });
        if (content != group.pads.end() && std::any_of(group.pads.begin(), group.pads.end(), isLog)) {
          logger::warning("Pad {} draws a 3d histogram, whose boxes ROOT colours linearly: they do not follow the log scale of its z group.", *content);
        }
        // one colour scale for the group, but each pad is painted with its own palette: the scale fits only some of them
        static const Plot::Pad noDefaults;
        const Plot::Pad& padDefaults = (pads.count(0)) ? pads.at(0) : noDefaults;
        optional<PlotPainter::palette_t> first;
        uint8_t firstPad{};
        for (uint8_t padID : group.pads) {
          auto pad = pads.find(padID);
          if (pad == pads.end()) continue;
          const auto palette = PlotPainter::PaletteOf(pad->second, padDefaults);
          if (!first) {
            first = palette;
            firstPad = padID;
          } else if (*first != palette) {
            // named: the pad that sets its own palette (the first one painted differently from the others may take pad 0's)
            const bool own = pad->second.GetPalette() || pad->second.GetPaletteGradient().rgbEndpoints;
            logger::warning("Pad {} sets another palette than the pads it shares one colour scale with; separate the panels with a gap for own scales.", (own) ? padID : firstPad);
            break;
          }
        }
      }
    }
  }
  painter.SetSharedAxes(groups);
  // the errors of the first paint (SciRooPlot's and ROOT's) are not repeated by a second one, new ones are given
  logger::error_memory_t firstErrors;
  auto forgetErrors = RememberErrors(firstErrors);  // a further mode of a run in several modes: nor those of the first mode
  // the automatic ranges: the union of the ranges the pads get on their own (with their room), known after a first paint;
  // the plot is painted again only if a pad got another range than the union
  // the hints are held back until the picture is final: those of a first paint that is painted again are dropped
  vector<logger::detail::held_hint_t> heldHints;
  const bool holdsHints = !logger::muted() && !logger::detail::held_hints();
  if (holdsHints) logger::detail::held_hints() = &heldHints;
  auto giveHints = make_scope_guard([&]() {
    if (!holdsHints) return;
    logger::detail::held_hints() = nullptr;
    for (auto& hint : heldHints) {
      logger::detail::give_hint(hint.about, std::move(hint.text));
    }
  });
  // the warnings of the first paint are remembered: a second paint gives those it adds (about what only the final picture shows)
  logger::warning_memory_t firstWarnings;
  const bool remembersWarnings = !logger::muted() && !logger::warning_memory();
  if (remembersWarnings) logger::warning_memory() = &firstWarnings;
  auto forgetFirstWarnings = make_scope_guard([remembersWarnings]() {
    if (remembersWarnings) logger::warning_memory() = nullptr;
  });
  Plot firstPlot = fullPlot;  // painting changes the plot (e.g. the legend rows of the data)
  std::unique_ptr<TCanvas> firstCanvas = Paint(painter, firstPlot);
  if (!firstCanvas) return nullptr;
  const size_t nFirstHints = heldHints.size();
  const auto ranges = painter.GetFrameRanges();
  set<PlotPainter::pad_axis_t> commonRanges;
  set<PlotPainter::pad_axis_t> unsharedAxes;  // axes with bin labels left out of their groups
  bool paintAgain{};
  vector<std::pair<char, vector<uint8_t>>> sharing;  // the pads of each group that share its axis
  set<PlotPainter::pad_axis_t> filledRanges;         // the axes whose range end lies beyond the data of their pad, but not beyond those of all pads sharing it
  // a pad whose data have no positive values (an empty histogram beside a filled one) lost the log scale of its group: with the range of the
  // pads that kept it the pad has one as well; its own range (from zero) does not count
  set<PlotPainter::pad_axis_t> takesLog;
  for (const auto& [axis, reason] : painter.GetDroppedLogs()) {
    const auto [padID, axisLabel] = axis;
    bool kept{};
    for (const auto& group : sharedAxes.at(axisLabel)) {
      if (std::find(group.pads.begin(), group.pads.end(), padID) == group.pads.end()) continue;
      for (uint8_t other : group.pads) {
        auto* pad = PlotPainter::FindPad(firstCanvas.get(), other);
        if (pad && ranges.count({other, axisLabel}) && !painter.GetContentScales().count(other) && ((axisLabel == 'X') ? pad->GetLogx() : ((axisLabel == 'Y') ? pad->GetLogy() : pad->GetLogz()))) kept = true;
      }
    }
    if (kept && ranges.count(axis) && !painter.GetLabelledAxes().count(axis)) {
      takesLog.insert(axis);
      paintAgain = true;
    } else {
      logger::warning("The log scale of the {} axis of pad {} is ignored: {}.", axisLabel, padID, reason);
    }
  }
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
            logger::warning("Pad {} is left out of the pads sharing the {} axis: {}.", padID, axisLabel,
                            (drawsNothing) ? "it draws nothing" : ((axisLabel == 'Z') ? "it draws no 2d histogram, graph or function and no 3d histogram (or a polar drawing)" : "it has no flat axis frame (a 3d view or a polar drawing)"));
          }
          continue;
        }
        members.push_back(padID);
      }
      // an axis with bin labels cannot be widened: it shares the range of the group only if it shows it already, else it keeps its own
      // (and its labels); the others share the union of theirs
      auto unionOf = [&ranges, &takesLog](const vector<uint8_t>& pads, char axis) {
        std::pair<double_t, double_t> u{std::numeric_limits<double_t>::infinity(), -std::numeric_limits<double_t>::infinity()};
        for (uint8_t padID : pads) {
          if (takesLog.count({padID, axis})) continue;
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
          logger::warning("Pad {} is left out of the pads sharing the {} axis: its axis has bin labels, which cannot be widened to a common range.{}", *it, axisLabel,
                          (group.fromLayout) ? " The panels touch and show different ranges there: separate them with a Gap() to show both axes." : "");
          unsharedAxes.insert({*it, axisLabel});
          members.erase(it);
          changed = true;
          break;
        }
      }
      std::tie(min, max) = unionOf(members, axisLabel);
      if (members.size() < 2) continue;
      sharing.emplace_back(axisLabel, members);
      // a histogram shows whole bins, a graph the range as given: a range that ends inside a bin gives them different frames,
      // and all pads get the end of the widest one
      optional<double_t> binMin, binMax;
      for (uint8_t padID : members) {
        const auto& [padMin, padMax] = ranges.at({padID, axisLabel});
        for (uint8_t from : {uint8_t{0}, padID}) {  // one set in both: only that of the pad is shown
          const auto axis = fullPlot[from].GetAxes().find(axisLabel);
          if (axis == fullPlot[from].GetAxes().end()) continue;
          const auto& givenMin = axis->second.GetMinRange();
          const auto& givenMax = axis->second.GetMaxRange();
          if (givenMin && TMath::AreEqualRel(padMin, painter.BinEnd(*firstCanvas, padID, axisLabel, *givenMin, false), 1e-9)) binMin = std::min(binMin.value_or(padMin), padMin);
          if (givenMax && TMath::AreEqualRel(padMax, painter.BinEnd(*firstCanvas, padID, axisLabel, *givenMax, true), 1e-9)) binMax = std::max(binMax.value_or(padMax), padMax);
        }
      }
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
        // one end beyond the data of all pads is not used (said below)
        const bool beyondMin = givenMin && !givenMax && *givenMin >= max;
        const bool beyondMax = givenMax && !givenMin && *givenMax <= min;
        if (!beyondMin && !beyondMax) filledRanges.insert({padID, axisLabel});
        // a panel whose own range is a small part of the common one shows its data squeezed
        if (axisLabel != 'Z' && !isLog && !givenMin && !givenMax && (padMax - padMin) < 0.1 * (max - min)) {
          logger::hint({"squeezed-panel", padID}, "Pad {} shares its {} axis with other pads, and its own range ({:.4g} to {:.4g}) is {:.2g}% of the common one ({:.4g} to {:.4g}): its data are squeezed; a Gap() between the panels gives each its own axis.",
                       padID, static_cast<char>(std::tolower(axisLabel)), padMin, padMax, 100. * (padMax - padMin) / (max - min), min, max);
        }
        if (!givenMin || beyondMin || (isLog && *givenMin <= 0.))
          axis.SetMinRange(min);
        else if (binMin)
          axis.SetMinRange(*binMin);
        if (!givenMax || beyondMax || (isLog && *givenMax <= 0.))
          axis.SetMaxRange(max);
        else if (binMax)
          axis.SetMaxRange(*binMax);
        commonRanges.insert({padID, padAxis});
      }
    }
  }
  for (const auto& [axis, message] : painter.GetEmptyRanges()) {
    if (!filledRanges.count(axis)) logger::warning("{}", message);
  }
  // a 3d view or polar drawing shows the labels and title the layout hides (painted again); a flat panel beside one keeps them hidden,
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
        logger::hint({"hidden-labels", padID}, "The {} labels and title of pad {} are hidden beside pad {}, which shares no axis with it (a 3d view or a polar drawing); separate them with a Gap() to show them.",
                     static_cast<char>(std::tolower(axisLabel)), padID, *unshared);
      }
    }
  }
  if (!paintAgain) return firstCanvas;
  // the messages of the first paint are not repeated; its hints are about a picture that is not kept: the second paint gives its own
  firstCanvas.reset();
  heldHints.erase(heldHints.begin(), heldHints.begin() + nFirstHints);
  auto muteHints = make_scope_guard([wasUnmuted = logger::detail::hints_unmuted()]() { logger::detail::hints_unmuted() = wasUnmuted; });
  logger::detail::hints_unmuted() = holdsHints;
  painter.SetFlatPads(flatPads, unsharedAxes);
  painter.SetSharedAxes(groups, commonRanges);
  auto quiet = ignore_root_messages_below(kError);
  firstErrors.muteRecorded = true;
  std::unique_ptr<TCanvas> canvas;
  {
    logger::mute_scope muted;
    if (remembersWarnings) firstWarnings.givesNew = true;
    canvas = Paint(painter, fullPlot);
  }
  if (!canvas) return nullptr;
  // histograms of different bins have no common frame if an end lies inside a bin of one of them: its frame reaches further
  const auto finalRanges = painter.GetFrameRanges();
  for (const auto& [axisLabel, members] : sharing) {
    if (axisLabel == 'Z') continue;  // contents: no bins
    auto first = finalRanges.find({members.front(), axisLabel});
    if (first == finalRanges.end()) continue;
    for (uint8_t padID : members) {
      auto range = finalRanges.find({padID, axisLabel});
      if (range == finalRanges.end()) continue;
      const auto& [min, max] = first->second;
      const auto& [padMin, padMax] = range->second;
      if (TMath::AreEqualRel(padMin, min, 1e-9) && TMath::AreEqualRel(padMax, max, 1e-9)) continue;
      logger::warning("Pads {} and {} share the {} axis but show different ranges of it ({:g} to {:g} and {:g} to {:g}), since their bins differ: set a range that ends at bin edges of both.", members.front(), padID,
                      axisLabel, min, max, padMin, padMax);
      break;
    }
  }
  return canvas;
}

//**************************************************************************************************
/**
 * The pad in which the range of an axis (X, Y, Z, or C for the contents of a 3d histogram) of a pad is set: pads sharing the axis have one
 * range, the first of them setting it decides (ApplySharedAxes), else the pad itself.
 */
//**************************************************************************************************
uint8_t PlotManager::Impl::RangeSetter(const Plot& fullPlot, const map<char, vector<Plot::shared_group_t>>& sharedAxes, uint8_t padID, char axisLabel)
{
  const auto shared = sharedAxes.find((axisLabel == 'C') ? 'Z' : axisLabel);
  if (shared == sharedAxes.end()) return padID;
  const auto& pads = fullPlot.GetPads();
  auto setsRange = [&](uint8_t member) {
    auto memberPad = pads.find(member);
    if (memberPad == pads.end()) return false;
    auto memberAxis = memberPad->second.GetAxes().find(axisLabel);
    return memberAxis != memberPad->second.GetAxes().end() && (memberAxis->second.GetMinRange() || memberAxis->second.GetMaxRange());
  };
  uint8_t setterPad = padID;
  for (const auto& group : shared->second) {
    if (std::find(group.pads.begin(), group.pads.end(), padID) == group.pads.end()) continue;
    if (auto first = std::find_if(group.pads.begin(), group.pads.end(), setsRange); first != group.pads.end()) {
      setterPad = *first;
    }
  }
  return setterPad;
}

//**************************************************************************************************
/**
 * Reports what the painted plot shows, pad by pad, for scripts and agents that cannot look at it: the frame (axis ranges, log), each
 * data item as drawn (class, drawing option, marker, line and fill, and for 1d data in a flat pad how many values within the x range of
 * the frame lie above or below it), the line a double-click in show mode prints for each legend, text, statistics box, image and shape,
 * and the rows of each legend (labels with their placeholders filled in). Logged at verbosity debug; with json, also written there as
 * the pads of the plot in the run report.
 */
//**************************************************************************************************
void PlotManager::Impl::LogReport(const Plot& plot, TCanvas* canvas, const PlotPainter& painter, string* json) const
{
  const bool logs = logger::detail::verbosity() >= logger::detail::level::debug;
  auto colorText = [](Color_t index) {
    const TColor* color = gROOT->GetColor(index);
    if (!color) return fmt::format("colour {}", index);
    auto component = [](float_t value) { return static_cast<int32_t>(value * 255.f + 0.5f); };
    const string rgb = fmt::format("#{:02x}{:02x}{:02x}", component(color->GetRed()), component(color->GetGreen()), component(color->GetBlue()));
    return (color->GetAlpha() < 1.f) ? fmt::format("{} alpha {:.2g}", rgb, color->GetAlpha()) : rgb;
  };
  auto number = [](double_t value) { return (std::isfinite(value)) ? fmt::format("{:.6g}", value) : string("null"); };
  // in the report a colour as "colour": "#rrggbb", with "alpha" where it is transparent (null for an index without colour)
  auto jsonColor = [](Color_t index) {
    const TColor* color = gROOT->GetColor(index);
    if (!color) return fmt::format(R"("colour": null, "colour_index": {})", index);  // an index without colour: no rgb to give
    auto component = [](float_t value) { return static_cast<int32_t>(value * 255.f + 0.5f); };
    const string rgb = fmt::format(R"("colour": "#{:02x}{:02x}{:02x}")", component(color->GetRed()), component(color->GetGreen()), component(color->GetBlue()));
    return (color->GetAlpha() < 1.f) ? fmt::format(R"({}, "alpha": {:.2g})", rgb, color->GetAlpha()) : rgb;
  };
  vector<string> jsonPads;
  for (auto* padObj : *canvas->GetListOfPrimitives()) {
    auto* pad = dynamic_cast<TPad*>(padObj);
    if (!pad || !str_starts_with(pad->GetName(), PlotPainter::kPadPrefix)) continue;
    vector<string> lines;  // a shape drawn as two objects (a region and its outline) is reported once
    auto add = [&](const string& what, const string& text) {
      lines.push_back(fmt::format("{}Pad {}, {}{}: {}", logger::begin_color(logger::Color::Yellow), pad->GetNumber(), what, logger::end_color(), text));
    };
    // the pad in the run report: its frame, data, boxes and shapes, and legend rows
    string jsonFrame = "null";
    vector<string> jsonData, jsonBoxes, jsonLegends;
    bool polar{};
    for (auto* obj : *pad->GetListOfPrimitives())
      polar = polar || obj->InheritsFrom("TGraphPolargram");
    const bool flat = !pad->GetView() && !polar;
    // the colour range of 2d data is the one of the frame the data is drawn on (the data keeps its own minimum and maximum)
    const TH1* frameHist = dynamic_cast<TH1*>(pad->GetListOfPrimitives()->FindObject(fmt::format("{}{}", PlotPainter::kAxisHistPrefix, pad->GetNumber()).data()));
    // a ColorScale() cell draws the scale of another pad, with a frame of its own that shows nothing
    const auto padSettings = plot.GetPads().find(static_cast<uint8_t>(pad->GetNumber()));
    const int32_t scaleOf = (padSettings != plot.GetPads().end()) ? padSettings->second.GetColorScaleOf().value_or(0) : 0;
    const TH1* cellScale = dynamic_cast<TH1*>(pad->GetListOfPrimitives()->FindObject(fmt::format("{}{}", PlotPainter::kColorScalePrefix, pad->GetNumber()).data()));
    if (scaleOf > 0 && cellScale) {
      add("colour scale", fmt::format("of pad {}, z {:.4g} to {:.4g}{}", scaleOf, cellScale->GetMinimum(), cellScale->GetMaximum(), (pad->GetLogz()) ? " (log)" : ""));
      jsonFrame = fmt::format(R"({{"kind": "colour scale", "of": {}, "z": {{"min": {}, "max": {}, "log": {}}}}})", scaleOf, number(cellScale->GetMinimum()), number(cellScale->GetMaximum()), pad->GetLogz() != 0);
    } else if (pad->GetView()) {
      add("frame", "a 3d view");
      jsonFrame = R"({"kind": "3d"})";
    } else if (polar) {
      add("frame", "polar");
      jsonFrame = R"({"kind": "polar"})";
    } else if (!frameHist) {
      add("frame", "none");
    } else {
      auto range = [](char axis, double_t low, double_t high, bool log) { return fmt::format("{} {:.4g} to {:.4g}{}", axis, (log) ? std::pow(10., low) : low, (log) ? std::pow(10., high) : high, (log) ? " (log)" : ""); };
      add("frame", range('x', pad->GetUxmin(), pad->GetUxmax(), pad->GetLogx()) + ", " + range('y', pad->GetUymin(), pad->GetUymax(), pad->GetLogy()));
      auto jsonRange = [&](double_t low, double_t high, bool log) { return fmt::format(R"({{"min": {}, "max": {}, "log": {}}})", number((log) ? std::pow(10., low) : low), number((log) ? std::pow(10., high) : high), log); };
      jsonFrame = fmt::format(R"({{"kind": "flat", "x": {}, "y": {}}})", jsonRange(pad->GetUxmin(), pad->GetUxmax(), pad->GetLogx()), jsonRange(pad->GetUymin(), pad->GetUymax(), pad->GetLogy()));
    }
    // the data, named <number>:<name> (0: the reference function); the frame drawn by a copy of the first data (AXIS) is not data
    vector<TLegend*> legends;
    for (TObjLink* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
      TObject* obj = link->GetObject();
      if (auto* legend = dynamic_cast<TLegend*>(obj); legend && str_starts_with(legend->GetName(), PlotPainter::kLegendBoxPrefix)) {
        legends.push_back(legend);
      }
      const auto dataNumber = PlotPainter::DataNumber(obj);
      TString option = link->GetOption();
      option.ToUpper();
      option.ReplaceAll("SAME", "");
      option = option.Strip(TString::kBoth);
      if (!dataNumber || option.Contains("AXIS")) continue;
      string look = fmt::format("{} drawn \"{}\"", obj->ClassName(), option.Data());
      const string dataLabel = painter.DataLabel(obj);
      vector<string> jsonLook{fmt::format(R"("number": {})", *dataNumber), fmt::format(R"("name": {})", json_string((dataLabel.empty()) ? PlotPainter::DrawnName(obj) : dataLabel)),
                              fmt::format(R"("class": {})", json_string(obj->ClassName())), fmt::format(R"("option": {})", json_string(option.Data()))};
      const auto* hist = dynamic_cast<TH1*>(obj);
      if (const auto* marker = dynamic_cast<TAttMarker*>(obj)) {
        look += fmt::format(", marker {} {} size {:.3g}", marker->GetMarkerStyle(), colorText(marker->GetMarkerColor()), marker->GetMarkerSize());
        jsonLook.push_back(fmt::format(R"("marker": {{"style": {}, {}, "size": {}}})", marker->GetMarkerStyle(), jsonColor(marker->GetMarkerColor()), number(marker->GetMarkerSize())));
      }
      if (const auto* line = dynamic_cast<TAttLine*>(obj)) {
        look += fmt::format(", line {} {} width {}", line->GetLineStyle(), colorText(line->GetLineColor()), line->GetLineWidth());
        jsonLook.push_back(fmt::format(R"("line": {{"style": {}, {}, "width": {}}})", line->GetLineStyle(), jsonColor(line->GetLineColor()), line->GetLineWidth()));
      }
      if (const auto* fill = dynamic_cast<TAttFill*>(obj)) {
        look += (fill->GetFillStyle() == 0) ? ", no fill" : fmt::format(", fill {} {}", fill->GetFillStyle(), colorText(fill->GetFillColor()));
        jsonLook.push_back((fill->GetFillStyle() == 0) ? R"("fill": null)" : fmt::format(R"("fill": {{"style": {}, {}}})", fill->GetFillStyle(), jsonColor(fill->GetFillColor())));
      }
      if (hist && hist->GetDimension() == 2 && !pad->GetView()) {
        const TH1* zHist = (frameHist && frameHist->GetDimension() == 2) ? frameHist : hist;
        look += fmt::format(", z {:.4g} to {:.4g}{}", zHist->GetMinimum(), zHist->GetMaximum(), (pad->GetLogz()) ? " (log)" : "");
        jsonLook.push_back(fmt::format(R"("z": {{"min": {}, "max": {}, "log": {}}})", number(zHist->GetMinimum()), number(zHist->GetMaximum()), pad->GetLogz() != 0));
      }
      // a histogram drawn with HBAR has its bins along y and its values along x
      const bool hbar = hist && option.Contains("HBAR");
      if (auto counted = (flat) ? PlotPainter::CountInFrame(obj, pad, hbar) : nullopt) {
        look += fmt::format("; {} {} within the {} range of the frame", counted->values, (hist) ? "bins" : "points", (hbar) ? 'y' : 'x');
        if (counted->above) look += fmt::format(", {} {} it", counted->above, (hbar) ? "right of" : "above");
        if (counted->below) look += fmt::format(", {} {} it", counted->below, (hbar) ? "left of" : "below");
        // in the report always above and below the value range of the frame, also for HBAR (where they lie right and left of it)
        jsonLook.push_back(fmt::format(R"("in_frame": {{"values": {}, "above": {}, "below": {}}})", counted->values, counted->above, counted->below));
      }
      add((dataNumber == 0u) ? "reference function" : fmt::format("data {} ({})", *dataNumber, (dataLabel.empty()) ? PlotPainter::DrawnName(obj) : dataLabel), look);
      jsonData.push_back("{" + join_strings(jsonLook, ", ") + "}");
    }
    for (auto* obj : *pad->GetListOfPrimitives()) {
      auto* imagePad = dynamic_cast<TPad*>(obj);  // an image is drawn in a sub-pad of its pad
      const auto report = (imagePad && str_starts_with(imagePad->GetName(), PlotPainter::kImageBoxPrefix)) ? PositionReport(imagePad, imagePad) : PositionReport(obj, pad);
      if (report && std::find(lines.begin(), lines.end(), *report) == lines.end()) {
        lines.push_back(*report);
        jsonBoxes.push_back(json_string(*report));
      }
    }
    // the rows of each legend: label (placeholders filled in) and symbol
    for (auto* legend : legends) {
      size_t row = 0;
      string jsonTitle = "null";
      vector<string> jsonRows;
      for (auto* entryObj : *legend->GetListOfPrimitives()) {
        const auto* entry = static_cast<TLegendEntry*>(entryObj);
        // the title (TLegend::SetHeader) is an entry of its own, not a row the user added
        if (TString(entry->GetOption()).EqualTo("h", TString::kIgnoreCase)) {
          add(fmt::format("legend {}, title", PlotPainter::BoxLabel(legend->GetName())), fmt::format("\"{}\"", entry->GetLabel()));
          jsonTitle = json_string(entry->GetLabel());
          continue;
        }
        const string symbol = (std::strlen(entry->GetOption())) ? fmt::format("symbol \"{}\"", entry->GetOption()) : "no symbol";
        add(fmt::format("legend {}, row {}", PlotPainter::BoxLabel(legend->GetName()), ++row), fmt::format("\"{}\" ({})", entry->GetLabel(), symbol));
        jsonRows.push_back(fmt::format(R"({{"label": {}, "symbol": {}}})", json_string(entry->GetLabel()), json_string(entry->GetOption())));
      }
      jsonLegends.push_back(fmt::format(R"({{"legend": {}, "title": {}, "rows": [{}]}})", json_string(PlotPainter::BoxLabel(legend->GetName())), jsonTitle, join_strings(jsonRows, ", ")));
    }
    if (logs) {
      for (const auto& line : lines) {
        logger::debug("{}", line);
      }
    }
    jsonPads.push_back(fmt::format(R"({{"pad": {}, "frame": {}, "data": [{}], "boxes": [{}], "legends": [{}]}})", pad->GetNumber(), jsonFrame, join_strings(jsonData, ", "), join_strings(jsonBoxes, ", "),
                                   join_strings(jsonLegends, ", ")));
  }
  if (json) *json = "[" + join_strings(jsonPads, ", ") + "]";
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
  TVirtualPad* imagePad = (str_starts_with(pad->GetName(), PlotPainter::kImageBoxPrefix) && pad->GetMother() != pad) ? pad : nullptr;
  if (imagePad) pad = imagePad->GetMother();
  const bool isPython = str_ends_with(Config::Get().Program(mProjectName), ".py");
  // always with the pad, so that the line reads the same in every plot
  const string padName = pad->GetName();
  const string padLabel = (str_starts_with(padName, PlotPainter::kPadPrefix)) ? "Pad " + padName.substr(PlotPainter::kPadPrefix.size()) + ", " : "";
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
    const string what = "image " + PlotPainter::BoxLabel(imagePad->GetName()) + excerpt(std::filesystem::path(imagePad->GetTitle()).filename().string(), false);
    return line(what, number(x, coordinates) + ", " + number(y, coordinates));
  }

  if (auto* box = dynamic_cast<TPave*>(selected)) {
    const string name = box->GetName();
    string what;
    if (auto* legend = dynamic_cast<TLegend*>(box); legend && str_starts_with(name, PlotPainter::kLegendBoxPrefix)) {
      what = "legend " + PlotPainter::BoxLabel(name);
      TList* rows = legend->GetListOfPrimitives();
      if (rows && rows->GetSize() > 0) what += excerpt(static_cast<TLegendEntry*>(rows->First())->GetLabel(), rows->GetSize() > 1);
    } else if (auto* text = dynamic_cast<TPaveText*>(box); text && str_starts_with(name, PlotPainter::kTextBoxPrefix)) {
      what = "text " + PlotPainter::BoxLabel(name);
      if (text->GetSize() > 0) what += excerpt(text->GetLine(0)->GetTitle(), text->GetSize() > 1);
    } else if (str_starts_with(name, PlotPainter::kStatsBoxPrefix)) {
      what = "statistics box of data " + PlotPainter::BoxLabel(name);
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
    const auto radii = EllipseRadii(points, cx, cy);
    if (!radii) return nullopt;
    const double_t rx = radii->first / width, ry = radii->second / height;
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
 * The radii of the ellipse around the centre (cx, cy) through the points (least squares), the one along the principal axis nearer to x
 * first; none if the points lie on no ellipse.
 */
//**************************************************************************************************
optional<std::pair<double_t, double_t>> PlotManager::Impl::EllipseRadii(const vector<std::pair<double_t, double_t>>& points, double_t cx, double_t cy)
{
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
  return std::pair{1. / std::sqrt((tNearX) ? alongT : acrossT), 1. / std::sqrt((tNearX) ? acrossT : alongT)};
}

//**************************************************************************************************
/**
 * Lists the plots of the manager.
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
 * Clears the canvas registry of already produced canvases that would all be saved in mode root+.
 */
//**************************************************************************************************
void PlotManager::Impl::ClearCanvasRegistry()
{
  mWriter.ClearCanvasRegistry();
  mBrowser.ForgetCanvases();
}

//**************************************************************************************************
/**
 * Declares a setting of the project and gets its value: the one set via 'srp set <project> <name> <value>', otherwise the default.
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
  // run by plot for another project (a program copied from it): the definitions of a project with a program of its own are not replaced
  if (const char* runFor = std::getenv("SCIROOPLOT_RUN_BY_PLOT"); runFor && mProjectName != runFor && Config::Get().Exists(runFor) && Config::Get().Exists(mProjectName)) {
    const string ownProgram = Config::Get().Property(mProjectName, "program");
    if (const string program = Config::Get().Property(runFor, "program"); ownProgram != program) {
      logger::error("Nothing is saved to project {}, which has its own program ({}). To save the plots of {} to project {}, write PlotManager(\"{}\") in it.", mProjectName, ownProgram, program, runFor, runFor);
      return false;
    }
  }
  namespace fs = std::filesystem;

  std::error_code ec;
  if (fs::create_directories(Config::Get().ProjectPath(mProjectName), ec)) {
    logger::info("Created config folder for project {}: {}.", mProjectName, Config::Get().ProjectPath(mProjectName).string());
  } else if (ec) {
    logger::error("Could not create config folder {} of project {}: {}.", Config::Get().ProjectPath(mProjectName).string(), mProjectName, ec.message());
    return false;
  }

  // everything is saved that can be, a failure leaves out only the message that the plots were saved
  bool saved = mReader.SaveDataSources();
  saved = SavePlots() && saved;
  // the settings declared, for srp (none: a file from an earlier run is removed)
  if (!mSettings.empty()) {
    saved = Config::WriteInfoFile(Config::Get().SettingsFile(mProjectName), mSettings, "the settings") && saved;
  } else if (fs::remove(Config::Get().SettingsFile(mProjectName), ec); ec) {
    logger::warning("Could not remove {}: srp still offers the settings the program no longer declares.", Config::Get().SettingsFile(mProjectName));
  }

  if (!Config::Get().Exists(mProjectName)) {
    // not registered yet (e.g. the program was run before srp add): a project without program would block the registration
    logger::info("Project {} is not registered yet{}: srp add {} <program> [<outdir>] to plot it with plot.", mProjectName,
                 (mWriter.OutputDirectory().empty()) ? "" : ", the output directory is not stored", mProjectName);
  } else if (!mWriter.OutputDirectory().empty() && mWriter.OutputDirectory() != Config::Get().OutputDir(mProjectName)) {
    saved = Config::GetMutable().SetProperty(mProjectName, "outdir", mWriter.OutputDirectory()) && saved;
    saved = Config::GetMutable().Save() && saved;
  }

  // the plot names for the tab completion of plot
  const auto tabCompPath = Config::Get().ProjectPath(mProjectName) / "tabcomp.csv";
  string plotNames;
  for (const auto& plot : mPlots) {
    plotNames += plot.GetName() + "," + plot.GetGroup() + "\n";
  }
  if (!util::write_file(tabCompPath.string(), plotNames)) {
    logger::warning("Could not write {}: the tab completion of plot misses the plots of project {}.", tabCompPath.string(), mProjectName);
  }

  // a program run by hand says what it did and how the plots are made (plot and srp init-* run it with SCIROOPLOT_RUN_BY_PLOT)
  if (saved && !std::getenv("SCIROOPLOT_RUN_BY_PLOT") && Config::Get().Exists(mProjectName)) {
    set<string> groups;
    for (const auto& plot : mPlots)
      groups.insert(plot.GetGroup());
    // with the project of one process (SCIROOPLOT_PROJECT) set, the selection is not what is meant to change
    const bool processProject = std::getenv("SCIROOPLOT_PROJECT") && *std::getenv("SCIROOPLOT_PROJECT");
    const string select = (Config::Get().CurrentProject() == mProjectName) ? "" : (processProject) ? fmt::format("SCIROOPLOT_PROJECT={} ", mProjectName)
                                                                                                   : fmt::format("srp select {}, then ", mProjectName);
    logger::info("Saved {} in {} of project {}: {}plot <group> <name> [<mode>] makes them.", plural(mPlots.size(), "plot"), plural(groups.size(), "group"), mProjectName, select);
  }
  return saved;
}

// compiled with the headers of the library (see HeaderLayout)
std::size_t detail::LibraryLayout()
{
  return HeaderLayout();
}
}  // end namespace SciRooPlot

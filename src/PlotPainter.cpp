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

#include "PlotPainter.h"

#include "SciRooPlot/Logger.h"

#include <TApplication.h>
#include <TArrow.h>
#include <TAttMarker.h>
#include <TAxisModLab.h>
#include <TBox.h>
#include <TCanvas.h>
#include <TEfficiency.h>
#include <TEllipse.h>
#include <TExec.h>
#include <TF1.h>
#include <TF2.h>
#include <TF3.h>
#include <TFrame.h>
#include <TGWindow.h>
#include <TGaxis.h>
#include <TGraph.h>
#include <TGraph2D.h>
#include <TGraph2DAsymmErrors.h>
#include <TGraph2DErrors.h>
#include <TGraphAsymmErrors.h>
#include <TGraphBentErrors.h>
#include <TGraphErrors.h>
#include <TGraphMultiErrors.h>
#include <TGraphPolar.h>
#include <TGraphPolargram.h>
#include <TGraphSmooth.h>
#include <TH1.h>
#include <TH1D.h>
#include <TH2.h>
#include <TH2D.h>
#include <TH2Poly.h>
#include <TH3.h>
#include <TH3D.h>
#include <THLimitsFinder.h>
#include <THashList.h>
#include <THn.h>
#include <THnSparse.h>
#include <TImage.h>
#include <TIterator.h>
#include <TLatex.h>
#include <TLegend.h>
#include <TLegendEntry.h>
#include <TLine.h>
#include <TList.h>
#include <TMultiGraph.h>
#include <TObjArray.h>
#include <TObject.h>
#include <TObjectTable.h>
#include <TPad.h>
#include <TPave.h>
#include <TPaveStats.h>
#include <TPaveText.h>
#include <TPolyLine.h>
#include <TProfile.h>
#include <TProfile2D.h>
#include <TProfile3D.h>
#include <TROOT.h>
#include <TRootCanvas.h>
#include <TSpline.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TText.h>
#include <TTimeStamp.h>
#include <TView.h>
#include <TVirtualPad.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <numeric>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Validation.h"
#include "util/Optional.h"
#include "util/Paths.h"
#include "util/ScopeGuard.h"
#include "util/Strings.h"
#include "util/TypeTraits.h"

using std::array;
using std::nullopt;
using std::optional;
using std::shared_ptr;
using std::string;
using std::tuple;
using std::unique_ptr;
using std::unordered_map;
using std::variant;
using std::vector;

namespace SciRooPlot
{
using util::expand_path;
using util::get_first;
using util::get_first_or;
using util::ignore_root_messages_below;
using util::is_2d;
using util::is_3d;
using util::is_func;
using util::is_func_1d;
using util::is_func_2d;
using util::is_func_3d;
using util::is_graph_1d;
using util::is_graph_2d;
using util::is_hist;
using util::is_hist_1d;
using util::is_hist_2d;
using util::is_hist_3d;
using util::is_one_of_v;
using util::join_strings;
using util::make_scope_guard;
using util::pick;
using util::plural;
using util::str_contains;
using util::str_starts_with;
using util::str_upper;

//**************************************************************************************************
/**
 * Copy the line, fill and marker attributes of an object; for functions also title, number of points and contour levels, scaled by the content factor as TH1::Scale scales them
 * (CopyFuncAttributes).
 */
//**************************************************************************************************
template <typename From, typename To>
void PlotPainter::CopyStyle(const From& from, To& to)
{
  from.TAttLine::Copy(to);
  from.TAttFill::Copy(to);
  from.TAttMarker::Copy(to);
}

template <typename FuncT>
void PlotPainter::CopyFuncAttributes(FuncT* from, FuncT* to, double_t contentFactor)
{
  CopyStyle(*from, *to);
  to->SetTitle(from->GetTitle());
  to->SetNpx(from->GetNpx());
  if constexpr (std::is_base_of_v<TF2, FuncT>) {
    to->SetNpy(from->GetNpy());
    if constexpr (std::is_base_of_v<TF3, FuncT>) to->SetNpz(from->GetNpz());
    if (const int32_t nLevels = from->GetContour(); nLevels > 0) {
      vector<double_t> levels(nLevels);
      from->GetContour(levels.data());
      // levels not given by the user are marked by ROOT with a first stored level of -9999 (computed only when painted)
      struct ContourOf : TF2 {
        static const TArrayD& Get(const TF2& func) { return func.*(&ContourOf::fContour); }
      };
      const bool computedLevels = (ContourOf::Get(*from).GetAt(0) == -9999.);
      if (computedLevels) {
        to->SetContour(nLevels);
      } else {
        for (auto& level : levels)
          level *= contentFactor;
        to->SetContour(nLevels, levels.data());
      }
    }
  }
  to->SetBit(kCanDelete);
}

//**************************************************************************************************
/**
 * Bin range of a histogram axis for a user range: the bins reaching into it, as TAxis::SetRangeUser selects them, but without the
 * under- and overflow bin of a range reaching beyond the axis (ROOT would draw them as bins).
 */
//**************************************************************************************************
bool PlotPainter::SetBinRange(TAxis* axis, const optional<double_t>& min, const optional<double_t>& max)
{
  const auto [first, last] = BinRange(axis, min, max);
  axis->SetRange(first, last);
  return std::max(first, 1) <= std::min(last, axis->GetNbins());  // false: no bin in the range, ROOT then selects all bins
}

std::pair<int32_t, int32_t> PlotPainter::BinRange(const TAxis* axis, const optional<double_t>& min, const optional<double_t>& max)
{
  int32_t first = axis->GetFirst();
  int32_t last = axis->GetLast();
  if (min) {
    first = axis->FindFixBin(*min);
    if (axis->GetBinUpEdge(first) <= *min) ++first;
    first = std::max(first, 1);
  }
  if (max) {
    last = axis->FindFixBin(*max);
    if (axis->GetBinLowEdge(last) >= *max) --last;
    last = std::min(last, axis->GetNbins());
  }
  return {first, last};
}

//**************************************************************************************************
/**
 * Restricts the bin range of a histogram axis to the bins within the frame (a bin reaching into the frame stays, as with TAxis::SetRangeUser):
 * ROOT clips only bars and fill areas of a histogram to the frame, not its markers, error bars and curves.
 */
//**************************************************************************************************
void PlotPainter::LimitToFrame(TAxis* axis, const TAxis* frameAxis)
{
  const double_t frameMin = frameAxis->GetBinLowEdge(frameAxis->GetFirst());
  const double_t frameMax = frameAxis->GetBinUpEdge(frameAxis->GetLast());
  constexpr double_t relTol = 1e-9;
  int32_t first = axis->FindFixBin(frameMin);
  if (axis->GetBinUpEdge(first) <= frameMin || TMath::AreEqualRel(axis->GetBinUpEdge(first), frameMin, relTol)) ++first;
  int32_t last = axis->FindFixBin(frameMax);
  if (axis->GetBinLowEdge(last) >= frameMax || TMath::AreEqualRel(axis->GetBinLowEdge(last), frameMax, relTol)) --last;
  first = std::max(first, axis->GetFirst());
  last = std::min(last, axis->GetLast());
  if (first != axis->GetFirst() || last != axis->GetLast()) axis->SetRange(first, last);
}

//**************************************************************************************************
/**
 * Conversions between 1d histograms and graphs, so both can be drawn with the same drawing option aliases.
 * The converted object replaces the original and keeps its name, title, axis titles and appearance.
 * The histogram is kept by the caller (its statistics box and placeholders), the graph is deleted.
 */
//**************************************************************************************************
TGraph* PlotPainter::ToGraph(const TH1* hist)
{
  // errors other than the normal ones (Poisson: SetBinErrorOption) are asymmetric, as ROOT draws them for the histogram
  const bool asymmetric = hist->GetBinErrorOption() != TH1::kNormal;
  TGraph* graph = (asymmetric) ? static_cast<TGraph*>(new TGraphAsymmErrors()) : new TGraphErrors();
  for (int32_t bin = 1; bin <= hist->GetNbinsX(); ++bin) {
    const double_t errorLow = (asymmetric) ? hist->GetBinErrorLow(bin) : hist->GetBinError(bin);
    const double_t errorUp = (asymmetric) ? hist->GetBinErrorUp(bin) : errorLow;
    if (hist->GetBinContent(bin) == 0. && errorLow == 0. && errorUp == 0.) continue;  // empty bins are not drawn for histograms either
    const int32_t point = graph->GetN();
    graph->SetPoint(point, hist->GetBinCenter(bin), hist->GetBinContent(bin));
    const double_t halfWidth = 0.5 * hist->GetBinWidth(bin);
    if (asymmetric) {
      static_cast<TGraphAsymmErrors*>(graph)->SetPointError(point, halfWidth, halfWidth, errorLow, errorUp);
    } else {
      static_cast<TGraphErrors*>(graph)->SetPointError(point, halfWidth, errorLow);
    }
  }
  graph->SetName(hist->GetName());
  graph->SetTitle(hist->GetTitle());
  CopyStyle(*hist, *graph);
  // the axis frame of the graph is the one the histogram would have had (same x range and bin labels),
  // with the y range ROOT determined for the points, or the one stored with the histogram
  const TAxis* xAxis = hist->GetXaxis();
  TH1F* frame = (xAxis->IsVariableBinSize()) ? new TH1F("", "", xAxis->GetNbins(), xAxis->GetXbins()->GetArray())
                                             : new TH1F("", "", xAxis->GetNbins(), xAxis->GetXmin(), xAxis->GetXmax());
  frame->SetDirectory(nullptr);
  xAxis->Copy(*frame->GetXaxis());
  hist->GetYaxis()->Copy(*frame->GetYaxis());
  frame->SetMinimum((hist->GetMinimumStored() != -1111) ? hist->GetMinimumStored() : graph->GetHistogram()->GetMinimum());
  frame->SetMaximum((hist->GetMaximumStored() != -1111) ? hist->GetMaximumStored() : graph->GetHistogram()->GetMaximum());
  graph->SetHistogram(frame);  // deletes the automatic one
  graph->SetBit(kCanDelete);
  return graph;
}
//**************************************************************************************************
/**
 * Graph of a 1d histogram for the clipped aliases (only the bins in the range of its x axis):
 * the steps (two points per bin, at its edges) for hist_clipped and hist_open_clipped, for hist_clipped also the vertical lines at the outer edges,
 * which go down out of the frame (see ClippedBase) until the frame is final (then to ROOT's base line, see FinishPad); the bin centres for
 * curve_clipped. ROOT cuts the lines of the graph at the frame.
 */
//**************************************************************************************************
TGraph* PlotPainter::ToClippedGraph(const TH1* hist, draw_option_t alias, bool logY)
{
  const TAxis* axis = hist->GetXaxis();
  vector<double_t> x;
  vector<double_t> y;
  for (int32_t bin = axis->GetFirst(); bin <= axis->GetLast(); ++bin) {
    const double_t content = hist->GetBinContent(bin);
    if (alias == curve_clipped) {
      x.push_back(axis->GetBinCenter(bin));
      y.push_back(content);
    } else {
      x.insert(x.end(), {axis->GetBinLowEdge(bin), axis->GetBinUpEdge(bin)});
      y.insert(y.end(), {content, content});
    }
  }
  auto* graph = new TGraph(static_cast<int32_t>(x.size()), x.data(), y.data());
  if (alias == hist_clipped && graph->GetN() > 0) {
    const double_t base = ClippedBase(graph, logY);
    graph->InsertPointBefore(0, x.front(), base);
    graph->SetPoint(graph->GetN(), x.back(), base);
  }
  graph->SetName(hist->GetName());
  graph->SetTitle(hist->GetTitle());
  CopyStyle(*hist, *graph);
  graph->SetBit(kCanDelete);
  return graph;
}

//**************************************************************************************************
/**
 * A y value below any frame that shows the graph: zero on a log axis (ROOT draws a line to a non-positive value down to the edge of the pad),
 * otherwise far below the smallest point.
 */
//**************************************************************************************************
double_t PlotPainter::ClippedBase(const TGraph* graph, bool logY)
{
  if (logY) return 0.;
  double_t minY = 0.;
  double_t maxAbsY = 0.;
  for (int32_t i = 0; i < graph->GetN(); ++i) {
    minY = std::min(minY, graph->GetPointY(i));
    maxAbsY = std::max(maxAbsY, std::abs(graph->GetPointY(i)));
  }
  return minY - 1e6 * (maxAbsY + 1.);
}

//**************************************************************************************************
/**
 * A graph as a histogram, to draw it with a drawing option ROOT has only for histograms (the graph is deleted): none if it has no bins
 * (no points, or points at one x), for points at one x with a warning naming the option and the fallback the graph is drawn with instead
 * if warn is set (a graph without points is not drawn at all, which is said where it is left out).
 */
//**************************************************************************************************
TH1* PlotPainter::ToHist(TGraph* graph, draw_option_t option, draw_option_t fallback, bool warn)
{
  auto warnNoBins = [&](const char* reason) {
    if (warn) logger::warning("Drawing option {} is not available for graph {} ({}), drawing it as {}.", enum_name(option), graph->GetName(), reason, enum_name(fallback));
  };
  SortGraph(graph);
  const int32_t n = graph->GetN();
  if (n == 0) return nullptr;
  // bin edges from the x errors (if the graph has them): the bins of neighbouring points must touch (within precision),
  // gaps between them become empty bins and overlaps are split in the middle; without x errors the edges are half way between the points;
  // a smooth curve goes through every bin, so for it gaps are split in the middle too (an empty bin would pull the curve down to zero)
  const bool splitGaps = (option == area_smooth);
  vector<double_t> edges;
  vector<int32_t> binOfPoint(n);
  bool hasErrorsX = false;
  bool overlaps = false;
  bool midpointBins = false;  // of a graph whose x errors define none
  for (int32_t i = 0; i < n; ++i) {
    hasErrorsX |= (graph->GetErrorXlow(i) > 0. || graph->GetErrorXhigh(i) > 0.);
  }
  if (hasErrorsX) {
    for (int32_t i = 0; i < n && hasErrorsX; ++i) {
      const double_t low = graph->GetPointX(i) - graph->GetErrorXlow(i);
      const double_t high = graph->GetPointX(i) + graph->GetErrorXhigh(i);
      if (!(high > low)) {
        hasErrorsX = false;
      } else if (i == 0) {
        edges.push_back(low);
      } else if (const double_t previousHigh = edges.back(); std::abs(low - previousHigh) <= 1e-6 * (high - low)) {
        // touching the previous bin
      } else if (low > previousHigh && splitGaps) {
        edges.back() = 0.5 * (low + previousHigh);  // gap, for a smooth curve: the neighbouring bins meet in its middle
      } else if (low > previousHigh) {
        edges.push_back(low);  // gap: an empty bin in between
      } else if (const double_t middle = 0.5 * (low + previousHigh);
                 middle - edges[edges.size() - 2] > 1e-6 * (previousHigh - edges[edges.size() - 2]) && high - middle > 1e-6 * (high - low)) {
        edges.back() = middle;  // overlapping the previous bin
        overlaps = true;
      } else {
        hasErrorsX = false;  // the point lies within the previous bin
      }
      edges.push_back(high);
      binOfPoint[i] = static_cast<int32_t>(edges.size()) - 1;
    }
    midpointBins = !hasErrorsX;
    if (hasErrorsX && overlaps && warn) logger::warning("The x errors of graph {} overlap: the bin edges are placed in the middle of the overlaps.", graph->GetName());
  }
  if (!hasErrorsX) {
    edges.resize(n + 1);
    for (int32_t i = 0; i <= n; ++i) {
      if (n == 1) {
        edges[i] = graph->GetPointX(0) + (i ? 0.5 : -0.5);
      } else if (i == 0) {
        edges[i] = graph->GetPointX(0) - 0.5 * (graph->GetPointX(1) - graph->GetPointX(0));
      } else if (i == n) {
        edges[i] = graph->GetPointX(n - 1) + 0.5 * (graph->GetPointX(n - 1) - graph->GetPointX(n - 2));
      } else {
        edges[i] = 0.5 * (graph->GetPointX(i - 1) + graph->GetPointX(i));
      }
      if (i > 0 && !(edges[i] > edges[i - 1])) {
        warnNoBins("it needs points with distinct x values");
        return nullptr;
      }
    }
    std::iota(binOfPoint.begin(), binOfPoint.end(), 1);
    if (midpointBins && warn) logger::warning("The x errors of graph {} do not define bin edges: it is drawn with bins half way between the points.", graph->GetName());
  }
  auto* hist = new TH1D(graph->GetName(), graph->GetTitle(), static_cast<int32_t>(edges.size()) - 1, edges.data());
  hist->SetDirectory(nullptr);
  for (int32_t i = 0; i < n; ++i) {
    hist->SetBinContent(binOfPoint[i], graph->GetPointY(i));
    // a plain TGraph has no errors: GetErrorY* then return -1, which would become an error of 1
    const double errorLow = std::max(0.0, graph->GetErrorYlow(i)), errorHigh = std::max(0.0, graph->GetErrorYhigh(i));
    hist->SetBinError(binOfPoint[i], 0.5 * (errorLow + errorHigh));  // (no histogram alias draws them)
  }
  CopyStyle(*graph, *hist);
  hist->SetBit(kCanDelete);
  delete graph;
  return hist;
}

//**************************************************************************************************
/**
 * The colours the n-th data item of a pad takes when neither the data nor its pad nor pad 0 sets one; after the last they start over.
 * ROOT colours that stay readable on white paper and projectors (contrast against white at least 3:1) and stay apart from each other,
 * the first ones most, also for colour-blind viewers (mostly from M. Petroff's accessible colour sets).
 */
//**************************************************************************************************
const vector<color_t>& PlotPainter::DefaultColors()
{
  static const vector<color_t> colors = {kBlack, kP10Blue, kP10Red, kP10Violet, kP8Orange, kP10Ash, kP10Brown, kTeal + 3};
  return colors;
}

//**************************************************************************************************
/**
 * The state of one pad that GeneratePlot, the steps drawing its data and FinishPad share (bound to local names at the start of each step):
 * what GeneratePlot sets up for the pad, and what drawing its data builds up. Made with the first five members, the others start empty.
 */
//**************************************************************************************************
struct PlotPainter::pad_state_t {
  using fill_defaults_t = std::function<const optional<vector<color_t>>&(const Plot::Pad& pad, const Plot::Pad::Data& data)>;
  struct used_defaults_t {
    uint16_t color, markerStyle, lineStyle, fillStyle;  // one colour entry per data item for marker, line and fill alike
  };
  Plot::Pad& pad;
  Plot::Pad& padDefaults;
  const uint8_t padID;
  const fill_defaults_t& fillDefaults;  // the fill colours a data item takes when it sets none (see GeneratePlot)
  const data_buffer_t& dataBuffer;
  TPad* pad_ptr{};
  vector<shared_ptr<Plot::Pad::Data>> drawData;  // the frame copy, the reference function (hasRefFunc) and the data of the pad
  string padSetup;                               // run before anything of the pad is painted (palette, candle ranges, text format)
  optional<int16_t> textFont;                    // the default text attributes of the pad, else of pad 0
  optional<float_t> textSize;
  optional<color_t> textColor;
  optional<float_t> textAlpha;
  string activeTextFormat{"g"};  // set by the pad's setup; changed by TExec primitives in front of items with another format
  bool hasRefFunc{};
  const Plot::Pad::Data* frameSource{};  // the data whose copy gives the frame
  bool fail{};                           // a data item could not be drawn (reported): the plot is not made
  bool view{};                           // the pad draws in 3d: the viewing angles of pad 0 have a meaning
  TH1* axisHist_ptr{};
  bool hbarFrame{};   // the frame is drawn with HBAR: the X and Y of the pad are the y and x axis of the histogram
  bool polarFrame{};  // the frame of a flat polar drawing: a disc in a square frame without cartesian axes, measured by a radial axis
  // the polar grid of a pad with polar graphs, drawn instead of a cartesian frame, and the axis settings of such a pad (not drawn)
  TGraphPolargram* polargram{};
  unique_ptr<TH1> polarAxisHist;
  string padProjection;  // the map projection the frame is drawn with (AITOFF, MERCATOR, SINUSOIDAL, PARABOLIC, MOLLWEIDE), empty if none
  bool contentFrame{};   // the frame is a 3d histogram: its colour scale shows the contents (the C axis), not the binned z axis
  // filled by ROOT while drawing the data, placed after all data are drawn
  vector<std::pair<unique_ptr<TPaveStats>, std::shared_ptr<const Plot::Pad::StatsBox>>> statsBoxes;
  vector<std::pair<TGraph*, bool>> clippedSteps;  // drawn hist_clipped (false) or hist_open_clipped (true): ROOT's steps cut at the frame once it is final
  string drawOption;
  uint16_t dataIndex{};
  bool mapDrawn{};                       // a 2d or 3d histogram of the pad is drawn (the first one gives the frame its colour levels)
  std::pair<bool, bool> storedRangeZ{};  // minimum, maximum stored with the 2d data defining the frame: kept like a range set by the user
  std::pair<bool, bool> keptRangeZ{};    // minimum, maximum a widened 2d frame keeps from its contents: not stored with the data
  // the range a function giving the frame is sampled over for it (x and y): it is drawn with the same samples
  optional<array<double_t, 4>> frameFuncRange;
  used_defaults_t usedDefaults{};  // entries of the pad's default lists taken so far
  optional<double_t> valuesRoom;   // the part of the frame the values written above the bins of a histogram (points_text) need above them
};

//**************************************************************************************************
/**
 * The state of the data item drawn, with that of its pad. Made with the first two members, the others start false.
 */
//**************************************************************************************************
struct PlotPainter::item_state_t {
  pad_state_t& padState;
  const shared_ptr<Plot::Pad::Data>& data;
  bool isSampledFunc{};   // a function given by C++ code is written as values sampled over its range: it has no values outside of it
  bool repeated{};        // an input prepared a second time (the denominator of a function numerator): reported only once
  bool numeratorMeans{};  // the numerator of the ratio was a profile, divided as its means (see PrepareOperand)
  bool sampledRatio{};    // the ratio of two functions: the numerator sampled at the SetNpx points of the ratio (see PrepareRatioNumerator)
};

//**************************************************************************************************
/**
 * Undoes the scale of the last plot painted in the absolute sizes of gStyle (line width, hatches, ends of error bars, dashes).
 */
//**************************************************************************************************
void PlotPainter::RestoreStyle()
{
  if (!sUnscaledStyle) return;
  SetStyleSizes(*sUnscaledStyle);
  sUnscaledStyle.reset();
}

//**************************************************************************************************
/**
 * Sets the absolute sizes of gStyle (line width, hatches, ends of error bars, grid style, dashes).
 */
//**************************************************************************************************
void PlotPainter::SetStyleSizes(const style_sizes_t& sizes)
{
  gStyle->SetLineWidth(sizes.lineWidth);
  gStyle->SetHatchesLineWidth(sizes.hatchesLineWidth);
  gStyle->SetEndErrorSize(sizes.endErrorSize);
  gStyle->SetGridStyle(sizes.gridStyle);
  for (int32_t style = 1; style <= static_cast<int32_t>(sizes.lineStyles.size()); ++style) {
    gStyle->SetLineStyleString(style, sizes.lineStyles[style - 1].data());
  }
}

//**************************************************************************************************
/**
 * Gives what sets the absolute sizes of gStyle back to those of now: ROOT paints the plots on screen with them whenever their windows
 * are drawn again, so they are kept while a plot is painted for a file in between (key p).
 */
//**************************************************************************************************
std::function<void()> PlotPainter::StyleSetter()
{
  style_sizes_t now{gStyle->GetLineWidth(), gStyle->GetHatchesLineWidth(), gStyle->GetEndErrorSize(), gStyle->GetGridStyle(), {}};
  for (int32_t style = 1; style < 30; ++style) {
    now.lineStyles.emplace_back(gStyle->GetLineStyleString(style));
  }
  return [now, unscaled = sUnscaledStyle]() {
    SetStyleSizes(now);
    sUnscaledStyle = unscaled;
  };
}

//**************************************************************************************************
/**
 * The canvas of a plot: its pads with their data, frames, boxes and shapes, the data taken from the inputs in dataBuffer.
 */
//**************************************************************************************************
unique_ptr<TCanvas> PlotPainter::GeneratePlot(Plot& plot, const data_buffer_t& dataBuffer)
{
  auto sourceHistsGuard = make_scope_guard([this]() {  // needed until the boxes of the plot are made
    mSourceHists.clear();
    mFlowContents.clear();
    // the names of the data drawn, for the report of the painted plot at verbosity debug
    mDataLabels.clear();
    if (!logger::muted() && logger::detail::verbosity() >= logger::detail::level::debug) {
      for (const auto& [obj, data] : mDataDefinitions)
        mDataLabels[obj] = DataName(*data);
    }
    mDataDefinitions.clear();
    mBoxesAtSetPosition.clear();
    mProjectionAxisTitles.clear();
    mGraphFrames.clear();
    mUndrawn.clear();
    mNotPainted.clear();
  });

  // ROOT reads some absolute sizes from gStyle only at paint time (see end of this function): undo the scale of a previous plot before drawing
  RestoreStyle();
  mPlotLabel = Plot::Label(plot);

  double_t canvasWidth = std::round(mScale * plot.GetWidth().value_or(gStyle->GetCanvasDefW()));
  double_t canvasHeight = std::round(mScale * plot.GetHeight().value_or(gStyle->GetCanvasDefH()));
  if (canvasWidth <= 0 || canvasHeight <= 0) {
    // a size of the plot is checked where it is set: the scale of the pictures (srp bitmapscale, screenscale) made it smaller than a pixel
    const string scaleHint = (mScale != 1.) ? fmt::format(": the scale {} (srp bitmapscale, srp screenscale) makes it smaller than a pixel", mScale) : "";
    logger::error("Plot {} has invalid dimensions {}x{}{}.", Plot::Label(plot), canvasWidth, canvasHeight, scaleHint);
    return nullptr;
  }
  // generate canvas with 'invisible' dummy size to avoid annoying popup window
  unique_ptr<TCanvas> canvas_ptr{new TCanvas("SRP_empty_scratch_canvas", plot.GetUniqueName().data(), 1., 1.)};
  // set actual name after ctor to avoid potential deletion of canvas with same name in root session
  canvas_ptr->SetName(plot.GetUniqueName().data());
  // the window of the classic GUI (none in batch mode) is fitted to the canvas size
  auto canvasImp = (gROOT->IsBatch()) ? nullptr : dynamic_cast<TRootCanvas*>(canvas_ptr->GetCanvasImp());
  if (!canvasImp) {
    canvas_ptr->SetCanvasSize(canvasWidth, canvasHeight);
  } else {
    canvasImp->UnmapWindow();
    canvas_ptr->SetCanvasSize(canvasWidth, canvasHeight);
    canvas_ptr->SetWindowPosition(gStyle->GetCanvasDefX(), gStyle->GetCanvasDefY());
    // define window size such that canvas size is correct
    canvasImp->Resize(canvasWidth, canvasHeight);
    canvasImp->FitCanvas();
    canvasImp->Resize(canvasWidth + (canvasWidth - canvas_ptr->GetWw()), canvasHeight + (canvasHeight - canvas_ptr->GetWh()));
    canvasImp->FitCanvas();
  }

  canvas_ptr->SetMargin(0., 0., 0., 0.);

  // apply user settings for plot
  if (plot.GetFillColor()) canvas_ptr->SetFillColor(plot.GetFillColor()->ToIndex());
  if (plot.GetFillStyle()) canvas_ptr->SetFillStyle(*plot.GetFillStyle());
  if (plot.GetFillAlpha()) canvas_ptr->SetFillColor(TColor::GetColorTransparent(canvas_ptr->GetFillColor(), *plot.GetFillAlpha()));

  if (plot.IsFixAspectRatio()) canvas_ptr->SetFixedAspectRatio(*plot.IsFixAspectRatio());

  auto& padDefaults = plot[0];
  // data without a colour of its own takes the next of SciRooPlot's default colours, unless its pad or pad 0 sets a list or a gradient;
  // fills only where SciRooPlot sets the fill style (see fillDefaults): the style stored with a ROOT histogram (1001) would otherwise fill it
  if (!padDefaults.GetDefaultMarkerColors() && !padDefaults.GetDefaultMarkerColorsGradient().rgbEndpoints) padDefaults.SetDefaultMarkerColors(DefaultColors());
  if (!padDefaults.GetDefaultLineColors() && !padDefaults.GetDefaultLineColorsGradient().rgbEndpoints) padDefaults.SetDefaultLineColors(DefaultColors());
  static const optional<vector<color_t>> defaultColors = DefaultColors();
  const pad_state_t::fill_defaults_t fillDefaults = [&padDefaults](const Plot::Pad& pad, const Plot::Pad::Data& data) -> const optional<vector<color_t>>& {
    const bool styleSet = data.GetFillStyle() || pad.GetDefaultFillStyles() || padDefaults.GetDefaultFillStyles();
    return (padDefaults.GetDefaultFillColors() || !styleSet) ? padDefaults.GetDefaultFillColors() : defaultColors;
  };
  mFrameRanges.clear();
  mFrameHists.clear();
  mLabelledAxes.clear();
  mScaleHists.clear();
  mContentScales.clear();
  mLabelTickLengths.clear();
  mPolarMaps.clear();
  mMapPalettes.clear();
  mWebBehindShapes.clear();
  // the panels of a z group whose colour scale a ColorScale() cell shows draw none of their own (a panel in no z group: its own scale is shown)
  mScalesInCells.clear();
  for (const auto& [padID, pad] : plot.GetPads()) {
    if (padID == 0 || !pad.GetColorScaleOf() || *pad.GetColorScaleOf() == 0) continue;
    const uint8_t shown = *pad.GetColorScaleOf();
    bool inGroup = false;
    for (const auto& group : mSharedAxes['Z']) {
      if (std::find(group.begin(), group.end(), shown) == group.end()) continue;
      mScalesInCells.insert(group.begin(), group.end());
      inGroup = true;
    }
    if (!inGroup) mScalesInCells.insert(shown);
  }
  vector<std::pair<TPad*, string>> padSetups;  // the setup of each pad painted (see below)
  bool anyView{};                              // a pad draws in 3d (pad_state_t::view)
  // the web canvas (TWebCanvas) paints data in the browser with one gStyle for the whole canvas: these give its values (see below)
  optional<string> webTextFormat;                           // the format of the first data setting one
  optional<std::pair<double_t, double_t>> webCandleRanges;  // the box and whisker ranges of the first pad not using ROOT's
  if (padDefaults.GetXLow()) ReportIgnored("The position of pad 0", "pad 0 holds the defaults of all pads and is not drawn");
  for (const auto& [padID, dummy] : plot.GetPads()) {
    if (padID == 0) continue;  // pad 0 is used only to define the defaults
    auto& pad = plot[padID];   // a lambda cannot capture a structured binding ('dummy') in C++17
    if (pad.GetColorScaleOf()) {
      // a ColorScale() cell is drawn once all panels are drawn (see DrawColorScaleCell)
      vector<string> dropped;
      if (!pad.GetData().empty() || pad.GetFrame()) dropped.emplace_back("data");
      if (!pad.GetLegendBoxes().empty()) dropped.emplace_back("legends");
      if (!pad.GetTextBoxes().empty()) dropped.emplace_back("texts");
      if (!pad.GetImageBoxes().empty()) dropped.emplace_back("images");
      if (!pad.GetShapes().empty()) dropped.emplace_back("shapes");
      if (!dropped.empty()) logger::warning("Pad {} is the cell of a colour scale: its {} not drawn.", padID, join_strings(dropped, ", ") + (dropped.size() == 1 && dropped[0] == "data" ? " is" : " are"));
      continue;
    }
    pad_state_t padState{pad, padDefaults, padID, fillDefaults, dataBuffer};
    auto& pad_ptr = padState.pad_ptr;
    auto& drawData = padState.drawData;
    auto& padSetup = padState.padSetup;
    auto& fail = padState.fail;
    auto& dataIndex = padState.dataIndex;
    MakePad(padState, canvas_ptr.get(), plot);
    const string paletteCommand = MakePadSetup(padState, webCandleRanges);
    pad_ptr->SetNumber(padID);
    pad_ptr->Draw();
    pad_ptr->cd();
    unique_ptr<TH1> emptyFrame;  // frame made from the axis ranges of a pad without data and frame input
    if (!CollectDrawData(padState, emptyFrame)) continue;

    for (const auto& data : drawData) {
      if (fail) break;
      // data 0 is the copy of the first data that gives the frame: ROOT's messages about it come again with the data itself
      auto quiet = ignore_root_messages_below(dataIndex ? kUnset : kFatal);
      item_state_t state{padState, data};
      if (data->GetDrawOption()) AppendDrawOption(state);

      // ranges stored with an input are what data marked SetDefinesFrame is there for: they are kept for its copy that draws the frame
      const bool keepStoredRanges = (dataIndex == 0) && data->GetDefinesFrame() && data->GetType() != "ratio";
      TObject* input = (dataIndex == 0 && emptyFrame) ? emptyFrame.get() : Input(*data, dataBuffer);
      optional<data_ptr_t> rawData = InputClone(input, DataName(data->GetName(), data->GetDataSource(), data->GetLegendLabel()), data->GetProjInfo(), keepStoredRanges);  // a ratio: its numerator

      if (!rawData) {
        fail = true;
      } else if (data->GetType() == "ratio" && !PrepareRatioNumerator(state, *rawData)) {
        fail = true;  // reported: not again as an unsupported division
      } else {
        std::visit([&](auto*& ptr) { ProcessData(state, ptr); }, *rawData);
      }
    }  // end data code

    if (fail) {
      return nullptr;
    }
    FinishPad(padState);
    anyView = anyView || padState.view;

    if (padState.mapDrawn) mMapPalettes[padID] = paletteCommand;
    for (const auto& data : drawData) {
      if (webTextFormat) break;
      webTextFormat = data->GetTextFormat();
    }
    padSetups.emplace_back(pad_ptr, std::move(padSetup));
  }
  if (!anyView && (padDefaults.GetViewTheta() || padDefaults.GetViewPhi())) ReportIgnored("The view of pad 0", "no pad of the plot draws in 3d");

  // the setup has to be the first primitive of each pad, so that it runs before anything of the pad is painted: added once all pads are
  // painted, since each run of a setup goes through the interpreter, which keeps about 30 kB of memory per run (ROOT bug 15); the pads
  // paint with their final setups at the last update
  for (auto& [setupPad, setup] : padSetups) {
    TExec* padSetupExec = new TExec(fmt::format("setup_pad_{}", setupPad->GetNumber()).data(), setup.data());
    padSetupExec->SetBit(kCanDelete);
    setupPad->GetListOfPrimitives()->AddFirst(padSetupExec);
    setupPad->Modified();
  }

  // what needs all pads drawn: the cells of colour scales, legends with rows for data of other pads, and the titles drawn once for
  // a row or column of touching panels
  for (const auto& [padID, pad] : plot.GetPads()) {
    if (padID > 0 && pad.GetColorScaleOf()) DrawColorScaleCell(canvas_ptr.get(), plot, padID);
  }
  DrawLegendsAndTexts(canvas_ptr.get(), plot);
  for (size_t i = 0; i < plot.GetCommonTitles().size(); ++i) {
    DrawCommonTitle(canvas_ptr.get(), plot.GetCommonTitles()[i].first, plot.GetCommonTitles()[i].second, i + 1);
  }
  for (const auto& padSetup : padSetups) {
    HintBoxAlignment(padSetup.first);
    HintBoxTexts(padSetup.first);
    HintMarkers(padSetup.first);
  }
  HintLooksAcrossPads(canvas_ptr.get());

  CheckFontSizes(canvas_ptr->GetListOfPrimitives());
  if (mScale != 1. || mOnScreen) {
    // axes, hatched fill areas, the ends of error bars and the dashes of line styles are painted with the absolute sizes defined in gStyle
    sUnscaledStyle = style_sizes_t{gStyle->GetLineWidth(), gStyle->GetHatchesLineWidth(), gStyle->GetEndErrorSize(), gStyle->GetGridStyle(), {}};
    gStyle->SetLineWidth(ScaleLineWidth(gStyle->GetLineWidth()));
    gStyle->SetHatchesLineWidth(ScaleLineWidth(static_cast<Width_t>(gStyle->GetHatchesLineWidth())));
    gStyle->SetEndErrorSize(gStyle->GetEndErrorSize() * mScale);
    // line styles are lists of dash and gap lengths (see TStyle::SetLineStyleString)
    for (int32_t style = 1; style < 30; ++style) {
      const string dashes = gStyle->GetLineStyleString(style);
      sUnscaledStyle->lineStyles.push_back(dashes);
      string scaledDashes;
      std::istringstream stream(dashes);
      for (int32_t length{}; stream >> length;) {
        scaledDashes += std::to_string(std::lround(length * mScale)) + " ";
      }
      if (!scaledDashes.empty()) gStyle->SetLineStyleString(style, scaledDashes.data());
    }
    // the X11 backend draws styles 2-4 with fixed dash patterns instead of these strings (the strings at scale 1, but never scaled):
    // on screen they are drawn with free user-defined styles (the highest ones without a string) that carry the strings of 2-4
    mScreenDashStyles = {};
    if (mOnScreen) {
      size_t next{};
      for (int32_t style = 29; style > 4 && next < mScreenDashStyles.size(); --style) {
        if (sUnscaledStyle->lineStyles[style - 1].find_first_not_of(' ') != string::npos) continue;  // unset styles hold blanks
        mScreenDashStyles[next] = static_cast<Style_t>(style);
        gStyle->SetLineStyleString(style, gStyle->GetLineStyleString(static_cast<int32_t>(next) + 2));
        ++next;
      }
      gStyle->SetGridStyle(ScreenLineStyle(gStyle->GetGridStyle()));
    }
    std::set<TObject*> done;
    ApplyScale(canvas_ptr.get(), done);
  }
  canvas_ptr->cd();
  const string webOnce = WebOnceCommand();
  const string webEachPaint = WebEachPaintCommand(canvas_ptr.get());
  const bool webTitles = std::none_of(padSetups.begin(), padSetups.end(), [](const auto& padSetup) { return str_contains(padSetup.second, "SetOptTitle(0)"); });
  TExec* webExec = new TExec(
    "web_canvas",
    fmt::format("if (gPad->GetCanvas()->IsWeb()) {{ gROOT->ProcessLine(Form(\"{{ auto* w = (TWebCanvas*)%p; w->SetPaletteDelivery(3); if (!w->IsFixedSize()) w->SetCanvasSize({}, {}); }}\", (void*)gPad->GetCanvas()->GetCanvasImp())); gStyle->SetOptTitle({});{}{} }}",
                static_cast<uint32_t>(canvasWidth), static_cast<uint32_t>(canvasHeight), webTitles ? 1 : 0, webOnce, webEachPaint)
      .data());
  webExec->SetBit(kCanDelete);
  canvas_ptr->GetListOfPrimitives()->AddFirst(webExec);
  // the colours of the canvas that are not predefined by ROOT are defined by its first primitive, so that a canvas read from a file
  // in another session paints with them (ROOT itself stores the complete colour list, and only with the first canvas written);
  // it runs before the setup of any pad, so that the palettes these set take colour indices above them instead of being overwritten
  std::set<int32_t> customColors;
  CollectCustomColors(canvas_ptr.get(), customColors);
  if (!customColors.empty()) {
    TExec* colorExec = new TExec("define_colors", ColorDefinitionCommand(customColors).data());
    colorExec->SetBit(kCanDelete);
    canvas_ptr->GetListOfPrimitives()->AddFirst(colorExec);
  }
  // last primitive of the canvas: restores the global settings after the pads were painted (the web canvas gets those of the whole canvas)
  const string webGlobals = WebGlobalsCommand(webTitles, webTextFormat, webCandleRanges);
  TExec* resetExec = new TExec(
    "reset_globals",
    fmt::format("if (gPad->GetCanvas()->IsWeb()) {{{} }} else {{ gStyle->SetOptTitle(1); gStyle->SetPalette({}); gStyle->SetPaintTextFormat(\"g\"); TCandle::SetBoxRange(0.5); TCandle::SetWhiskerRange(1.); }}",
                webGlobals, static_cast<int32_t>(kBird))
      .data());
  resetExec->SetBit(kCanDelete);
  resetExec->Draw();
  canvas_ptr->Modified();
  canvas_ptr->Update();
  return canvas_ptr;
}

//**************************************************************************************************
/**
 * Draws the legends and texts of the pads, once all pads are drawn: a legend row for data of another pad takes the label and the row
 * style of that data, unless the row sets its own.
 */
//**************************************************************************************************
void PlotPainter::DrawLegendsAndTexts(TCanvas* canvas, Plot& plot)
{
  auto& padDefaults = plot[0];
  for (auto& [padID, pad] : plot.GetPads()) {
    if (padID == 0 || pad.GetColorScaleOf()) continue;  // the boxes of a colour scale cell are not drawn (see above)
    auto* pad_ptr = dynamic_cast<TPad*>(canvas->GetPrimitive(("Pad_" + std::to_string(padID)).data()));
    uint8_t legendIndex{};
    for (const auto& box : pad.GetLegendBoxes()) {
      ++legendIndex;
      if (!box->HasForeignRows() || !pad_ptr) continue;
      box->MergeLegendEntries(static_cast<uint16_t>(pad.GetData().size()));
      // a row for the data of another pad takes the legend label and the row style of that data, unless the row sets its own
      auto& rows = box->mLegendEntries;
      for (auto row = rows.begin(); row != rows.end();) {
        if (!row->GetRefPadID()) {
          ++row;
          continue;
        }
        const uint8_t refPad = *row->GetRefPadID();
        const uint16_t refData = row->GetRefDataID().value_or(0);
        auto source = plot.GetPads().find(refPad);
        if (refPad == 0 || source == plot.GetPads().end() || refData < 1 || refData > source->second.GetData().size()) {
          logger::warning("Legend {} of pad {}: the row for data {} of pad {} is left out, the plot has no such data.", legendIndex, padID, refData, refPad);
          row = rows.erase(row);
          continue;
        }
        const bool ownRowToo = refPad == padID && std::any_of(rows.begin(), rows.end(), [refData](const auto& other) { return !other.GetRefPadID() && other.GetRefDataID() == refData; });
        if (ownRowToo) {
          logger::warning("Legend {} of pad {}: data {} has two rows, its own (its legend label) and the one of AddDataEntry.", legendIndex, padID, refData);
        }
        const auto& data = *source->second.GetData()[refData - 1];
        Plot::Pad::LegendEntry merged = data.GetLegendEntryIfSet().value_or(Plot::Pad::LegendEntry{});
        merged += *row;
        if (!merged.mLabel) merged.mLabel = data.GetLegendLabel().value_or("");
        *row = merged;
        ++row;
      }
      pad_ptr->cd();
      if (!DrawBox(box, pad, padDefaults, pad_ptr, "LegendBox_" + std::to_string(legendIndex))) {
        logger::hint("Plot {}: legend {} of pad {} is empty: it is not drawn.", mPlotLabel, legendIndex, padID);
      }
    }
    uint8_t textIndex{};
    for (const auto& box : pad.GetTextBoxes()) {
      ++textIndex;
      if (!box->RefersToOtherPads() || !pad_ptr) continue;
      pad_ptr->cd();
      if (!DrawBox(box, pad, padDefaults, pad_ptr, "TextBox_" + std::to_string(textIndex))) {
        logger::hint("Plot {}: text {} of pad {} is empty: it is not drawn.", mPlotLabel, textIndex, padID);
      }
    }
  }
}

//**************************************************************************************************
/**
 * Makes the TPad of a pad at its position, with its margins, fills and frame border, and the default text attributes of the pad.
 */
//**************************************************************************************************
void PlotPainter::MakePad(pad_state_t& padState, TCanvas* canvas, const Plot& plot)
{
  Plot::Pad& pad = padState.pad;
  Plot::Pad& padDefaults = padState.padDefaults;
  const uint8_t padID = padState.padID;
  auto& pad_ptr = padState.pad_ptr;
  array<double_t, 4> padPos = {0., 0., 1., 1.};

  auto xLow = pad.GetXLow();
  auto yLow = pad.GetYLow();
  auto xUp = pad.GetXUp();
  auto yUp = pad.GetYUp();

  const bool valid =
    xLow && yLow && xUp && yUp &&
    *xLow >= 0 && *xLow <= 1 &&
    *xUp >= 0 && *xUp <= 1 &&
    *yLow >= 0 && *yLow <= 1 &&
    *yUp >= 0 && *yUp <= 1 &&
    *xLow < *xUp &&
    *yLow < *yUp;

  if (!valid) {
    // a plot with only one pad and no position for it is drawn over the whole plot by design
    const bool isSinglePad = std::count_if(plot.GetPads().begin(), plot.GetPads().end(), [](const auto& p) { return p.first != 0; }) == 1;
    if (!isSinglePad || xLow || yLow || xUp || yUp) {
      logger::warning("Position of pad {} is not defined properly, drawing it over the whole plot.", padID);
    }
  } else {
    padPos = {*xLow, *yLow, *xUp, *yUp};
  }

  // get the settings for this pad
  padState.textFont = get_first(pad.GetDefaultTextFont(), padDefaults.GetDefaultTextFont());
  padState.textSize = get_first(pad.GetDefaultTextSize(), padDefaults.GetDefaultTextSize());
  padState.textColor = get_first(pad.GetDefaultTextColor(), padDefaults.GetDefaultTextColor());
  padState.textAlpha = get_first(pad.GetDefaultTextAlpha(), padDefaults.GetDefaultTextAlpha());

  canvas->cd();
  string padName = "Pad_" + std::to_string(padID);

  pad_ptr = new TPad(padName.data(), "", padPos[0], padPos[1], padPos[2], padPos[3]);

  // TAttPad drops a margin that leaves no room for the frame with the opposite margin as it is at that moment, without a word: each pair
  // is checked as a whole and set starting from zero, so that a valid pair does not depend on the order of setting (top 0.9, bottom 0.05)
  const float_t marginTop = get_first_or(pad_ptr->GetTopMargin(), pad.GetMarginTop(), padDefaults.GetMarginTop());
  const float_t marginBottom = get_first_or(pad_ptr->GetBottomMargin(), pad.GetMarginBottom(), padDefaults.GetMarginBottom());
  const float_t marginLeft = get_first_or(pad_ptr->GetLeftMargin(), pad.GetMarginLeft(), padDefaults.GetMarginLeft());
  const float_t marginRight = get_first_or(pad_ptr->GetRightMargin(), pad.GetMarginRight(), padDefaults.GetMarginRight());
  if (marginTop + marginBottom < 1.f) {
    pad_ptr->SetBottomMargin(0.);
    pad_ptr->SetTopMargin(marginTop);
    pad_ptr->SetBottomMargin(marginBottom);
  } else {
    ReportIgnored(fmt::format("The top and bottom margins of pad {} ({:g} and {:g})", padID, marginTop, marginBottom), "they leave no room for the frame", true);
  }
  if (marginLeft + marginRight < 1.f) {
    pad_ptr->SetLeftMargin(0.);
    pad_ptr->SetRightMargin(marginRight);
    pad_ptr->SetLeftMargin(marginLeft);
  } else {
    ReportIgnored(fmt::format("The left and right margins of pad {} ({:g} and {:g})", padID, marginLeft, marginRight), "they leave no room for the frame", true);
  }
  if (auto padFillColor = get_first(pad.GetFillColor(), padDefaults.GetFillColor())) pad_ptr->SetFillColor(padFillColor->ToIndex());
  if (auto padFillStyle = get_first(pad.GetFillStyle(), padDefaults.GetFillStyle())) pad_ptr->SetFillStyle(*padFillStyle);
  if (auto padFillAlpha = get_first(pad.GetFillAlpha(), padDefaults.GetFillAlpha())) pad_ptr->SetFillColor(TColor::GetColorTransparent(pad_ptr->GetFillColor(), *padFillAlpha));
  if (auto frameFillColor = get_first(pad.GetFrameFillColor(), padDefaults.GetFrameFillColor())) pad_ptr->SetFrameFillColor(frameFillColor->ToIndex());
  if (auto frameFillStyle = get_first(pad.GetFrameFillStyle(), padDefaults.GetFrameFillStyle())) pad_ptr->SetFrameFillStyle(*frameFillStyle);
  if (auto frameFillAlpha = get_first(pad.GetFrameFillAlpha(), padDefaults.GetFrameFillAlpha())) pad_ptr->SetFrameFillColor(TColor::GetColorTransparent(pad_ptr->GetFrameFillColor(), *frameFillAlpha));
  if (auto frameBorderColor = get_first(pad.GetFrameBorderColor(), padDefaults.GetFrameBorderColor())) pad_ptr->SetFrameLineColor(frameBorderColor->ToIndex());
  if (auto frameBorderAlpha = get_first(pad.GetFrameBorderAlpha(), padDefaults.GetFrameBorderAlpha())) pad_ptr->SetFrameLineColor(TColor::GetColorTransparent(pad_ptr->GetFrameLineColor(), *frameBorderAlpha));
  if (auto frameBorderStyle = get_first(pad.GetFrameBorderStyle(), padDefaults.GetFrameBorderStyle())) pad_ptr->SetFrameLineStyle(*frameBorderStyle);
  if (auto frameBorderWidth = get_first(pad.GetFrameBorderWidth(), padDefaults.GetFrameBorderWidth())) pad_ptr->SetFrameLineWidth(*frameBorderWidth);
}

//**************************************************************************************************
/**
 * The setup of a pad, run before anything of it is painted: text format, candle ranges and palette (returned), and the default
 * colours of its gradients.
 */
//**************************************************************************************************
string PlotPainter::MakePadSetup(pad_state_t& padState, optional<std::pair<double_t, double_t>>& webCandleRanges)
{
  Plot::Pad& pad = padState.pad;
  Plot::Pad& padDefaults = padState.padDefaults;
  const auto& fillDefaults = padState.fillDefaults;
  auto& padSetup = padState.padSetup;
  // palette, candle ranges and text format are global state that ROOT reads while painting: they are set by TExec primitives,
  // which run whenever the pad is painted (also when the canvas is read back from a file); the last primitive of the canvas restores
  // the defaults afterwards (in the web canvas it sets the values for the whole canvas instead)
  const double_t candleBoxRange = get_first_or(0.5, pad.GetDefaultCandleBoxRange(), padDefaults.GetDefaultCandleBoxRange());
  const double_t candleWhiskerRange = get_first_or(1., pad.GetDefaultCandleWhiskerRange(), padDefaults.GetDefaultCandleWhiskerRange());
  if (!webCandleRanges && (candleBoxRange != 0.5 || candleWhiskerRange != 1.)) webCandleRanges = {candleBoxRange, candleWhiskerRange};
  padSetup = fmt::format("gStyle->SetPaintTextFormat(\"g\"); TCandle::SetBoxRange({}); TCandle::SetWhiskerRange({});", candleBoxRange, candleWhiskerRange);

  // a colour gradient gets one colour per data item that will actually take a colour from the defaults: the marker, line and fill
  // lists share one index (a data item taking any of the three moves it on), so all three are as long as the number of such items
  // (sized each by its own count, a shorter list would wrap around and give the marker and line of one item different shades);
  // the rule is that of ApplyDataStyle: marker and line colours always have a default list, fill colours only a list or gradient of
  // the pad or pad 0, or the default colours where SciRooPlot sets the fill style (fillDefaults)
  const bool hasFillList = pad.GetDefaultFillColors() || pad.GetDefaultFillColorsGradient().rgbEndpoints || padDefaults.GetDefaultFillColorsGradient().rgbEndpoints;
  const int32_t nTakingColors = static_cast<int32_t>(std::count_if(pad.GetData().begin(), pad.GetData().end(), [&](const auto& data) {
    const bool takesFill = !data->GetFillColor() && (hasFillList || fillDefaults(pad, *data));
    return !data->GetKeepInputStyle() && (!data->GetMarkerColor() || !data->GetLineColor() || takesFill);
  }));
  // a gradient is generated only if a data item takes colours from it, or if its number of colours is given explicitly
  // a gradient of pad 0 is turned into colours of this pad: written into pad 0, it would be replaced by the colours sized for the first pad
  // (it applies where the pad has neither a gradient nor a list of its own)
  auto gradientColors = [nTakingColors](const auto& own, const auto& inherited, bool ownList) -> optional<vector<color_t>> {
    const auto& gradient = (own.rgbEndpoints || ownList) ? own : inherited;
    if (!gradient.rgbEndpoints || (nTakingColors == 0 && !gradient.nColors)) return nullopt;
    const vector<int16_t> indices = GenerateGradientColors(get_first_or(nTakingColors, gradient.nColors), *gradient.rgbEndpoints, get_first_or(1.f, gradient.alpha));
    return vector<color_t>(indices.begin(), indices.end());
  };
  if (auto colors = gradientColors(pad.GetDefaultMarkerColorsGradient(), padDefaults.GetDefaultMarkerColorsGradient(), pad.GetDefaultMarkerColors().has_value())) {
    pad.SetDefaultMarkerColors(*colors);
  }
  if (auto colors = gradientColors(pad.GetDefaultLineColorsGradient(), padDefaults.GetDefaultLineColorsGradient(), pad.GetDefaultLineColors().has_value())) {
    pad.SetDefaultLineColors(*colors);
  }
  if (auto colors = gradientColors(pad.GetDefaultFillColorsGradient(), padDefaults.GetDefaultFillColorsGradient(), pad.GetDefaultFillColors().has_value())) {
    pad.SetDefaultFillColors(*colors);
  }
  string paletteCommand;
  if (pad.GetPaletteGradient().rgbEndpoints) {
    const auto& gradient = pad.GetPaletteGradient();
    paletteCommand = GradientPaletteCommand(get_first_or(255, gradient.nColors), *gradient.rgbEndpoints, get_first_or(1.f, gradient.alpha));
  } else if (padDefaults.GetPaletteGradient().rgbEndpoints && !pad.GetPalette()) {
    const auto& gradient = padDefaults.GetPaletteGradient();
    paletteCommand = GradientPaletteCommand(get_first_or(255, gradient.nColors), *gradient.rgbEndpoints, get_first_or(1.f, gradient.alpha));
  } else {
    // a ROOT palette with the alpha set together with it (the pad's own palette or else that of pad 0)
    const auto& alpha = (pad.GetPalette()) ? pad.GetPaletteGradient().alpha : padDefaults.GetPaletteGradient().alpha;
    paletteCommand = fmt::format(" gStyle->SetPalette({}, nullptr, {});", get_first_or(static_cast<int32_t>(kBird), pad.GetPalette(), padDefaults.GetPalette()), get_first_or(1.f, alpha));
  }
  padSetup += paletteCommand;
  return paletteCommand;
}

//**************************************************************************************************
/**
 * The data drawn into a pad: a copy of the data giving the frame (or the frame input, or an empty frame made from the ranges of the
 * pad), the reference function and the data (false if there is nothing to draw).
 */
//**************************************************************************************************
bool PlotPainter::CollectDrawData(pad_state_t& padState, unique_ptr<TH1>& emptyFrame)
{
  Plot::Pad& pad = padState.pad;
  Plot::Pad& padDefaults = padState.padDefaults;
  const uint8_t padID = padState.padID;
  const auto& dataBuffer = padState.dataBuffer;
  auto& drawData = padState.drawData;
  auto& hasRefFunc = padState.hasRefFunc;
  auto& frameSource = padState.frameSource;
  drawData.assign(pad.GetData().begin(), pad.GetData().end());  // the data themselves, not copies
  const bool hasData = !drawData.empty();

  if (pad.GetFrame()) {
    // the frame input of the pad is drawn only as frame (in front of the data, with the ranges stored with it, like data that defines the frame)
    const bool dataDefinesFrame = std::any_of(drawData.begin(), drawData.end(), [](const auto& curData) { return curData->GetDefinesFrame(); });
    if (dataDefinesFrame) {
      logger::warning("Pad {} has a frame ({}), data marked SetDefinesFrame() does not define it.", padID, DataName(*pad.GetFrame()));
    }
    drawData.insert(drawData.begin(), std::make_shared<Plot::Pad::Data>(*pad.GetFrame()));
    drawData[0]->SetDefinesFrame();
  } else if (hasData) {
    const size_t frameDataID = FrameDataIndex(drawData, dataBuffer);
    // make a copy of data that will serve as axis frame and put it in front of data vector
    if (drawData[frameDataID]->GetType() == "ratio") {
      drawData.insert(drawData.begin(), std::make_shared<Plot::Pad::Ratio>(*std::dynamic_pointer_cast<Plot::Pad::Ratio>(drawData[frameDataID])));
    } else {
      drawData.insert(drawData.begin(), std::make_shared<Plot::Pad::Data>(*drawData[frameDataID]));
    }
    frameSource = drawData[frameDataID + 1].get();
  } else {
    // without data and frame input the frame is an empty histogram with one bin spanning the x range (and y range for 2d, if z has a range);
    // the ranges of the pad are applied to it as to any frame (an Empty() cell of a layout, room for a legend or a text, takes no ranges from pad 0)
    auto range = [&](char axisLabel) {
      optional<double_t> min;
      optional<double_t> max;
      for (Plot::Pad& curPad : {std::ref(padDefaults), std::ref(pad)}) {
        if (&curPad == &padDefaults && pad.GetIsEmptyCell()) continue;
        if (curPad.GetAxes().find(axisLabel) == curPad.GetAxes().end()) continue;
        if (curPad[axisLabel].GetMinRange()) min = curPad[axisLabel].GetMinRange();
        if (curPad[axisLabel].GetMaxRange()) max = curPad[axisLabel].GetMaxRange();
      }
      return (min && max && *min < *max) ? optional<std::pair<double_t, double_t>>{{*min, *max}} : nullopt;
    };
    auto rangeX = range('X');
    auto rangeY = range('Y');
    if (rangeX && rangeY) {
      if (range('Z')) {
        emptyFrame = std::make_unique<TH2D>("frame", "", 1, rangeX->first, rangeX->second, 1, rangeY->first, rangeY->second);
      } else {
        emptyFrame = std::make_unique<TH1D>("frame", "", 1, rangeX->first, rangeX->second);
      }
      emptyFrame->SetDirectory(nullptr);
      drawData.push_back(std::make_shared<Plot::Pad::Data>("frame", "EMPTY_FRAME", nullopt));
    } else if (pad.GetLegendBoxes().empty() && pad.GetTextBoxes().empty() && pad.GetImageBoxes().empty() && !pad.GetIsEmptyCell()) {
      const string missing = (!rangeX && !rangeY) ? "X or Y" : ((rangeX) ? "Y" : "X");
      // what the pad has that is drawn only on a frame: its reference function as drawn below (an empty one is none), its shapes
      const auto refFunc = (pad.GetRefFunc()) ? pad.GetRefFunc() : padDefaults.GetRefFunc();
      vector<string> onFrame;
      if (refFunc && !refFunc->GetName().empty()) onFrame.emplace_back("its reference function");
      if (!pad.GetShapes().empty()) onFrame.emplace_back("its shapes");
      const string notDrawn = (onFrame.empty()) ? "" : fmt::format(" ({} {} drawn only on a frame)", join_strings(onFrame, " and "), (onFrame.size() == 1 && refFunc && !refFunc->GetName().empty()) ? "is" : "are");
      logger::warning("Nothing to be drawn in pad {}: it has no data, no frame and no {} range for an empty frame{}.", padID, missing, notDrawn);
      return false;
    }
  }
  if (!drawData.empty()) drawData[0]->SetLegendLabel("");  // axis frame should not appear in legend

  if (!drawData.empty()) {
    // put reference function in data vector right after the axis histogram (also in a pad with only a frame: SetFrame or the empty frame of its ranges)
    auto refFunc = (pad.GetRefFunc()) ? pad.GetRefFunc() : padDefaults.GetRefFunc();
    if (refFunc && !refFunc->GetName().empty()) {  // an empty one: no reference function
      drawData.insert(drawData.begin() + 1, refFunc);
      hasRefFunc = true;
    }
  }
  return true;
}

//**************************************************************************************************
/**
 * Appends the drawing option of the data to the option of the pad, without SAME, AXIS and AXIG, and for the frame without PLC, PMC
 * and PFC.
 */
//**************************************************************************************************
void PlotPainter::AppendDrawOption(item_state_t& state)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& drawOption = padState.drawOption;
  auto& dataIndex = padState.dataIndex;
  // SAME (also SAMES, SAME0, SAMES0) is SciRooPlot's: the first data of a pad is also drawn as its frame, into the empty pad, where
  // SAME made ROOT paint a title box (histograms), a garbled picture (SAME0) or an extra copy (graphs); the stats boxes get SAMES anyway.
  // Removed silently, since all data of a pad is drawn into the same frame as asked; only the own colour range of SAME0 is lost
  string option = *data->GetDrawOption();
  string upper = str_upper(option);
  bool ownRange{};
  for (size_t pos = upper.find("SAME"); pos != string::npos; pos = upper.find("SAME", pos)) {
    size_t end = pos + 4;
    if (end < upper.size() && upper[end] == 'S') ++end;
    if (end < upper.size() && upper[end] == '0') {
      ++end;
      ownRange = true;
    }
    upper.erase(pos, end - pos);
    option.erase(pos, end - pos);
  }
  if (ownRange) Warn(state, "Drawing option '{}' of {}: SAME0 is removed, all data of a pad share the colour range of its frame.", *data->GetDrawOption(), DataName(*data));
  // AXIS and AXIG (axes or grid only) would draw no data and leave the frame drawn from it without labels: the axes are SciRooPlot's
  // (warned once per data: the frame copy of the first data, index 0, is drawn from the same item again)
  bool axesOnly{};
  for (const char* token : {"AXIS", "AXIG"}) {
    for (size_t pos = upper.find(token); pos != string::npos; pos = upper.find(token, pos)) {
      upper.erase(pos, 4);
      option.erase(pos, 4);
      axesOnly = true;
    }
  }
  if (axesOnly) Warn(state, "Drawing option '{}' of {}: AXIS and AXIG are removed, the axes are drawn by SciRooPlot (a frame without data: Pad::SetFrame).", *data->GetDrawOption(), DataName(*data));
  // PLC, PMC, PFC: ROOT counts every object drawn with them (TPad::IncrementPaletteColor) and gives each a colour spread over the palette
  // when it is painted; the frame, a copy of the first data drawn twice, would take colours of its own and shift those of the data
  if (dataIndex == 0) {
    for (const char* palette : {"PLC", "PMC", "PFC"}) {
      for (size_t pos = upper.find(palette); pos != string::npos; pos = upper.find(palette, pos)) {
        upper.erase(pos, 3);
        option.erase(pos, 3);
      }
    }
  }
  drawOption += option;
}

//**************************************************************************************************
/**
 * What the web canvas adapts once, since the browser (JSROOT) draws some things unlike ROOT.
 */
//**************************************************************************************************
string PlotPainter::WebOnceCommand() const
{
  // the web canvas (TWebCanvas) paints data in the browser: with its default it sends one palette for the whole canvas, the one left after
  // the last primitive of the canvas; a palette per pad, taken after the primitives of the pad, needs palette delivery 3 set before the pads;
  // it also fits the canvas into the browser window, stretching the plot: a fixed canvas size keeps the plot as painted (set once, so a
  // size the user chooses in the browser stays);
  // the browser (JSROOT) draws some things unlike ROOT, which the canvas is adapted to once (the TExec renames itself):
  // - a transparent canvas shows the grey of the page behind it: white as in the pictures ROOT writes
  // - it draws one colour scale for each copy of the frame drawn with Z
  // - ROOT scales the primary divisions of an x axis by the width of the pad when the number exceeds 1000 (as with max digits),
  //   JSROOT takes them as they are (this also keeps the labels hidden by number the ones drawn); it divides a colour scale as its
  //   own axis says (ROOT as the z axis of the histogram)
  // - it leaves out the x errors of a histogram only for X0 written right after the E option (ROOT: anywhere)
  // - it colours 2d data drawn SAME with the levels of the first histogram of the pad (the frame), also data with levels of its own
  //   (ROOT: each its own), unless drawn SAME0
  // - it evaluates a formula function itself, but not all that ROOT can (TMath::DegToRad): the values of a function sampled by ROOT
  //   are used instead (the web canvas only samples functions it has compiled, which one read from a file is not before its first use)
  // - it draws a lego of fill colour 0 or 1 (none set) white with red sides, ROOT white or light grey (17 for 1) with darker sides
  // - it draws data in the layer of the frame and boxes, lines, arrows and polygons above it: the shapes behind the data are put into
  //   that layer (option FRAME; a polygon as a graph)
  string webOnce =
    " if (auto* self = gPad->GetListOfPrimitives()->FindObject(\"web_canvas\")) { static_cast<TNamed*>(self)->SetName(\"web_canvas_adapted\");"
    " if (gPad->GetFillStyle() == 0 || gPad->GetFillStyle() == 4000) { gPad->SetFillStyle(1001); gPad->SetFillColor(0); }"
    " auto save = [](TObject* obj) { if (auto* func = dynamic_cast<TF1*>(obj); func && func->GetNdim() == 1 && !func->HasSave()) func->Save(func->GetXmin(), func->GetXmax(), 0, 0, 0, 0); };"
    " for (auto* padLink = gPad->GetListOfPrimitives()->FirstLink(); padLink; padLink = padLink->Next()) { auto* pad = dynamic_cast<TPad*>(padLink->GetObject());"
    " if (!pad) continue; for (auto* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) { auto* hist = dynamic_cast<TH1*>(link->GetObject());"
    " save(link->GetObject()); auto* graph = dynamic_cast<TGraph*>(link->GetObject()); if (TList* funcs = hist ? hist->GetListOfFunctions() : graph ? graph->GetListOfFunctions() : nullptr) for (auto* func : *funcs) save(func);"
    " if (!hist) continue; TString option = link->GetOption(); option.ToUpper();"
    " if (hist->GetDimension() == 2 && hist->GetFillColor() <= 1 && (option.Contains(\"LEGO1\") || option.Contains(\"LEGO3\"))) hist->SetFillColor(hist->GetFillColor() ? 17 : 10);"
    R"code( TPRegexp x0("(^|\\s)X0(\\s|$)"); if (hist->GetDimension() == 1 && x0.Match(option)) { x0.Substitute(option, " ", "g");)code"
    R"code( TPRegexp("(^|\\s)(E[0-6]?)(\\s|$)").Substitute(option, "$1$2X0$3"); link->SetOption(option); })code"
    R"code( TPRegexp same("(^|\\s)SAME(\\s|$)"); if (hist->GetDimension() == 2 && hist->TestBit(TH1::kUserContour) && same.Match(option)) { same.Substitute(option, "$1SAME0$2"); link->SetOption(option); })code"
    " if (!(TString(hist->GetName()).BeginsWith(\"axis_hist_pad_\") || TString(hist->GetName()).BeginsWith(\"color_scale_pad_\") || TString(hist->GetName()).BeginsWith(\"content_scale_pad_\"))) continue;"
    " if (const Int_t n = hist->GetXaxis()->GetNdivisions(); n > 1000) hist->GetXaxis()->SetNdivisions(n % 1000000 - n % 100 + Int_t(std::max(1, n % 100) * pad->GetAbsWNDC()), kTRUE);"
    " if (hist->GetDimension() != 2) continue; if (option.Contains(\"AXIG\") || option.Contains(\"AXIS\")) { option.ReplaceAll(\"Z\", \"\"); link->SetOption(option); }"
    " if (auto* palette = dynamic_cast<TPaletteAxis*>(hist->GetListOfFunctions()->FindObject(\"palette\"))) palette->GetAxis()->SetNdivisions(hist->GetZaxis()->GetNdivisions() % 1000000); } }";
  if (!mWebBehindShapes.empty()) {
    // the primitives of the pad are added anew with their options (a link made without option takes the one of its object)
    webOnce +=
      " auto behind = [](TPad* pad, std::set<UInt_t> drawnIDs) { TList* primitives = pad->GetListOfPrimitives(); std::vector<std::pair<TObject*, TString>> items; std::vector<TObject*> replaced;"
      " for (auto* link = primitives->FirstLink(); link; link = link->Next()) { TObject* obj = link->GetObject(); TString option = link->GetOption();"
      " if (drawnIDs.count(obj->GetUniqueID())) { if (auto* line = dynamic_cast<TPolyLine*>(obj)) { auto* graph = new TGraph(line->Size(), line->GetX(), line->GetY());"
      " line->TAttLine::Copy(*graph); line->TAttFill::Copy(*graph); graph->SetUniqueID(line->GetUniqueID()); graph->SetBit(kCanDelete);"
      " option = option.Contains(\"f\", TString::kIgnoreCase) ? \"F\" : \"L\"; replaced.push_back(obj); obj = graph; }"
      " else option = Form(\"%s FRAME\", obj->InheritsFrom(TArrow::Class()) ? static_cast<TArrow*>(obj)->GetOption() : option.Data()); }"
      " items.emplace_back(obj, option); }"
      " primitives->Clear(\"nodelete\"); for (const auto& [obj, option] : items) primitives->Add(obj, option); for (TObject* obj : replaced) delete obj; };";
    for (const auto& [padID, drawnIDs] : mWebBehindShapes) {
      string list;
      for (const uint32_t drawnID : drawnIDs)
        list += fmt::format("{}{}u", list.empty() ? "" : ", ", drawnID);
      webOnce += fmt::format(" if (auto* pad = dynamic_cast<TPad*>(gPad->GetPrimitive(\"Pad_{}\"))) behind(pad, {{{}}});", padID, list);
    }
  }
  webOnce += " }";
  return webOnce;
}

//**************************************************************************************************
/**
 * What the web canvas adapts at every paint (the browser reports back the options it drew with, and the z range it found).
 */
//**************************************************************************************************
string PlotPainter::WebEachPaintCommand(TCanvas* canvas)
{
  // and at every paint (the browser reports back the options it drew with, and the z range it found):
  // - it colours the data of a pad by the z range of its frame only if the option of the frame gives it (HMIN, HMAX: JSROOT only),
  //   since the frame of 2d data is an empty histogram, and draws no colour scale for one without it
  // - it writes the labels of all axes with one number of digits before switching to x10^n (ROOT: per axis), the first frame's,
  //   and counts the minus sign as a digit (one more where a negative label has as many digits as allowed)
  // - a polar graph paints its title unless the setup of its pad switches titles off, but the web canvas decides about the titles of
  //   a pad before running its setup, and has one setting for all pads
  // - it prefers to evaluate a function itself over the values sampled by ROOT, and takes the title as the formula of a function
  //   without one (compiled, or changed by a modifier): those draw their sampled values (force_saved, which the browser does not report)
  string webEachPaint;
  optional<int32_t> webMaxDigits;
  bool webNegativeLabels{};
  bool webSampledFunctions{};
  for (auto* padLink = canvas->GetListOfPrimitives()->FirstLink(); padLink; padLink = padLink->Next()) {
    auto* pad = dynamic_cast<TPad*>(padLink->GetObject());
    if (!pad) continue;
    for (auto* link = pad->GetListOfPrimitives()->FirstLink(); link && !webSampledFunctions; link = link->Next()) {
      auto* func = dynamic_cast<TF1*>(link->GetObject());
      webSampledFunctions = func && !func->GetFormula();
    }
    std::set<TObject*> frames;
    for (auto* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
      auto* frame = dynamic_cast<TH1*>(link->GetObject());
      const TString name = frame ? frame->GetName() : "";
      if ((!name.BeginsWith("axis_hist_pad_") && !name.BeginsWith("color_scale_pad_")) || !frames.insert(frame).second) continue;  // the first drawing of each
      for (const TAxis* axis : {frame->GetYaxis(), frame->GetXaxis()}) {
        if (!webMaxDigits && axis->GetNdivisions() / 1000000 > 0) webMaxDigits = axis->GetNdivisions() / 1000000;
      }
      for (const auto& [axis, low] : {std::pair{frame->GetXaxis(), pad->GetLogx() ? 0. : pad->GetUxmin()}, std::pair{frame->GetYaxis(), pad->GetLogy() ? 0. : pad->GetUymin()}}) {
        const int32_t maxDigits = axis->GetNdivisions() / 1000000;
        webNegativeLabels |= (maxDigits > 0 && -low >= std::pow(10., maxDigits - 1));
      }
      auto* hist = dynamic_cast<TH2*>(frame);
      if (hist && hist->GetMinimumStored() != -1111 && hist->GetMaximumStored() != -1111) {
        webEachPaint += fmt::format(
          " if (auto* pad = dynamic_cast<TPad*>(gPad->GetPrimitive(\"{}\"))) for (auto* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next())"
          " if (link->GetObject()->GetName() == TString(\"{}\")) {{ if (!TString(link->GetOption()).Contains(\"HMIN:\")) link->SetOption(Form(\"%s;HMIN:{:.17g};HMAX:{:.17g}\", link->GetOption())); break; }}",
          pad->GetName(), name.Data(), hist->GetMinimumStored(), hist->GetMaximumStored());
      }
    }
  }
  if (webMaxDigits) webEachPaint += fmt::format(" gStyle->SetAxisMaxDigits({});", *webMaxDigits + (webNegativeLabels ? 1 : 0));
  if (webSampledFunctions) {
    webEachPaint +=
      " for (auto* padLink = gPad->GetListOfPrimitives()->FirstLink(); padLink; padLink = padLink->Next()) if (auto* pad = dynamic_cast<TPad*>(padLink->GetObject()))"
      " for (auto* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) if (auto* func = dynamic_cast<TF1*>(link->GetObject());"
      " func && !func->GetFormula() && !TString(link->GetOption()).Contains(\";force_saved\")) link->SetOption(TString(link->GetOption()) + \";force_saved\");";
  }
  return webEachPaint;
}

//**************************************************************************************************
/**
 * The global settings the web canvas gets for the whole canvas from its last primitive (gStyle and the palette as they are after it).
 */
//**************************************************************************************************
string PlotPainter::WebGlobalsCommand(bool webTitles, const optional<string>& webTextFormat, const optional<std::pair<double_t, double_t>>& webCandleRanges) const
{
  // last primitive of the canvas: restores the global settings after the pads were painted; the web canvas instead gets the values for
  // the whole canvas, since it sends gStyle (text format, candle ranges) and the palette of the canvas as they are after this primitive:
  // the palette of the first pad drawing a map (its setup, run in that pad), the first text format and candle ranges set
  string webGlobals;
  if (!mMapPalettes.empty()) {
    webGlobals += fmt::format(
      " if (auto* p = dynamic_cast<TPad*>(gPad->GetPrimitive(\"Pad_{0}\"))) if (auto* e = dynamic_cast<TExec*>(p->GetListOfPrimitives()->FindObject(\"setup_pad_{0}\"))) {{"
      " auto* c = gPad; gPad = p; e->Exec(); gPad = c; }}",
      mMapPalettes.begin()->first);
  } else {
    webGlobals += fmt::format(" gStyle->SetPalette({});", static_cast<int32_t>(kBird));
  }
  webGlobals += fmt::format(" gStyle->SetOptTitle({});", webTitles ? 1 : 0);
  const auto [webBoxRange, webWhiskerRange] = webCandleRanges.value_or(std::pair{0.5, 1.});
  webGlobals += fmt::format(" gStyle->SetPaintTextFormat({}); TCandle::SetBoxRange({}); TCandle::SetWhiskerRange({});", CppQuoted(webTextFormat.value_or("g")), webBoxRange, webWhiskerRange);
  return webGlobals;
}

//**************************************************************************************************
/**
 * Finishes the pad once its data are drawn: room beside the axes, colour scales and z titles, shapes, boxes and statistics boxes, view angles, labels clipped at the edge.
 */
//**************************************************************************************************
void PlotPainter::FinishPad(pad_state_t& padState)
{
  auto& padDefaults = padState.padDefaults;
  auto& pad = padState.pad;
  auto& padID = padState.padID;
  auto& pad_ptr = padState.pad_ptr;
  auto& drawData = padState.drawData;
  auto& padSetup = padState.padSetup;
  auto& hasRefFunc = padState.hasRefFunc;
  auto& axisHist_ptr = padState.axisHist_ptr;
  auto& polarFrame = padState.polarFrame;
  auto& polargram = padState.polargram;
  auto& contentFrame = padState.contentFrame;
  auto& hbarFrame = padState.hbarFrame;

  const bool flatFrame = axisHist_ptr && !pad_ptr->GetView() && !polarFrame && !polargram;
  if (flatFrame) AddAxisRoom(pad, padDefaults, padID, pad_ptr, axisHist_ptr, (hasRefFunc) ? drawData[1].get() : nullptr, padSetup, padState.valuesRoom);
  if (axisHist_ptr && !flatFrame) {
    for (char axisLabel : {'X', 'Y', 'Z'}) {
      for (const auto* axis : AxisSettings(pad, padDefaults, axisLabel)) {
        if (!axis->GetRoomBelowMin() && !axis->GetRoomAboveMax()) continue;
        ReportIgnored(fmt::format("The room on the {} axis of pad {}", axisLabel, padID), "a 3d view or polar frame keeps the range of its data");
        break;
      }
    }
  }
  if (mScalesInCells.count(padID)) {
    // the colour scale of the pad is shown by a ColorScale() cell: the drawing options lose their Z (ROOT then removes the scale it made)
    static const std::regex withScale("(COL|BOX[0-9]?|CONT[0-9]?|LEGO[0-9]?|SURF[0-9]?|TRI[0-9]?)Z", std::regex::icase);
    for (TObjLink* link = pad_ptr->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
      link->SetOption(std::regex_replace(string(link->GetOption()), withScale, "$1").data());
    }
  }
  // the placement of the boxes below relies on the painted data (painting creates e.g. the palette of a colour plot):
  // the pad is painted once for all data, since every paint repaints everything drawn in it so far
  pad_ptr->PaintModified();
  FinishClippedSteps(padState);
  // z titles with offset 0 next to their labels: the z axis of a 3D view and the colour scales (the range of the frame is final now)
  if (axisHist_ptr && axisHist_ptr->GetDimension() == 3) {
    StyleContentScale(padState);
  } else if (axisHist_ptr && axisHist_ptr->GetDimension() == 2) {
    const vector<label_range_t> ranges{{axisHist_ptr->GetMinimum(), axisHist_ptr->GetMaximum(), static_cast<bool>(pad_ptr->GetLogz())}};
    if (IsViewFrame(pad_ptr, axisHist_ptr)) PlaceZTitle(pad_ptr, axisHist_ptr->GetZaxis(), ranges);
    for (TObject* primitive : *pad_ptr->GetListOfPrimitives()) {
      auto* hist = dynamic_cast<TH1*>(primitive);
      if (hist && hist->GetDimension() == 2 && hist->GetListOfFunctions()->FindObject("palette")) PlaceZTitle(pad_ptr, hist->GetZaxis(), ranges);
    }
    pad_ptr->Modified();
  }
  if (flatFrame) {
    // the ranges as drawn, for the axes shared with other pads (pad coordinates of a log axis are decades); an axis with bin labels
    // cannot be widened to a common range (see GetLabelledAxes)
    const bool hbar = IsHBarFrame(pad_ptr, axisHist_ptr);
    if (axisHist_ptr->GetXaxis()->GetLabels()) mLabelledAxes.insert({padID, HBarAxis('X', hbar)});
    if (axisHist_ptr->GetDimension() > 1 && axisHist_ptr->GetYaxis()->GetLabels()) mLabelledAxes.insert({padID, 'Y'});
    mFrameRanges[{padID, 'X'}] = {FromPad(pad_ptr->GetUxmin(), pad_ptr->GetLogx()), FromPad(pad_ptr->GetUxmax(), pad_ptr->GetLogx())};
    mFrameRanges[{padID, 'Y'}] = {FromPad(pad_ptr->GetUymin(), pad_ptr->GetLogy()), FromPad(pad_ptr->GetUymax(), pad_ptr->GetLogy())};
    mFrameHists[padID] = axisHist_ptr;
  }
  // the colour axis of a 2d frame is z, its range the minimum and maximum, also in a 3D view (x and y of a view are projected, not shared);
  // the colour axis of a 3d histogram is its contents (C), kept under Z for the z groups (a 3d function has no colour scale)
  if (axisHist_ptr && (axisHist_ptr->GetDimension() == 2 || contentFrame) && !polarFrame && !polargram) {
    mFrameRanges[{padID, 'Z'}] = {axisHist_ptr->GetMinimum(), axisHist_ptr->GetMaximum()};
    mScaleHists[padID] = axisHist_ptr;
    if (contentFrame) mContentScales.insert(padID);
  }

  MoveColorScale(padState);

  DrawAxisLabels(padState);
  RedrawAxes(padState);

  // shapes need the final frame: behind the data right after the frame histogram, the others after the data (and before the boxes, which avoid them)
  const bool canDrawShapes = axisHist_ptr && !pad_ptr->GetView() && !polargram;
  if (!pad.GetShapes().empty() && !canDrawShapes) {
    logger::warning("Plot {}: the shapes of pad {} are not drawn: they need a cartesian axis frame (no 3d view, no polar graphs).", mPlotLabel, padID);
  } else if (!pad.GetShapes().empty()) {
    if (polarFrame) logger::warning("Plot {}: the shapes of pad {} are placed in the square frame around its polar map, whose x and y run over the ranges of angle and radius: not at that angle and radius of the map.", mPlotLabel, padID);
    DrawShapes(pad, padDefaults, padID, pad_ptr, Plot::Pad::Shape::layer_t::behind_data, axisHist_ptr);
    DrawShapes(pad, padDefaults, padID, pad_ptr, Plot::Pad::Shape::layer_t::after_data, nullptr);
  }

  PlaceBoxes(padState);
  if (canDrawShapes) DrawShapes(pad, padDefaults, padID, pad_ptr, Plot::Pad::Shape::layer_t::on_top, nullptr);

  // viewing angles of 3D drawings: the pad's own, else those of pad 0
  if (auto theta = get_first(pad.GetViewTheta(), padDefaults.GetViewTheta())) {
    pad_ptr->SetTheta(*theta);
  }
  if (auto phi = get_first(pad.GetViewPhi(), padDefaults.GetViewPhi())) {
    pad_ptr->SetPhi(*phi);
  }
  if (pad_ptr->GetView()) {
    padState.view = true;
  } else if (pad.GetViewTheta() || pad.GetViewPhi()) {
    ReportIgnored(fmt::format("The view of pad {}", padID), "it draws nothing in 3d");
  }

  for (auto axisLabel : {'X', 'Y'}) {
    bool hide{};
    for (const auto* axis : AxisSettings(pad, padDefaults, axisLabel)) {
      if (axis->GetHideClippedLabels()) hide = *axis->GetHideClippedLabels();
    }
    if (hide && axisHist_ptr && !polarFrame && !polargram) HideClippedLabels(pad_ptr, ((axisLabel == 'X') != hbarFrame) ? axisHist_ptr->GetXaxis() : axisHist_ptr->GetYaxis(), axisLabel);
  }
  HintAxisLabels(padState);
  if (axisHist_ptr && !polarFrame && !polargram && !hbarFrame && !pad_ptr->GetView()) {
    ReportOutsideFrame(pad_ptr);
    HintSqueezedData(pad_ptr);
  }
  HintAlikeData(pad_ptr);
  HintInvisibleData(pad_ptr);
}

//**************************************************************************************************
/**
 * The clipped steps are ROOT's steps cut at the frame, which is known now: HIST goes down to the base line of the steps at the outer edges
 * and fills down to it (0, or the lower frame edge if that is above 0 or on a log axis); HIST ][ (hist_open) also leaves out the bins at
 * the ends that lie on the base line, with the step down to them: bins with the content of the base and, if the base is the lower frame
 * edge, all bins below it (TGraphPainter::PaintGrapHist). The steps (two points per bin, for hist_clipped between the two points of the
 * outer edges) and the outline of their fill follow.
 */
//**************************************************************************************************
void PlotPainter::FinishClippedSteps(pad_state_t& padState)
{
  auto& pad_ptr = padState.pad_ptr;
  auto& clippedSteps = padState.clippedSteps;
  if (!clippedSteps.empty()) {
    const bool logX = pad_ptr->GetLogx();
    const bool logY = pad_ptr->GetLogy();
    const double_t bottom = FromPad(pad_ptr->GetUymin(), logY);
    const double_t top = FromPad(pad_ptr->GetUymax(), logY);
    const double_t base = (logY) ? bottom : std::clamp(0., bottom, top);
    // left of the frame: steps without any bin in the range of the frame are drawn there (ROOT refuses a graph without points)
    const double_t outside = FromPad(2. * pad_ptr->GetUxmin() - pad_ptr->GetUxmax(), logX);
    auto onBase = [&](double_t y) { return y == base || (y < base && base == bottom); };
    for (auto [steps, open] : clippedSteps) {
      vector<double_t> x(steps->GetX(), steps->GetX() + steps->GetN());
      vector<double_t> y(steps->GetY(), steps->GetY() + steps->GetN());
      if (open) {
        size_t first = 0;
        size_t last = x.size();  // points [first, last) are kept, whole bins
        while (first < last && onBase(y[first]))
          first += 2;
        while (last > first && onBase(y[last - 1]))
          last -= 2;
        if (first < last) {  // as ROOT: steps all on the base line are drawn whole, along it
          x = vector<double_t>(x.begin() + first, x.begin() + last);
          y = vector<double_t>(y.begin() + first, y.begin() + last);
        }
      } else if (!y.empty()) {
        y.front() = y.back() = base;
      }
      auto setPoints = [&](TGraph* graph, bool closed) {
        graph->Set(0);
        if (x.empty()) {
          for (int32_t i = 0; i < 3; ++i)
            graph->SetPoint(i, outside, base);
          return;
        }
        if (closed) graph->SetPoint(0, x.front(), base);
        for (size_t i = 0; i < x.size(); ++i)
          graph->SetPoint(graph->GetN(), x[i], y[i]);
        if (closed) graph->SetPoint(graph->GetN(), x.back(), base);
      };
      setPoints(steps, false);
      // the fill: the outline of the steps closed at the base line (those of hist_clipped are already)
      if (auto* fill = dynamic_cast<TGraph*>(pad_ptr->GetListOfPrimitives()->FindObject((string("fill_") + steps->GetName()).data()))) {
        setPoints(fill, open);
      }
    }
  }
}

//**************************************************************************************************
/**
 * The colour scale ROOT made while painting starts 0.005 of the pad width right of the frame and is 0.045 wide: other values
 * (Axis::SetColorScaleOffset/SetColorScaleWidth, which the base plots set from pixels) move it before the boxes are placed.
 */
//**************************************************************************************************
void PlotPainter::MoveColorScale(pad_state_t& padState)
{
  auto& padDefaults = padState.padDefaults;
  auto& pad = padState.pad;
  auto& pad_ptr = padState.pad_ptr;
  auto& axisHist_ptr = padState.axisHist_ptr;
  auto& padProjection = padState.padProjection;
  optional<float_t> scaleOffset;
  optional<float_t> scaleWidth;
  // (the scale of a 3d histogram shows its contents: it is set on the C axis; the defaults of a layout are kept apart from the axes)
  const bool th3Frame = axisHist_ptr && axisHist_ptr->GetDimension() == 3;
  const char scaleAxis = th3Frame ? 'C' : 'Z';
  for (const auto* axis : AxisSettings(pad, padDefaults, scaleAxis)) {
    if (axis->GetColorScaleOffset()) scaleOffset = axis->GetColorScaleOffset();
    if (axis->GetColorScaleWidth()) scaleWidth = axis->GetColorScaleWidth();
  }
  if (!scaleOffset) scaleOffset = LayoutValue(pad, padDefaults, &Plot::Pad::layout_values_t::colorScaleOffset);
  if (!scaleWidth) scaleWidth = LayoutValue(pad, padDefaults, &Plot::Pad::layout_values_t::colorScaleWidth);
  if (scaleOffset || scaleWidth) {
    for (TObject* primitive : *pad_ptr->GetListOfPrimitives()) {
      auto* hist = dynamic_cast<TH1*>(primitive);
      TObject* found = (hist) ? hist->GetListOfFunctions()->FindObject("palette") : nullptr;
      // the colour scale of a 3D view of 2d data stays where ROOT put it; a map projection paints in a view too, but its scale sits beside a
      // flat frame, and so does the scale of a 3d histogram (its contents)
      if (!found || !found->InheritsFrom("TPaletteAxis") || (pad_ptr->GetView() && padProjection.empty() && !th3Frame)) continue;
      auto* palette = static_cast<TPave*>(found);  // TPaletteAxis lives in libHistPainter, which is not linked: its TPave part is enough
      const double_t x1 = 1. - pad_ptr->GetRightMargin() + scaleOffset.value_or(0.005f);
      palette->SetX1NDC(x1);
      palette->SetX2NDC(x1 + scaleWidth.value_or(0.045f));
      palette->ConvertNDCtoPad();
    }
  }
  // a scale reaching the edge of its pad has no room for its labels (a base plot made for 1d data)
  for (TObject* primitive : *pad_ptr->GetListOfPrimitives()) {
    auto* hist = dynamic_cast<TH1*>(primitive);
    TObject* found = (hist) ? hist->GetListOfFunctions()->FindObject("palette") : nullptr;
    if (!found || !found->InheritsFrom("TPaletteAxis") || static_cast<TPave*>(found)->GetX2NDC() < 0.999) continue;
    logger::warning("Plot {}: the colour scale of pad {} reaches the edge of the pad, its labels have no room: give the pad a right margin, or use a base plot with room for a scale (2d).", mPlotLabel, padState.padID);
    break;
  }
}

//**************************************************************************************************
/**
 * Axes drawn again over the data: those of a polar frame, or the frame axes (redraw axes).
 */
//**************************************************************************************************
void PlotPainter::RedrawAxes(pad_state_t& padState)
{
  auto& padDefaults = padState.padDefaults;
  auto& pad = padState.pad;
  auto& pad_ptr = padState.pad_ptr;
  auto& axisHist_ptr = padState.axisHist_ptr;
  auto& polarFrame = padState.polarFrame;
  auto& polargram = padState.polargram;
  auto& padProjection = padState.padProjection;
  auto& hbarFrame = padState.hbarFrame;
  const bool redrawAxes = get_first_or(false, pad.GetRedrawAxes(), padDefaults.GetRedrawAxes());
  if (polarFrame) {
    // the radial axis of a flat polar drawing: below the disc, from the centre to the right edge (the radius is measured from the centre),
    // with the attributes and the title of the y axis
    TAxis* yAxis = axisHist_ptr->GetYaxis();
    const bool logRadius = pad_ptr->GetLogy();
    // half of ROOT's divisions of an axis spanning the frame, unless the user set them: the radius runs over half of it
    optional<int32_t> divisions;
    for (const auto* axis : AxisSettings(pad, padDefaults, 'Y')) {
      if (axis->GetNumDivisions()) divisions = axis->GetNumDivisions();
    }
    auto* radial = new TGaxis(0.5 * (pad_ptr->GetUxmin() + pad_ptr->GetUxmax()), pad_ptr->GetUymin(), pad_ptr->GetUxmax(), pad_ptr->GetUymin(),
                              FromPad(pad_ptr->GetUymin(), logRadius), FromPad(pad_ptr->GetUymax(), logRadius), divisions.value_or(505), (logRadius) ? "G" : "");
    radial->ImportAxisAttributes(yAxis);
    // the title font is the text font of the TGaxis, which ImportAxisAttributes leaves at its default (its text size is unused: set
    // to the title size, so that font and size agree)
    radial->SetTitleFont(yAxis->GetTitleFont());
    radial->SetTitleSize(yAxis->GetTitleSize());
    radial->SetTextSize(yAxis->GetTitleSize());
    radial->SetName("radial_axis");
    radial->SetBit(kCanDelete);
    radial->Draw();
  } else if (redrawAxes && axisHist_ptr && !pad_ptr->GetView() && !polargram && padProjection.empty()) {  // a map projection has no frame box (ROOT removes it)
    // re-draw frame
    TLine line;
    pad_ptr->GetFrame()->TAttLine::Copy(line);  // only the line attributes: TFrame::Copy would write a whole TWbox into the TLine
    double_t lm = pad_ptr->GetLeftMargin();
    double_t rm = 1. - pad_ptr->GetRightMargin();
    double_t tm = 1. - pad_ptr->GetTopMargin();
    double_t bm = pad_ptr->GetBottomMargin();
    line.DrawLineNDC(rm, bm, rm, tm);
    line.DrawLineNDC(lm, bm, lm, tm);
    line.DrawLineNDC(lm, tm, rm, tm);
    line.DrawLineNDC(lm, bm, rm, bm);
    // re-draw axes; for a frame with colour scale with a copy without it, since ROOT removes the colour scale of a histogram painted
    // without Z (THistPainter::PaintTable) and makes a new one at the default position with the next paint
    TObject* palette = axisHist_ptr->GetListOfFunctions()->FindObject("palette");
    // a frame drawn with HBAR shows its x axis vertically, but ROOT repaints it horizontally (THistPainter::PaintAxis swaps the axes only for
    // alphanumeric labels): the copy gets the look of the axis drawn at each place
    const bool swapAxes = hbarFrame && !axisHist_ptr->GetXaxis()->GetLabels() && !axisHist_ptr->GetYaxis()->GetLabels();
    TH1* axes = axisHist_ptr;
    if (palette || swapAxes) {
      axes = static_cast<TH1*>(axisHist_ptr->Clone());
      axes->SetDirectory(nullptr);
      axes->SetBit(kCanDelete);
    }
    if (palette) delete axes->GetListOfFunctions()->Remove(axes->GetListOfFunctions()->FindObject("palette"));
    if (swapAxes) {
      for (auto [from, to] : {std::pair{axisHist_ptr->GetYaxis(), axes->GetXaxis()}, std::pair{axisHist_ptr->GetXaxis(), axes->GetYaxis()}}) {
        from->TAttAxis::Copy(*to);
        for (const auto bit : {TAxis::kCenterTitle, TAxis::kRotateTitle, TAxis::kCenterLabels, TAxis::kNoExponent, TAxis::kTickPlus, TAxis::kTickMinus, TAxis::kMoreLogLabels}) {
          to->SetBit(bit, from->TestBit(bit));
        }
        to->SetDecimals(from->GetDecimals());
        to->SetTimeDisplay(from->GetTimeDisplay());
        to->SetTimeFormat(from->GetTimeFormat());
        to->SetTitle(from->GetTitle());
      }
    }
    axes->Draw("SAME AXIS");
  }
}

//**************************************************************************************************
/**
 * Boxes in three passes, so that every automatic placement knows the boxes already there: those with a given position, then the
 * automatic ones asked for a corner (they get it before a box free to take any corner does), then those taking the best corner;
 * legends, texts and images; the statistics boxes come after those with a given position and before the automatic ones of a pass.
 */
//**************************************************************************************************
void PlotPainter::PlaceBoxes(pad_state_t& padState)
{
  auto& padDefaults = padState.padDefaults;
  auto& pad = padState.pad;
  auto& padID = padState.padID;
  auto& pad_ptr = padState.pad_ptr;
  auto& statsBoxes = padState.statsBoxes;
  enum class pass_t : uint8_t {
    fixed,
    corner,
    best,
  };
  auto passOf = [](const auto& box) { return (!box.IsAutoPlacement()) ? pass_t::fixed : ((*box.GetPlacement() == best_corner) ? pass_t::best : pass_t::corner); };
  auto placeStats = [&](pass_t pass) {
    for (auto& [stats, statsBox] : statsBoxes) {
      if (stats && passOf(*statsBox) == pass) PlaceStatsBox(padState, std::move(stats), *statsBox);
    }
  };
  auto placeBoxes = [&](pass_t pass) {
    if (pass != pass_t::fixed) placeStats(pass);
    uint8_t legendIndex{};
    for (const auto& box : pad.GetLegendBoxes()) {
      ++legendIndex;
      if (passOf(*box) != pass || box->HasForeignRows()) continue;           // a legend with rows of other pads comes once all are drawn
      box->MergeLegendEntries(static_cast<uint16_t>(pad.GetData().size()));  // put the rows added by the user between those of the data
      if (!DrawBox(box, pad, padDefaults, pad_ptr, "LegendBox_" + std::to_string(legendIndex))) {
        logger::hint("Plot {}: legend {} of pad {} is empty: it is not drawn.", mPlotLabel, legendIndex, padID);
      }
    }
    uint8_t textIndex{};
    for (const auto& box : pad.GetTextBoxes()) {
      ++textIndex;
      if (passOf(*box) != pass || box->RefersToOtherPads()) continue;  // a text naming data of other pads comes once all are drawn
      if (!DrawBox(box, pad, padDefaults, pad_ptr, "TextBox_" + std::to_string(textIndex))) {
        logger::hint("Plot {}: text {} of pad {} is empty: it is not drawn.", mPlotLabel, textIndex, padID);
      }
    }
    uint8_t imageIndex{};
    for (const auto& box : pad.GetImageBoxes()) {
      ++imageIndex;
      if (passOf(*box) != pass) continue;
      DrawImage(*box, pad, padDefaults, pad_ptr, "ImageBox_" + std::to_string(imageIndex));
    }
    if (pass == pass_t::fixed) placeStats(pass);
  };
  for (const auto pass : {pass_t::fixed, pass_t::corner, pass_t::best}) {
    placeBoxes(pass);
  }
}

//**************************************************************************************************
/**
 * Numbers of a linear x axis running into each other, a log axis without labels: said, with the remedy.
 */
//**************************************************************************************************
void PlotPainter::HintAxisLabels(pad_state_t& padState)
{
  auto& padID = padState.padID;
  auto& pad_ptr = padState.pad_ptr;
  auto& axisHist_ptr = padState.axisHist_ptr;
  auto& polarFrame = padState.polarFrame;
  auto& polargram = padState.polargram;
  auto& hbarFrame = padState.hbarFrame;
  // the numbers of a linear x axis without exponent (the shipped look: no factor at the axis end, where a touching panel or a colour
  // scale would be) run into each other for wide or offset ranges: said, with the remedy
  if (axisHist_ptr && !polarFrame && !polargram && !pad_ptr->GetView() && !pad_ptr->GetLogx()) {
    TAxis* xAxis = (hbarFrame) ? axisHist_ptr->GetYaxis() : axisHist_ptr->GetXaxis();
    // (a time axis has no power of ten, and its labels are not the numbers measured here)
    if (xAxis->GetNoExponent() && !xAxis->GetLabels() && !xAxis->GetTimeDisplay() && xAxis->GetLabelSize() > 0.f) {
      const vector<double_t> values = LabelValues(pad_ptr, xAxis, 'X');
      const double_t pixelsPerUnit = PadSizePixel(pad_ptr).first * (1. - pad_ptr->GetLeftMargin() - pad_ptr->GetRightMargin()) / (pad_ptr->GetUxmax() - pad_ptr->GetUxmin());
      // the labels drawn (HideClippedLabels hides some with size 0, by value or by number), each pair of neighbours by their own widths
      const auto isHidden = [&](size_t index) {
        if (!xAxis->GetModifiedLabels()) return false;
        for (auto* change : TRangeDynCast<TAxisModLab>(xAxis->GetModifiedLabels())) {
          if (!change || change->GetSize() != 0.) continue;
          const int32_t number = change->GetLabNum();
          if (number != 0 && static_cast<int64_t>(index) == ((number > 0) ? number - 1 : static_cast<int64_t>(values.size()) + number)) return true;
          if (number == 0 && std::abs(change->GetLabValue() - values[index]) < 1e-9 * (std::abs(values[index]) + 1.)) return true;
        }
        return false;
      };
      bool overlap{};
      double_t previousValue{}, previousWidth{-1.};
      for (size_t index = 0; index < values.size() && !overlap; ++index) {
        if (isHidden(index)) continue;
        const double_t width = MaxLabelWidth(pad_ptr, xAxis, {values[index]}, false);
        if (previousWidth >= 0. && 0.5 * (width + previousWidth) > (values[index] - previousValue) * pixelsPerUnit) overlap = true;
        previousValue = values[index];
        previousWidth = width;
      }
      if (overlap) {
        if (mReportedIgnored.insert("overlapping x labels " + std::to_string(padID)).second) {
          logger::hint("Plot {}: the labels of the X axis in pad {} run into each other: fewer divisions (SetNumDivisions), or SetNoExponent(false) for ROOT's power of ten (with room for it at the end of the axis, e.g. a right margin).", mPlotLabel, padID);
        }
      }
    }
  }
  // a log axis without a power of ten in its range: ROOT labels only the powers of ten (unless MoreLogLabels), so it draws no labels on it
  if (axisHist_ptr && !polarFrame && !polargram && !pad_ptr->GetView()) {
    for (const char axisLabel : {'X', 'Y'}) {
      const bool isX = axisLabel == 'X';
      if (!((isX) ? pad_ptr->GetLogx() : pad_ptr->GetLogy())) continue;
      const TAxis* axis = (isX != hbarFrame) ? axisHist_ptr->GetXaxis() : axisHist_ptr->GetYaxis();
      const double_t low = (isX) ? pad_ptr->GetUxmin() : pad_ptr->GetUymin();  // the exponents of the ends
      const double_t high = (isX) ? pad_ptr->GetUxmax() : pad_ptr->GetUymax();
      if (axis->GetLabelSize() > 0.f && !axis->GetMoreLogLabels() && std::floor(high + 1e-9) < std::ceil(low - 1e-9)) {
        logger::hint("Plot {}: the log {} axis of pad {} ({:.3g} to {:.3g}) holds no power of ten, so ROOT draws no labels on it: widen its range to one, label 2 to 9 times the powers of ten (SetMoreLogLabels), or use a linear axis.", mPlotLabel, axisLabel, padID, std::pow(10., low), std::pow(10., high));
      } else if (axis->GetLabelSize() > 0.f && !axis->GetMoreLogLabels() && std::floor(high + 1e-9) == std::ceil(low - 1e-9)) {
        logger::hint("Plot {}: the log {} axis of pad {} ({:.3g} to {:.3g}) holds one power of ten, so it shows a single label: SetMoreLogLabels labels 2 to 9 times the powers of ten too.", mPlotLabel, axisLabel, padID, std::pow(10., low), std::pow(10., high));
      }
    }
  }
  // a title longer than the room along its axis is cut off at the edge of the pad: at the end of the axis it runs back from there to the
  // edge of the pad, centred it has the same room on both sides of the middle of the axis
  if (axisHist_ptr && !polarFrame && !polargram && !pad_ptr->GetView() && !logger::muted() && logger::detail::verbosity() >= logger::detail::level::hint) {
    const auto [padWidthPixel, padHeightPixel] = PadSizePixel(pad_ptr);
    const auto frame = FrameInPad(pad_ptr);
    for (const char axisLabel : {'X', 'Y'}) {
      const bool isX = axisLabel == 'X';
      TAxis* axis = (isX != hbarFrame) ? axisHist_ptr->GetXaxis() : axisHist_ptr->GetYaxis();
      if (string(axis->GetTitle()).empty() || axis->GetTitleSize() <= 0.f) continue;
      TLatex title(0., 0., axis->GetTitle());
      title.SetTextFont(axis->GetTitleFont());
      title.SetTextSize(axis->GetTitleSize());
      const double_t padPixel = (isX) ? padWidthPixel : padHeightPixel;
      const double_t length = static_cast<double_t>(std::get<0>(GetTextDimensions(title, pad_ptr)));
      const double_t low = frame[(isX) ? 0 : 1], high = frame[(isX) ? 2 : 3];
      const double_t middle = 0.5 * (low + high);
      const double_t room = padPixel * ((axis->GetCenterTitle()) ? 2. * std::min(middle, 1. - middle) : high);
      if (length > room) {
        logger::hint("Plot {}: the title of the {} axis of pad {} is longer than its room along the axis ({:.0f} of {:.0f} pixels) and cut off at the edge of the pad: a shorter title or a smaller title size shows it in full.", mPlotLabel, axisLabel, padID, length / mScale, room / mScale);
      }
    }
  }
}

//**************************************************************************************************
/**
 * Gives the colour scale of a 3d histogram the look set on 'C' (pad 0, then the pad), its texts in the alpha of the pad unless 'C' sets
 * one; the sizes and offsets only withSizes (a ColorScale() cell takes those of its own). True if a title offset is set.
 */
//**************************************************************************************************
bool PlotPainter::ApplyContentLook(TAxis* zAxis, const Plot::Pad& pad, const Plot::Pad& padDefaults, const optional<float_t>& textAlpha, bool withSizes)
{
  bool ownTitleOffset{};
  optional<float_t> titleAlpha = textAlpha, labelAlpha = textAlpha, axisAlpha;
  for (const auto* contentSettings : AxisSettings(pad, padDefaults, 'C')) {
    const auto& content = *contentSettings;
    if (content.GetTitleFont()) zAxis->SetTitleFont(*content.GetTitleFont());
    if (content.GetTitleColor()) zAxis->SetTitleColor(content.GetTitleColor()->ToIndex());
    if (content.GetTitleCenter()) zAxis->CenterTitle(*content.GetTitleCenter());
    if (content.GetLabelFont()) zAxis->SetLabelFont(*content.GetLabelFont());
    if (content.GetLabelColor()) zAxis->SetLabelColor(content.GetLabelColor()->ToIndex());
    if (content.GetLabelCenter()) zAxis->CenterLabels(*content.GetLabelCenter());
    if (content.GetAxisColor()) zAxis->SetAxisColor(content.GetAxisColor()->ToIndex());
    if (content.GetTickLength()) zAxis->SetTickLength(*content.GetTickLength());
    if (content.GetTickOrientation()) zAxis->SetTicks((*content.GetTickOrientation()).data());
    if (content.GetNumDivisions()) zAxis->SetNdivisions(*content.GetNumDivisions());
    if (content.GetMaxDigits()) zAxis->SetMaxDigits(*content.GetMaxDigits());
    if (content.GetNoExponent()) zAxis->SetNoExponent(*content.GetNoExponent());
    if (content.GetMoreLogLabels()) zAxis->SetMoreLogLabels(*content.GetMoreLogLabels());
    if (content.GetTitleAlpha()) titleAlpha = content.GetTitleAlpha();
    if (content.GetLabelAlpha()) labelAlpha = content.GetLabelAlpha();
    if (content.GetAxisAlpha()) axisAlpha = content.GetAxisAlpha();
    if (!withSizes) continue;
    if (content.GetTitleSize()) zAxis->SetTitleSize(*content.GetTitleSize());
    if (content.GetTitleOffset()) zAxis->SetTitleOffset(*content.GetTitleOffset());
    ownTitleOffset = ownTitleOffset || content.GetTitleOffset();
    if (content.GetLabelSize()) zAxis->SetLabelSize(*content.GetLabelSize());
    if (content.GetLabelOffset()) zAxis->SetLabelOffset(*content.GetLabelOffset());
  }
  if (titleAlpha) zAxis->SetTitleColor(TColor::GetColorTransparent(zAxis->GetTitleColor(), *titleAlpha));
  if (labelAlpha) zAxis->SetLabelColor(TColor::GetColorTransparent(zAxis->GetLabelColor(), *labelAlpha));
  if (axisAlpha) zAxis->SetAxisColor(TColor::GetColorTransparent(zAxis->GetAxisColor(), *axisAlpha));
  return ownTitleOffset;
}

//**************************************************************************************************
/**
 * The z title and colour scale of a frame that is a 3d histogram: the binned z axis has a title of its own; the colour scale shows the
 * contents (the C axis). ROOT paints the scale of a 3d histogram with the look and the divisions of its z axis, which is also the binned z
 * axis of the box: the frame is drawn without scale, and an empty 2d histogram with the range and colour levels of the contents draws it,
 * with the look of the scale (the texts of the pad and the defaults of a layout, then the settings of C; nothing of Z) and its title placed
 * by the content labels
 */
//**************************************************************************************************
void PlotPainter::StyleContentScale(pad_state_t& padState)
{
  auto& padDefaults = padState.padDefaults;
  auto& pad = padState.pad;
  auto& pad_ptr = padState.pad_ptr;
  auto& textFont = padState.textFont;
  auto& textSize = padState.textSize;
  auto& textColor = padState.textColor;
  auto& axisHist_ptr = padState.axisHist_ptr;

  TAxis* zAxis = axisHist_ptr->GetZaxis();
  PlaceZTitle(pad_ptr, zAxis, {{zAxis->GetBinLowEdge(zAxis->GetFirst()), zAxis->GetBinUpEdge(zAxis->GetLast()), false}});
  if (!axisHist_ptr->GetListOfFunctions()->FindObject("palette")) return;
  // the frame and its copy for the axes keep no scale
  struct place_t {
    double_t X1, X2, Y1, Y2;
  };
  optional<place_t> place;
  if (auto* framePalette = dynamic_cast<TPave*>(axisHist_ptr->GetListOfFunctions()->FindObject("palette"))) {
    place = place_t{framePalette->GetX1NDC(), framePalette->GetX2NDC(), framePalette->GetY1NDC(), framePalette->GetY2NDC()};
  }
  for (auto* link = pad_ptr->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
    auto* frame = dynamic_cast<TH3*>(link->GetObject());
    if (!frame || !TString(frame->GetName()).BeginsWith("axis_hist_pad_")) continue;
    TString option = link->GetOption();
    option.ToUpper();
    option.ReplaceAll("Z", "");
    link->SetOption(option);
    TList* functions = frame->GetListOfFunctions();
    delete functions->Remove(functions->FindObject("palette"));
  }
  auto* scale = new TH2D(fmt::format("content_scale_pad_{}", pad_ptr->GetNumber()).data(), "", 1, 0., 1., 1, 0., 1.);
  scale->SetDirectory(nullptr);
  scale->SetStats(false);
  scale->SetBit(kCanDelete);
  scale->SetMinimum(axisHist_ptr->GetMinimum());
  scale->SetMaximum(axisHist_ptr->GetMaximum());
  // the levels given for the frame, else as many spread linearly over the contents (ROOT colours the boxes of a 3d histogram linearly,
  // also with a log z axis, which is the binned one)
  const int32_t nLevels = axisHist_ptr->GetContour();
  vector<double_t> levels(nLevels);
  for (int32_t i = 0; i < nLevels; ++i) {
    levels[i] = (axisHist_ptr->TestBit(TH1::kUserContour)) ? axisHist_ptr->GetContourLevel(i)
                                                           : scale->GetMinimum() + i * (scale->GetMaximum() - scale->GetMinimum()) / nLevels;
  }
  scale->SetContour(nLevels, levels.data());
  TAxis* scaleAxis = scale->GetZaxis();
  TString title = zAxis->GetTitle();  // ROOT's place for the title of the colour scale of a 3d histogram: after ';'
  scaleAxis->SetTitle((title.Index(";") >= 0) ? title(title.Index(";") + 1, title.Length()).Data() : "");
  scaleAxis->ResetAttAxis("Z");  // ROOT's look of a z axis (gStyle), the title next to the labels
  scaleAxis->SetTitleOffset(0.f);
  if (textFont) {
    scaleAxis->SetTitleFont(*textFont);
    scaleAxis->SetLabelFont(*textFont);
  }
  if (textColor) {
    scaleAxis->SetTitleColor(textColor->ToIndex());
    scaleAxis->SetLabelColor(textColor->ToIndex());
  }
  if (textSize) scaleAxis->SetLabelSize(*textSize);
  if (auto titleSize = LayoutValue(pad, padDefaults, &Plot::Pad::layout_values_t::titleSize)) scaleAxis->SetTitleSize(*titleSize);
  if (auto titleOffset = LayoutValue(pad, padDefaults, &Plot::Pad::layout_values_t::titleOffsetZ)) scaleAxis->SetTitleOffset(*titleOffset);
  bool ownTitleOffset = scaleAxis->GetTitleOffset() != 0.f;  // a fixed distance from the layout
  if (ApplyContentLook(scaleAxis, pad, padDefaults, padState.textAlpha, true)) ownTitleOffset = true;
  if (!ownTitleOffset) PlaceZTitle(pad_ptr, scaleAxis, {{scale->GetMinimum(), scale->GetMaximum(), false}});
  // only the scale (FUNC: none of the histogram); as a lego, since ROOT deletes the 3d view when it paints a flat 2d histogram
  scale->Draw("LEGO FUNC Z SAME");
  pad_ptr->Modified();
  pad_ptr->PaintModified();
  // at the place of the scale ROOT made for the frame; linear, as ROOT colours the boxes (also on a log z axis, the binned one)
  if (auto* palette = static_cast<TPave*>(scale->GetListOfFunctions()->FindObject("palette"))) {
    if (place) {
      palette->SetX1NDC(place->X1);
      palette->SetX2NDC(place->X2);
      palette->SetY1NDC(place->Y1);
      palette->SetY2NDC(place->Y2);
      palette->ConvertNDCtoPad();
    }
    palette->Execute("SetLog", "1");
  }
}

//**************************************************************************************************
/**
 * Sizes a statistics box to its text (as TPaveStats::Paint lays it out) or as set, places it and draws it into the pad.
 */
//**************************************************************************************************
void PlotPainter::PlaceStatsBox(pad_state_t& padState, unique_ptr<TPaveStats> stats, const Plot::Pad::StatsBox& statsBox)
{
  auto& padDefaults = padState.padDefaults;
  auto& pad = padState.pad;
  auto& pad_ptr = padState.pad_ptr;

  const auto [padWidthPixel, padHeightPixel] = PadSizePixel(pad_ptr);
  auto textWidth = [&, textFont = stats->GetTextFont(), textSize = stats->GetTextSize()](const TString& text) {
    TLatex latex(0, 0, text.Data());
    latex.SetTextFont(textFont);
    latex.SetTextSize(textSize);
    return static_cast<double_t>(std::get<0>(GetTextDimensions(latex, pad_ptr)));
  };
  // TPaveStats::Paint writes the title centered, "label = value" in two columns (the value right-aligned, '-' as #minus)
  // and the under- and overflows of 2D histograms ("a | b | c") in three
  double_t titleWidth{};
  double_t labelWidth{};
  double_t valueWidth{};
  double_t cellWidth{};
  bool isTitle = (stats->GetOptStat() % 10 != 0);
  for (auto* line : *stats->GetListOfLines()) {
    const TString text = line->GetTitle();
    if (isTitle) {
      titleWidth = textWidth(text);
      isTitle = false;
    } else if (const Ssiz_t pos = text.First('='); pos != kNPOS) {
      TString value = text(pos + 1, text.Length());
      value = value.Strip(TString::kBoth);
      value.ReplaceAll("-", "#minus");
      labelWidth = std::max(labelWidth, textWidth(text(0, pos)));
      valueWidth = std::max(valueWidth, textWidth(value));
    } else {
      unique_ptr<TObjArray> cells(text.Tokenize("|"));
      for (auto* cell : *cells) {
        cellWidth = std::max(cellWidth, textWidth(cell->GetName()));
      }
    }
  }
  const double_t lineHeightPixel = TextHeightPixel(stats->GetTextFont(), stats->GetTextSize(), pad_ptr);
  const double_t lineSpacing = statsBox.GetLineSpacing().value_or(0.3);  // as for legends and texts
  const double_t contentWidthPixel = std::max({labelWidth + lineHeightPixel + valueWidth, titleWidth, 3. * cellWidth});
  // the margin of TPaveStats is a fraction of the box width, the one set for a box is in NDC (as for legends and texts)
  double_t widthNDC = (statsBox.GetMargin()) ? contentWidthPixel / padWidthPixel + 2. * *statsBox.GetMargin() : contentWidthPixel / (1. - 2. * stats->GetMargin()) / padWidthPixel;
  double_t heightNDC = (1. + lineSpacing) * lineHeightPixel * stats->GetListOfLines()->GetSize() / padHeightPixel;
  const coordinates_t coordinates = get_first_or(frame_coordinates, statsBox.GetCoordinateSystem(), pad.GetDefaultBoxCoordinates(), padDefaults.GetDefaultBoxCoordinates());
  const auto [unitX, unitY] = SizeUnit(coordinates, pad_ptr);
  if (statsBox.GetWidth()) widthNDC = *statsBox.GetWidth() * unitX;
  if (statsBox.GetHeight()) heightNDC = *statsBox.GetHeight() * unitY;
  if (statsBox.GetMargin()) stats->SetMargin(*statsBox.GetMargin() / widthNDC);

  // the border is drawn centered on the edges of the box, so half of it sticks out on each side
  const double_t borderX = mScale * stats->GetLineWidth() / padWidthPixel;
  const double_t borderY = mScale * stats->GetLineWidth() / padHeightPixel;
  // named in messages as in show mode, with its pad
  const string boxName = fmt::format("statistics box of data {} of pad {}", string(stats->GetName()).substr(6), pad_ptr->GetNumber());
  const auto [upperLeftX, upperLeftY] = PlaceBox(statsBox, coordinates, pad_ptr, widthNDC, heightNDC, borderX, borderY, boxName);
  if (!statsBox.IsAutoPlacement()) HintAtPlacedBox(pad_ptr, boxName, coordinates, upperLeftX, upperLeftY, widthNDC, heightNDC);
  stats->SetX1NDC(upperLeftX);
  stats->SetY1NDC(upperLeftY - heightNDC);
  stats->SetX2NDC(upperLeftX + widthNDC);
  stats->SetY2NDC(upperLeftY);
  pad_ptr->cd();
  stats->SetUniqueID(coordinates);  // a double-click in show mode reports the position as given
  stats.release()->Draw();
}

//**************************************************************************************************
/**
 * Draws the data (its appearance is already final) with the given drawing option alias.
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::DrawItem(item_state_t& state, T data_ptr, optional<draw_option_t> optionAlias)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& activeTextFormat = padState.activeTextFormat;
  auto& padProjection = padState.padProjection;
  auto& drawOption = padState.drawOption;
  auto& dataIndex = padState.dataIndex;
  using data_type = std::decay_t<decltype(data_ptr)>;
  const string optionName = (optionAlias) ? string(enum_name(*optionAlias)) : data->GetDrawOption().value_or("");  // in messages
  optional<draw_option_t> alias = optionAlias;
  ResolveAlias(state, data_ptr, alias);
  const string polarGridOption = TakeAxesLetters(state, data_ptr);
  ApplyTextOptions(state, alias);
  string projection;
  if (!MapDrawing(state, data_ptr, optionAlias, alias, optionName, projection)) return;
  const bool projected = !projection.empty();
  if (dataIndex == 0) padProjection = projection;
  PrepareDrawnCopy(state, data_ptr, alias);

  // first data is only used to define the axes
  if (dataIndex == 0) {
    if constexpr (is_func<data_type>()) {
      // the frame of a function comes from the samples it is drawn with
      if (data->GetNpx()) data_ptr->SetNpx(*data->GetNpx());
      if constexpr (is_func_2d<data_type>() || is_func_3d<data_type>()) {
        if (data->GetNpy()) data_ptr->SetNpy(*data->GetNpy());
      }
    }
    SetUpFrame(state, data_ptr, polarGridOption);
  } else {
    if (!FitsFrame(state, data_ptr, optionName, projection)) return;
    // do not draw the colour scale a second time (only types that have one: for graphs 'Z' means no end caps on the error bars)
    // the 'Z' is removed, not blanked, so that suffixes stay attached to their option (COLZ2 -> COL2)
    if constexpr (is_2d<data_type>() || is_3d<data_type>()) {
      drawOption.erase(std::remove_if(drawOption.begin(), drawOption.end(), [](char c) { return c == 'Z' || c == 'z'; }), drawOption.end());
    }

    ApplyDataStyle(state, data_ptr, alias);

    // data ranges
    const bool hasRangeX = data->GetMinRangeX() || data->GetMaxRangeX();
    const bool hasRangeY = data->GetMinRangeY() || data->GetMaxRangeY();
    DataRanges(state, data_ptr, alias, projected);
    SetColorLevels(state, data_ptr);
    if (const string textFormat = data->GetTextFormat().value_or("g"); textFormat != activeTextFormat) {
      DrawExec("text_format_" + std::to_string(dataIndex), fmt::format("gStyle->SetPaintTextFormat({});", CppQuoted(textFormat)));
      activeTextFormat = textFormat;
    }

    // disallow moving around the points of a graph in interactive mode
    if constexpr (is_graph_1d<data_type>()) {
      data_ptr->SetEditable(false);
    }
    bool showStats{false};
    TH1* statsHist = StatsHistogram(state, data_ptr, showStats);
    NameDrawnData(state, data_ptr, statsHist);
    KeepAtEveryPaint(state, data_ptr, hasRangeX, hasRangeY);
    const bool hasFillBelow = DrawFillBelow(state, data_ptr, alias);
    ExtendColorRange(state, data_ptr);
    if (!PaintData(state, data_ptr, alias, projected)) return;
    if (showStats) DrawStatsBox(state, data_ptr, statsHist);
    if (alias == points_text) DrawPointValues(state, data_ptr);
    AddLegendRow(state, hasFillBelow);
  }
  ++dataIndex;
  drawOption = "SAME ";  // next data should be drawn to same pad
}

//**************************************************************************************************
/**
 * Appends the drawing option of the alias for the type of the data to the option of the pad; an alias the type does not have is
 * dropped with a warning (ROOT's default is drawn).
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::ResolveAlias(item_state_t& state, T data_ptr, optional<draw_option_t>& alias)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& drawOption = padState.drawOption;
  using data_type = std::decay_t<decltype(data_ptr)>;
  if (alias) {
    const std::map<draw_option_t, string>* options{};
    const char* typeName{};
    if constexpr (is_hist_2d<data_type>()) {
      options = &defaultDrawOptions_Hist2d;
      typeName = "2d histogram";
    } else if constexpr (is_hist_3d<data_type>()) {
      options = &defaultDrawOptions_Hist3d;
      typeName = "3d histogram";
    } else if constexpr (is_hist_1d<data_type>()) {
      options = &defaultDrawOptions_Hist;
      typeName = "1d histogram";
    } else if constexpr (is_graph_1d<data_type>()) {
      options = &defaultDrawOptions_Graph;
      typeName = "graph";
    } else if constexpr (is_graph_2d<data_type>()) {
      options = &defaultDrawOptions_Graph2d;
      typeName = "2d graph";
    } else if constexpr (is_func_1d<data_type>()) {
      options = &defaultDrawOptions_Func;
      typeName = "function";
    } else if constexpr (is_func_2d<data_type>()) {
      options = &defaultDrawOptions_Func2d;
      typeName = "2d function";
    } else if constexpr (is_func_3d<data_type>()) {
      options = &defaultDrawOptions_Func3d;
      typeName = "3d function";
    }
    if (auto it = (options) ? options->find(*alias) : decltype(options->end()){}; options && it != options->end()) {
      drawOption += it->second;
    } else {
      Warn(state, "Drawing option {} is not available for {} {}, using the default of ROOT.", enum_name(*alias), (options) ? typeName : data_ptr->ClassName(), DataName(*data));
      alias.reset();
    }
  }
}

//**************************************************************************************************
/**
 * Removes the letters of a graph's drawing option that would draw axes of its own and returns those of its polar grid.
 */
//**************************************************************************************************
template <typename T>
string PlotPainter::TakeAxesLetters(item_state_t& state, T data_ptr)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& drawOption = padState.drawOption;
  auto& dataIndex = padState.dataIndex;
  using data_type = std::decay_t<decltype(data_ptr)>;
  // TGraph::Draw clears the pad when the option contains an 'A' (new axes) outside of SAME, which would delete the frame
  // (and the frame drawn with it has no axes): the axes are SciRooPlot's; RX and RY mirror the points and let TGraphPainter draw
  // reversed axes in place of the frame's, so in SciRooPlot's frame the points would sit at wrong axis values
  // (the polar grid takes N and O of a polar graph, see below)
  string polarGridOption;
  if constexpr (is_graph_1d<data_type>()) {
    TString option(drawOption);
    option.ToLower();  // as TGraph::Draw reads it
    option.ReplaceAll("same", "");
    const bool isPolar = data_ptr->InheritsFrom(TGraphPolar::Class());  // its own letters (R, D, G: unit of the angle)
    const bool hasAxes = option.Contains("a");
    const bool reversed = !isPolar && (option.Contains("rx") || option.Contains("ry"));
    if (isPolar) {
      // N (no angle labels) and O (angle labels along the radius) are options of the polar grid, which the first polar graph of
      // the pad makes (TGraphPainter::PaintGraphPolar); without other letters ROOT draws the graph as line, as for an empty option
      // (the SAME of SciRooPlot would leave a blank option, which draws nothing)
      for (const char* letter : {"n", "o"}) {
        if (option.Contains(letter)) polarGridOption += letter;
      }
      if (!polarGridOption.empty()) {
        option.ReplaceAll("n", "").ReplaceAll("o", "");
        if (option.Strip(TString::kBoth).IsNull()) option += "l";
        if (!hasAxes) drawOption = ((dataIndex != 0) ? "SAME " : "") + string(option.Data());
      }
    }
    if (hasAxes || reversed) {
      if (hasAxes) Warn(state, "Drawing option '{}' of {}: A (new axes) is removed, the axes of the pad are drawn by SciRooPlot.", *data->GetDrawOption(), DataName(*data));
      if (reversed) Warn(state, "Drawing option '{}' of {}: RX and RY (reversed axes) are removed, SciRooPlot cannot reverse the axes of the frame.", *data->GetDrawOption(), DataName(*data));
      if (reversed) option.ReplaceAll("rx", "").ReplaceAll("ry", "");
      option.ReplaceAll("a", "");
      drawOption = ((dataIndex != 0) ? "SAME " : "") + string(option.Data());
    }
  }
  return polarGridOption;
}

//**************************************************************************************************
/**
 * Applies the text format and angle of the data to the values written by TEXT.
 */
//**************************************************************************************************
void PlotPainter::ApplyTextOptions(item_state_t& state, optional<draw_option_t> alias)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& drawOption = padState.drawOption;
  // the format of the values written by TEXT (Data::SetTextFormat) is used only when values are written
  if (data->GetTextFormat() && alias != points_text && !TString(drawOption).Contains("TEXT", TString::kIgnoreCase)) {
    Warn(state, "The text format of {} has no effect: it is drawn without values (drawing option text or points_text).", DataName(*data));
  }
  // the angle of the values written by TEXT (Data::SetTextAngle) is part of ROOT's option: TEXTnn, whole degrees from 0 to 90
  // (an angle given in the option string itself is kept); points_text writes its values itself, in the same range
  if (const auto& textAngle = data->GetTextAngle()) {
    if (*textAngle < 0.f || *textAngle > 90.f) Warn(state, "The text angle {} of {} is outside of the 0 to 90 degrees ROOT writes values at: it is drawn at the nearest end.", *textAngle, DataName(*data));
    if (alias != points_text) {
      TString upper(drawOption);
      upper.ToUpper();
      const Ssiz_t pos = upper.Index("TEXT");
      if (pos == kNPOS) {
        Warn(state, "The text angle of {} has no effect: it is drawn without values (drawing option text or points_text).", DataName(*data));
      } else if (pos + 4 == upper.Length() || !std::isdigit(static_cast<unsigned char>(upper[pos + 4]))) {
        drawOption.insert(static_cast<size_t>(pos) + 4, std::to_string(std::lround(std::clamp(*textAngle, 0.f, 90.f))));
      }
    }
  }
}

//**************************************************************************************************
/**
 * The map projection a 2d histogram is drawn in (empty without), and the drawing option of a TH2Poly where ROOT has none for
 * polygon bins (false if the data is not drawn).
 */
//**************************************************************************************************
template <typename T>
bool PlotPainter::MapDrawing(item_state_t& state, T data_ptr, optional<draw_option_t> optionAlias, optional<draw_option_t>& alias, const string& optionName, string& projection)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& pad_ptr = padState.pad_ptr;
  auto& drawOption = padState.drawOption;
  auto& dataIndex = padState.dataIndex;
  using data_type = std::decay_t<decltype(data_ptr)>;
  // a 2d histogram drawn as a map: ROOT's projection options select CONT4, which paints in projected coordinates, so data and frame
  // fit together only when they cover the same range (data drawn SAME is projected over its own range into the frame of the first)
  if constexpr (is_hist_2d<data_type>()) {
    TString upper(drawOption);
    upper.ToUpper();
    // ROOT paints a TH2Poly in 3d only with OpenGL (GLLEGO): LEGO and SURF paint the empty cell array of TH2 instead of the bins
    // (a flat colour map in a 3d frame lands at the wrong place, so there it is not drawn at all)
    if (data_ptr->InheritsFrom(TH2Poly::Class()) && !upper.Contains("GL")) {
      if (dataIndex != 0 && pad_ptr->GetView()) {
        return NotDrawn(state, data_ptr, "TH2Poly {} cannot be drawn in the 3d frame of its pad (ROOT draws polygon bins in 3d only with OpenGL). It is not drawn.", DataName(*data));
      }
      // drawn coloured by the content where ROOT's painter of polygon bins (THistPainter::PaintTH2PolyBins) has no such drawing: in polar
      // coordinates it paints the cell array of TH2 as well (the polygons land unpolarized beside a polar frame); the aliases of boxes,
      // contours, candles and violins would paint nothing (raw options reach ROOT as given)
      const char* reason{};
      if (upper.Contains("LEGO") || upper.Contains("SURF")) {
        reason = "ROOT draws polygon bins in 3d only with OpenGL";
      } else if (IsFlatPolar(drawOption)) {
        reason = "ROOT paints polygon bins only in cartesian coordinates";
      } else if (optionAlias && (upper.Contains("BOX") || upper.Contains("CONT") || upper.Contains("CANDLE") || upper.Contains("VIOLIN"))) {
        reason = "ROOT paints polygon bins only coloured, filled, outlined, as markers or with their values";
      }
      if (reason) {
        const char* scale = (upper.Contains("Z")) ? "Z" : "";
        Warn(state, "Drawing option {} is not available for TH2Poly {} ({}), drawing it as col{}.", optionName, DataName(*data), reason, (*scale) ? "z" : "");
        drawOption = ((dataIndex != 0) ? "SAME COL" : "COL") + string(scale);
        alias = (*scale) ? colz : col;
        upper = drawOption;
      }
    }
    for (const char* keyword : {"AITOFF", "MERCATOR", "SINUSOIDAL", "PARABOLIC", "MOLLWEIDE"}) {
      if (upper.Contains(keyword)) projection = keyword;
    }
  }
  return true;
}

//**************************************************************************************************
/**
 * Prepares the appearances that ROOT has no drawing option for on the copy that is drawn.
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::PrepareDrawnCopy(item_state_t& state, T& data_ptr, optional<draw_option_t> alias)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& pad_ptr = padState.pad_ptr;
  auto& drawOption = padState.drawOption;
  auto& dataIndex = padState.dataIndex;
  using data_type = std::decay_t<decltype(data_ptr)>;
  if constexpr (is_graph_2d<data_type>()) {
    // the points of a 2d graph with errors are drawn with their error bars (as the points of 1d data)
    if ((alias == points || alias == points_col || alias == points_colz) && (data_ptr->InheritsFrom(TGraph2DErrors::Class()) || data_ptr->InheritsFrom(TGraph2DAsymmErrors::Class()))) drawOption += " ERR";
  }
  if constexpr (is_graph_1d<data_type>()) {
    // a polar graph draws its error bars only with E (TGraphPainter::PaintGraphPolar), the other graphs with every points alias
    const bool pointsAlias = alias == points || alias == points_xerr || alias == points_endcaps || alias == points_xerr_endcaps || alias == points_line || alias == points_text || alias == points_arrows;
    if (pointsAlias && data_ptr->InheritsFrom(TGraphPolar::Class())) drawOption += " E";
    if (alias == points || alias == points_endcaps || alias == points_line || alias == points_text || alias == points_arrows) {
      // x errors are only drawn with the _xerr aliases (as for histograms with X0)
      for (double_t* ex : {data_ptr->GetEX(), data_ptr->GetEXlow(), data_ptr->GetEXhigh()}) {  // symmetric or asymmetric errors
        if (ex) std::fill(ex, ex + data_ptr->GetN(), 0.);
      }
    } else if (alias == area && data_ptr->GetN() > 0 && dataIndex != 0) {
      // the data range applies to the points, not to the polygon closed at zero below (its corners would be removed with them);
      // not to the copy that draws the frame, as for all other aliases
      if (!pad_ptr->GetView() && !RemoveGraphPointsOutside(static_cast<TGraph*>(data_ptr), data->GetMinRangeX(), data->GetMaxRangeX(), data->GetMinRangeY(), data->GetMaxRangeY(), true)) {
        logger::warning("The range of {} contains none of its points: all points are drawn.", DataName(*data));
      }
    }
    // (the area of a polar graph is filled on its polar grid, see below)
    if (alias == area && data_ptr->GetN() > 0 && !data_ptr->InheritsFrom(TGraphPolar::Class())) {
      // the area below the points needs them in the order of x: points in another order (a closed contour, a trajectory) would change their shape
      const double_t* x = data_ptr->GetX();
      if (!std::is_sorted(x, x + data_ptr->GetN())) Warn(state, "The points of graph {} are not in the order of x: they are sorted to draw the area below them.", DataName(*data));
      SortGraph(data_ptr);
      // the frame spans the area between the points and zero; the data is the line through the points, with its fill below (see below)
      if (dataIndex == 0) {
        auto* polygon = new TGraph(data_ptr->GetN() + 2);
        polygon->SetName(data_ptr->GetName());
        polygon->SetTitle(data_ptr->GetTitle());
        polygon->SetBit(kCanDelete);  // owned by the pad, as the copy it replaces
        CopyStyle(*data_ptr, *polygon);
        polygon->SetPoint(0, data_ptr->GetPointX(0), 0.);
        for (int32_t i = 0; i < data_ptr->GetN(); ++i) {
          polygon->SetPoint(i + 1, data_ptr->GetPointX(i), data_ptr->GetPointY(i));
        }
        polygon->SetPoint(data_ptr->GetN() + 1, data_ptr->GetPointX(data_ptr->GetN() - 1), 0.);
        MoveRecords(data_ptr, polygon);
        delete data_ptr;
        data_ptr = polygon;
      }
    }
  }
}

//**************************************************************************************************
/**
 * Whether data drawn after the first fits the frame of its pad (false if it is not drawn): a polar graph needs a polar grid,
 * data drawn in 3d a 3d frame and a map projection a frame of the same projection.
 */
//**************************************************************************************************
template <typename T>
bool PlotPainter::FitsFrame(item_state_t& state, T data_ptr, const string& optionName, const string& projection)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& pad_ptr = padState.pad_ptr;
  auto& padProjection = padState.padProjection;
  auto& drawOption = padState.drawOption;
  auto& dataIndex = padState.dataIndex;
  using data_type = std::decay_t<decltype(data_ptr)>;
  // a polar graph is drawn on the polar grid of a first polar graph, other data in a cartesian frame: ROOT paints a polar graph in a
  // cartesian frame with a grid of its own over it, and cartesian data on a polar grid in the coordinates of the grid (the reference
  // function, which the base plots of ratios give every pad, is drawn as before)
  bool isPolarGraph{};
  if constexpr (is_graph_1d<data_type>()) isPolarGraph = data_ptr->InheritsFrom(TGraphPolar::Class());
  const bool isRefFunc = padState.hasRefFunc && dataIndex == 1;
  if (!isRefFunc && isPolarGraph != (padState.polargram != nullptr)) {
    if (isPolarGraph) {
      return NotDrawn(state, data_ptr, "Data {} is a polar graph and needs a polar grid: the data giving the frame of its pad must be a polar graph. It is not drawn.", DataName(*data));
    }
    return NotDrawn(state, data_ptr, "Data {} cannot be drawn on the polar grid of its pad (the data giving the frame of the pad is a polar graph). It is not drawn.", DataName(*data));
  }
  // 1d data in a 3d frame: ROOT paints nothing but a flat frame box around the view
  if constexpr (!is_2d<data_type>() && !is_3d<data_type>()) {
    if (!isRefFunc && pad_ptr->GetView() && !IsView3d(drawOption)) {
      return NotDrawn(state, data_ptr, "Data {} is drawn flat ({}) and cannot be drawn in the 3d frame of its pad (the data giving the frame of the pad is drawn in 3d). It is not drawn.", DataName(*data), optionName);
    }
  }
  // data drawn in 3d needs the 3d frame of a first data drawn in 3d, flat data a flat frame: ROOT paints a 3d view over a flat map
  // (its box over the frame) and a flat drawing in a 3d frame not at all or at the wrong place; likewise a map projection needs a
  // frame of the same projection (flat data in a projected frame, or a map in an unprojected one, is painted in other coordinates)
  if constexpr (is_2d<data_type>() || is_3d<data_type>()) {
    bool drawn3d = is_3d<data_type>() || IsView3d(drawOption);
    if constexpr (is_graph_2d<data_type>()) {
      bool triangles{}, points{};
      Paints3dGraph(drawOption, triangles, points);
      drawn3d |= triangles || points;
    }
    if (drawn3d != (pad_ptr->GetView() != nullptr)) {
      if (drawn3d) {
        return NotDrawn(state, data_ptr, "Data {} is drawn in 3d ({}) and needs a 3d frame: the data giving the frame of the pad drawn in 3d (e.g. lego, surf, triangles or points). It is not drawn.", DataName(*data), optionName);
      }
      return NotDrawn(state, data_ptr, "Data {} is drawn flat ({}) and cannot be drawn in the 3d frame of its pad (the data giving the frame of the pad is drawn in 3d). It is not drawn.", DataName(*data), optionName);
    }
    if constexpr (is_graph_2d<data_type>()) {
      // ROOT interpolates a 2d graph (maps, surfaces, triangles) over the Delaunay triangles of its points: points on one line have none
      bool triangles{}, points{};
      Paints3dGraph(drawOption, triangles, points);
      const int32_t n = data_ptr->GetN();
      const double_t* x = data_ptr->GetX();
      const double_t* y = data_ptr->GetY();
      int32_t other = 1;  // a second point, apart from the first
      while (other < n && x[other] == x[0] && y[other] == y[0])
        ++other;
      bool onLine = true;
      for (int32_t i = other + 1; i < n && onLine; ++i) {
        const double_t ax = x[other] - x[0], ay = y[other] - y[0], bx = x[i] - x[0], by = y[i] - y[0];
        onLine = std::abs(ax * by - ay * bx) <= 1e-12 * std::hypot(ax, ay) * std::hypot(bx, by);
      }
      if (other < n && !points && onLine) {  // (points at one place are painted as one cell)
        Warn(state, "The points of 2d graph {} lie on one line: ROOT finds no triangles to interpolate between, nothing is drawn with drawing option {} (points draw them).", DataName(*data), optionName);
      }
    }
    if (projection != padProjection) {
      auto drawn = [](const string& keyword) { return (keyword.empty()) ? string("without a map projection") : "as a map (" + keyword + ")"; };
      return NotDrawn(state, data_ptr, "Data {} is drawn {} and cannot be drawn in its pad, whose frame is given by data drawn {}. It is not drawn.", DataName(*data), drawn(projection), drawn(padProjection));
    }
  }
  return true;
}

//**************************************************************************************************
/**
 * Sets the colour levels of a map, and those of the frame, whose colour scale is drawn, from the first map of the pad.
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::SetColorLevels(item_state_t& state, T data_ptr)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& padSetup = padState.padSetup;
  auto& axisHist_ptr = padState.axisHist_ptr;
  auto& mapDrawn = padState.mapDrawn;
  using data_type = std::decay_t<decltype(data_ptr)>;
  // colour levels: the frame, whose colour scale is drawn (and from which COL drawn SAME takes its colours), takes those of the first
  // map of the pad (a 2d or 3d histogram, a 2d graph or a 2d function), the one it is made from, also fewer than ROOT's 20, so that the
  // scale shows the levels of the map; levels of later data (e.g. contour lines over a map) are their own, the frame takes them only if they are more
  if constexpr (!is_2d<data_type>() && !is_3d<data_type>()) {
    if (data->GetContours() || data->GetNContours()) ReportIgnored(fmt::format("The contours of {}", DataName(*data)), "only 2d and 3d data has colour levels", true);
  }
  if constexpr (is_2d<data_type>() || is_hist_3d<data_type>()) {
    const bool firstMap = !mapDrawn;
    mapDrawn = true;
    const auto& contours = data->GetContours();
    const int32_t nLevels = contours ? static_cast<int32_t>(contours->size()) : data->GetNContours().value_or(0);
    if (nLevels > 0) {
      if constexpr (!is_graph_2d<data_type>()) {  // a 2d graph gets them when painted (KeepAtEveryPaint)
        if (contours) {
          data_ptr->SetContour(nLevels, contours->data());
        } else {
          data_ptr->SetContour(nLevels);
        }
      }
      if (firstMap || axisHist_ptr->GetContour() < nLevels) {
        if (contours) {
          axisHist_ptr->SetContour(nLevels, contours->data());
        } else {
          axisHist_ptr->SetContour(nLevels);
        }
      }
      if constexpr (is_hist_3d<data_type>()) {
        if (firstMap) {
          // ROOT colours the boxes of a 3d histogram from the whole palette, linearly in the content (THistPainter::PaintH3Box), and only
          // the colour scale from the levels: the pad gets a palette with one colour per level, the one the scale shows for it (TPaletteAxis:
          // level j has colour (j + 0.99) * nColors / nLevels), each repeated 200 times, since a box takes colour nColors * fraction - 1
          // (with fewer copies the boxes would be one level off)
          if (contours) logger::warning("Colour levels of {}: the boxes of a 3d histogram are coloured in {} equal steps, not at the levels given.", DataName(*data), nLevels);
          padSetup += fmt::format(
            " {{ const Int_t n0 = TColor::GetNumberOfColors(), nb = {}, k = 200; std::vector<Int_t> c(nb * k);"
            " for (Int_t i = 0; i < nb * k; ++i) c[i] = TColor::GetColorPalette(Int_t((std::min(nb - 1, (i + 1) / k) + 0.99) * n0 / nb));"
            " gStyle->SetPalette(nb * k, c.data()); }}",
            nLevels);
        }
      }
    }
  }
}

//**************************************************************************************************
/**
 * Draws an interpreter command into the current pad, run at every paint.
 */
//**************************************************************************************************
void PlotPainter::DrawExec(const string& name, const string& command)
{
  TExec* exec = new TExec(name.data(), command.data());
  exec->SetBit(kCanDelete);
  exec->Draw();
}

//**************************************************************************************************
/**
 * The histogram whose statistics box is drawn (the drawn one, or the one a graph was converted from; null for other data),
 * with its under- and overflow cleared unless they are shown.
 */
//**************************************************************************************************
template <typename T>
TH1* PlotPainter::StatsHistogram(item_state_t& state, T data_ptr, bool& showStats)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& drawOption = padState.drawOption;
  using data_type = std::decay_t<decltype(data_ptr)>;
  TH1* statsHist{nullptr};  // the drawn histogram, or the one a graph was converted from
  if constexpr (is_hist<data_type>()) {
    statsHist = data_ptr;
  } else if constexpr (is_graph_1d<data_type>()) {
    if (auto source = mSourceHists.find(data_ptr); source != mSourceHists.end()) {
      statsHist = source->second.get();
    }
  }
  if (statsHist) {
    statsHist->SetStats(false);  // also removes a stats box stored with the input, which shows the numbers of the input instead of the drawn histogram
    showStats = data->GetStatsFormat() && (!data->GetStatsFormat()->empty() || data->GetStatsTitle());
    if constexpr (is_hist<data_type>()) {
      if (showStats && str_starts_with(drawOption, "SAME")) drawOption.insert(4, "S");  // ROOT fills a stats box only with SAMES, not with SAME
    }
    if (!(data->GetShowOverflowBins() && *data->GetShowOverflowBins())) {
      // TH2Poly keeps its bins outside the cell array of TH1, whose loop over the global cells would zero the real bins;
      // its overflow regions are never drawn anyway
      bool isPoly{false};
      if constexpr (is_hist_2d<data_type>()) isPoly = data_ptr->InheritsFrom(TH2Poly::Class());
      if (statsHist->GetDimension() == 1) mFlowContents[statsHist] = {statsHist->GetBinContent(0), statsHist->GetBinContent(statsHist->GetNbinsX() + 1)};
      if (!isPoly) statsHist->ClearUnderflowAndOverflow();
    }
  } else if (data->GetStatsFormat()) {
    logger::warning("Statistics boxes are available only for histograms, not for {}.", DataName(*data));
  }
  return statsHist;
}

//**************************************************************************************************
/**
 * Names the drawn data <number>:<name>[<request>]:<data source>[<projection>] (AddPoints data <number>:<name in messages>),
 * and the histogram of its statistics box alike.
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::NameDrawnData(item_state_t& state, T data_ptr, TH1* statsHist)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& hasRefFunc = padState.hasRefFunc;
  auto& dataIndex = padState.dataIndex;
  using data_type = std::decay_t<decltype(data_ptr)>;
  // named <number>:<name>[<request>]:<data source>[<projection>], AddPoints data <number>:<name in messages>
  const auto& projInfo = data->GetProjInfo();
  const string inputName = (is_user_defined(data->GetDataSource())) ? DataName(*data) : data->GetName() + data->GetDataInfo().GetNameSuffix() + ":" + data->GetDataSource() + ((projInfo) ? projInfo->GetNameSuffix() : "");
  data_ptr->SetName((std::to_string(dataIndex - hasRefFunc) + ":" + inputName).data());
  mDataDefinitions[data_ptr] = data;
  if constexpr (!is_hist<data_type>()) {
    if (statsHist) {
      statsHist->SetName(data_ptr->GetName());  // for <name> and the title line of the statistics box
      mDataDefinitions[statsHist] = data;
    }
  }
}

//**************************************************************************************************
/**
 * Adds to the setup of the pad what ROOT forgets between paints: the colour levels of a 2d graph and the ranges of a histogram,
 * which an interactive zoom sets on all histograms of the pad.
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::KeepAtEveryPaint(item_state_t& state, T data_ptr, bool hasRangeX, bool hasRangeY)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& pad_ptr = padState.pad_ptr;
  auto& padSetup = padState.padSetup;
  auto& hasRefFunc = padState.hasRefFunc;
  auto& dataIndex = padState.dataIndex;
  using data_type = std::decay_t<decltype(data_ptr)>;
  if constexpr (is_graph_2d<data_type>()) {
    // ROOT paints a 2d graph through a histogram it makes when painting and does not store with the graph: it gets the colour levels at every paint
    const auto& contours = data->GetContours();
    if (contours ? !contours->empty() : data->GetNContours().value_or(0) > 0) {
      string levels = (contours) ? fmt::format("{}, std::vector<Double_t>{{", contours->size()) : std::to_string(*data->GetNContours());
      if (contours) {
        for (const double_t level : *contours)
          levels += fmt::format("{}, ", level);
        levels += "}.data()";
      }
      DrawExec("levels_" + std::to_string(dataIndex - hasRefFunc),
               fmt::format("if (auto* graph = dynamic_cast<TGraph2D*>(gPad->GetPrimitive({}))) graph->GetHistogram()->SetContour({});", CppQuoted(data_ptr->GetName()), levels));
    }
  }
  if constexpr (is_hist<data_type>()) {
    // an interactive zoom sets its range on all histograms of the pad (and unzooming shows all their bins):
    // the setup of the pad, which runs at every paint, restores the range of the data
    string keepRange;
    if (hasRangeX && !pad_ptr->GetView()) {
      keepRange += fmt::format(" h->GetXaxis()->SetRange({}, {});", data_ptr->GetXaxis()->GetFirst(), data_ptr->GetXaxis()->GetLast());
    }
    if constexpr (is_hist_2d<data_type>() || is_hist_3d<data_type>()) {
      if (hasRangeY && !pad_ptr->GetView()) {
        keepRange += fmt::format(" h->GetYaxis()->SetRange({}, {});", data_ptr->GetYaxis()->GetFirst(), data_ptr->GetYaxis()->GetLast());
      }
    } else {
      if (data->GetMinRangeY()) keepRange += fmt::format(" h->SetMinimum({});", *data->GetMinRangeY());
      if (data->GetMaxRangeY()) keepRange += fmt::format(" h->SetMaximum({});", *data->GetMaxRangeY());
    }
    if (!keepRange.empty()) padSetup += HistCommand(data_ptr->GetName(), keepRange);
  }
}

//**************************************************************************************************
/**
 * Draws the fill below a graph drawn with area, hist_clipped or hist_open_clipped and a fill, whose line or steps are its outline
 * (true if drawn).
 */
//**************************************************************************************************
template <typename T>
bool PlotPainter::DrawFillBelow(item_state_t& state, T data_ptr, optional<draw_option_t> alias)
{
  pad_state_t& padState = state.padState;
  auto& pad_ptr = padState.pad_ptr;
  auto& drawOption = padState.drawOption;
  using data_type = std::decay_t<decltype(data_ptr)>;
  bool hasFillBelow{false};
  if constexpr (is_graph_1d<data_type>()) {
    // the area of a polar graph is the polygon through its points (in their order), filled on the polar grid as ROOT fills it (F)
    const bool isPolar = data_ptr->InheritsFrom(TGraphPolar::Class());
    if (isPolar && alias == area && data_ptr->GetFillStyle() != 0 && data_ptr->GetFillColor() != 0 && data_ptr->GetN() > 0) drawOption += " F";
    if ((alias == area || alias == hist_clipped || alias == hist_open_clipped) && !isPolar && data_ptr->GetFillStyle() != 0 && data_ptr->GetFillColor() != 0 && data_ptr->GetN() > 0) {
      // the polygon closed at zero below the points of area (F alone would close it from the last point to the first, LF would draw its
      // edges down to zero), that of the steps far below the frame (at ROOT's base line once the frame is final): ROOT cuts it at the frame
      vector<double_t> x(data_ptr->GetX(), data_ptr->GetX() + data_ptr->GetN());
      vector<double_t> y(data_ptr->GetY(), data_ptr->GetY() + data_ptr->GetN());
      if (alias != hist_clipped) {  // the steps of hist_clipped already go down there at the outer edges
        const double_t base = (alias == area) ? 0. : ClippedBase(data_ptr, pad_ptr->GetLogy());
        x.insert(x.begin(), x.front());
        y.insert(y.begin(), base);
        x.push_back(x.back());
        y.push_back(base);
      }
      auto* polygon = new TGraph(static_cast<int32_t>(x.size()), x.data(), y.data());
      polygon->SetName((string("fill_") + data_ptr->GetName()).data());  // not "<number>:...", so legend rows refer to the line or steps
      data_ptr->TAttLine::Copy(*polygon);
      data_ptr->TAttFill::Copy(*polygon);
      polygon->SetEditable(false);
      polygon->SetBit(kCanDelete);
      polygon->Draw("SAME F");
      hasFillBelow = true;
    }
  }
  return hasFillBelow;
}

//**************************************************************************************************
/**
 * Widens the colour range of the frame to 2d data drawn on top, at each end without a z range set by the user.
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::ExtendColorRange(item_state_t& state, T data_ptr)
{
  pad_state_t& padState = state.padState;
  auto& padDefaults = padState.padDefaults;
  auto& pad = padState.pad;
  auto& pad_ptr = padState.pad_ptr;
  auto& axisHist_ptr = padState.axisHist_ptr;
  auto& storedRangeZ = padState.storedRangeZ;
  using data_type = std::decay_t<decltype(data_ptr)>;
  // ROOT maps the colours of 2d data drawn on top with the range of the frame, which also draws the colour axis:
  // at each end without a z range set by the user, that range covers all 2d data of the pad (not only the data the frame is made of)
  if constexpr (is_hist_2d<data_type>() || is_graph_2d<data_type>() || is_func_2d<data_type>()) {
    const optional<double_t> userMinZ = MinRange(pad, padDefaults, 'Z');
    const optional<double_t> userMaxZ = MaxRange(pad, padDefaults, 'Z');
    bool isEmpty{};
    if constexpr (is_graph_2d<data_type>()) isEmpty = data_ptr->GetN() == 0;  // not drawn (and ROOT reads its first point)
    if (!(userMinZ && userMaxZ) && !isEmpty && axisHist_ptr->GetDimension() == 2 && !pad_ptr->GetView()) {
      double_t minimum{}, maximum{};
      if constexpr (is_hist_2d<data_type>()) {
        minimum = data_ptr->GetMinimum();
        maximum = data_ptr->GetMaximum();
      } else if constexpr (is_func_2d<data_type>()) {
        const TH1* samples = data_ptr->GetHistogram();  // the values ROOT paints
        minimum = samples->GetMinimum();
        maximum = samples->GetMaximum();
      } else {
        minimum = data_ptr->GetZmin();
        maximum = data_ptr->GetZmax();
      }
      if (!userMaxZ && !storedRangeZ.second && maximum > axisHist_ptr->GetMaximum()) axisHist_ptr->SetMaximum(maximum);
      if (!userMinZ && !storedRangeZ.first && !pad_ptr->GetLogz() && minimum < axisHist_ptr->GetMinimum()) axisHist_ptr->SetMinimum(minimum);
    }
  }
}

//**************************************************************************************************
/**
 * Draws the data into its pad (false if it is not drawn).
 */
//**************************************************************************************************
template <typename T>
bool PlotPainter::PaintData(item_state_t& state, T data_ptr, optional<draw_option_t> alias, bool projected)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& pad_ptr = padState.pad_ptr;
  auto& hasRefFunc = padState.hasRefFunc;
  auto& drawOption = padState.drawOption;
  auto& dataIndex = padState.dataIndex;
  using data_type = std::decay_t<decltype(data_ptr)>;
  if constexpr (is_graph_2d<data_type>()) {
    // the points are painted from an empty histogram of the graph, unless it already has one: then its contents (interpolated e.g.
    // by the SetMinimum of ExtendColorRange) are painted as well, as colours behind PCOL: the contents are cleared
    bool triangles{}, points{};
    Paints3dGraph(drawOption, triangles, points);
    if (points && !triangles) data_ptr->GetHistogram()->Reset("ICE");  // not its functions: they hold the triangulation
    // painted as triangles or points, a 2d graph fills the pad behind the 3d box with the frame fill colour (TView3D::PadRange), also
    // drawn after other data: everything painted before it would be covered
    if (triangles || points) pad_ptr->SetFrameFillColor(0);
  }
  if (projected) {
    // ROOT projects the range of a map only when it is painted without SAME (THistPainter::RecalculateRange): drawn SAME, a map
    // that does not cover the whole sphere is painted over its unprojected range into the projected frame (too small, the frame
    // showing around it). Added to the pad without SAME (Draw would clear the pad), it takes the projected range of the frame.
    TString option(drawOption);
    option.ReplaceAll("SAMES", "").ReplaceAll("SAME", "");
    data_ptr->SetBit(TH1::kNoTitle);
    data_ptr->AppendPad(option.Data());
  } else if constexpr (is_graph_1d<data_type>() || is_graph_2d<data_type>()) {
    // ROOT reports an empty graph as an error at every paint
    if (data_ptr->GetN() == 0 && mSourceHists.count(data_ptr)) {
      // a histogram without filled bins drawn as a graph: nothing to paint, but its legend row and statistics box, as drawn as histogram
      mNotPainted[{pad_ptr, static_cast<uint16_t>(dataIndex - hasRefFunc)}] = {data_ptr, drawOption};
      mUndrawn.emplace_back(data_ptr);
    } else if (data_ptr->GetN() == 0) {
      // no legend row and no statistics box either, as for other data that is not drawn (TH2Poly in 3d)
      return NotDrawn(state, data_ptr, "Graph {} has no points: it is not drawn.", DataName(*data));
    } else {
      if constexpr (is_graph_1d<data_type>()) {
        // a graph with several sets of y errors draws them as the parts of the option after ';' say, one per set, the first part being
        // the graph itself (TGraphPainter::PaintGraphMultiErrors): an alias gives each set the error style it gives other graphs
        auto* multi = dynamic_cast<TGraphMultiErrors*>(data_ptr);
        if (multi && multi->GetNYErrors() > 0 && alias && drawOption.find(';') == string::npos) {
          string global, errors;
          for (char c : drawOption) {
            const bool errorStyle = (c >= '2' && c <= '5');                                     // boxes and bands
            const bool both = std::string_view("XxZz[]|> ").find(c) != std::string_view::npos;  // no errors, no end lines, brackets, arrows
            if (!errorStyle) global += c;
            if (errorStyle || both) errors += c;
          }
          drawOption = global;
          for (int32_t set = 0; set < multi->GetNYErrors(); ++set)
            drawOption += ";" + errors;  // one part per set (with fewer, ROOT takes the first part also for the first set)
        }
      }
      data_ptr->Draw(drawOption.data());
    }
  } else {
    if constexpr (is_hist_1d<data_type>()) {
      // the bands that leave out empty bins (E5, E6) report an error at every paint when no bin in the range is filled but some have
      // errors (Poisson errors of empty bins): they paint nothing then, drawn with E, which leaves the empty bins out as well
      const TAxis* axis = data_ptr->GetXaxis();
      bool filled{}, withErrors{};
      for (int32_t bin = axis->GetFirst(); bin <= axis->GetLast() && !filled; ++bin) {
        filled = (data_ptr->GetBinContent(bin) != 0.);
        withErrors = withErrors || data_ptr->GetBinErrorUp(bin) != 0. || data_ptr->GetBinErrorLow(bin) != 0.;
      }
      static const std::regex emptyBinsBand(R"(E[56])", std::regex::icase);
      if (!filled && withErrors) drawOption = std::regex_replace(drawOption, emptyBinsBand, "E");
    }
    data_ptr->Draw(drawOption.data());
  }
  return true;
}

//**************************************************************************************************
/**
 * Adds the row of the data to the legend it is set for, if it has a label.
 */
//**************************************************************************************************
void PlotPainter::AddLegendRow(item_state_t& state, bool hasFillBelow)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& pad = padState.pad;
  auto& hasRefFunc = padState.hasRefFunc;
  auto& dataIndex = padState.dataIndex;
  // in case a label was specified for the data, add it to corresponding legend
  const auto& legendBoxVector = pad.GetLegendBoxes();
  if (legendBoxVector.size() && data->GetLegendLabel() && !data->GetLegendLabel()->empty()) {
    // by default place legend entries in first legend
    uint8_t legendID{1u};
    // explicit user choice overrides this
    if (data->GetLegendID()) legendID = *data->GetLegendID();

    if (legendID > 0u && legendID <= legendBoxVector.size()) {
      optional<Plot::Pad::LegendEntry> legendEntry = data->GetLegendEntryIfSet();
      if (hasFillBelow && !(legendEntry && legendEntry->GetSymbolElements())) {  // the row shows the fill, as for hist and area of histograms
        if (!legendEntry) legendEntry.emplace();
        legendEntry->SetSymbolElements("F");
      }
      legendBoxVector[legendID - 1]->AddDataRow(*data->GetLegendLabel(), (dataIndex - hasRefFunc), legendEntry);
    } else {
      logger::warning("The legend set for data {} does not exist in its pad (SetLegend counts the legends added by the plot itself, not those of its base plot).", DataName(*data));
    }
  }
}

//**************************************************************************************************
/**
 * Reports data that cannot be drawn: kept until the plot is done, the next data keeps its number. False, for the caller to return.
 */
//**************************************************************************************************
template <typename T, typename... Args>
bool PlotPainter::NotDrawn(item_state_t& state, T data_ptr, Args&&... args)
{
  logger::warning(std::forward<Args>(args)...);
  mUndrawn.emplace_back(data_ptr);
  ++state.padState.dataIndex;
  state.padState.drawOption = "SAME ";
  return false;
}

//**************************************************************************************************
/**
 * Draws the statistics box of data (statsHist: the drawn histogram, or the one a graph was converted from): made by ROOT when painting,
 * then kept as a plain object of the pad and placed once all data of the pad are drawn (see FinishPad).
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::DrawStatsBox(item_state_t& state, T data_ptr, TH1* statsHist)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& pad_ptr = padState.pad_ptr;
  auto& textFont = padState.textFont;
  auto& textSize = padState.textSize;
  auto& hasRefFunc = padState.hasRefFunc;
  auto& statsBoxes = padState.statsBoxes;
  auto& dataIndex = padState.dataIndex;

  using data_type = std::decay_t<decltype(data_ptr)>;
  // ROOT makes the box when painting a histogram: one drawn as graph is drawn for this paint only
  if constexpr (!is_hist<data_type>()) statsHist->Draw("HIST SAMES");
  // ROOT fills the box with the global setting when painting the histogram: the requested one is set for this paint only
  // (with gPad hidden, since TStyle::SetOptStat would otherwise make all stats boxes of the pad follow the global setting and repaint the pad)
  auto setOptStat = [](auto mode) {
    TVirtualPad::TContext noPad(nullptr);
    gStyle->SetOptStat(mode);
  };
  const Int_t userOptStat = gStyle->GetOptStat();
  setOptStat((*data->GetStatsFormat() + ((data->GetStatsTitle()) ? "n" : "")).data());
  statsHist->SetStats(true);
  pad_ptr->Modified();
  pad_ptr->PaintModified();
  setOptStat(userOptStat);
  if constexpr (!is_hist<data_type>()) pad_ptr->GetListOfPrimitives()->Remove(statsHist);
  // the box becomes a plain object of the pad with fixed content: so it does not depend on the global setting when painted again
  // and is not refilled from another histogram (the web canvas does so for boxes called "stats")
  if (auto* stats = dynamic_cast<TPaveStats*>(statsHist->GetListOfFunctions()->FindObject("stats"))) {
    statsHist->GetListOfFunctions()->Remove(stats);
    stats->SetParent(nullptr);
    statsHist->SetStats(false);
    stats->SetName(("stats_" + std::to_string(dataIndex - hasRefFunc)).data());
    if (const auto& title = data->GetStatsTitle()) {
      string titleText = *title;
      ReplacePlaceholders(titleText, statsHist);
      DropEmptyGroups(titleText);
      static_cast<TText*>(stats->GetListOfLines()->First())->SetTitle(titleText.data());  // instead of the name of the histogram
    }
    // without settings for the box: placed automatically, framed in the line colour of the data
    auto statsBox = (data->GetStatsBox()) ? data->GetStatsBox() : std::make_shared<const Plot::Pad::StatsBox>();
    stats->SetTextFont(statsBox->GetTextFont().value_or(textFont.value_or(43)));
    stats->SetTextSize(statsBox->GetTextSize().value_or(textSize.value_or(24.f)));
    // the text colour and alpha of the box, else those of the pad, as for legends and texts
    stats->SetTextColor(ColorWithAlpha(stats->GetTextColor(), get_first(statsBox->GetTextColor(), padState.textColor), get_first(statsBox->GetTextAlpha(), padState.textAlpha)));
    stats->SetLineColor(data_ptr->GetLineColor());
    stats->SetLineWidth(1);
    stats->SetBorderSize(1);
    stats->SetFillStyle(0);
    ApplyBoxStyle(*statsBox, stats);
    statsBoxes.emplace_back(stats, statsBox);
  } else {
    logger::warning("ROOT did not create a statistics box for {}.", DataName(*data));
  }
}

//**************************************************************************************************
/**
 * Writes the values of 1d data drawn with points_text above its points (above the error bars).
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::DrawPointValues(item_state_t& state, T data_ptr)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& pad_ptr = padState.pad_ptr;
  auto& textFont = padState.textFont;
  auto& textSize = padState.textSize;
  auto& polargram = padState.polargram;

  using data_type = std::decay_t<decltype(data_ptr)>;
  // the values are written above the error bars (ROOT draws the bin contents of a histogram only when its errors are not drawn)
  TLatex label;
  // tilted as the values ROOT writes with TEXTnn (THistPainter::PaintText): from the point upwards, centred above it when upright
  const float_t textAngle = std::clamp(data->GetTextAngle().value_or(0.f), 0.f, 90.f);
  label.SetTextAngle(textAngle);
  label.SetTextAlign((textAngle == 0.f) ? 21 : ((textAngle == 90.f) ? 12 : 11));
  label.SetTextColor(data_ptr->GetMarkerColor());
  if (textFont) label.SetTextFont(*textFont);
  if (textSize) label.SetTextSize(*textSize);
  const string format = "%" + data->GetTextFormat().value_or("g");
  // a small gap between the end of the error bar and the value, so the text does not sit on the bar
  const double_t gapY = 0.015 * (pad_ptr->GetUymax() - pad_ptr->GetUymin());
  auto drawLabel = [&](double_t x, double_t y, double_t value) {
    const bool logY = pad_ptr->GetLogy();
    if (!logY || y > 0.) y = FromPad(ToPad(y, logY) + gapY, logY);
    label.DrawLatex(x, y, TString::Format(format.data(), value).Data());
  };
  optional<std::pair<double_t, double_t>> highest;  // the top of the highest bin with a value, and that value
  // only drawn points get a value: the labels, unlike the markers, are not clipped at the frame
  const double_t frameMinX = FromPad(pad_ptr->GetUxmin(), pad_ptr->GetLogx());
  const double_t frameMaxX = FromPad(pad_ptr->GetUxmax(), pad_ptr->GetLogx());
  const double_t frameMinY = FromPad(pad_ptr->GetUymin(), pad_ptr->GetLogy());
  const double_t frameMaxY = FromPad(pad_ptr->GetUymax(), pad_ptr->GetLogy());
  auto inFrame = [&](double_t x, double_t y) { return x >= frameMinX && x <= frameMaxX && y >= frameMinY && y <= frameMaxY; };
  if constexpr (is_hist_1d<data_type>()) {
    // the drawn bins (data range, cut at the frame) and the y range of the data (its minimum and maximum)
    const double_t minY = (data_ptr->GetMinimumStored() != -1111) ? data_ptr->GetMinimumStored() : -std::numeric_limits<double_t>::infinity();
    const double_t maxY = (data_ptr->GetMaximumStored() != -1111) ? data_ptr->GetMaximumStored() : std::numeric_limits<double_t>::infinity();
    for (int32_t bin = data_ptr->GetXaxis()->GetFirst(); bin <= data_ptr->GetXaxis()->GetLast(); ++bin) {
      const double_t content = data_ptr->GetBinContent(bin);
      if ((content == 0. && data_ptr->GetBinError(bin) == 0.) || content < minY || content > maxY || !inFrame(data_ptr->GetBinCenter(bin), content)) continue;
      drawLabel(data_ptr->GetBinCenter(bin), content + data_ptr->GetBinError(bin), content);
      if (!highest || content + data_ptr->GetBinError(bin) > highest->first) highest = {content + data_ptr->GetBinError(bin), content};
    }
    // ROOT's margin above a histogram is smaller than a line of text: the frame leaves room for the highest value (AddAxisRoom),
    // which is the gap, the text as it is written (tilted) and the gap again
    if (highest && !polargram) {
      label.SetTitle(TString::Format(format.data(), highest->second).Data());
      uint32_t width{}, height{};
      label.GetBoundingBox(width, height, true);
      const double_t frameHeight = pad_ptr->GetWh() * pad_ptr->GetAbsHNDC() * (1. - pad_ptr->GetTopMargin() - pad_ptr->GetBottomMargin());
      if (frameHeight > 0.) padState.valuesRoom = std::max(padState.valuesRoom.value_or(0.), std::min(2 * 0.015 + height / frameHeight, 0.5));
    }
  } else if constexpr (is_graph_1d<data_type>()) {
    if (polargram && data_ptr->InheritsFrom(TGraphPolar::Class())) {
      // the points where TGraphPainter::PaintGraphPolar puts them: the radial range from the centre to the edge of the grid, the
      // range of angles over a full turn, the points beyond the edge not drawn
      const double_t unit = (polargram->IsDegree()) ? 180. / TMath::Pi() : ((polargram->IsGrad()) ? 100. / TMath::Pi() : 1.);
      const double_t radialRange = polargram->GetRMax() - polargram->GetRMin();
      const double_t turn = (polargram->GetTMax() - polargram->GetTMin()) / TMath::TwoPi();
      for (int32_t i = 0; i < data_ptr->GetN(); ++i) {
        const double_t radius = (data_ptr->GetPointY(i) - polargram->GetRMin()) / radialRange;
        if (!(radius >= 0. && radius <= 1.)) continue;
        const double_t angle = unit * (data_ptr->GetPointX(i) - polargram->GetTMin()) / turn;
        drawLabel(radius * std::cos(angle), radius * std::sin(angle), data_ptr->GetPointY(i));
      }
    } else {
      // points outside the data range are removed already
      for (int32_t i = 0; i < data_ptr->GetN(); ++i) {
        if (!inFrame(data_ptr->GetPointX(i), data_ptr->GetPointY(i))) continue;
        drawLabel(data_ptr->GetPointX(i), data_ptr->GetPointY(i) + std::max(data_ptr->GetErrorYhigh(i), 0.), data_ptr->GetPointY(i));  // -1 for graphs without errors
      }
    }
  }
}

//**************************************************************************************************
/**
 * Applies the ranges of the data (in a 3d view those of the axes of the frame); a TH2Poly is replaced by the copy of its bins in range.
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::DataRanges(item_state_t& state, T& data_ptr, optional<draw_option_t> alias, bool projected)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  const bool hasRangeX = data->GetMinRangeX() || data->GetMaxRangeX();
  const bool hasRangeY = data->GetMinRangeY() || data->GetMaxRangeY();
  auto& pad_ptr = padState.pad_ptr;
  auto& frameSource = padState.frameSource;
  auto& axisHist_ptr = padState.axisHist_ptr;
  auto& drawOption = padState.drawOption;
  auto& dataIndex = padState.dataIndex;
  auto& frameFuncRange = padState.frameFuncRange;

  using data_type = std::decay_t<decltype(data_ptr)>;

  double_t xmin = 0, xmax = 0, ymin = 0, ymax = 0;
  pad_ptr->GetRangeAxis(xmin, ymin, xmax, ymax);
  xmin = FromPad(xmin, pad_ptr->GetLogx());
  xmax = FromPad(xmax, pad_ptr->GetLogx());
  ymin = FromPad(ymin, pad_ptr->GetLogy());
  ymax = FromPad(ymax, pad_ptr->GetLogy());
  if (auto view = pad_ptr->GetView()) {
    // for 3d view ignore individual data ranges and always let it coincide with the axes: the ranges of the frame's axes, since the
    // view holds the coordinates it paints in (-1 to 1 in polar, cylindrical and spherical systems, logarithms on a log scale)
    if (!is_func<data_type>() && dataIndex != 0 && (hasRangeX || hasRangeY)) {  // a function: the range it is defined over
      Warn(state, "The range of {} does not apply in a 3d view, which shows the range of its frame: set the range on the pad instead.", DataName(*data));
    }
    double_t minArr[3];
    double_t maxArr[3];
    view->GetRange(minArr, maxArr);
    const TAxis* frameX = axisHist_ptr->GetXaxis();
    const TAxis* frameY = axisHist_ptr->GetYaxis();
    xmin = frameX->GetBinLowEdge(frameX->GetFirst());
    xmax = frameX->GetBinUpEdge(frameX->GetLast());
    ymin = frameY->GetBinLowEdge(frameY->GetFirst());
    ymax = frameY->GetBinUpEdge(frameY->GetLast());
    data_ptr->SetMinimum(axisHist_ptr->GetMinimum());
    data_ptr->SetMaximum(axisHist_ptr->GetMaximum());
    if constexpr (is_hist_3d<data_type>()) {
      data_ptr->GetZaxis()->SetRangeUser(minArr[2], maxArr[2]);
    }
    if constexpr (is_func_3d<data_type>()) {
      // a 3d function is painted over its own range: that of the frame, which on a log axis starts at its first positive bin edge
      const TAxis* frameZ = axisHist_ptr->GetZaxis();
      data_ptr->SetRange(xmin, ymin, frameZ->GetBinLowEdge(frameZ->GetFirst()), xmax, ymax, frameZ->GetBinUpEdge(frameZ->GetLast()));
    }
  }
  if constexpr (is_hist_1d<data_type>()) {
    // ROOT draws the bars and fill areas of a histogram from its own minimum, also in an existing frame: start them at the lower edge of the frame
    if (!pad_ptr->GetView()) data_ptr->SetMinimum((TString(drawOption).Contains("HBAR", TString::kIgnoreCase)) ? xmin : ymin);
  }
  bool cutXAtFrame = true;
  bool cutYAtFrame = (axisHist_ptr->GetDimension() > 1);  // the y axis of a 1d frame has no bins
  if constexpr (is_hist_2d<data_type>()) {
    // candles and violins show the distribution of the contents along one axis: cutting it would change their statistics
    TString options(drawOption);
    options.ToUpper();
    if (options.Contains("CANDLE") || options.Contains("VIOLIN")) {
      ((options.Contains("CANDLEY") || options.Contains("VIOLINY")) ? cutXAtFrame : cutYAtFrame) = false;
    }
  }
  if constexpr (is_func_2d<data_type>()) {
    auto [rangeMinX, rangeMaxX] = FuncRange(state, 'x', xmin, xmax, data_ptr->GetXmin(), data_ptr->GetXmax(), data->GetMinRangeX(), data->GetMaxRangeX());
    auto [rangeMinY, rangeMaxY] = FuncRange(state, 'y', ymin, ymax, data_ptr->GetYmin(), data_ptr->GetYmax(), data->GetMinRangeY(), data->GetMaxRangeY());
    if (frameFuncRange && data.get() == frameSource) std::tie(rangeMinX, rangeMaxX, rangeMinY, rangeMaxY) = std::tuple_cat(*frameFuncRange);
    data_ptr->SetRange(rangeMinX, rangeMinY, rangeMaxX, rangeMaxY);
  } else if constexpr (is_func_1d<data_type>()) {
    auto [rangeMin, rangeMax] = FuncRange(state, 'x', xmin, xmax, data_ptr->GetXmin(), data_ptr->GetXmax(), data->GetMinRangeX(), data->GetMaxRangeX());
    if (frameFuncRange && data.get() == frameSource) {
      std::tie(rangeMin, rangeMax) = std::make_pair((*frameFuncRange)[0], (*frameFuncRange)[1]);
    } else {
      std::tie(rangeMin, rangeMax) = FiniteRange(state, data_ptr, rangeMin, rangeMax, false);
    }
    data_ptr->SetRange(rangeMin, rangeMax);
  } else if constexpr (is_graph_1d<data_type>()) {
    // (histograms converted for a clipped alias got the x range of the data as bins before, the y range does not apply to them)
    const bool isClippedHist = (alias == hist_clipped || alias == hist_open_clipped || alias == curve_clipped) && mSourceHists.count(data_ptr);
    if (!pad_ptr->GetView() && !isClippedHist && alias != area &&
        !RemoveGraphPointsOutside(static_cast<TGraph*>(data_ptr), data->GetMinRangeX(), data->GetMaxRangeX(), data->GetMinRangeY(), data->GetMaxRangeY(), true)) {
      logger::warning("The range of {} contains none of its points: all points are drawn.", DataName(*data));
    }
    if (axisHist_ptr && dataIndex != 0 && !pad_ptr->GetView()) mGraphFrames[data_ptr] = {pad_ptr, axisHist_ptr};
  } else {
    if (projected) {
      TString upper(drawOption);
      upper.ToUpper();
      if (hasRangeX || hasRangeY) logger::warning("The range of {} does not apply to a map projection, which must cover the range of the frame: set the range on the pad instead.", DataName(*data));
      if (upper.Contains("COL")) logger::warning("{}: ROOT paints COL with a map projection twice, unprojected below the projected map. For a colour scale add Z to the projection alone.", DataName(*data));
    }
    if constexpr (is_graph_2d<data_type>()) {
      if (!pad_ptr->GetView()) {
        mGraphFrames[data_ptr] = {pad_ptr, axisHist_ptr};
        // the points inside the data range: ROOT paints a 2d graph through a histogram it makes when painting and does not store, so a
        // range on that one would be lost in the saved canvas
        if (hasRangeX || hasRangeY) {
          auto outside = [&](int32_t i) {
            const double_t x = data_ptr->GetX()[i];
            const double_t y = data_ptr->GetY()[i];
            return (data->GetMinRangeX() && x < *data->GetMinRangeX()) || (data->GetMaxRangeX() && x > *data->GetMaxRangeX()) || (data->GetMinRangeY() && y < *data->GetMinRangeY()) ||
                   (data->GetMaxRangeY() && y > *data->GetMaxRangeY());
          };
          int32_t nInside{};
          for (int32_t i = 0; i < data_ptr->GetN(); ++i) {
            if (!outside(i)) ++nInside;
          }
          if (nInside == 0) {
            logger::warning("The range of {} contains none of its points: all points are drawn.", DataName(*data));
          } else {
            for (int32_t i = data_ptr->GetN() - 1; i >= 0; --i) {  // from the back, so that the indices of the remaining points stay valid
              if (outside(i)) RemoveGraphPoint(data_ptr, i);
            }
          }
        }
      }
    }
    if (!pad_ptr->GetView() || projected) {
      if (hasRangeX && !projected && !is_graph_2d<data_type>() && !SetBinRange(data_ptr->GetXaxis(), data->GetMinRangeX(), data->GetMaxRangeX())) {
        logger::warning("The x range of {} contains none of its bins: all bins are drawn.", DataName(*data));
      }
      if (cutXAtFrame) LimitToFrame(data_ptr->GetXaxis(), axisHist_ptr->GetXaxis());
    }
    if constexpr (is_hist_1d<data_type>()) {
      // the y axis of a 1d histogram has no bins: as for the frame, its range is the minimum and maximum (ROOT uses them e.g. as baseline of bars)
      if (data->GetMinRangeY()) data_ptr->SetMinimum(*data->GetMinRangeY());
      if (data->GetMaxRangeY()) data_ptr->SetMaximum(*data->GetMaxRangeY());
    }
  }
  if constexpr (is_func<data_type>()) {
    if (data->GetNpx()) data_ptr->SetNpx(*data->GetNpx());
    if constexpr (is_func_2d<data_type>() || is_func_3d<data_type>()) {
      if (data->GetNpy()) data_ptr->SetNpy(*data->GetNpy());
    } else if (data->GetNpy()) {
      Warn(state, "The number of points along y of SetNpx applies only to 2d and 3d functions, not to {}.", DataName(*data));
    }
  } else if (data->GetNpx() && !state.sampledRatio) {
    logger::warning("SetNpx applies only to functions, not to {}.", DataName(*data));
  }
  if constexpr (is_hist_2d<data_type>() || is_hist_3d<data_type>()) {
    if (!pad_ptr->GetView() || projected) {
      if (hasRangeY && !projected && !SetBinRange(data_ptr->GetYaxis(), data->GetMinRangeY(), data->GetMaxRangeY())) {
        logger::warning("The y range of {} contains none of its bins: all bins are drawn.", DataName(*data));
      }
      if (cutYAtFrame) LimitToFrame(data_ptr->GetYaxis(), axisHist_ptr->GetYaxis());
    }
    if constexpr (std::is_same_v<data_type, TH2*>) {
      // a TH2Poly draws and sums all its polygons whatever the axis ranges: a copy keeps those with their centre inside the ranges
      auto* poly = dynamic_cast<TH2Poly*>(data_ptr);
      if (poly && !projected && (hasRangeX || hasRangeY)) {
        const TAxis* x = poly->GetXaxis();
        const TAxis* y = poly->GetYaxis();
        const double_t xMin = x->GetBinLowEdge(x->GetFirst()), xMax = x->GetBinUpEdge(x->GetLast());
        const double_t yMin = y->GetBinLowEdge(y->GetFirst()), yMax = y->GetBinUpEdge(y->GetLast());
        auto* kept = new TH2Poly(poly->GetName(), poly->GetTitle(), x->GetXmin(), x->GetXmax(), y->GetXmin(), y->GetXmax());
        kept->SetDirectory(nullptr);
        kept->Sumw2();
        for (TObject* obj : *poly->GetBins()) {
          auto* polyBin = static_cast<TH2PolyBin*>(obj);
          const double_t cx = 0.5 * (polyBin->GetXMin() + polyBin->GetXMax());
          const double_t cy = 0.5 * (polyBin->GetYMin() + polyBin->GetYMax());
          if (cx < xMin || cx > xMax || cy < yMin || cy > yMax) continue;
          const int32_t bin = kept->AddBin(polyBin->GetPolygon()->Clone());
          kept->SetBinContent(bin, polyBin->GetContent());
          kept->SetBinError(bin, poly->GetBinError(polyBin->GetBinNumber()));
        }
        kept->SetEntries(poly->GetEntries());
        CopyStyle(*poly, *kept);
        for (auto [from, to] : {std::pair{poly->GetXaxis(), kept->GetXaxis()}, std::pair{poly->GetYaxis(), kept->GetYaxis()}, std::pair{poly->GetZaxis(), kept->GetZaxis()}}) {
          from->TAttAxis::Copy(*to);
          to->SetTitle(from->GetTitle());
        }
        kept->GetXaxis()->SetRange(x->GetFirst(), x->GetLast());
        kept->GetYaxis()->SetRange(y->GetFirst(), y->GetLast());
        kept->SetBit(kCanDelete, poly->TestBit(kCanDelete));
        mUndrawn.emplace_back(poly);
        data_ptr = kept;
      }
    }
    if (projected) {
      // ROOT takes the colours of COL drawn SAME from the frame, those of CONT4 from the histogram itself, and CONT4 also paints
      // the x and y axes of the histogram itself when drawn SAME: they get the look and titles of the frame's axes
      data_ptr->SetMinimum(axisHist_ptr->GetMinimum());
      data_ptr->SetMaximum(axisHist_ptr->GetMaximum());
      for (auto [frameAxis, dataAxis] : {std::pair{axisHist_ptr->GetXaxis(), data_ptr->GetXaxis()}, std::pair{axisHist_ptr->GetYaxis(), data_ptr->GetYaxis()}}) {
        frameAxis->TAttAxis::Copy(*dataAxis);
        dataAxis->SetTitle(frameAxis->GetTitle());
      }
    }
  }
}

//**************************************************************************************************
/**
 * Defines the appearance of the data: its own settings, else the defaults of its pad and of pad 0 (the drawing option alias decides which apply).
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::ApplyDataStyle(item_state_t& state, T data_ptr, optional<draw_option_t> alias)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& padDefaults = padState.padDefaults;
  auto& fillDefaults = padState.fillDefaults;
  auto& pad = padState.pad;
  auto& hasRefFunc = padState.hasRefFunc;
  auto& drawOption = padState.drawOption;
  auto& dataIndex = padState.dataIndex;
  auto& usedDefaults = padState.usedDefaults;

  using data_type = std::decay_t<decltype(data_ptr)>;

  if (hasRefFunc && dataIndex == 1) {
    // the reference function is not part of the data: it is a black solid line (unless set) and does not use up entries of the default lists
    data_ptr->SetLineColor(data->GetLineColor().value_or(kBlack).ToIndex());
    if (auto lineAlpha = get_first(data->GetLineAlpha(), pad.GetDefaultLineAlpha(), padDefaults.GetDefaultLineAlpha())) {
      data_ptr->SetLineColor(TColor::GetColorTransparent(data_ptr->GetLineColor(), *lineAlpha));
    }
    data_ptr->SetLineStyle(data->GetLineStyle().value_or(kSolid));
    if (auto lineWidth = get_first(data->GetLineWidth(), pad.GetDefaultLineWidth(), padDefaults.GetDefaultLineWidth())) {
      data_ptr->SetLineWidth(*lineWidth);
    }
  } else {
    // the defaults of the pad apply to what the data does not set, unless the style stored with the input is kept
    const bool keep = data->GetKeepInputStyle();
    auto fromPad = [keep](auto value) { return (keep) ? decltype(value){} : value; };
    // marker, line and fill colours not set for the data take the same entry of the default lists (SetColor sets all three);
    // data that takes any of them moves the next data on to the next entry
    bool tookColor{};
    if (auto markerColor = get_first(data->GetMarkerColor(),
                                     fromPad(pick(usedDefaults.color, pad.GetDefaultMarkerColors())),
                                     fromPad(pick(usedDefaults.color, padDefaults.GetDefaultMarkerColors())))) {
      if (!data->GetMarkerColor()) tookColor = true;
      data_ptr->SetMarkerColor(markerColor->ToIndex());
    }
    if (auto markerAlpha = get_first(data->GetMarkerAlpha(),
                                     fromPad(pad.GetDefaultMarkerAlpha()),
                                     fromPad(padDefaults.GetDefaultMarkerAlpha()))) {
      data_ptr->SetMarkerColor(TColor::GetColorTransparent(data_ptr->GetMarkerColor(), *markerAlpha));
    }
    if (auto markerStyle = get_first(data->GetMarkerStyle(),
                                     fromPad(pick(usedDefaults.markerStyle, pad.GetDefaultMarkerStyles())),
                                     fromPad(pick(usedDefaults.markerStyle, padDefaults.GetDefaultMarkerStyles())))) {
      if (!data->GetMarkerStyle()) usedDefaults.markerStyle++;
      data_ptr->SetMarkerStyle(*markerStyle);
    }
    if (auto markerSize = get_first(data->GetMarkerSize(),
                                    fromPad(pad.GetDefaultMarkerSize()),
                                    fromPad(padDefaults.GetDefaultMarkerSize()))) {
      data_ptr->SetMarkerSize(*markerSize);
    }
    if constexpr (is_hist_1d<data_type>()) {
      if (alias == boxes_nomarkers || alias == band || alias == band_smooth) data_ptr->SetMarkerSize(0.);  // E2, E5 and E6 always draw the markers
    }
    if (auto lineColor = get_first(data->GetLineColor(),
                                   fromPad(pick(usedDefaults.color, pad.GetDefaultLineColors())),
                                   fromPad(pick(usedDefaults.color, padDefaults.GetDefaultLineColors())))) {
      if (!data->GetLineColor()) tookColor = true;
      data_ptr->SetLineColor(lineColor->ToIndex());
    }
    if (auto lineAlpha = get_first(data->GetLineAlpha(),
                                   fromPad(pad.GetDefaultLineAlpha()),
                                   fromPad(padDefaults.GetDefaultLineAlpha()))) {
      data_ptr->SetLineColor(TColor::GetColorTransparent(data_ptr->GetLineColor(), *lineAlpha));
    }
    if (auto lineStyle = get_first(data->GetLineStyle(),
                                   fromPad(pick(usedDefaults.lineStyle, pad.GetDefaultLineStyles())),
                                   fromPad(pick(usedDefaults.lineStyle, padDefaults.GetDefaultLineStyles())))) {
      if (!data->GetLineStyle()) usedDefaults.lineStyle++;
      data_ptr->SetLineStyle(*lineStyle);
    }
    // the cells of a flat polar drawing are outlined with the line width: only a width the data sets itself outlines them (colz has no outlines)
    if (!data->GetLineWidth() && IsFlatPolar(drawOption)) {
      data_ptr->SetLineWidth(0);
      data_ptr->SetLineColor(TColor::GetColorTransparent(data_ptr->GetLineColor(), 0.f));  // pdf draws width 0 as a hairline
    } else if (is_2d<data_type>() && !data->GetLineWidth() && !keep && TString(drawOption).Contains("ARR", TString::kIgnoreCase)) {
      // ROOT outlines every arrow of ARR (fixed head size) with the line width: the wide default lines of the pad make blobs that hide a map below
      data_ptr->SetLineWidth(1);
    } else if (!data->GetLineWidth() && !keep && (is_3d<data_type>() || (is_2d<data_type>() && IsView3d(drawOption)))) {
      // ROOT outlines every box, bar, surface cell and triangle of a 3d view with the line width: the wide default lines of the pad
      // darken the view and hide the colours of small boxes, so the edges are thin unless the data sets a width (iso surfaces have no edges)
      data_ptr->SetLineWidth(1);
    } else if (auto lineWidth = get_first(data->GetLineWidth(),
                                          fromPad(pad.GetDefaultLineWidth()),
                                          fromPad(padDefaults.GetDefaultLineWidth()))) {
      data_ptr->SetLineWidth(*lineWidth);
    }
    // an input without a visible fill (ROOT's default fill colour 0 with a solid style) keeps none when the style is kept and the data
    // sets a fill colour (SetColor sets all three) but no fill style, for drawing options that draw no area (points, lines): their
    // fill would otherwise show (as the area of a graph drawn with a line); options that fill (band, area, hist, ...) keep it
    const bool keptWithoutFill = keep && !data->GetFillStyle() && data_ptr->GetFillColor() == 0 && alias && !aliasesFilling.count(*alias);
    if (auto fillColor = get_first(data->GetFillColor(),
                                   fromPad(pick(usedDefaults.color, pad.GetDefaultFillColors())),
                                   fromPad(pick(usedDefaults.color, fillDefaults(pad, *data))))) {
      if (!data->GetFillColor()) tookColor = true;
      data_ptr->SetFillColor(fillColor->ToIndex());
    }
    if (tookColor) usedDefaults.color++;
    if constexpr (is_func_3d<data_type>()) {
      // ROOT paints the surface f = 0 of a 3d function with flat faces in the fill colour (whatever the fill style) and its mesh in the
      // line colour: without a fill colour of its own, white faces with the mesh in the data's colour (as ROOT's default), not a silhouette
      // (before the alpha, which applies to them too)
      if (!data->GetFillColor() && !keep) data_ptr->SetFillColor(kWhite);
    }
    if (auto fillAlpha = get_first(data->GetFillAlpha(),
                                   fromPad(pad.GetDefaultFillAlpha()),
                                   fromPad(padDefaults.GetDefaultFillAlpha()))) {
      data_ptr->SetFillColor(TColor::GetColorTransparent(data_ptr->GetFillColor(), *fillAlpha));
    }
    if (auto fillStyle = get_first(data->GetFillStyle(),
                                   fromPad(pick(usedDefaults.fillStyle, pad.GetDefaultFillStyles())),
                                   fromPad(pick(usedDefaults.fillStyle, padDefaults.GetDefaultFillStyles())))) {
      if (!data->GetFillStyle()) usedDefaults.fillStyle++;
      data_ptr->SetFillStyle(*fillStyle);
    }
    if (keptWithoutFill) data_ptr->SetFillStyle(0);
    if constexpr (is_hist_1d<data_type>() || is_func_1d<data_type>()) {
      if (alias == line || alias == curve) data_ptr->SetFillStyle(0);  // HIST L and HIST C would also fill the histogram, L and C the area below a function
    }
    if constexpr (is_hist_2d<data_type>()) {
      // ROOT paints polygon bins filled, outlined or as markers (L, F, P) with the line, fill and marker of each polygon, not of the
      // histogram (THistPainter::PaintTH2PolyBins): the polygons of the copy drawn take the look of the data (the outlines over colour
      // levels, COL L, stay ROOT's thin ones: the legend shows no line there)
      auto* poly = dynamic_cast<TH2Poly*>(data_ptr);
      if (poly && !keep && !str_contains(str_upper(drawOption), "COL")) {
        for (auto* obj : *poly->GetBins()) {
          TObject* polygon = static_cast<TH2PolyBin*>(obj)->GetPolygon();
          if (auto* graph = dynamic_cast<TGraph*>(polygon)) {
            CopyStyle(*poly, *graph);
          } else if (auto* multiGraph = dynamic_cast<TMultiGraph*>(polygon); multiGraph && multiGraph->GetListOfGraphs()) {
            for (auto* part : *multiGraph->GetListOfGraphs()) {
              CopyStyle(*poly, *static_cast<TGraph*>(part));
            }
          }
        }
      }
    }
  }
}

//**************************************************************************************************
/**
 * Draws the frame of the pad (data 0: a copy of the data that gives it, drawn as its first item) and applies the axis settings to it.
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::SetUpFrame(item_state_t& state, T data_ptr, const string& polarGridOption)
{
  pad_state_t& padState = state.padState;
  auto& pad = padState.pad;
  auto& padID = padState.padID;
  auto& pad_ptr = padState.pad_ptr;
  auto& axisHist_ptr = padState.axisHist_ptr;
  auto& polarFrame = padState.polarFrame;
  auto& polargram = padState.polargram;
  auto& contentFrame = padState.contentFrame;
  auto& hbarFrame = padState.hbarFrame;
  auto& drawOption = padState.drawOption;
  using data_type = std::decay_t<decltype(data_ptr)>;
  if constexpr (is_func_1d<data_type>() || is_func_2d<data_type>()) FrameOfFunction(state, data_ptr);
  // points with a positive value (x, y, value; for 1d graphs the ends of the x error bars and the value), needed for a log scale:
  // graphs keep them, since their axis frame is an empty histogram (and drawing it below deletes the graph); the smallest value
  // shown in the frame's ranges is taken once those are set
  optional<vector<array<double_t, 3>>> graphPositivePoints;
  // the same for the x axis of 1d graphs, from the lower ends of the error bars (from the points where those are not positive)
  optional<double_t> graphPositiveMinimumX;
  // the range of the points of a 2d graph in z, including their errors, and the minimum and maximum stored with it (read here: drawing
  // the frame below deletes the graph)
  std::pair<double_t, double_t> graphRangeZ{};
  std::pair<double_t, double_t> graphStoredZ{-1111., -1111.};
  if constexpr (is_graph_2d<data_type>()) {
    if (data_ptr->GetN() > 0) graphRangeZ = {data_ptr->GetZminE(), data_ptr->GetZmaxE()};  // ROOT reads the first point of an empty graph
    graphStoredZ = {data_ptr->GetMinimum(), data_ptr->GetMaximum()};
  }
  // the bins of a TH2Poly with a positive content (x and y ranges, content), needed for a log scale as well (read here: a pad range
  // widening its frame makes that a histogram of its search grid)
  optional<vector<array<double_t, 5>>> polyPositiveBins;
  if constexpr (is_hist_2d<data_type>()) {
    if (auto* poly = dynamic_cast<TH2Poly*>(data_ptr)) {
      polyPositiveBins.emplace();
      for (TObject* obj : *poly->GetBins()) {
        auto* bin = static_cast<TH2PolyBin*>(obj);  // (its getters are not const)
        if (bin->GetContent() > 0.) polyPositiveBins->push_back({bin->GetXMin(), bin->GetXMax(), bin->GetYMin(), bin->GetYMax(), bin->GetContent()});
      }
    }
  }
  if constexpr (is_graph_1d<data_type>() || is_graph_2d<data_type>()) {
    graphPositivePoints.emplace();
    if constexpr (is_graph_1d<data_type>()) graphPositiveMinimumX = std::numeric_limits<double_t>::infinity();
    for (int32_t i = 0; i < data_ptr->GetN(); ++i) {
      if constexpr (is_graph_1d<data_type>()) {
        const double_t value = data_ptr->GetPointY(i);
        const double_t x = data_ptr->GetPointX(i);
        const double_t xLow = x - std::max(data_ptr->GetErrorXlow(i), 0.);  // -1 for graphs without errors
        if (xLow > 0.) {
          graphPositiveMinimumX = std::min(*graphPositiveMinimumX, xLow);
        } else if (x > 0.) {
          graphPositiveMinimumX = std::min(*graphPositiveMinimumX, x);
        }
        if (value > 0.) graphPositivePoints->push_back({xLow, x + std::max(data_ptr->GetErrorXhigh(i), 0.), value});
      } else {
        if (const double_t value = data_ptr->GetZ()[i]; value > 0.) graphPositivePoints->push_back({data_ptr->GetX()[i], data_ptr->GetY()[i], value});
      }
    }
  }
  if constexpr (is_2d<data_type>()) polarFrame = IsFlatPolar(drawOption);
  if (polarFrame) {
    MakePolarFrame(state);
    mPolarMaps.insert(padState.pad_ptr);
  }
  MakePolargram(state, data_ptr, polarGridOption);
  if constexpr (is_hist_3d<data_type>()) {
    // the colour boxes of a TH3 fill the pad behind the 3d box with the frame fill colour (TView3D::PadRange), but in the colour
    // last used for the colour scale when that colour is not 0 (walls in the colour of the palette maximum)
    if (IsColorBoxes3d(drawOption)) pad_ptr->SetFrameFillColor(0);
  }
  if constexpr (is_func_1d<data_type>()) SpanConstantFunction(state, data_ptr);
  if (!polargram) TakeFrameHistogram(state, data_ptr);
  const string drawOptAxis = FrameOption(state, data_ptr);
  if (!polargram) {
    // drawn without SAME: the pad is cleared, which deletes a graph drawn above (a later graph at its address is another one)
    if constexpr (is_graph_1d<data_type>() || is_graph_2d<data_type>()) {
      if (data_ptr->TestBit(kCanDelete)) DropRecords(data_ptr);
    }
    axisHist_ptr->Draw((drawOption + drawOptAxis).data());
    axisHist_ptr->Draw((drawOption + "SAME AXIG").data());
  }
  const int32_t frameDim = axisHist_ptr->GetDimension();
  if constexpr (is_hist_3d<data_type>()) contentFrame = true;
  hbarFrame = IsHBarFrame(pad_ptr, axisHist_ptr);

  // a user range beyond the axes of the frame histogram widens the frame
  if (!pad_ptr->GetView() && !polargram) WidenFrame(state, drawOptAxis);
  axisHist_ptr->SetName(string("axis_hist_pad_" + std::to_string(padID)).data());
  // the web canvas (TWebCanvas) drops the minimum and maximum of a 1d histogram with entries drawn with AXIS once the browser reports
  // the drawn ranges (ROOT bug), but keeps the y range the browser drew for one without entries; the frame of 2d data is emptied anyway
  if (axisHist_ptr->GetDimension() == 1) axisHist_ptr->SetEntries(0);
  axisHist_ptr->SetStats(false);
  axisHist_ptr->SetTitle("");
  axisHist_ptr->SetBit(TH1::kNoTitle);

  // apply axis settings
  if (frameDim != 3 && pad.GetAxes().count('C')) {
    ReportIgnored(fmt::format("The C axis of pad {}", padID), "it is the content of a 3d histogram (for other data the Y or Z axis is the value axis)");
  }
  // the binned axes first: the positive minimum for a log value axis is taken from the bins in their range (with HBAR the value axis is the pad's X)
  for (auto axisLabel : (hbarFrame) ? array<char, 3>{'Y', 'X', 'Z'} : array<char, 3>{'X', 'Y', 'Z'}) {
    ApplyAxisSettings<data_type>(padState, axisLabel, graphPositivePoints, polyPositiveBins, graphPositiveMinimumX);
  }

  if (polargram) ApplyPolargramAxes(state);
  if (frameDim > 1) EmptyMapFrame<data_type>(state, graphRangeZ, graphStoredZ);
  // only this pad is painted while it is made (here and below): an update of the canvas paints every transparent pad again, the
  // finished ones too, so that the paints of a plot would grow with the square of its number of pads
  pad_ptr->PaintModified();
}

//**************************************************************************************************
/**
 * The range a function giving the frame is drawn over: its own, narrowed or widened by the ranges of the data and the pad.
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::FrameOfFunction(item_state_t& state, T data_ptr)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& padDefaults = padState.padDefaults;
  auto& pad = padState.pad;
  auto& frameFuncRange = padState.frameFuncRange;
  using data_type = std::decay_t<decltype(data_ptr)>;
  // a function that defines the frame has no frame to span: it is drawn over its own range, narrowed or widened by the range the
  // user gave with SetRangeX / SetRangeY; a formula from the plot definition has no range of its own (only ROOT's default 0 to 1):
  // it spans the range of the pad axis where it has none of its own
  if constexpr (is_func_1d<data_type>() || is_func_2d<data_type>()) {
    auto [rangeMinX, rangeMaxX] = FuncRange(state, 'x', data_ptr->GetXmin(), data_ptr->GetXmax(), data_ptr->GetXmin(), data_ptr->GetXmax(), data->GetMinRangeX(), data->GetMaxRangeX());
    // the frame is the function sampled over its range: a pad range inside it is sampled alone, so the frame ends exactly there
    // (not at the edges of the sampled bins) and the automatic y range (1d) or colour scale (2d) is that of the visible part;
    // a pad range beyond the function widens the frame later, as for any data (a formula without a range of its own spans it).
    // On a log axis a function crossing zero is sampled from the first of its sample edges above zero, where the frame starts
    // (see below): the drawn function is sampled there as well
    const bool isFormula = (data->GetDataSource() == kUserFunctions);
    auto padRange = [&](char padLabel, double_t& min, double_t& max, int32_t nSamples, const optional<double_t>& dataMin, const optional<double_t>& dataMax) {
      const optional<double_t> userMin = MinRange(pad, padDefaults, padLabel);
      const optional<double_t> userMax = MaxRange(pad, padDefaults, padLabel);
      const bool log = IsLog(pad, padDefaults, padLabel).value_or(false);
      const double_t newMin = (userMin && ((isFormula && !dataMin) || (*userMin > min && *userMin < max))) ? *userMin : min;
      const double_t newMax = (userMax && ((isFormula && !dataMax) || (*userMax < max && *userMax > min))) ? *userMax : max;
      if (newMin < newMax) std::tie(min, max) = std::make_pair(newMin, newMax);
      if (log && min <= 0. && max > 0. && nSamples > 0) {
        const double_t width = (max - min) / nSamples;  // the bin edges of TAxis
        int32_t edge = 1;
        while (min + edge * width <= 0.)
          ++edge;
        min += edge * width;
      }
    };
    padRange('X', rangeMinX, rangeMaxX, data_ptr->GetNpx(), data->GetMinRangeX(), data->GetMaxRangeX());
    if constexpr (is_func_2d<data_type>()) {
      auto [rangeMinY, rangeMaxY] = FuncRange(state, 'y', data_ptr->GetYmin(), data_ptr->GetYmax(), data_ptr->GetYmin(), data_ptr->GetYmax(), data->GetMinRangeY(), data->GetMaxRangeY());
      padRange('Y', rangeMinY, rangeMaxY, data_ptr->GetNpy(), data->GetMinRangeY(), data->GetMaxRangeY());
      data_ptr->SetRange(rangeMinX, rangeMinY, rangeMaxX, rangeMaxY);
      frameFuncRange = {rangeMinX, rangeMaxX, rangeMinY, rangeMaxY};
    } else {
      std::tie(rangeMinX, rangeMaxX) = FiniteRange(state, data_ptr, rangeMinX, rangeMaxX, true);
      data_ptr->SetRange(rangeMinX, rangeMaxX);
      frameFuncRange = {rangeMinX, rangeMaxX, 0., 0.};
    }
  }
}

//**************************************************************************************************
/**
 * Makes the frame of a flat polar map square, so that its disc is round, without cartesian axes.
 */
//**************************************************************************************************
void PlotPainter::MakePolarFrame(item_state_t& state)
{
  pad_state_t& padState = state.padState;
  auto& pad_ptr = padState.pad_ptr;
  auto& drawOption = padState.drawOption;
  // the disc is round only in a square frame: the margins of the longer side grow, both by the same amount
  const auto [padWidth, padHeight] = PadSizePixel(pad_ptr);
  const double_t frameWidth = padWidth * (1. - pad_ptr->GetLeftMargin() - pad_ptr->GetRightMargin());
  const double_t frameHeight = padHeight * (1. - pad_ptr->GetTopMargin() - pad_ptr->GetBottomMargin());
  if (frameWidth > frameHeight) {
    const double_t extra = 0.5 * (frameWidth - frameHeight) / padWidth;
    pad_ptr->SetLeftMargin(pad_ptr->GetLeftMargin() + extra);
    pad_ptr->SetRightMargin(pad_ptr->GetRightMargin() + extra);
  } else {
    const double_t extra = 0.5 * (frameHeight - frameWidth) / padHeight;
    pad_ptr->SetTopMargin(pad_ptr->GetTopMargin() + extra);
    pad_ptr->SetBottomMargin(pad_ptr->GetBottomMargin() + extra);
  }
  // the cartesian axes and the frame box measure nothing on the disc: option A leaves out the axes (the radial axis follows the data),
  // the box ROOT paints in any case (THistPainter::PaintFrame) has no line
  drawOption += " A";
  pad_ptr->SetFrameLineWidth(0);
}

//**************************************************************************************************
/**
 * Makes the polar grid of a pad from the polar graph giving its frame (as ROOT makes it from the first polar graph painted).
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::MakePolargram(item_state_t& state, T data_ptr, const string& polarGridOption)
{
  pad_state_t& padState = state.padState;
  auto& padSetup = padState.padSetup;
  auto& axisHist_ptr = padState.axisHist_ptr;
  auto& polargram = padState.polargram;
  auto& polarAxisHist = padState.polarAxisHist;
  auto& drawOption = padState.drawOption;
  using data_type = std::decay_t<decltype(data_ptr)>;
  // a polar graph is drawn into a polar grid (TGraphPolargram) that ROOT makes from the points of the first polar graph painted
  // in a pad and that the later ones use (TGraphPainter::PaintGraphPolar): here it is made from the frame data instead of a
  // cartesian frame, and takes the ranges and labels of the axes below; the histogram of the graph only holds those axis settings.
  // As in ROOT, the unit of the angle (R, D, G) and the labels (N, O) come from the option of that graph
  if constexpr (is_graph_1d<data_type>()) {
    if (data_ptr->InheritsFrom(TGraphPolar::Class())) {
      polargram = static_cast<TGraphPolar*>(data_ptr)->CreatePolargram(drawOption.data());
      axisHist_ptr = static_cast<TH1*>(data_ptr->GetHistogram()->Clone());
      axisHist_ptr->SetDirectory(nullptr);
      polarAxisHist.reset(axisHist_ptr);
      DropRecords(data_ptr);
      delete data_ptr;
      if (!polargram) {  // no points: a grid of radius 1 over the full turn
        polargram = new TGraphPolargram("Polargram", 0., 1., 0., TMath::TwoPi(), drawOption.data());
      }
      polargram->SetBit(kCanDelete);
      polargram->Draw(polarGridOption.data());
      padSetup += " gStyle->SetOptTitle(0);";  // otherwise each polar graph paints its title as a box at the top
    }
  }
}

//**************************************************************************************************
/**
 * The range ROOT gives a constant function, for a constant function stored as values (equal up to rounding noise).
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::SpanConstantFunction(item_state_t& state, T data_ptr)
{
  pad_state_t& padState = state.padState;
  auto& pad_ptr = padState.pad_ptr;
  // a constant function stored as values (compiled code) has samples equal up to rounding noise: ROOT spans the noise (3 ± 4e-14)
  // instead of the range it gives a constant (THistPainter::PaintInitH: 0 to twice the value, plus its margin), which is set here
  const TH1* samples = data_ptr->GetHistogram();
  const double_t lo = samples->GetMinimum();
  const double_t hi = samples->GetMaximum();
  const bool logY = pad_ptr->GetLogy();
  if (!logY && lo != hi && hi - lo <= 1e-9 * std::max(std::abs(lo), std::abs(hi)) && data_ptr->GetMinimumStored() == -1111 && data_ptr->GetMaximumStored() == -1111) {
    const double_t value = 0.5 * (lo + hi);
    double_t yMin = (value > 0.) ? 0. : 2. * value;
    const double_t yMax = (value > 0.) ? 2. * value : 0.;
    if (yMin < 0.) yMin -= 0.05 * (yMax - yMin);  // ROOT's margins (yMARGIN): below a minimum under zero, and above
    data_ptr->SetMinimum(yMin);
    data_ptr->SetMaximum(yMax + 0.05 * (yMax - yMin));
  }
}

//**************************************************************************************************
/**
 * The y range of a graph giving the frame from the points shown in the x range of the pad (ROOT takes it from all points).
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::RangeOfShownPoints(item_state_t& state, T data_ptr)
{
  pad_state_t& padState = state.padState;
  auto& padDefaults = padState.padDefaults;
  auto& pad = padState.pad;
  auto& axisHist_ptr = padState.axisHist_ptr;
  // ROOT's y range of a graph (TGraph::GetHistogram) comes from all its points: with an x range of the pad, or on log x, it is
  // taken from the points drawn (their x errors reaching into the range, on log x above zero), as for histograms and functions,
  // by ROOT for those points alone
  static thread_local std::pair<double_t, double_t> shownX;
  const optional<double_t> userMin = MinRange(pad, padDefaults, 'X');
  const optional<double_t> userMax = MaxRange(pad, padDefaults, 'X');
  const bool logX = IsLog(pad, padDefaults, 'X').value_or(false);
  shownX = {userMin.value_or(-std::numeric_limits<double_t>::infinity()), userMax.value_or(std::numeric_limits<double_t>::infinity())};
  if (logX) shownX.first = std::max(shownX.first, std::numeric_limits<double_t>::min());
  static const auto isShown = [](const TGraph* graph, int32_t i) {
    const double_t x = graph->GetPointX(i);
    return x + std::max(graph->GetErrorXhigh(i), 0.) >= shownX.first && x - std::max(graph->GetErrorXlow(i), 0.) <= shownX.second;
  };
  int32_t nShown = 0;
  for (int32_t i = 0; i < data_ptr->GetN() && (userMin || userMax || logX); ++i) {
    if (isShown(data_ptr, i)) ++nShown;
  }
  if (nShown > 0 && nShown < data_ptr->GetN()) {
    std::unique_ptr<TGraph> shown;
    if (auto* multi = dynamic_cast<TGraphMultiErrors*>(data_ptr)) {
      // a TGraphMultiErrors cannot be cut that way (ROOT's Sort leaves its y errors in place, Set crashes on a clone): made anew
      auto* subset = new TGraphMultiErrors(nShown, multi->GetNYErrors());
      shown.reset(subset);
      for (int32_t i = 0, n = 0; i < multi->GetN(); ++i) {
        if (!isShown(multi, i)) continue;
        subset->SetPoint(n, multi->GetPointX(i), multi->GetPointY(i));
        subset->SetPointEX(n, multi->GetErrorXlow(i), multi->GetErrorXhigh(i));
        for (int32_t e = 0; e < multi->GetNYErrors(); ++e)
          subset->SetPointEY(n, e, multi->GetEYlow(e)[i], multi->GetEYhigh(e)[i]);
        ++n;
      }
      subset->SetSumErrorsMode(multi->GetSumErrorsMode());
      if (multi->GetMinimum() != -1111) subset->SetMinimum(multi->GetMinimum());  // a range stored with the graph
      if (multi->GetMaximum() != -1111) subset->SetMaximum(multi->GetMaximum());
    } else {
      // the points shown first (ROOT sorts with SwapPoints of each graph class, which keeps their errors), the others cut off
      shown.reset(static_cast<TGraph*>(data_ptr->Clone()));
      shown->Sort([](const TGraph* graph, int32_t i, int32_t j) -> Bool_t { return isShown(graph, i) < isShown(graph, j); });
      shown->Set(nShown);
      shown->SetBit(TGraph::kResetHisto);  // the histogram cloned with the points would be kept
    }
    axisHist_ptr->SetMinimum(shown->GetHistogram()->GetMinimum());
    axisHist_ptr->SetMaximum(shown->GetHistogram()->GetMaximum());
  }
}

//**************************************************************************************************
/**
 * Draws the data giving the frame and takes its histogram as the frame (for a graph or function a copy of its histogram).
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::TakeFrameHistogram(item_state_t& state, T data_ptr)
{
  pad_state_t& padState = state.padState;
  auto& axisHist_ptr = padState.axisHist_ptr;
  auto& drawOption = padState.drawOption;
  using data_type = std::decay_t<decltype(data_ptr)>;
  data_ptr->Draw(drawOption.data());
  if constexpr (is_hist<data_type>()) {
    axisHist_ptr = data_ptr;
  } else {
    axisHist_ptr = static_cast<TH1*>(data_ptr->GetHistogram()->Clone());
    axisHist_ptr->SetDirectory(nullptr);
    axisHist_ptr->SetBit(kCanDelete);
    if constexpr (is_graph_1d<data_type>()) {
      RangeOfShownPoints(state, data_ptr);
      // a range stored with the graph is the one ROOT paints it with: TGraph::GetHistogram replaces a stored minimum below zero
      // by 0.9 times the lowest point when no point is below zero
      if (data_ptr->GetMinimum() != -1111) axisHist_ptr->SetMinimum(data_ptr->GetMinimum());
      if (data_ptr->GetMaximum() != -1111) axisHist_ptr->SetMaximum(data_ptr->GetMaximum());
    }
    if constexpr (is_graph_2d<data_type>()) {
      // the histogram of a 2d graph holds its Delaunay triangulation, which the frame does not use (see FrameOption) and which a
      // macro cannot save (the line ROOT writes for it does not compile)
      TList* functions = axisHist_ptr->GetListOfFunctions();
      vector<TObject*> triangulations;
      for (TObject* function : *functions) {
        if (function->InheritsFrom("TGraphDelaunay2D") || function->InheritsFrom("TGraphDelaunay")) triangulations.push_back(function);
      }
      for (TObject* triangulation : triangulations) {
        functions->Remove(triangulation);
        delete triangulation;
      }
    }
  }
}

//**************************************************************************************************
/**
 * The option the frame histogram is drawn with (the drawing option of the data, changed where the empty frame would paint
 * something), and whether AXIS is appended.
 */
//**************************************************************************************************
template <typename T>
string PlotPainter::FrameOption(item_state_t& state, T data_ptr)
{
  pad_state_t& padState = state.padState;
  auto& pad_ptr = padState.pad_ptr;
  auto& drawOption = padState.drawOption;
  using data_type = std::decay_t<decltype(data_ptr)>;
  string drawOptAxis = "AXIS";
  try {
    pad_ptr->PaintModified();
  } catch (const std::length_error&) {
    // ROOT cannot draw the linear axis the data has before the settings of the pad are applied (a span below about 1e-196): the frame
    // may still be one it can draw (a log scale, a range), and where it is not the plot fails with its message when it is painted
  }
  if constexpr (is_graph_2d<data_type>()) {
    // the options that paint the triangles or the points of the graph in 3d (the rule of TGraph2D::Paint: TRI..., P except POL, SPH
    // and PSR, LINE, ERR) need the Delaunay triangulation, which the copy of its histogram that draws the frame does not have
    // (ROOT crashes on TRI and draws P as a flat map): the frame is drawn as an empty lego plot (the same box and axes),
    // with the colour axis if the option asks for one
    bool triangles{}, points{};
    Paints3dGraph(drawOption, triangles, points);
    if (triangles || points) drawOption = (TString(drawOption).Contains("z", TString::kIgnoreCase)) ? "LEGOZ" : "LEGO";
  }
  if constexpr (is_func_3d<data_type>()) {
    // TF3 (the option of the surface of a 3d function) would make the histogram that draws the frame paint a surface without function
    TString option(drawOption);
    option.ReplaceAll("TF3", "").ReplaceAll("tf3", "");
    drawOption = option.Data();
  }
  if constexpr (is_2d<data_type>()) {
    // the frame is emptied below (contents 0) and still painted with its option: a surface would put a plane at 0, or at the floor
    // of the box if the minimum is above 0; as a lego plot without its empty bins (0) it gives the same box and axes and paints nothing
    if (pad_ptr->GetView()) {
      static const std::regex surface("SURF[0-9]?", std::regex::icase);
      drawOption = std::regex_replace(drawOption, surface, "LEGO");
      if (TString(drawOption).Contains("LEGO", TString::kIgnoreCase) && drawOption.find('0') == string::npos) drawOption += " 0";
    }
  }
  // the frame of a 2d histogram, and of a coloured 2d graph or function (drawn from its histogram), also draws the colour axis:
  // also with options that ask for the colour scale without COL (CONT1Z, CONTZ), which with AXIS would paint none
  const TString option2d(drawOption);  // raw user options may be lower case
  const bool isColored2d = (is_graph_2d<data_type>() || is_func_2d<data_type>()) &&
                           (option2d.Contains("COL", TString::kIgnoreCase) || option2d.Contains("Z", TString::kIgnoreCase));
  if (pad_ptr->GetView() || is_hist_2d<data_type>() || isColored2d) {
    drawOptAxis = "";
  }
  return drawOptAxis;
}

//**************************************************************************************************
/**
 * Replaces the frame by one with extended axes where a user range reaches beyond them (ROOT shows at most the axis of a histogram).
 */
//**************************************************************************************************
void PlotPainter::WidenFrame(item_state_t& state, const string& drawOptAxis)
{
  pad_state_t& padState = state.padState;
  auto& padDefaults = padState.padDefaults;
  auto& pad = padState.pad;
  auto& pad_ptr = padState.pad_ptr;
  auto& axisHist_ptr = padState.axisHist_ptr;
  auto& hbarFrame = padState.hbarFrame;
  auto& drawOption = padState.drawOption;
  const int32_t frameDim = axisHist_ptr->GetDimension();
  for (auto axisLabel : {'X', 'Y'}) {  // the axis of the frame histogram
    if (axisLabel == 'Y' && frameDim == 1) continue;
    const char padLabel = HBarAxis(axisLabel, hbarFrame);  // where it is drawn
    const char valueLabel = (hbarFrame) ? 'X' : 'Y';       // the pad axis of the contents of a 1d frame
    const TAxis* axis = (axisLabel == 'X') ? axisHist_ptr->GetXaxis() : axisHist_ptr->GetYaxis();
    optional<double_t> userMin = MinRange(pad, padDefaults, padLabel);
    optional<double_t> userMax = MaxRange(pad, padDefaults, padLabel);
    // an axis without positive range (its bins or the upper range set) loses its log scale (ApplyAxisSettings): a lower range at or below
    // zero applies to it again; the shown range ends with the bin of the upper range (one starting there is left out, as by SetRangeUser)
    double_t shownMax = axis->GetXmax();
    if (userMax && *userMax >= axis->GetXmax()) {
      shownMax = *userMax;  // beyond the bins: the frame is widened to it
    } else if (userMax) {
      int32_t lastBin = axis->FindFixBin(*userMax);
      if (lastBin > 1 && axis->GetBinLowEdge(lastBin) >= *userMax) --lastBin;
      shownMax = axis->GetBinUpEdge(lastBin);
    }
    if (!userMin && shownMax <= 0.) {
      for (const auto* axisSettings : AxisSettings(pad, padDefaults, padLabel)) {
        if (axisSettings->GetMinRange()) userMin = axisSettings->GetMinRange();
      }
    }
    const optional<bool> logY = IsLog(pad, padDefaults, valueLabel);
    const optional<double_t> rangeMin = userMin, rangeMax = userMax;  // the user's range, before the reset below
    constexpr double_t relTol = 1e-12;
    // a log axis shows the bins from the first positive edge on: a positive minimum below it is beyond the shown axis as well
    // (ExtendFrameAxis drops the bins up to it), whether the bins start at 0.5, 0 or -0.5
    const optional<bool> logAxis = IsLog(pad, padDefaults, padLabel);
    double_t shownMin = axis->GetXmin();
    if (logAxis.value_or(false) && shownMin <= 0. && userMin && *userMin > 0. && !axis->GetLabels()) {
      int32_t bin = 1;
      while (bin <= axis->GetNbins() && axis->GetBinLowEdge(bin) <= 0.)
        ++bin;
      shownMin = axis->GetBinLowEdge(bin);
    }
    if (userMin && !(*userMin < shownMin && !TMath::AreEqualRel(*userMin, shownMin, relTol))) userMin.reset();
    if (userMax && !(*userMax > axis->GetXmax() && !TMath::AreEqualRel(*userMax, axis->GetXmax(), relTol))) userMax.reset();
    if (!userMin && !userMax) continue;
    if (axis->GetLabels()) {  // the bins keep their labels: the frame shows them as they are, at both ends
      ReportIgnored(fmt::format("The range of the {} axis of pad {} beyond its bins", padLabel, padState.padID), "an axis with bin labels cannot be widened");
      continue;
    }
    // the y range of a 1d frame is taken from the pad below, and ROOT computes it differently for a log scale (margins in decades):
    // the scale is applied first, so the extended frame keeps the log range (one extra paint, only for extended frames with log y)
    if (frameDim == 1 && logY.value_or(false) && !((hbarFrame) ? pad_ptr->GetLogx() : pad_ptr->GetLogy()) && axisHist_ptr->GetMaximum() > 0.) {
      (hbarFrame) ? pad_ptr->SetLogx(true) : pad_ptr->SetLogy(true);
      pad_ptr->PaintModified();
    }
    // the added empty bins must not change the automatic range of the dependent axis: keep the one of the original frame for each end not stored
    // (for 1d the range ROOT determined when drawing it, for 2d the extremes of the contents, which define the colour scale, EmptyMapFrame);
    // where the other end of the user range hides bins, it is the range of the bins shown (one extra paint of a 1d frame)
    const bool automaticMin = axisHist_ptr->GetMinimumStored() == -1111;
    const bool automaticMax = axisHist_ptr->GetMaximumStored() == -1111;
    TAxis* widenedAxis = (axisLabel == 'X') ? axisHist_ptr->GetXaxis() : axisHist_ptr->GetYaxis();
    const bool hadRange = widenedAxis->TestBit(TAxis::kAxisRange);
    const int32_t firstBin = widenedAxis->GetFirst(), lastBin = widenedAxis->GetLast();
    const auto [firstShown, lastShown] = BinRange(widenedAxis, (userMin) ? std::nullopt : rangeMin, (userMax) ? std::nullopt : rangeMax);
    const bool hidesBins = (automaticMin || automaticMax) && firstShown <= lastShown && (firstShown > firstBin || lastShown < lastBin);
    if (hidesBins) widenedAxis->SetRange(firstShown, lastShown);
    // an end of the contents axis set by the user takes part in ROOT's margin of the other end, as for a frame that is not widened
    // (one extra paint of a 1d frame, only where it hides bins or such an end is set)
    const optional<double_t> valueMin = (frameDim == 1 && automaticMin) ? MinRange(pad, padDefaults, valueLabel) : std::nullopt;
    const optional<double_t> valueMax = (frameDim == 1 && automaticMax) ? MaxRange(pad, padDefaults, valueLabel) : std::nullopt;
    if (frameDim == 1 && (hidesBins || valueMin || valueMax)) {
      if (valueMin) axisHist_ptr->SetMinimum(*valueMin);
      if (valueMax) axisHist_ptr->SetMaximum(*valueMax);
      pad_ptr->Modified();
      pad_ptr->PaintModified();
      if (valueMin) axisHist_ptr->SetMinimum();
      if (valueMax) axisHist_ptr->SetMaximum();
    }
    double_t keptMin = axisHist_ptr->GetMinimum(), keptMax = axisHist_ptr->GetMaximum();
    if (frameDim == 1) {
      keptMin = (hbarFrame) ? FromPad(pad_ptr->GetUxmin(), pad_ptr->GetLogx()) : FromPad(pad_ptr->GetUymin(), pad_ptr->GetLogy());
      keptMax = (hbarFrame) ? FromPad(pad_ptr->GetUxmax(), pad_ptr->GetLogx()) : FromPad(pad_ptr->GetUymax(), pad_ptr->GetLogy());
    }
    if (hidesBins) widenedAxis->SetRange((hadRange) ? firstBin : 0, (hadRange) ? lastBin : 0);
    TH1* extended = ExtendFrameAxis(axisHist_ptr, axisLabel, userMin, userMax, rangeMin, rangeMax);
    if (automaticMin) extended->SetMinimum(keptMin);
    if (automaticMax) extended->SetMaximum(keptMax);
    if (frameDim != 1) {
      if (automaticMin) padState.keptRangeZ.first = true;
      if (automaticMax) padState.keptRangeZ.second = true;
    }
    TList* primitives = pad_ptr->GetListOfPrimitives();
    while (primitives->Remove(axisHist_ptr)) {
    }
    delete axisHist_ptr;
    axisHist_ptr = extended;
    axisHist_ptr->Draw(drawOption.data());
    axisHist_ptr->Draw((drawOption + drawOptAxis).data());
    axisHist_ptr->Draw((drawOption + "SAME AXIG").data());
  }
}

//**************************************************************************************************
/**
 * Sets the polar grid as the axes of the pad set it: x is the angle, y the radius.
 */
//**************************************************************************************************
void PlotPainter::ApplyPolargramAxes(item_state_t& state)
{
  pad_state_t& padState = state.padState;
  auto& padDefaults = padState.padDefaults;
  auto& pad = padState.pad;
  auto& axisHist_ptr = padState.axisHist_ptr;
  auto& polargram = padState.polargram;
  // the polar grid as the axes of the pad set it: x is the angle, y the radius; ranges and divisions only where the user set them
  // (otherwise ROOT's from the points), labels as those of the axes
  optional<double_t> minAngle, maxAngle, minRadius, maxRadius;
  optional<int32_t> divAngle, divRadius;
  for (auto [axisLabel, min, max, div] : {std::make_tuple('X', &minAngle, &maxAngle, &divAngle), std::make_tuple('Y', &minRadius, &maxRadius, &divRadius)}) {
    for (const auto* axis : AxisSettings(pad, padDefaults, axisLabel)) {
      if (axis->GetMinRange()) *min = axis->GetMinRange();
      if (axis->GetMaxRange()) *max = axis->GetMaxRange();
      if (axis->GetNumDivisions()) *div = axis->GetNumDivisions();
    }
  }
  if (minAngle || maxAngle) {
    // the labels in units of pi assume a full turn (TGraphPolargram::PaintPolarDivisions): kept for one, values otherwise
    const double_t tMin = minAngle.value_or(polargram->GetTMin());
    const double_t tMax = maxAngle.value_or(polargram->GetTMax());
    if (tMin == 0. && TMath::AreEqualRel(tMax, TMath::TwoPi(), 1e-9)) {
      polargram->ChangeRangePolar(tMin, tMax);
    } else {
      polargram->SetRangePolar(tMin, tMax);
    }
  }
  if (minRadius || maxRadius) polargram->SetRangeRadial(minRadius.value_or(polargram->GetRMin()), maxRadius.value_or(polargram->GetRMax()));
  if (divAngle) polargram->SetNdivPolar(*divAngle);
  // the radius runs over half of the pad: half of ROOT's divisions of an axis spanning it (8 are crowded with the label size of the axes)
  polargram->SetNdivRadial(divRadius.value_or(505));
  const TAxis* angle = axisHist_ptr->GetXaxis();
  const TAxis* radius = axisHist_ptr->GetYaxis();
  polargram->SetPolarLabelFont(angle->GetLabelFont());
  polargram->SetPolarLabelSize(angle->GetLabelSize());
  polargram->SetPolarLabelColor(angle->GetLabelColor());
  polargram->SetRadialLabelFont(radius->GetLabelFont());
  polargram->SetRadialLabelSize(radius->GetLabelSize());
  polargram->SetRadialLabelColor(radius->GetLabelColor());
  polargram->SetLineColor(radius->GetAxisColor());
}

//**************************************************************************************************
/**
 * Reads the C axis of a pad whose frame is a 3d histogram: range (into min and max), title and log; true if a range is set.
 */
//**************************************************************************************************
bool PlotPainter::ReadContentAxis(item_state_t& state, double_t& min, double_t& max)
{
  pad_state_t& padState = state.padState;
  auto& padDefaults = padState.padDefaults;
  auto& pad = padState.pad;
  auto& padID = padState.padID;
  auto& axisHist_ptr = padState.axisHist_ptr;
  bool contentRange{};
  // the content of a 3d histogram is the C axis: its range is the minimum and maximum, which give the colours (and the sizes) of the
  // boxes, also of the data drawn later (it takes them from the frame); its title is the part of the z title after ';' (ROOT's place
  // for the title of the colour scale of a 3d histogram)
  optional<string> title;
  bool isLog{};
  for (const auto* contentSettings : AxisSettings(pad, padDefaults, 'C')) {
    const auto& content = *contentSettings;
    if (content.GetMinRange()) min = *content.GetMinRange();
    if (content.GetMaxRange()) max = *content.GetMaxRange();
    contentRange = contentRange || content.GetMinRange() || content.GetMaxRange();
    if (content.GetTitle()) title = content.GetTitle();
    if (content.GetLog()) isLog = *content.GetLog();
    if (content.GetGrid() || content.GetOppositeTicks() || content.GetTimeFormat() || content.GetLabelAngle()) {
      ReportIgnored("A grid, opposite ticks, time format or label angle of the C axis", "the colour scale of a 3d histogram has none of them");
    }
    if (content.GetRoomAboveMax() || content.GetRoomBelowMin()) {
      ReportIgnored("Room above or below the C axis", "the boxes of a 3d histogram are coloured over the range of the C axis, which leaves no room");
    }
  }
  if (isLog) ReportIgnored(fmt::format("The log scale of the C axis of pad {}", padID), "ROOT colours the boxes of a 3d histogram linearly");
  if (title) {
    DropEmptyGroups(*title);
    TAxis* zAxis = axisHist_ptr->GetZaxis();
    TString zTitle = zAxis->GetTitle();
    if (zTitle.Index(";") >= 0) zTitle.Remove(zTitle.Index(";"));  // a title of the scale stored with the input is replaced
    if (zTitle.IsNull()) zTitle = " ";                             // ROOT reads the part after ';' only behind a z title
    zAxis->SetTitle((zTitle + ";" + title->data()).Data());
  }
  // ROOT makes the colour scale of a 3d histogram once, with the look of the z axis at that time (ApplyAxisSettings came
  // later): it is made again at the next paint
  TList* functions = axisHist_ptr->GetListOfFunctions();
  if (TObject* palette = functions->FindObject("palette")) {
    functions->Remove(palette);
    delete palette;
  }
  return contentRange;
}

//**************************************************************************************************
/**
 * Empties the frame of 2d and 3d data, which owns the colour axis, keeping the range of the contents.
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::EmptyMapFrame(item_state_t& state, const std::pair<double_t, double_t>& graphRangeZ, const std::pair<double_t, double_t>& graphStoredZ)
{
  pad_state_t& padState = state.padState;
  auto& padDefaults = padState.padDefaults;
  auto& pad = padState.pad;
  auto& padID = padState.padID;
  auto& pad_ptr = padState.pad_ptr;
  auto& axisHist_ptr = padState.axisHist_ptr;
  auto& padProjection = padState.padProjection;
  auto& drawOption = padState.drawOption;
  auto& storedRangeZ = padState.storedRangeZ;
  using data_type = std::decay_t<T>;
  const int32_t frameDim = axisHist_ptr->GetDimension();
  // reset the axis histogram which owns the z axis, while keeping default range defined by the data
  double_t min = axisHist_ptr->GetMinimum();
  double_t max = axisHist_ptr->GetMaximum();
  if constexpr (is_hist_2d<data_type>() || is_func_2d<data_type>()) {
    storedRangeZ = {axisHist_ptr->GetMinimumStored() != -1111 && !padState.keptRangeZ.first,
                    axisHist_ptr->GetMaximumStored() != -1111 && !padState.keptRangeZ.second};
  }
  // ROOT draws a log z axis of a histogram without a positive minimum from min(1, 0.001 * maximum) (THistPainter::PaintInit),
  // but for data drawn SAME on a frame with a stored minimum of zero it leaves out the bins of the lowest contents.
  // This floor is ROOT's default on purpose, not a choice of SciRooPlot: the smallest positive content could be used instead, but it
  // can lie arbitrarily many decades below the maximum and then stretches the colour scale; a plot that needs more sets the Z range.
  if constexpr (is_graph_2d<data_type>()) {
    // the interpolated histogram of a graph can stay below its highest point (and above its lowest one): the z range includes the
    // points (with their errors), as ROOT's own range of the graph (TGraph2D::GetHistogram), unless the user set that end
    const optional<double_t> userMinZ = MinRange(pad, padDefaults, 'Z');
    const optional<double_t> userMaxZ = MaxRange(pad, padDefaults, 'Z');
    // a minimum or maximum stored with the graph defining the frame is kept like a range set by the user
    storedRangeZ = {graphStoredZ.first != -1111, graphStoredZ.second != -1111};
    if (!userMinZ) min = (storedRangeZ.first) ? graphStoredZ.first : std::min(min, graphRangeZ.first);
    if (!userMaxZ) max = (storedRangeZ.second) ? graphStoredZ.second : std::max(max, graphRangeZ.second);
  }
  const bool contentRange = (frameDim == 3) && ReadContentAxis(state, min, max);
  if (pad_ptr->GetLogz() && min <= 0. && max > 0.) min = std::min(1., 0.001 * max);
  // contents of one value (a flat map, a ratio of a map by itself): ROOT widens the range by 10 % of the value for the colour scale,
  // but data drawn on a frame with equal ends gets the lowest colour; the ends not set by the user are widened the same way here
  // (contents of zero only stay as they are: COL leaves such cells empty)
  bool widened = false;
  if (min == max && min != 0.) {
    const double_t widening = 0.1 * std::abs(min);
    const char valueLabel = (frameDim == 3) ? 'C' : 'Z';
    if (!MinRange(pad, padDefaults, valueLabel) && !storedRangeZ.first) {
      min -= widening;
      widened = true;
    }
    if (!MaxRange(pad, padDefaults, valueLabel) && !storedRangeZ.second) {
      max += widening;
      widened = true;
    }
  }
  axisHist_ptr->Reset("ICE");  // reset integral, contents and errors
  axisHist_ptr->SetMinimum(min);
  axisHist_ptr->SetMaximum(max);
  // the colour levels of the scale were computed for the range of the contents when the frame was drawn (ROOT does not compute
  // them again for the boxes of a 3d histogram)
  if ((contentRange || widened) && !axisHist_ptr->TestBit(TH1::kUserContour)) axisHist_ptr->SetContour(axisHist_ptr->GetContour());
  axisHist_ptr->SetMarkerSize(0);
  axisHist_ptr->SetLineWidth(0);
  axisHist_ptr->SetFillStyle(0);
  if (!padProjection.empty() && TString(drawOption).Contains("Z", TString::kIgnoreCase) && !TString(drawOption).Contains("COL", TString::kIgnoreCase)) {  // with COL, ROOT makes one
    // ROOT reads the Z of a projection but its CONT4 painting never paints the colour scale: a copy of the frame drawn as COLZ
    // makes it, with the range and contours of the frame; its cells are moved beyond the pad, so it paints none (on a linear scale
    // ROOT paints empty cells when the minimum is negative, on a log scale cells below the minimum)
    auto* scale = static_cast<TH1*>(axisHist_ptr->Clone(fmt::format("color_scale_pad_{}", padID).data()));
    scale->SetDirectory(nullptr);
    scale->SetBit(kCanDelete);
    scale->GetXaxis()->Set(scale->GetNbinsX(), 1e300, 2e300);
    scale->Draw("COLZ SAME");
  }
}

//**************************************************************************************************
/**
 * Applies the settings of one axis of the pad (X horizontal, Y vertical; with HBAR the y and x axis of the frame histogram) to the frame
 * of data of type T: title and labels, range, log scale; the positive values of graphs and polygons (see SetUpFrame) give the smallest
 * value a log value axis shows.
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::ApplyAxisSettings(pad_state_t& padState, char axisLabel, const optional<vector<array<double_t, 3>>>& graphPositivePoints,
                                    const optional<vector<array<double_t, 5>>>& polyPositiveBins, const optional<double_t>& graphPositiveMinimumX)
{
  using data_type = T;
  auto& padDefaults = padState.padDefaults;
  auto& pad = padState.pad;
  auto& padID = padState.padID;
  auto& pad_ptr = padState.pad_ptr;
  auto& axisHist_ptr = padState.axisHist_ptr;
  auto& hbarFrame = padState.hbarFrame;
  const int32_t frameDim = axisHist_ptr->GetDimension();

  // axisLabel: the axis of the pad (X horizontal, Y vertical); histLabel: the axis of the frame histogram drawn there
  const char histLabel = HBarAxis(axisLabel, hbarFrame);
  TAxis* axis_ptr = nullptr;
  if (histLabel == 'X')
    axis_ptr = axisHist_ptr->GetXaxis();
  else if (histLabel == 'Y')
    axis_ptr = axisHist_ptr->GetYaxis();
  else if (axisLabel == 'Z')
    axis_ptr = axisHist_ptr->GetZaxis();
  if (!axis_ptr) return;

  // first apply default pad values and then settings for this specific pad
  auto merged = MergeAxisSettings(padState, axisLabel, axis_ptr);
  auto& textFontTitle = merged.textFontTitle;
  auto& textSizeTitle = merged.textSizeTitle;
  auto& textColorTitle = merged.textColorTitle;
  auto& textAlphaTitle = merged.textAlphaTitle;
  auto& textFontLabel = merged.textFontLabel;
  auto& textSizeLabel = merged.textSizeLabel;
  auto& textColorLabel = merged.textColorLabel;
  auto& textAlphaLabel = merged.textAlphaLabel;
  auto& labelAngle = merged.labelAngle;
  auto& userRangeMin = merged.userRangeMin;
  auto& userRangeMax = merged.userRangeMax;
  auto& userTitleOffset = merged.userTitleOffset;
  auto& userTitleCenter = merged.userTitleCenter;
  auto& axisColor = merged.axisColor;
  auto& axisAlpha = merged.axisAlpha;
  axis_ptr->SetAxisColor(ColorWithAlpha(axis_ptr->GetAxisColor(), axisColor, axisAlpha));
  // the title set above or stored with the input
  if (string title = axis_ptr->GetTitle(); title.find('\\') != string::npos) {
    DropEmptyGroups(title);
    axis_ptr->SetTitle(title.data());
  }

  // labels and title a layout hides towards touching panels (see PanelLayout::ApplyTo): in a flat frame (known from an earlier paint, see
  // SetFlatPads; a 3D view or a polar drawing keeps its own, it shares no axis, as an axis with bin labels), unless the pad sets their size itself
  if (pad.GetHiddenNextTo().count(axisLabel)) {
    const bool hide = !mFlatPads || (mFlatPads->count(padID) && !mUnsharedAxes.count({padID, axisLabel}));
    const auto own = pad.GetAxes().find(axisLabel);
    const bool ownTitleSize = own != pad.GetAxes().end() && own->second.GetTitleSize();
    const bool ownLabelSize = own != pad.GetAxes().end() && own->second.GetLabelSize();
    if (hide) {
      if (!ownTitleSize) textSizeTitle = 0.f;
      if (!ownLabelSize) textSizeLabel = 0.f;
    } else if (auto titleSize = LayoutValue(pad, padDefaults, &Plot::Pad::layout_values_t::titleSize); titleSize && !ownTitleSize) {
      textSizeTitle = titleSize;
    }
  }

  // a lower end at or below zero cannot be shown on a log scale: the axis is drawn as without it (as in ROOT), with a warning below
  optional<double_t> ignoredRangeMin;
  if (userRangeMin && !MinRange(pad, padDefaults, axisLabel)) ignoredRangeMin = std::exchange(userRangeMin, nullopt);

  // the title offsets of a layout panel are those of a flat frame; a 3D view draws its axes in perspective (THistPainter::PaintLegoAxis):
  // x and y titles 1.5 title heights from the axis (ROOT's own value for y) and centred (at the end of the axis they run into the next
  // pad or the colour scale), the z title next to its labels (offset 0, see PlaceZTitle)
  const bool viewFrame = IsViewFrame(pad_ptr, axisHist_ptr);
  if (viewFrame && axisLabel != 'Z' && !userTitleCenter) axis_ptr->CenterTitle();
  if (!userTitleOffset) {
    if (viewFrame) {
      axis_ptr->SetTitleOffset((axisLabel == 'Z') ? 0.f : 1.5f);
    } else if (auto layoutOffset = LayoutValue(pad, padDefaults, Plot::Pad::layout_values_t::TitleOffset(axisLabel))) {
      axis_ptr->SetTitleOffset(*layoutOffset);
    }
  }

  // THistPainter::PaintAxis scales the primary divisions of the horizontal axis with the width of the pad relative to the canvas
  // when the setting carries a max digits part (ROOT bug: the same axis without max digits is not scaled), so a narrow pad
  // would get fewer labels: the primary divisions are raised so that ROOT's scaling gives back the ones set
  // (3D views paint their axes without that scaling)
  if (const int32_t nDiv = axis_ptr->GetNdivisions(); axisLabel == 'X' && nDiv > 1000 && pad_ptr->GetAbsWNDC() > 0. && !viewFrame) {
    const double_t padWidth = pad_ptr->GetAbsWNDC();
    const int32_t primary = std::max(1, nDiv % 100);
    // ROOT: Int_t(Float_t(primary) * pad->GetAbsWNDC())
    const auto scaled = [padWidth](int32_t divisions) { return static_cast<int32_t>(static_cast<float>(divisions) * padWidth); };
    int32_t compensated = std::min(99, static_cast<int32_t>(std::ceil(primary / padWidth)));
    while (compensated < 99 && scaled(compensated) < primary)
      ++compensated;
    if (compensated > primary) axis_ptr->SetNdivisions(nDiv - nDiv % 100 + compensated);
  }

  // ranges are only touched if the user set one: ROOT's bin edges are not exactly reproducible (e.g. 4.000000000000001 instead of 4),
  // so feeding the drawn range back in through SetRangeUser would add the overflow bin
  // one side of the dependent axis set beyond the other end of the data (SetMinRange(50) for contents up to 10): ROOT would draw an
  // inverted range
  auto checkEmptyRange = [&](optional<double_t> rangeMin, optional<double_t> rangeMax) {
    if (rangeMin.has_value() == rangeMax.has_value()) return;
    const double_t min = rangeMin.value_or(axisHist_ptr->GetMinimum());
    const double_t max = rangeMax.value_or(axisHist_ptr->GetMaximum());
    if (min >= max) {
      logger::warning("The range {} to {} of the {} axis in pad {} is empty: the automatic range is used.", min, max, axisLabel, padID);
      (rangeMin) ? axisHist_ptr->SetMinimum() : axisHist_ptr->SetMaximum();
    }
  };
  // a lower end set aside for a log scale may apply again once the scale is dropped (below): only then is an upper end alone checked
  auto applyUserRange = [&](optional<double_t> rangeMin, optional<double_t> rangeMax, bool checkEmpty) {
    if (!rangeMin && !rangeMax) return;
    const bool isBinnedAxis = (histLabel == 'X') || (frameDim > 1 && histLabel == 'Y') || (frameDim == 3 && histLabel == 'Z');
    const bool isPolygonAxis = histLabel != 'Z' && axisHist_ptr->InheritsFrom(TH2Poly::Class());
    if ((is_graph_1d<data_type>() && histLabel == 'X') || (is_graph_2d<data_type>() && histLabel != 'Z') || isPolygonAxis) {
      // the frame of a graph is an empty histogram whose bins mean nothing (for a 2d graph the grid it is interpolated on, for a
      // TH2Poly the grid it finds its polygons with): its x (and y) axis is set to the user values instead of the edges of the bins
      // containing them (the dependent axis has no bins)
      const double_t min = rangeMin.value_or(axis_ptr->GetBinLowEdge(std::max(axis_ptr->GetFirst(), 1)));
      const double_t max = rangeMax.value_or(axis_ptr->GetBinUpEdge(std::min(axis_ptr->GetLast(), axis_ptr->GetNbins())));
      if (min < max) {
        axis_ptr->Set(axis_ptr->GetNbins(), min, max);
        axis_ptr->SetRange();
      } else {
        // one side set beyond the other end of the data (SetMinRange(20) for points up to 10)
        logger::warning("The range {} to {} of the {} axis in pad {} is empty: the whole axis is shown.", min, max, axisLabel, padID);
      }
    } else if (isBinnedAxis) {
      // bin selection as in TAxis::SetRangeUser, but a side the user did not set keeps its current bin
      const auto [first, last] = BinRange(axis_ptr, rangeMin, rangeMax);
      if (std::max(first, 1) > std::min(last, axis_ptr->GetNbins())) {
        // ROOT shows the whole axis for an empty bin range (one side set beyond the other end of the data, SetMinRange(20) for bins up to 10)
        logger::warning("The range {} to {} of the {} axis in pad {} contains no bins of the data ({} to {}): the whole axis is shown.",
                        rangeMin ? fmt::format("{}", *rangeMin) : "its start", rangeMax ? fmt::format("{}", *rangeMax) : "its end", axisLabel, padID, axis_ptr->GetXmin(), axis_ptr->GetXmax());
      }
      // never the underflow or overflow bin: a range ending at the edge of the axis (e.g. one extended above) gives the overflow bin,
      // whose low edge ROOT computes as for equal bins, which for variable bins can lie just below the edge (14.999999999999998 for 15)
      axis_ptr->SetRange(std::max(first, 1), std::min(last, axis_ptr->GetNbins()));
    } else {
      // the dependent axis (y of 1d, z of 2d) has no bins: its range is the minimum and maximum of the histogram
      if (rangeMin) axisHist_ptr->SetMinimum(*rangeMin);
      if (rangeMax) axisHist_ptr->SetMaximum(*rangeMax);
      if (checkEmpty) checkEmptyRange(rangeMin, rangeMax);
    }
  };
  applyUserRange(userRangeMin, userRangeMax, !ignoredRangeMin);

  // a log scale needs a positive range: ROOT otherwise complains and draws nothing (or the data outside of the frame);
  // in a 3D view only the binned axes (the height of a lego or surface is ROOT's)
  const bool isDependentAxis = (frameDim < 3) && (histLabel == ((frameDim == 2) ? 'Z' : 'Y'));  // the z axis of 3d data is binned
  if (!pad_ptr->GetView() || !isDependentAxis) {
    const bool isLog = (axisLabel == 'X') ? pad_ptr->GetLogx() : ((axisLabel == 'Y') ? pad_ptr->GetLogy() : pad_ptr->GetLogz());
    auto disableLog = [&]() {
      if (axisLabel == 'X')
        pad_ptr->SetLogx(false);
      else if (axisLabel == 'Y')
        pad_ptr->SetLogy(false);
      else
        pad_ptr->SetLogz(false);
      // a lower range left out for the log scale applies again on the linear axis
      if (ignoredRangeMin) applyUserRange(std::exchange(ignoredRangeMin, nullopt), userRangeMax, true);
    };
    if (isLog && isDependentAxis) {
      const double_t positiveMinimum = PositiveMinimumInFrame(axisHist_ptr, graphPositivePoints, polyPositiveBins);
      if (std::isinf(positiveMinimum)) {
        // a positive user range is enough for ROOT (e.g. an empty histogram as frame), as is a positive minimum stored with a histogram
        // that defines the frame (graph frames always have a stored minimum, computed from the points)
        const bool hasPositiveMinimum = (userRangeMin && *userRangeMin > 0.) || (!graphPositivePoints && axisHist_ptr->GetMinimumStored() > 0.);
        if (!hasPositiveMinimum) {
          ReportIgnored(fmt::format("The log scale of the {} axis of pad {}", axisLabel, padID), "the data has no positive values");
          disableLog();
        }
      } else if (frameDim == 1 && ((axisHist_ptr->GetMinimumStored() != -1111) ? (axisHist_ptr->GetMinimumStored() <= 0.) : (axisHist_ptr->GetMinimum() < 0.))) {
        // ROOT cannot draw a log axis from a stored minimum at or below zero or from negative contents (zero contents it skips itself);
        // a 2d frame gets ROOT's floor for log z below, whether its minimum is stored or not
        axisHist_ptr->SetMinimum(0.5 * positiveMinimum);
      }
    } else if (isLog && !isDependentAxis) {
      const int32_t firstBin = std::max(axis_ptr->GetFirst(), 1);
      const int32_t lastBin = std::min(axis_ptr->GetLast(), axis_ptr->GetNbins());
      const bool isGraphFrame = (axisLabel == 'X') && graphPositiveMinimumX && !std::isinf(*graphPositiveMinimumX);
      if (isGraphFrame && axis_ptr->GetBinLowEdge(firstBin) <= 0. && axis_ptr->GetBinUpEdge(lastBin) > 0.) {
        // the frame of a graph is an empty histogram with linear bins, whose first positive edge can lie above the smallest points:
        // its axis is redefined to start just below them, as ROOT does for a graph drawn on a log x axis (or at a positive minimum set by the user)
        const double_t newMin = (userRangeMin && *userRangeMin > 0.) ? *userRangeMin : 0.9 * *graphPositiveMinimumX;
        axis_ptr->Set(axis_ptr->GetNbins(), newMin, axis_ptr->GetBinUpEdge(lastBin));
        axis_ptr->SetRange();
      } else if (axis_ptr->GetBinLowEdge(firstBin) < 0.) {  // ROOT itself copes with a range starting at zero
        if (axis_ptr->GetBinUpEdge(lastBin) <= 0.) {
          ReportIgnored(fmt::format("The log scale of the {} axis of pad {}", axisLabel, padID), "the axis range has no positive values");
          disableLog();
        } else {
          int32_t bin = firstBin;
          while (axis_ptr->GetBinLowEdge(bin) <= 0.) {
            ++bin;
          }
          // start at the first positive bin edge (ROOT would otherwise draw the bins with negative edges left of the frame); set as bins:
          // SetRangeUser up to the last upper edge would add the overflow bin. The empty frame of a 3d function (whose bins mean nothing)
          // gets an axis starting there instead: ROOT paints an empty 3d histogram on a log axis from its first bin (ROOT bug)
          if constexpr (is_func_3d<data_type>()) {
            axis_ptr->Set(axis_ptr->GetNbins(), axis_ptr->GetBinLowEdge(std::min(bin, lastBin)), axis_ptr->GetBinUpEdge(lastBin));
            axis_ptr->SetRange();
          } else {
            axis_ptr->SetRange(std::min(bin, lastBin), lastBin);
          }
        }
      }
    }
  }
  const bool stillLog = (axisLabel == 'X') ? pad_ptr->GetLogx() : ((axisLabel == 'Y') ? pad_ptr->GetLogy() : pad_ptr->GetLogz());
  if (ignoredRangeMin && !((histLabel == 'X') || (frameDim > 1 && histLabel == 'Y') || (frameDim == 3 && histLabel == 'Z'))) checkEmptyRange(nullopt, userRangeMax);
  if (stillLog && ignoredRangeMin && !(axisLabel == 'Z' && frameDim == 1)) {
    ReportIgnored(fmt::format("The lower range ({:g}) of the {} axis of pad {}", *ignoredRangeMin, axisLabel, padID), "a log scale shows only positive values, the axis starts at its automatic minimum");
  }

  if (textFontTitle) axis_ptr->SetTitleFont(*textFontTitle);
  if (textSizeTitle) axis_ptr->SetTitleSize(*textSizeTitle);
  if (textColorTitle) axis_ptr->SetTitleColor(textColorTitle->ToIndex());
  if (textAlphaTitle) axis_ptr->SetTitleColor(TColor::GetColorTransparent(axis_ptr->GetTitleColor(), *textAlphaTitle));
  if (textFontLabel) axis_ptr->SetLabelFont(*textFontLabel);
  if (textSizeLabel) {
    // TGaxis::PaintAxis draws the alphanumeric bin labels of an x or y axis with a relative font at 0.66666 of the label size:
    // compensate, so the size set is the size drawn (the z labels of a palette are painted without this factor)
    const bool shrunkByRoot = axisLabel != 'Z' && axis_ptr->GetLabels() && axis_ptr->GetLabelFont() % 10 != 3;
    axis_ptr->SetLabelSize(shrunkByRoot ? *textSizeLabel / 0.66666f : *textSizeLabel);
  }
  // TGaxis::PaintAxis moves the numbers below a horizontal axis down by a multiple of the label size taken as a fraction of the pad
  // height, while ROOT sizes text by the shorter side of the pad: in a pad taller than wide they would sit too far from the axis
  if (axisLabel == 'X' && !axis_ptr->GetLabels() && axis_ptr->GetLabelFont() % 10 != 3 && !viewFrame) {
    const double_t width = pad_ptr->GetWw() * pad_ptr->GetAbsWNDC();
    const double_t height = pad_ptr->GetWh() * pad_ptr->GetAbsHNDC();
    if (height > width) {
      const double_t drop = (pad_ptr->GetLogx()) ? (axis_ptr->GetNoExponent() ? 0.82 : 1.15) : 0.8;
      axis_ptr->SetLabelOffset(static_cast<float_t>(axis_ptr->GetLabelOffset() - drop * axis_ptr->GetLabelSize() * (1. - width / height)));
    }
  }
  if (textColorLabel) axis_ptr->SetLabelColor(textColorLabel->ToIndex());
  if (textAlphaLabel) axis_ptr->SetLabelColor(TColor::GetColorTransparent(axis_ptr->GetLabelColor(), *textAlphaLabel));
  if (labelAngle) ApplyLabelAngle(axis_ptr, axisLabel, hbarFrame, padID, *labelAngle);
  // ROOT places a y title with offset 0 automatically next to the widest label, but the gap it leaves is the title size
  // read as a fraction of the pad width (see TGaxis::PaintAxis), i.e. it grows for pads that are wider than high.
  // With a pixel font the gap is the title height in every pad, so relative fonts are converted for the automatic placement.
  // Pixel sizes are stored unscaled (ApplyScale multiplies them by mScale), while the canvas already has its scaled size.
  // (not in a pad so small that the title is no higher than a pixel: such a size is no pixel size for ROOT, see CheckFontSizes)
  if (axisLabel == 'Y' && axis_ptr->GetTitleOffset() == 0.f && axis_ptr->GetTitleFont() % 10 <= 2 && axis_ptr->GetTitleSize() > 0.f && axis_ptr->GetTitleSize() < 1.f) {
    const auto [padWidthPixel, padHeightPixel] = PadSizePixel(pad_ptr);
    const auto pixelSize = static_cast<float_t>(axis_ptr->GetTitleSize() * std::min(padWidthPixel, padHeightPixel) / mScale);
    if (pixelSize > 1.f) {
      axis_ptr->SetTitleFont(axis_ptr->GetTitleFont() / 10 * 10 + 3);
      axis_ptr->SetTitleSize(pixelSize);
    }
  }
}

//**************************************************************************************************
/**
 * The settings of an axis, first those of pad 0 and then those of the pad: what ROOT's axis takes is set on it, the text attributes,
 * ranges and colours are returned merged (applied by ApplyAxisSettings).
 */
//**************************************************************************************************
PlotPainter::merged_axis_t PlotPainter::MergeAxisSettings(pad_state_t& padState, char axisLabel, TAxis* axis_ptr)
{
  const auto& padDefaults = padState.padDefaults;
  const auto& pad = padState.pad;
  const auto& padID = padState.padID;
  auto& pad_ptr = padState.pad_ptr;
  merged_axis_t merged{padState.textFont, padState.textSize, padState.textColor, padState.textAlpha, padState.textFont, padState.textSize, padState.textColor, padState.textAlpha};
  auto& textFontTitle = merged.textFontTitle;
  auto& textSizeTitle = merged.textSizeTitle;
  auto& textColorTitle = merged.textColorTitle;
  auto& textAlphaTitle = merged.textAlphaTitle;
  auto& textFontLabel = merged.textFontLabel;
  auto& textSizeLabel = merged.textSizeLabel;
  auto& textColorLabel = merged.textColorLabel;
  auto& textAlphaLabel = merged.textAlphaLabel;
  auto& labelAngle = merged.labelAngle;
  auto& userRangeMin = merged.userRangeMin;
  auto& userRangeMax = merged.userRangeMax;
  auto& userTitleOffset = merged.userTitleOffset;
  auto& userTitleCenter = merged.userTitleCenter;
  auto& axisColor = merged.axisColor;
  auto& axisAlpha = merged.axisAlpha;
  for (const auto* axisSettings : AxisSettings(pad, padDefaults, axisLabel)) {
    const auto& axisLayout = *axisSettings;
    if (axisLayout.GetTitle()) axis_ptr->SetTitle((*axisLayout.GetTitle()).data());

    if (axisLayout.GetTitleFont()) textFontTitle = axisLayout.GetTitleFont();
    if (axisLayout.GetLabelFont()) textFontLabel = axisLayout.GetLabelFont();

    if (axisLayout.GetTitleColor()) textColorTitle = axisLayout.GetTitleColor();
    if (axisLayout.GetLabelColor()) textColorLabel = axisLayout.GetLabelColor();

    if (axisLayout.GetTitleAlpha()) textAlphaTitle = axisLayout.GetTitleAlpha();
    if (axisLayout.GetLabelAlpha()) textAlphaLabel = axisLayout.GetLabelAlpha();

    if (axisLayout.GetTitleSize()) textSizeTitle = axisLayout.GetTitleSize();
    if (axisLayout.GetLabelSize()) textSizeLabel = axisLayout.GetLabelSize();
    if (axisLayout.GetLabelAngle()) labelAngle = axisLayout.GetLabelAngle();

    if (axisLayout.GetTitleCenter()) {
      axis_ptr->CenterTitle(*axisLayout.GetTitleCenter());
      userTitleCenter = true;
    }
    if (axisLayout.GetLabelCenter()) axis_ptr->CenterLabels(*axisLayout.GetLabelCenter());

    if (axisLayout.GetAxisColor()) axisColor = axisLayout.GetAxisColor();
    if (axisLayout.GetAxisAlpha()) axisAlpha = axisLayout.GetAxisAlpha();

    if (axisLayout.GetTitleOffset()) {
      axis_ptr->SetTitleOffset(*axisLayout.GetTitleOffset());
      userTitleOffset = true;
    }
    if (axisLayout.GetLabelOffset()) axis_ptr->SetLabelOffset(*axisLayout.GetLabelOffset());

    if (axisLayout.GetTickLength()) axis_ptr->SetTickLength(*axisLayout.GetTickLength());
    if (axisLayout.GetMaxDigits()) axis_ptr->SetMaxDigits(*axisLayout.GetMaxDigits());

    if (axisLayout.GetNumDivisions()) axis_ptr->SetNdivisions(*axisLayout.GetNumDivisions());

    if (axisLayout.GetOppositeTicks()) {
      if (axisLabel == 'X') {
        pad_ptr->SetTickx(*axisLayout.GetOppositeTicks());
      } else if (axisLabel == 'Y') {
        pad_ptr->SetTicky(*axisLayout.GetOppositeTicks());
      }
    }
    if (axisLayout.GetNoExponent()) {
      axis_ptr->SetNoExponent(*axisLayout.GetNoExponent());
    }
    if (axisLayout.GetMoreLogLabels()) {
      axis_ptr->SetMoreLogLabels(*axisLayout.GetMoreLogLabels());
    }
    if (axisLayout.GetTimeFormat()) {
      axis_ptr->SetTimeDisplay(1);
      axis_ptr->SetTimeFormat((*axisLayout.GetTimeFormat()).data());
    }
    if (axisLayout.GetTickOrientation()) {
      axis_ptr->SetTicks((*axisLayout.GetTickOrientation()).data());
    }

    // the ranges are applied below, once the default and pad-specific settings are merged
    if (axisLayout.GetMinRange()) userRangeMin = axisLayout.GetMinRange();
    if (axisLayout.GetMaxRange()) userRangeMax = axisLayout.GetMaxRange();

    if (axisLayout.GetLog() && *axisLayout.GetLog() && padState.polargram && axisLabel != 'Z') {
      ReportIgnored(fmt::format("The log scale of the {} axis of pad {}", axisLabel, padID), "a polar grid has no x and y axes");
    } else if (axisLayout.GetLog()) {
      if (axisLabel == 'X') {
        pad_ptr->SetLogx(*axisLayout.GetLog());
      } else if (axisLabel == 'Y') {
        pad_ptr->SetLogy(*axisLayout.GetLog());
      } else if (axisLabel == 'Z') {
        pad_ptr->SetLogz(*axisLayout.GetLog());
      }
    }
    if (axisLabel != 'Z' && (axisLayout.GetColorScaleOffset() || axisLayout.GetColorScaleWidth())) {
      ReportIgnored(fmt::format("The colour scale offset or width of the {} axis", axisLabel), "only the Z axis (C of a 3d histogram) has a colour scale");
    }
    if (axisLabel == 'Z' && (axisLayout.GetGrid() || axisLayout.GetOppositeTicks())) {
      ReportIgnored("A grid or opposite ticks of the Z axis", "ROOT draws them on X and Y only", true);
    }
    if (axisLayout.GetGrid()) {
      if (axisLabel == 'X') {
        pad_ptr->SetGridx(*axisLayout.GetGrid());
      } else if (axisLabel == 'Y') {
        pad_ptr->SetGridy(*axisLayout.GetGrid());
      }
    }
  }
  return merged;
}

//**************************************************************************************************
/**
 * The smallest positive value of the data drawn inside the frame's ranges (the binned axes are set before), infinity if there is none:
 * GetMinimum(0.) would return the stored minimum (which every graph frame has).
 */
//**************************************************************************************************
double_t PlotPainter::PositiveMinimumInFrame(TH1* axisHist_ptr, const optional<vector<array<double_t, 3>>>& graphPositivePoints,
                                             const optional<vector<array<double_t, 5>>>& polyPositiveBins)
{
  const int32_t frameDim = axisHist_ptr->GetDimension();
  double_t positiveMinimum = std::numeric_limits<double_t>::infinity();
  const TAxis* xAxis = axisHist_ptr->GetXaxis();
  const TAxis* yAxis = axisHist_ptr->GetYaxis();
  const auto binRange = [](const TAxis* axis) { return std::make_pair(std::max(axis->GetFirst(), 1), std::min(axis->GetLast(), axis->GetNbins())); };
  if (graphPositivePoints) {
    // the frame of a 1d graph has its x axis set to the range (a point counts where its x error bar reaches into it), that of a
    // 2d graph its bins selected
    const auto inRange = [&](const TAxis* axis, double_t low, double_t high) {
      const auto [first, last] = binRange(axis);
      return high >= axis->GetBinLowEdge(first) && low <= axis->GetBinUpEdge(last);
    };
    for (const auto& [a, b, value] : *graphPositivePoints) {
      const bool shown = (frameDim == 1) ? inRange(xAxis, a, b) : inRange(xAxis, a, a) && inRange(yAxis, b, b);
      if (shown) positiveMinimum = std::min(positiveMinimum, value);
    }
  } else if (polyPositiveBins) {
    // the polygons reaching into the x and y ranges of the frame
    const auto [firstX, lastX] = binRange(xAxis);
    const auto [firstY, lastY] = binRange(yAxis);
    for (const auto& [x0, x1, y0, y1, content] : *polyPositiveBins) {
      const bool shownX = x1 >= xAxis->GetBinLowEdge(firstX) && x0 <= xAxis->GetBinUpEdge(lastX);
      if (shownX && y1 >= yAxis->GetBinLowEdge(firstY) && y0 <= yAxis->GetBinUpEdge(lastY)) positiveMinimum = std::min(positiveMinimum, content);
    }
  } else {
    const auto [firstX, lastX] = binRange(xAxis);
    const auto [firstY, lastY] = (frameDim > 1) ? binRange(yAxis) : std::make_pair(0, 0);
    const auto [firstZ, lastZ] = (frameDim > 2) ? binRange(axisHist_ptr->GetZaxis()) : std::make_pair(0, 0);
    for (int32_t binZ = firstZ; binZ <= lastZ; ++binZ) {
      for (int32_t binY = firstY; binY <= lastY; ++binY) {
        for (int32_t binX = firstX; binX <= lastX; ++binX) {
          const double_t content = axisHist_ptr->GetBinContent(binX, binY, binZ);
          if (content > 0.) positiveMinimum = std::min(positiveMinimum, content);
        }
      }
    }
  }
  return positiveMinimum;
}

//**************************************************************************************************
/**
 * The angle of the labels of an axis: only the bin labels of an x axis drawn horizontally can be tilted.
 */
//**************************************************************************************************
void PlotPainter::ApplyLabelAngle(TAxis* axis_ptr, char axisLabel, bool hbarFrame, uint8_t padID, float_t angle)
{
  // with horizontal bars the bin labels are on the vertical axis, where TGaxis paints them horizontally (angle 0, as on a y axis)
  if (axisLabel == 'X' && !hbarFrame && axis_ptr->GetLabels()) {
    // TGaxis::PaintAxis knows four orientations of the bin labels (the bits LabelsOption sets), each with the alignment that fits
    // it; another angle is given to every label (ChangeLabel numbers them by bin, takes only angles >= 0) with the alignment
    // ROOT uses for its tilted ones: a label rising to the right ends at its tick, a falling one starts there
    const std::array<std::pair<float_t, TAxis::EStatusBits>, 4> orientations{
      {{0.f, TAxis::kLabelsHori}, {90.f, TAxis::kLabelsVert}, {20.f, TAxis::kLabelsUp}, {-20.f, TAxis::kLabelsDown}}};
    bool fixed{};
    for (const auto& [fixedAngle, bit] : orientations) {
      axis_ptr->SetBit(bit, angle == fixedAngle);
      fixed = fixed || angle == fixedAngle;
    }
    if (!fixed) {
      const float_t positive = std::fmod(std::fmod(angle, 360.f) + 360.f, 360.f);
      for (int32_t bin = 1; bin <= axis_ptr->GetNbins(); ++bin) {
        axis_ptr->ChangeLabel(bin, positive, -1., (positive < 180.f) ? 32 : 12);
      }
    }
  } else {
    logger::warning("The label angle of the {} axis of pad {} is not applied: ROOT tilts only the bin labels of an x axis drawn horizontally.", axisLabel, padID);
  }
}

//**************************************************************************************************
/**
 * The options of 2d graphs that paint the Delaunay triangles (TRI...) or the points (P except POL, SPH and PSR, LINE, ERR) in 3d,
 * as TGraph2D::Paint decides it.
 */
//**************************************************************************************************
void PlotPainter::Paints3dGraph(const string& option, bool& triangles, bool& points)
{
  TString lower(option);
  lower.ToLower();
  triangles = lower.Contains("tri");
  points = (lower.Contains("p") && !lower.Contains("pol") && !lower.Contains("sph") && !lower.Contains("psr")) || lower.Contains("line") || lower.Contains("err");
}

//**************************************************************************************************
/**
 * Filled contours: CONT0, CONT4 and plain CONT, which ROOT paints as CONT0 (CONT1 to CONT3 and CONT5 are lines).
 */
//**************************************************************************************************
bool PlotPainter::IsFilledContour(const string& option)
{
  TString upper(option);
  upper.ToUpper();
  for (Ssiz_t pos = upper.Index("CONT"); pos != kNPOS; pos = upper.Index("CONT", pos + 4)) {
    const char next = (pos + 4 < upper.Length()) ? upper[pos + 4] : '\0';
    if (next < '0' || next > '9' || next == '0' || next == '4') return true;
  }
  return false;
}

//**************************************************************************************************
/**
 * A flat polar drawing (COL with POL, see THistPainter::PaintColorLevels): x is the angle, y the radius of a disc filling the frame,
 * each cell a TCrown outlined with the line attributes of the data.
 */
//**************************************************************************************************
bool PlotPainter::IsFlatPolar(const string& option)
{
  TString upper(option);
  upper.ToUpper();
  return upper.Contains("POL") && upper.Contains("COL") && !upper.Contains("LEGO") && !upper.Contains("SURF");
}

//**************************************************************************************************
/**
 * The colour boxes of a 3d histogram (BOX2, which COL stands for, see THistPainter::PaintH3): every face turned to the viewer
 * is outlined with the line attributes of the data.
 */
//**************************************************************************************************
bool PlotPainter::IsColorBoxes3d(const string& option)
{
  TString upper(option);
  upper.ToUpper();
  return upper.Contains("BOX2") || upper.Contains("COL");
}

//**************************************************************************************************
/**
 * The 3d views of 2d data (THistPainter::PaintLego, PaintSurface, TGraph2DPainter::PaintTriangles).
 */
//**************************************************************************************************
bool PlotPainter::IsView3d(const string& option)
{
  TString upper(option);
  upper.ToUpper();
  return upper.Contains("LEGO") || upper.Contains("SURF") || upper.Contains("TRI");
}

//**************************************************************************************************
/**
 * A function from an input is drawn where it is defined (its range, within the frame), one given as formula in the plot definition spans the frame;
 * a user range overrides both, except beyond the range of a sampled function.
 */
//**************************************************************************************************
std::pair<double_t, double_t> PlotPainter::FuncRange(const item_state_t& state, char axisLabel, double_t frameMin, double_t frameMax, double_t funcMin, double_t funcMax,
                                                     const optional<double_t>& userMin, const optional<double_t>& userMax)
{
  const auto& data = state.data;
  const bool isSampledFunc = state.isSampledFunc;

  double_t min = frameMin;
  double_t max = frameMax;
  if (data->GetDataSource() != kUserFunctions && funcMin < frameMax && funcMax > frameMin) {
    min = std::max(min, funcMin);
    max = std::min(max, funcMax);
  }
  // one end set beyond the other end of the range (a formula has ROOT's range [0, 1] until it spans a frame): the other end moves
  // along, keeping the width of the range
  const double_t width = max - min;
  if (userMin) min = *userMin;
  if (userMax) max = *userMax;
  if (!(min < max) && (userMin.has_value() != userMax.has_value()) && width > 0.) {
    if (userMin)
      max = min + width;
    else
      min = max - width;
  }
  if (isSampledFunc && (min < funcMin || max > funcMax)) {
    if (userMin || userMax) Warn(state, "Function {} has no values outside of [{:g}, {:g}] in {}: it is stored as values sampled over this range.", DataName(*data), funcMin, funcMax, axisLabel);
    min = std::max(min, funcMin);
    max = std::min(max, funcMax);
  }
  return std::make_pair(min, max);
}

//**************************************************************************************************
/**
 * A function that is NaN over part of [min, max] (sqrt(x) over negative x) cannot be painted by ROOT: the pad range becomes NaN, or
 * the curve runs along the frame edge. It is drawn over the part where it is a number (its ends found by bisection), if that is one
 * piece; infinities (log(x) at 0) are painted by ROOT and kept. Reported once: for a function giving the frame when the frame is made
 * (the function is then drawn over the frame's range).
 */
//**************************************************************************************************
std::pair<double_t, double_t> PlotPainter::FiniteRange(const item_state_t& state, TF1* func, double_t min, double_t max, bool forFrame)
{
  const warn_at_t at{forFrame};
  const int32_t nSamples = std::max(func->GetNpx(), 2) + 1;
  const double_t step = (max - min) / (nSamples - 1);
  auto isNaN = [&](double_t x) { return std::isnan(func->Eval(x)); };
  // a single NaN sample between numbers is a point ROOT draws over (sin(x)/x at 0), a longer run of them a gap it cannot draw
  int32_t first{-1}, last{-1};
  bool gap{};
  for (int32_t i = 0; i < nSamples; ++i) {
    if (isNaN(min + i * step)) continue;
    if (last >= 0 && last < i - 2) gap = true;
    if (first < 0) first = i;
    last = i;
  }
  if (first == 0 && last == nSamples - 1 && !gap) return {min, max};
  if (first < 0) {
    Warn(at, state, "Function {} is NaN in all of [{:g}, {:g}]: ROOT cannot draw it, give it a range where it is a number (SetRangeX).",
         DataName(*state.data), min, max);
    return {min, max};
  }
  if (gap) {
    Warn(at, state, "Function {} is NaN in parts of [{:g}, {:g}] that are not one piece: ROOT cannot draw it, give it a range where it is a number (SetRangeX).",
         DataName(*state.data), min, max);
    return {min, max};
  }
  // the end between a sample giving NaN (outside) and one giving a number (inside)
  auto bisect = [&](double_t outside, double_t inside) {
    for (int32_t k = 0; k < 60; ++k) {
      const double_t middle = 0.5 * (outside + inside);
      (isNaN(middle) ? outside : inside) = middle;
    }
    return inside;
  };
  const double_t newMin = (first > 0) ? bisect(min + (first - 1) * step, min + first * step) : min;
  const double_t newMax = (last < nSamples - 1) ? bisect(min + (last + 1) * step, min + last * step) : max;
  Warn(at, state, "Function {} is NaN in parts of [{:g}, {:g}]: drawn over [{:g}, {:g}], where it is a number.", DataName(*state.data), min, max, newMin, newMax);
  return {newMin, newMax};
}

//**************************************************************************************************
/**
 * A warning about the data, given once: not for the frame copy of the first data (index 0) unless it is about the frame, nor for an
 * input prepared a second time.
 */
//**************************************************************************************************
template <typename... Args>
void PlotPainter::Warn(const item_state_t& state, Args&&... args)
{
  Warn(warn_at_t{}, state, std::forward<Args>(args)...);
}
template <typename... Args>
void PlotPainter::Warn(warn_at_t at, const item_state_t& state, Args&&... args)
{
  if ((state.padState.dataIndex != 0 || at.frame) && !state.repeated) logger::warning(std::forward<Args>(args)...);
}

//**************************************************************************************************
/**
 * The name of data in messages: name:source as in the plot definition (without request and projection), a formula of the plot
 * definition by itself; points added with AddPoints are stored under their coordinates, which are named by their label or their number
 * and x range instead.
 */
//**************************************************************************************************
string PlotPainter::DataName(const string& name, const string& dataSource, const optional<string>& label)
{
  if (dataSource == kUserFunctions) return name;
  if (dataSource != kUserGraphs) return name + ":" + dataSource;
  if (label && !label->empty()) return fmt::format("points '{}'", *label);
  const string xValues = name.substr(0, name.find(';'));
  const size_t lastComma = xValues.rfind(',');
  const size_t nPoints = std::count(xValues.begin(), xValues.end(), ',') + 1;
  return fmt::format("points ({} at x = {} to {})", nPoints, xValues.substr(0, xValues.find(',')), (lastComma == string::npos) ? xValues : xValues.substr(lastComma + 1));
}
// a ratio by its numerator and denominator
string PlotPainter::DataName(const Plot::Pad::Data& data)
{
  const string name = DataName(data.GetName(), data.GetDataSource(), data.GetLegendLabel());
  if (data.GetType() != "ratio") return name;
  const auto& ratio = static_cast<const Plot::Pad::Ratio&>(data);
  return name + " / " + DataName(ratio.GetDenomName(), ratio.GetDenomDataSource());
}

//**************************************************************************************************
/**
 * Functions stored with an input histogram or graph (fit results) do not follow modifiers or divisions: not drawn then.
 */
//**************************************************************************************************
template <typename ObjT>
void PlotPainter::DropStoredFunctions(item_state_t& state, ObjT* ptr, const char* reason)
{
  using T = std::remove_pointer_t<decltype(ptr)>;
  if constexpr (std::is_base_of_v<TH1, T> || std::is_base_of_v<TGraph, T>) {
    TList* functions = ptr->GetListOfFunctions();
    if (!functions) return;
    for (TObjLink* link = functions->FirstLink(); link;) {
      TObject* obj = link->GetObject();
      link = link->Next();
      if (!obj->InheritsFrom(TF1::Class())) continue;
      Warn(state, "The function {} stored with {} is not drawn: it does not follow the {}.", obj->GetName(), ptr->GetName(), reason);
      delete functions->Remove(obj);
    }
  }
}

//**************************************************************************************************
/**
 * Applies the data modifiers m to ptr (plain data, ratio inputs and ratio result).
 */
//**************************************************************************************************
template <typename PtrT>
void PlotPainter::ApplyModifiers(item_state_t& state, PtrT& ptr, const Plot::Pad::Data::modify_t& m)
{
  using ptr_type = std::decay_t<decltype(ptr)>;
  // only modifiers that change something drop the stored fits (not DivideBinWidth(false), Scale(1), Rebin(1), nor a
  // scale factor that is not positive, which the setter refuses)
  auto changes = [](const auto& value, auto neutral) { return value && *value != neutral; };
  auto scales = [](const optional<double_t>& factor) { return factor && *factor != 1.; };
  if (m.scaleBinWidthNorm || m.normMaximum || m.normColumns || m.cumulative || m.divideBinWidth.value_or(false) || scales(m.scaleFactor) ||
      changes(m.rebinGroupX, 1) || changes(m.rebinGroupY, 1) || changes(m.rebinGroupZ, 1) || m.rebinEdgesX || m.rebinEdgesY || m.rebinEdgesZ || scales(m.scaleAxisX) ||
      scales(m.scaleAxisY) || scales(m.scaleAxisZ) || changes(m.nIterSmooth, 0))
    DropStoredFunctions(state, ptr, "modifiers of the data");
  ScaleDataAxis(state, ptr, 0, m.scaleAxisX);
  ScaleDataAxis(state, ptr, 1, m.scaleAxisY);
  ScaleDataAxis(state, ptr, 2, m.scaleAxisZ);

  if constexpr (is_hist<ptr_type>()) {
    RebinHist(state, ptr, m);
    RebinToEdges(state, ptr, m);
    const bool rebinsX = m.rebinGroupX || m.rebinEdgesX;
    const bool rebinsY = m.rebinGroupY || m.rebinEdgesY;
    const bool rebinsZ = m.rebinGroupZ || m.rebinEdgesZ;
    // ROOT keeps all labels of a rebinned axis: an axis that can extend is doubled to show them when painted (or its overflow is set)
    if ((rebinsX && ptr->GetXaxis()->GetLabels()) || (rebinsY && ptr->GetYaxis()->GetLabels()) || (rebinsZ && ptr->GetZaxis()->GetLabels())) {
      ptr->SetCanExtend(TH1::kNoAxis);
    }
    const bool isDensity = DivideByBinWidth(state, ptr, m);
    SmoothHist(state, ptr, m);
    NormalizeHist(state, ptr, m, isDensity);
  } else if constexpr (is_graph_1d<ptr_type>()) {
    ApplyGraphModifiers(state, ptr, m);
  } else if constexpr (is_graph_2d<ptr_type>()) {
    ApplyGraph2DModifiers(state, ptr, m);
  } else if constexpr (is_func<ptr_type>()) {
    ApplyFuncModifiers(state, ptr, m);
  }
}

//**************************************************************************************************
/**
 * Reports a modifier of the data that is ignored, and why.
 */
//**************************************************************************************************
void PlotPainter::IgnoreModifier(item_state_t& state, const TObject* obj, const string& setting, const string& reason)
{
  ReportIgnored(state, setting + " of " + obj->GetName(), reason);
}

//**************************************************************************************************
/**
 * Reports a requested modifier the type of the data does not support.
 */
//**************************************************************************************************
void PlotPainter::WarnUnsupported(item_state_t& state, const TObject* obj, bool requested, const char* what)
{
  if (requested) IgnoreModifier(state, obj, what, fmt::format("it is not supported for a {}", obj->ClassName()));
}

//**************************************************************************************************
/**
 * Multiplies a factor of Scale or ScaleX/Y/Z into product (the setters take positive factors only).
 */
//**************************************************************************************************
void PlotPainter::MultiplyFactor(optional<double_t>& product, const optional<double_t>& factor)
{
  if (factor) product = product.value_or(1.) * *factor;
}

//**************************************************************************************************
/**
 * Scales an axis of the data by a factor of ScaleX/Y/Z; the axis of the values is scaled with Scale.
 */
//**************************************************************************************************
template <typename PtrT>
void PlotPainter::ScaleDataAxis(item_state_t& state, PtrT ptr, int16_t axisIndex, const optional<double_t>& factor)
{
  using ptr_type = std::decay_t<decltype(ptr)>;
  if (!factor) return;
  if constexpr (is_hist_1d<ptr_type>()) {
    if (axisIndex == 1) return;  // y is bin content here - equivalent to Scale()
  } else if constexpr (is_hist_2d<ptr_type>()) {
    if (axisIndex == 2) return;  // z is bin content here - equivalent to Scale()
  } else if constexpr (is_graph_1d<ptr_type>()) {
    if (axisIndex == 1) return;  // same operation as Scale() for a graph
  } else if constexpr (is_graph_2d<ptr_type>()) {
    if (axisIndex == 2) return;  // z is the value Scale() targets for a 2d graph
  } else if constexpr (is_func<ptr_type>()) {
    return;
  }
  if constexpr (is_hist_1d<ptr_type>()) {
    if (axisIndex == 2) {
      WarnUnsupported(state, ptr, true, "ScaleZ");
      return;
    }
    ScaleAxis(ptr, axisIndex, *factor);
  } else if constexpr (is_hist_2d<ptr_type>()) {
    if (dynamic_cast<TH2Poly*>(ptr)) {
      WarnUnsupported(state, ptr, true, (axisIndex == 0) ? "ScaleX" : "ScaleY");  // the polygons would stay where they are
      return;
    }
    ScaleAxis(ptr, axisIndex, *factor);
  } else if constexpr (is_hist_3d<ptr_type>()) {
    ScaleAxis(ptr, axisIndex, *factor);
  } else if constexpr (is_graph_1d<ptr_type>()) {
    if (axisIndex == 2) {
      WarnUnsupported(state, ptr, true, "ScaleZ");
      return;
    }
    ScaleGraphAxis(ptr, axisIndex, *factor);
  } else if constexpr (is_graph_2d<ptr_type>()) {
    ScaleGraphAxis(ptr, axisIndex, *factor);
  }
}

//**************************************************************************************************
/**
 * Rebins the axes of a histogram by groups of bins.
 */
//**************************************************************************************************
template <typename PtrT>
void PlotPainter::RebinHist(item_state_t& state, PtrT ptr, const Plot::Pad::Data::modify_t& m)
{
  using ptr_type = std::decay_t<decltype(ptr)>;
  const bool rebinsX = m.rebinGroupX || m.rebinEdgesX;
  const bool rebinsY = m.rebinGroupY || m.rebinEdgesY;
  const bool rebinsZ = m.rebinGroupZ || m.rebinEdgesZ;
  [[maybe_unused]] TH2Poly* poly = (is_hist_2d<ptr_type>()) ? dynamic_cast<TH2Poly*>(ptr) : nullptr;
  // ROOT merges the bins of a labelled axis but keeps the first labels, so the drawn categories are wrong
  auto warnLabelled = [&](const TAxis* axis, bool rebins, const char* what) {
    if (rebins && axis->GetLabels()) Warn(state, "{} on the labelled axis of {} mixes up the labels.", what, ptr->GetName());
  };
  warnLabelled(ptr->GetXaxis(), rebinsX, "RebinX");
  warnLabelled(ptr->GetYaxis(), rebinsY, "RebinY");
  warnLabelled(ptr->GetZaxis(), rebinsZ, "RebinZ");
  // ROOT moves the bins that make no complete group into the overflow (its warning does not say so): said here, ROOT's is silenced
  auto warnIncomplete = [&](const TAxis* axis, const optional<uint16_t>& group, const char* what) {
    // not where rebinning is refused below (TH2Poly, TProfile3D)
    if (group && *group > 0 && *group <= axis->GetNbins() && axis->GetNbins() % *group && !ptr->InheritsFrom(TH2Poly::Class()) &&
        !ptr->InheritsFrom(TProfile3D::Class())) {
      const int32_t left = axis->GetNbins() % *group;
      Warn(state, "{}({}): the {} bins of {} are no multiple of it, the last {} {} left out (the axis ends at {:g}).", what, *group, axis->GetNbins(),
           ptr->GetName(), (left == 1) ? "bin" : plural(left, "bin"), (left == 1) ? "is" : "are", axis->GetBinUpEdge(axis->GetNbins() / *group * *group));
    }
  };
  warnIncomplete(ptr->GetXaxis(), m.rebinGroupX, "RebinX");
  warnIncomplete(ptr->GetYaxis(), m.rebinGroupY, "RebinY");
  warnIncomplete(ptr->GetZaxis(), m.rebinGroupZ, "RebinZ");
  // ROOT refuses a group larger than the axis with an error: said here, that axis is left as it is
  auto rebinFits = [&](const TAxis* axis, const optional<uint16_t>& group, const char* what) {
    if (!group || *group <= axis->GetNbins()) return group.has_value();
    IgnoreModifier(state, ptr, fmt::format("{}({})", what, *group), fmt::format("it needs at least as many bins, the axis has {}", axis->GetNbins()));
    return false;
  };
  {  // ROOT's warnings silenced for the rebinning only
    auto quietRebin = ignore_root_messages_below(kError);
    if constexpr (is_hist_2d<ptr_type>()) {
      if (poly) {
        // a TH2Poly has no bins along its axes (ROOT aborts)
        WarnUnsupported(state, ptr, rebinsX, "RebinX");
        WarnUnsupported(state, ptr, rebinsY, "RebinY");
      } else {
        const bool rebinX = rebinFits(ptr->GetXaxis(), m.rebinGroupX, "RebinX");
        const bool rebinY = rebinFits(ptr->GetYaxis(), m.rebinGroupY, "RebinY");
        if (rebinX && rebinY) {
          ptr->Rebin2D(*m.rebinGroupX, *m.rebinGroupY);
        } else if (rebinX) {
          ptr->RebinX(*m.rebinGroupX);
        } else if (rebinY) {
          ptr->RebinY(*m.rebinGroupY);
        }
      }
      WarnUnsupported(state, ptr, rebinsZ, "RebinZ");
    } else if constexpr (is_hist_3d<ptr_type>()) {
      if (dynamic_cast<TProfile3D*>(ptr)) {
        // TProfile3D has no rebinning of its own: the one of TH3 leaves every bin empty (ROOT bug)
        WarnUnsupported(state, ptr, rebinsX || rebinsY || rebinsZ, "Rebinning");
      } else {
        if (rebinFits(ptr->GetXaxis(), m.rebinGroupX, "RebinX")) ptr->RebinX(*m.rebinGroupX);
        if (rebinFits(ptr->GetYaxis(), m.rebinGroupY, "RebinY")) ptr->RebinY(*m.rebinGroupY);
        if (rebinFits(ptr->GetZaxis(), m.rebinGroupZ, "RebinZ")) ptr->RebinZ(*m.rebinGroupZ);
      }
    } else {
      if (rebinFits(ptr->GetXaxis(), m.rebinGroupX, "RebinX")) ptr->RebinX(*m.rebinGroupX);
      WarnUnsupported(state, ptr, rebinsY, "RebinY");
      WarnUnsupported(state, ptr, rebinsZ, "RebinZ");
    }
  }
}

//**************************************************************************************************
/**
 * Rebins the axes of a histogram to new edges.
 */
//**************************************************************************************************
template <typename PtrT>
void PlotPainter::RebinToEdges(item_state_t& state, PtrT ptr, const Plot::Pad::Data::modify_t& m)
{
  using ptr_type = std::decay_t<decltype(ptr)>;
  [[maybe_unused]] TH2Poly* poly = (is_hist_2d<ptr_type>()) ? dynamic_cast<TH2Poly*>(ptr) : nullptr;
  // new edges must be bin edges of the axis (ROOT would add a cut bin to the new bin holding its centre): the axis's own are used,
  // since ROOT compares them exactly
  [[maybe_unused]] auto edgesFit = [&](const TAxis* axis, const optional<vector<double_t>>& edges, const char* what) -> optional<vector<double_t>> {
    if (!edges) return {};
    vector<double_t> fitted;
    fitted.reserve(edges->size());
    for (double_t edge : *edges) {
      const int32_t bin = std::clamp(axis->FindFixBin(edge), 1, axis->GetNbins());
      const double_t tolerance = 1e-3 * axis->GetBinWidth(bin);  // edges typed with a few digits (0.3333 for 1/3)
      const double_t low = axis->GetBinLowEdge(bin);
      const double_t up = axis->GetBinUpEdge(bin);
      const double_t match = (std::abs(edge - low) <= tolerance) ? low : (std::abs(edge - up) <= tolerance) ? up
                                                                                                            : NAN;
      if (std::isnan(match) || (!fitted.empty() && match == fitted.back())) {
        IgnoreModifier(state, ptr, what, fmt::format("{:g} is no bin edge of the axis (from {:g} to {:g}) or falls on the same one as the edge before", edge, axis->GetXmin(), axis->GetXmax()));
        return {};
      }
      fitted.push_back(match);
    }
    return fitted;
  };
  if (m.rebinEdgesX || m.rebinEdgesY || m.rebinEdgesZ) {
    auto quietRebin = ignore_root_messages_below(kError);
    if constexpr (is_hist_1d<ptr_type>()) {
      if (auto edges = edgesFit(ptr->GetXaxis(), m.rebinEdgesX, "RebinX")) {
        // ROOT rebins to new edges into a new histogram only: copied back into the data drawn
        std::unique_ptr<TH1> rebinned(ptr->Rebin(static_cast<int32_t>(edges->size()) - 1, ptr->GetName(), edges->data()));
        rebinned->SetDirectory(nullptr);
        const bool canDelete = ptr->TestBit(kCanDelete);  // TObject::Copy resets it on the target
        rebinned->Copy(*ptr);
        ptr->SetDirectory(nullptr);  // TH1::Copy appends the target to gDirectory
        ptr->SetBit(kCanDelete, canDelete);
      }
    } else if constexpr (is_one_of_v<ptr_type, TProfile2D*>()) {
      // ROOT has no rebinning of a 2d profile to new edges
      WarnUnsupported(state, ptr, m.rebinEdgesX.has_value(), "RebinX");
      WarnUnsupported(state, ptr, m.rebinEdgesY.has_value(), "RebinY");
    } else if (!poly && !dynamic_cast<TProfile3D*>(ptr)) {  // both said in RebinHist
      constexpr int32_t nDims = (is_hist_3d<ptr_type>()) ? 3 : 2;
      std::array<optional<vector<double_t>>, 3> edges{edgesFit(ptr->GetXaxis(), m.rebinEdgesX, "RebinX"),
                                                      edgesFit(ptr->GetYaxis(), m.rebinEdgesY, "RebinY"),
                                                      (nDims == 3) ? edgesFit(ptr->GetZaxis(), m.rebinEdgesZ, "RebinZ") : std::nullopt};
      if (edges[0] || edges[1] || edges[2]) {
        // ROOT rebins only 1d histograms to new edges: every cell (flows too) is added to the new cell holding it
        std::unique_ptr<TH1> old(static_cast<TH1*>(ptr->Clone()));
        old->SetDirectory(nullptr);
        TAxis* axes[3] = {ptr->GetXaxis(), ptr->GetYaxis(), ptr->GetZaxis()};
        const TAxis* oldAxes[3] = {old->GetXaxis(), old->GetYaxis(), old->GetZaxis()};
        for (int32_t i = 0; i < nDims; ++i) {
          if (edges[i]) continue;
          edges[i].emplace(oldAxes[i]->GetNbins() + 1);
          for (int32_t bin = 1; bin <= oldAxes[i]->GetNbins() + 1; ++bin)
            (*edges[i])[bin - 1] = oldAxes[i]->GetBinLowEdge(bin);
        }
        auto nBins = [&](int32_t i) { return static_cast<int32_t>(edges[i]->size()) - 1; };
        double_t stats[TH1::kNstat] = {};
        ptr->GetStats(stats);
        const double_t entries = ptr->GetEntries();
        if constexpr (nDims == 3) {
          ptr->SetBins(nBins(0), edges[0]->data(), nBins(1), edges[1]->data(), nBins(2), edges[2]->data());
        } else {
          ptr->SetBins(nBins(0), edges[0]->data(), nBins(1), edges[1]->data());
        }
        for (int32_t i = 0; i < nDims; ++i) {  // an axis left as it is keeps fixed bins
          if (nBins(i) == oldAxes[i]->GetNbins() && !oldAxes[i]->IsVariableBinSize()) axes[i]->Set(nBins(i), oldAxes[i]->GetXmin(), oldAxes[i]->GetXmax());
        }
        ptr->Reset("ICES");
        auto newBin = [&](int32_t i, int32_t bin) {
          if (bin == 0) return 0;
          if (bin > oldAxes[i]->GetNbins()) return nBins(i) + 1;
          return axes[i]->FindFixBin(oldAxes[i]->GetBinCenter(bin));
        };
        const TArrayD* oldSumw2 = (old->GetSumw2N()) ? old->GetSumw2() : nullptr;
        TArrayD* sumw2 = ptr->GetSumw2();
        for (int32_t cell = 0; cell < old->GetNcells(); ++cell) {
          int32_t x = 0, y = 0, z = 0;
          old->GetBinXYZ(cell, x, y, z);
          const int32_t target = ptr->GetBin(newBin(0, x), newBin(1, y), (nDims == 3) ? newBin(2, z) : 0);
          ptr->AddBinContent(target, old->GetBinContent(cell));
          if (oldSumw2) sumw2->fArray[target] += oldSumw2->fArray[cell];
        }
        ptr->PutStats(stats);
        ptr->SetEntries(entries);
      }
    }
  }
}

//**************************************************************************************************
/**
 * Divides the contents of a histogram by the bin widths (DivideBinWidth); true if they are a density then.
 */
//**************************************************************************************************
template <typename PtrT>
bool PlotPainter::DivideByBinWidth(item_state_t& state, PtrT ptr, const Plot::Pad::Data::modify_t& m)
{
  using ptr_type = std::decay_t<decltype(ptr)>;
  [[maybe_unused]] TH2Poly* poly = (is_hist_2d<ptr_type>()) ? dynamic_cast<TH2Poly*>(ptr) : nullptr;
  constexpr bool isProfileType = is_one_of_v<ptr_type, TProfile*, TProfile2D*>();
  const bool isProfile = isProfileType || dynamic_cast<TProfile3D*>(ptr);
  bool isDensity = m.scaleBinWidthNorm && *m.scaleBinWidthNorm;
  if (isProfile) {
    // ROOT does not divide the mean values of a profile by the bin widths
    WarnUnsupported(state, ptr, m.divideBinWidth && *m.divideBinWidth, "DivideBinWidth");
  } else if (m.divideBinWidth && *m.divideBinWidth) {
    if constexpr (is_hist_2d<ptr_type>()) {
      if (poly) {
        // TH1::Scale(1, "width") leaves a TH2Poly as it is: each polygon is divided by its area
        for (TObject* obj : *poly->GetBins()) {
          auto* polyBin = static_cast<TH2PolyBin*>(obj);
          const int32_t bin = polyBin->GetBinNumber();
          const double_t area = polyBin->GetArea();
          const double_t error = poly->GetBinError(bin);  // without stored errors the root of the content: read before it changes
          poly->SetBinContent(bin, (area > 0.) ? poly->GetBinContent(bin) / area : 0.);
          poly->SetBinError(bin, (area > 0.) ? error / area : 0.);
        }
      } else {
        ptr->Scale(1., "width");
      }
    } else {
      ptr->Scale(1., "width");
    }
    isDensity = true;
  }
  return isDensity;
}

//**************************************************************************************************
/**
 * Smooths a histogram (Smooth).
 */
//**************************************************************************************************
template <typename PtrT>
void PlotPainter::SmoothHist(item_state_t& state, PtrT ptr, const Plot::Pad::Data::modify_t& m)
{
  using ptr_type = std::decay_t<decltype(ptr)>;
  [[maybe_unused]] TH2Poly* poly = (is_hist_2d<ptr_type>()) ? dynamic_cast<TH2Poly*>(ptr) : nullptr;
  constexpr bool isProfileType = is_one_of_v<ptr_type, TProfile*, TProfile2D*>();
  bool smoothable = true;
  if constexpr (is_hist_3d<ptr_type>()) smoothable = false;  // ROOT smooths 1d and 2d histograms only
  if constexpr (is_hist_2d<ptr_type>()) smoothable = !poly;
  if (m.nIterSmooth && !smoothable) {
    WarnUnsupported(state, ptr, true, "Smooth");
  } else if (m.nIterSmooth) {
    // TH2::Smooth smooths once, whatever the number of times (ROOT warns about more): said here
    if (ptr->GetDimension() == 2 && *m.nIterSmooth > 1) {
      Warn(state, "Smooth({}) smooths 2d histogram {} once: ROOT smooths 2d histograms only once.", *m.nIterSmooth, ptr->GetName());
    }
    if constexpr (isProfileType) {
      // ROOT's Smooth would treat the sums stored in a profile as its contents: the mean values are smoothed instead,
      // over the filled bins only (an empty bin has no mean), keeping the entries and the spread (i.e. the error) of each bin
      double_t* sums = ptr->GetArray();                     // per bin: sum of weight * y
      double_t* sumsSquared = ptr->GetSumw2()->GetArray();  // per bin: sum of weight * y^2
      auto setMean = [&](int32_t bin, double_t newMean) {
        const double_t entries = ptr->GetBinEntries(bin);
        const double_t mean = sums[bin] / entries;
        sums[bin] = newMean * entries;
        sumsSquared[bin] += entries * (newMean * newMean - mean * mean);
      };
      if constexpr (is_one_of_v<ptr_type, TProfile*>()) {
        // the algorithm of TH1::Smooth, applied to the sequence of filled bins
        vector<int32_t> bins;
        vector<double_t> means;
        for (int32_t bin = 1; bin <= ptr->GetNbinsX(); ++bin) {
          if (ptr->GetBinEntries(bin) == 0.) continue;
          bins.push_back(bin);
          means.push_back(ptr->GetBinContent(bin));
        }
        if (means.size() < 3) {
          IgnoreModifier(state, ptr, "Smooth", "a profile needs at least 3 filled bins");
        } else {
          TH1::SmoothArray(static_cast<int32_t>(means.size()), means.data(), *m.nIterSmooth);
          for (size_t i = 0; i < bins.size(); ++i) {
            setMean(bins[i], means[i]);
          }
        }
      } else {
        // the kernel of TH2::Smooth, normalized to the filled bins it covers (empty bins do not pull the means towards zero)
        unique_ptr<TH2D> means(ptr->ProjectionXY("smoothedMeans", "e"));
        means->SetDirectory(nullptr);
        means->Sumw2(false);
        unique_ptr<TH2D> filled(static_cast<TH2D*>(means->Clone("smoothedFilled")));
        filled->SetDirectory(nullptr);
        for (int32_t bin = 0; bin < ptr->GetNcells(); ++bin) {
          filled->SetBinContent(bin, (ptr->GetBinEntries(bin) == 0.) ? 0. : 1.);
        }
        means->Smooth(1);  // once, see above
        filled->Smooth(1);
        for (int32_t bin = 0; bin < ptr->GetNcells(); ++bin) {
          if (ptr->GetBinEntries(bin) == 0. || ptr->IsBinUnderflow(bin) || ptr->IsBinOverflow(bin)) continue;
          setMean(bin, means->GetBinContent(bin) / filled->GetBinContent(bin));
        }
      }
    } else if (ptr->GetDimension() == 1 && ptr->GetNbinsX() < 3) {
      IgnoreModifier(state, ptr, "Smooth", "it needs at least 3 bins");
    } else if (ptr->GetDimension() == 2) {
      ptr->Smooth(1);  // once, see above
    } else {
      ptr->Smooth(*m.nIterSmooth);
    }
  }
}

//**************************************************************************************************
/**
 * Normalizes a histogram (Normalize, then Cumulative, then NormalizeToMaximum and the scale factors).
 */
//**************************************************************************************************
template <typename PtrT>
void PlotPainter::NormalizeHist(item_state_t& state, PtrT& ptr, const Plot::Pad::Data::modify_t& m, bool isDensity)
{
  optional<double_t> cumulativeEntries;  // of the input of Cumulative
  using ptr_type = std::decay_t<decltype(ptr)>;
  [[maybe_unused]] TH2Poly* poly = (is_hist_2d<ptr_type>()) ? dynamic_cast<TH2Poly*>(ptr) : nullptr;
  // Normalize and NormalizeToMaximum within a range in x: the bins reaching into it, as for the drawn range
  // (the axis range is set for the computation only; nullopt if the range contains no bins)
  // the integral or the maximum of the contents themselves: a range, minimum or maximum stored with the input (kept by the copy of
  // data marked SetDefinesFrame that draws the frame) must not enter, or the frame and the data drawn into it get different factors
  auto ofContents = [&](auto compute, bool inRangeOfX = false) -> double_t {
    struct stored_range_t {
      TAxis* axis;
      int32_t first;
      int32_t last;
    };
    std::vector<stored_range_t> storedRanges;
    for (TAxis* axis : {ptr->GetXaxis(), ptr->GetYaxis(), ptr->GetZaxis()}) {
      if ((axis == ptr->GetXaxis() && inRangeOfX) || !axis->TestBit(TAxis::kAxisRange)) continue;
      storedRanges.push_back({axis, axis->GetFirst(), axis->GetLast()});
      axis->SetRange();
    }
    const double_t storedMinimum = ptr->GetMinimumStored();
    const double_t storedMaximum = ptr->GetMaximumStored();
    ptr->SetMinimum();
    ptr->SetMaximum();
    const double_t result = compute();
    ptr->SetMinimum(storedMinimum);
    ptr->SetMaximum(storedMaximum);
    for (const stored_range_t& stored : storedRanges)
      stored.axis->SetRange(stored.first, stored.last);
    return result;
  };
  auto inRangeX = [&](const optional<double_t>& min, const optional<double_t>& max, const char* modifier, auto compute) -> optional<double_t> {
    if (!min && !max) return ofContents(compute);
    if constexpr (is_hist_2d<ptr_type>()) {
      if (poly) {
        // a TH2Poly ignores the ranges of its axes: the sum or largest content of the polygons with their centre in the range, those drawn
        // with that range (DataRanges)
        const bool maximum = (std::string_view(modifier) == "NormalizeToMaximum");
        optional<double_t> result;
        for (TObject* obj : *poly->GetBins()) {
          auto* polyBin = static_cast<TH2PolyBin*>(obj);
          const double_t centre = 0.5 * (polyBin->GetXMin() + polyBin->GetXMax());
          if ((min && centre < *min) || (max && centre > *max)) continue;
          const double_t content = poly->GetBinContent(polyBin->GetBinNumber()) * ((!maximum && isDensity) ? polyBin->GetArea() : 1.);
          result = (maximum) ? std::max(result.value_or(content), content) : result.value_or(0.) + content;
        }
        if (!result) IgnoreModifier(state, ptr, modifier, "its range contains no bins");
        return result;
      }
    }
    TAxis* axis = ptr->GetXaxis();
    auto [first, last] = BinRange(axis, min, max);
    first = std::max(first, 1);
    last = std::min(last, axis->GetNbins());
    if (first > last) {
      IgnoreModifier(state, ptr, modifier, "its range contains no bins");
      return nullopt;
    }
    const int32_t oldFirst = axis->GetFirst();
    const int32_t oldLast = axis->GetLast();
    const bool hadRange = axis->TestBit(TAxis::kAxisRange);
    axis->SetRange(first, last);
    const double_t result = ofContents(compute, true);
    axis->SetRange(oldFirst, oldLast);
    axis->SetBit(TAxis::kAxisRange, hadRange);
    return result;
  };

  // normalize to the integral before Cumulative, then normalized distribution results in CDF ending at 1
  if (m.scaleBinWidthNorm) {
    string scaleMode = (isDensity) ? "width" : "";
    const optional<double_t> integral = inRangeX(m.normMin, m.normMax, "Normalize", [&]() { return ptr->Integral(scaleMode.data()); });
    if (integral) {
      if (*integral == 0.) {
        Warn(state, "Cannot normalize {} because its integral is zero.", ptr->GetName());
      } else {
        ptr->Scale(1. / *integral);
      }
    }
  }

  // NormalizeColumns and NormalizeRows: the contents at one x (at one y) sum up to 1; for a density they integrate to 1 along the slice
  if (m.normColumns) {
    const char* modifier = (*m.normColumns) ? "NormalizeColumns" : "NormalizeRows";
    if constexpr (is_one_of_v<ptr_type, TH2*>()) {
      if (poly) {
        WarnUnsupported(state, ptr, true, modifier);
      } else {
        const bool columns = *m.normColumns;
        const TAxis* along = (columns) ? ptr->GetYaxis() : ptr->GetXaxis();
        const int32_t nSlices = (columns) ? ptr->GetNbinsX() : ptr->GetNbinsY();
        if (!ptr->GetSumw2N()) ptr->Sumw2();
        int32_t nZeroSums{};  // slices with contents that sum up to zero (e.g. after a subtraction): left as they are
        for (int32_t slice = 1; slice <= nSlices; ++slice) {
          auto bin = [&](int32_t i) { return (columns) ? ptr->GetBin(slice, i) : ptr->GetBin(i, slice); };
          double_t sum = 0.;
          double_t sumAbs = 0.;
          for (int32_t i = 1; i <= along->GetNbins(); ++i) {
            const double_t term = ptr->GetBinContent(bin(i)) * ((isDensity) ? along->GetBinWidth(i) : 1.);
            sum += term;
            sumAbs += std::abs(term);
          }
          // zero also where the contents cancel up to rounding (0.1 + 0.2 - 0.3): dividing by what is left would blow them up
          if (std::abs(sum) <= 1e-12 * sumAbs) {
            if (sumAbs > 0.) ++nZeroSums;
            continue;  // an empty slice stays empty
          }
          for (int32_t i = 0; i <= along->GetNbins() + 1; ++i) {
            ptr->SetBinContent(bin(i), ptr->GetBinContent(bin(i)) / sum);
            ptr->SetBinError(bin(i), ptr->GetBinError(bin(i)) / std::abs(sum));
          }
        }
        if (nZeroSums > 0) {
          Warn(state, "Cannot normalize {} of {} ({}): the contents sum up to zero there, they are left as they are.", plural(nZeroSums, (columns) ? "column" : "row"), ptr->GetName(), modifier);
        }
      }
    } else {
      WarnUnsupported(state, ptr, true, modifier);
    }
  }

  if constexpr (is_hist_1d<ptr_type>()) {
    if (m.cumulative) {
      if constexpr (is_one_of_v<ptr_type, TProfile*>()) {
        IgnoreModifier(state, ptr, "Cumulative", "it is not supported for a profile, whose contents are means");
      } else {
        if (isDensity) {
          // the running sum of a density has to be weighted with the bin widths to yield its integral
          for (int32_t i = 1; i <= ptr->GetNbinsX(); ++i) {
            double_t width = ptr->GetBinWidth(i);
            ptr->SetBinContent(i, ptr->GetBinContent(i) * width);
            ptr->SetBinError(i, ptr->GetBinError(i) * width);
          }
        }
        // summed over the whole axis also for the copy that draws a frame (ROOT sums within a range stored with the input)
        TAxis* summedAxis = ptr->GetXaxis();
        const bool hadRange = summedAxis->TestBit(TAxis::kAxisRange);
        const int32_t storedFirst = summedAxis->GetFirst();
        const int32_t storedLast = summedAxis->GetLast();
        summedAxis->SetRange();
        cumulativeEntries = ptr->GetEntries();
        TH1* cumulativeHist = ptr->GetCumulative(*m.cumulative, "");  // under the name of the data (ROOT appends _cumulative)
        if (hadRange) cumulativeHist->GetXaxis()->SetRange(storedFirst, storedLast);
        cumulativeHist->SetDirectory(nullptr);
        cumulativeHist->SetBit(kCanDelete);
        MoveRecords(ptr, cumulativeHist);
        delete ptr;
        ptr = cumulativeHist;
      }
    }
  } else {
    WarnUnsupported(state, ptr, m.cumulative.has_value(), "Cumulative");
  }
  // remaining factors act on the final shape (NormalizeToMaximum after Cumulative -> CDF ending at 1)
  optional<double_t> scaleFactor;
  if (m.normMaximum && *m.normMaximum) {
    const optional<double_t> maximum = inRangeX(m.normMaximumMin, m.normMaximumMax, "NormalizeToMaximum", [&]() { return ptr->GetMaximum(); });
    if (maximum) {
      if (*maximum == 0.) {
        Warn(state, "Cannot normalize {} to maximum because it is zero.", ptr->GetName());
      } else {
        scaleFactor = 1. / *maximum;
      }
    }
  }
  MultiplyFactor(scaleFactor, m.scaleFactor);
  if constexpr (is_hist_1d<ptr_type>()) {
    MultiplyFactor(scaleFactor, m.scaleAxisY);
  } else if constexpr (is_hist_2d<ptr_type>()) {
    MultiplyFactor(scaleFactor, m.scaleAxisZ);
  }
  if (scaleFactor) ptr->Scale(*scaleFactor);
  // ROOT gives a summed histogram no entries, and TH1::Scale then stores no errors for it: the entries of the input are set after the scaling
  if (cumulativeEntries) ptr->SetEntries(*cumulativeEntries);
}

//**************************************************************************************************
/**
 * Applies the modifiers to a graph.
 */
//**************************************************************************************************
template <typename PtrT>
void PlotPainter::ApplyGraphModifiers(item_state_t& state, PtrT ptr, const Plot::Pad::Data::modify_t& m)
{
  const bool rebinsX = m.rebinGroupX || m.rebinEdgesX;
  const bool rebinsY = m.rebinGroupY || m.rebinEdgesY;
  const bool rebinsZ = m.rebinGroupZ || m.rebinEdgesZ;
  WarnUnsupported(state, ptr, rebinsX, "RebinX");
  WarnUnsupported(state, ptr, rebinsY, "RebinY");
  WarnUnsupported(state, ptr, rebinsZ, "RebinZ");
  WarnUnsupported(state, ptr, m.divideBinWidth && *m.divideBinWidth, "DivideBinWidth");
  WarnUnsupported(state, ptr, m.showOverflowBins.has_value(), "ShowOverflowBins");
  WarnUnsupported(state, ptr, m.cumulative.has_value(), "Cumulative");
  WarnUnsupported(state, ptr, m.normColumns.has_value(), (m.normColumns.value_or(true)) ? "NormalizeColumns" : "NormalizeRows");
  if (m.nIterSmooth) {
    if (ptr->GetN() < 4) {
      IgnoreModifier(state, ptr, "Smooth", fmt::format("it needs at least 4 points, the graph has {}", ptr->GetN()));
    } else {
      SortGraph(ptr);
      TGraphSmooth smoother;
      for (uint16_t iter = 0; iter < *m.nIterSmooth; ++iter) {
        TGraph* smoothGraph = smoother.SmoothSuper(ptr);
        for (int32_t i = 0; i < ptr->GetN(); ++i) {
          ptr->GetY()[i] = smoothGraph->GetY()[i];
        }
      }
    }
  }
  optional<double_t> scaleFactor;
  // the values of the points within a range in x (all points without a range)
  auto valuesInRangeX = [&](const optional<double_t>& min, const optional<double_t>& max) {
    vector<double_t> values;
    values.reserve(ptr->GetN());
    for (int32_t i = 0; i < ptr->GetN(); ++i) {
      if ((min && ptr->GetPointX(i) < *min) || (max && ptr->GetPointX(i) > *max)) continue;
      values.push_back(ptr->GetPointY(i));
    }
    return values;
  };
  if (m.scaleBinWidthNorm) {
    // like for histograms the integral is the sum of the values (TGraph::Integral is the area of the closed polygon)
    const vector<double_t> values = valuesInRangeX(m.normMin, m.normMax);
    const double_t integral = std::accumulate(values.begin(), values.end(), 0.);
    if (values.empty() && ptr->GetN() > 0) {
      IgnoreModifier(state, ptr, "Normalize", "its range contains no points");
    } else if (ptr->GetN() == 0) {
      Warn(state, "Cannot normalize graph {} because it has no points.", ptr->GetName());
    } else if (integral == 0.) {
      Warn(state, "Cannot normalize graph {} because the sum of its values is zero.", ptr->GetName());
    } else {
      scaleFactor = 1. / integral;
    }
    if (*m.scaleBinWidthNorm) {
      Warn(state, "Cannot normalize graph {} by width.", ptr->GetName());
    }
  }
  if (m.normMaximum && *m.normMaximum) {
    const vector<double_t> values = valuesInRangeX(m.normMaximumMin, m.normMaximumMax);
    if (ptr->GetN() == 0) {
      Warn(state, "Cannot normalize graph {} to maximum because it has no points.", ptr->GetName());
    } else if (values.empty()) {
      IgnoreModifier(state, ptr, "NormalizeToMaximum", "its range contains no points");
    } else if (double_t maxY = *std::max_element(values.begin(), values.end()); maxY == 0.) {
      Warn(state, "Cannot normalize graph {} to maximum because it is zero.", ptr->GetName());
    } else {
      scaleFactor = 1. / maxY;
    }
  }
  MultiplyFactor(scaleFactor, m.scaleFactor);
  MultiplyFactor(scaleFactor, m.scaleAxisY);
  if (scaleFactor) ScaleGraphAxis(ptr, 1, *scaleFactor);
}

//**************************************************************************************************
/**
 * Applies the modifiers to a 2d graph.
 */
//**************************************************************************************************
template <typename PtrT>
void PlotPainter::ApplyGraph2DModifiers(item_state_t& state, PtrT ptr, const Plot::Pad::Data::modify_t& m)
{
  const bool rebinsX = m.rebinGroupX || m.rebinEdgesX;
  const bool rebinsY = m.rebinGroupY || m.rebinEdgesY;
  const bool rebinsZ = m.rebinGroupZ || m.rebinEdgesZ;
  WarnUnsupported(state, ptr, rebinsX, "RebinX");
  WarnUnsupported(state, ptr, rebinsY, "RebinY");
  WarnUnsupported(state, ptr, rebinsZ, "RebinZ");
  WarnUnsupported(state, ptr, m.divideBinWidth && *m.divideBinWidth, "DivideBinWidth");
  WarnUnsupported(state, ptr, m.nIterSmooth.has_value(), "Smooth");
  WarnUnsupported(state, ptr, m.showOverflowBins.has_value(), "ShowOverflowBins");
  WarnUnsupported(state, ptr, m.cumulative.has_value(), "Cumulative");
  WarnUnsupported(state, ptr, m.normColumns.has_value(), (m.normColumns.value_or(true)) ? "NormalizeColumns" : "NormalizeRows");
  WarnUnsupported(state, ptr, m.scaleBinWidthNorm.has_value(), "Normalize");
  optional<double_t> scaleFactor;
  if (m.normMaximum && *m.normMaximum) {
    // the largest value of the points within the range in x (all points without a range)
    const auto& min = m.normMaximumMin;
    const auto& max = m.normMaximumMax;
    optional<double_t> maxZ;
    for (int32_t i = 0; i < ptr->GetN(); ++i) {
      if ((min && ptr->GetX()[i] < *min) || (max && ptr->GetX()[i] > *max)) continue;
      maxZ = std::max(maxZ.value_or(ptr->GetZ()[i]), ptr->GetZ()[i]);
    }
    if (ptr->GetN() == 0) {
      Warn(state, "Cannot normalize graph {} to maximum because it has no points.", ptr->GetName());
    } else if (!maxZ) {
      IgnoreModifier(state, ptr, "NormalizeToMaximum", "its range contains no points");
    } else if (*maxZ == 0.) {
      Warn(state, "Cannot normalize graph {} to maximum because it is zero.", ptr->GetName());
    } else {
      scaleFactor = 1. / *maxZ;
    }
  }
  MultiplyFactor(scaleFactor, m.scaleFactor);
  MultiplyFactor(scaleFactor, m.scaleAxisZ);
  if (scaleFactor) ScaleGraphAxis(ptr, 2, *scaleFactor);
}

//**************************************************************************************************
/**
 * Applies the modifiers to a function: the scale factors give a scaled copy.
 */
//**************************************************************************************************
template <typename PtrT>
void PlotPainter::ApplyFuncModifiers(item_state_t& state, PtrT& ptr, const Plot::Pad::Data::modify_t& m)
{
  using ptr_type = std::decay_t<decltype(ptr)>;
  const bool rebinsX = m.rebinGroupX || m.rebinEdgesX;
  const bool rebinsY = m.rebinGroupY || m.rebinEdgesY;
  const bool rebinsZ = m.rebinGroupZ || m.rebinEdgesZ;
  WarnUnsupported(state, ptr, rebinsX, "RebinX");
  WarnUnsupported(state, ptr, rebinsY, "RebinY");
  WarnUnsupported(state, ptr, rebinsZ, "RebinZ");
  WarnUnsupported(state, ptr, m.divideBinWidth && *m.divideBinWidth, "DivideBinWidth");
  WarnUnsupported(state, ptr, m.nIterSmooth.has_value(), "Smooth");
  WarnUnsupported(state, ptr, m.normMaximum && *m.normMaximum, "NormalizeToMaximum");
  WarnUnsupported(state, ptr, m.scaleBinWidthNorm.has_value(), "Normalize");
  WarnUnsupported(state, ptr, m.showOverflowBins.has_value(), "ShowOverflowBins");
  WarnUnsupported(state, ptr, m.cumulative.has_value(), "Cumulative");
  WarnUnsupported(state, ptr, m.normColumns.has_value(), (m.normColumns.value_or(true)) ? "NormalizeColumns" : "NormalizeRows");
  if constexpr (is_func_1d<ptr_type>()) {
    WarnUnsupported(state, ptr, m.scaleAxisZ.has_value(), "ScaleZ");
  }
  optional<double_t> domainX, domainY, domainZ, contentFactor;
  MultiplyFactor(domainX, m.scaleAxisX);
  if constexpr (is_func_2d<ptr_type>() || is_func_3d<ptr_type>()) MultiplyFactor(domainY, m.scaleAxisY);
  if constexpr (is_func_3d<ptr_type>()) MultiplyFactor(domainZ, m.scaleAxisZ);
  MultiplyFactor(contentFactor, m.scaleFactor);
  if constexpr (is_func_1d<ptr_type>()) {
    MultiplyFactor(contentFactor, m.scaleAxisY);
  } else if constexpr (is_func_2d<ptr_type>()) {
    MultiplyFactor(contentFactor, m.scaleAxisZ);
  }
  const double_t domainFactorX = domainX.value_or(1.);
  const double_t domainFactorY = domainY.value_or(1.);
  const double_t domainFactorZ = domainZ.value_or(1.);
  if (domainFactorX != 1. || domainFactorY != 1. || domainFactorZ != 1. || contentFactor) {
    if constexpr (is_func_1d<ptr_type>()) {
      ptr = ScaleFunc(ptr, domainFactorX, contentFactor.value_or(1.));
    } else if constexpr (is_func_2d<ptr_type>()) {
      ptr = ScaleFunc(ptr, domainFactorX, domainFactorY, contentFactor.value_or(1.));
    } else if constexpr (is_func_3d<ptr_type>()) {
      ptr = ScaleFunc(ptr, domainFactorX, domainFactorY, domainFactorZ, contentFactor.value_or(1.));
    }
  }
}

//**************************************************************************************************
/**
 * NaN or infinite values (from the input or a division by zero) spoil the axis ranges and ROOT then draws nothing; removed before
 * the modifiers, which would spread them (Normalize divides by a NaN integral, Cumulative carries one into every later bin), and
 * before a division (a spline through one gives NaN everywhere); contents beyond the float range are reported (checkFloatRange).
 */
//**************************************************************************************************
template <typename ObjT>
void PlotPainter::RemoveInvalid(item_state_t& state, ObjT* ptr, const string& name, bool checkFloatRange)
{
  using ptr_type = decltype(ptr);
  // once per plot: data used several times (drawn and divided by in a ratio) is checked at every use
  auto warnOnce = [&](const string& text) {
    if (state.padState.dataIndex == 0 || state.repeated || !mReportedInvalid.insert(text).second) return;
    logger::warning("{}", text);
  };
  if constexpr (is_hist<ptr_type>()) {
    // a profile keeps sums per bin: they are cleared, so the bin is empty (a TProfile3D is held as a TH3)
    auto clearProfileBin = [](auto* profile, int32_t bin) {
      profile->SetBinEntries(bin, 0.);
      profile->TArrayD::SetAt(0., bin);
      if (profile->GetSumw2N()) profile->GetSumw2()->SetAt(0., bin);
      if (profile->GetBinSumw2()->fN) profile->GetBinSumw2()->SetAt(0., bin);
    };
    TProfile3D* profile3d{};
    if constexpr (is_hist_3d<ptr_type>()) profile3d = dynamic_cast<TProfile3D*>(ptr);
    int32_t nInvalid{}, nBeyondFloat{};
    for (int32_t bin = 0; bin < ptr->GetNcells(); ++bin) {
      const double_t content = ptr->GetBinContent(bin);
      const double_t error = ptr->GetBinError(bin);
      if (!std::isfinite(content) || !std::isfinite(error)) {
        if constexpr (is_one_of_v<ptr_type, TProfile*, TProfile2D*>()) {
          clearProfileBin(ptr, bin);
        } else {
          if (profile3d) {
            clearProfileBin(profile3d, bin);
          } else {
            ptr->SetBinContent(bin, 0.);
            ptr->SetBinError(bin, 0.);
          }
        }
        ++nInvalid;
      } else if (checkFloatRange && std::abs(content) > std::numeric_limits<float>::max()) {
        ++nBeyondFloat;  // ROOT finds minima and maxima (axis ranges, colour scales) only below the largest float
      }
    }
    if (nInvalid) {
      // the statistics summed up while filling (a profile: x of every fill) still hold the cleared bins: ROOT takes them from the bins when the sum is 0
      std::array<double_t, TH1::kNstat> noStats{};
      ptr->PutStats(noStats.data());
      warnOnce(fmt::format("{} has {} with NaN or infinite values, which are drawn as zero.", name, plural(nInvalid, "bin")));
    }
    if (nBeyondFloat) {
      warnOnce(fmt::format("{} has {} with contents beyond the largest float (3.4e38): ROOT finds axis ranges only below it, so they are wrong (a log scale fails).", name, plural(nBeyondFloat, "bin")));
    }
  } else if constexpr (is_graph_1d<ptr_type>()) {
    int32_t nInvalid{};
    RemoveGraphPoints(ptr, [&](int32_t i) {
      const bool invalid = !std::isfinite(ptr->GetPointX(i)) || !std::isfinite(ptr->GetPointY(i)) || !std::isfinite(ptr->GetErrorXlow(i)) ||
                           !std::isfinite(ptr->GetErrorXhigh(i)) || !std::isfinite(ptr->GetErrorYlow(i)) || !std::isfinite(ptr->GetErrorYhigh(i));
      nInvalid += invalid;
      return invalid;
    });
    if (nInvalid) warnOnce(fmt::format("{} has {} with NaN or infinite values, which are not drawn.", name, plural(nInvalid, "point")));
  } else if constexpr (is_graph_2d<ptr_type>()) {
    // point by point: TGraph2D::RemovePoint also drops the triangulation and histogram made from the points
    int32_t nInvalid{};
    for (int32_t i = ptr->GetN() - 1; i >= 0; --i) {
      const bool invalid = !std::isfinite(ptr->GetX()[i]) || !std::isfinite(ptr->GetY()[i]) || !std::isfinite(ptr->GetZ()[i]) ||
                           !std::isfinite(ptr->GetErrorX(i)) || !std::isfinite(ptr->GetErrorY(i)) || !std::isfinite(ptr->GetErrorZ(i));
      if (invalid) {
        RemoveGraphPoint(ptr, i);
        ++nInvalid;
      }
    }
    if (nInvalid) warnOnce(fmt::format("{} has {} with NaN or infinite values, which are not drawn.", name, plural(nInvalid, "point")));
  }
}

//**************************************************************************************************
/**
 * An input of a ratio gets its modifiers (Numer() / Denom()) before the division, then a profile is divided as the histogram of
 * its means (its errors as set by its error option): TProfile::Divide accepts only profiles and estimates the errors poorly;
 * returns whether it was a profile.
 */
//**************************************************************************************************
bool PlotPainter::PrepareOperand(item_state_t& state, data_ptr_t& operand, const Plot::Pad::Data::modify_t& operandModify, const string& name)
{
  std::visit(
    [&](auto& ptr) {
      RemoveInvalid(state, ptr, name);
      ApplyModifiers(state, ptr, operandModify);
    },
    operand);
  return ProfileMeans(operand);
}

//**************************************************************************************************
/**
 * Prepares the numerator of a ratio (see PrepareOperand); a function as numerator (e.g. model / data) is sampled where the denominator
 * has its values (the points of a graph, the bin centres of a histogram, after the modifiers of the denominator): the division is then
 * that of a graph without errors, which takes the errors of the denominator; a function of the inputs only within its range, a formula
 * of the plot definition everywhere. Returns false if the function could not be sampled (reported).
 */
//**************************************************************************************************
bool PlotPainter::PrepareRatioNumerator(item_state_t& state, data_ptr_t& numerator)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& padDefaults = padState.padDefaults;
  auto& dataBuffer = padState.dataBuffer;
  auto& pad = padState.pad;
  auto& axisHist_ptr = padState.axisHist_ptr;

  bool failed{};
  std::visit([&](auto* ptr) { DropStoredFunctions(state, ptr, "division"); }, numerator);
  auto ratio = std::dynamic_pointer_cast<Plot::Pad::Ratio>(data);
  state.numeratorMeans = PrepareOperand(state, numerator, ratio->GetNumModify(), DataName(data->GetName(), data->GetDataSource(), data->GetLegendLabel()));
  if (auto* func = std::get_if<TF1*>(&numerator)) {
    if (optional<data_ptr_t> denom = DenominatorClone(*ratio, dataBuffer)) {
      state.repeated = true;  // reported when it is divided by
      PrepareOperand(state, *denom, ratio->GetDenomModify(), DataName(ratio->GetDenomName(), ratio->GetDenomDataSource()));
      state.repeated = false;
      const bool fullRange = (data->GetDataSource() == kUserFunctions);
      auto* sampled = new TGraph();
      sampled->SetBit(kCanDelete);  // owned by the pad, as the clone it replaces
      // the function at the n positions of a 1d graph or histogram (the points, the bin centres)
      auto sampleAt = [&](const char* positions, int32_t n, auto position) {
        for (int32_t i = 0; i < n; ++i) {
          const double_t x = position(i);
          if (fullRange || ((*func)->GetXmin() <= x && x <= (*func)->GetXmax())) sampled->AddPoint(x, (*func)->Eval(x));
        }
        const string denomName = DataName(ratio->GetDenomName(), ratio->GetDenomDataSource());
        if (n == 0) {
          logger::error("Ratio {}: {} has no {} to take the function at.", DataName(*data), denomName, positions);
          failed = true;
        } else if (sampled->GetN() == 0) {
          logger::error("Ratio {}: none of the {} of {} is within the range [{:g}, {:g}] of the function.", DataName(*data), positions, denomName, (*func)->GetXmin(), (*func)->GetXmax());
          failed = true;
        }
      };
      std::visit(
        [&](auto* ptr) {
          using denom_type = std::decay_t<decltype(ptr)>;
          if constexpr (is_graph_1d<denom_type>()) {
            sampleAt("points", ptr->GetN(), [&](int32_t i) { return ptr->GetX()[i]; });
          } else if constexpr (is_hist_1d<denom_type>()) {
            if (ptr->GetXaxis()->IsAlphanumeric()) {  // said here: the graph of the sampled function would be named in the message
              logger::error("Cannot divide {} by {}: the x axis of {} is alphanumeric.", DataName(data->GetName(), data->GetDataSource(), data->GetLegendLabel()), DataName(ratio->GetDenomName(), ratio->GetDenomDataSource()),
                            DataName(ratio->GetDenomName(), ratio->GetDenomDataSource()));
              failed = true;
            } else {
              sampleAt("bin centres", ptr->GetNbinsX(), [&](int32_t i) { return ptr->GetXaxis()->GetBinCenter(i + 1); });
            }
          } else if constexpr (is_func_1d<denom_type>()) {
            // function / function: sampled at the SetNpx points of the ratio (else those stored with the numerator) where both are
            // defined (a formula of the plot definition everywhere: then the range of the other function, of the ratio data or of the frame)
            state.sampledRatio = true;
            const bool denomFullRange = (ratio->GetDenomDataSource() == kUserFunctions);
            double_t lo = -std::numeric_limits<double_t>::infinity(), hi = std::numeric_limits<double_t>::infinity();
            if (!fullRange) {
              lo = (*func)->GetXmin();
              hi = (*func)->GetXmax();
            }
            if (!denomFullRange) {
              lo = std::max(lo, ptr->GetXmin());
              hi = std::min(hi, ptr->GetXmax());
            }
            if (data->GetMinRangeX()) lo = std::max(lo, *data->GetMinRangeX());
            if (data->GetMaxRangeX()) hi = std::min(hi, *data->GetMaxRangeX());
            // the frame, or for the ratio giving the frame the x range of the pad
            if (!std::isfinite(lo)) lo = (axisHist_ptr) ? axisHist_ptr->GetXaxis()->GetXmin() : MinRange(pad, padDefaults, 'X').value_or(lo);
            if (!std::isfinite(hi)) hi = (axisHist_ptr) ? axisHist_ptr->GetXaxis()->GetXmax() : MaxRange(pad, padDefaults, 'X').value_or(hi);
            if (!std::isfinite(lo) || !std::isfinite(hi)) {
              logger::error("Ratio {}: two formulas of the plot definition have no range to be divided in: set one with SetRangeX (or a range of the X axis of the pad).", DataName(*data));
              failed = true;
            } else if (lo >= hi) {
              logger::error("Ratio {}: the ranges of the functions do not overlap.", DataName(*data));
              failed = true;
            } else {
              const int32_t npx = std::max(data->GetNpx().value_or((*func)->GetNpx()), 2);
              for (int32_t i = 0; i < npx; ++i) {
                const double_t x = (i == npx - 1) ? hi : lo + (hi - lo) * i / (npx - 1);  // the last exactly at the end of the range
                sampled->AddPoint(x, (*func)->Eval(x));
              }
            }
          }
          delete ptr;
        },
        *denom);
      if (sampled->GetN() > 0) {
        sampled->SetName((*func)->GetName());
        sampled->SetTitle((*func)->GetTitle());
        delete *func;
        numerator = sampled;
      } else {
        delete sampled;  // reported above, or a denominator of another kind: reported as unsupported division below
      }
    }
  }
  return !failed;
}

//**************************************************************************************************
/**
 * Prepares the data (the division of a ratio, invalid values, modifiers), decides its drawing option alias and draws it.
 */
//**************************************************************************************************
template <typename T>
void PlotPainter::ProcessData(item_state_t& state, T&& data_ptr)
{
  pad_state_t& padState = state.padState;
  auto& data = state.data;
  auto& isSampledFunc = state.isSampledFunc;
  auto& numeratorMeans = state.numeratorMeans;
  auto& padDefaults = padState.padDefaults;
  auto& fillDefaults = padState.fillDefaults;
  auto& dataBuffer = padState.dataBuffer;
  auto& fail = padState.fail;
  auto& pad = padState.pad;
  auto& pad_ptr = padState.pad_ptr;
  auto& axisHist_ptr = padState.axisHist_ptr;
  auto& clippedSteps = padState.clippedSteps;
  auto& dataIndex = padState.dataIndex;
  auto& usedDefaults = padState.usedDefaults;

  using data_type = std::decay_t<decltype(data_ptr)>;
  if constexpr (is_func<data_type>()) isSampledFunc = !data_ptr->GetFormula();
  // the drawing option alias of the data (without one, the rule below decides once the data is final)
  optional<draw_option_t> optionAlias = data->GetDrawOptionAlias();

  if (data->GetType() == "ratio") {
    auto data_as_ratio = std::dynamic_pointer_cast<Plot::Pad::Ratio>(data);
    bool binomialErrors = data_as_ratio->GetCorrelated();
    // whose errors the ratio carries: the other side divides as exact values
    const ratio_errors_t ratioErrors = data_as_ratio->GetErrors().value_or(both_errors);
    auto dropErrors = [](auto* ptr) {
      using operand_type = std::remove_pointer_t<decltype(ptr)>;
      if constexpr (std::is_base_of_v<TH1, operand_type>) {
        for (int32_t bin = 0; bin < ptr->GetNcells(); ++bin)
          ptr->SetBinError(bin, 0.);
      } else if constexpr (std::is_base_of_v<TGraph, operand_type>) {
        if (auto multi = dynamic_cast<TGraphMultiErrors*>(ptr)) {
          for (int32_t set = 0; set < multi->GetNYErrors(); ++set) {
            for (int32_t i = 0; i < multi->GetN(); ++i)
              multi->SetPointEY(i, set, 0., 0.);
          }
        }
        for (Double_t* errors : {ptr->GetEY(), ptr->GetEYlow(), ptr->GetEYhigh()}) {
          if (errors) std::fill(errors, errors + ptr->GetN(), 0.);
        }
      }
    };
    auto processDenominator = [&](auto&& denom_data_ptr) {
      using denom_data_type = std::decay_t<decltype(denom_data_ptr)>;
      if (ratioErrors == numer_errors) dropErrors(denom_data_ptr);
      if (ratioErrors == denom_errors) dropErrors(data_ptr);
      if constexpr (is_func<denom_data_type>()) {
        // a formula of the plot definition has no range of its own (only ROOT's default [0, 1]): it divides the whole numerator
        if (data_as_ratio->GetDenomDataSource() == kUserFunctions) {
          if constexpr (is_hist<data_type>()) {
            const TAxis* x = data_ptr->GetXaxis();
            const TAxis* y = data_ptr->GetYaxis();
            const TAxis* z = data_ptr->GetZaxis();
            denom_data_ptr->SetRange(x->GetXmin(), y->GetXmin(), z->GetXmin(), x->GetXmax(), y->GetXmax(), z->GetXmax());
          } else if constexpr (is_graph_1d<data_type>()) {
            if (data_ptr->GetN() > 0) {
              denom_data_ptr->SetRange(TMath::MinElement(data_ptr->GetN(), data_ptr->GetX()), TMath::MaxElement(data_ptr->GetN(), data_ptr->GetX()));
            }
          }
        }
      }
      auto unsupported = [&]() {
        logger::error("Cannot divide {} ({}) by {} ({}): not supported.", data_ptr->GetName(), data_ptr->ClassName(), denom_data_ptr->GetName(), denom_data_ptr->ClassName());
        fail = true;
      };
      if constexpr (is_hist<data_type>()) {
        if constexpr (is_func<denom_data_type>() || is_hist<denom_data_type>() || (is_hist_1d<data_type>() && is_graph_1d<denom_data_type>())) {
          if (!Divide(data_ptr, denom_data_ptr, binomialErrors, dataIndex != 0)) fail = true;
          if constexpr (is_hist_2d<data_type>()) {
            data_ptr->GetZaxis()->SetTitle("ratio");
          } else if constexpr (is_hist_1d<data_type>()) {
            data_ptr->GetYaxis()->SetTitle("ratio");
          }
        } else {
          unsupported();
        }
      } else if constexpr (is_graph_1d<data_type>()) {
        if constexpr (is_graph_1d<denom_data_type>() || is_hist_1d<denom_data_type>() || is_func_1d<denom_data_type>()) {
          // a numerator without errors gets the errors of the denominator (as TH1::Divide): a copy with errors of the same kind
          if constexpr (is_graph_1d<denom_data_type>() || is_hist_1d<denom_data_type>()) {
            bool asymmetric = false;
            bool denomErrors = true;  // histograms always have errors
            if constexpr (is_graph_1d<denom_data_type>()) {
              asymmetric = denom_data_ptr->GetEYlow() && denom_data_ptr->GetEYhigh();
              denomErrors = asymmetric || denom_data_ptr->GetEY();
            }
            if (denomErrors && data_ptr->IsA() == TGraph::Class()) {
              TGraph* withErrors = (asymmetric) ? static_cast<TGraph*>(new TGraphAsymmErrors(data_ptr->GetN(), data_ptr->GetX(), data_ptr->GetY()))
                                                : static_cast<TGraph*>(new TGraphErrors(data_ptr->GetN(), data_ptr->GetX(), data_ptr->GetY()));
              withErrors->SetName(data_ptr->GetName());
              withErrors->SetTitle(data_ptr->GetTitle());
              withErrors->GetXaxis()->SetTitle(data_ptr->GetXaxis()->GetTitle());
              withErrors->SetBit(kCanDelete, data_ptr->TestBit(kCanDelete));
              CopyStyle(*data_ptr, *withErrors);
              MoveRecords(data_ptr, withErrors);
              delete data_ptr;
              data_ptr = withErrors;
            }
          }
          if (!Divide(data_ptr, denom_data_ptr, binomialErrors, dataIndex != 0)) fail = true;
          data_ptr->GetHistogram()->GetYaxis()->SetTitle("ratio");
        } else {
          unsupported();
        }
      } else {
        unsupported();
      }
      delete denom_data_ptr;
    };

    if (optional<data_ptr_t> rawDenomData = DenominatorClone(*data_as_ratio, dataBuffer)) {
      const bool denominatorMeans = PrepareOperand(state, *rawDenomData, data_as_ratio->GetDenomModify(), DataName(data_as_ratio->GetDenomName(), data_as_ratio->GetDenomDataSource()));
      if (binomialErrors && ratioErrors != both_errors) {
        ReportIgnored(state, fmt::format("SetCorrelated of ratio {}", DataName(*data)), "binomial errors need the errors of numerator and denominator (SetErrors)");
        binomialErrors = false;
      }
      if (binomialErrors && (numeratorMeans || denominatorMeans)) {
        ReportIgnored(state, fmt::format("SetCorrelated of ratio {}", DataName(*data)), "binomial errors are not defined for the mean values of a profile");
        binomialErrors = false;
      }
      std::visit(processDenominator, *rawDenomData);
    } else {
      fail = true;
    }

    // modifiers on the ratio itself are applied as requested, but most of them are rarely meaningful there
    constexpr auto hint = "use Numer() / Denom() to apply it to the inputs before the division";
    const auto& resultModify = data->Modify();
    if (resultModify.rebinGroupX || resultModify.rebinGroupY || resultModify.rebinGroupZ || resultModify.rebinEdgesX || resultModify.rebinEdgesY ||
        resultModify.rebinEdgesZ) {
      Warn(state, "Rebinning ratio {} sums ratio values; {}.", data_ptr->GetName(), hint);
    }
    if (data->GetCumulative()) {
      Warn(state, "Cumulative of ratio {} sums ratio values; {}.", data_ptr->GetName(), hint);
    }
    if (data->GetDivideBinWidth() && *data->GetDivideBinWidth()) {
      Warn(state, "Dividing ratio {} by bin width is rarely meaningful; {}.", data_ptr->GetName(), hint);
    }
    if (data->GetScaleBinWidthNorm()) {
      Warn(state, "Normalizing ratio {} to its integral is rarely meaningful; {}.", data_ptr->GetName(), hint);
    }
  }  // end ratio code

  // modifiers that change the contents can push them beyond the float range or to infinity: the contents are checked again after them
  const auto& m = data->Modify();
  const bool changesContents = m.scaleBinWidthNorm || m.normMaximum || m.normColumns || m.cumulative || m.showOverflowBins.value_or(false) ||
                               m.divideBinWidth.value_or(false) || (m.scaleFactor && *m.scaleFactor > 0. && *m.scaleFactor != 1.) ||
                               m.rebinGroupX.value_or(1) > 1 || m.rebinGroupY.value_or(1) > 1 || m.rebinGroupZ.value_or(1) > 1 || m.rebinEdgesX || m.rebinEdgesY || m.rebinEdgesZ ||
                               (m.scaleAxisY && *m.scaleAxisY != 1.) || (m.scaleAxisZ && *m.scaleAxisZ != 1.);
  RemoveInvalid(state, data_ptr, DataName(*data), !changesContents);

  ApplyModifiers(state, data_ptr, data->Modify());
  if (changesContents) RemoveInvalid(state, data_ptr, DataName(*data));
  // the axis histogram of the graph (stored with the input or made before the modifiers changed the points) is fitted to the final points
  if constexpr (is_graph_1d<data_type>()) data_ptr->SetBit(TGraph::kResetHisto);

  // without a drawing option SciRooPlot decides, the same for histograms and graphs: a fill is drawn (hist, for a graph area),
  // so is a marker set for the data (points; the defaults of the pad always set one), data with errors is a measurement (points),
  // data without errors a shape (hist, for a graph line); 2d histograms, graphs and functions are coloured (colz). Data its alias cannot draw is drawn the same way
  // (ROOT's default for an empty option draws a graph or a histogram without stored errors not at all)
  auto defaultAlias = [&](auto* object) -> optional<draw_option_t> {
    using object_type = std::decay_t<decltype(object)>;
    if constexpr (is_hist_1d<object_type>() || is_graph_1d<object_type>()) {
      constexpr bool isHist = is_hist_1d<object_type>();
      // the fill the data will be drawn with: set for the data, else the next default of the pad (unless the style of the input is kept), else the input's
      auto drawnFill = [&](const auto& dataValue, uint16_t index, const auto& padValues, const auto& defaultValues, int16_t inputValue) -> std::decay_t<decltype(*dataValue)> {
        if (dataValue) return *dataValue;
        if (!data->GetKeepInputStyle()) {
          if (auto value = get_first(pick(index, padValues), pick(index, defaultValues))) return *value;
        }
        return inputValue;
      };
      // the input's fill is visible only with a colour (ROOT's default is colour 0 with a solid style): see keptWithoutFill
      const int16_t inputFillStyle = (data->GetKeepInputStyle() && !data->GetFillStyle() && object->GetFillColor() == 0) ? 0 : object->GetFillStyle();
      const int16_t fillStyle = drawnFill(data->GetFillStyle(), usedDefaults.fillStyle, pad.GetDefaultFillStyles(), padDefaults.GetDefaultFillStyles(), inputFillStyle);
      const color_t fillColor = drawnFill(data->GetFillColor(), usedDefaults.color, pad.GetDefaultFillColors(), fillDefaults(pad, *data), object->GetFillColor());
      bool singlePoint{};  // a line through a single point draws nothing
      if constexpr (!isHist) singlePoint = (object->GetN() == 1);
      if (fillStyle != 0 && fillColor != 0) return (isHist) ? hist : area;
      if (data->GetMarkerStyle() || data->GetMarkerSize() || HasErrors(object, true) || singlePoint) return points;
      return (isHist) ? hist : line;
    } else if constexpr (is_hist_2d<object_type>() || is_hist_3d<object_type>() || is_graph_2d<object_type>() || is_func_2d<object_type>()) {
      return colz;
    }
    return std::nullopt;
  };
  if constexpr (is_hist_1d<data_type>() || is_graph_1d<data_type>()) {
    // an alias of neither 1d type (one only the other type has is drawn by converting the data, below)
    if (optionAlias && !defaultDrawOptions_Hist.count(*optionAlias) && !defaultDrawOptions_Graph.count(*optionAlias)) {
      const draw_option_t unavailable = *optionAlias;
      optionAlias = defaultAlias(data_ptr);
      Warn(state, "Drawing option {} is not available for {} {}, drawing it as {}.", enum_name(unavailable), (is_hist_1d<data_type>()) ? "1d histogram" : "graph", DataName(*data), enum_name(*optionAlias));
    }
  }
  if constexpr (is_graph_1d<data_type>()) {
    // TGraphPainter::PaintGraphPolar draws markers, error bars, lines, curves and fills: bands, boxes and brackets paint nothing, bars
    // cartesian rectangles over the grid
    static const std::set<draw_option_t> notPolar{bars, band, band_smooth, boxes, boxes_nomarkers, brackets};
    if (optionAlias && notPolar.count(*optionAlias) && data_ptr->InheritsFrom(TGraphPolar::Class())) {
      const draw_option_t unavailable = *optionAlias;
      optionAlias = defaultAlias(data_ptr);
      Warn(state, "Drawing option {} is not available for polar graph {}, drawing it as {}.", enum_name(unavailable), DataName(*data), enum_name(*optionAlias));
    }
  }
  if (!optionAlias && !data->GetDrawOption()) optionAlias = defaultAlias(data_ptr);

  // the clipped aliases draw a histogram as a graph: ROOT cuts the lines of a graph at the frame, while it moves the bins of a histogram
  // that lie outside of the frame onto its edge (HIST, and HIST C on a log axis); the axis frame (first data) is the histogram itself
  auto drawClipped = [&](TH1* histogram, draw_option_t clippedAlias) {
    if (dataIndex == 0) {
      DrawItem(state, histogram, (clippedAlias == curve_clipped) ? curve : ((clippedAlias == hist_clipped) ? hist : hist_open));
      return;
    }
    if (data->GetMinRangeY() || data->GetMaxRangeY()) {
      logger::warning("The y range of {} is not applied with drawing option {}: it is cut at the frame.", DataName(*data), enum_name(clippedAlias));
    }
    if (!pad_ptr->GetView()) {
      if ((data->GetMinRangeX() || data->GetMaxRangeX()) && !SetBinRange(histogram->GetXaxis(), data->GetMinRangeX(), data->GetMaxRangeX())) {
        logger::warning("The x range of {} contains none of its bins: all bins are drawn.", DataName(*data));
      }
      LimitToFrame(histogram->GetXaxis(), axisHist_ptr->GetXaxis());  // the bins of the histogram that are drawn (also for its statistics and placeholders)
    }
    TGraph* graph = ToClippedGraph(histogram, clippedAlias, pad_ptr->GetLogy());
    mSourceHists[graph].reset(histogram);
    DrawItem(state, graph, clippedAlias);
    if (clippedAlias != curve_clipped) clippedSteps.emplace_back(graph, clippedAlias == hist_open_clipped);
  };
  if (optionAlias && (*optionAlias == hist_clipped || *optionAlias == hist_open_clipped || *optionAlias == curve_clipped)) {
    if constexpr (is_hist_1d<data_type>()) {
      drawClipped(data_ptr, *optionAlias);
      return;
    } else if constexpr (is_graph_1d<data_type>()) {
      // a graph is cut at the frame anyway: only the steps need its bins
      if (*optionAlias != curve_clipped) {
        // steps show no errors: no warning about asymmetric ones
        const draw_option_t fallback = *defaultAlias(data_ptr);
        if (TH1* histogram = ToHist(data_ptr, *optionAlias, fallback, dataIndex != 0)) {
          DropRecords(data_ptr);  // deleted by ToHist
          drawClipped(histogram, *optionAlias);
          return;
        }
        optionAlias = fallback;
      }
    }
  }

  // histograms and graphs can be drawn with the same aliases: where ROOT has no option for one of them, it is drawn as the other
  if constexpr (is_hist_1d<data_type>()) {
    if (optionAlias && !defaultDrawOptions_Hist.count(*optionAlias) && defaultDrawOptions_Graph.count(*optionAlias)) {
      TGraph* graph = ToGraph(data_ptr);
      mSourceHists[graph].reset(data_ptr);
      DrawItem(state, graph, optionAlias);
      return;
    }
  } else if constexpr (is_graph_1d<data_type>()) {
    if (optionAlias && !defaultDrawOptions_Graph.count(*optionAlias) && defaultDrawOptions_Hist.count(*optionAlias)) {
      // the warning about asymmetric errors (drawn with their mean) only where the option shows errors
      const draw_option_t fallback = *defaultAlias(data_ptr);
      if (TH1* hist = ToHist(data_ptr, *optionAlias, fallback, dataIndex != 0)) {
        DropRecords(data_ptr);  // deleted by ToHist
        DrawItem(state, hist, optionAlias);
        return;
      }
      optionAlias = fallback;
    }
    // error bands, boxes and brackets draw nothing for a graph without errors (ROOT draws a histogram without them as steps)
    if (optionAlias && (*optionAlias == band || *optionAlias == band_smooth || *optionAlias == boxes_nomarkers || *optionAlias == brackets)) {
      if (!HasErrors(data_ptr, false, true) && data_ptr->GetN() > 0) {
        const draw_option_t withErrors = *optionAlias;
        optionAlias = defaultAlias(data_ptr);
        Warn(state, "Graph {} has no errors to draw with drawing option {}: it is drawn as {}.", DataName(*data), enum_name(withErrors), enum_name(*optionAlias));
      }
    }
  }
  DrawItem(state, data_ptr, optionAlias);
}

//**************************************************************************************************
/**
 * Whether the frame histogram of a pad is drawn with HBAR: ROOT then draws its x axis vertically and its contents horizontally,
 * so the axes of the pad (X horizontal, Y vertical) are the y and x axis of the histogram.
 */
//**************************************************************************************************
bool PlotPainter::IsHBarFrame(TPad* pad, const TH1* frame)
{
  return frame->GetDimension() == 1 && TString(DrawOption(pad, frame)).Contains("HBAR", TString::kIgnoreCase);
}

//**************************************************************************************************
/**
 * The axis of a pad, as set in the code (X horizontal, Y vertical), that an axis of a histogram drawn in the pad shows: its own letter,
 * but for a histogram drawn with HBAR the other one of X and Y (the pointer on an axis in a window selects the axis of the histogram).
 */
//**************************************************************************************************
char PlotPainter::PadAxis(TVirtualPad* pad, const TAxis* axis)
{
  const auto* hist = dynamic_cast<const TH1*>(axis->GetParent());
  const auto axisLabel = static_cast<char>(std::toupper(axis->GetName()[0]));
  return HBarAxis(axisLabel, hist && IsHBarFrame(static_cast<TPad*>(pad), hist));
}

//**************************************************************************************************
/**
 * Whether ROOT paints the axes of a frame histogram in a 3D view (THistPainter::PaintLegoAxis: 3d histograms, LEGO, SURF, TRI).
 */
//**************************************************************************************************
bool PlotPainter::IsViewFrame(TPad* pad, const TH1* frame)
{
  return frame->GetDimension() == 3 || IsView3d(DrawOption(pad, frame));
}

//**************************************************************************************************
/**
 * The option an object is drawn with in a pad (its first link), empty if it is not drawn there.
 */
//**************************************************************************************************
string PlotPainter::DrawOption(TPad* pad, const TObject* obj)
{
  for (TObjLink* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
    if (link->GetObject() == obj) return link->GetOption();
  }
  return {};
}

//**************************************************************************************************
/**
 * A drawing option upper case and without the parts that contain the letters of markers, lines, fills and error bars but draw nothing
 * of that kind (kNonSymbolTokens): what is left tells which of them are drawn.
 */
//**************************************************************************************************
string PlotPainter::SymbolOption(const string& option)
{
  TString symbols(option);
  symbols.ToUpper();
  for (const char* ignored : kNonSymbolTokens)
    symbols.ReplaceAll(ignored, "");
  return symbols.Data();
}

//**************************************************************************************************
/**
 * Room beyond the drawn data (Axis::SetRoomAboveMax/SetRoomBelowMin), applied once all data of a pad are drawn and before the pad is painted:
 * the frame gets the range in which the requested fraction of it stays free beyond the data (in decades on a log axis).
 * The room is free of all data of the pad: along a binned axis (x, y of 2d) everything the data would show without the frame (histograms
 * within their own data range, all points of graphs), along the value axis (y of 1d, z of 2d) all values within the final ranges of the
 * binned axes, which are set first; error bars count where ROOT counts them for its automatic range (histograms drawn with E, graphs).
 * Histograms, cut at the frame while they were drawn, are cut at the new one. The reference function is a guide, not data, and functions
 * given as formula span the frame: neither counts, both are stretched to a new frame. Functions from inputs and histograms drawn with a
 * clipped alias count as drawn (within the automatic frame).
 * The values written above the bins of a histogram (points_text) get the room they need above the data (valuesRoom) where the automatic
 * range of the y axis leaves less: ROOT's margin above a histogram is smaller than a line of text.
 */
//**************************************************************************************************
void PlotPainter::AddAxisRoom(const Plot::Pad& pad, const Plot::Pad& padDefaults, uint8_t padID, TPad* pad_ptr, TH1* frame, const Plot::Pad::Data* refFunc, string& padSetup,
                              optional<double_t> valuesRoom)
{
  const bool is2d = frame->GetDimension() > 1;
  const char valueAxis = (is2d) ? 'Z' : 'Y';
  // a frame drawn with HBAR shows the histogram's x axis vertically: the room set for an axis of the pad (X horizontal, Y vertical)
  // is applied to the axis of the histogram drawn there, and everything below works on the axes of the histogram
  const bool hbar = IsHBarFrame(pad_ptr, frame);
  auto histLabel = [hbar](char padLabel) { return HBarAxis(padLabel, hbar); };
  struct room_t {
    char axisLabel;
    optional<double_t> below;
    optional<double_t> above;
    bool atLeast{};  // the room of written values: only where the frame leaves less
  };
  vector<room_t> rooms;  // in the order X, Y, Z: the binned axes before the value axis
  for (char axisLabel : {'X', 'Y', 'Z'}) {
    if (mCommonRanges.count({padID, axisLabel})) continue;  // the common range of a shared axis includes the room of its pads
    room_t room{axisLabel, {}, {}};
    const optional<double_t> userMin = MinRange(pad, padDefaults, axisLabel);
    const optional<double_t> userMax = MaxRange(pad, padDefaults, axisLabel);
    for (const auto* axis : AxisSettings(pad, padDefaults, axisLabel)) {
      if (axis->GetRoomBelowMin()) room.below = axis->GetRoomBelowMin();
      if (axis->GetRoomAboveMax()) room.above = axis->GetRoomAboveMax();
    }
    if (valuesRoom && axisLabel == 'Y' && !is2d && !hbar && !room.above && !userMax) {
      room.above = valuesRoom;
      room.atLeast = true;
    }
    if (!room.below && !room.above) continue;
    if (axisLabel == 'Z' && !is2d) {
      ReportIgnored(fmt::format("The room on the Z axis of pad {}", padID), "the pad has no z axis");
      continue;
    }
    if (room.below && userMin) {
      ReportIgnored(fmt::format("The room below the minimum ({:g}) of the {} axis of pad {}", *room.below, axisLabel, padID), "its minimum is set explicitly");
      room.below.reset();
    }
    if (room.above && userMax) {
      ReportIgnored(fmt::format("The room above the maximum ({:g}) of the {} axis of pad {}", *room.above, axisLabel, padID), "its maximum is set explicitly");
      room.above.reset();
    }
    if (!room.below && !room.above) continue;
    if (room.below.value_or(0.) + room.above.value_or(0.) >= 1.) {
      ReportIgnored(fmt::format("The room on the {} axis of pad {}", axisLabel, padID), fmt::format("room below and above add up to {:g} of the frame", room.below.value_or(0.) + room.above.value_or(0.)));
      continue;
    }
    if (histLabel(axisLabel) != valueAxis && ((histLabel(axisLabel) == 'X') ? frame->GetXaxis() : frame->GetYaxis())->GetLabels()) {
      ReportIgnored(fmt::format("The room on the {} axis of pad {}", axisLabel, padID), "an axis with bin labels cannot be widened");
      continue;
    }
    room.axisLabel = histLabel(axisLabel);
    rooms.push_back(room);
  }
  if (rooms.empty()) return;

  auto isLogAxis = [pad_ptr, &histLabel](char axisLabel) {
    const char padLabel = histLabel(axisLabel);  // the swap is its own inverse
    return (padLabel == 'X') ? pad_ptr->GetLogx() : ((padLabel == 'Y') ? pad_ptr->GetLogy() : pad_ptr->GetLogz());
  };
  // the ranges drawn so far: those of the frame, painted when it was set up (data drawn on top do not change them)
  double_t xMin{}, yMin{}, xMax{}, yMax{};
  pad_ptr->GetRangeAxis(xMin, yMin, xMax, yMax);
  xMin = FromPad(xMin, pad_ptr->GetLogx());
  xMax = FromPad(xMax, pad_ptr->GetLogx());
  yMin = FromPad(yMin, pad_ptr->GetLogy());
  yMax = FromPad(yMax, pad_ptr->GetLogy());
  if (hbar) {
    std::swap(xMin, yMin);
    std::swap(xMax, yMax);
  }

  // extent of the drawn data along an axis, within the ranges of the frame drawn so far
  auto dataExtent = [&](char axisLabel) { return DataExtent(pad_ptr, frame, refFunc, axisLabel, isLogAxis(axisLabel), {xMin, xMax, yMin, yMax}); };

  // the histograms of the pad were cut at the frame along its binned axes: for the extent they get back their own data range,
  // and afterwards they are cut at the frame again, whether it changed or not (candles and violins are not cut along their distribution)
  auto dataHists = [&](char axisLabel) {
    vector<std::pair<TH1*, const Plot::Pad::Data*>> hists;
    TIter next(pad_ptr->GetListOfPrimitives());
    while (TObject* obj = next()) {
      auto* hist = dynamic_cast<TH1*>(obj);
      auto definition = mDataDefinitions.find(obj);
      if (!hist || hist == frame || definition == mDataDefinitions.end() || (axisLabel == 'Y' && hist->GetDimension() < 2)) continue;
      TString option = next.GetOption();
      option.ToUpper();
      const bool isCandle = option.Contains("CANDLE") || option.Contains("VIOLIN");
      if (isCandle && ((option.Contains("CANDLEY") || option.Contains("VIOLINY")) == (axisLabel == 'X'))) continue;
      hists.emplace_back(hist, definition->second.get());
    }
    return hists;
  };

  // functions given as formula span the widened frame along the axis of their own (pad coordinates), the reference function always
  auto stretchFunctions = [&](char axisLabel, double_t newMin, double_t newMax) {
    const char funcLabel = histLabel(axisLabel);  // the swap is its own inverse
    for (TObject* obj : *pad_ptr->GetListOfPrimitives()) {
      auto* func = dynamic_cast<TF1*>(obj);
      auto definition = mDataDefinitions.find(obj);
      if (!func || definition == mDataDefinitions.end()) continue;
      if (definition->second.get() != refFunc && !SpansFrame(*definition->second, funcLabel)) continue;
      if (func->GetNdim() == 1 && funcLabel == 'X') {
        func->SetRange(newMin, newMax);
      } else if (auto* func2d = dynamic_cast<TF2*>(func); func2d && func->GetNdim() == 2) {
        double_t x1{}, y1{}, x2{}, y2{};
        func2d->GetRange(x1, y1, x2, y2);
        ((funcLabel == 'X') ? x1 : y1) = newMin;
        ((funcLabel == 'X') ? x2 : y2) = newMax;
        func2d->SetRange(x1, y1, x2, y2);
      }
    }
  };

  for (const auto& room : rooms) {
    const char axisLabel = room.axisLabel;
    const bool isBinned = (axisLabel != valueAxis);
    const auto cutHists = (isBinned) ? dataHists(axisLabel) : vector<std::pair<TH1*, const Plot::Pad::Data*>>{};
    for (auto& [hist, data] : cutHists) {
      TAxis* histAxis = (axisLabel == 'X') ? hist->GetXaxis() : hist->GetYaxis();
      histAxis->SetRange();
      if (axisLabel == 'X') {
        SetBinRange(histAxis, data->GetMinRangeX(), data->GetMaxRangeX());
      } else {
        SetBinRange(histAxis, data->GetMinRangeY(), data->GetMaxRangeY());
      }
    }
    auto cutAtFrame = make_scope_guard([&, axisLabel]() {
      for (auto& [hist, data] : cutHists) {
        TAxis* histAxis = (axisLabel == 'X') ? hist->GetXaxis() : hist->GetYaxis();
        LimitToFrame(histAxis, (axisLabel == 'X') ? frame->GetXaxis() : frame->GetYaxis());
        // the setup of the pad restores the range of data with a range of its own after an interactive zoom: with the range cut at this frame
        const bool hasRange = (axisLabel == 'X') ? (data->GetMinRangeX() || data->GetMaxRangeX()) : (data->GetMinRangeY() || data->GetMaxRangeY());
        if (!hasRange) continue;
        padSetup += HistCommand(hist->GetName(), fmt::format(" h->Get{}axis()->SetRange({}, {});", axisLabel, histAxis->GetFirst(), histAxis->GetLast()));
      }
    });
    const auto extent = dataExtent(axisLabel);
    if (!extent) continue;  // nothing drawn to leave room around
    const bool isLog = isLogAxis(axisLabel);
    auto toFrame = [isLog](double_t value) { return ToPad(value, isLog); };
    const double_t curMin = (axisLabel == 'X') ? xMin : ((axisLabel == 'Y') ? yMin : frame->GetMinimum());
    const double_t curMax = (axisLabel == 'X') ? xMax : ((axisLabel == 'Y') ? yMax : frame->GetMaximum());
    if (isLog && !(curMin > 0. && curMax > 0.)) continue;

    // the data take up the rest of the frame: (max - dataMax) = above * (max - min), (dataMin - min) = below * (max - min);
    // a side without room keeps its value, moved out to the data where it cuts them (the automatic range of a 2d function is taken
    // from its values at the bin centres, the data extent from its values across the whole range)
    const double_t dataMin = toFrame(extent->first);
    const double_t dataMax = toFrame(extent->second);
    double_t frameMin = std::min(toFrame(curMin), dataMin);
    double_t frameMax = std::max(toFrame(curMax), dataMax);
    if (room.below && room.above) {
      const double_t length = (dataMax - dataMin) / (1. - *room.below - *room.above);
      frameMin = dataMin - *room.below * length;
      frameMax = dataMax + *room.above * length;
    } else if (room.above) {
      frameMax = (dataMax - *room.above * frameMin) / (1. - *room.above);
    } else {
      frameMin = (dataMin - *room.below * frameMax) / (1. - *room.below);
    }
    if (room.atLeast && (!(frameMin < frameMax) || (!room.below && frameMax <= toFrame(curMax)))) continue;
    if (!(frameMin < frameMax)) {
      ReportIgnored(fmt::format("The room on the {} axis of pad {}", histLabel(axisLabel), padID), "the drawn data leave no valid range");
      continue;
    }
    const double_t newMin = FromPad(frameMin, isLog);
    const double_t newMax = FromPad(frameMax, isLog);

    if (axisLabel == valueAxis) {
      if (!is2d) {
        // 1d histograms are drawn from the lower edge of the frame (their stored minimum): it moves along
        for (TObject* obj : *pad_ptr->GetListOfPrimitives()) {
          auto* hist = dynamic_cast<TH1*>(obj);
          if (hist && hist != frame && hist->GetDimension() == 1 && TMath::AreEqualRel(hist->GetMinimumStored(), curMin, 1e-9)) hist->SetMinimum(newMin);
        }
        yMin = newMin;
        yMax = newMax;
      }
      frame->SetMinimum(newMin);
      frame->SetMaximum(newMax);
      if (hbar) stretchFunctions(axisLabel, newMin, newMax);
      continue;
    }
    // a binned axis: the contents of the frame only matter for the automatic range of a 1d frame, which is kept as drawn;
    // its bins are then replaced by bins spanning the new range (data drawn on top are placed by the coordinates of the pad, not by these bins)
    if (!is2d) {
      if (frame->GetMinimumStored() == -1111) frame->SetMinimum(yMin);
      if (frame->GetMaximumStored() == -1111) frame->SetMaximum(yMax);
    }
    TAxis* axis = (axisLabel == 'X') ? frame->GetXaxis() : frame->GetYaxis();
    axis->Set(axis->GetNbins(), newMin, newMax);
    axis->SetRange();
    ((axisLabel == 'X') ? xMin : yMin) = newMin;
    ((axisLabel == 'X') ? xMax : yMax) = newMax;
    stretchFunctions(axisLabel, newMin, newMax);
  }
}

//**************************************************************************************************
/**
 * Functions given as formula in the plot definition span the frame along the axes without a range of their own.
 */
//**************************************************************************************************
bool PlotPainter::SpansFrame(const Plot::Pad::Data& data, char axisLabel)
{
  if (data.GetDataSource() != kUserFunctions) return false;
  return (axisLabel == 'X') ? !data.GetMinRangeX() && !data.GetMaxRangeX() : !data.GetMinRangeY() && !data.GetMaxRangeY();
}

//**************************************************************************************************
/**
 * The extent of the data drawn in a pad along an axis of its frame histogram (with horizontal bars the axes of the histogram, see
 * AddAxisRoom), within the ranges drawn so far {xMin, xMax, yMin, yMax} (in the orientation of the frame histogram, swapped for HBAR);
 * on a log axis only positive values count.
 */
//**************************************************************************************************
optional<std::pair<double_t, double_t>> PlotPainter::DataExtent(TPad* pad_ptr, TH1* frame, const Plot::Pad::Data* refFunc, char axisLabel, bool isLog,
                                                                const array<double_t, 4>& ranges) const
{
  const double_t xMin = ranges[0], xMax = ranges[1], yMin = ranges[2], yMax = ranges[3];  // (lambdas capture no structured bindings in C++17)
  const bool is2d = frame->GetDimension() > 1;
  const bool hbar = IsHBarFrame(pad_ptr, frame);
  auto histLabel = [hbar](char padLabel) { return HBarAxis(padLabel, hbar); };
  double_t lowest = std::numeric_limits<double_t>::infinity();
  double_t highest = -std::numeric_limits<double_t>::infinity();
  auto add = [&](double_t low, double_t value, double_t high) {
    if (!std::isfinite(value)) return;
    if (isLog) {
      if (value <= 0.) return;  // not drawn on a log axis
      if (low <= 0.) low = value;
    }
    lowest = std::min(lowest, low);
    highest = std::max(highest, high);
  };
  auto inX = [&](double_t low, double_t up) { return up >= xMin && low <= xMax; };
  auto inY = [&](double_t low, double_t up) { return up >= yMin && low <= yMax; };
  auto addHist1d = [&](const TH1* hist, bool withErrors) {
    const TAxis* xAxis = hist->GetXaxis();
    for (int32_t bin = xAxis->GetFirst(); bin <= xAxis->GetLast(); ++bin) {
      const double_t low = xAxis->GetBinLowEdge(bin);
      const double_t up = xAxis->GetBinUpEdge(bin);
      if (axisLabel == 'X') {
        add(low, xAxis->GetBinCenter(bin), up);
      } else if (inX(low, up)) {
        const double_t content = hist->GetBinContent(bin);
        const double_t error = (withErrors) ? hist->GetBinError(bin) : 0.;
        add(content - error, content, content + error);
      }
    }
  };
  TIter next(pad_ptr->GetListOfPrimitives());
  while (TObject* obj = next()) {
    auto definition = mDataDefinitions.find(obj);
    if (obj == frame || definition == mDataDefinitions.end() || definition->second.get() == refFunc) continue;
    const Plot::Pad::Data& data = *definition->second;
    if (auto* hist = dynamic_cast<TH1*>(obj)) {
      if (hist->GetDimension() == 1) {
        TString option = next.GetOption();
        option.ToUpper();
        option.ReplaceAll("SAME", "");
        option.ReplaceAll("TEXT", "");
        if (axisLabel != 'Z') addHist1d(hist, option.Contains("E"));
      } else if (auto* poly = dynamic_cast<TH2Poly*>(hist)) {
        for (TObject* binObj : *poly->GetBins()) {
          auto* bin = static_cast<TH2PolyBin*>(binObj);
          if (axisLabel == 'X') {
            add(bin->GetXMin(), 0.5 * (bin->GetXMin() + bin->GetXMax()), bin->GetXMax());
          } else if (axisLabel == 'Y') {
            add(bin->GetYMin(), 0.5 * (bin->GetYMin() + bin->GetYMax()), bin->GetYMax());
          } else if (inX(bin->GetXMin(), bin->GetXMax()) && inY(bin->GetYMin(), bin->GetYMax())) {
            add(bin->GetContent(), bin->GetContent(), bin->GetContent());
          }
        }
      } else if (hist->GetDimension() == 2) {
        const TAxis* xAxis = hist->GetXaxis();
        const TAxis* yAxis = hist->GetYaxis();
        // from the first bin drawn to the last: on a log axis the first that starts above zero (the frame starts there)
        auto addBins = [&](const TAxis* axis) {
          int32_t first = axis->GetFirst();
          while (isLog && first < axis->GetLast() && !(axis->GetBinLowEdge(first) > 0.)) {
            ++first;
          }
          add(axis->GetBinLowEdge(first), axis->GetBinCenter(first), axis->GetBinUpEdge(axis->GetLast()));
        };
        if (axisLabel == 'X') {
          addBins(xAxis);
        } else if (axisLabel == 'Y') {
          addBins(yAxis);
        } else {
          for (int32_t binX = xAxis->GetFirst(); binX <= xAxis->GetLast(); ++binX) {
            if (!inX(xAxis->GetBinLowEdge(binX), xAxis->GetBinUpEdge(binX))) continue;
            for (int32_t binY = yAxis->GetFirst(); binY <= yAxis->GetLast(); ++binY) {
              if (!inY(yAxis->GetBinLowEdge(binY), yAxis->GetBinUpEdge(binY))) continue;
              const double_t content = hist->GetBinContent(binX, binY);
              add(content, content, content);
            }
          }
        }
      }
    } else if (auto* graph = dynamic_cast<TGraph*>(obj)) {
      // a histogram drawn with a clipped alias is a graph of steps down to far below the frame: its bins count
      if (auto source = mSourceHists.find(obj); source != mSourceHists.end() && graph->IsA() == TGraph::Class()) {
        if (axisLabel != 'Z') addHist1d(source->second.get(), false);
        continue;
      }
      for (int32_t i = 0; i < graph->GetN(); ++i) {
        double_t x = graph->GetPointX(i);
        double_t y = graph->GetPointY(i);
        double_t xLow = std::max(graph->GetErrorXlow(i), 0.);  // -1 for graphs without errors
        double_t xHigh = std::max(graph->GetErrorXhigh(i), 0.);
        double_t yLow = std::max(graph->GetErrorYlow(i), 0.);
        double_t yHigh = std::max(graph->GetErrorYhigh(i), 0.);
        if (hbar) {
          // drawn in pad coordinates: its x runs along the value axis of the horizontal bars, its y along their binned axis
          std::swap(x, y);
          std::swap(xLow, yLow);
          std::swap(xHigh, yHigh);
        }
        if (axisLabel == 'X') {
          add(x - xLow, x, x + xHigh);
        } else if (axisLabel == 'Y' && (is2d || inX(x, x))) {
          // y of a 2d pad is binned (all points), y of a 1d pad the value axis (points within the x range)
          add(y - yLow, y, y + yHigh);
        }
      }
    } else if (auto* graph2d = dynamic_cast<TGraph2D*>(obj)) {
      for (int32_t i = 0; i < graph2d->GetN(); ++i) {
        const double_t x = graph2d->GetX()[i];
        const double_t y = graph2d->GetY()[i];
        const double_t z = graph2d->GetZ()[i];
        if (axisLabel == 'X') {
          add(x, x, x);
        } else if (axisLabel == 'Y') {
          add(y, y, y);
        } else if (axisLabel == 'Z' && inX(x, x) && inY(y, y)) {
          const double_t error = std::max(graph2d->GetErrorZ(i), 0.);  // -1 for graphs without errors
          add(z - error, z, z + error);
        }
      }
    } else if (auto* func = dynamic_cast<TF1*>(obj)) {
      if (func->GetNdim() == 1) {
        // drawn in pad coordinates: with horizontal bars its x runs along their value axis and its values along their binned axis
        const double_t from = std::max(func->GetXmin(), (hbar) ? yMin : xMin);
        const double_t to = std::min(func->GetXmax(), (hbar) ? yMax : xMax);
        if (axisLabel == histLabel('X')) {
          if (!SpansFrame(data, 'X')) add(func->GetXmin(), 0.5 * (func->GetXmin() + func->GetXmax()), func->GetXmax());
        } else if (axisLabel == histLabel('Y')) {
          const int32_t nPoints = std::max(func->GetNpx(), 2);
          for (int32_t i = 0; i < nPoints && from < to; ++i) {
            const double_t value = func->Eval(from + (to - from) * i / (nPoints - 1));
            add(value, value, value);
          }
        }
      } else if (auto* func2d = dynamic_cast<TF2*>(func); func2d && func->GetNdim() == 2) {
        const double_t from = std::max(func2d->GetXmin(), xMin);
        const double_t to = std::min(func2d->GetXmax(), xMax);
        if (axisLabel == 'X') {
          if (!SpansFrame(data, 'X')) add(func2d->GetXmin(), 0.5 * (func2d->GetXmin() + func2d->GetXmax()), func2d->GetXmax());
        } else if (axisLabel == 'Y') {
          if (!SpansFrame(data, 'Y')) add(func2d->GetYmin(), 0.5 * (func2d->GetYmin() + func2d->GetYmax()), func2d->GetYmax());
        } else {
          const double_t fromY = std::max(func2d->GetYmin(), yMin);
          const double_t toY = std::min(func2d->GetYmax(), yMax);
          const int32_t nX = std::max(func2d->GetNpx(), 2);
          const int32_t nY = std::max(func2d->GetNpy(), 2);
          for (int32_t i = 0; i < nX && from < to; ++i) {
            for (int32_t j = 0; j < nY && fromY < toY; ++j) {
              const double_t value = func2d->Eval(from + (to - from) * i / (nX - 1), fromY + (toY - fromY) * j / (nY - 1));
              add(value, value, value);
            }
          }
        }
      }
    }
  }
  if (lowest > highest) return {};
  return std::make_pair(lowest, highest);
}

//**************************************************************************************************
/**
 * Collects the colour indices used by an object and everything it contains, except the colours predefined by ROOT.
 */
//**************************************************************************************************
void PlotPainter::CollectCustomColors(TObject* obj, std::set<int32_t>& colors)
{
  if (!obj) return;
  auto add = [&colors](int32_t color) {
    const bool isPredefined = (color >= 0 && color <= 50) || (color >= 300 && color <= kGray + 3);  // basic colours and the colour wheel
    if (!isPredefined && gROOT->GetColor(color)) colors.insert(color);
  };
  if (auto line = dynamic_cast<TAttLine*>(obj)) add(line->GetLineColor());
  if (auto fill = dynamic_cast<TAttFill*>(obj)) add(fill->GetFillColor());
  if (auto marker = dynamic_cast<TAttMarker*>(obj)) add(marker->GetMarkerColor());
  if (auto text = dynamic_cast<TAttText*>(obj)) add(text->GetTextColor());
  if (auto pad = dynamic_cast<TPad*>(obj)) {
    add(pad->GetFrameFillColor());
    add(pad->GetFrameLineColor());
  }
  if (auto hist = dynamic_cast<TH1*>(obj)) {
    for (TAxis* axis : {hist->GetXaxis(), hist->GetYaxis(), hist->GetZaxis()}) {
      add(axis->GetAxisColor());
      add(axis->GetLabelColor());
      add(axis->GetTitleColor());
    }
  }
  ForEachContained(obj, [&colors](TObject* item, const char*) { CollectCustomColors(item, colors); });
}

//**************************************************************************************************
/**
 * Calls visit with each object an object holds and its option: the primitives of a pad, the functions of histograms and graphs, the rows
 * of a legend and the lines of a TPaveText.
 */
//**************************************************************************************************
void PlotPainter::ForEachContained(TObject* obj, const std::function<void(TObject*, const char*)>& visit)
{
  auto walk = [&visit](TCollection* list) {
    if (!list) return;
    TIter next(list);
    while (TObject* item = next())
      visit(item, next.GetOption());
  };
  if (auto pad = dynamic_cast<TPad*>(obj)) walk(pad->GetListOfPrimitives());
  if (auto hist = dynamic_cast<TH1*>(obj)) walk(hist->GetListOfFunctions());
  if (auto graph = dynamic_cast<TGraph*>(obj)) walk(graph->GetListOfFunctions());
  if (auto legend = dynamic_cast<TLegend*>(obj)) walk(legend->GetListOfPrimitives());
  if (auto paveText = dynamic_cast<TPaveText*>(obj)) walk(paveText->GetListOfLines());
}

//**************************************************************************************************
/**
 * Interpreter command that defines the given colours by index with the values they have now (an existing colour is updated).
 */
//**************************************************************************************************
string PlotPainter::ColorDefinitionCommand(const std::set<int32_t>& colors)
{
  string command;
  for (const int32_t index : colors) {
    const TColor* color = gROOT->GetColor(index);
    if (!color) continue;
    command += fmt::format(" {{ TColor* c = gROOT->GetColor({idx}); if (c) {{ c->SetRGB({r}, {g}, {b}); c->SetAlpha({a}); }} else {{ new TColor({idx}, {r}, {g}, {b}, \"{name}\", {a}); }} }}",
                           fmt::arg("idx", index), fmt::arg("r", color->GetRed()), fmt::arg("g", color->GetGreen()), fmt::arg("b", color->GetBlue()), fmt::arg("a", color->GetAlpha()), fmt::arg("name", color->GetName()));
  }
  return command;
}

//**************************************************************************************************
/**
 * Interpreter command that sets a colour palette interpolated linearly between the given rgb endpoints (with their stops),
 * with the end colours before the first and after the last stop.
 * The colours are looked up by value (TColor::GetColor), so repeated execution does not create new colours.
 */
//**************************************************************************************************
string PlotPainter::GradientPaletteCommand(int32_t nColors, const vector<tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, float_t alpha)
{
  if (rgbEndpoints.size() < 2 || nColors < 1) {
    logger::error("A colour gradient needs at least two endpoints and one colour (got {} and {}).", rgbEndpoints.size(), nColors);
    return fmt::format(" gStyle->SetPalette({});", static_cast<int32_t>(kBird));
  }
  string red, green, blue, stops;
  for (const auto& [r, g, b, stop] : rgbEndpoints) {
    red += fmt::format("{},", r);
    green += fmt::format("{},", g);
    blue += fmt::format("{},", b);
    stops += fmt::format("{},", stop);
  }
  return fmt::format(
    " {{ const Int_t n = {n}; const Double_t s[] = {{{s}}}; const Double_t r[] = {{{r}}}; const Double_t g[] = {{{g}}}; const Double_t b[] = {{{b}}}; Int_t pal[{n}];"
    " for (Int_t i = 0; i < n; ++i) {{ const Double_t x = (n > 1) ? Double_t(i) / (n - 1) : 0.; Int_t k = 0; while (k < {kmax} && x > s[k + 1]) ++k;"
    " const Double_t t = (s[k + 1] > s[k]) ? std::min(1., std::max(0., (x - s[k]) / (s[k + 1] - s[k]))) : 0.;"
    " pal[i] = TColor::GetColor(Float_t(r[k] + t * (r[k + 1] - r[k])), Float_t(g[k] + t * (g[k + 1] - g[k])), Float_t(b[k] + t * (b[k + 1] - b[k])), Float_t({a})); }}"
    " gStyle->SetPalette(n, pal); }}",
    fmt::arg("n", nColors), fmt::arg("s", stops), fmt::arg("r", red), fmt::arg("g", green), fmt::arg("b", blue), fmt::arg("kmax", rgbEndpoints.size() - 2), fmt::arg("a", alpha));
}

//**************************************************************************************************
/**
 * Scales a line width by the scale factor. ROOT line widths are integers, and graphs encode an
 * exclusion zone as 100 x zone size + line width (see TGraphPainter); only the line width is scaled.
 */
//**************************************************************************************************
Width_t PlotPainter::ScaleLineWidth(Width_t width) const
{
  const int32_t sign = (width < 0) ? -1 : 1;
  const int32_t exclusionZone = std::abs(width) / 100 * 100;
  const int32_t lineWidth = std::abs(width) % 100;
  if (lineWidth == 0) return width;
  const int32_t scaled = std::clamp(static_cast<int32_t>(std::lround(lineWidth * mScale)), 1, 99);
  return static_cast<Width_t>(sign * (exclusionZone + scaled));
}

//**************************************************************************************************
/**
 * Scales the outline width of a marker by the scale factor. ROOT has no line width for markers: the markers with an outline
 * (open markers, +, x, * and alike) encode it in the style number, as 50 + i + 18 x (width - 2) for the i-th of the 18 styles
 * with an outline (see TAttMarker::GetMarkerLineWidth); filled markers are returned unchanged. kCircle, drawn as kOpenCircle, has no encoded
 * variants: it is scaled as kOpenCircle.
 */
//**************************************************************************************************
Style_t PlotPainter::ScaleMarkerStyle(Style_t style) const
{
  if (mScale == 1.) return style;
  constexpr int32_t firstEncoded = 50;
  constexpr int32_t nOutlineStyles = 18;
  const Style_t base = (style == kCircle) ? static_cast<Style_t>(kOpenCircle) : TAttMarker::GetMarkerStyleBase(style);
  for (int32_t i = 0; i < nOutlineStyles; ++i) {
    if (TAttMarker::GetMarkerStyleBase(static_cast<Style_t>(firstEncoded + i)) != base) continue;
    const int32_t width = std::max(1, static_cast<int32_t>(std::lround(TAttMarker::GetMarkerLineWidth(style) * mScale)));
    return (width == 1) ? base : static_cast<Style_t>(firstEncoded + i + nOutlineStyles * (width - 2));
  }
  return style;
}

//**************************************************************************************************
/**
 * On screen, the user-defined style that stands in for line style 2, 3 or 4 (see GeneratePlot); every other style is returned unchanged.
 */
//**************************************************************************************************
Style_t PlotPainter::ScreenLineStyle(Style_t style) const
{
  if (style < 2 || style > 4) return style;
  const Style_t screenStyle = mScreenDashStyles[style - 2];
  return (screenStyle) ? screenStyle : style;
}

//**************************************************************************************************
/**
 * Scales all absolute sizes of a drawn object (and the objects it contains) by the scale factor:
 * line widths, marker sizes, border sizes and text sizes of pixel fonts (precision 3).
 * The draw option of the object is needed for ROOT features that use these sizes for other purposes.
 * All other sizes are defined relative to the pad and therefore already scale with the canvas.
 */
//**************************************************************************************************
void PlotPainter::ApplyScale(TObject* obj, std::set<TObject*>& done, const string& drawOption)
{
  if (!obj || !done.insert(obj).second) return;
  // ROOT moves filled histograms away from the frame by half of the frame line width (integer division) and then also draws their outer
  // vertical edges (see TGraphPainter::PaintGrapHist): a frame line of width 1 has to stay 1, otherwise these edges would appear
  auto scaleFrameLineWidth = [&](Width_t width) { return (width <= 1) ? width : ScaleLineWidth(width); };
  if (auto frame = dynamic_cast<TFrame*>(obj)) {
    frame->SetLineWidth(scaleFrameLineWidth(frame->GetLineWidth()));
  } else if (auto line = dynamic_cast<TAttLine*>(obj)) {
    line->SetLineWidth(ScaleLineWidth(line->GetLineWidth()));
  }
  if (auto line = dynamic_cast<TAttLine*>(obj)) line->SetLineStyle(ScreenLineStyle(line->GetLineStyle()));
  // histograms drawn with option TEXT use their marker size as relative text size of the bin contents (see THistPainter::PaintText)
  const bool isHistText = dynamic_cast<TH1*>(obj) && TString(drawOption).Contains("TEXT", TString::kIgnoreCase);
  auto marker = dynamic_cast<TAttMarker*>(obj);
  if (marker && !isHistText) {
    marker->SetMarkerSize(marker->GetMarkerSize() * mScale);
    marker->SetMarkerStyle(ScaleMarkerStyle(marker->GetMarkerStyle()));
  }
  auto text = dynamic_cast<TAttText*>(obj);
  if (text && text->GetTextFont() % 10 == 3) text->SetTextSize(text->GetTextSize() * mScale);
  // the border size of a box is no width: 0 means no outline, 1 an outline (its width is the line width scaled above),
  // from 2 on an outline plus a shadow of that many pixels (see TPave::PaintPave): only the shadow is scaled
  if (auto pave = dynamic_cast<TPave*>(obj); pave && pave->GetBorderSize() > 1) {
    pave->SetBorderSize(std::max(2, static_cast<Int_t>(std::lround(pave->GetBorderSize() * mScale))));
  }
  if (auto pad = dynamic_cast<TPad*>(obj)) {
    pad->SetFrameLineWidth(scaleFrameLineWidth(pad->GetFrameLineWidth()));
    pad->SetFrameLineStyle(ScreenLineStyle(pad->GetFrameLineStyle()));
    pad->SetBorderSize(static_cast<Short_t>(std::lround(pad->GetBorderSize() * mScale)));
  }
  if (auto hist = dynamic_cast<TH1*>(obj)) {
    for (TAxis* axis : {hist->GetXaxis(), hist->GetYaxis(), hist->GetZaxis()}) {
      if (axis->GetLabelFont() % 10 == 3) axis->SetLabelSize(axis->GetLabelSize() * mScale);
      if (axis->GetTitleFont() % 10 == 3) axis->SetTitleSize(axis->GetTitleSize() * mScale);
    }
  }
  if (auto gaxis = dynamic_cast<TGaxis*>(obj)) {  // e.g. the radial axis of a polar drawing: label and title size are its own members
    if (gaxis->GetLabelFont() % 10 == 3) gaxis->SetLabelSize(gaxis->GetLabelSize() * mScale);
    if (gaxis->GetTextFont() % 10 == 3) gaxis->SetTitleSize(gaxis->GetTitleSize() * mScale);
  }
  if (auto grid = dynamic_cast<TGraphPolargram*>(obj)) {  // the polar grid of polar graphs: the label sizes are its own members
    if (grid->GetPolarLabelFont() % 10 == 3) grid->SetPolarLabelSize(grid->GetPolarLabelSize() * mScale);
    if (grid->GetRadialLabelFont() % 10 == 3) grid->SetRadialLabelSize(grid->GetRadialLabelSize() * mScale);
  }
  ForEachContained(obj, [&](TObject* item, const char* option) { ApplyScale(item, done, option); });
}

//**************************************************************************************************
/**
 * Returns a copy of the frame histogram with the given axis extended to newMin and / or newMax (bin contents and errors copied).
 * A newMin inside the axis comes from a log axis extended below its first positive edge: the bins with edges at or below zero, which
 * a log axis cannot show, are then left out. The lengths of the other axes and the attributes are kept; the result replaces the frame
 * in the pad and has to be drawn by the caller.
 */
//**************************************************************************************************
TH1* PlotPainter::ExtendFrameAxis(const TH1* frame, char axisLabel, optional<double_t> newMin, optional<double_t> newMax,
                                  optional<double_t> rangeMin, optional<double_t> rangeMax)
{
  const int32_t dim = frame->GetDimension();
  const int32_t extendedDim = (axisLabel == 'X') ? 0 : 1;
  const array<const TAxis*, 3> axes = {frame->GetXaxis(), frame->GetYaxis(), frame->GetZaxis()};
  // a range wholly outside the frame (20 to 30 for data from 0 to 10) also needs an edge at its inner end: a range is shown
  // in whole bins, so with the one added bin from 10 to 30 the axis would start at 10
  const TAxis* extendedAxis = axes[extendedDim];
  int32_t droppedBins = 0;
  while (newMin && *newMin >= extendedAxis->GetXmin() && droppedBins < extendedAxis->GetNbins() && extendedAxis->GetBinLowEdge(droppedBins + 1) <= 0.)
    ++droppedBins;
  const double_t keptMin = extendedAxis->GetBinLowEdge(droppedBins + 1);
  const bool innerLow = newMin && rangeMax && *rangeMax > *newMin && *rangeMax < keptMin;
  const bool innerHigh = newMax && rangeMin && *rangeMin < *newMax && *rangeMin > extendedAxis->GetXmax();
  const int32_t shift = (newMin ? 1 : 0) + (innerLow ? 1 : 0) - droppedBins;  // the bins move by the number of bins added (dropped) below
  // the edges added to the extended axis, collected before the loop (GCC 13 reports optionals read in it as maybe uninitialized)
  vector<double_t> below, above;
  if (newMin) below.push_back(*newMin);
  if (innerLow) below.push_back(*rangeMax);
  if (innerHigh) above.push_back(*rangeMin);
  if (newMax) above.push_back(*newMax);
  array<vector<double_t>, 3> edges;
  for (int32_t i = 0; i < dim; ++i) {
    if (i == extendedDim) edges[i] = below;
    for (int32_t bin = (i == extendedDim) ? droppedBins + 1 : 1; bin <= axes[i]->GetNbins() + 1; ++bin)
      edges[i].push_back(axes[i]->GetBinLowEdge(bin));
    if (i == extendedDim) edges[i].insert(edges[i].end(), above.begin(), above.end());
  }
  TH1* extended{nullptr};
  if (dim == 1) {
    extended = new TH1D(frame->GetName(), frame->GetTitle(), edges[0].size() - 1, edges[0].data());
  } else if (dim == 2) {
    extended = new TH2D(frame->GetName(), frame->GetTitle(), edges[0].size() - 1, edges[0].data(), edges[1].size() - 1, edges[1].data());
  } else {
    extended = new TH3D(frame->GetName(), frame->GetTitle(), edges[0].size() - 1, edges[0].data(), edges[1].size() - 1, edges[1].data(), edges[2].size() - 1, edges[2].data());
  }
  extended->SetDirectory(nullptr);
  extended->SetBit(kCanDelete);
  const int32_t shiftX = (extendedDim == 0) ? shift : 0;
  const int32_t shiftY = (extendedDim == 1) ? shift : 0;
  for (int32_t binZ = 1; binZ <= axes[2]->GetNbins(); ++binZ) {
    for (int32_t binY = 1; binY <= axes[1]->GetNbins(); ++binY) {
      for (int32_t binX = 1; binX <= axes[0]->GetNbins(); ++binX) {
        if (binX + shiftX < 1 || binY + shiftY < 1) continue;  // a dropped bin
        const int32_t bin = frame->GetBin(binX, binY, binZ);
        const int32_t newBin = extended->GetBin(binX + shiftX, binY + shiftY, binZ);
        extended->SetBinContent(newBin, frame->GetBinContent(bin));
        extended->SetBinError(newBin, frame->GetBinError(bin));
      }
    }
  }
  extended->SetEntries(frame->GetEntries());
  extended->SetMinimum(frame->GetMinimumStored());
  extended->SetMaximum(frame->GetMaximumStored());
  CopyStyle(*frame, *extended);
  // the axes are copied completely (attributes, labels, time format, bits, a selected range) and the extended one gets its new binning
  const array<TAxis*, 3> newAxes = {extended->GetXaxis(), extended->GetYaxis(), extended->GetZaxis()};
  for (int32_t i = 0; i < 3; ++i) {
    const bool hadRange = axes[i]->TestBit(TAxis::kAxisRange);
    axes[i]->Copy(*newAxes[i]);
    newAxes[i]->SetParent(extended);
    if (i != extendedDim) continue;
    newAxes[i]->Set(edges[i].size() - 1, edges[i].data());
    newAxes[i]->SetCanExtend(false);  // a copied labelled axis can extend: ROOT would shrink it back to the labelled bins when painting
    if (hadRange) {
      newAxes[i]->SetRange(std::max(axes[i]->GetFirst() + shift, 1), axes[i]->GetLast() + shift);
    } else {
      newAxes[i]->SetRange(0, 0);  // full new axis
    }
    if (shift && newAxes[i]->GetLabels()) {
      TIter next(newAxes[i]->GetLabels());
      while (TObject* label = next())
        label->SetUniqueID(label->GetUniqueID() + shift);
    }
  }
  return extended;
}

//**************************************************************************************************
/**
 * Warns about the first text (also of a legend, or an axis of a frame) whose size does not fit its font: a relative size of 1 or more
 * for a font of precision 0 to 2, a pixel size of at most 1 for precision 3.
 */
//**************************************************************************************************
void PlotPainter::CheckFontSizes(TList* list) const
{
  auto compatible = [this](int16_t textFont, float_t textSize, const string& what) {
    if (!textSize) return true;
    if (textFont % 10 <= 2 && textSize >= 1.f) {
      logger::warning("Plot {}: though text font {} implies a relative text size it is set to {} for {}.", mPlotLabel, textFont, textSize, what);
      return false;
    }
    if (textFont % 10 > 2 && textSize <= 1.f) {
      logger::warning("Plot {}: though text font {} implies a text size in pixel it is set to {} for {}.", mPlotLabel, textFont, textSize, what);
      return false;
    }
    return true;
  };
  // what the user set the size on, as named in show mode (pad 0: the canvas, e.g. common titles)
  auto describe = [](TObject* obj, int32_t padID) -> string {
    const string where = (padID) ? fmt::format(" of pad {}", padID) : " of the plot";
    const string name = obj->GetName();
    if (auto* entry = dynamic_cast<TLegendEntry*>(obj)) return fmt::format("the legend row '{}'{}", entry->GetLabel(), where);
    if (obj->InheritsFrom(TLegend::Class())) return ((str_starts_with(name, "LegendBox_")) ? "legend " + name.substr(10) : "a legend") + where;
    if (obj->InheritsFrom(TPaveStats::Class())) return ((str_starts_with(name, "stats_")) ? "the statistics box of data " + name.substr(6) : "a statistics box") + where;
    if (obj->InheritsFrom(TPave::Class())) return ((str_starts_with(name, "TextBox_")) ? "text " + name.substr(8) : "a text box") + where;
    return fmt::format("a text '{}'{}", obj->GetTitle(), where);
  };
  // stops at the first incompatible setting (one wrong default would otherwise warn for every text)
  std::function<bool(TList*, TPad*, int32_t)> check = [&](TList* primitives, TPad* inPad, int32_t padID) {
    if (!primitives) return true;
    for (TObject* obj : *primitives) {
      auto* pad = dynamic_cast<TPad*>(obj);
      auto* leg = dynamic_cast<TLegend*>(obj);
      auto* txt = dynamic_cast<TAttText*>(obj);
      auto* h = dynamic_cast<TH1*>(obj);
      if (pad && !check(pad->GetListOfPrimitives(), pad, pad->GetNumber())) return false;
      if (leg && !check(leg->GetListOfPrimitives(), inPad, padID)) return false;
      if (txt && !compatible(txt->GetTextFont(), txt->GetTextSize(), describe(obj, padID))) return false;
      if (h && TString(h->GetName()).BeginsWith("axis_hist")) {
        // named as the user set it: a frame drawn with HBAR shows its x axis as the y axis of the pad
        const bool hbar = inPad && IsHBarFrame(inPad, h);
        for (TAxis* ax : {h->GetXaxis(), h->GetYaxis(), h->GetZaxis()}) {
          const string axis = fmt::format("the {} axis of pad {}", HBarAxis(static_cast<char>(std::toupper(ax->GetName()[0])), hbar), padID);
          if (!compatible(ax->GetLabelFont(), ax->GetLabelSize(), "the labels of " + axis) || !compatible(ax->GetTitleFont(), ax->GetTitleSize(), "the title of " + axis)) return false;
        }
      }
    }
    return true;
  };
  check(list, nullptr, 0);
}

//**************************************************************************************************
/**
 * Whether data has errors as ROOT draws them by default: a histogram with stored errors of which at least one is not zero
 * (a profile always computes them), a graph with a y error that is not zero. With countErrors, also a histogram without stored
 * errors whose contents give it errors (the square roots of the contents, which ROOT draws only when asked to). With xErrors, also a
 * graph with only x errors. Histograms are 1d (the bins 1 to NbinsX are looked at).
 */
//**************************************************************************************************
bool PlotPainter::HasErrors(const TObject* obj, bool countErrors, bool xErrors)
{
  if (auto hist = dynamic_cast<const TH1*>(obj)) {
    if (hist->GetSumw2N() == 0 && !hist->InheritsFrom(TProfile::Class()) && !countErrors) return false;
    for (int32_t bin = 1; bin <= hist->GetNbinsX(); ++bin) {
      if (hist->GetBinError(bin) != 0.) return true;
    }
    return false;
  }
  if (auto graph = dynamic_cast<const TGraph*>(obj)) {
    for (int32_t i = 0; i < graph->GetN(); ++i) {
      if (graph->GetErrorYlow(i) > 0. || graph->GetErrorYhigh(i) > 0.) return true;
      if (xErrors && (graph->GetErrorXlow(i) > 0. || graph->GetErrorXhigh(i) > 0.)) return true;
    }
  }
  return false;
}

//**************************************************************************************************
/**
 * Determines which of the legend symbols (P marker, L line, F fill, E error bar) show what ROOT actually draws for an object with the given
 * drawing option and its attributes, and how the outline of a fill symbol must look (TLegend surrounds an F without L by the entry's line).
 * (verified with ROOT 6.40 by comparing the painted plot and legend for all aliases and the common ROOT options:
 * lines of width 0 are not drawn; hollow fill areas are outlined thin in the fill colour (as TLegend does), hollow boxes and bars
 * thin and solid in the line colour (not with line width 0), filled ones have no outline except graph 5 boxes (thin);
 * histograms with Sumw2 or E draw the errors with markers (skipping markers of size 0) and no line unless HIST is given; if all errors are zero,
 * ROOT drops them and draws the histogram as steps unless P, L, C or * is given; graphs draw error boxes and bands only with errors;
 * graph brackets mark x and y errors; polar graphs draw error bars only with E;
 * 2d drawings coloured by the palette have no symbol, surfaces their mesh lines)
 */
//**************************************************************************************************
PlotPainter::legend_symbol_t PlotPainter::GetLegendSymbol(TObject* obj, string option)
{
  const bool hasText = TString(option).Contains("TEXT", TString::kIgnoreCase);
  option = SymbolOption(option);
  auto takeToken = [&option](const string& token) {
    const size_t pos = option.find(token);
    if (pos == string::npos) return false;
    option.erase(pos, token.size());
    return true;
  };
  auto has = [&option](char c) { return option.find(c) != string::npos; };
  auto fill = dynamic_cast<TAttFill*>(obj);
  auto line = dynamic_cast<TAttLine*>(obj);
  auto marker = dynamic_cast<TAttMarker*>(obj);
  const bool hasFill = fill && fill->GetFillStyle() != 0 && fill->GetFillColor() != 0;
  const bool hasLine = line && line->GetLineWidth() > 0;
  const string L = (hasLine) ? "L" : "";
  const string E = (hasLine) ? "E" : "";
  // a fill area (a hollow one is outlined thin in the fill colour, as the symbol of TLegend) and a box (a hollow one in the line colour);
  // hollow ones are not outlined with line width 0
  auto area = [&](outline_t outline) -> legend_symbol_t {
    if (!hasFill) return (hasLine) ? legend_symbol_t{"F", outline_t::none} : legend_symbol_t{};
    return {"F", outline};
  };
  auto box = [&](outline_t outline = outline_t::none) -> legend_symbol_t {
    if (!hasFill) return (hasLine) ? legend_symbol_t{"F", outline_t::thin} : legend_symbol_t{};
    return {"F", outline};
  };
  auto join = [](legend_symbol_t symbol, const string& more) {
    symbol.elements += more;
    return symbol;
  };

  const bool isGraph2D = obj->InheritsFrom(TGraph2D::Class());
  const bool isFunction2D = obj->InheritsFrom(TF2::Class());
  if (isGraph2D || isFunction2D || obj->InheritsFrom(TH2::Class()) || obj->InheritsFrom(TH3::Class())) {
    takeToken("POL");  // polar coordinates, not a symbol
    // the contents as numbers and nothing else (TEXT, TEXT45; with an E ROOT writes the errors below them, TEXTE): no symbol
    // (a TH2Poly is painted with the outlines of its bins as well: its line)
    const bool poly = obj->InheritsFrom(TH2Poly::Class());
    if (hasText && obj->InheritsFrom(TH2::Class()) && option.find_first_not_of(" 0123456789E") == string::npos) return (poly) ? legend_symbol_t{L} : legend_symbol_t{};
    // coloured by the palette (also LEGO2, SURF1-4, the filled contours, the boxes of 3d histograms coloured by the content and the
    // coloured triangles of 2d graphs)
    if (IsFilledContour(option)) return {};
    for (const char* token : {"COL", "Z", "LEGO2", "SURF1", "SURF2", "SURF3", "SURF4", "CONT1", "BOX2", "ISO", "TRI1", "TRI2"}) {
      if (str_contains(option, token)) return {};
    }
    if (isGraph2D) {
      if (str_contains(option, "TRIW") || str_contains(option, "LINE")) return {L};  // a wire mesh, a line through the points
      if (str_contains(option, "TRI")) return area(outline_t::line);                 // triangles in the fill colour, edged in the line colour
      if (has('P')) return {"P"};
    }
    if (isFunction2D) return (takeToken("FC") && hasFill) ? legend_symbol_t{"F", outline_t::none} : legend_symbol_t{L};
    if (obj->InheritsFrom(TH2Poly::Class()) && !str_contains(option, "LEGO") && !str_contains(option, "SURF")) {
      // ROOT draws polygon bins only filled, outlined or as markers (THistPainter::PaintTH2PolyBins), not as boxes or contours
      legend_symbol_t symbol = (has('F') && hasFill) ? legend_symbol_t{"F", outline_t::none} : legend_symbol_t{};
      if (has('L')) symbol.elements += L;
      if (has('P')) symbol.elements += "P";
      return symbol;
    }
    if (str_contains(option, "CANDLE") || str_contains(option, "VIOLIN")) return (hasFill) ? area(outline_t::line) : legend_symbol_t{L};
    if (str_contains(option, "BOX")) return box();
    if (str_contains(option, "CONT") || str_contains(option, "SURF")) return {L};  // contour lines, mesh
    return (hasFill) ? area(outline_t::line) : legend_symbol_t{L};
  }
  if (obj->InheritsFrom(TF1::Class())) {
    // a function is drawn with markers at its sampling points with P, otherwise as a curve that a fill colours down to zero
    if (has('P')) return {"P"};
    return (hasFill) ? area(outline_t::line) : legend_symbol_t{L};
  }
  // the symbol of a graph painted without its errors (TGraphPainter::PaintGraphSimple) with the letters of an option
  auto simpleGraph = [&](const string& letters) {
    auto in = [&letters](char c) { return letters.find(c) != string::npos; };
    const bool lineDrawn = in('L') || in('C');
    legend_symbol_t symbol;
    if (in('F')) symbol = area((lineDrawn) ? outline_t::line : outline_t::none);
    if (in('B')) symbol = join(box(), symbol.elements);
    if (in('P') || in('*')) symbol.elements += "P";
    if (lineDrawn) symbol.elements += L;
    return symbol;
  };
  if (auto multi = dynamic_cast<TGraphMultiErrors*>(obj); multi && multi->GetNYErrors() > 0 && HasErrors(multi)) {
    // the option split at ';' as ROOT does (TGraphPainter::PaintGraphMultiErrors): the graph itself, then one part per set of y errors
    // (with fewer parts the first is also that of the first set, sets without a part are drawn as error bars); the graph is painted only
    // where a set is drawn as error bars, or where no errors are drawn at all
    const size_t nSets = static_cast<size_t>(multi->GetNYErrors());
    vector<string> parts(nSets + 1);
    string rest = option;
    size_t filled = 0;
    if (static_cast<size_t>(std::count(rest.begin(), rest.end(), ';')) < nSets) parts[filled++] = rest.substr(0, rest.find(';'));
    for (size_t pos = rest.find(';'); pos != string::npos && filled <= nSets; pos = rest.find(';')) {
      parts[filled++] = rest.substr(0, pos);
      rest.erase(0, pos + 1);
    }
    if (filled <= nSets) parts[filled] = rest;
    auto in = [](const string& part, const char* token) { return part.find(token) != string::npos; };
    string global = parts[0];
    for (const char* ignored : {"X0", "Y0"}) {
      for (size_t pos = global.find(ignored); pos != string::npos; pos = global.find(ignored))
        global.erase(pos, 2);
    }
    legend_symbol_t symbol;
    bool anyErrors = false, graphPainted = false, allBoxesOrBands = true;
    for (size_t set = 1; set <= nSets; ++set) {
      const string& part = parts[set];
      const bool band = in(part, "3") || in(part, "4");
      const bool boxes = in(part, "2") || in(part, "5");
      graphPainted |= !band && !boxes && !in(part, "[]") && !in(part, "||");
      allBoxesOrBands &= band || boxes;
      if (in(part, "X")) continue;  // this set is not drawn
      anyErrors = true;
      if (band || boxes) {
        if (!str_contains(symbol.elements, "F")) symbol = join((band) ? area(outline_t::none) : box((in(part, "5")) ? outline_t::thin : outline_t::none), symbol.elements);
      } else if (!str_contains(symbol.elements, "E")) {
        symbol.elements += E;
      }
    }
    if (!anyErrors && in(global, "X")) return simpleGraph(global);
    // the x errors, left out where every set is drawn as boxes or bands (they show the x errors themselves)
    bool xErrors = false;
    for (int32_t i = 0; i < multi->GetN() && !xErrors; ++i)
      xErrors = multi->GetErrorXlow(i) > 0. || multi->GetErrorXhigh(i) > 0.;
    if (xErrors && !in(global, "X") && !allBoxesOrBands && !str_contains(symbol.elements, "E")) symbol.elements += E;
    if (graphPainted) {
      for (char element : simpleGraph(global).elements) {
        if (!str_contains(symbol.elements, string(1, element))) symbol.elements += element;
      }
    }
    return symbol;
  }
  if (auto graph = dynamic_cast<TGraph*>(obj)) {
    // a polar graph draws its error bars only with E (TGraphPainter::PaintGraphPolar)
    const bool hasErrors = HasErrors(graph) && (has('E') || !graph->InheritsFrom(TGraphPolar::Class()));
    const bool lineDrawn = has('L') || has('C');
    legend_symbol_t symbol;
    if (str_contains(option, "[]")) {  // brackets at the ends of the x and y errors
      if (HasErrors(graph, false, true)) symbol.elements = E;
      return symbol;
    }
    if (has('2') || has('3') || has('4') || has('5')) {  // error boxes and bands, drawn only with errors
      if (hasErrors) symbol = (has('3') || has('4')) ? area(outline_t::none) : box((has('5')) ? outline_t::thin : outline_t::none);
    } else if (hasErrors && !has('X')) {
      symbol.elements = E;
    }
    if (has('F')) symbol = join(area((lineDrawn) ? outline_t::line : outline_t::none), symbol.elements);
    if (has('B')) symbol = join(box(), symbol.elements);
    // ROOT paints line and markers before the error band (TGraphPainter::PaintGraphErrors): an opaque band hides them
    const TColor* fillColor = (hasFill) ? gROOT->GetColor(fill->GetFillColor()) : nullptr;
    const bool hiddenByBand = hasErrors && (has('3') || has('4')) && fill->GetFillStyle() == 1001 && fillColor && fillColor->GetAlpha() == 1.f;
    if (hiddenByBand) return symbol;
    if (has('P') || has('*')) symbol.elements += "P";
    if (lineDrawn) symbol.elements += L;
    return symbol;
  }
  if (auto hist = dynamic_cast<TH1*>(obj)) {
    if (str_contains(option, "HBAR")) return box();  // bars only, without the errors or markers of other options
    if (str_contains(option, "LEGO")) return box();  // the bars of a lego (the E of the word is no error option)
    const bool noErrors = takeToken("HIST");
    // E0 - E6 (the digits of other options, as in LF2, are no error types)
    char errorType = '\0';
    for (size_t pos = option.find('E'); pos != string::npos; pos = option.find('E', pos + 1)) {
      if (pos + 1 < option.size() && std::isdigit(static_cast<unsigned char>(option[pos + 1]))) errorType = option[pos + 1];
    }
    const bool nonZeroErrors = HasErrors(hist, true);
    const bool markers = has('P') || has('*');
    const bool lineDrawn = has('L') || has('C');
    // ROOT draws the errors with Sumw2 (a profile has them) or E; if all are zero it drops them and draws steps unless P, L, C or * is given
    // an E after HIST asks for the errors again, and the steps are then drawn over them (THistPainter::Paint)
    const bool errorsAsked = has('E') || (!noErrors && (hist->GetSumw2N() > 0 || hist->InheritsFrom(TProfile::Class())));
    if (errorsAsked && nonZeroErrors) {  // markers with the errors (no line, also with L or C), markers of size 0 are skipped
      const string P = (marker && marker->GetMarkerSize() > 0) ? "P" : "";
      legend_symbol_t symbol{E + P};
      if (errorType >= '3' && errorType <= '6') symbol = join(area(outline_t::none), P);  // fill areas
      if (errorType == '2') symbol = join(box(), P);                                      // boxes
      // the steps are painted over the errors (TLegend draws the error bar of a filled row only with its line: L)
      if (noErrors) symbol = (hasFill) ? join(area(outline_t::line), L + symbol.elements) : join(symbol, L);
      return symbol;
    }
    const bool drawnAsSteps = errorsAsked && !markers && !lineDrawn;
    if (!drawnAsSteps && markers && !lineDrawn && !has('B') && !has('F')) return {"P"};  // markers only
    if (has('B')) return box();                                                          // bars
    legend_symbol_t symbol = (hasFill) ? area(outline_t::line) : legend_symbol_t{L};     // steps, lines or curves (HIST L and C fill the histogram if it has a fill colour)
    if (markers) symbol.elements += "P";
    return symbol;
  }
  return {E + "P"};
}

//**************************************************************************************************
/**
 * Draw the shapes of a pad that belong to one layer, with the final frame (after the axis room): the kinds over the whole frame
 * take its edges, regions in axis values are cut at it, lines and arrows between two points are not cut (as TLine).
 * insertAfter: put the shapes behind this primitive (the frame histogram for the layer behind the data) instead of at the end.
 */
//**************************************************************************************************
void PlotPainter::DrawShapes(const Plot::Pad& pad, const Plot::Pad& padDefaults, uint8_t padID, TPad* pad_ptr, Plot::Pad::Shape::layer_t layer, TObject* insertAfter)
{
  using Shape = Plot::Pad::Shape;
  using kind_t = Shape::kind_t;
  // TLine, TArrow, TBox and TEllipse take axis values (they convert them to pad coordinates, log10 on a log axis, when painted)
  const double_t xMin = FromPad(pad_ptr->GetUxmin(), pad_ptr->GetLogx()), xMax = FromPad(pad_ptr->GetUxmax(), pad_ptr->GetLogx());
  const double_t yMin = FromPad(pad_ptr->GetUymin(), pad_ptr->GetLogy()), yMax = FromPad(pad_ptr->GetUymax(), pad_ptr->GetLogy());
  std::map<kind_t, uint16_t> numberOfKind;  // over all layers: the nth shape of a kind is the nth call that added one
  for (const auto& shape : pad.GetShapes()) {
    const kind_t kind = shape->GetKind();
    const uint16_t number = ++numberOfKind[kind];
    // named in messages as in show mode: "vertical line 2" is the second call of AddVerticalLine
    const string shapeName = Plot::Pad::Shape::KindLabel(kind) + " " + std::to_string(number);
    if (shape->GetLayer() != layer) continue;
    const auto& c = shape->GetCoordinates();
    const coordinates_t coordinates = get_first_or(user_coordinates, shape->GetCoordinateSystem(), pad.GetDefaultShapeCoordinates(), padDefaults.GetDefaultShapeCoordinates());
    const bool isUser = (coordinates == user_coordinates);
    const bool cutAtFrame = (coordinates != pad_coordinates);  // in fractions of the pad a shape may lie outside of the frame on purpose
    // fractions of the frame or the pad: the part of the pad they span
    const std::array<double_t, 4> span = (coordinates == frame_coordinates) ? FrameInPad(pad_ptr) : std::array<double_t, 4>{0., 0., 1., 1.};  // x1, y1, x2, y2
    const size_t nExpected = (kind == kind_t::vertical_line || kind == kind_t::horizontal_line) ? 1u : ((kind == kind_t::region_x || kind == kind_t::region_y) ? 2u : 4u);
    // a polygon with too few points and positions that are not finite numbers were reported when the shape was added
    if ((kind == kind_t::polygon) ? (c.size() < 6 || c.size() % 2) : (c.size() != nExpected)) continue;
    const bool finite = std::all_of(c.begin(), c.end(), [](double_t value) { return std::isfinite(value); });
    if (!finite) continue;
    const bool isLine = kind == kind_t::line || kind == kind_t::vertical_line || kind == kind_t::horizontal_line;
    if (isLine && (shape->GetFillColor() || shape->GetFillStyle() || shape->GetFillAlpha())) {
      ReportIgnored(fmt::format("The fill of {} of pad {}", shapeName, padID), "a line has no area (an arrow fills its head)");
    }
    // positions as axis values: given so, or fractions of the frame or the pad converted; a log axis has no position for values at or
    // below zero: they are put at the frame edge, where ROOT puts them (TPad::XtoPad), as for boxes and the free space they look for
    bool atFrameEdge{};
    auto valueX = [&](double_t x) {
      if (!isUser) return FromPad(pad_ptr->GetX1() + (span[0] + x * (span[2] - span[0])) * (pad_ptr->GetX2() - pad_ptr->GetX1()), pad_ptr->GetLogx());
      if (pad_ptr->GetLogx() && x <= 0.) atFrameEdge = true;
      return (pad_ptr->GetLogx() && x <= 0.) ? xMin : x;
    };
    auto valueY = [&](double_t y) {
      if (!isUser) return FromPad(pad_ptr->GetY1() + (span[1] + y * (span[3] - span[1])) * (pad_ptr->GetY2() - pad_ptr->GetY1()), pad_ptr->GetLogy());
      if (pad_ptr->GetLogy() && y <= 0.) atFrameEdge = true;
      return (pad_ptr->GetLogy() && y <= 0.) ? yMin : y;
    };
    auto skip = [&](const char* reason) { logger::warning("The {} of pad {} is not drawn: {}.", shapeName, padID, reason); };

    TObject* object{};
    TObject* outline{};  // drawn after the fill: the outline of a polygon
    bool isRegion{};
    switch (kind) {
      case kind_t::line:
      case kind_t::arrow: {
        const double_t x1 = valueX(c[0]), y1 = valueY(c[1]), x2 = valueX(c[2]), y2 = valueY(c[3]);
        if (kind == kind_t::arrow) {
          object = new TArrow(x1, y1, x2, y2, shape->GetArrowSize().value_or(0.03f), shape->GetArrowHead().value_or("|>").data());
        } else {
          object = new TLine(x1, y1, x2, y2);
        }
        break;
      }
      case kind_t::vertical_line:
      case kind_t::horizontal_line: {
        const bool isVertical = (kind == kind_t::vertical_line);
        const double_t pos = (isVertical) ? valueX(c[0]) : valueY(c[0]);
        // compared in pad coordinates: 10^log10(limit) is not always the limit, so a line at a limit of a log axis would count as outside
        const bool logAxis = (isVertical) ? pad_ptr->GetLogx() : pad_ptr->GetLogy();
        const double_t padPos = ToPad(pos, logAxis);
        // in fractions of the pad it may lie beside the frame (spanning its height or width), as a region, but not outside of the pad;
        // with a tolerance: a position at an edge given in frame or pad coordinates comes back off by rounding
        const double_t frameMin = (isVertical) ? pad_ptr->GetUxmin() : pad_ptr->GetUymin(), frameMax = (isVertical) ? pad_ptr->GetUxmax() : pad_ptr->GetUymax();
        const double_t padMin = (isVertical) ? pad_ptr->GetX1() : pad_ptr->GetY1(), padMax = (isVertical) ? pad_ptr->GetX2() : pad_ptr->GetY2();
        if (cutAtFrame && (padPos < frameMin - 1e-9 * (frameMax - frameMin) || padPos > frameMax + 1e-9 * (frameMax - frameMin))) {
          skip("its position is outside of the frame");
          continue;
        }
        if (!cutAtFrame && (padPos < padMin - 1e-9 * (padMax - padMin) || padPos > padMax + 1e-9 * (padMax - padMin))) {
          skip("its position is outside of the pad");
          continue;
        }
        object = (isVertical) ? new TLine(pos, yMin, pos, yMax) : new TLine(xMin, pos, xMax, pos);
        break;
      }
      case kind_t::region:
      case kind_t::region_x:
      case kind_t::region_y: {
        double_t x1 = xMin, x2 = xMax, y1 = yMin, y2 = yMax;
        if (kind == kind_t::region) {
          x1 = valueX(c[0]), y1 = valueY(c[1]), x2 = valueX(c[2]), y2 = valueY(c[3]);
        } else if (kind == kind_t::region_x) {
          x1 = valueX(c[0]), x2 = valueX(c[1]);
        } else {
          y1 = valueY(c[0]), y2 = valueY(c[1]);
        }
        if (x1 > x2) std::swap(x1, x2);
        if (y1 > y2) std::swap(y1, y2);
        if (cutAtFrame) {
          x1 = std::max(x1, xMin), x2 = std::min(x2, xMax), y1 = std::max(y1, yMin), y2 = std::min(y2, yMax);
        }
        if (x1 >= x2 || y1 >= y2) {
          skip("it is outside of the frame");
          continue;
        }
        // in fractions of the pad it may lie beside the frame, but not wholly outside of the pad
        if (!cutAtFrame && (ToPad(x2, pad_ptr->GetLogx()) <= pad_ptr->GetX1() || ToPad(x1, pad_ptr->GetLogx()) >= pad_ptr->GetX2() || ToPad(y2, pad_ptr->GetLogy()) <= pad_ptr->GetY1() || ToPad(y1, pad_ptr->GetLogy()) >= pad_ptr->GetY2())) {
          skip("it is outside of the pad");
          continue;
        }
        object = new TBox(x1, y1, x2, y2);
        isRegion = true;
        break;
      }
      case kind_t::ellipse: {
        if (c[2] <= 0. || c[3] <= 0.) continue;  // reported when it was added
        const double_t x = valueX(c[0]), y = valueY(c[1]);
        if (isUser && (pad_ptr->GetLogx() || pad_ptr->GetLogy())) {
          logger::warning("The {} of pad {} is drawn distorted: TEllipse does not convert its radii on a log axis.", shapeName, padID);
        }
        // fractions as radii in pad coordinates: on linear axes the axis units TEllipse adds to its centre
        const double_t rx = (isUser) ? c[2] : c[2] * (span[2] - span[0]) * (pad_ptr->GetX2() - pad_ptr->GetX1());
        const double_t ry = (isUser) ? c[3] : c[3] * (span[3] - span[1]) * (pad_ptr->GetY2() - pad_ptr->GetY1());
        const auto arc = shape->GetArc().value_or(std::pair<double_t, double_t>{0., 360.});
        const double_t rotation = shape->GetRotation().value_or(0.);
        if (isUser || (!(pad_ptr->GetLogx() || pad_ptr->GetLogy()) && rotation == 0.)) {
          object = new TEllipse(x, y, rx, ry, arc.first, arc.second, rotation);
          break;
        }
        // on a log axis TEllipse adds the radii to the centre in axis values, and it rotates in axis units: an ellipse in fractions on a log
        // pad or with a rotation is drawn as the polygon of its perimeter computed in pad coordinates, rotated in pixels so that it keeps
        // its shape (an arc as a sector, from the centre and back to it, as TEllipse draws it)
        const bool logX = pad_ptr->GetLogx(), logY = pad_ptr->GetLogy();
        const double_t px = ToPad(x, logX), py = ToPad(y, logY);
        const double_t theta = rotation * TMath::DegToRad();
        // pixels per pad coordinate
        const double_t sx = pad_ptr->GetAbsWNDC() * pad_ptr->GetWw() / (pad_ptr->GetX2() - pad_ptr->GetX1());
        const double_t sy = pad_ptr->GetAbsHNDC() * pad_ptr->GetWh() / (pad_ptr->GetY2() - pad_ptr->GetY1());
        const bool fullTurn = arc.second - arc.first >= 360.;
        vector<double_t> xs, ys;
        auto add = [&](double_t u, double_t v) {
          xs.push_back(FromPad(u, logX));
          ys.push_back(FromPad(v, logY));
        };
        if (!fullTurn) add(px, py);
        for (int32_t i = 0; i <= kEllipseSteps; ++i) {
          const double_t phi = (arc.first + (arc.second - arc.first) * i / kEllipseSteps) * TMath::DegToRad();
          const double_t dx = rx * sx * std::cos(phi), dy = ry * sy * std::sin(phi);
          add(px + (dx * std::cos(theta) - dy * std::sin(theta)) / sx, py + (dx * std::sin(theta) + dy * std::cos(theta)) / sy);
        }
        if (!fullTurn) add(px, py);
        object = new TPolyLine(static_cast<int32_t>(xs.size()), xs.data(), ys.data(), "f");
        outline = new TPolyLine(static_cast<int32_t>(xs.size()), xs.data(), ys.data());
        break;
      }
      case kind_t::polygon: {
        // cut at the frame (Sutherland-Hodgman, edge by edge) in pad coordinates, where the edges are straight also on log axes
        vector<std::pair<double_t, double_t>> points;
        for (size_t i = 0; i + 1 < c.size(); i += 2) {
          points.emplace_back(ToPad(valueX(c[i]), pad_ptr->GetLogx()), ToPad(valueY(c[i + 1]), pad_ptr->GetLogy()));
        }
        if (cutAtFrame) {
          // inside: of the four frame edges (axis, limit, sign: lower or upper limit)
          for (auto [axis, limit, sign] : {std::tuple{0, pad_ptr->GetUxmin(), 1.}, std::tuple{0, pad_ptr->GetUxmax(), -1.}, std::tuple{1, pad_ptr->GetUymin(), 1.}, std::tuple{1, pad_ptr->GetUymax(), -1.}}) {
            auto coord = [axis = axis](const std::pair<double_t, double_t>& p) { return (axis == 0) ? p.first : p.second; };
            auto inside = [&, limit = limit, sign = sign](const std::pair<double_t, double_t>& p) { return sign * (coord(p) - limit) >= 0.; };
            vector<std::pair<double_t, double_t>> cut;
            for (size_t i = 0; i < points.size(); ++i) {
              const auto& a = points[i];
              const auto& b = points[(i + 1) % points.size()];
              if (inside(a)) cut.push_back(a);
              if (inside(a) != inside(b)) {
                const double_t t = (limit - coord(a)) / (coord(b) - coord(a));
                cut.emplace_back(a.first + t * (b.first - a.first), a.second + t * (b.second - a.second));
              }
            }
            points = cut;
            if (points.empty()) break;
          }
        }
        if (points.size() < 3) {
          skip("it is outside of the frame");
          continue;
        }
        points.push_back(points.front());  // closed
        vector<double_t> x, y;
        for (const auto& [px, py] : points) {
          x.push_back(FromPad(px, pad_ptr->GetLogx()));
          y.push_back(FromPad(py, pad_ptr->GetLogy()));
        }
        object = new TPolyLine(static_cast<int32_t>(x.size()), x.data(), y.data(), "f");
        if (shape->GetLineColor() || shape->GetLineStyle() || shape->GetLineWidth() || shape->GetLineAlpha()) {
          outline = new TPolyLine(static_cast<int32_t>(x.size()), x.data(), y.data());
        }
        isRegion = true;  // filled like a region
        break;
      }
    }
    if (!object) continue;
    // a region reaching to or below zero on a log axis spans to the frame edge as meant; other positions put there are reported
    if (atFrameEdge && kind != kind_t::region && kind != kind_t::region_x && kind != kind_t::region_y) {
      logger::warning("Plot {}: the {} of pad {} is put at the edge of the frame where a position is at or below zero: a log axis has no position for it.", mPlotLabel, shapeName, padID);
    }

    // line: black, the default line width of the pad; fill: regions light grey and translucent, arrow heads in the line colour, ellipses open
    auto* line = dynamic_cast<TAttLine*>(object);
    auto* fill = dynamic_cast<TAttFill*>(object);
    line->SetLineColor(ColorWithAlpha(kBlack, shape->GetLineColor(), shape->GetLineAlpha()));
    line->SetLineStyle(shape->GetLineStyle().value_or(kSolid));
    if (auto width = get_first(shape->GetLineWidth(), pad.GetDefaultLineWidth(), padDefaults.GetDefaultLineWidth())) line->SetLineWidth(static_cast<Width_t>(*width));
    if (fill) {
      const bool hasFill = shape->GetFillColor() || shape->GetFillStyle();
      if (isRegion && !hasFill) {
        fill->SetFillColor(TColor::GetColorTransparent(kGray, 0.3f));
        fill->SetFillStyle(1001);
      } else if (kind == kind_t::arrow && !hasFill) {
        fill->SetFillColor(line->GetLineColor());
        fill->SetFillStyle(1001);
      } else if (kind == kind_t::ellipse && !hasFill && !shape->GetFillAlpha()) {  // an alpha alone fills it (in grey)
        fill->SetFillStyle(0);
      } else {
        fill->SetFillColor(shape->GetFillColor().value_or(color_t(kGray)).ToIndex());
        fill->SetFillStyle(shape->GetFillStyle().value_or(1001));
      }
      if (shape->GetFillAlpha()) fill->SetFillColor(TColor::GetColorTransparent(fill->GetFillColor(), *shape->GetFillAlpha()));
    }
    // a region gets its outline only when a line is set for it (a box with option l, a polygon as second, open polyline)
    const bool regionOutline = kind != kind_t::polygon && isRegion && (shape->GetLineColor() || shape->GetLineStyle() || shape->GetLineWidth() || shape->GetLineAlpha());
    if (outline) line->Copy(*dynamic_cast<TAttLine*>(outline));
    const uint32_t drawnID = Shape::EncodeDrawnID({kind, number, coordinates});
    // the web canvas draws data in the layer of the frame and shapes above it: there, shapes behind the data join that layer (an
    // ellipse cannot; one in fractions of the pad stays, since the frame layer would cut it)
    if (layer == Shape::layer_t::behind_data && cutAtFrame && kind != kind_t::ellipse) mWebBehindShapes[padID].insert(drawnID);
    for (TObject* drawn : {object, outline}) {
      if (!drawn) continue;
      drawn->SetUniqueID(drawnID);  // for the position reported by a double-click in show mode
      drawn->SetBit(kCanDelete);    // owned by the pad
      const char* option = (drawn == object && regionOutline) ? "l" : ((drawn == object && dynamic_cast<TPolyLine*>(drawn)) ? "f" : "");
      if (insertAfter) {
        // AddAfter makes a link without draw option (which then is the option of the object): with an option, the primitives after the
        // insertion point are added anew behind the shape, with their options
        TList* primitives = pad_ptr->GetListOfPrimitives();
        if (*option) {
          vector<std::pair<TObject*, TString>> tail;
          TObjLink* after = primitives->FirstLink();
          while (after && after->GetObject() != insertAfter)
            after = after->Next();
          for (TObjLink* link = (after) ? after->Next() : nullptr; link;) {
            TObjLink* next = link->Next();
            tail.emplace_back(link->GetObject(), link->GetOption());
            primitives->Remove(link);
            link = next;
          }
          primitives->Add(drawn, option);
          for (const auto& [later, laterOption] : tail)
            primitives->Add(later, laterOption);
        } else {
          primitives->AddAfter(insertAfter, drawn);
        }
        insertAfter = drawn;
      } else {
        pad_ptr->GetListOfPrimitives()->Add(drawn, option);
      }
    }
  }
}

//**************************************************************************************************
/**
 * Draws a legend or text box into the pad, with the text defaults of the pad where the box sets none; returns false for an empty box.
 */
//**************************************************************************************************
bool PlotPainter::DrawBox(variant<shared_ptr<Plot::Pad::LegendBox>, shared_ptr<Plot::Pad::TextBox>> boxVariant, const Plot::Pad& pad,
                          const Plot::Pad& padDefaults, TPad* pad_ptr, const string& name)
{
  auto generate = [&](auto& box) -> TPave* {
    const box_text_t text{get_first(box->GetTextFont(), pad.GetDefaultTextFont(), padDefaults.GetDefaultTextFont()),
                          get_first(box->GetTextSize(), pad.GetDefaultTextSize(), padDefaults.GetDefaultTextSize()),
                          get_first(box->GetTextColor(), pad.GetDefaultTextColor(), padDefaults.GetDefaultTextColor()),
                          get_first(box->GetTextAlpha(), pad.GetDefaultTextAlpha(), padDefaults.GetDefaultTextAlpha())};
    const coordinates_t coordinates = get_first_or(frame_coordinates, box->GetCoordinateSystem(), pad.GetDefaultBoxCoordinates(), padDefaults.GetDefaultBoxCoordinates());
    TPave* generated = GenerateBox(box, coordinates, text, pad_ptr, name);
    if (generated) generated->SetUniqueID(generated->GetUniqueID() | coordinates);  // a double-click in show mode reports the position as given
    return generated;
  };
  TPave* pave = std::visit(generate, boxVariant);
  if (!pave) return false;
  pave->SetName(name.data());
  pave->SetBit(kCanDelete);  // owned by the pad
  pave->Draw("SAME");
  pave->ConvertNDCtoPad();  // ROOT sets the NDC coordinates of a box only when it is painted: the placement of the next boxes needs them
  return true;
}

//**************************************************************************************************
/**
 * The drawn data a legend row refers to (named "<number of the data in the pad>:<name>" when drawn), in the pad or in the pad padID,
 * with the option it is drawn with (which TObject::GetDrawOption finds only in the current pad); data with a legend row but nothing
 * painted is found as well.
 */
//**************************************************************************************************
std::pair<TObject*, string> PlotPainter::FindDrawn(TPad* pad, uint16_t dataID, const optional<uint8_t>& padID) const
{
  TPad* source = (padID) ? dynamic_cast<TPad*>(pad->GetCanvas()->GetPrimitive(("Pad_" + std::to_string(*padID)).data())) : pad;
  if (!source) return {nullptr, ""};
  const string prefix = std::to_string(dataID) + ":";
  for (TObjLink* link = source->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
    if (str_starts_with(link->GetObject()->GetName(), prefix)) return {link->GetObject(), link->GetOption()};
  }
  if (auto notPainted = mNotPainted.find({source, dataID}); notPainted != mNotPainted.end()) {
    return notPainted->second;
  }
  return {nullptr, ""};
}

//**************************************************************************************************
/**
 * Font and size of a legend row that sets one of them: the other one taken from the box, a size inherited across font precisions
 * converted (pixels for precision 3, a fraction of the pad otherwise), so that both are given to the row and scale together.
 */
//**************************************************************************************************
std::pair<int16_t, float_t> PlotPainter::EntryText(const Plot::Pad::LegendEntry& entry, int16_t textFont, float_t textSize, const TVirtualPad* pad) const
{
  const int16_t font = entry.GetTextFont().value_or(textFont);
  if (entry.GetTextSize()) return {font, *entry.GetTextSize()};
  if ((font % 10 > 2) == (textFont % 10 > 2)) return {font, textSize};
  const double_t heightPixel = TextHeightPixel(textFont, textSize, pad);
  const auto [width, height] = TextPadSizePixel(pad);
  return {font, static_cast<float_t>((font % 10 > 2) ? heightPixel / mScale : heightPixel / std::min(width, height))};
}

//**************************************************************************************************
/**
 * Adds the rows of a legend box (their labels with the placeholders replaced: lines) to the legend, in nColumns columns of nRows rows,
 * filled row by row or top down: each with the symbol of the data it refers to (and of the data added with AddSymbolOf) in the look of
 * that data, overridden by the defaults of the box and by the settings of the row.
 */
//**************************************************************************************************
void PlotPainter::AddLegendRows(TLegend* legend, const Plot::Pad::LegendBox& box, const vector<string>& lines, uint8_t nColumns, uint16_t nRows, bool orderTopDown,
                                int16_t textFont, float_t textSize, TPad* pad)
{
  const uint16_t nLines = lines.size();
  const uint16_t nPlaces = (orderTopDown) ? nRows * nColumns : nLines;
  for (uint16_t place = 0; place < nPlaces; ++place) {
    // the entry at this place of TLegend's row-by-row filling
    const uint16_t i = (orderTopDown) ? (place % nColumns) * nRows + place / nColumns : place;
    if (i >= nLines) {
      legend->AddEntry(static_cast<TObject*>(nullptr), "", "");  // a free place at the bottom of the last column
      continue;
    }
    const auto& entry = box.GetEntries()[i];
    string label = lines[i];

    // user-defined symbol elements for single entry or all entries
    string symbolElements = entry.GetSymbolElements() ? *entry.GetSymbolElements() : ((box.GetDefaultSymbolElements()) ? *box.GetDefaultSymbolElements() : "");

    TLegendEntry* curEntry = nullptr;
    TAttMarker markerAttr;
    TAttLine lineAttr;
    TAttFill fillAttr;
    // the symbol a drawn data gives the row (elements: those set for the row, else what the data draws) in the look of the data
    struct symbol_part_t {
      uint16_t dataID;
      string elements;
      TAttMarker marker;
      TAttLine line;
      TAttFill fill;
      TObject* data;
      string ends;  // how the error bars end: "caps", ">" or "|>" (arrows), empty for plain bars
    };
    auto symbolPart = [](uint16_t dataID, TObject* data_ptr, const string& drawnWith, const string& elements) {
      const legend_symbol_t drawn = GetLegendSymbol(data_ptr, drawnWith);
      symbol_part_t part{dataID, str_upper((elements.empty()) ? drawn.elements : elements), {}, {}, {}, data_ptr, {}};
      // end caps of 1d histograms with E1 and markers of a size (THistPainter draws them only then), of graphs drawn with bars unless Z;
      // arrows of graphs with > or |> and markers of a size (TGraphPainter sizes the arrow heads by the markers: none for size 0)
      const string option = str_upper(drawnWith);
      const auto* markerOf = dynamic_cast<TAttMarker*>(data_ptr);
      const bool sizedMarkers = markerOf && markerOf->GetMarkerSize() > 0;
      if (auto hist = dynamic_cast<TH1*>(data_ptr); hist && hist->GetDimension() == 1 && str_contains(option, "E1")) {
        if (sizedMarkers) part.ends = "caps";
      } else if (data_ptr->InheritsFrom(TGraph::Class())) {
        // a TGraphMultiErrors ends its y errors as the part of the option for its first set of them says (after ';'; without, as
        // plain bars with end caps: Z, [], || and arrows before ';' are those of its x errors, see TGraphPainter::PaintGraphMultiErrors)
        string ends = option;
        if (data_ptr->InheritsFrom(TGraphMultiErrors::Class())) {
          const size_t first = option.find(';');
          ends = (first == string::npos) ? "" : option.substr(first + 1, option.find(';', first + 1) - first - 1);
        }
        if (str_contains(ends, ">"))
          part.ends = (!sizedMarkers) ? "" : ((str_contains(ends, "|>")) ? "|>" : ">");
        else if (!str_contains(ends, "Z") && !str_contains(ends, "[]") && !str_contains(ends, "||"))
          part.ends = "caps";
      }
      if (auto ptr = dynamic_cast<TAttMarker*>(data_ptr)) ptr->Copy(part.marker);
      if (auto ptr = dynamic_cast<TAttLine*>(data_ptr)) ptr->Copy(part.line);
      if (auto ptr = dynamic_cast<TAttFill*>(data_ptr)) ptr->Copy(part.fill);
      // what is not drawn is not shown (TLegend would draw lines of width 0 as hairlines, hollow fills as outlines)
      auto drop = [&part](char element) { part.elements.erase(std::remove(part.elements.begin(), part.elements.end(), element), part.elements.end()); };
      if (part.line.GetLineWidth() <= 0) {
        drop('L');
        drop('E');
      }
      const bool hollow = part.fill.GetFillStyle() == 0 || part.fill.GetFillColor() == 0;
      // the outline TLegend draws around a fill symbol without line
      if (str_contains(part.elements, "F") && !str_contains(part.elements, "L")) {
        if (drawn.outline == outline_t::thin && part.line.GetLineWidth() > 0) {  // outlined thin and solid in the line colour
          part.line.SetLineWidth(1);
          part.line.SetLineStyle(kSolid);
          if (hollow) part.fill.SetFillColor(part.line.GetLineColor());
        }
        if (drawn.outline == outline_t::none || part.line.GetLineWidth() <= 0) part.line.SetLineColor(TColor::GetColorTransparent(part.line.GetLineColor(), 0.f));
      }
      return part;
    };
    // the parts of the row's data and of the data added with AddSymbolOf, in the order they are drawn
    vector<symbol_part_t> parts;
    const auto [data_ptr, drawnWith] = (entry.GetRefDataID()) ? FindDrawn(pad, *entry.GetRefDataID(), entry.GetRefPadID()) : std::pair<TObject*, string>{nullptr, ""};
    if (data_ptr) parts.push_back(symbolPart(*entry.GetRefDataID(), data_ptr, drawnWith, symbolElements));
    for (uint16_t dataID : entry.GetSymbolOf()) {
      const auto [other_ptr, otherDrawnWith] = FindDrawn(pad, dataID, entry.GetRefPadID());
      if (!other_ptr) {
        logger::warning("Plot {}: legend row '{}': there is no data {} drawn in pad {}.", mPlotLabel, label, dataID, entry.GetRefPadID().value_or(static_cast<uint8_t>(pad->GetNumber())));
        continue;
      }
      parts.push_back(symbolPart(dataID, other_ptr, otherDrawnWith, ""));
    }
    std::stable_sort(parts.begin(), parts.end(), [](const symbol_part_t& a, const symbol_part_t& b) { return a.dataID < b.dataID; });
    const symbol_part_t* errorsFrom = nullptr;
    if (!parts.empty()) {
      // each element in the look of the data giving it, the one drawn later where two give the same (as in the plot); the line of the row
      // is that of the L element, without one the outline of the fill (TLegend draws no error bar with a fill), else that of the error bars
      symbolElements.clear();
      const symbol_part_t* lineFrom = nullptr;
      const symbol_part_t* outlineFrom = nullptr;
      for (const auto& part : parts) {
        for (char element : part.elements) {
          if (!str_contains(symbolElements, string(1, element))) symbolElements += element;
          if (element == 'P') part.marker.Copy(markerAttr);
          if (element == 'F') {
            part.fill.Copy(fillAttr);
            outlineFrom = &part;
          }
          if (element == 'L') lineFrom = &part;
          if (element == 'E') errorsFrom = &part;
        }
      }
      if (const symbol_part_t* from = (lineFrom) ? lineFrom : ((outlineFrom) ? outlineFrom : errorsFrom)) from->line.Copy(lineAttr);
    }
    curEntry = legend->AddEntry(static_cast<TObject*>(nullptr), label.data(), symbolElements.data());

    // the attributes of the data, overridden by the defaults of the box and by those of the entry
    curEntry->SetMarkerColor(markerAttr.GetMarkerColor());
    curEntry->SetMarkerStyle(markerAttr.GetMarkerStyle());
    curEntry->SetMarkerSize(markerAttr.GetMarkerSize());
    curEntry->SetLineColor(lineAttr.GetLineColor());
    curEntry->SetLineStyle(lineAttr.GetLineStyle());
    curEntry->SetLineWidth(lineAttr.GetLineWidth());
    curEntry->SetFillColor(fillAttr.GetFillColor());
    curEntry->SetFillStyle(fillAttr.GetFillStyle());

    auto applyLayout = [curEntry](const layout_t& marker, const layout_t& line, const layout_t& fill) {
      curEntry->SetMarkerColor(ColorWithAlpha(curEntry->GetMarkerColor(), marker.color, marker.alpha));
      if (marker.style) curEntry->SetMarkerStyle(*marker.style);
      if (marker.scale) curEntry->SetMarkerSize(*marker.scale);
      curEntry->SetLineColor(ColorWithAlpha(curEntry->GetLineColor(), line.color, line.alpha));
      if (line.style) curEntry->SetLineStyle(*line.style);
      if (line.scale) curEntry->SetLineWidth(*line.scale);
      curEntry->SetFillColor(ColorWithAlpha(curEntry->GetFillColor(), fill.color, fill.alpha));
      if (fill.style) curEntry->SetFillStyle(*fill.style);
    };
    applyLayout({box.GetDefaultMarkerColor(), box.GetDefaultMarkerAlpha(), box.GetDefaultMarkerStyle(), box.GetDefaultMarkerSize()},
                {box.GetDefaultLineColor(), box.GetDefaultLineAlpha(), box.GetDefaultLineStyle(), box.GetDefaultLineWidth()},
                {box.GetDefaultFillColor(), box.GetDefaultFillAlpha(), box.GetDefaultFillStyle(), {}});
    applyLayout({entry.GetMarkerColor(), entry.GetMarkerAlpha(), entry.GetMarkerStyle(), entry.GetMarkerSize()},
                {entry.GetLineColor(), entry.GetLineAlpha(), entry.GetLineStyle(), entry.GetLineWidth()},
                {entry.GetFillColor(), entry.GetFillAlpha(), entry.GetFillStyle(), {}});
    // text colour 0 of an entry means the legend's: an alpha alone applies to that one
    const Color_t entryTextColor = (curEntry->GetTextColor() == 0 && !entry.GetTextColor() && entry.GetTextAlpha()) ? legend->GetTextColor() : curEntry->GetTextColor();
    curEntry->SetTextColor(ColorWithAlpha(entryTextColor, entry.GetTextColor(), entry.GetTextAlpha()));
    if (entry.GetTextFont() || entry.GetTextSize()) {
      const auto [font, size] = EntryText(entry, textFont, textSize, pad);
      curEntry->SetTextFont(font);
      curEntry->SetTextSize(size);
    }
    // TLegend draws end caps and arrows on the error bar only for a row with a graph as object (and '>'/'|>' in its option), and takes
    // the line, marker and fill of that object: a graph with the look of the row, kept with the data, a single point far outside any frame
    TList* functions = nullptr;  // the ends are set only for 1d histograms and graphs
    if (errorsFrom && !errorsFrom->ends.empty() && str_contains(symbolElements, "E")) {
      auto hist = dynamic_cast<TH1*>(errorsFrom->data);
      functions = (hist) ? hist->GetListOfFunctions() : static_cast<TGraph*>(errorsFrom->data)->GetListOfFunctions();
    }
    if (functions) {
      auto* symbol = new TGraph(1);
      symbol->SetPoint(0, 1e30, 1e30);
      symbol->SetName("legend_symbol");
      curEntry->TAttLine::Copy(*symbol);
      curEntry->TAttMarker::Copy(*symbol);
      curEntry->TAttFill::Copy(*symbol);
      if (errorsFrom->ends == "|>" && !str_contains(symbolElements, "F")) {  // ROOT fills the arrow heads with the fill colour of the data
        symbol->SetFillColor(errorsFrom->fill.GetFillColor());
        symbol->SetFillStyle(kFSolid);
      }
      functions->Add(symbol, "");
      curEntry->SetObject(symbol);
      if (errorsFrom->ends != "caps") curEntry->SetOption((symbolElements + errorsFrom->ends).data());
    }
  }
}

//**************************************************************************************************
/**
 * The legend or text box with its rows or lines, styled and at its place in the pad (in the given coordinates).
 */
//**************************************************************************************************
TPave* PlotPainter::GenerateBox(variant<shared_ptr<Plot::Pad::LegendBox>, shared_ptr<Plot::Pad::TextBox>> boxVariant, coordinates_t coordinates, const box_text_t& text, TPad* pad,
                                const string& name)
{
  TPave* returnBox{nullptr};

  auto processBox = [&](auto&& box) {
    using BoxType = std::decay_t<decltype(*box)>;
    constexpr bool isLegend = std::is_same_v<BoxType, Plot::Pad::LegendBox>;

    const float_t textSize = text.size.value_or(24.f);
    const int16_t textFont = text.font.value_or(43);
    // the title of a legend without the empty groups ROOT's TMathText crashes on
    optional<string> title;
    if constexpr (isLegend) {
      title = box->GetTitle();
    }

    // the data the placeholders of a legend row or a text refer to (a histogram drawn as graph: the histogram)
    auto findPlaceholderData = [&](uint16_t dataID, const optional<uint8_t>& padID) -> TNamed* {
      TObject* data_ptr = FindDrawn(pad, dataID, padID).first;
      if (auto source = mSourceHists.find(data_ptr); data_ptr && source != mSourceHists.end()) {
        data_ptr = source->second.get();
      }
      return dynamic_cast<TNamed*>(data_ptr);
    };
    // a legend title and rows without data (AddEntry) name their data as texts do
    if constexpr (isLegend) {
      if (title && title->find('<') != string::npos) ReplacePlaceholders(*title, nullptr, findPlaceholderData);
      if (title) DropEmptyGroups(*title);
    }

    vector<string> lines;
    if constexpr (isLegend) {
      for (const auto& entry : box->GetEntries()) {
        lines.push_back(entry.GetLabel().value_or(""));
      }
    } else {
      lines = box->GetLines();
      if (lines.size() == 1 && lines[0].empty()) lines.clear();  // an empty text: no box
    }

    uint8_t nColumns{1u};
    bool orderTopDown{false};
    if constexpr (isLegend) {
      if (box->GetNumColumns()) nColumns = *box->GetNumColumns();
      orderTopDown = box->GetOrderTopDown().value_or(false);
    }
    uint16_t nLines = lines.size();
    if (nLines < 1) return;
    // TLegend fills its columns row by row: for the order top down the entries are rearranged when they are added; columns that
    // would stay empty are dropped (top down: 5 entries in 4 columns are 2 rows, so 3 columns; row by row: fewer entries than columns)
    const uint16_t nRows = (nLines + nColumns - 1) / nColumns;
    if (orderTopDown || nLines < nColumns) nColumns = (nLines + nRows - 1) / nRows;
    auto columnOf = [&](uint16_t lineID) { return (orderTopDown) ? lineID / nRows : lineID % nColumns; };

    const auto [padWidthPixel, padHeightPixel] = TextPadSizePixel(pad);

    // determine max width and height of legend entries
    double_t contentWidthPixel{};
    double_t titleWidthPixel{};
    vector<uint32_t> contentWidthPixelPerColumn(nColumns, 1);
    vector<double_t> layoutWidthPerColumn(nColumns, 0.);  // the widths TLegend shares its columns out by (TLatex::GetXsize)

    const double_t textHeightPixel = TextHeightPixel(textFont, textSize, pad);  // lines with sub- or superscripts are higher
    double_t lineHeightPixel = textHeightPixel;

    struct line_extent_t {
      double_t over;
      double_t under;
    };
    vector<line_extent_t> lineExtents;  // legend rows: how far they reach above and below their baseline
    uint16_t lineID{};
    for (auto& line : lines) {
      auto lineTextFont = textFont;
      auto lineTextSize = textSize;
      if constexpr (isLegend) {
        const auto& entry = box->GetEntries()[lineID];
        if (entry.GetTextFont() || entry.GetTextSize()) std::tie(lineTextFont, lineTextSize) = EntryText(entry, textFont, textSize, pad);
        if (entry.GetRefDataID()) {
          if (TNamed* data_ptr = findPlaceholderData(*entry.GetRefDataID(), entry.GetRefPadID())) {
            ReplacePlaceholders(line, data_ptr);
          } else {
            logger::warning("Plot {}: legend row '{}': there is no data {} drawn in pad {}.", mPlotLabel, line, *entry.GetRefDataID(), entry.GetRefPadID().value_or(static_cast<uint8_t>(pad->GetNumber())));
          }
        } else if (line.find('<') != string::npos) {
          ReplacePlaceholders(line, nullptr, findPlaceholderData);
        }
      } else if (line.find('<') != string::npos) {
        ReplacePlaceholders(line, nullptr, findPlaceholderData);
      }
      DropEmptyGroups(line);

      // determine width and height of line to find max width and height (per column)
      TLatex textLine(0, 0, line.data());
      textLine.SetTextFont(lineTextFont);
      textLine.SetTextSize(lineTextSize);
      auto [width, height] = GetTextDimensions(textLine, pad);
      if (height > lineHeightPixel) lineHeightPixel = height;
      if constexpr (isLegend) {
        const auto [over, under] = GetTextExtentPixel(textLine, pad);
        lineExtents.push_back({over, under});
      }
      if (auto& columnWidth = contentWidthPixelPerColumn[columnOf(lineID)]; width > columnWidth) {
        columnWidth = width;
      }
      if (nColumns > 1) {
        // with the size the legend is painted with (ApplyScale): a text in TMathText syntax does not keep its proportion to others across sizes
        auto& layoutWidth = layoutWidthPerColumn[columnOf(lineID)];
        TLatex painted{textLine};
        if (lineTextFont % 10 == 3) painted.SetTextSize(lineTextSize * mScale);
        layoutWidth = std::max(layoutWidth, painted.GetXsize());
      }
      ++lineID;
    }
    for (const auto& length : contentWidthPixelPerColumn) {
      contentWidthPixel += length;
    }
    if (nColumns > 1) {
      // TLegend gives each column a share of the width for the labels in proportion to their widths as TLatex lays them out, which
      // differ from the painted ones for drawn parts (#frac, #sqrt): the labels get the width that gives every column its painted width
      double_t layoutTotal{};
      for (const auto& length : layoutWidthPerColumn) {
        layoutTotal += length;
      }
      for (uint8_t column = 0; column < nColumns; ++column) {
        if (layoutWidthPerColumn[column] > 0.) contentWidthPixel = std::max(contentWidthPixel, contentWidthPixelPerColumn[column] * layoutTotal / layoutWidthPerColumn[column]);
      }
    }
    uint32_t symbolColWidthPixel{0};
    if constexpr (isLegend) {
      TLatex markerDummy(0, 0, "-+-");  // defines width of marker
      markerDummy.SetTextFont(textFont);
      markerDummy.SetTextSize(textSize);
      auto [w, h] = GetTextDimensions(markerDummy, pad);
      symbolColWidthPixel = box->GetSymbolColScale().value_or(1.) * w;

      if (title) {
        TLatex textLine(0, 0, (*title).data());
        textLine.SetTextFont(textFont);
        textLine.SetTextSize(textSize);
        auto [width, height] = GetTextDimensions(textLine, pad);
        titleWidthPixel = width;
        if (height > lineHeightPixel) lineHeightPixel = height;
      }
    }

    float_t marginNDC = box->GetMargin().value_or(0.01);
    double_t lineSpacing = box->GetLineSpacing().value_or(0.3);
    if constexpr (isLegend) {
      // TLegend centres a row in its place (by its drawn extent) only if half a place is at least the text size of the legend, read
      // as a fraction of the pad height also when it is relative to the smaller pad side (so not in pads taller than wide); otherwise
      // it puts the baseline 0.45 of half a place below the centre (TLegend::PaintPrimitives). Rows reaching further below (#frac) or
      // above get higher places, whichever way TLegend places them, so that the box does not depend on the shape of the pad.
      const double_t gap = mScale;
      for (const auto& extent : lineExtents) {
        const double_t needed = std::max((extent.under + gap) / 0.55, (extent.over + gap) / 1.45);
        lineHeightPixel = std::max(lineHeightPixel, needed / (0.5 * (1 + lineSpacing)));
      }
    }

    double_t contentWidthNDC = contentWidthPixel / padWidthPixel;
    double_t lineHeightNDC = lineHeightPixel / padHeightPixel;
    double_t symbolColWidthNDC = symbolColWidthPixel / padWidthPixel;
    double_t titleWidthNDC = titleWidthPixel / padWidthPixel;
    double_t borderWidthNDC = mScale * box->GetBorderWidth().value_or(0.) / padWidthPixel;

    double_t totalWidthNDC{};
    double_t totalHeightNDC{};

    double_t totalMarginWidthNDC = (0.5 * borderWidthNDC + marginNDC + symbolColWidthNDC);

    if constexpr (isLegend) {
      totalWidthNDC = borderWidthNDC + 2 * marginNDC + symbolColWidthNDC + contentWidthNDC;
      totalHeightNDC = (1 + lineSpacing) * lineHeightNDC * std::ceil(static_cast<double_t>(nLines) / nColumns);
      if (box->GetTitle()) {
        // TLegend places the header at a tenth of the margin; on its right the margin of a text box
        totalWidthNDC = std::max(totalWidthNDC, borderWidthNDC + 0.1 * totalMarginWidthNDC + titleWidthNDC + marginNDC);
        totalHeightNDC += (1 + lineSpacing) * lineHeightNDC;
      }
    } else {
      totalWidthNDC = borderWidthNDC + 2 * marginNDC + contentWidthNDC;
      totalHeightNDC = (1 + lineSpacing) * nLines * lineHeightNDC;
    }
    const auto [unitX, unitY] = SizeUnit(coordinates, pad);
    if (box->GetWidth()) {
      totalWidthNDC = *box->GetWidth() * unitX;
    }
    if (box->GetHeight()) {
      totalHeightNDC = *box->GetHeight() * unitY;
    }

    double_t relMarginWidth = totalMarginWidthNDC / totalWidthNDC;
    double_t relColumnSeparation{};
    if constexpr (isLegend) {
      if (nColumns > 1) {
        // TLegend gives every column the symbol space (its margin) and a share of the remaining width in proportion to the widest label
        // of the column, and puts the column separation between the columns (TLegend::PaintPrimitives): with the width they need,
        // the columns are as wide as their labels and the spacing is the same between all of them
        const double_t columnSpacingNDC = box->GetColumnSpacing().value_or(1.f) * textHeightPixel / padWidthPixel;
        const double_t neededWidthNDC = 0.5 * borderWidthNDC + nColumns * totalMarginWidthNDC + contentWidthNDC + (nColumns - 1) * columnSpacingNDC + marginNDC;
        if (!box->GetWidth()) totalWidthNDC = std::max(neededWidthNDC, totalWidthNDC);
        relMarginWidth = nColumns * totalMarginWidthNDC / totalWidthNDC;
        relColumnSeparation = (nColumns - 1) * columnSpacingNDC / totalWidthNDC;
      }
    }

    const double_t borderX = mScale * box->GetBorderWidth().value_or(0.) / padWidthPixel;
    const double_t borderY = mScale * box->GetBorderWidth().value_or(0.) / padHeightPixel;
    // named in messages as in show mode, with its pad
    const string boxName = fmt::format("{} {} of pad {}", (isLegend) ? "legend" : "text", name.substr(name.find('_') + 1), pad->GetNumber());
    auto [upperLeftX, upperLeftY] = PlaceBox(*box, coordinates, pad, totalWidthNDC, totalHeightNDC, borderX, borderY, boxName);
    bool alignedAtPosition{};
    if constexpr (!isLegend) {
      // a single line placed at a position is aligned at it as ROOT aligns a TLatex at its point (the tens 1, 2, 3: left, centre, right;
      // the units 1, 2, 3: bottom, centre, top), otherwise the position is the upper left corner of the box
      if (const auto& align = box->GetTextAlign(); align && nLines == 1 && !box->IsAutoPlacement()) {
        alignedAtPosition = true;
        upperLeftX -= 0.5 * (std::clamp(*align / 10, 1, 3) - 1) * totalWidthNDC;
        upperLeftY += 0.5 * (3 - std::clamp(*align % 10, 1, 3)) * totalHeightNDC;
      }
    }
    if (!box->IsAutoPlacement()) {
      mBoxesAtSetPosition.emplace_back(pad, upperLeftX, upperLeftY);
      const bool hasBorder = box->GetBorderWidth().value_or(0.) > 0.;
      HintAtPlacedBox(pad, boxName, coordinates, upperLeftX, upperLeftY, totalWidthNDC, totalHeightNDC, (hasBorder) ? 0. : marginNDC, (hasBorder) ? 0. : 0.5 * lineSpacing * lineHeightNDC);
    }

    if constexpr (isLegend) {
      TLegend* legend = new TLegend(upperLeftX, upperLeftY - totalHeightNDC, upperLeftX + totalWidthNDC, upperLeftY, "", "NDC NB");
      legend->SetMargin(relMarginWidth);
      legend->SetTextAlign(kHAlignLeft + kVAlignCenter);
      legend->SetNColumns(nColumns);
      legend->SetColumnSeparation(static_cast<float_t>(relColumnSeparation));
      legend->SetTextFont(textFont);
      legend->SetTextSize(textSize);
      legend->SetTextColor(ColorWithAlpha(legend->GetTextColor(), text.color, text.alpha));

      if (title) {
        string center = (nColumns > 1) ? "c" : "";
        legend->SetHeader((*title).data(), center.data());
      }

      AddLegendRows(legend, *box, lines, nColumns, nRows, orderTopDown, textFont, textSize, pad);
      returnBox = legend;
    } else {
      TPaveText* paveText = new TPaveText(upperLeftX, upperLeftY - totalHeightNDC, upperLeftX + totalWidthNDC, upperLeftY, "NDC NB");
      paveText->SetMargin(relMarginWidth);
      paveText->SetTextAlign(box->GetTextAlign().value_or(kHAlignLeft + kVAlignCenter));
      if (alignedAtPosition) paveText->SetUniqueID(kAlignedAtPosition);  // a double-click in show mode reports the alignment point
      paveText->SetBorderSize(1);
      paveText->SetTextFont(textFont);
      paveText->SetTextSize(textSize);
      paveText->SetTextColor(ColorWithAlpha(paveText->GetTextColor(), text.color, text.alpha));

      for (const auto& line : lines) {
        TText* added = paveText->AddText(line.data());
        added->SetTextFont(textFont);
        added->SetTextSize(textSize);
      }
      returnBox = paveText;
    }

    if (returnBox) {
      returnBox->SetLineWidth(0);
      returnBox->SetFillStyle(0);
      ApplyBoxStyle(*box, returnBox);
      // without a border also no border size: TLegend draws the outline of the first hollow fill symbol with the line width of the box
      // (0, invisible), so the row of a band with a transparent line had no symbol
      if (returnBox->GetLineWidth() == 0) returnBox->SetBorderSize(0);
    }
  };
  std::visit(processBox, boxVariant);
  return returnBox;
}

//**************************************************************************************************
/**
 * Draws an image in a transparent sub-pad of the pad, at its position or placed automatically like the other boxes.
 * The image itself is stored with the canvas (the file of mode root+ then opens without the file); a size not given keeps its aspect ratio.
 */
//**************************************************************************************************
void PlotPainter::DrawImage(const Plot::Pad::ImageBox& box, const Plot::Pad& pad, const Plot::Pad& padDefaults, TPad* pad_ptr, const string& name)
{
  const coordinates_t coordinates = get_first_or(frame_coordinates, box.GetCoordinateSystem(), pad.GetDefaultBoxCoordinates(), padDefaults.GetDefaultBoxCoordinates());
  const auto path = expand_path(box.GetPath());
  if (!path) return;
  std::error_code existsError;
  if (!std::filesystem::exists(*path, existsError)) {
    logger::warning("Plot {}: image {} does not exist.", mPlotLabel, *path);
    return;
  }
  TImage* image = TImage::Open(path->data());
  if (!image || !image->IsValid()) {
    delete image;
    // without asimage ROOT has no image class at all
    std::unique_ptr<TImage> any(TImage::Create());
    if (any) {
      logger::warning("Plot {}: image {} could not be read: it is not an image ROOT can read (png, jpg, gif, bmp, xpm, tiff, …).", mPlotLabel, *path);
    } else {
      logger::warning("Plot {}: image {} could not be read (ROOT needs to be built with asimage for images).", mPlotLabel, *path);
    }
    return;
  }
  const auto [padWidthPixel, padHeightPixel] = PadSizePixel(pad_ptr);
  const double_t aspect = static_cast<double_t>(image->GetHeight()) / image->GetWidth() * padWidthPixel / padHeightPixel;  // height / width in NDC
  const auto [unitX, unitY] = SizeUnit(coordinates, pad_ptr);
  double_t widthNDC = box.GetWidth().value_or(0.2) * unitX;
  double_t heightNDC = (box.GetHeight()) ? *box.GetHeight() * unitY : widthNDC * aspect;
  if (box.GetHeight() && !box.GetWidth()) widthNDC = heightNDC / aspect;

  // named in messages as in show mode, with its pad
  const string boxName = fmt::format("image {} of pad {}", name.substr(name.find('_') + 1), pad_ptr->GetNumber());
  const auto [upperLeftX, upperLeftY] = PlaceBox(box, coordinates, pad_ptr, widthNDC, heightNDC, 0., 0., boxName);
  if (widthNDC <= 0. || heightNDC <= 0. || BeyondPad(upperLeftX, upperLeftY, widthNDC, heightNDC)) {
    logger::warning("Plot {}: image {} of pad {} is not drawn: it does not fit into its pad (upper left corner ({:.3g}, {:.3g}), size {:.3g} x {:.3g}).", mPlotLabel, name.substr(name.find('_') + 1), pad_ptr->GetNumber(), upperLeftX, upperLeftY, widthNDC, heightNDC);
    delete image;
    return;
  }
  if (!box.IsAutoPlacement()) HintAtPlacedBox(pad_ptr, boxName, coordinates, upperLeftX, upperLeftY, widthNDC, heightNDC);
  pad_ptr->cd();
  auto* imagePad = new TPad(name.data(), path->data(), std::max(upperLeftX, 0.), std::max(upperLeftY - heightNDC, 0.), std::min(upperLeftX + widthNDC, 1.), std::min(upperLeftY, 1.));
  imagePad->SetFillStyle(0);
  imagePad->SetBorderMode(0);
  imagePad->SetBorderSize(0);
  imagePad->SetMargin(0., 0., 0., 0.);
  imagePad->SetBit(kCanDelete);  // owned by the pad
  // a double-click in show mode reports the position as given
  imagePad->SetUniqueID(coordinates);
  imagePad->Draw();
  imagePad->cd();
  image->SetEditable(true);  // events go to the pad (otherwise ROOT zooms into the image on a click)
  image->SetBit(kCanDelete);
  image->Draw("X");  // fills the sub-pad, whose aspect ratio is set above
  // ROOT's bitmap output (TImageDump) draws all texts of the canvas wrongly (no minus signs, shifted indices) when an image is the last
  // thing painted before a text: an empty text after it avoids that
  auto* textAfterImage = new TText(0., 0., "");
  textAfterImage->SetBit(kCanDelete);
  textAfterImage->Draw();
  pad_ptr->cd();
}

//**************************************************************************************************
/**
 * The frame of a pad as fractions of the pad (x1, y1, x2, y2); a 3d view has none: the pad within its margins; a pad without data (an
 * empty layout cell) keeps ROOT's range 0 to 1 for the pad and the frame: the whole pad.
 */
//**************************************************************************************************
std::array<double_t, 4> PlotPainter::FrameInPad(const TVirtualPad* pad)
{
  if (pad->GetView()) return {pad->GetLeftMargin(), pad->GetBottomMargin(), 1. - pad->GetRightMargin(), 1. - pad->GetTopMargin()};
  const double_t width = pad->GetX2() - pad->GetX1();
  const double_t height = pad->GetY2() - pad->GetY1();
  return {(pad->GetUxmin() - pad->GetX1()) / width, (pad->GetUymin() - pad->GetY1()) / height, (pad->GetUxmax() - pad->GetX1()) / width, (pad->GetUymax() - pad->GetY1()) / height};
}

//**************************************************************************************************
/**
 * The NDC of a width and a height of 1 set for a box (SetSize, SetWidth, SetHeight): the frame in frame coordinates, the pad otherwise.
 */
//**************************************************************************************************
std::pair<double_t, double_t> PlotPainter::SizeUnit(coordinates_t coordinates, const TVirtualPad* pad)
{
  if (coordinates != frame_coordinates) return {1., 1.};
  const auto [x1, y1, x2, y2] = FrameInPad(pad);
  return {x2 - x1, y2 - y1};
}

//**************************************************************************************************
/**
 * Upper left corner (in NDC) of a box of the given size: at the position set for it (converted from frame or user coordinates)
 * or placed automatically within the frame of the pad (borderX, borderY: width of its border, half of which sticks out on each side).
 */
//**************************************************************************************************
template <typename BoxType>
std::pair<double_t, double_t> PlotPainter::PlaceBox(const BoxType& box, coordinates_t coordinates, TPad* pad, double_t widthNDC, double_t heightNDC, double_t borderX, double_t borderY, const string& boxType)
{
  if (box.IsAutoPlacement()) {
    double_t lowerLeftX{};
    double_t lowerLeftY{};
    FindBoxPosition(pad, widthNDC + borderX, heightNDC + borderY, *box.GetPlacement(), boxType, lowerLeftX, lowerLeftY);
    return {lowerLeftX + 0.5 * borderX, lowerLeftY + 0.5 * borderY + heightNDC};
  }
  // a 3d view has no user coordinates in the pad (ROOT's would be those of its internal view)
  if (coordinates == user_coordinates && pad->GetView()) {
    logger::warning("The {} at ({}, {}) in user coordinates is placed in frame coordinates: a 3d view has no user coordinates in its pad.", boxType, box.GetXPosition(), box.GetYPosition());
  }
  if (coordinates == frame_coordinates || (coordinates == user_coordinates && pad->GetView())) {
    const auto [x1, y1, x2, y2] = FrameInPad(pad);
    return {x1 + box.GetXPosition() * (x2 - x1), y1 + box.GetYPosition() * (y2 - y1)};
  }
  if (coordinates == user_coordinates) {
    if (mPolarMaps.count(pad)) {
      logger::warning("Plot {}: the {} at ({}, {}) in user coordinates is placed in the square frame around the polar map of its pad, whose x and y run over the ranges of angle and radius: not at that angle and radius of the map.", mPlotLabel, boxType,
                      box.GetXPosition(), box.GetYPosition());
    }
    // pad coordinates are log10 of the axis values on a log axis (XtoPad/YtoPad, as ROOT places objects in user coordinates);
    // a value at or below zero has none: ROOT puts it at the frame edge
    if ((pad->GetLogx() && box.GetXPosition() <= 0.) || (pad->GetLogy() && box.GetYPosition() <= 0.)) {
      logger::warning("Plot {}: the {} at ({}, {}) in user coordinates is put at the edge of the frame: a log axis has no position for values at or below zero.", mPlotLabel, boxType, box.GetXPosition(), box.GetYPosition());
    }
    return {(pad->XtoPad(box.GetXPosition()) - pad->GetX1()) / (pad->GetX2() - pad->GetX1()), (pad->YtoPad(box.GetYPosition()) - pad->GetY1()) / (pad->GetY2() - pad->GetY1())};
  }
  return {box.GetXPosition(), box.GetYPosition()};
}

//**************************************************************************************************
/**
 * The area of a pad (x1, y1, x2, y2 in NDC) the automatic placement puts boxes into: the frame without the ticks of the axes and a small
 * gap (distanceToFrame in units of the tick length; 1: the frame without its ticks); the polar grid of polar graphs fills the pad, which has no frame and no ticks at its edges: the pad without a small gap.
 */
//**************************************************************************************************
std::array<double_t, 4> PlotPainter::FreeAreaInFrame(TPad* pad, double_t distanceToFrame) const
{
  TH1* axisHist{};
  bool polarGrid{};
  for (auto* obj : *pad->GetListOfPrimitives()) {
    if (obj->InheritsFrom(TH1::Class()) && TString(obj->GetName()).BeginsWith("axis_hist")) {
      axisHist = static_cast<TH1*>(obj);
    } else if (obj->InheritsFrom(TGraphPolargram::Class())) {
      polarGrid = true;
    }
  }
  // the ticks of an axis labelled with SetLabels are those of its pieces
  auto tickLength = [&](char axisLabel, const TAxis* axis) -> double_t {
    if (auto chosen = mLabelTickLengths.find({pad, axisLabel}); chosen != mLabelTickLengths.end()) {
      return chosen->second;
    }
    return (axis) ? axis->GetTickLength() : gStyle->GetTickLength(std::string(1, axisLabel).data());
  };
  // the axes as the pad shows them: a frame of horizontal bars has the x axis of its histogram at the left
  const bool hbar = axisHist && IsHBarFrame(pad, axisHist);
  const TAxis* histX = (axisHist) ? axisHist->GetXaxis() : nullptr;
  const TAxis* histY = (axisHist) ? axisHist->GetYaxis() : nullptr;
  const double_t tickLengthX = tickLength('X', (hbar) ? histY : histX);  // ticks on the x axis (vertical)
  const double_t tickLengthY = tickLength('Y', (hbar) ? histX : histY);  // ticks on the y axis (horizontal)
  const auto [frameX1, frameY1, frameX2, frameY2] = FrameInPad(pad);
  constexpr double_t kDistanceToPadEdge{0.015};  // without ticks: a small gap to the edge of the pad
  const double_t distanceX = (polarGrid) ? kDistanceToPadEdge : distanceToFrame * tickLengthY * (frameX2 - frameX1);
  const double_t distanceY = (polarGrid) ? kDistanceToPadEdge : distanceToFrame * tickLengthX * (frameY2 - frameY1);
  return {frameX1 + distanceX, frameY1 + distanceY, frameX2 - distanceX, frameY2 - distanceY};
}

//**************************************************************************************************
/**
 * Warns about a box at a position set for it that lies wholly outside of its pad; hints at one that reaches beyond its pad (it is drawn: the part
 * outside is cut off) or lies on drawn data. The hints only when they are printed: the look at the data costs the occupancy grid of the pad.
 */
//**************************************************************************************************
void PlotPainter::HintAtPlacedBox(TPad* pad, const string& boxType, coordinates_t coordinates, double_t upperLeftX, double_t upperLeftY, double_t widthNDC, double_t heightNDC, double_t insetX, double_t insetY)
{
  // a box wholly outside of its pad is not visible at all (e.g. a position given in pixels)
  if (upperLeftX >= 1. || upperLeftY <= 0. || upperLeftX + widthNDC <= 0. || upperLeftY - heightNDC >= 1.) {
    logger::warning("Plot {}: the {} lies wholly outside of its pad (upper left corner ({:.3g}, {:.3g}), size {:.3g} x {:.3g}, in units of the pad) and is not visible. {}", mPlotLabel, boxType, upperLeftX, upperLeftY, widthNDC, heightNDC,
                    (coordinates == user_coordinates) ? "Its position in user coordinates is beyond the ranges of the axes." : "Positions in pad or frame coordinates are fractions from 0 to 1.");
    return;
  }
  if (logger::muted() || logger::detail::verbosity() < logger::detail::level::hint) return;
  if (BeyondPad(upperLeftX, upperLeftY, widthNDC, heightNDC)) {
    const auto frame = FrameInPad(pad);
    logger::hint("Plot {}: the {} reaches beyond its pad (upper left corner ({:.3g}, {:.3g}), size {:.3g} x {:.3g}, in units of the pad): the part outside of it is cut off.{}", mPlotLabel, boxType, upperLeftX, upperLeftY, widthNDC, heightNDC,
                 (widthNDC > frame[2] - frame[0]) ? " It is wider than the frame at any position: shorter rows, or a text split into more lines, make it fit." : "");
  }
  // where the automatic placement would put it, when there is room beside the data and the other boxes (the remedy named in the hints)
  auto remedy = [&]() -> string {
    const auto freeArea = FreeAreaInFrame(pad);
    double_t freeX{}, freeY{};
    bool onData{};
    if (pad->GetView() || !FindFreeSpace(pad, freeArea, widthNDC, heightNDC, best_corner, freeX, freeY, onData) || onData) return "";
    return fmt::format(" There is free room for it with its upper left corner at ({:.3g}, {:.3g}), where SetAutoPlacement() puts it.", freeX, freeY + heightNDC);
  };
  if (CoversData(pad, upperLeftX, upperLeftY - heightNDC, widthNDC, heightNDC)) {
    logger::hint("Plot {}: the {} at the position set for it lies on drawn data (upper left corner ({:.3g}, {:.3g}), size {:.3g} x {:.3g}, in units of the pad).{}", mPlotLabel, boxType, upperLeftX, upperLeftY, widthNDC, heightNDC, remedy());
  } else if (CoversData(pad, upperLeftX + insetX, upperLeftY - heightNDC + insetY, widthNDC - 2. * insetX, heightNDC - 2. * insetY, true)) {
    logger::hint("Plot {}: the {} at the position set for it touches drawn data, less than 10 pixels away from it (upper left corner ({:.3g}, {:.3g}), size {:.3g} x {:.3g}, in units of the pad).{}", mPlotLabel, boxType, upperLeftX, upperLeftY, widthNDC, heightNDC, remedy());
  }
  // a box inside the frame whose content (insetX, insetY: the margin around it, none for a box with a border) reaches into the ticks of
  // the frame, or across the axis and its labels; or keeps less room to the ticks than the automatic placement although a small shift
  // away from them is free: squeezed where it need not be. A pad without axes has no ticks to keep away from: one without data (boxes
  // only), and the square around the disc of a polar map, where a text sits in a corner or across the edge of that square
  bool hasTicks{};
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    auto* hist = dynamic_cast<TH1*>(obj);
    if (!hist) continue;
    if (TString(hist->GetName()).BeginsWith("axis_hist")) hasTicks = true;
    if (hist->GetDimension() == 2 && str_upper(DrawOption(pad, hist)).find("POL") != string::npos) {
      hasTicks = false;
      break;
    }
  }
  if (!pad->GetView() && hasTicks) {
    constexpr double_t kOnTicks{0.5};       // in tick lengths: texts beside the tips of the ticks are common and look fine
    constexpr double_t kCloseToTicks{1.2};  // in tick lengths: less than a fifth of a tick beyond their tips
    constexpr double_t kVisibleShift{5.};   // pixels of the plot at scale 1: a smaller shift is not worth a hint
    constexpr double_t tolerance = 1e-6;
    const auto frame = FrameInPad(pad);
    const auto ticks = FreeAreaInFrame(pad, kOnTicks);
    const auto close = FreeAreaInFrame(pad, kCloseToTicks);
    const auto airy = FreeAreaInFrame(pad);  // where it is moved to
    const std::array<double_t, 4> content{upperLeftX + insetX, upperLeftY - heightNDC + insetY, upperLeftX + widthNDC - insetX, upperLeftY - insetY};
    if (content[2] > frame[0] && content[0] < frame[2] && content[3] > frame[1] && content[1] < frame[3]) {
      constexpr std::array<const char*, 4> kEdgeNames{"left", "lower", "right", "upper"};
      string onTicks, closeToTicks;
      std::array<double_t, 2> shift{};  // along x and y, to the room the automatic placement leaves
      auto add = [](string& edges, const char* edge) { edges += ((edges.empty()) ? "" : " and ") + string(edge); };
      for (const size_t edge : {0, 2, 1, 3}) {
        const double_t inwards = (edge < 2) ? 1. : -1.;
        if (inwards * (content[edge] - ticks[edge]) < -tolerance) {
          add(onTicks, kEdgeNames[edge]);
        } else if (inwards * (content[edge] - close[edge]) < -tolerance && shift[edge % 2] == 0.) {
          add(closeToTicks, kEdgeNames[edge]);
          shift[edge % 2] = airy[edge] - content[edge];
        }
      }
      if (!onTicks.empty()) {
        logger::hint("Plot {}: the {} at the position set for it lies on the ticks at the {} edge of the frame, or beyond it (upper left corner ({:.3g}, {:.3g}), size {:.3g} x {:.3g}, in units of the pad; half a tick length inside the frame is ({:.3g}, {:.3g}) to ({:.3g}, {:.3g})).{}",
                     mPlotLabel, boxType, onTicks, upperLeftX, upperLeftY, widthNDC, heightNDC, ticks[0], ticks[1], ticks[2], ticks[3], remedy());
      }
      const bool fits = content[0] + shift[0] >= airy[0] - tolerance && content[2] + shift[0] <= airy[2] + tolerance && content[1] + shift[1] >= airy[1] - tolerance && content[3] + shift[1] <= airy[3] + tolerance;
      const auto [padWidthPixel, padHeightPixel] = PadSizePixel(pad);
      const double_t pixelX = shift[0] * padWidthPixel / mScale, pixelY = shift[1] * padHeightPixel / mScale;
      if (std::max(std::abs(pixelX), std::abs(pixelY)) >= kVisibleShift && fits && !CoversData(pad, content[0] + shift[0], content[1] + shift[1], content[2] - content[0], content[3] - content[1], true)) {
        string moved;
        if (std::abs(pixelX) >= 1.) moved += fmt::format("{:.0f} pixels to the {}", std::abs(pixelX), (pixelX > 0.) ? "right" : "left");
        if (std::abs(pixelY) >= 1.) moved += fmt::format("{}{:.0f} pixels {}", (moved.empty()) ? "" : " and ", std::abs(pixelY), (pixelY > 0.) ? "up" : "down");
        logger::hint("Plot {}: the {} at the position set for it is close to the ticks at the {} edge of the frame while there is room: moved {} (by ({:.3g}, {:.3g}) in units of the pad) it gets the air the automatic placement leaves.", mPlotLabel, boxType, closeToTicks, moved, shift[0],
                     shift[1]);
      }
    }
  }
  // the legends, texts and statistics boxes drawn in the pad before it (in NDC: those not painted yet still hold them as given)
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    auto* other = dynamic_cast<TPave*>(obj);
    if (!other || other->InheritsFrom("TPaletteAxis") || string(other->GetName()) == "title") continue;
    double_t x1 = other->GetX1NDC(), x2 = other->GetX2NDC(), y1 = other->GetY1NDC(), y2 = other->GetY2NDC();
    if (x1 == 0. && x2 == 0. && y1 == 0. && y2 == 0.) {
      if (!TString(other->GetOption()).Contains("NDC")) continue;
      x1 = other->GetX1(), x2 = other->GetX2(), y1 = other->GetY1(), y2 = other->GetY2();
    }
    // their contents overlapping: both boxes without the margin around their text (neighbours whose margins touch are fine; the other
    // box is taken to have the margin of this one, none with a border), by more than a few pixels in both directions
    constexpr double_t kOverlap{0.004};  // in units of the pad
    const double_t otherInsetX = (other->GetBorderSize() > 0) ? 0. : insetX, otherInsetY = (other->GetBorderSize() > 0) ? 0. : insetY;
    const double_t overlapX = std::min(upperLeftX + widthNDC - insetX, x2 - otherInsetX) - std::max(upperLeftX + insetX, x1 + otherInsetX);
    const double_t overlapY = std::min(upperLeftY - insetY, y2 - otherInsetY) - std::max(upperLeftY - heightNDC + insetY, y1 + otherInsetY);
    if (overlapX > kOverlap && overlapY > kOverlap) {
      logger::hint("Plot {}: the {} at the position set for it lies on another box of the pad (upper left corner ({:.3g}, {:.3g}), size {:.3g} x {:.3g}, in units of the pad).", mPlotLabel, boxType, upperLeftX, upperLeftY, widthNDC, heightNDC);
      break;
    }
  }
}

//**************************************************************************************************
/**
 * Whether a box (upper left corner and size in units of the pad) reaches beyond its pad.
 */
//**************************************************************************************************
bool PlotPainter::BeyondPad(double_t upperLeftX, double_t upperLeftY, double_t widthNDC, double_t heightNDC)
{
  constexpr double_t tolerance = 1e-9;
  return upperLeftX < -tolerance || upperLeftY - heightNDC < -tolerance || upperLeftX + widthNDC > 1. + tolerance || upperLeftY > 1. + tolerance;
}

//**************************************************************************************************
/**
 * A colour index with the colour (else current) and the transparency that are set.
 */
//**************************************************************************************************
Color_t PlotPainter::ColorWithAlpha(Color_t current, const optional<color_t>& color, const optional<float_t>& alpha)
{
  const Color_t index = (color) ? color->ToIndex() : current;
  return (alpha) ? TColor::GetColorTransparent(index, *alpha) : index;
}

//**************************************************************************************************
/**
 * Applies the border and fill set for a box (the ones not set keep the values the box has). A colour alone shows its part, as for
 * shapes: a box without fill gets a solid one, a box without border a border of width 1.
 */
//**************************************************************************************************
template <typename BoxType>
void PlotPainter::ApplyBoxStyle(const BoxType& box, TPave* pave)
{
  if (box.GetBorderStyle()) pave->SetLineStyle(*box.GetBorderStyle());
  pave->SetLineColor(ColorWithAlpha(pave->GetLineColor(), box.GetBorderColor(), box.GetBorderAlpha()));
  if (box.GetBorderWidth()) {
    pave->SetLineWidth(*box.GetBorderWidth());
  } else if (box.GetBorderColor() && pave->GetLineWidth() == 0) {
    pave->SetLineWidth(1);
  }
  if (box.GetFillStyle()) {
    pave->SetFillStyle(*box.GetFillStyle());
  } else if (box.GetFillColor() && pave->GetFillStyle() == 0) {
    pave->SetFillStyle(1001);
  }
  pave->SetFillColor(ColorWithAlpha(pave->GetFillColor(), box.GetFillColor(), box.GetFillAlpha()));
}

//**************************************************************************************************
/**
 * Position of a box of the given size (in NDC, including its border) that is placed automatically within the frame of the pad.
 * Without enough free space, the box is placed beside the other boxes on top of the data, or if there is no such room in the top left
 * corner of the frame (with a warning).
 * Returns the lower left corner of the box in NDC.
 */
//**************************************************************************************************
void PlotPainter::FindBoxPosition(TPad* pad, double_t width, double_t height, box_placement_t placement, const string& boxType, double_t& lowerLeftX, double_t& lowerLeftY)
{
  pad->cd();

  const auto freeArea = FreeAreaInFrame(pad);

  // find box position that does not collide with any of the drawn objects
  const double_t freeWidthNDC = freeArea[2] - freeArea[0];
  const double_t freeHeightNDC = freeArea[3] - freeArea[1];
  const bool fitsIntoFrame = (width <= freeWidthNDC && height <= freeHeightNDC);
  bool coversData{};
  const bool found = fitsIntoFrame && FindFreeSpace(pad, freeArea, width, height, placement, lowerLeftX, lowerLeftY, coversData);
  if (found && !coversData) return;
  if (found) {
    // the share of the frame that holds the box above the data, with the gap of the placement on both sides: named as the remedy while
    // it is small; a box that needs a third of the frame or more is better made smaller than given an emptied frame
    const auto frame = FrameInPad(pad);
    const double_t room = std::ceil(100. * (height + 2. * (frame[3] - freeArea[3])) / (frame[3] - frame[1])) / 100.;
    constexpr double_t kSmallRoom{0.35};
    string remedy;
    if (!pad->GetView() && room < kSmallRoom) {
      remedy = fmt::format(" Room above the data holds it: SetRoomAboveMax({:.2f}) on the Y axis (with a set range: a maximum that leaves that share of the frame free; other boxes there need their room on top of it; SetRoomBelowMin for room below the data).", room);
    } else if (!pad->GetView()) {
      remedy = fmt::format(" It needs {:.0f}% of the height of the frame: fewer or shorter rows or lines, or columns in a legend, make it smaller; room for it as it is (SetRoomAboveMax({:.2f}) on the Y axis) leaves the frame half empty.", 100. * room, room);
    }
    logger::hint("Plot {}: there is no free space for the {} inside the frame: it lies on the data, beside the other boxes (lower left corner ({:.3g}, {:.3g}), in units of the pad).{}", mPlotLabel, boxType, lowerLeftX, lowerLeftY, remedy);
    return;
  }
  // just place it in the top left corner of the frame
  lowerLeftX = freeArea[0];
  lowerLeftY = freeArea[3] - height;
  if (fitsIntoFrame) {
    logger::hint("Plot {}: there is no free space for the {} inside the frame, not even beside the other boxes: it lies on the data and the other boxes in the top left corner of the frame.", mPlotLabel, boxType);
  } else {
    logger::hint("Plot {}: the {} ({:.2f} x {:.2f}) is larger than the space inside the frame ({:.2f} x {:.2f}, in units of the pad size): it lies in the top left corner of the frame, on the data; use fewer lines, more columns or a smaller text size.", mPlotLabel,
                 boxType, width, height, freeWidthNDC, freeHeightNDC);
  }
}

//**************************************************************************************************
/**
 * The grid of OccupiedCells over a pad, and the cells that what is drawn in it occupies.
 */
//**************************************************************************************************
struct PlotPainter::occupancy_marker_t {
  static constexpr uint8_t kObject = occupancy_t::kObject, kMap = occupancy_t::kMap, kBox = occupancy_t::kBox, kShape = occupancy_t::kShape;
  TPad* pad;
  double_t scale;  // of the plot (mScale)
  double_t cellSize;
  double_t padWidthPixel;
  double_t padHeightPixel;
  int32_t nx;
  int32_t ny;
  double_t cellsPerX;  // conversion from pad coordinates to (fractional) grid cells
  double_t cellsPerY;
  vector<uint8_t> blocked;

  double_t CellX(double_t x) const { return (x - pad->GetX1()) * cellsPerX; }
  double_t CellY(double_t y) const { return (y - pad->GetY1()) * cellsPerY; }
  // conversion from user coordinates to pad coordinates (on a log axis values at or below zero are at the frame edge, as ROOT puts them)
  double_t PadX(double_t x) const { return (!pad->GetLogx() || x > 0.) ? ToPad(x, pad->GetLogx()) : pad->GetUxmin(); }
  double_t PadY(double_t y) const { return (!pad->GetLogy() || y > 0.) ? ToPad(y, pad->GetLogy()) : pad->GetUymin(); }
  void SetRect(double_t x1, double_t y1, double_t x2, double_t y2, uint8_t value)  // in cells, inclusive (value: kObject, kMap, kBox or kShape)
  {
    if (!std::isfinite(x1) || !std::isfinite(y1) || !std::isfinite(x2) || !std::isfinite(y2)) return;
    if (x1 > x2) std::swap(x1, x2);
    if (y1 > y2) std::swap(y1, y2);
    if (x2 < 0. || y2 < 0. || x1 >= nx || y1 >= ny) return;  // completely outside of the grid
    // clamp to the grid before casting (values far outside of the pad do not fit into an integer)
    const int32_t i1 = static_cast<int32_t>(std::floor(std::max(x1, 0.)));
    const int32_t i2 = static_cast<int32_t>(std::floor(std::min(x2, nx - 1.)));
    const int32_t j1 = static_cast<int32_t>(std::floor(std::max(y1, 0.)));
    const int32_t j2 = static_cast<int32_t>(std::floor(std::min(y2, ny - 1.)));
    for (int32_t i = i1; i <= i2; ++i) {
      for (int32_t j = j1; j <= j2; ++j) {
        blocked[i + static_cast<size_t>(j) * nx] |= value;
      }
    }
  }
  // a point, with a marker of that size: ROOT draws 8 pixels per unit of the size, times mScale (ApplyScale, after the placement)
  void MarkPoint(double_t x, double_t y, float_t markerSize = 0.f)
  {
    const double_t halfCells = 4. * markerSize * scale / cellSize;
    SetRect(CellX(x) - halfCells, CellY(y) - halfCells, CellX(x) + halfCells, CellY(y) + halfCells, kObject);
  }
  // a line (in pad coordinates) with the width it is drawn with: a line wider than one pixel (ROOT's width, times mScale) reaches beyond its cell
  void MarkLine(double_t x1, double_t y1, double_t x2, double_t y2, double_t lineWidth = 1., uint8_t value = occupancy_t::kObject)
  {
    const double_t halfCells = 0.5 * std::max(lineWidth - 1., 0.) * scale / cellSize;
    double_t cx1 = CellX(x1), cy1 = CellY(y1), cx2 = CellX(x2), cy2 = CellY(y2);
    if (!std::isfinite(cx1) || !std::isfinite(cy1) || !std::isfinite(cx2) || !std::isfinite(cy2)) return;
    // clip the line to the grid (Liang-Barsky) so lines far outside of the pad cost nothing
    double_t t0 = 0., t1 = 1.;
    const double_t dx = cx2 - cx1, dy = cy2 - cy1;
    for (auto [p, q] : {std::pair{-dx, cx1}, std::pair{dx, nx - cx1}, std::pair{-dy, cy1}, std::pair{dy, ny - cy1}}) {
      if (p == 0.) {
        if (q < 0.) return;
      } else {
        const double_t t = q / p;
        if (p < 0.) {
          t0 = std::max(t0, t);
        } else {
          t1 = std::min(t1, t);
        }
      }
    }
    if (t0 > t1) return;
    const int32_t nSteps = static_cast<int32_t>(std::ceil(2. * std::max(std::abs(dx), std::abs(dy)) * (t1 - t0))) + 1;
    for (int32_t step = 0; step <= nSteps; ++step) {
      const double_t t = t0 + (t1 - t0) * step / nSteps;
      SetRect(cx1 + t * dx - halfCells, cy1 + t * dy - halfCells, cx1 + t * dx + halfCells, cy1 + t * dy + halfCells, value);
    }
  }
  // the ticks across both ends of a vertical error bar (gStyle's end error size in pixels, times mScale)
  void MarkEnds(double_t x, double_t low, double_t high)
  {
    const double_t halfCells = 0.5 * gStyle->GetEndErrorSize() * scale / cellSize;
    for (double_t end : {low, high}) {
      SetRect(CellX(x) - halfCells, CellY(end), CellX(x) + halfCells, CellY(end), kObject);
    }
  }
  // a filled polygon (pad coordinates): the cells whose centre row crosses its inside (scanline; the outline is marked separately)
  void MarkPolygon(const vector<std::pair<double_t, double_t>>& points, uint8_t value = occupancy_t::kObject)
  {
    if (points.size() < 3) return;
    double_t yMin = std::numeric_limits<double_t>::infinity(), yMax = -yMin;
    for (const auto& [x, y] : points) {
      yMin = std::min(yMin, CellY(y));
      yMax = std::max(yMax, CellY(y));
    }
    if (!std::isfinite(yMin) || !std::isfinite(yMax)) return;
    vector<double_t> crossings;
    for (int32_t j = std::max(0, static_cast<int32_t>(std::floor(yMin))); j < std::min(ny, static_cast<int32_t>(std::ceil(yMax)) + 1); ++j) {
      const double_t yc = j + 0.5;
      crossings.clear();
      for (size_t k = 0; k < points.size(); ++k) {
        const auto& [xa, ya] = points[k];
        const auto& [xb, yb] = points[(k + 1) % points.size()];
        const double_t ca = CellY(ya), cb = CellY(yb);
        if ((ca <= yc && yc < cb) || (cb <= yc && yc < ca)) crossings.push_back(CellX(xa) + (yc - ca) / (cb - ca) * (CellX(xb) - CellX(xa)));
      }
      std::sort(crossings.begin(), crossings.end());
      for (size_t k = 0; k + 1 < crossings.size(); k += 2) {
        SetRect(crossings[k], j, crossings[k + 1], j, value);
      }
    }
  }
  // the part of a band (pad coordinates) from (xa, lowA to highA) to (xb, lowB to highB), column by column: in each column from the lowest to
  // the highest edge within it (at its two sides)
  void MarkBand(double_t xa, double_t lowA, double_t highA, double_t xb, double_t lowB, double_t highB)
  {
    const double_t ca = CellX(xa), cb = CellX(xb);
    if (!std::isfinite(ca) || !std::isfinite(cb)) return;
    const double_t c1 = std::max(std::min(ca, cb), 0.), c2 = std::min(std::max(ca, cb), static_cast<double_t>(nx));
    auto at = [&](double_t c) { return std::clamp((cb == ca) ? 0. : (c - ca) / (cb - ca), 0., 1.); };
    for (double_t c = std::floor(c1); c <= c2; c += 1.) {
      const double_t ta = at(c), tb = at(c + 1.);
      const double_t bottom = std::min(lowA + ta * (lowB - lowA), lowA + tb * (lowB - lowA));
      const double_t top = std::max(highA + ta * (highB - highA), highA + tb * (highB - highA));
      SetRect(c, CellY(bottom), c, CellY(top), kObject);
    }
  }
  // a filled histogram or curve starts at 0, or at the frame edge if 0 is outside of the frame; on a log axis at the lower frame edge
  // (TGraphPainter::PaintGrapHist and Smooth)
  double_t FillBaseY() const { return (pad->GetLogy()) ? pad->GetUymin() : std::clamp(0., pad->GetUymin(), pad->GetUymax()); }
  // contour lines of 2d data (CONT1 to CONT3; CONT, CONT0 and CONT4 fill, COL is a map): only the cells a line passes through, i.e. where a
  // level lies between the values at the corners of the cell (widened by half a cell for the width of the lines); the levels are those of
  // the painted histogram (that of a 2d function is made when it is painted); without levels the whole range counts as before
  bool IsLineContour(TObject* obj) const
  {
    const TString option = str_upper(DrawOption(pad, obj));
    return option.Contains("CONT") && !IsFilledContour(option.Data()) && !option.Contains("COL");
  }
  bool MarkContourLines(TH1* levelsFrom, const std::function<double_t(double_t, double_t)>& valueAt, double_t xMin, double_t yMin, double_t xMax, double_t yMax)
  {
    const int32_t nLevels = (levelsFrom) ? levelsFrom->GetContour() : 0;
    if (nLevels <= 0) return false;
    const int32_t i1 = std::max(0, static_cast<int32_t>(std::floor(CellX(PadX(xMin)))));
    const int32_t i2 = std::min(nx - 1, static_cast<int32_t>(std::floor(CellX(PadX(xMax)))));
    const int32_t j1 = std::max(0, static_cast<int32_t>(std::floor(CellY(PadY(yMin)))));
    const int32_t j2 = std::min(ny - 1, static_cast<int32_t>(std::floor(CellY(PadY(yMax)))));
    if (i1 > i2 || j1 > j2) return true;
    vector<double_t> levels(nLevels);
    for (int32_t k = 0; k < nLevels; ++k)
      levels[k] = levelsFrom->GetContourLevel(k);
    std::sort(levels.begin(), levels.end());
    // the values on the corners of half cells, from which each widened cell takes its 5 x 5 corners
    const int32_t nCornersX = 2 * (i2 - i1 + 1) + 3;
    const int32_t nCornersY = 2 * (j2 - j1 + 1) + 3;
    vector<double_t> corners(static_cast<size_t>(nCornersX) * nCornersY);
    for (int32_t a = 0; a < nCornersX; ++a) {
      const double_t x = std::clamp(FromPad(pad->GetX1() + (i1 - 0.5 + 0.5 * a) / cellsPerX, pad->GetLogx()), xMin, xMax);
      for (int32_t b = 0; b < nCornersY; ++b) {
        const double_t y = std::clamp(FromPad(pad->GetY1() + (j1 - 0.5 + 0.5 * b) / cellsPerY, pad->GetLogy()), yMin, yMax);
        corners[a + static_cast<size_t>(b) * nCornersX] = valueAt(x, y);
      }
    }
    for (int32_t i = i1; i <= i2; ++i) {
      for (int32_t j = j1; j <= j2; ++j) {
        double_t low = std::numeric_limits<double_t>::infinity();
        double_t high = -low;
        for (int32_t a = 2 * (i - i1); a <= 2 * (i - i1) + 4; ++a) {
          for (int32_t b = 2 * (j - j1); b <= 2 * (j - j1) + 4; ++b) {
            const double_t value = corners[a + static_cast<size_t>(b) * nCornersX];
            if (!std::isfinite(value)) continue;
            low = std::min(low, value);
            high = std::max(high, value);
          }
        }
        if (!(low < high)) continue;
        const auto level = std::upper_bound(levels.begin(), levels.end(), low);  // a level above the lowest corner and not above the highest
        if (level != levels.end() && *level <= high) SetRect(i, j, i, j, kMap);
      }
    }
    return true;
  }
  void MarkHist(TH1* hist)
  {
    if (hist->GetDimension() == 2 && !pad->GetView()) {
      if (!dynamic_cast<TH2Poly*>(hist) && IsLineContour(hist)) {
        TAxis* xAxis = hist->GetXaxis();
        TAxis* yAxis = hist->GetYaxis();
        auto* map = static_cast<TH2*>(hist);
        // between the outer bin centres, where ROOT draws the contours of a histogram (Interpolate refuses points beyond them)
        const double_t xLow = xAxis->GetBinCenter(xAxis->GetFirst()), xHigh = xAxis->GetBinCenter(xAxis->GetLast());
        const double_t yLow = yAxis->GetBinCenter(yAxis->GetFirst()), yHigh = yAxis->GetBinCenter(yAxis->GetLast());
        const auto value = [map, xLow, xHigh, yLow, yHigh](double_t x, double_t y) { return map->Interpolate(std::clamp(x, xLow, xHigh), std::clamp(y, yLow, yHigh)); };
        if (MarkContourLines(hist, value, xAxis->GetBinLowEdge(xAxis->GetFirst()), yAxis->GetBinLowEdge(yAxis->GetFirst()), xAxis->GetBinUpEdge(xAxis->GetLast()), yAxis->GetBinUpEdge(yAxis->GetLast()))) return;
      }
      // maps drawn in the frame (col, box, text, ...): the filled bins of the visible range; ROOT leaves empty bins blank
      if (auto* poly = dynamic_cast<TH2Poly*>(hist)) {
        for (auto* obj : *poly->GetBins()) {
          auto* bin = static_cast<TH2PolyBin*>(obj);
          if (bin->GetContent() != 0.) SetRect(CellX(PadX(bin->GetXMin())), CellY(PadY(bin->GetYMin())), CellX(PadX(bin->GetXMax())), CellY(PadY(bin->GetYMax())), kMap);
        }
        return;
      }
      TAxis* xAxis = hist->GetXaxis();
      TAxis* yAxis = hist->GetYaxis();
      // a polar map (POL, THistPainter::PaintColorLevels): each bin a crown in the ellipse inscribed in the frame, x the angle from the right
      // over a full turn, y the radius
      if (str_upper(DrawOption(pad, hist)).find("POL") != string::npos) {
        const double_t ux1 = pad->GetUxmin(), ux2 = pad->GetUxmax(), uy1 = pad->GetUymin(), uy2 = pad->GetUymax();
        const double_t midX = 0.5 * (ux1 + ux2), midY = 0.5 * (uy1 + uy2), halfX = 0.5 * (ux2 - ux1), halfY = 0.5 * (uy2 - uy1);
        for (int32_t binX = xAxis->GetFirst(); binX <= xAxis->GetLast(); ++binX) {
          for (int32_t binY = yAxis->GetFirst(); binY <= yAxis->GetLast(); ++binY) {
            if (hist->GetBinContent(binX, binY) == 0.) continue;
            const double_t a1 = (std::max(xAxis->GetBinLowEdge(binX), ux1) - ux1) / (ux2 - ux1) * TMath::TwoPi();
            const double_t a2 = (std::min(xAxis->GetBinUpEdge(binX), ux2) - ux1) / (ux2 - ux1) * TMath::TwoPi();
            const double_t r1 = (std::max(yAxis->GetBinLowEdge(binY), uy1) - uy1) / (uy2 - uy1), r2 = (std::min(yAxis->GetBinUpEdge(binY), uy2) - uy1) / (uy2 - uy1);
            if (a2 <= a1 || r2 <= r1) continue;
            const int32_t steps = 1 + static_cast<int32_t>((a2 - a1) / TMath::TwoPi() * 72.);
            vector<std::pair<double_t, double_t>> crown;
            for (int32_t k = 0; k <= steps; ++k) {
              const double_t a = a1 + (a2 - a1) * k / steps;
              crown.emplace_back(midX + r2 * halfX * std::cos(a), midY + r2 * halfY * std::sin(a));
            }
            for (int32_t k = steps; k >= 0; --k) {
              const double_t a = a1 + (a2 - a1) * k / steps;
              crown.emplace_back(midX + r1 * halfX * std::cos(a), midY + r1 * halfY * std::sin(a));
            }
            MarkPolygon(crown, kMap);
          }
        }
        return;
      }
      for (int32_t binX = xAxis->GetFirst(); binX <= xAxis->GetLast(); ++binX) {
        for (int32_t binY = yAxis->GetFirst(); binY <= yAxis->GetLast(); ++binY) {
          if (hist->GetBinContent(binX, binY) == 0.) continue;
          SetRect(CellX(PadX(xAxis->GetBinLowEdge(binX))), CellY(PadY(yAxis->GetBinLowEdge(binY))), CellX(PadX(xAxis->GetBinUpEdge(binX))), CellY(PadY(yAxis->GetBinUpEdge(binY))), kMap);
        }
      }
      return;
    }
    if (hist->GetDimension() != 1) return;
    // error bars as ROOT draws them (THistPainter::MakeChopt): with an E in the option, also after HIST, or with stored errors unless HIST
    // is given; SAME, TEXT etc. contain an E but are no error option
    const TString option = SymbolOption(DrawOption(pad, hist));
    TAxis* axis = hist->GetXaxis();
    // bar charts (THistPainter::PaintBar and PaintBarH): boxes from the frame edge to the content, also without fill style
    if (const bool isHorizontal = option.Contains("HBAR"); isHorizontal || option.Contains("BAR")) {
      for (int32_t bin = axis->GetFirst(); bin <= axis->GetLast(); ++bin) {
        double_t low = (isHorizontal) ? PadY(axis->GetBinLowEdge(bin)) : PadX(axis->GetBinLowEdge(bin));
        const double_t up = (isHorizontal) ? PadY(axis->GetBinUpEdge(bin)) : PadX(axis->GetBinUpEdge(bin));
        const double_t width = (up - low) * hist->GetBarWidth();
        low += hist->GetBarOffset() * (up - low);
        if (isHorizontal) {
          SetRect(CellX(pad->GetUxmin()), CellY(low), CellX(PadX(hist->GetBinContent(bin))), CellY(low + width), kObject);
        } else {
          SetRect(CellX(low), CellY(pad->GetUymin()), CellX(low + width), CellY(PadY(hist->GetBinContent(bin))), kObject);
        }
      }
      return;
    }
    // an error option without any error to draw (all zero, as ROOT computes them: the square root of the content without Sumw2): ROOT
    // draws the steps instead (or the markers)
    const bool hasErrors = (option.Contains("E") || (!option.Contains("HIST") && HasErrors(hist))) && HasErrors(hist, true);
    const bool hasErrorBand = hasErrors && (option.Contains("E3") || option.Contains("E4") || option.Contains("E5") || option.Contains("E6"));  // through the bin centres
    const bool hasErrorArea = hasErrorBand || (hasErrors && option.Contains("E2"));
    const bool hasLine = !hasErrors && (option.Contains("L") || option.Contains("C"));  // a line or curve through the bin centres instead of steps
    const bool hasMarkers = option.Contains("P") || option.Contains("*");
    // steps without markers, line or curve: markers (P, also with HIST, or E P without errors) are drawn alone, as in the legend rows
    const bool hasSteps = !hasErrors && !hasLine && !hasMarkers;
    const bool showEmpty = option.Contains("E0");
    const float_t markerSize = (hasMarkers || (hasErrors && !hasErrorArea)) ? hist->GetMarkerSize() : 0.f;
    const double_t lineWidth = hist->GetLineWidth();
    const bool hasEndTicks = option.Contains("E1");  // ticks across the ends of the error bars
    // the fill of a histogram drawn as steps, line or curve (THistPainter::PaintHist: a fill colour and style are needed):
    // steps are filled per bin, a line with option F2 down to the lower frame edge, a smoothed curve down to the base of the fill
    if ((hasSteps || hasLine) && hist->GetFillColor() != 0 && hist->GetFillStyle() != 0) {
      const bool isCurve = option.Contains("C");
      const bool isLineArea = option.Contains("F2");
      if (isCurve || isLineArea) {
        const double_t base = (isLineArea) ? pad->GetUymin() : FillBaseY();
        vector<std::pair<double_t, double_t>> polygon;
        for (int32_t bin = axis->GetFirst(); bin <= axis->GetLast(); ++bin) {
          polygon.emplace_back(PadX(axis->GetBinCenter(bin)), PadY(hist->GetBinContent(bin)));
        }
        if (!polygon.empty()) {
          polygon.emplace_back(polygon.back().first, base);
          polygon.emplace_back(polygon.front().first, base);
        }
        MarkPolygon(polygon);
      } else {
        const double_t base = FillBaseY();
        for (int32_t bin = axis->GetFirst(); bin <= axis->GetLast(); ++bin) {
          SetRect(CellX(PadX(axis->GetBinLowEdge(bin))), CellY(base), CellX(PadX(axis->GetBinUpEdge(bin))), CellY(PadY(hist->GetBinContent(bin))), kObject);
        }
      }
    }
    // the last bin drawn, for lines and bands through the bin centres
    int32_t previous = 0;
    for (int32_t bin = axis->GetFirst(); bin <= axis->GetLast(); ++bin) {  // only the visible range
      const double_t content = hist->GetBinContent(bin);
      if (hasErrors && !showEmpty && content == 0.) continue;  // not drawn by ROOT
      const double_t xLow = PadX(axis->GetBinLowEdge(bin));
      const double_t xUp = PadX(axis->GetBinUpEdge(bin));
      const double_t xCenter = PadX(axis->GetBinCenter(bin));
      const double_t y = PadY(content);
      const double_t low = PadY(content - hist->GetBinErrorLow(bin)), high = PadY(content + hist->GetBinErrorUp(bin));
      if (hasLine) {
        if (previous) MarkLine(PadX(axis->GetBinCenter(previous)), PadY(hist->GetBinContent(previous)), xCenter, y, lineWidth);
      } else if (hasSteps || hasErrors) {
        MarkLine(xLow, y, xUp, y, lineWidth);  // the step, or the error bar in x
      }
      MarkPoint(xCenter, y, markerSize);
      if (hasErrorBand && previous) {
        const double_t before = hist->GetBinContent(previous);
        MarkBand(PadX(axis->GetBinCenter(previous)), PadY(before - hist->GetBinErrorLow(previous)), PadY(before + hist->GetBinErrorUp(previous)), xCenter, low, high);
      }
      previous = bin;
      if (hasErrorBand) {
        SetRect(CellX(xCenter), CellY(low), CellX(xCenter), CellY(high), kObject);
      } else if (hasErrorArea) {
        SetRect(CellX(xLow), CellY(low), CellX(xUp), CellY(high), kObject);
      } else if (hasErrors) {
        MarkLine(xCenter, low, xCenter, high, lineWidth);
        if (hasEndTicks) MarkEnds(xCenter, low, high);
      } else if (hasSteps && bin < axis->GetLast()) {
        MarkLine(xUp, y, xUp, PadY(hist->GetBinContent(bin + 1)), lineWidth);  // step to the next bin
      }
    }
  }
  void MarkGraph(TGraph* graph, const TObject* drawn = nullptr)  // drawn: the object in the pad whose drawing option applies, if not the graph
  {
    const TString option = SymbolOption(DrawOption(pad, (drawn) ? drawn : graph));
    const bool hasErrorBoxes = option.Contains("2") || option.Contains("5");
    const bool hasErrorBand = option.Contains("3") || option.Contains("4");
    // lines between consecutive points only with L or C, or without any option (TGraphPainter::PaintGraph): markers alone leave the space between them free
    const bool hasLine = option.Contains("L") || option.Contains("C") || option.Strip(TString::kBoth).IsNull();
    const float_t markerSize = (option.Contains("P") || option.Contains("*")) ? graph->GetMarkerSize() : 0.f;
    const double_t lineWidth = std::abs(graph->GetLineWidth()) % 100;  // the hundreds are the width of the hatches of an exclusion graph
    // ticks across the ends of the error bars (TGraphPainter: not with Z, nor with arrows)
    const bool hasEndTicks = !option.Contains("Z") && !option.Contains(">");
    const int32_t n = graph->GetN();
    // the errors of point i (a graph without errors gives -1)
    auto errorXlow = [graph](int32_t i) { return std::max(graph->GetErrorXlow(i), 0.); };
    auto errorXhigh = [graph](int32_t i) { return std::max(graph->GetErrorXhigh(i), 0.); };
    // of a graph with several sets of y errors the largest (each set is drawn)
    auto* multi = dynamic_cast<TGraphMultiErrors*>(graph);
    auto errorYlow = [graph, multi](int32_t i) {
      double_t error = std::max(graph->GetErrorYlow(i), 0.);
      for (int32_t set = 0; multi && set < multi->GetNYErrors(); ++set)
        error = std::max(error, multi->GetErrorYlow(i, set));
      return error;
    };
    auto errorYhigh = [graph, multi](int32_t i) {
      double_t error = std::max(graph->GetErrorYhigh(i), 0.);
      for (int32_t set = 0; multi && set < multi->GetNYErrors(); ++set)
        error = std::max(error, multi->GetErrorYhigh(i, set));
      return error;
    };
    if (n > 0 && option.Contains("B")) {
      // bar chart (TGraphPainter::PaintGraph): boxes of a fraction of the mean point distance around each point, from the base of a fill
      const auto [xMin, xMax] = std::minmax_element(graph->GetX(), graph->GetX() + n);
      const double_t halfWidth = 0.5 * (*xMax - *xMin) / n * gStyle->GetBarWidth();
      for (int32_t i = 0; i < n; ++i) {
        SetRect(CellX(PadX(graph->GetPointX(i) - halfWidth)), CellY(FillBaseY()), CellX(PadX(graph->GetPointX(i) + halfWidth)), CellY(PadY(graph->GetPointY(i))), kObject);
      }
    }
    if (option.Contains("F") && graph->GetFillColor() != 0 && graph->GetFillStyle() != 0) {
      // filled area: the polygon through the points (closed from the last point back to the first)
      vector<std::pair<double_t, double_t>> polygon;
      polygon.reserve(n);
      for (int32_t i = 0; i < n; ++i) {
        polygon.emplace_back(PadX(graph->GetPointX(i)), PadY(graph->GetPointY(i)));
      }
      MarkPolygon(polygon);
    }
    for (int32_t i = 0; i < n; ++i) {
      const double_t xUser = graph->GetPointX(i), yUser = graph->GetPointY(i);
      const double_t x = PadX(xUser), y = PadY(yUser);
      MarkPoint(x, y, markerSize);
      if (hasLine && i > 0) MarkLine(PadX(graph->GetPointX(i - 1)), PadY(graph->GetPointY(i - 1)), x, y, lineWidth);
      const double_t exLow = errorXlow(i), exHigh = errorXhigh(i);
      const double_t eyLow = errorYlow(i), eyHigh = errorYhigh(i);
      if (hasErrorBoxes) {
        SetRect(CellX(PadX(xUser - exLow)), CellY(PadY(yUser - eyLow)), CellX(PadX(xUser + exHigh)), CellY(PadY(yUser + eyHigh)), kObject);
        continue;
      }
      if (exLow > 0. || exHigh > 0.) MarkLine(PadX(xUser - exLow), y, PadX(xUser + exHigh), y, lineWidth);
      if (eyLow > 0. || eyHigh > 0.) {
        MarkLine(x, PadY(yUser - eyLow), x, PadY(yUser + eyHigh), lineWidth);
        if (hasEndTicks) MarkEnds(x, PadY(yUser - eyLow), PadY(yUser + eyHigh));
      }
      if (hasErrorBand && i > 0) {
        // the band from the previous point to this one
        const double_t yPrev = graph->GetPointY(i - 1);
        MarkBand(PadX(graph->GetPointX(i - 1)), PadY(yPrev - errorYlow(i - 1)), PadY(yPrev + errorYhigh(i - 1)), x, PadY(yUser - eyLow), PadY(yUser + eyHigh));
      }
    }
  }
  void MarkFunc(TF1* func)
  {
    if (func->GetNdim() == 2 && !pad->GetView()) {
      // a 2d function drawn into the frame (colours, contours): a map over its range, contour lines where they pass
      double_t xMin{}, yMin{}, xMax{}, yMax{};
      func->GetRange(xMin, yMin, xMax, yMax);
      const auto value = [func](double_t x, double_t y) { return func->Eval(x, y); };
      if (IsLineContour(func) && MarkContourLines(func->GetHistogram(), value, xMin, yMin, xMax, yMax)) return;
      SetRect(CellX(PadX(xMin)), CellY(PadY(yMin)), CellX(PadX(xMax)), CellY(PadY(yMax)), kMap);
      return;
    }
    if (func->GetNdim() != 1) return;
    double_t xMin{}, xMax{};
    func->GetRange(xMin, xMax);
    const int32_t nPoints = std::max(func->GetNpx(), 2);
    // with a fill colour and style ROOT fills the curve down to the base of a fill (as a histogram drawn as curve)
    const bool isFilled = func->GetFillColor() != 0 && func->GetFillStyle() != 0;
    vector<std::pair<double_t, double_t>> polygon;
    double_t xPrev{}, yPrev{};
    for (int32_t i = 0; i < nPoints; ++i) {
      const double_t xUser = xMin + (xMax - xMin) * i / (nPoints - 1);
      const double_t x = PadX(xUser);
      const double_t y = PadY(func->Eval(xUser));
      if (i > 0) MarkLine(xPrev, yPrev, x, y, func->GetLineWidth());
      if (isFilled) polygon.emplace_back(x, y);
      xPrev = x;
      yPrev = y;
    }
    if (isFilled) {
      polygon.emplace_back(PadX(xMax), FillBaseY());
      polygon.emplace_back(PadX(xMin), FillBaseY());
      MarkPolygon(polygon);
    }
  }
  // everything drawn in the pad
  void MarkPad()
  {
    for (auto* obj : *pad->GetListOfPrimitives()) {
      if (obj->InheritsFrom(TFrame::Class())) {
        // only the area within the frame is considered anyway
        continue;
      } else if (auto* pave = dynamic_cast<TPave*>(obj)) {
        // legends and texts placed before (coordinates in NDC)
        SetRect(pave->GetX1NDC() * nx, pave->GetY1NDC() * ny, pave->GetX2NDC() * nx, pave->GetY2NDC() * ny, kBox);
      } else if (auto* box = dynamic_cast<TBox*>(obj)) {  // regions (shapes), in axis values like lines and ellipses
        SetRect(CellX(PadX(box->GetX1())), CellY(PadY(box->GetY1())), CellX(PadX(box->GetX2())), CellY(PadY(box->GetY2())), kShape);
      } else if (auto* line = dynamic_cast<TLine*>(obj)) {
        // lines and arrows
        if (!line->TestBit(TLine::kLineNDC)) MarkLine(PadX(line->GetX1()), PadY(line->GetY1()), PadX(line->GetX2()), PadY(line->GetY2()), line->GetLineWidth(), kShape);
      } else if (auto* polyline = dynamic_cast<TPolyLine*>(obj)) {  // polygons (shapes): the outline, and with a fill the inside
        vector<std::pair<double_t, double_t>> points;
        for (int32_t i = 0; i < polyline->GetN(); ++i) {
          points.emplace_back(PadX(polyline->GetX()[i]), PadY(polyline->GetY()[i]));
        }
        for (size_t i = 0; i + 1 < points.size(); ++i) {
          MarkLine(points[i].first, points[i].second, points[i + 1].first, points[i + 1].second, polyline->GetLineWidth(), kShape);
        }
        if (polyline->GetFillStyle() != 0 && TString(polyline->GetOption()).Contains("f")) MarkPolygon(points, kShape);
      } else if (auto* ellipse = dynamic_cast<TEllipse*>(obj)) {
        // the outline, and with a fill the inside (as a polygon of the drawn curve)
        vector<std::pair<double_t, double_t>> points;
        const double_t phiMin = ellipse->GetPhimin(), phiMax = ellipse->GetPhimax(), theta = ellipse->GetTheta() * TMath::DegToRad();
        for (int32_t i = 0; i <= 72; ++i) {
          const double_t phi = (phiMin + (phiMax - phiMin) * i / 72.) * TMath::DegToRad();
          const double_t dx = ellipse->GetR1() * std::cos(phi), dy = ellipse->GetR2() * std::sin(phi);
          points.emplace_back(PadX(ellipse->GetX1()) + dx * std::cos(theta) - dy * std::sin(theta), PadY(ellipse->GetY1()) + dx * std::sin(theta) + dy * std::cos(theta));
        }
        for (size_t i = 0; i + 1 < points.size(); ++i) {
          MarkLine(points[i].first, points[i].second, points[i + 1].first, points[i + 1].second, ellipse->GetLineWidth(), kShape);
        }
        if (ellipse->GetFillStyle() != 0) MarkPolygon(points, kShape);
      } else if (auto* subPad = dynamic_cast<TPad*>(obj); subPad && TString(subPad->GetName()).BeginsWith("ImageBox_")) {
        // images placed before (position in NDC of this pad)
        SetRect(subPad->GetXlowNDC() * nx, subPad->GetYlowNDC() * ny, (subPad->GetXlowNDC() + subPad->GetWNDC()) * nx, (subPad->GetYlowNDC() + subPad->GetHNDC()) * ny, kBox);
      } else if (auto* hist = dynamic_cast<TH1*>(obj)) {
        if (!TString(hist->GetName()).BeginsWith("axis_hist") && !TString(hist->GetName()).Contains("hframe")) MarkHist(hist);
      } else if (auto* grid = dynamic_cast<TGraphPolargram*>(obj)) {
        // the polar grid (TGraphPolargram::PaintPolarDivisions): a disc of radius 1 around the origin of the pad, and the label of each major
        // division of the angle at radius 1 + offset, aligned so that it reaches away from the disc (FindAlign); the labels are made and
        // measured as ROOT writes them (fractions of pi in radian mode, else the angle with %5.3g, own labels set with SetPolarLabel unknown)
        vector<std::pair<double_t, double_t>> disc;
        for (int32_t i = 0; i < 72; ++i) {
          const double_t phi = TMath::TwoPi() * i / 72.;
          disc.emplace_back(std::cos(phi), std::sin(phi));
        }
        // the grid is avoided like a shape, but it is no data a box covers
        MarkPolygon(disc, kShape);
        MarkPolarLabels(grid);
      } else if (auto* polar = dynamic_cast<TGraphPolar*>(obj)) {
        // its points in the coordinates of the pad, as painting placed them on the polar grid
        TGraph painted(polar->GetN(), polar->GetXpol(), polar->GetYpol());
        CopyStyle(*polar, painted);
        MarkGraph(&painted, polar);
      } else if (auto* graph = dynamic_cast<TGraph*>(obj)) {
        MarkGraph(graph);
      } else if (auto* graph2d = dynamic_cast<TGraph2D*>(obj); graph2d && !pad->GetView() && graph2d->GetN() > 0) {
        // a 2d graph drawn into the frame (colours, contours): a map over the range of its points
        SetRect(CellX(PadX(graph2d->GetXmin())), CellY(PadY(graph2d->GetYmin())), CellX(PadX(graph2d->GetXmax())), CellY(PadY(graph2d->GetYmax())), kMap);
      } else if (auto* func = dynamic_cast<TF1*>(obj)) {
        MarkFunc(func);
      }
    }
  }
  // the labels of a polar grid (TGraphPolargram::PaintPolarDivisions): at radius 1 + offset, aligned so that each reaches away from the
  // disc (FindAlign); made and measured as ROOT writes them (fractions of pi in radian mode, else the angle with %5.3g, own labels set with
  // SetPolarLabel unknown)
  void MarkPolarLabels(TGraphPolargram* grid)
  {
    const double_t userPerPixelX = (pad->GetX2() - pad->GetX1()) / padWidthPixel;
    const double_t userPerPixelY = (pad->GetY2() - pad->GetY1()) / padHeightPixel;
    const bool ortho = grid->TestBit(TGraphPolargram::kLabelOrtho);
    auto markLabel = [&](double_t x1, double_t y1, double_t x2, double_t y2) { SetRect(CellX(PadX(x1)), CellY(PadY(y1)), CellX(PadX(x2)), CellY(PadY(y2)), kShape); };
    TLatex measure;
    measure.SetTextFont(grid->GetPolarLabelFont());
    measure.SetTextSize(grid->GetPolarLabelSize());
    TIter link(pad->GetListOfPrimitives());  // the option of the grid in the pad: N leaves out the labels
    while (link() != grid) {
    }
    const int32_t nLabels = TString(link.GetOption()).Contains("n", TString::kIgnoreCase) ? 0 : grid->GetNdivPolar() % 100;
    for (int32_t i = 0; i < nLabels; ++i) {
      const double_t theta = i * 2 * TMath::Pi() / nLabels;  // as ROOT computes it: the alignment compares it with pi/2, pi and 3 pi/2
      string label;
      if (grid->IsRadian()) {
        const int32_t divisor = std::gcd(2 * i, nLabels);
        const int32_t num = 2 * i / divisor, den = nLabels / divisor;
        if (num == 0) {
          label = "0";
        } else if (den == 1) {
          label = (num == 1) ? "#pi" : std::to_string(num) + "#pi";
        } else {
          label = "#frac{" + ((num == 1) ? string{} : std::to_string(num)) + "#pi}{" + std::to_string(den) + "}";
        }
      } else {
        label = fmt::format("{:.3g}", grid->GetTMin() + i * (grid->GetTMax() - grid->GetTMin()) / nLabels);
      }
      measure.SetTitle(label.data());
      UInt_t wPixel{}, hPixel{};
      measure.GetBoundingBox(wPixel, hPixel);
      const double_t w = wPixel * userPerPixelX, h = hPixel * userPerPixelY;
      double_t x = (1. + grid->GetPolarOffset()) * std::cos(theta);
      double_t y = (1. + grid->GetPolarOffset()) * std::sin(theta);
      double_t x1{}, y1{};
      if (ortho) {
        // turned along the radius: a square of the label length around its middle
        const double_t length = std::max(wPixel, hPixel);
        x += 0.5 * length * userPerPixelX * std::cos(theta);
        y += 0.5 * length * userPerPixelY * std::sin(theta);
        x1 = x - 0.5 * length * userPerPixelX;
        y1 = y - 0.5 * length * userPerPixelY;
        markLabel(x1, y1, x1 + length * userPerPixelX, y1 + length * userPerPixelY);
        continue;
      }
      y += (theta >= 3 * TMath::Pi() / 12. && theta < 2 * TMath::Pi() / 3.) ? 0.04 : 0.01;  // ROOT lifts the labels a bit
      // TGraphPolargram::FindAlign (private): horizontal 1 left, 2 centred, 3 right; vertical 1 bottom, 2 centred, 3 top
      const double_t pi = TMath::Pi();
      int32_t align = 12;
      if (theta > 0. && theta < pi / 2) {
        align = 11;
      } else if (theta == pi / 2) {
        align = 21;
      } else if (theta > pi / 2 && theta < pi) {
        align = 31;
      } else if (theta == pi) {
        align = 32;
      } else if (theta > pi && theta < 3 * pi / 2) {
        align = 33;
      } else if (theta == 3 * pi / 2) {
        align = 23;
      } else if (theta > 3 * pi / 2) {
        align = 13;
      }
      x1 = x - 0.5 * (align / 10 - 1) * w;
      y1 = y - 0.5 * (align % 10 - 1) * h;
      markLabel(x1, y1, x1 + w, y1 + h);
    }
  }
};

//**************************************************************************************************
/**
 * The cells of a grid over the pad (10 pixels each, as in TPad::PlaceBox) that are occupied by what is drawn in it, by kind
 * (occupancy_t). Replaces TPad::PlaceBox's view of the pad, which considers all bins of a histogram (also those outside of the visible
 * range), does not clip to the pad (absurd values like huge error bars then take forever and block the whole pad) and samples graphs
 * only coarsely.
 */
//**************************************************************************************************
PlotPainter::occupancy_t PlotPainter::OccupiedCells(TPad* pad)
{
  const double_t cellSize = 10. * mScale;  // grid cell size in pixels (as in TPad::PlaceBox), scaled so that boxes are placed the same way at any scale
  // size of the pad in pixels (GetWw and GetWh alone are the size of the whole canvas)
  const auto [padWidthPixel, padHeightPixel] = PadSizePixel(pad);
  const int32_t nx = static_cast<int32_t>(padWidthPixel / cellSize);
  const int32_t ny = static_cast<int32_t>(padHeightPixel / cellSize);
  if (nx <= 0 || ny <= 0) return {};
  occupancy_marker_t marker{pad, mScale, cellSize, padWidthPixel, padHeightPixel, nx, ny, nx / (pad->GetX2() - pad->GetX1()), ny / (pad->GetY2() - pad->GetY1()),
                            vector<uint8_t>(static_cast<size_t>(nx) * ny, 0u)};
  marker.MarkPad();
  return {nx, ny, std::move(marker.blocked)};
}

//**************************************************************************************************
/**
 * Whether a box (lower left corner and size in NDC) lies on drawn data (curves, points and bars; maps, where a label is put on purpose
 * and the automatic placement goes without a word, shapes, polar grids and other boxes do not count), or with touching reaches into a
 * grid cell with data (less than a cell, 10 pixels, away from it).
 */
//**************************************************************************************************
bool PlotPainter::CoversData(TPad* pad, double_t lowerLeftX, double_t lowerLeftY, double_t width, double_t height, bool touching)
{
  const auto occupancy = OccupiedCells(pad);
  const int32_t nx = occupancy.nx, ny = occupancy.ny;
  if (nx <= 0 || ny <= 0) return false;
  // the cells wholly inside the box and the frame (data is somewhere in a marked cell; ROOT clips the data at the frame): data next to the
  // box or beyond the frame does not count
  const auto frame = FrameInPad(pad);
  const double_t x1 = std::max(lowerLeftX, frame[0]), x2 = std::min(lowerLeftX + width, frame[2]);
  const double_t y1 = std::max(lowerLeftY, frame[1]), y2 = std::min(lowerLeftY + height, frame[3]);
  if (x2 <= x1 || y2 <= y1) return false;
  // touching: every cell the box reaches into, as the automatic placement takes a position for blocked
  const int32_t i1 = std::clamp(static_cast<int32_t>((touching) ? std::floor(x1 * nx) : std::ceil(x1 * nx)), 0, nx);
  const int32_t i2 = std::clamp(static_cast<int32_t>((touching) ? std::ceil(x2 * nx) : std::floor(x2 * nx)), 0, nx);
  const int32_t j1 = std::clamp(static_cast<int32_t>((touching) ? std::floor(y1 * ny) : std::ceil(y1 * ny)), 0, ny);
  const int32_t j2 = std::clamp(static_cast<int32_t>((touching) ? std::ceil(y2 * ny) : std::floor(y2 * ny)), 0, ny);
  for (int32_t i = i1; i < i2; ++i) {
    for (int32_t j = j1; j < j2; ++j) {
      if (occupancy.blocked[i + static_cast<size_t>(j) * nx] & occupancy_t::kObject) return true;
    }
  }
  return false;
}

//**************************************************************************************************
/**
 * Find a position for a box of the given size (in NDC) within the free area (x1, y1, x2, y2 in NDC) that does not overlap with anything drawn
 * (OccupiedCells; replaces TPad::PlaceBox).
 * The box is placed at the free position closest to the given corner of the frame
 * or (for best_corner) closest to the corner where it fits best.
 * Without such a position, the box goes on top of maps (filled bins of 2d data) and then on top of anything but the other boxes
 * (coversData set).
 * Returns the lower left corner of the box in NDC.
 */
//**************************************************************************************************
bool PlotPainter::FindFreeSpace(TPad* pad, const std::array<double_t, 4>& freeArea, double_t width, double_t height, box_placement_t placement, double_t& lowerLeftX, double_t& lowerLeftY, bool& coversData)
{
  const auto occupancy = OccupiedCells(pad);
  const int32_t nx = occupancy.nx, ny = occupancy.ny;
  coversData = false;
  if (nx <= 0 || ny <= 0) return false;
  const auto& blocked = occupancy.blocked;
  constexpr uint8_t kObject = occupancy_t::kObject | occupancy_t::kShape, kMap = occupancy_t::kMap, kBox = occupancy_t::kBox;
  const double_t padWidthPixel = PadSizePixel(pad).first;  // no structured binding: captured below
  const double_t padHeightPixel = PadSizePixel(pad).second;

  // summed area table to check a whole rectangle at once (counting the cells blocked by the given kinds)
  vector<int32_t> sum(static_cast<size_t>(nx + 1) * (ny + 1), 0);
  auto fillSum = [&](uint8_t mask) {
    for (int32_t i = 0; i < nx; ++i) {
      for (int32_t j = 0; j < ny; ++j) {
        sum[(i + 1) + static_cast<size_t>(j + 1) * (nx + 1)] = ((blocked[i + static_cast<size_t>(j) * nx] & mask) != 0) + sum[i + static_cast<size_t>(j + 1) * (nx + 1)] + sum[(i + 1) + static_cast<size_t>(j) * (nx + 1)] - sum[i + static_cast<size_t>(j) * (nx + 1)];
      }
    }
  };
  // whether a box at this position (lower left corner in NDC) overlaps with any cell occupied by drawn objects
  auto isBlocked = [&](double_t x, double_t y) {
    const int32_t i1 = std::clamp(static_cast<int32_t>(std::floor(x * nx)), 0, nx);
    const int32_t i2 = std::clamp(static_cast<int32_t>(std::ceil((x + width) * nx)), 0, nx);
    const int32_t j1 = std::clamp(static_cast<int32_t>(std::floor(y * ny)), 0, ny);
    const int32_t j2 = std::clamp(static_cast<int32_t>(std::ceil((y + height) * ny)), 0, ny);
    auto at = [&](int32_t a, int32_t b) { return sum[a + static_cast<size_t>(b) * (nx + 1)]; };
    return (at(i2, j2) - at(i1, j2) - at(i2, j1) + at(i1, j1)) != 0;
  };
  // candidate positions: both edges of the free area and all cell boundaries in between
  if (freeArea[2] - width < freeArea[0] || freeArea[3] - height < freeArea[1]) return false;
  auto candidates = [](double_t min, double_t max, int32_t nCells) {
    vector<double_t> positions{min};
    for (int32_t k = static_cast<int32_t>(std::floor(min * nCells)) + 1; k < max * nCells; ++k) {
      positions.push_back(static_cast<double_t>(k) / nCells);
    }
    if (max > min) positions.push_back(max);
    return positions;
  };
  const auto xPositions = candidates(freeArea[0], freeArea[2] - width, nx);
  const auto yPositions = candidates(freeArea[1], freeArea[3] - height, ny);

  // distance (in pixels) of the box at this position to the given corner of the free area
  auto distanceToCorner = [&](box_placement_t boxCorner, double_t x, double_t y) {
    const bool isLeft = (boxCorner == bottom_left || boxCorner == top_left);
    const bool isBottom = (boxCorner == bottom_left || boxCorner == bottom_right);
    const double_t dx = ((isLeft) ? x - freeArea[0] : freeArea[2] - (x + width)) * padWidthPixel;
    const double_t dy = ((isBottom) ? y - freeArea[1] : freeArea[3] - (y + height)) * padHeightPixel;
    return dx * dx + dy * dy;
  };
  // for best_corner the one the box gets closest to is used (in case of a tie in this order of preference)
  const vector<box_placement_t> corners = (placement == best_corner) ? vector<box_placement_t>{top_left, top_right, bottom_right, bottom_left} : vector<box_placement_t>{placement};
  bool found = false;
  double_t minDistance{};
  size_t minRank{};  // position of the corner in the order of preference
  auto search = [&]() {
    for (const double_t x : xPositions) {
      for (const double_t y : yPositions) {
        if (isBlocked(x, y)) continue;
        for (size_t rank = 0; rank < corners.size(); ++rank) {
          const double_t distance = distanceToCorner(corners[rank], x, y);
          if (found && (distance > minDistance || (distance == minDistance && rank >= minRank))) continue;
          found = true;
          minDistance = distance;
          minRank = rank;
          lowerLeftX = x;
          lowerLeftY = y;
        }
      }
    }
  };
  const bool hasMaps = std::any_of(blocked.begin(), blocked.end(), [](uint8_t cell) { return cell & kMap; });
  fillSum(kObject | kMap | kBox);
  search();
  if (!found && hasMaps) {
    // a map filling the frame: on top of it, avoiding only the other objects
    fillSum(kObject | kBox);
    search();
  }
  if (!found) {
    // no room beside the data: on top of it, avoiding only the other boxes
    fillSum(kBox);
    search();
    coversData = found;
  }
  return found;
}

//**************************************************************************************************
/**
 * A copy of an input as the type it is drawn as, or its projection or profile (projInfo); the ranges stored with it are dropped
 * unless keepStoredRanges. None for an input of another type or a projection that fails (reported).
 */
//**************************************************************************************************
optional<data_ptr_t> PlotPainter::GetDataClone(TObject* obj, const optional<Plot::Pad::Data::proj_info_t>& projInfo, bool keepStoredRanges)
{
  if (obj) {
    bool addDirStatus = TH1::AddDirectoryStatus();
    TH1::AddDirectory(false);
    auto addDirGuard = make_scope_guard([addDirStatus]() { TH1::AddDirectory(addDirStatus); });

    if (projInfo) {
      string name = obj->GetName();
      name += projInfo->GetNameSuffix();
      auto returnPointer = GetProjection(obj, *projInfo);
      if (returnPointer &&
          std::visit([](auto&& ptr) { return ptr != nullptr; }, *returnPointer)) {
        std::visit([&name](auto&& ptr) { ptr->SetName(name.data()); ptr->SetBit(kCanDelete); }, *returnPointer);
        // the axis titles of the input, for the <projection> and <selection> placeholders of the projection
        vector<string> axisTitles;
        if (obj->InheritsFrom(THnBase::Class())) {
          auto* histPtr = static_cast<THnBase*>(obj);
          for (int32_t i = 0; i < histPtr->GetNdimensions(); ++i)
            axisTitles.emplace_back(histPtr->GetAxis(i)->GetTitle());
        } else if (obj->InheritsFrom(TH1::Class())) {
          auto* histPtr = static_cast<TH1*>(obj);
          for (TAxis* axis : {histPtr->GetXaxis(), histPtr->GetYaxis(), histPtr->GetZaxis()})
            axisTitles.emplace_back(axis->GetTitle());
        }
        mProjectionAxisTitles[std::visit([](auto&& ptr) -> const TObject* { return ptr; }, *returnPointer)] = std::move(axisTitles);
        return returnPointer;
      } else {
        logger::error("Projection failed for {}.", obj->GetName());
      }
    } else {
      // TProfile2D is TH2, TH2 is TH1, TH3 is TH1, TProfile is TH1, TF3 is TF2, TF2 is TF1
      if (auto returnPointer = GetDataClone<TProfile2D, TH2, TH3, TProfile, TH1, TGraph2D, TGraph, TF3, TF2, TF1, TEfficiency>(obj)) {
        std::visit([](auto&& ptr) { ptr->SetBit(kCanDelete); }, *returnPointer);
        // axis ranges, minimum and maximum stored with the input: except for a frame, the plot definition alone sets what is drawn
        // (SetRangeX etc.); a discarded range is visible in the plot, since the data is drawn beyond it
        if (!keepStoredRanges) {
          std::visit(
            [](auto* ptr) {
              using T = std::remove_pointer_t<decltype(ptr)>;
              if constexpr (std::is_base_of_v<TH1, T>) {
                ptr->GetXaxis()->SetRange();  // SetRange(1, nBins) would leave kAxisRange set
                if (ptr->GetDimension() > 1) ptr->GetYaxis()->SetRange();
                if (ptr->GetDimension() > 2) ptr->GetZaxis()->SetRange();
                ptr->SetMinimum();
                ptr->SetMaximum();
              } else if constexpr (std::is_base_of_v<TGraph, T>) {
                // the axis histogram of a graph is stored with it once it was drawn or got axis titles (its limits are recomputed when the graph is drawn);
                // made here from points that are not finite (removed later), ROOT reports its infinite axis limits
                if (ptr->GetN() > 0) {
                  auto quiet = ignore_root_messages_below(kFatal);
                  ptr->GetHistogram()->GetXaxis()->SetRange();
                }
                ptr->SetMinimum();
                ptr->SetMaximum();
              } else if constexpr (std::is_base_of_v<TGraph2D, T>) {
                // TGraph2D::SetMinimum/SetMaximum interpolate the points into the histogram of the graph: only for a stored range
                if (ptr->GetMinimum() != -1111. || ptr->GetMaximum() != -1111.) {
                  ptr->SetMinimum();
                  ptr->SetMaximum();
                }
              } else if constexpr (std::is_base_of_v<TF1, T>) {
                ptr->SetMinimum();
                ptr->SetMaximum();
              }
            },
            *returnPointer);
        }
        return returnPointer;
      } else if (obj->InheritsFrom(THnBase::Class())) {
        logger::error("Input data {} is an n-dimensional histogram ({}): it is drawn through Project or Profile onto one to three of its axes.", obj->GetName(), obj->ClassName());
      } else if (obj->InheritsFrom(TEfficiency::Class())) {
        logger::error("Input data {} is an efficiency of three dimensions: efficiencies are drawn in one or two.", obj->GetName());
      } else {
        logger::error("Input data {} is of unsupported type {}.", obj->GetName(), obj->ClassName());
      }
    }
  }
  return nullopt;
}

//**************************************************************************************************
/**
 * A copy of an input of type T (a TEfficiency: the graph or histogram it makes), none if it is not one; with several types,
 * that of the first type the input is one of (derived types first).
 */
//**************************************************************************************************
template <typename T>
optional<data_ptr_t> PlotPainter::GetDataClone(TObject* obj)
{
  if (obj && obj->InheritsFrom(T::Class())) {
    if constexpr (std::is_same_v<T, TEfficiency>) {
      auto teff = static_cast<TEfficiency*>(obj);
      const int32_t dim = teff->GetDimension();
      // a TEfficiency carries ROOT's fill defaults (colour 19, style 1001; TH1 and TGraph start with colour 0) and copies them to the created object:
      // they are not a fill set by the user, so the default drawing rule must not take them as one (points, not an area, with SetKeepInputStyle())
      // the created object is named by ROOT (eff_graph, eff_histo): it is drawn under the name of the input
      auto dropDefaultFill = [&](auto* created) {
        if (created->GetFillColor() == 19 && created->GetFillStyle() == 1001) created->SetFillStyle(0);
        created->SetName(teff->GetName());
        return created;
      };
      if (dim == 1) {
        return static_cast<TGraph*>(dropDefaultFill(teff->CreateGraph()));
      } else if (dim == 2) {
        return static_cast<TH2*>(dropDefaultFill(teff->CreateHistogram()));
      }
    } else {
      return static_cast<T*>(obj->Clone());
    }
  }
  return nullopt;
}

template <typename T, typename Next, typename... Rest>
optional<data_ptr_t> PlotPainter::GetDataClone(TObject* obj)
{
  if (auto returnPointer = GetDataClone<T>(obj)) return returnPointer;
  return GetDataClone<Next, Rest...>(obj);
}

//**************************************************************************************************
/**
 * The projection or profile of a histogram (also THn, THnSparse) onto one to three of its axes, within the ranges of projInfo
 * (the ranges stored with the input are not applied, and are restored afterwards). None if it cannot be made (reported).
 */
//**************************************************************************************************
optional<data_ptr_t> PlotPainter::GetProjection(TObject* obj, Plot::Pad::Data::proj_info_t projInfo)
{
  const bool isProfile = projInfo.isProfile && *projInfo.isProfile;
  // the result keeps one to three axes (a profile one or two: TH2 and TH3 have no profile onto three axes)
  if (projInfo.dims.size() == 0 || projInfo.dims.size() > (isProfile ? 2u : 3u)) {
    logger::error("Cannot {} {} onto {}: {}.", (isProfile) ? "profile" : "project", obj->GetName(), fmt::format("{} {}", projInfo.dims.size(), (projInfo.dims.size() == 1) ? "axis" : "axes"),
                  (isProfile) ? "a profile keeps one or two axes" : "a projection keeps one to three axes");
    return nullopt;
  }
  int32_t nDims{};
  if (obj->InheritsFrom(THnBase::Class())) {
    nDims = static_cast<THnBase*>(obj)->GetNdimensions();
  } else if (obj->InheritsFrom(TH1::Class())) {
    nDims = static_cast<TH1*>(obj)->GetDimension();
  } else {
    logger::error("Cannot do {} for type {} ({}).", (isProfile) ? "profiles" : "projections", obj->ClassName(), obj->GetName());
    return nullopt;
  }
  for (auto dim : projInfo.dims) {
    if (dim >= nDims) {
      logger::error("Cannot project {} onto dimension {}: it only has {}.", obj->GetName(), dim, plural(nDims, "dimension"));
      return nullopt;
    }
  }
  for (size_t i = 0; i < projInfo.dims.size(); ++i) {
    if (std::find(projInfo.dims.begin() + i + 1, projInfo.dims.end(), projInfo.dims[i]) != projInfo.dims.end()) {
      logger::error("Cannot project {} onto the same dimension twice.", obj->GetName());
      return nullopt;
    }
  }
  const bool isTHn = obj->InheritsFrom(THnBase::Class());
  if (!isTHn && nDims > 1 && static_cast<int32_t>(projInfo.dims.size()) == nDims) {
    logger::error("Cannot {} {} onto {} axes: it is a {}d histogram (draw it without {}).", (isProfile) ? "profile" : "project", obj->GetName(), (nDims == 3) ? "three" : "two", nDims,
                  (isProfile) ? "Profile" : "Project");
    return nullopt;
  }
  for (const auto& range : projInfo.ranges) {
    if (std::get<0>(range) >= nDims) {
      logger::error("Cannot restrict axis {} of {}: it only has {}.", std::get<0>(range), obj->GetName(), plural(nDims, "dimension"));
      return nullopt;
    }
  }
  // the axis a profile averages: the named one, or else the only axis besides the kept ones (TH2 and TH3 profile it themselves below)
  std::optional<uint8_t> averagedAxis = projInfo.averagedAxis;
  const bool isInputProfile = obj->InheritsFrom(TProfile2D::Class()) || obj->InheritsFrom(TProfile3D::Class());
  if (isProfile && averagedAxis && isInputProfile) {
    logger::error("Cannot average axis {} of {}: it is a profile already, Profile(dims) gives the mean of its values.", *averagedAxis, obj->GetName());
    return nullopt;
  }
  if (isProfile && averagedAxis && *averagedAxis >= nDims) {
    logger::error("Cannot average axis {} of {}: it only has {}.", *averagedAxis, obj->GetName(), plural(nDims, "dimension"));
    return nullopt;
  }
  if (isProfile && !averagedAxis && isTHn) {
    const int32_t nLeft = nDims - static_cast<int32_t>(projInfo.dims.size());
    if (nLeft != 1) {
      logger::error((nLeft == 0) ? "Cannot profile {} along all of its axes: none is left to average." : "Cannot profile {}: {} axes besides the kept ones are left, name the one to average with Profile(averagedAxis, dims).",
                    obj->GetName(), nLeft);
      return nullopt;
    }
    for (uint8_t axis = 0; !averagedAxis; ++axis) {
      if (std::find(projInfo.dims.begin(), projInfo.dims.end(), axis) == projInfo.dims.end()) averagedAxis = axis;
    }
  }
  // the ranges of the projection are set on the input itself (read once for all plots): its own ranges are restored afterwards
  vector<TAxis*> axes;
  if (isTHn) {
    auto* histPtr = static_cast<THnBase*>(obj);
    for (int32_t i = 0; i < histPtr->GetNdimensions(); ++i)
      axes.push_back(histPtr->GetAxis(i));
  } else {
    auto* histPtr = static_cast<TH1*>(obj);
    for (int16_t i = 0; i < histPtr->GetDimension(); ++i)
      axes.push_back(GetAxis(histPtr, i));
  }
  // a range stored with the input is not applied (as for drawn data, the definition sets the ranges): it is visible in the result
  // for an axis that is kept, but not for one that is integrated out, so that case is reported
  vector<std::pair<int32_t, int32_t>> storedRanges;  // (first, last) bin; (0, 0) for none
  for (size_t i = 0; i < axes.size(); ++i) {
    TAxis* axis = axes[i];
    const bool hasRange = axis->TestBit(TAxis::kAxisRange);
    storedRanges.emplace_back((hasRange) ? std::make_pair(axis->GetFirst(), axis->GetLast()) : std::make_pair(0, 0));
    if (!hasRange) continue;
    const bool isRestricted = axis->GetFirst() > 1 || axis->GetLast() < axis->GetNbins();
    const bool isKept = std::find(projInfo.dims.begin(), projInfo.dims.end(), i) != projInfo.dims.end();
    // ProjectX() etc. without arguments pass (0, -1), ROOT's "all bins": only a range with start <= end is set by the definition
    const bool isSetByDefinition = std::any_of(projInfo.ranges.begin(), projInfo.ranges.end(), [i](const auto& range) { return std::get<0>(range) == i && std::get<1>(range) <= std::get<2>(range); });
    // reported once per plot (the frame of a pad is a second copy of its data)
    if (isRestricted && !isKept && !isSetByDefinition && mReportedStoredRanges.emplace(obj, i).second) {
      logger::warning("The range [{:g}, {:g}] stored on axis {} of {} is not applied to its {}: set it in the plot definition if wanted.", axis->GetBinLowEdge(axis->GetFirst()), axis->GetBinUpEdge(axis->GetLast()), i,
                      obj->GetName(), (isProfile) ? "profile" : "projection");
    }
    axis->SetRange();
  }
  auto rangeGuard = make_scope_guard([&axes, &storedRanges]() {
    for (size_t i = 0; i < axes.size(); ++i) {
      if (storedRanges[i].first == 0 && storedRanges[i].second == 0) {
        axes[i]->SetRange();
      } else {
        axes[i]->SetRange(storedRanges[i].first, storedRanges[i].second);
      }
    }
  });
  // in user coordinates the bins are selected as in TAxis::SetRangeUser: a bin is included if the range overlaps it,
  // so an end on a bin edge does not include the neighbouring bin (FindFixBin, since FindBin would extend an extendable axis);
  // "on a bin edge" with a tolerance, since ROOT computes the edges of fixed bins (e.g. 3 * 0.1 = 0.30000000000000004)
  const bool isUserCoord = projInfo.isUserCoord && *projInfo.isUserCoord;
  // bin numbers follow ROOT (e.g. 0, -1 for the whole axis); a range in axis units outside of the axis or reversed would make ROOT
  // reset it to the whole axis: the data is then left out
  auto setRange = [isUserCoord, obj](TAxis* axis, double_t start, double_t end) {
    if (!isUserCoord) {
      axis->SetRange(static_cast<int32_t>(start), static_cast<int32_t>(end));
      return true;
    }
    constexpr double_t relTol = 1e-9;
    int32_t first = axis->FindFixBin(start);
    int32_t last = axis->FindFixBin(end);
    if (axis->GetBinUpEdge(first) - relTol * axis->GetBinWidth(first) <= start) ++first;
    if (axis->GetBinLowEdge(last) + relTol * axis->GetBinWidth(last) >= end && last > first) --last;  // a range of zero width keeps the bin containing it
    if (first > last || last < 1 || first > axis->GetNbins()) {
      // the projection fails, and with it the plot (as for missing data)
      logger::error("The projection range [{}, {}] of {} selects no bins of an axis with {} bins from {} to {}.", start, end, obj->GetName(),
                    axis->GetNbins(), axis->GetXmin(), axis->GetXmax());
      return false;
    }
    axis->SetRange(first, last);
    return true;
  };

  // TProfile2D::ProfileX/ProfileY and TProfile3D::Project3DProfile give a result without axis titles (ROOT bug 67): those of the input
  auto withTitles = [&axes, &projInfo](auto* result) {
    result->GetXaxis()->SetTitle(axes[projInfo.dims[0]]->GetTitle());
    if (projInfo.dims.size() == 2) result->GetYaxis()->SetTitle(axes[projInfo.dims[1]]->GetTitle());
    return result;
  };
  // a profile ROOT cannot make directly (none of a THn, none of a TH3 onto one axis): the projection onto the kept axes and the averaged one
  // (last, without its range), profiled as a TH2 or TH3 with the range of the averaged axis, so flows and ranges are those of TH2 and TH3
  if (isProfile && averagedAxis && (isTHn || (obj->InheritsFrom(TH3::Class()) && projInfo.dims.size() == 1))) {
    vector<std::tuple<uint8_t, double_t, double_t>> averagedRanges;
    for (const auto& rangeTuple : projInfo.ranges) {
      const uint8_t rangeDim = std::get<0>(rangeTuple);
      if (rangeDim == *averagedAxis) {
        averagedRanges.push_back(rangeTuple);
      } else if (!setRange(axes[rangeDim], std::get<1>(rangeTuple), std::get<2>(rangeTuple))) {
        return nullopt;
      }
    }
    std::unique_ptr<TH1> projected;
    if (isTHn) {
      auto* histPtr = static_cast<THnBase*>(obj);
      if (projInfo.dims.size() == 1) {
        projected.reset(histPtr->Projection(*averagedAxis, projInfo.dims[0]));  // ROOT's order: y first
      } else {
        projected.reset(histPtr->Projection(projInfo.dims[0], projInfo.dims[1], *averagedAxis));
      }
    } else {
      projected.reset(static_cast<TH3*>(obj)->Project3D((GetAxisStr(*averagedAxis) + GetAxisStr(projInfo.dims[0])).data()));
    }
    projected->SetDirectory(nullptr);
    TAxis* averaged = GetAxis(projected.get(), static_cast<int16_t>(projInfo.dims.size()));
    for (const auto& rangeTuple : averagedRanges) {
      if (!setRange(averaged, std::get<1>(rangeTuple), std::get<2>(rangeTuple))) return nullopt;
    }
    if (projInfo.dims.size() == 1) return static_cast<TH2*>(projected.get())->ProfileX("_px");
    return static_cast<TH3*>(projected.get())->Project3DProfile("yx");
  }

  if (isTHn && !isProfile) {
    THnBase* histPtr = static_cast<THnBase*>(obj);
    for (const auto& [rangeDim, start, end] : projInfo.ranges) {
      if (!setRange(histPtr->GetAxis(rangeDim), start, end)) return nullopt;
    }
    if (projInfo.dims.size() == 3) {
      return histPtr->Projection(projInfo.dims[0], projInfo.dims[1], projInfo.dims[2]);
    } else if (projInfo.dims.size() == 2) {
      return histPtr->Projection(projInfo.dims[1], projInfo.dims[0]);  // ROOT's order: y first
    } else if (projInfo.dims.size() == 1) {
      return histPtr->Projection(projInfo.dims[0]);
    }
  } else if (obj->InheritsFrom(TH3::Class())) {
    TH3* histPtr = static_cast<TH3*>(obj);
    for (const auto& [rangeDim, start, end] : projInfo.ranges) {
      if (!setRange(GetAxis(histPtr, rangeDim), start, end)) return nullopt;
    }
    if (auto* profile = dynamic_cast<TProfile3D*>(histPtr)) {
      // a projection of a profile is the profile of the merged bins (TH3::Project3D would add up their means); Profile alike
      const string target = GetAxisStr(projInfo.dims[0]);
      if (projInfo.dims.size() == 2) return withTitles(profile->Project3DProfile((GetAxisStr(projInfo.dims[1]) + target).data()));
      const string other = (projInfo.dims[0] == 0) ? "y" : "x";
      std::unique_ptr<TProfile2D> merged(profile->Project3DProfile((other + target).data()));  // target horizontal
      merged->SetDirectory(nullptr);
      return withTitles(merged->ProfileX(("_p" + target).data()));
    }
    if (projInfo.dims.size() == 2) {  // ROOT's order: y first
      if (isProfile) {
        return histPtr->Project3DProfile((GetAxisStr(projInfo.dims[1]) + GetAxisStr(projInfo.dims[0])).data());
      } else {
        return static_cast<TH2*>(histPtr->Project3D((GetAxisStr(projInfo.dims[1]) + GetAxisStr(projInfo.dims[0])).data()));
      }
    } else if (projInfo.dims.size() == 1) {
      if (isProfile) {  // Project3D would give the counts; the mean of which of the other two axes is not defined
        logger::error("Cannot profile 3d histogram {} onto one axis without the axis to average: name it with Profile(averagedAxis, dims), or give two axes (the mean of the third).", obj->GetName());
        return nullopt;
      }
      return histPtr->Project3D(GetAxisStr(projInfo.dims[0]).data());
    }
  } else if (obj->InheritsFrom(TH2Poly::Class())) {
    // its bins are polygons, not cells along the axes: the projections of TH2 would give its empty cell array
    logger::error("Cannot do {} of TH2Poly {}: its bins are polygons, not rows and columns along the axes.", (isProfile) ? "profiles" : "projections", obj->GetName());
    return nullopt;
  } else if (obj->InheritsFrom(TH2::Class())) {
    TH2* histPtr = static_cast<TH2*>(obj);
    for (const auto& [rangeDim, start, end] : projInfo.ranges) {
      if (!setRange(GetAxis(histPtr, rangeDim), start, end)) return nullopt;
    }
    // one axis kept (two are refused above)
    if (auto* profile = dynamic_cast<TProfile2D*>(histPtr)) {
      // a projection of a profile is the profile of the merged bins (TH2::ProjectionX would add up their means); Profile alike
      return withTitles((projInfo.dims[0] == 0) ? profile->ProfileX("_px") : profile->ProfileY("_py"));
    }
    if (isProfile) {
      if (projInfo.dims[0] == 0) return histPtr->ProfileX("_px");
      return histPtr->ProfileY("_py");
    }
    if (projInfo.dims[0] == 0) return histPtr->ProjectionX("_px");
    return histPtr->ProjectionY("_py");
  } else {
    logger::error("Cannot do {} for type {} ({}).", (isProfile) ? "profiles" : "projections", obj->ClassName(), obj->GetName());
  }
  return nullopt;
}

//**************************************************************************************************
/**
 * Axis i (0, 1, 2: x, y, z) of a histogram, and the letter ROOT names it by in the options of projections.
 */
//**************************************************************************************************
template <typename T>
TAxis* PlotPainter::GetAxis(T* histPtr, int16_t i)
{
  switch (i) {
    case 0:
      return histPtr->GetXaxis();
    case 1:
      return histPtr->GetYaxis();
    case 2:
      return histPtr->GetZaxis();
    default:
      return nullptr;
  }
}

string PlotPainter::GetAxisStr(int16_t i)
{
  switch (i) {
    case 0:
      return "x";
    case 1:
      return "y";
    case 2:
      return "z";
    default:
      return "";
  }
}

//**************************************************************************************************
/**
 * Divides the numerator by the denominator in place, a graph or function denominator interpolated (evaluated) at the x values
 * of the numerator, with gaussian (or binomial) error propagation. Returns false if the division is not possible (reported).
 */
//**************************************************************************************************
bool PlotPainter::Divide(TGraph* numerator, TGraph* denominator, bool binomialErrors, bool verbose, const TH1* denominatorBins)
{
  // the empty bins of a histogram denominator (no content and no error, also those that held NaN) have no value: interpolated, they are
  // no knots (a knot at zero made the ratio swing around it), and the points of the numerator inside them are left out
  vector<bool> inEmptyBin;
  if (denominatorBins) {
    const TAxis* axis = denominatorBins->GetXaxis();
    auto isEmpty = [&](int32_t bin) { return bin >= 1 && bin <= axis->GetNbins() && !denominatorBins->GetBinContent(bin) && !denominatorBins->GetBinError(bin); };
    for (int32_t i = 0; i < numerator->GetN(); ++i)
      inEmptyBin.push_back(isEmpty(axis->FindFixBin(numerator->GetX()[i])));
  }
  int32_t numN = numerator->GetN();
  double_t* numX = numerator->GetX();
  double_t* numY = numerator->GetY();
  double_t* numEy = numerator->GetEY();
  // asymmetric errors through TGraph's virtual getters (TGraphAsymmErrors, TGraphBentErrors; null for the others)
  double_t* numEyLow = numerator->GetEYlow();
  double_t* numEyHigh = numerator->GetEYhigh();
  int32_t denomN = denominator->GetN();
  double_t* denomX = denominator->GetX();
  double_t* denomY = denominator->GetY();
  double_t* denomEy = denominator->GetEY();
  double_t* denomEyLow = denominator->GetEYlow();
  double_t* denomEyHigh = denominator->GetEYhigh();
  auto multiErrors = MultiErrorSums(numerator);
  auto* bent = dynamic_cast<TGraphBentErrors*>(numerator);

  // the denominator is interpolated only where the graphs have different x values
  bool doInterpol = (numN > denomN);
  for (int32_t i = 0; !doInterpol && i < numN; ++i) {
    doInterpol = (numX[i] != denomX[i]);
  }
  // at the same x values the errors of the denominator take the kind of the numerator's, as the interpolated ones do
  // (symmetric: the root mean square of the lower and upper error)
  vector<double_t> mappedEy, mappedEyLow, mappedEyHigh;
  if (!doInterpol && numEy && !denomEy && denomEyLow && denomEyHigh) {
    for (int32_t i = 0; i < numN; ++i)
      mappedEy.push_back(std::sqrt(0.5 * (std::pow(denomEyLow[i], 2) + std::pow(denomEyHigh[i], 2))));
    denomEy = mappedEy.data();
    denomEyLow = denomEyHigh = nullptr;
  } else if (!doInterpol && numEyLow && numEyHigh && denomEy && !(denomEyLow && denomEyHigh)) {
    mappedEyLow.assign(denomEy, denomEy + numN);
    mappedEyHigh = mappedEyLow;
    denomEyLow = mappedEyLow.data();
    denomEyHigh = mappedEyHigh.data();
    denomEy = nullptr;
  }

  std::unique_ptr<TGraph> filledBins;
  std::unique_ptr<TGraph> sortedDenom;
  vector<double_t> interpY, interpEy, interpEyLow, interpEyHigh;  // the denominator interpolated at the x values of the numerator
  if (doInterpol) {
    if (denominatorBins) {
      auto* filled = new TGraphErrors();
      filledBins.reset(filled);
      filled->SetName(denominator->GetName());  // used in messages
      for (int32_t i = 0; i < denomN; ++i) {
        if (!denomY[i] && !(denominator->GetErrorY(i) > 0.)) continue;
        const int32_t n = filled->GetN();
        filled->SetPoint(n, denomX[i], denomY[i]);
        filled->SetPointError(n, denominator->GetErrorX(i), denominator->GetErrorY(i));
      }
      if (!filled->GetN()) {
        if (verbose && numN) logger::warning("{} is zero at every point of {}: the ratio has no values.", denominator->GetName(), numerator->GetName());
        RemoveGraphPoints(numerator, [](int32_t) { return true; });
        return true;
      }
      denominator = filled;
      denomN = filled->GetN();
      denomX = filled->GetX();
      denomY = filled->GetY();
      denomEy = filled->GetEY();
      denomEyLow = filled->GetEYlow();
      denomEyHigh = filled->GetEYhigh();
    }
    if (denomN < 2) {
      logger::error("Cannot interpolate {} for the division: it has {}, at least 2 are needed.", denominator->GetName(), plural(denomN, (denominatorBins) ? "filled bin" : "point"));
      return false;
    }
    // spline interpolation requires sorted values
    if (!denominator->TestBit(TGraph::kIsSortedX)) {
      sortedDenom.reset(static_cast<TGraph*>(denominator->Clone(denominator->GetName())));  // keeps the name for messages
      denominator = sortedDenom.get();
      SortGraph(denominator);
      denomX = denominator->GetX();
      denomY = denominator->GetY();
      denomEy = denominator->GetEY();
      denomEyLow = denominator->GetEYlow();
      denomEyHigh = denominator->GetEYhigh();
    }
    // a spline needs strictly increasing x: with a repeated x (steps, bands) every interpolated value is NaN and the ratio empty
    for (int32_t i = 1; i < denomN; ++i) {
      if (denomX[i] == denomX[i - 1]) {
        logger::error("Cannot divide {} by graph {}: it has two points at x = {}, so it cannot be interpolated at the x values of {}.", numerator->GetName(), denominator->GetName(), denomX[i], numerator->GetName());
        return false;
      }
    }

    // create splines for values and error envelope of denominator
    vector<double_t> denomShiftLow(denomN);
    vector<double_t> denomShiftHigh(denomN);
    bool errorlessDenom = false;
    for (int32_t i = 0; i < denomN; ++i) {
      if (denomEy) {
        denomShiftLow[i] = denomY[i] - denomEy[i];
        denomShiftHigh[i] = denomY[i] + denomEy[i];
      } else if (denomEyLow && denomEyHigh) {
        denomShiftLow[i] = denomY[i] - denomEyLow[i];
        denomShiftHigh[i] = denomY[i] + denomEyHigh[i];
      } else {
        errorlessDenom = true;
        break;
      }
    }
    TSpline3 denomSpline("denomSpline", denominator);
    optional<TSpline3> denomSplineLow;
    optional<TSpline3> denomSplineHigh;
    if (!errorlessDenom) {
      denomSplineLow.emplace("denomSplineLow", denomX, denomShiftLow.data(), denomN);
      denomSplineHigh.emplace("denomSplineHigh", denomX, denomShiftHigh.data(), denomN);
    }

    // the values and errors of the denominator are from here on the interpolated ones, the errors of the kind the numerator has
    interpY.resize(numN);
    denomY = interpY.data();
    denomEy = denomEyLow = denomEyHigh = nullptr;
    if (!errorlessDenom) {
      if (numEy) {
        interpEy.resize(numN);
        denomEy = interpEy.data();
      } else if (numEyLow && numEyHigh) {
        interpEyLow.resize(numN);
        interpEyHigh.resize(numN);
        denomEyLow = interpEyLow.data();
        denomEyHigh = interpEyHigh.data();
      }
    }
    // outside the denominator's range the spline extrapolates: warn with the distance, so the user can judge if that is reasonable
    const double_t xMin = denomX[0] - std::max(0., denominator->GetErrorXlow(0));
    const double_t xMax = denomX[denomN - 1] + std::max(0., denominator->GetErrorXhigh(denomN - 1));
    int32_t nOutside = 0;
    double_t maxDistance = 0.;
    for (int32_t i = 0; i < numN; ++i) {
      if (const double_t distance = std::max(xMin - numX[i], numX[i] - xMax); distance > 0. && !(denominatorBins && inEmptyBin[i])) {
        ++nOutside;
        maxDistance = std::max(maxDistance, distance);
      }
      denomY[i] = denomSpline.Eval(numX[i]);
      if (denomEy) {
        denomEy[i] = std::sqrt(0.5 * (std::pow(denomY[i] - denomSplineLow->Eval(numX[i]), 2) + std::pow(denomSplineHigh->Eval(numX[i]) - denomY[i], 2)));
      } else if (denomEyLow && denomEyHigh) {
        denomEyLow[i] = std::abs(denomY[i] - denomSplineLow->Eval(numX[i]));
        denomEyHigh[i] = std::abs(denomSplineHigh->Eval(numX[i]) - denomY[i]);
      }
    }
    if (nOutside) {
      if (verbose) logger::warning("{} of {} points of {} are outside the range [{}, {}] of {} (up to {} beyond); the denominator is extrapolated there.", nOutside, numN, numerator->GetName(), xMin, xMax, denominator->GetName(), maxDistance);
    }
    // the cubic spline can overshoot between steep points: a denominator of one sign interpolated to zero or the other sign
    const double_t* knotY = denominator->GetY();
    const bool allPositive = std::all_of(knotY, knotY + denomN, [](double_t y) { return y > 0.; });
    const bool allNegative = !allPositive && std::all_of(knotY, knotY + denomN, [](double_t y) { return y < 0.; });
    if (verbose && (allPositive || allNegative)) {
      int32_t nFlipped{};
      for (int32_t i = 0; i < numN; ++i) {
        if (!(denominatorBins && inEmptyBin[i]) && ((allPositive) ? denomY[i] <= 0. : denomY[i] >= 0.)) ++nFlipped;
      }
      if (nFlipped) {
        logger::warning("The interpolation of {} for {} of {} points of {} has the wrong sign (the spline overshoots): the ratio there is not meaningful.",
                        denominator->GetName(), nFlipped, numN, numerator->GetName());
      }
    }
  }

  // compute ratio and errors
  vector<int32_t> undefined;  // points where the denominator is zero: removed, as ROOT does not draw the empty bins of TH1::Divide
  for (int32_t i = 0; i < numN; ++i) {
    if (!denomY[i] || (denominatorBins && inEmptyBin[i])) {
      undefined.push_back(i);
    } else {
      // the ratio decreases with the denominator if numerator and denominator have the same sign: the lower error of the numerator
      // then goes with the upper error of the denominator (before the swap for a negative denominator below), else with the lower one
      const bool sameSign = (numY[i] > 0.) == (denomY[i] > 0.);
      double_t* denomForLow = (sameSign) ? denomEyHigh : denomEyLow;
      double_t* denomForHigh = (sameSign) ? denomEyLow : denomEyHigh;
      for (auto [errNum, errDenom] : vector<tuple<double_t*, double_t*>>{{numEy, denomEy}, {numEyLow, denomForLow}, {numEyHigh, denomForHigh}}) {
        if (errNum) {
          double_t denomError = (errDenom) ? errDenom[i] : 0.;
          if (binomialErrors) {
            // binomial error propagation (as implemented in root)
            errNum[i] = (numY[i] == denomY[i]) ? 0. : std::sqrt(std::abs(((1. - 2. * numY[i] / denomY[i]) * std::pow(errNum[i], 2) + std::pow(numY[i], 2) * std::pow(denomError, 2) / std::pow(denomY[i], 2)) / std::pow(denomY[i], 2)));
          } else {
            // gaussian error propagation
            errNum[i] = std::sqrt(std::pow(errNum[i] / denomY[i], 2) + std::pow(denomError * numY[i] / std::pow(denomY[i], 2), 2));
          }
        }
      }
      numY[i] = numY[i] / denomY[i];
      if (bent) ScaleBentDisplacements(bent, 1, i, 1. / denomY[i]);
      if (denomY[i] < 0. && numEyLow && numEyHigh) {
        std::swap(numEyLow[i], numEyHigh[i]);  // a negative denominator turns the ratio upside down
        SwapMultiErrors(numerator, multiErrors, i);
      }
    }
  }
  ScaleMultiErrors(numerator, multiErrors);
  if (verbose && !undefined.empty() && static_cast<int32_t>(undefined.size()) == numN) {
    logger::warning("{} is zero at every point of {}: the ratio has no values.", denominator->GetName(), numerator->GetName());
  }
  RemoveGraphPoints(numerator, [&undefined](int32_t i) { return std::binary_search(undefined.begin(), undefined.end(), i); });
  return true;
}

bool PlotPainter::Divide(TH1* numerator, TGraph* denominator, bool binomialErrors, bool verbose, const TH1* denominatorBins)
{
  if (numerator->GetDimension() != 1) {
    logger::error("Cannot divide {} by graph {}: only a 1d histogram can be divided by a graph.", numerator->GetName(), denominator->GetName());
    return false;
  }
  if (numerator->GetXaxis()->IsAlphanumeric()) {
    logger::error("Cannot divide {} by graph {}: its x axis is alphanumeric.", numerator->GetName(), denominator->GetName());
    return false;
  }
  TGraphErrors numeratorGraph(numerator);
  numeratorGraph.SetName(numerator->GetName());  // used in messages
  if (!Divide(&numeratorGraph, denominator, binomialErrors, verbose, denominatorBins)) return false;
  const double_t entries = numerator->GetEntries();  // SetBinContent counts one entry per bin
  numerator->Reset();
  // by position: the points of bins with a zero denominator were removed, those bins stay empty
  for (int32_t i = 0; i < numeratorGraph.GetN(); ++i) {
    const int32_t bin = numerator->FindFixBin(numeratorGraph.GetX()[i]);
    numerator->SetBinContent(bin, numeratorGraph.GetY()[i]);
    numerator->SetBinError(bin, numeratorGraph.GetEY()[i]);
  }
  numerator->SetEntries(entries);
  return true;
}

bool PlotPainter::Divide(TGraph* numerator, TH1* denominator, bool binomialErrors, bool verbose)
{
  if (denominator->GetDimension() != 1) {
    logger::error("Cannot divide graph {} by {}: only a 1d histogram can divide a graph.", numerator->GetName(), denominator->GetName());
    return false;
  }
  if (denominator->GetXaxis()->IsAlphanumeric()) {
    logger::error("Cannot divide graph {} by {}: the x axis of {} is alphanumeric.", numerator->GetName(), denominator->GetName(), denominator->GetName());
    return false;
  }
  TGraphErrors denominatorGraph(denominator);
  denominatorGraph.SetName(denominator->GetName());  // used in messages
  return Divide(numerator, &denominatorGraph, binomialErrors, verbose, denominator);
}

bool PlotPainter::Divide(TH1* numerator, TH1* denominator, bool binomialErrors, bool verbose)
{
  bool empty{verbose};  // said once: the division by a graph below would also say that the denominator is zero everywhere
  for (int32_t bin = 0; empty && bin < denominator->GetNcells(); ++bin) {
    empty = !denominator->GetBinContent(bin);
  }
  if (empty) logger::warning("{} is empty: the ratio {} has no values.", denominator->GetName(), numerator->GetName());
  // edges are compared with the tolerance of ROOT's own consistency check in TH1::Divide (TH1::CheckBinLimits)
  auto sameAxisBinning = [](TAxis* a, TAxis* b) -> bool {
    if (a->GetNbins() != b->GetNbins()) return false;
    if (a->IsAlphanumeric() || b->IsAlphanumeric()) return true;
    for (int32_t i = 1; i <= a->GetNbins() + 1; ++i) {
      if (!TMath::AreEqualAbs(a->GetBinLowEdge(i), b->GetBinLowEdge(i), a->GetBinWidth(i) * 1e-10)) return false;
    }
    return true;
  };
  if (numerator->GetDimension() != denominator->GetDimension()) {
    logger::error("Cannot divide {} ({}d) by {} ({}d): the dimensions differ.", numerator->GetName(), numerator->GetDimension(), denominator->GetName(), denominator->GetDimension());
    return false;
  }
  auto* numeratorPoly = dynamic_cast<TH2Poly*>(numerator);
  auto* denominatorPoly = dynamic_cast<TH2Poly*>(denominator);
  if (numeratorPoly || denominatorPoly) {
    // TH1::Divide pairs the cells by number: they must be the same polygons (compared by bounding box and area)
    bool samePolygons = numeratorPoly && denominatorPoly && numeratorPoly->GetNumberOfBins() == denominatorPoly->GetNumberOfBins();
    for (int32_t bin = 1; samePolygons && bin <= numeratorPoly->GetNumberOfBins(); ++bin) {
      auto* a = static_cast<TH2PolyBin*>(numeratorPoly->GetBins()->At(bin - 1));
      auto* b = static_cast<TH2PolyBin*>(denominatorPoly->GetBins()->At(bin - 1));
      const double_t tolerance = 1e-10 * std::max(a->GetXMax() - a->GetXMin(), a->GetYMax() - a->GetYMin());
      samePolygons = TMath::AreEqualAbs(a->GetXMin(), b->GetXMin(), tolerance) && TMath::AreEqualAbs(a->GetXMax(), b->GetXMax(), tolerance) &&
                     TMath::AreEqualAbs(a->GetYMin(), b->GetYMin(), tolerance) && TMath::AreEqualAbs(a->GetYMax(), b->GetYMax(), tolerance) &&
                     TMath::AreEqualRel(a->GetArea(), b->GetArea(), 1e-10);
    }
    if (!samePolygons) {
      logger::error("Cannot divide {} by {}: a TH2Poly can only be divided by a TH2Poly with the same polygons in the same order.", numerator->GetName(), denominator->GetName());
      return false;
    }
    // the polygons divided as TH1::Divide does: it ends with ResetStats, which reads past the arrays of a TH2Poly (ROOT bug)
    const double_t entries = (binomialErrors) ? denominator->GetEntries() : numerator->GetEntries();
    for (int32_t bin = 1; bin <= numeratorPoly->GetNumberOfBins(); ++bin) {
      const double_t b1 = numerator->GetBinContent(bin);
      const double_t b2 = denominator->GetBinContent(bin);
      const double_t e1sq = std::pow(numerator->GetBinError(bin), 2);
      const double_t e2sq = std::pow(denominator->GetBinError(bin), 2);
      double_t errorSq{};
      if (b2 && binomialErrors) {
        errorSq = (b1 == b2) ? 0. : std::abs(((1. - 2. * b1 / b2) * e1sq + b1 * b1 * e2sq / (b2 * b2)) / (b2 * b2));
      } else if (b2) {
        errorSq = (e1sq * b2 * b2 + e2sq * b1 * b1) / std::pow(b2, 4);
      }
      numerator->SetBinContent(bin, (b2) ? b1 / b2 : 0.);
      numerator->SetBinError(bin, std::sqrt(errorSq));
    }
    numerator->SetEntries(entries);
    return true;
  }
  bool sameBinning = sameAxisBinning(numerator->GetXaxis(), denominator->GetXaxis());
  if (numerator->GetDimension() >= 2) sameBinning = sameBinning && sameAxisBinning(numerator->GetYaxis(), denominator->GetYaxis());
  if (numerator->GetDimension() >= 3) sameBinning = sameBinning && sameAxisBinning(numerator->GetZaxis(), denominator->GetZaxis());
  if (sameBinning) {
    // labelled bins are divided by position, as ROOT does: labels in another order are not matched
    for (int32_t dim = 0; verbose && dim < numerator->GetDimension(); ++dim) {
      TAxis* a = std::array<TAxis*, 3>{numerator->GetXaxis(), numerator->GetYaxis(), numerator->GetZaxis()}[dim];
      TAxis* b = std::array<TAxis*, 3>{denominator->GetXaxis(), denominator->GetYaxis(), denominator->GetZaxis()}[dim];
      for (int32_t i = 1; a->IsAlphanumeric() && b->IsAlphanumeric() && i <= a->GetNbins(); ++i) {
        if (strcmp(a->GetBinLabel(i), b->GetBinLabel(i)) != 0) {
          logger::warning("The bin labels of {} and {} differ (bin {} of the {} axis: {} and {}): the bins are divided by position, not by label.", numerator->GetName(),
                          denominator->GetName(), i, "xyz"[dim], a->GetBinLabel(i), b->GetBinLabel(i));
          break;
        }
      }
    }
    // without stored errors TH1::Divide takes the content, not its absolute value, as squared error: a negative bin gets a NaN error
    for (TH1* operand : {numerator, denominator}) {
      if (!operand->GetSumw2N()) operand->Sumw2();
    }
    return numerator->Divide(numerator, denominator, 1., 1., (binomialErrors) ? "B" : "");
  }
  for (TAxis* axis : {numerator->GetXaxis(), numerator->GetYaxis(), numerator->GetZaxis(), denominator->GetXaxis(), denominator->GetYaxis(), denominator->GetZaxis()}) {
    if (axis && axis->IsAlphanumeric()) {
      logger::error("Cannot divide {} by {}: their binnings differ and interpolation needs numeric axes.", numerator->GetName(), denominator->GetName());
      return false;
    }
  }
  if (numerator->GetDimension() == 1 && denominator->GetDimension() == 1) {
    // counts in bins of another width give a ratio off by the ratio of the widths: hinted at where the widths of matched bins differ
    if (verbose && logger::detail::verbosity() >= logger::detail::level::hint) {
      for (int32_t bin = 1; bin <= numerator->GetNbinsX(); ++bin) {
        const int32_t matched = denominator->GetXaxis()->FindFixBin(numerator->GetXaxis()->GetBinCenter(bin));
        if (matched < 1 || matched > denominator->GetNbinsX()) continue;
        const double_t width = numerator->GetXaxis()->GetBinWidth(bin);
        if (TMath::AreEqualRel(width, denominator->GetXaxis()->GetBinWidth(matched), 1e-9)) continue;
        logger::hint("The bins of {} and {} differ in width (at {:.4g}: {:.4g} and {:.4g}): their ratio is right for densities, for counts it is off by the ratio of the widths (rebin both sides of the ratio with Both(), or divide them by the bin width with DivideBinWidth()).",
                     numerator->GetName(), denominator->GetName(), numerator->GetXaxis()->GetBinCenter(bin), width, denominator->GetXaxis()->GetBinWidth(matched));
        break;
      }
    }
    TGraphErrors denominatorGraph(denominator);
    denominatorGraph.SetName(denominator->GetName());  // used in messages
    return Divide(numerator, &denominatorGraph, binomialErrors, verbose && !empty, denominator);
  }
  logger::error("Cannot divide {} by {}: their binnings differ (interpolated division of {}d histograms is not supported).", numerator->GetName(), denominator->GetName(), numerator->GetDimension());
  return false;
}

bool PlotPainter::Divide(TH1* numerator, TF1* denominator, bool binomialErrors, bool verbose)
{
  if (denominator->GetNdim() > numerator->GetDimension()) {
    logger::error("Cannot divide {} by the higher dimensional function {}.", numerator->GetName(), denominator->GetName());
    return false;
  }
  // bins outside the range of the function are left out of the ratio, as points of graphs are: set to 0 and, along the axes, cut off the drawn range
  // (TH1::Divide would leave them as they are); the position of a bin is its centre; underflow and overflow are always left out
  if (!numerator->GetSumw2N()) numerator->Sumw2();
  // an axis with bin labels can extend: ROOT doubles its bins when the overflow bin is set, and the loop over the cells below would never end
  const uint32_t canExtend = numerator->SetCanExtend(TH1::kNoAxis);
  const double_t entries = numerator->GetEntries();
  int32_t nOutside{}, nZero{};
  auto divideBin = [&](int32_t bin, double_t* xyz, bool underOrOverflow) {
    const double_t content = numerator->GetBinContent(bin);
    const double_t error = numerator->GetBinError(bin);
    const bool inside = !underOrOverflow && denominator->IsInside(xyz);
    const double_t denom = (inside) ? denominator->EvalPar(xyz) : 0.;
    if (!inside && !underOrOverflow && content != 0.) ++nOutside;
    if (inside && !denom) ++nZero;
    numerator->SetBinContent(bin, (denom) ? content / denom : 0.);
    numerator->SetBinError(bin, (denom) ? error / std::abs(denom) : 0.);
    return inside;
  };
  if (auto* poly = dynamic_cast<TH2Poly*>(numerator)) {
    // the cells of a TH2Poly are its polygons (the centre of their bounding box); its sea bins (negative numbers) have no position
    for (TObject* obj : *poly->GetBins()) {
      auto* polyBin = static_cast<TH2PolyBin*>(obj);
      double_t xyz[3] = {0.5 * (polyBin->GetXMin() + polyBin->GetXMax()), 0.5 * (polyBin->GetYMin() + polyBin->GetYMax()), 0.};
      divideBin(polyBin->GetBinNumber(), xyz, false);
    }
  } else {
    std::array<TAxis*, 3> axes{numerator->GetXaxis(), numerator->GetYaxis(), numerator->GetZaxis()};
    std::array<int32_t, 3> firstInside{INT32_MAX, INT32_MAX, INT32_MAX}, lastInside{INT32_MIN, INT32_MIN, INT32_MIN};
    for (int32_t bin = 0; bin < numerator->GetNcells(); ++bin) {
      std::array<int32_t, 3> binXYZ{};
      numerator->GetBinXYZ(bin, binXYZ[0], binXYZ[1], binXYZ[2]);
      double_t xyz[3] = {axes[0]->GetBinCenter(binXYZ[0]), axes[1]->GetBinCenter(binXYZ[1]), axes[2]->GetBinCenter(binXYZ[2])};
      const bool underOrOverflow = numerator->IsBinUnderflow(bin) || numerator->IsBinOverflow(bin);
      if (divideBin(bin, xyz, underOrOverflow)) {
        for (size_t i = 0; i < 3; ++i) {
          firstInside[i] = std::min(firstInside[i], binXYZ[i]);
          lastInside[i] = std::max(lastInside[i], binXYZ[i]);
        }
      }
    }
    // the bins along an axis outside the range of the function are not drawn (a range of the axis set already is kept where it is narrower)
    for (int32_t i = 0; i < numerator->GetDimension() && firstInside[i] <= lastInside[i]; ++i) {
      const int32_t first = std::max(firstInside[i], axes[i]->GetFirst());
      const int32_t last = std::min(lastInside[i], axes[i]->GetLast());
      if (first != axes[i]->GetFirst() || last != axes[i]->GetLast()) axes[i]->SetRange(first, last);
    }
    numerator->ResetStats();  // not for a TH2Poly: it reads past its arrays (ROOT bug)
  }
  numerator->SetCanExtend(canExtend);
  numerator->SetEntries(entries);
  if (nOutside && verbose) {
    logger::warning("{} bins of {} lie outside the range of function {} and are left out of the ratio.", nOutside, numerator->GetName(), denominator->GetName());
  }
  if (nZero && verbose) {
    logger::warning("Function {} is zero at {} of {}: the ratio is set to zero there.", denominator->GetName(), plural(nZero, "bin"), numerator->GetName());
  }
  if (binomialErrors && verbose) {
    logger::warning("Binomial errors are not supported for the division of {} by function {}.", numerator->GetName(), denominator->GetName());
  }
  return true;
}

bool PlotPainter::Divide(TGraph* numerator, TF1* denominator, bool binomialErrors, bool verbose)
{
  if (denominator->GetNdim() > 1) {
    logger::error("Cannot divide graph {} by the higher dimensional function {}.", numerator->GetName(), denominator->GetName());
    return false;
  }
  // the points outside the range of the function are left out
  const int32_t nPoints = numerator->GetN();
  RemoveGraphPointsOutside(numerator, denominator->GetXmin(), denominator->GetXmax(), nullopt, nullopt);
  if (numerator->GetN() < nPoints && verbose) {
    logger::warning("{} points of {} lie outside the range of function {} and are left out of the ratio.", nPoints - numerator->GetN(), numerator->GetName(), denominator->GetName());
  }
  double_t* x = numerator->GetX();
  double_t* y = numerator->GetY();
  double_t* ey = numerator->GetEY();
  double_t* eyLow = numerator->GetEYlow();    // asymmetric and bent errors
  double_t* eyHigh = numerator->GetEYhigh();  // (nullptr for symmetric errors)
  auto multiErrors = MultiErrorSums(numerator);
  auto* bent = dynamic_cast<TGraphBentErrors*>(numerator);
  vector<int32_t> undefined;  // points where the function is zero: removed (see Divide(TGraph*, TGraph*))
  for (int32_t i = 0; i < numerator->GetN(); ++i) {
    const double_t denom = denominator->Eval(x[i]);
    if (!denom) undefined.push_back(i);
    if (bent && denom) ScaleBentDisplacements(bent, 1, i, 1. / denom);
    const double_t absDenom = std::abs(denom);  // errors must stay positive
    y[i] = (denom) ? y[i] / denom : 0.;
    if (ey) {
      ey[i] = (denom) ? ey[i] / absDenom : 0.;
    } else if (eyLow && eyHigh) {
      eyLow[i] = (denom) ? eyLow[i] / absDenom : 0.;
      eyHigh[i] = (denom) ? eyHigh[i] / absDenom : 0.;
      if (denom < 0.) {
        std::swap(eyLow[i], eyHigh[i]);  // a negative denominator turns the ratio upside down
        SwapMultiErrors(numerator, multiErrors, i);
      }
    }
  }
  ScaleMultiErrors(numerator, multiErrors);
  RemoveGraphPoints(numerator, [&undefined](int32_t i) { return std::binary_search(undefined.begin(), undefined.end(), i); });
  if (!undefined.empty() && verbose) {
    logger::warning("Function {} is zero at {} of {}: they are left out of the ratio.", denominator->GetName(), plural(undefined.size(), "point"), numerator->GetName());
  }
  if (binomialErrors && verbose) {
    logger::warning("Binomial errors are not supported for the division of {} by function {}.", numerator->GetName(), denominator->GetName());
  }
  return true;
}

//**************************************************************************************************
/**
 * Removes point i of a graph. TGraph::RemovePoint leaves the y errors of a TGraphMultiErrors where they are (ROOT bug) and crashes on one
 * made by its streamer (no sums of the errors yet): the sums are made first and the error sets moved here.
 */
//**************************************************************************************************
void PlotPainter::RemoveGraphPoint(TGraph* graph, int32_t i)
{
  auto* multi = dynamic_cast<TGraphMultiErrors*>(graph);
  if (!multi) {
    graph->RemovePoint(i);
    return;
  }
  multi->GetEYlow();
  multi->GetEYhigh();
  multi->RemovePoint(i);
  for (int32_t e = 0; e < multi->GetNYErrors(); ++e) {
    const double_t* low = multi->GetEYlow(e);
    const double_t* high = multi->GetEYhigh(e);
    for (int32_t k = i; k < multi->GetN(); ++k)
      multi->SetPointEY(k, e, low[k + 1], high[k + 1]);
  }
}

//**************************************************************************************************
/**
 * Removes the points i of a graph for which remove(i) is true, the others keeping their order: in one pass over the arrays of the graph
 * (values, errors, displacements of bent errors), a TGraphMultiErrors point by point (see RemoveGraphPoint).
 */
//**************************************************************************************************
void PlotPainter::RemoveGraphPoints(TGraph* graph, const std::function<bool(int32_t)>& remove)
{
  const int32_t n = graph->GetN();
  vector<int32_t> kept;
  kept.reserve(n);
  for (int32_t i = 0; i < n; ++i) {
    if (!remove(i)) kept.push_back(i);
  }
  if (static_cast<int32_t>(kept.size()) == n) return;
  if (dynamic_cast<TGraphMultiErrors*>(graph)) {
    for (int32_t i = n - 1, k = static_cast<int32_t>(kept.size()) - 1; i >= 0; --i) {  // from the back: the indices before stay valid
      if (k >= 0 && kept[k] == i) {
        --k;
      } else {
        RemoveGraphPoint(graph, i);
      }
    }
    return;
  }
  vector<double_t*> arrays{graph->GetX(), graph->GetY(), graph->GetEX(), graph->GetEY(), graph->GetEXlow(), graph->GetEXhigh(), graph->GetEYlow(), graph->GetEYhigh()};
  if (auto* bent = dynamic_cast<TGraphBentErrors*>(graph)) arrays.insert(arrays.end(), {bent->GetEXlowd(), bent->GetEXhighd(), bent->GetEYlowd(), bent->GetEYhighd()});
  for (double_t* values : arrays) {
    if (!values) continue;  // the arrays a class does not have (TGraph's getters give nullptr)
    for (size_t k = 0; k < kept.size(); ++k)
      values[k] = values[kept[k]];
  }
  graph->Set(static_cast<int32_t>(kept.size()));  // keeps the first points of every array of the class
}

//**************************************************************************************************
/**
 * Sorts the points of a graph in x. TGraphMultiErrors::Sort leaves the y errors where they are (ROOT bug): its points are put in order
 * here, each with its errors.
 */
//**************************************************************************************************
void PlotPainter::SortGraph(TGraph* graph)
{
  auto* multi = dynamic_cast<TGraphMultiErrors*>(graph);
  if (!multi) {
    graph->Sort();
    return;
  }
  const int32_t n = multi->GetN();
  multi->GetEYlow();  // a graph made by the streamer has no sums of its errors yet (see RemoveGraphPoint)
  multi->GetEYhigh();
  vector<int32_t> order(n);
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(), [&](int32_t a, int32_t b) { return multi->GetX()[a] < multi->GetX()[b]; });
  auto reordered = [&](const double_t* values) {
    vector<double_t> result(n);
    for (int32_t i = 0; i < n; ++i)
      result[i] = values[order[i]];
    return result;
  };
  const vector<double_t> x = reordered(multi->GetX()), y = reordered(multi->GetY());
  const vector<double_t> exLow = reordered(multi->GetEXlow()), exHigh = reordered(multi->GetEXhigh());
  vector<vector<double_t>> eyLow, eyHigh;
  for (int32_t e = 0; e < multi->GetNYErrors(); ++e) {
    eyLow.push_back(reordered(multi->GetEYlow(e)));
    eyHigh.push_back(reordered(multi->GetEYhigh(e)));
  }
  for (int32_t i = 0; i < n; ++i) {
    multi->SetPoint(i, x[i], y[i]);
    multi->SetPointEX(i, exLow[i], exHigh[i]);
    for (int32_t e = 0; e < multi->GetNYErrors(); ++e)
      multi->SetPointEY(i, e, eyLow[e][i], eyHigh[e][i]);
  }
  multi->SetBit(TGraph::kIsSortedX);
}

//**************************************************************************************************
/**
 * Removes point i of a 2d graph: RemovePoint is not virtual, the one of TGraph2D leaves the errors where they are.
 */
//**************************************************************************************************
void PlotPainter::RemoveGraphPoint(TGraph2D* graph, int32_t i)
{
  if (auto* errors = dynamic_cast<TGraph2DErrors*>(graph)) {
    errors->RemovePoint(i);
  } else if (auto* asymmErrors = dynamic_cast<TGraph2DAsymmErrors*>(graph)) {
    asymmErrors->RemovePoint(i);
  } else {
    graph->RemovePoint(i);
  }
}

//**************************************************************************************************
/**
 * Removes the points of a graph outside of the given x and y limits. The order of the points is kept (it matters for lines). With keepAll,
 * a graph without any point inside keeps all of them (as a histogram keeps its bins): false then.
 */
//**************************************************************************************************
bool PlotPainter::RemoveGraphPointsOutside(TGraph* graph, optional<double_t> minX, optional<double_t> maxX, optional<double_t> minY, optional<double_t> maxY, bool keepAll)
{
  if (!minX && !maxX && !minY && !maxY) return true;
  auto outside = [&](int32_t i) {
    const double_t x = graph->GetPointX(i);
    const double_t y = graph->GetPointY(i);
    return (minX && x < *minX) || (maxX && x > *maxX) || (minY && y < *minY) || (maxY && y > *maxY);
  };
  if (keepAll && graph->GetN() > 0) {
    int32_t i = 0;
    while (i < graph->GetN() && outside(i))
      ++i;
    if (i == graph->GetN()) return false;
  }
  RemoveGraphPoints(graph, outside);
  return true;
}

//**************************************************************************************************
/**
 * Scales histogram axis by a constant value.
 */
//**************************************************************************************************
void PlotPainter::ScaleAxis(TH1* hist, int16_t axisIndex, double_t scaleFactor)
{
  TAxis* axis = GetAxis(hist, axisIndex);
  if (axis->GetXbins()->GetSize() > 0) {
    // variable bin widths
    vector<double_t> newBinEdges;
    auto* edges = axis->GetXbins()->GetArray();
    newBinEdges.reserve(axis->GetXbins()->GetSize());
    for (int32_t i = 0; i < axis->GetXbins()->GetSize(); ++i) {
      newBinEdges.push_back(edges[i] * scaleFactor);
    }
    axis->Set(axis->GetNbins(), newBinEdges.data());
  } else {
    // fixed bin width
    axis->Set(axis->GetNbins(), axis->GetXmin() * scaleFactor, axis->GetXmax() * scaleFactor);
  }
  // the statistics follow the new axis; the entries stay (ResetStats takes the sum of the contents, which may be zero: TH1::Sumw2 of a
  // later Scale then sets every error to zero)
  const double_t entries = hist->GetEntries();
  hist->ResetStats();
  hist->SetEntries(entries);
}

//**************************************************************************************************
/**
 * Rescales the point coordinates (and associated errors) of a graph along one axis by a constant factor.
 */
//**************************************************************************************************
void PlotPainter::ScaleGraphAxis(TGraph* graph, int16_t axis, double_t scaleFactor)
{
  double_t* values = (axis == 0) ? graph->GetX() : graph->GetY();
  double_t* errors = (axis == 0) ? graph->GetEX() : graph->GetEY();
  double_t* errorsLow = (axis == 0) ? graph->GetEXlow() : graph->GetEYlow();     // asymmetric and bent errors
  double_t* errorsHigh = (axis == 0) ? graph->GetEXhigh() : graph->GetEYhigh();  // (nullptr for symmetric errors)
  auto multiErrors = (axis == 1) ? MultiErrorSums(graph) : nullopt;
  auto* bent = dynamic_cast<TGraphBentErrors*>(graph);
  // a negative factor (Normalize of values summing up below zero) turns the values upside down: errors stay positive, low and high swap
  const double_t errorFactor = std::abs(scaleFactor);
  for (int32_t i{}; i < graph->GetN(); ++i) {
    values[i] *= scaleFactor;
    if (bent) ScaleBentDisplacements(bent, axis, i, scaleFactor);
    if (errors) errors[i] *= errorFactor;
    if (errorsLow) errorsLow[i] *= errorFactor;
    if (errorsHigh) errorsHigh[i] *= errorFactor;
    if (scaleFactor < 0. && errorsLow && errorsHigh) {
      std::swap(errorsLow[i], errorsHigh[i]);
      SwapMultiErrors(graph, multiErrors, i);
    }
  }
  ScaleMultiErrors(graph, multiErrors);
}

//**************************************************************************************************
/**
 * The error bars of a TGraphBentErrors are displaced along the other axis (the x bars along y, the y bars along x). Values of an axis
 * scaled by a factor (point i) scale the displacements along that axis, and a negative factor swaps low and high of its own bars, with
 * their displacements.
 */
//**************************************************************************************************
void PlotPainter::ScaleBentDisplacements(TGraphBentErrors* graph, int16_t axis, int32_t i, double_t factor)
{
  double_t* alongLow = (axis == 0) ? graph->GetEYlowd() : graph->GetEXlowd();
  double_t* alongHigh = (axis == 0) ? graph->GetEYhighd() : graph->GetEXhighd();
  alongLow[i] *= factor;
  alongHigh[i] *= factor;
  if (factor < 0.) std::swap((axis == 0) ? graph->GetEXlowd()[i] : graph->GetEYlowd()[i], (axis == 0) ? graph->GetEXhighd()[i] : graph->GetEYhighd()[i]);
}

//**************************************************************************************************
/**
 * A TGraphMultiErrors draws its y errors per dimension, GetEYlow()/GetEYhigh() are only their cached sums.
 * MultiErrorSums stores the sums before they are changed, ScaleMultiErrors then scales the dimensions of each point to the new sums
 * (consistent with every mode of summing them), SwapMultiErrors swaps low and high of a point as the sums were swapped.
 */
//**************************************************************************************************
optional<PlotPainter::multi_error_sums_t> PlotPainter::MultiErrorSums(TGraph* graph)
{
  if (!dynamic_cast<TGraphMultiErrors*>(graph)) return nullopt;
  const int32_t n = graph->GetN();
  return multi_error_sums_t{{graph->GetEYlow(), graph->GetEYlow() + n}, {graph->GetEYhigh(), graph->GetEYhigh() + n}};
}

void PlotPainter::SwapMultiErrors(TGraph* graph, optional<multi_error_sums_t>& sums, int32_t i)
{
  if (!sums) return;
  auto* multi = static_cast<TGraphMultiErrors*>(graph);
  std::swap(sums->first[i], sums->second[i]);
  for (int32_t e = 0; e < multi->GetNYErrors(); ++e) {
    std::swap(multi->GetEYlow(e)[i], multi->GetEYhigh(e)[i]);
  }
}

void PlotPainter::ScaleMultiErrors(TGraph* graph, const optional<multi_error_sums_t>& sums)
{
  if (!sums) return;
  auto* multi = static_cast<TGraphMultiErrors*>(graph);
  for (auto [newSums, oldSums, isLow] : {tuple{multi->GetEYlow(), &sums->first, true}, tuple{multi->GetEYhigh(), &sums->second, false}}) {
    for (int32_t i = 0; i < multi->GetN(); ++i) {
      const double_t oldSum = (*oldSums)[i];
      for (int32_t e = 0; e < multi->GetNYErrors(); ++e) {
        double_t& error = (isLow) ? multi->GetEYlow(e)[i] : multi->GetEYhigh(e)[i];
        // without errors before (an error of the denominator was added), the first dimension takes it
        error = (oldSum) ? error * newSums[i] / oldSum : ((e == 0) ? newSums[i] : 0.);
      }
    }
  }
}

//**************************************************************************************************
/**
 * Rescales the point coordinates (and their errors) of a 2d graph along one axis (0, 1, 2: x, y, z) by a constant factor.
 */
//**************************************************************************************************
void PlotPainter::ScaleGraphAxis(TGraph2D* graph, int16_t axis, double_t scaleFactor)
{
  double_t* values{};
  double_t* errors{};
  double_t* errorsLow{};
  double_t* errorsHigh{};
  switch (axis) {
    case 0:
      values = graph->GetX();
      errors = graph->GetEX();
      errorsLow = graph->GetEXlow();
      errorsHigh = graph->GetEXhigh();
      break;
    case 1:
      values = graph->GetY();
      errors = graph->GetEY();
      errorsLow = graph->GetEYlow();
      errorsHigh = graph->GetEYhigh();
      break;
    case 2:
      values = graph->GetZ();
      errors = graph->GetEZ();
      errorsLow = graph->GetEZlow();
      errorsHigh = graph->GetEZhigh();
      break;
    default:
      return;
  }
  const double_t errorFactor = std::abs(scaleFactor);  // as for 1d graphs
  for (int32_t i{}; i < graph->GetN(); ++i) {
    values[i] *= scaleFactor;
    if (errors) errors[i] *= errorFactor;
    if (errorsLow) errorsLow[i] *= errorFactor;
    if (errorsHigh) errorsHigh[i] *= errorFactor;
    if (scaleFactor < 0. && errorsLow && errorsHigh) std::swap(errorsLow[i], errorsHigh[i]);
  }
  // ROOT keeps the histogram interpolated from the points until a point is removed: drop it as RemovePoint does, so it is made from the scaled ones
  struct Interpolated : TGraph2D {
    static void Drop(TGraph2D& g)
    {
      auto& histogram = g.*(&Interpolated::fHistogram);
      if (!histogram) return;
      delete histogram;
      histogram = nullptr;
      g.*(&Interpolated::fDelaunay) = nullptr;
    }
  };
  Interpolated::Drop(*graph);
}

//**************************************************************************************************
/**
 * Rescales functions or function arguments by a constant factor.
 */
//**************************************************************************************************
TF1* PlotPainter::ScaleFunc(TF1* func, double_t domainFactorX, double_t contentFactor)
{
  func->AddToGlobalList(false);
  auto origFunc = std::shared_ptr<TF1>(func);
  auto* newFunc = new TF1(
    origFunc->GetName(),
    [origFunc, domainFactorX, contentFactor](double_t* x, double_t*) { return contentFactor * origFunc->Eval(x[0] / domainFactorX); },
    origFunc->GetXmin() * domainFactorX, origFunc->GetXmax() * domainFactorX, 0, 1, TF1::EAddToList::kNo);
  CopyFuncAttributes(origFunc.get(), newFunc, contentFactor);
  return newFunc;
}

TF2* PlotPainter::ScaleFunc(TF2* func, double_t domainFactorX, double_t domainFactorY, double_t contentFactor)
{
  func->AddToGlobalList(false);
  auto origFunc = std::shared_ptr<TF2>(func);
  auto* newFunc = new TF2(
    origFunc->GetName(),
    [origFunc, domainFactorX, domainFactorY, contentFactor](double_t* x, double_t*) {
      return contentFactor * origFunc->Eval(x[0] / domainFactorX, x[1] / domainFactorY);
    },
    origFunc->GetXmin() * domainFactorX, origFunc->GetXmax() * domainFactorX,
    origFunc->GetYmin() * domainFactorY, origFunc->GetYmax() * domainFactorY, 0, 2, TF1::EAddToList::kNo);
  CopyFuncAttributes(origFunc.get(), newFunc, contentFactor);
  return newFunc;
}

TF3* PlotPainter::ScaleFunc(TF3* func, double_t domainFactorX, double_t domainFactorY, double_t domainFactorZ, double_t contentFactor)
{
  func->AddToGlobalList(false);
  auto origFunc = std::shared_ptr<TF3>(func);
  auto* newFunc = new TF3(
    origFunc->GetName(),
    [origFunc, domainFactorX, domainFactorY, domainFactorZ, contentFactor](double_t* x, double_t*) {
      return contentFactor * origFunc->Eval(x[0] / domainFactorX, x[1] / domainFactorY, x[2] / domainFactorZ);
    },
    origFunc->GetXmin() * domainFactorX, origFunc->GetXmax() * domainFactorX,
    origFunc->GetYmin() * domainFactorY, origFunc->GetYmax() * domainFactorY,
    origFunc->GetZmin() * domainFactorZ, origFunc->GetZmax() * domainFactorZ, 0, 3, TF1::EAddToList::kNo);
  CopyFuncAttributes(origFunc.get(), newFunc, contentFactor);
  return newFunc;
}

//**************************************************************************************************
/**
 * Width and height in pixels of a text as painted in the pad (with its latex).
 */
//**************************************************************************************************
tuple<uint32_t, uint32_t> PlotPainter::GetTextDimensions(TLatex& text, TPad* pad)
{
  // measured in the mode the plot is painted in: in batch mode the bounding box is the one of the rendered text
  // (switching batch mode off for the measurement, with a canvas created in batch mode, gives nothing or, for texts
  // with drawn parts such as #sqrt, a few pixels of garbage)
  uint32_t width{};
  uint32_t height{};
  int16_t font{text.GetTextFont()};
  if (font % 10 <= 2) {
    text.GetBoundingBox(width, height);
  } else {
    // measured as the same text with a relative size: ROOT converts a relative size to pixels with the smaller of
    // the pad's width and height (as GetTextSizePixel), so the pixel size is divided by that one
    TLatex textBox{text};
    textBox.SetTextFont(font - 1);
    const auto [padWidthPixel, padHeightPixel] = TextPadSizePixel(pad);
    textBox.SetTextSize(text.GetTextSize() * mScale / std::min(padWidthPixel, padHeightPixel));
    textBox.GetBoundingBox(width, height);
  }
  return {width, height};
}

//**************************************************************************************************
/**
 * Returns how far in pixel the text with latex formatting reaches above and below its baseline, as TLatex lays it out (its sizes
 * are protected: read in a class of its own, as TLatex::GetYsize does). A text in TMathText syntax has no extent here.
 */
//**************************************************************************************************
std::pair<double_t, double_t> PlotPainter::GetTextExtentPixel(TLatex& text, TPad* pad)
{
  struct Extent : public TLatex {
    std::pair<double_t, double_t> OverUnder()
    {
      TString title = GetTitle();
      if (title.Length() == 0 || title.Contains("\\") || CheckLatexSyntax(title)) return {0., 0.};
      fError = nullptr;
      const Double_t angle = fTextAngle;
      const TLatexFormSize form = FirstParse(0, GetTextSize(), title.Data());
      fTextAngle = angle;
      fTabSize.clear();
      return {form.Over(), form.Under()};
    }
  };
  Extent extent;
  text.Copy(extent);
  // a size in pixels measured as the same size relative to the smaller pad side (see GetTextDimensions)
  if (const int16_t font = text.GetTextFont(); font % 10 > 2) {
    extent.SetTextFont(font - 1);
    const auto [padWidthPixel, padHeightPixel] = TextPadSizePixel(pad);
    extent.SetTextSize(text.GetTextSize() * mScale / std::min(padWidthPixel, padHeightPixel));
  }
  return extent.OverUnder();
}

//**************************************************************************************************
/**
 * Hides the labels of an axis whose text would reach beyond the pad (Axis::SetHideClippedLabels), e.g. the top label of a
 * ratio pad at the edge shared with the pad above. The label positions are those TGaxis will draw (THLimitsFinder::Optimize
 * for a linear axis with optimized divisions, the decades of a log axis and with MoreLogLabels the labels between them, equidistant
 * for a negative number of divisions).
 * Called once the pad is updated, so that its ranges are final.
 */
//**************************************************************************************************
void PlotPainter::HideClippedLabels(TPad* pad, TAxis* axis, char axisLabel)
{
  if (axis->GetLabelSize() <= 0.f || axis->GetTimeDisplay() || axis->GetLabels()) return;
  const bool isX = (axisLabel == 'X');
  const bool isLog = isX ? pad->GetLogx() : pad->GetLogy();
  const double_t wmin = FromPad(isX ? pad->GetUxmin() : pad->GetUymin(), isLog);
  const double_t wmax = FromPad(isX ? pad->GetUxmax() : pad->GetUymax(), isLog);
  const vector<double_t> labelValues = LabelValues(pad, axis, axisLabel);

  // extent of a label around its tick: half its height (y axis) or half its width (x axis), in absolute pixels
  const double_t labelSizePixel = TextHeightPixel(axis->GetLabelFont(), axis->GetLabelSize(), pad);
  const double_t padLow = isX ? pad->XtoAbsPixel(pad->GetX1()) : pad->YtoAbsPixel(pad->GetY2());  // pixel rows grow downwards
  const double_t padHigh = isX ? pad->XtoAbsPixel(pad->GetX2()) : pad->YtoAbsPixel(pad->GetY1());
  // the labels of an x axis are measured as TGaxis writes them (exponent taken out, decades as 10^{n})
  const vector<string> labelTexts = isX ? LabelTexts(axis, labelValues, isLog) : vector<string>{};
  int32_t labelNumber{};  // TGaxis numbers the labels it draws from the low end
  for (size_t index = 0; index < labelValues.size(); ++index) {
    const double_t value = labelValues[index];
    if (value < wmin - 1e-9 * (wmax - wmin) || value > wmax + 1e-9 * (wmax - wmin)) continue;
    ++labelNumber;
    const double_t padCoord = ToPad(value, isLog);
    const double_t tickPixel = isX ? pad->XtoAbsPixel(padCoord) : pad->YtoAbsPixel(padCoord);
    const double_t halfExtent = 0.5 * (isX ? LabelWidth(pad, axis, labelTexts[index]) : labelSizePixel);
    if (tickPixel - halfExtent < padLow || tickPixel + halfExtent > padHigh) {
      // a linear axis is addressed by label number: TGaxis matches a value against the label as drawn, i.e. after taking out
      // the exponent of the axis (500 is drawn as 0.5 next to x10^3); the decades of a log axis are drawn as they are
      if (isLog) {
        axis->ChangeLabelByValue(value, -1., 0.);
      } else {
        axis->ChangeLabel(labelNumber, -1., 0.);
      }
    }
  }
}

//**************************************************************************************************
/**
 * Ticks and labels at the values chosen for the x or y axis of a pad (Axis::SetLabels) instead of ROOT's divisions: the frame axis
 * keeps its line and title and loses its ticks and labels (and the grid of the pad), which are drawn by pieces of axis from one
 * value to the next. ROOT's axis painter puts a tick and a label at both ends of an axis of one division and takes any text for a
 * label (TGaxis::ChangeLabel), so the pieces look as the frame axis would: tick length, label font, size, colour and offset, grid
 * lines, ticks on the opposite side. Labels that would reach beyond the pad are left out as on other axes (Axis::SetHideClippedLabels).
 * Called once the pad is updated, so that its ranges are final, and before its axes are drawn again on top of the data.
 */
//**************************************************************************************************
void PlotPainter::DrawAxisLabels(pad_state_t& padState)
{
  const auto& pad = padState.pad;
  const auto& padDefaults = padState.padDefaults;
  const auto& padID = padState.padID;
  TPad* pad_ptr = padState.pad_ptr;
  TH1* axisHist_ptr = padState.axisHist_ptr;
  for (const char axisLabel : {'X', 'Y'}) {
    const vector<double_t>* values{};
    const vector<string>* texts{};
    bool hideClipped{};
    for (const auto* axis : AxisSettings(pad, padDefaults, axisLabel)) {
      if (axis->GetLabelValues() && axis->GetLabelTexts()) {
        values = &*axis->GetLabelValues();
        texts = &*axis->GetLabelTexts();
      }
      if (axis->GetHideClippedLabels()) hideClipped = *axis->GetHideClippedLabels();
    }
    if (!values || values->empty() || values->size() != texts->size()) continue;
    const string what = fmt::format("SetLabels on the {} axis of pad {}", axisLabel, padID);
    if (!axisHist_ptr || padState.polarFrame || padState.polargram || padState.hbarFrame || pad_ptr->GetView()) {
      ReportIgnored(what, "values of choice are labelled on the axes of a flat frame (no 3d view, no polar drawing, no horizontal bars)");
      continue;
    }
    const bool isX = (axisLabel == 'X');
    TAxis* axis = (isX) ? axisHist_ptr->GetXaxis() : axisHist_ptr->GetYaxis();
    if (axis->GetLabels()) {
      ReportIgnored(what, "the axis has the labels of its bins");
      continue;
    }
    const bool isLog = (isX) ? pad_ptr->GetLogx() : pad_ptr->GetLogy();
    const double_t padMin = (isX) ? pad_ptr->GetUxmin() : pad_ptr->GetUymin();
    const double_t padMax = (isX) ? pad_ptr->GetUxmax() : pad_ptr->GetUymax();
    if (!(padMax > padMin)) continue;
    const double_t epsilon = 1e-9 * (padMax - padMin);
    // the labels within the frame along the axis (pad coordinates: log10 on a log axis); of labels at one value the first is drawn
    struct label_t {
      double_t position;
      const string* text;
    };
    vector<label_t> labels;
    for (size_t i = 0; i < values->size(); ++i) {
      if (isLog && !((*values)[i] > 0.)) continue;
      const double_t position = ToPad((*values)[i], isLog);
      if (position < padMin - epsilon || position > padMax + epsilon) continue;
      labels.push_back({std::clamp(position, padMin, padMax), &(*texts)[i]});
    }
    if (labels.empty() && mReportedIgnored.insert(fmt::format("no labels in frame {} {}", axisLabel, padID)).second) {
      logger::warning("Plot {}: none of the values labelled on the {} axis of pad {} (SetLabels) lies within its frame: the axis has no ticks and labels.", mPlotLabel, axisLabel, padID);
    }
    std::stable_sort(labels.begin(), labels.end(), [](const label_t& a, const label_t& b) { return a.position < b.position; });
    labels.erase(std::unique(labels.begin(), labels.end(), [&](const label_t& a, const label_t& b) { return b.position - a.position <= epsilon; }), labels.end());

    pad_ptr->cd();  // texts are measured in the current pad
    // the labels shown: not those without text, nor those reaching beyond the pad if these are hidden; the widest one for the title
    const double_t padLow = (isX) ? pad_ptr->XtoAbsPixel(pad_ptr->GetX1()) : pad_ptr->YtoAbsPixel(pad_ptr->GetY2());  // pixel rows grow downwards
    const double_t padHigh = (isX) ? pad_ptr->XtoAbsPixel(pad_ptr->GetX2()) : pad_ptr->YtoAbsPixel(pad_ptr->GetY1());
    const double_t labelHeight = TextHeightPixel(axis->GetLabelFont(), axis->GetLabelSize(), pad_ptr);
    double_t widest{};
    vector<bool> shown;
    for (const auto& label : labels) {
      const double_t width = (label.text->empty()) ? 0. : LabelWidth(pad_ptr, axis, *label.text);
      const double_t tickPixel = (isX) ? pad_ptr->XtoAbsPixel(label.position) : pad_ptr->YtoAbsPixel(label.position);
      const double_t halfExtent = 0.5 * ((isX) ? width : labelHeight);
      const bool clipped = hideClipped && (tickPixel - halfExtent < padLow || tickPixel + halfExtent > padHigh);
      shown.push_back(!label.text->empty() && !clipped);
      if (shown.back()) widest = std::max(widest, width);
    }

    // the pieces: from the lower end of the frame over the labelled values to its upper end, on the side of the axis and, with ticks on
    // both sides of the frame, opposite of it (with labels there too if the pad is set so); options and tick sides as THistPainter::PaintAxis
    const bool hasGrid = (isX) ? pad_ptr->GetGridx() : pad_ptr->GetGridy();
    const int32_t opposite = (isX) ? pad_ptr->GetTickx() : pad_ptr->GetTicky();
    const double_t otherMin = FromPad((isX) ? pad_ptr->GetUymin() : pad_ptr->GetUxmin(), (isX) ? pad_ptr->GetLogy() : pad_ptr->GetLogx());
    const double_t otherMax = FromPad((isX) ? pad_ptr->GetUymax() : pad_ptr->GetUxmax(), (isX) ? pad_ptr->GetLogy() : pad_ptr->GetLogx());
    const double_t gridLength = (isX) ? (pad_ptr->GetUymax() - pad_ptr->GetUymin()) / (pad_ptr->GetY2() - pad_ptr->GetY1()) : (pad_ptr->GetUxmax() - pad_ptr->GetUxmin()) / (pad_ptr->GetX2() - pad_ptr->GetX1());
    vector<double_t> ends{padMin};
    for (const auto& label : labels) {
      ends.push_back(label.position);
    }
    ends.push_back(padMax);
    int32_t nPieces{};
    for (const bool mainSide : {true, false}) {
      if (!mainSide && !opposite) break;
      const bool withLabels = mainSide || opposite > 1;
      string option = "S";
      if (mainSide && hasGrid) option += "W";
      if (!mainSide) option += (isX) ? "-" : ((withLabels) ? "+L" : "");
      if (!withLabels) option += "U";
      const double_t across = (mainSide) ? otherMin : otherMax;
      vector<bool> labelDrawn(labels.size(), false);
      for (size_t piece = 0; piece + 1 < ends.size(); ++piece) {
        const double_t length = ends[piece + 1] - ends[piece];
        if (length <= epsilon) continue;
        const double_t from = FromPad(ends[piece], isLog);
        const double_t to = FromPad(ends[piece + 1], isLog);
        auto* gaxis = (isX) ? new TGaxis(from, across, to, across, 0., 1., 1, option.data()) : new TGaxis(across, from, across, to, 0., 1., 1, option.data());
        gaxis->SetName(fmt::format("labels_{}_pad_{}_{}", axisLabel, padID, ++nPieces).data());
        gaxis->SetLineColor(axis->GetAxisColor());
        gaxis->SetLabelColor(axis->GetLabelColor());
        gaxis->SetLabelFont(axis->GetLabelFont());
        gaxis->SetLabelSize(axis->GetLabelSize());
        gaxis->SetLabelOffset(axis->GetLabelOffset());
        // ticks are as long as a fraction of their axis: that of the frame axis; unlabelled ticks of a y axis point the other way
        gaxis->SetTickSize(static_cast<float_t>(((!isX && !mainSide && !withLabels) ? -1. : 1.) * axis->GetTickLength() * (padMax - padMin) / length));
        if (mainSide && hasGrid) gaxis->SetGridLength(gridLength);
        // its two labels: the values at its ends (labels 0 and 1 piece by piece: label indices piece - 1 and piece)
        for (const int32_t end : {0, 1}) {
          const auto index = static_cast<int64_t>(piece) + end - 1;
          const bool isLabel = index >= 0 && index < static_cast<int64_t>(labels.size());
          const bool draw = withLabels && isLabel && shown[index] && !labelDrawn[index];
          if (draw) {
            labelDrawn[index] = true;
            gaxis->ChangeLabel(end + 1, -1., -1., -1, -1, -1, labels[index].text->data());
          } else {
            gaxis->ChangeLabel(end + 1, -1., 0.);
          }
        }
        gaxis->SetBit(kCanDelete);
        gaxis->SetBit(kCannotPick);
        gaxis->Draw();
      }
    }
    // ROOT places a y title with offset 0 next to the widest label it draws: next to the widest of these (see PlaceZTitle)
    if (!isX && axis->GetTitleOffset() == 0.f && !TString(axis->GetTitle()).IsWhitespace() && axis->GetTitleSize() > 0.f) {
      const double_t unit = 1.6 * ((axis->GetTitleFont() % 10 == 3) ? axis->GetTitleSize() * mScale : axis->GetTitleSize() * PadSizePixel(pad_ptr).first);
      if (unit > 0.) axis->SetTitleOffset(static_cast<float_t>((widest + TextHeightPixel(axis->GetTitleFont(), axis->GetTitleSize(), pad_ptr)) / unit));
    }
    mLabelTickLengths[{pad_ptr, axisLabel}] = axis->GetTickLength();
    axis->SetLabelSize(0.f);
    axis->SetTickLength(0.f);
    if (isX) {
      pad_ptr->SetGridx(false);
    } else {
      pad_ptr->SetGridy(false);
    }
  }
}

//**************************************************************************************************
/**
 * The values TGaxis writes labels at along the x or y axis of a pad (the decades of a log axis), as far as they can be told
 * without painting: the primary divisions optimised as by TGaxis.
 */
//**************************************************************************************************
vector<double_t> PlotPainter::LabelValues(TPad* pad, const TAxis* axis, char axisLabel)
{
  const bool isX = (axisLabel == 'X');
  // THistPainter::PaintAxis scales the primary divisions of an x axis whose setting carries a max digits part (> 1000) with
  // the width of the pad relative to the canvas, so that a narrow pad gets fewer labels
  return LabelValues(axis, isX ? pad->GetUxmin() : pad->GetUymin(), isX ? pad->GetUxmax() : pad->GetUymax(), isX ? pad->GetLogx() : pad->GetLogy(),
                     (isX && axis->GetNdivisions() > 1000) ? pad->GetAbsWNDC() : 1.);
}

//**************************************************************************************************
/**
 * The values TGaxis writes labels at along an axis from padMin to padMax (pad coordinates: log10 for a log axis), the primary divisions
 * multiplied by divisionScale.
 */
//**************************************************************************************************
vector<double_t> PlotPainter::LabelValues(const TAxis* axis, double_t padMin, double_t padMax, bool isLog, double_t divisionScale)
{
  const double_t wmin = FromPad(padMin, isLog);
  const double_t wmax = FromPad(padMax, isLog);
  vector<double_t> labelValues;
  if (!(wmax > wmin)) return labelValues;
  const int32_t nDiv = axis->GetNdivisions();
  int32_t nPrimary = std::abs(nDiv) % 100;
  if (divisionScale != 1.) nPrimary = static_cast<int32_t>(static_cast<float>(std::max(1, nPrimary)) * divisionScale);
  if (isLog) {
    // with MoreLogLabels TGaxis also labels k times the powers of ten (k = 2 to 9; only 5 for more decades than twice the primary
    // divisions); it leaves out those that would overlap the one before, which needs the pad: all candidates are listed
    const auto firstDecade = static_cast<int32_t>(std::floor(padMin + 1e-9));
    const auto lastDecade = static_cast<int32_t>(std::floor(padMax + 1e-9));
    const bool more = axis->GetMoreLogLabels();
    // the number of decades as TGaxis counts them (truncated towards zero)
    const auto decades = 2 + static_cast<int32_t>(padMax + ((padMax > 0.) ? 1e-6 : -1e-6)) - static_cast<int32_t>(padMin + ((padMin > 0.) ? 1e-6 : -1e-6));
    const bool onlyFive = decades > 2 * nPrimary;
    for (int32_t decade = firstDecade; decade <= lastDecade; ++decade) {
      for (int32_t k = 1; k < 10; ++k) {
        if (k > 1 && !more) break;
        if (k > 1 && onlyFive && k != 5) continue;
        const double_t value = k * TMath::Power(10., decade);
        if (value >= wmin * (1. - 1e-9) && value <= wmax * (1. + 1e-9)) labelValues.push_back(value);
      }
    }
    return labelValues;
  }
  if (nPrimary == 0) return labelValues;
  double_t binLow{wmin}, binHigh{wmax}, binWidth{(wmax - wmin) / nPrimary};
  int32_t nBins{nPrimary};
  if (nDiv > 0 && nPrimary > 1) {  // TGaxis: no optimisation for a single division
    THLimitsFinder::Optimize(wmin, wmax, nPrimary, binLow, binHigh, nBins, binWidth, "");
    // the labels lie within the axis; if at most one is left, TGaxis divides the axis as it is (from its minimum, without optimisation)
    const double_t epsilon = 1e-9 * (wmax - wmin);
    if (wmin - binLow > epsilon) {
      binLow += binWidth;
      --nBins;
    }
    if (binHigh - wmax > epsilon) {
      binHigh -= binWidth;
      --nBins;
    }
    if (nBins < 1) {
      binLow = wmin;
      binWidth = (wmax - wmin) / nPrimary;
      nBins = nPrimary;
    }
  }
  if (!(binWidth > 0.)) return labelValues;
  for (int32_t i = 0; i <= nBins; ++i) {
    const double_t value = binLow + i * binWidth;
    labelValues.push_back((std::abs(value) < 1e-9 * binWidth) ? 0. : value);  // TGaxis writes 0 where the steps miss it by rounding (-1 + 5 * 0.2)
  }
  return labelValues;
}

//**************************************************************************************************
/**
 * Width in pixels of the widest label of the y axis of a pad, as needed for the automatic placement of its title (TGaxis puts a
 * title with offset 0 next to the widest label): the labels as TGaxis writes them in the usual cases (see LabelTexts). Labels of the
 * pad that HideClippedLabels dropped still count, as they do for TGaxis.
 */
//**************************************************************************************************
double_t PlotPainter::MaxLabelWidth(TPad* pad, const TAxis* axis, char axisLabel)
{
  return MaxLabelWidth(pad, axis, LabelValues(pad, axis, axisLabel), (axisLabel == 'X') ? pad->GetLogx() : pad->GetLogy());
}

//**************************************************************************************************
/**
 * Width in pixels of the widest of the labels at the given values (as TGaxis writes them, see LabelTexts).
 */
//**************************************************************************************************
double_t PlotPainter::MaxLabelWidth(TPad* pad, const TAxis* axis, const vector<double_t>& values, bool isLog)
{
  if (axis->GetLabelSize() <= 0.f) return 0.;
  pad->cd();  // texts are measured in the current pad
  double_t width{};
  for (const string& text : LabelTexts(axis, values, isLog)) {
    width = std::max(width, LabelWidth(pad, axis, text));
  }
  return width;
}

//**************************************************************************************************
/**
 * Width in pixels of a label text of an axis.
 */
//**************************************************************************************************
double_t PlotPainter::LabelWidth(TPad* pad, const TAxis* axis, const string& text)
{
  TLatex label(0, 0, text.data());
  label.SetTextFont(axis->GetLabelFont());
  label.SetTextSize(axis->GetLabelSize());
  return static_cast<double_t>(std::get<0>(GetTextDimensions(label, pad)));
}

//**************************************************************************************************
/**
 * The texts of the labels at the given values as TGaxis writes them in the usual cases: decades of a log axis as 1, 10 and
 * 10^{n} (without exponent as numbers), the labels between them (MoreLogLabels) as 2, 20 and 2#times10^{n}, values beyond the maximum
 * number of digits with the common power of ten taken out, a minus sign as #minus.
 */
//**************************************************************************************************
vector<string> PlotPainter::LabelTexts(const TAxis* axis, const vector<double_t>& values, bool isLog)
{
  double_t largest{};
  for (double_t value : values) {
    largest = std::max(largest, std::abs(value));
  }
  const int32_t maxDigits = (axis->GetNdivisions() / 1000000 > 0) ? axis->GetNdivisions() / 1000000 : TGaxis::GetMaxDigits();
  // the power of ten TGaxis takes out of the labels (a multiple of 3, TGaxis::PaintAxis): for labels finer than maxDigits decimals below
  // 1, for more digits than maxDigits the smallest one leaving at most maxDigits - 1 digits, for fewer than -maxDigits the largest one
  // leaving at least 10^(2 - maxDigits)
  int32_t exponent{};
  if (!isLog && !axis->GetNoExponent() && largest > 0.) {
    constexpr double_t epsilon = 1e-5;
    const double_t step = (values.size() > 1) ? std::abs(values[1] - values[0]) : 0.;
    if (step > 0. && step < TMath::Power(10., -maxDigits) && std::log10(largest) + epsilon < 0.) {
      int32_t digits = std::abs(static_cast<int32_t>(std::log10(largest) + epsilon));
      if (digits % 3 == 1) {
        digits += 2;
      } else if (digits % 3 == 2) {
        digits += 1;
      }
      exponent = -digits;
    } else {
      const int32_t nDigits = static_cast<int32_t>(((largest >= 1.) ? std::log10(largest) : std::log10(largest * 0.0001)) + epsilon) + 1;
      double_t shown = largest;
      if (nDigits > maxDigits) {
        do {
          ++exponent;
          shown /= 10.;
        } while (exponent % 3 != 0 || shown > TMath::Power(10., maxDigits - 1));
      } else if (nDigits < -maxDigits) {
        do {
          --exponent;
          shown *= 10.;
        } while (exponent % 3 != 0 || shown < TMath::Power(10., 2 - maxDigits));
      }
    }
  }
  const double_t factor = TMath::Power(10., exponent);
  vector<string> texts;
  texts.reserve(values.size());
  for (double_t value : values) {
    string text;
    if (isLog) {
      // a power of ten, or k times one with MoreLogLabels (TGaxis::PaintAxis: %f and %g without exponent)
      const auto decade = static_cast<int32_t>(std::floor(std::log10(value) + 1e-9));
      const auto k = static_cast<int32_t>(std::lround(value / TMath::Power(10., decade)));
      if (k == 1 && (decade == 0 || decade == 1)) {
        text = (decade == 0) ? "1" : "10";
      } else if (k == 1 && axis->GetNoExponent()) {
        text = TString::Format("%f", value).Data();
        if (text.find('.') != string::npos) text.erase(text.find_last_not_of('0') + 1);
        if (text.back() == '.') text.pop_back();
      } else if (k == 1) {
        text = fmt::format("10^{{{}}}", decade);
      } else if (axis->GetNoExponent()) {
        text = TString::Format("%g", value).Data();
      } else {
        text = (decade == 0) ? std::to_string(k) : ((decade == 1) ? std::to_string(10 * k) : fmt::format("{}#times10^{{{}}}", k, decade));
      }
    } else {
      text = fmt::format("{:g}", value / factor);  // (the values of LabelValues, 0 where the steps miss it by rounding)
    }
    texts.emplace_back(TString(text).ReplaceAll("-", "#minus").Data());  // as TGaxis writes a minus sign
  }
  return texts;
}

//**************************************************************************************************
/**
 * A value a PanelLayout set for a pad (see Plot::Pad::mLayoutValues): the pad's own, else that of pad 0.
 */
//**************************************************************************************************
optional<float_t> PlotPainter::LayoutValue(const Plot::Pad& pad, const Plot::Pad& padDefaults, Plot::Pad::layout_values_t::value_t value)
{
  if (!value) return std::nullopt;
  return (pad.mLayoutValues.*value) ? pad.mLayoutValues.*value : padDefaults.mLayoutValues.*value;
}

//**************************************************************************************************
/**
 * The records of data kept by its object while it is prepared (the histogram a graph is drawn from, the axis titles of the input of a
 * projection) go with the object that replaces it, and are dropped with an object that is deleted (a later object at its address is
 * another one): every replacement and deletion of data goes through these.
 */
//**************************************************************************************************
void PlotPainter::MoveRecords(const TObject* from, const TObject* to)
{
  auto move = [&](auto& records) {
    if (auto node = records.extract(from)) {
      node.key() = to;
      records.insert(std::move(node));
    }
  };
  move(mSourceHists);
  move(mProjectionAxisTitles);
}
void PlotPainter::DropRecords(const TObject* obj)
{
  mSourceHists.erase(obj);
  mFlowContents.erase(obj);
  mProjectionAxisTitles.erase(obj);
}

//**************************************************************************************************
/**
 * Replaces a profile by the histogram of its means (errors as set by its error option); returns whether data was a profile.
 */
//**************************************************************************************************
bool PlotPainter::ProfileMeans(data_ptr_t& data)
{
  auto replace = [&](auto* profile, auto* means) {
    means->SetDirectory(nullptr);
    means->SetBit(kCanDelete, profile->TestBit(kCanDelete));  // owned by the pad as the profile it replaces
    means->SetName(profile->GetName());
    CopyStyle(*profile, *means);  // the projections take labels and titles, not the style
    MoveRecords(profile, means);
    delete profile;
    data = means;
    return true;
  };
  if (auto* profile = std::get_if<TProfile*>(&data)) return replace(*profile, static_cast<TH1*>((*profile)->ProjectionX("means")));
  if (auto* profile = std::get_if<TProfile2D*>(&data)) return replace(*profile, static_cast<TH2*>((*profile)->ProjectionXY("means")));
  if (auto* hist = std::get_if<TH3*>(&data)) {
    if (auto* profile = dynamic_cast<TProfile3D*>(*hist)) return replace(profile, static_cast<TH3*>(profile->ProjectionXYZ("means")));
  }
  return false;
}

//**************************************************************************************************
/**
 * The settings of an axis in pad 0 and in the pad, in this order (those of the pad override): only the ones that exist.
 */
//**************************************************************************************************
vector<const Plot::Pad::Axis*> PlotPainter::AxisSettings(const Plot::Pad& pad, const Plot::Pad& padDefaults, char axisLabel)
{
  vector<const Plot::Pad::Axis*> settings;
  for (const Plot::Pad* curPad : {&padDefaults, &pad}) {
    if (auto axis = curPad->GetAxes().find(axisLabel); axis != curPad->GetAxes().end()) {
      settings.push_back(&axis->second);
    }
  }
  return settings;
}

//**************************************************************************************************
/**
 * The lower end of the range of an axis as the frame uses it: none if it is at or below zero on a log axis, which cannot show it.
 */
//**************************************************************************************************
optional<double_t> PlotPainter::MinRange(const Plot::Pad& pad, const Plot::Pad& padDefaults, char axisLabel)
{
  optional<double_t> min;
  for (const auto* axis : AxisSettings(pad, padDefaults, axisLabel)) {
    if (axis->GetMinRange()) min = axis->GetMinRange();
  }
  return (IsLog(pad, padDefaults, axisLabel).value_or(false) && min && *min <= 0.) ? nullopt : min;
}

//**************************************************************************************************
/**
 * Whether an axis is set to log for the pad (or for all pads in pad 0); none if it is not set.
 */
//**************************************************************************************************
optional<bool> PlotPainter::IsLog(const Plot::Pad& pad, const Plot::Pad& padDefaults, char axisLabel)
{
  optional<bool> log;
  for (const auto* axis : AxisSettings(pad, padDefaults, axisLabel)) {
    if (axis->GetLog()) log = axis->GetLog();
  }
  return log;
}

//**************************************************************************************************
/**
 * The upper end of the range of an axis as set for the pad (or for all pads in pad 0).
 */
//**************************************************************************************************
optional<double_t> PlotPainter::MaxRange(const Plot::Pad& pad, const Plot::Pad& padDefaults, char axisLabel)
{
  optional<double_t> max;
  for (const auto* axis : AxisSettings(pad, padDefaults, axisLabel)) {
    if (axis->GetMaxRange()) max = axis->GetMaxRange();
  }
  return max;
}

//**************************************************************************************************
/**
 * Places a z title with offset 0 next to the widest label of its axis, one title height beyond it: the vertical z axis of a 3D view
 * (labels left of it) and a colour scale (labels right of it). TGaxis places such titles itself only on the side of an ordinary y axis
 * (TGaxis::PaintAxis adds the label width without the side, so the title of a colour scale lands on its labels), so the offset is set
 * from the widest label of the given ranges (minimum, maximum, log: a 3d histogram has its binned z axis and its contents on the scale,
 * which share the title offset). Called once the pad is painted, when the ranges are final. Returns whether the offset was set.
 */
//**************************************************************************************************
bool PlotPainter::PlaceZTitle(TPad* pad, TAxis* zAxis, const vector<label_range_t>& ranges)
{
  if (zAxis->GetTitleOffset() != 0.f || TString(zAxis->GetTitle()).IsWhitespace() || zAxis->GetTitleSize() <= 0.f) return false;
  const auto [padWidthPixel, padHeightPixel] = PadSizePixel(pad);
  if (padWidthPixel <= 0. || padHeightPixel <= 0.) return false;
  const bool pixelFont = zAxis->GetTitleFont() % 10 == 3;
  // TGaxis puts the title of a vertical axis at 1.6 * offset * title size from it, the size read as a fraction of the pad width
  const double_t unit = 1.6 * (pixelFont ? zAxis->GetTitleSize() * mScale : zAxis->GetTitleSize() * padWidthPixel);
  const double_t titleHeight = TextHeightPixel(zAxis->GetTitleFont(), zAxis->GetTitleSize(), pad);
  double_t labels{};
  for (const auto& [min, max, isLog] : ranges) {
    if (isLog && !(min > 0.)) continue;
    const double_t padMin = ToPad(min, isLog);
    const double_t padMax = ToPad(max, isLog);
    if (padMax > padMin) labels = std::max(labels, MaxLabelWidth(pad, zAxis, LabelValues(zAxis, padMin, padMax, isLog), isLog));
  }
  zAxis->SetTitleOffset(static_cast<float_t>((labels + titleHeight) / unit));
  return true;
}

//**************************************************************************************************
/**
 * The data of a pad that defines its axis frame (without a frame input): the most recently added data marked SetDefinesFrame, else the
 * first; an empty graph (also a 1d TEfficiency without events, drawn as the graph it makes) is not drawn and has no ranges, so the frame
 * then comes from the first data that is not empty (if there is any).
 */
//**************************************************************************************************
template <class DataPtr>
size_t PlotPainter::FrameDataIndex(const vector<DataPtr>& data, const data_buffer_t& dataBuffer)
{
  auto framePos = std::find_if(data.rbegin(), data.rend(), [](const auto& curData) { return curData->GetDefinesFrame(); });
  size_t frameDataID = (framePos != data.rend()) ? static_cast<size_t>((framePos.base() - 1) - data.begin()) : 0u;
  auto isEmptyGraph = [&](size_t dataID) {
    const auto& curData = data[dataID];
    if (curData->GetType() == "ratio") return false;
    TObject* input = Input(*curData, dataBuffer);
    if (auto* graph2d = dynamic_cast<TGraph2D*>(input)) return graph2d->GetN() == 0;
    if (auto* efficiency = dynamic_cast<TEfficiency*>(input); efficiency && efficiency->GetDimension() == 1) {
      const TH1* total = efficiency->GetTotalHistogram();  // its graph has a point for every bin with events
      for (int32_t bin = 1; bin <= total->GetNbinsX(); ++bin) {
        if (total->GetBinContent(bin) > 0.) return false;
      }
      return true;
    }
    auto* graph = dynamic_cast<TGraph*>(input);
    return graph && graph->GetN() == 0 && !dynamic_cast<TGraphPolar*>(graph);
  };
  if (isEmptyGraph(frameDataID)) {
    for (size_t dataID = 0; dataID < data.size(); ++dataID) {
      if (!isEmptyGraph(dataID)) return dataID;
    }
  }
  return frameDataID;
}

//**************************************************************************************************
/**
 * The input of data from the buffer of the inputs, by data source and name with the suffix of its data info (nullptr if it is not there).
 */
//**************************************************************************************************
TObject* PlotPainter::Input(const string& source, const string& key, const data_buffer_t& dataBuffer)
{
  auto inputs = dataBuffer.find(source);
  if (inputs == dataBuffer.end()) return nullptr;
  auto item = inputs->second.find(key);
  return (item == inputs->second.end()) ? nullptr : item->second.get();
}

//**************************************************************************************************
/**
 * A copy of an input to draw (see GetDataClone; nullopt for none), named as in messages (the drawn object gets its full name in DrawItem).
 */
//**************************************************************************************************
optional<data_ptr_t> PlotPainter::InputClone(TObject* input, const string& messageName, const optional<Plot::Pad::Data::proj_info_t>& projInfo, bool keepStoredRanges)
{
  if (!input) return nullopt;
  optional<data_ptr_t> clone = GetDataClone(input, projInfo, keepStoredRanges);
  if (clone) {
    std::visit([&](auto* ptr) { ptr->SetName(messageName.data()); }, *clone);
  }
  return clone;
}

//**************************************************************************************************
/**
 * A copy of the denominator of a ratio to draw (see InputClone).
 */
//**************************************************************************************************
optional<data_ptr_t> PlotPainter::DenominatorClone(const Plot::Pad::Ratio& ratio, const data_buffer_t& dataBuffer)
{
  const string& source = ratio.GetDenomDataSource();
  TObject* input = Input(source, ratio.GetDenomName() + ratio.GetDenomDataInfo().GetNameSuffix(), dataBuffer);
  return InputClone(input, DataName(ratio.GetDenomName(), source), ratio.GetDenomProjInfo());
}

//**************************************************************************************************
/**
 * Whether the colour axis of a pad is the contents of a 3d histogram (C), not its z axis: its frame is a 3d histogram (or profile),
 * not projected. Known before the pad is painted, for the z groups (see PlotManager::ApplySharedAxes); GetContentScales gives the pads
 * as painted.
 */
//**************************************************************************************************
bool PlotPainter::IsContentScale(const Plot::Pad& pad, const data_buffer_t& dataBuffer)
{
  const auto& data = pad.GetData();
  const Plot::Pad::Data* frame = (pad.GetFrame()) ? pad.GetFrame().get() : ((data.empty()) ? nullptr : data[FrameDataIndex(data, dataBuffer)].get());
  if (!frame || frame->GetProjInfo()) return false;
  const TObject* input = Input(*frame, dataBuffer);
  return input && input->InheritsFrom(TH3::Class());
}

//**************************************************************************************************
/**
 * Draws a ColorScale() cell of a layout: the colour scale of the z group of the panel it shows, a copy of the scale of the first panel
 * of the group (its range, contours, palette and log setting, which the group shares), along the frames the cell spans.
 */
//**************************************************************************************************
void PlotPainter::DrawColorScaleCell(TCanvas* canvas, Plot& plot, uint8_t padID)
{
  Plot::Pad& cell = plot[padID];
  const uint8_t shown = *cell.GetColorScaleOf();
  if (shown == 0) {
    logger::warning("Pad {} is the cell of a colour scale and stays empty: no panel left of it, name one with ColorScale(padID).", padID);
    return;
  }
  // a pad number that names no panel: a pad the plot does not have, another colour scale cell or an empty cell
  if (auto other = plot.GetPads().find(shown); other == plot.GetPads().end() || other->second.GetColorScaleOf() || other->second.GetIsEmptyCell()) {
    logger::warning("Pad {} is the cell of a colour scale and stays empty: pad {} named by its ColorScale({}) is no panel of the plot.", padID, shown, shown);
    return;
  }
  const vector<uint8_t> alone{shown};  // a panel in no z group: the cell shows its own scale
  const vector<uint8_t>* group{&alone};
  for (const auto& members : mSharedAxes['Z']) {
    if (std::find(members.begin(), members.end(), shown) != members.end()) group = &members;
  }
  TPad* memberPad{nullptr};
  TH1* source{nullptr};
  // the first panel with a scale, one of a 2d map before one of a 3d histogram (whose log z is its binned axis, not its colours)
  for (uint8_t member : *group) {
    auto frame = mScaleHists.find(member);
    auto* pad = (frame != mScaleHists.end()) ? dynamic_cast<TPad*>(canvas->GetPrimitive(("Pad_" + std::to_string(member)).data())) : nullptr;
    if (!pad) continue;
    const bool isContent = mContentScales.count(member) > 0;
    if (!memberPad || !isContent) {
      memberPad = pad;
      source = frame->second;
    }
    if (!isContent) break;
  }
  if (!memberPad) {
    logger::warning("Pad {} is the cell of a colour scale and stays empty: no panel of the z group of pad {} draws a 2d histogram, graph or function, or a 3d histogram.", padID, shown);
    return;
  }
  const Plot::Pad& defaults = plot[0];
  canvas->cd();
  auto* cellPad = new TPad(("Pad_" + std::to_string(padID)).data(), "", cell.GetXLow().value_or(0.), cell.GetYLow().value_or(0.), cell.GetXUp().value_or(1.), cell.GetYUp().value_or(1.));
  cellPad->SetNumber(padID);
  cellPad->SetFillStyle(0);
  cellPad->SetFrameFillStyle(0);
  cellPad->SetFrameLineColor(TColor::GetColorTransparent(kBlack, 0.f));
  cellPad->SetFrameLineWidth(0);
  cellPad->SetTopMargin(get_first_or(0.1f, cell.GetMarginTop(), defaults.GetMarginTop()));
  cellPad->SetBottomMargin(get_first_or(0.1f, cell.GetMarginBottom(), defaults.GetMarginBottom()));
  // a frame of one pixel at the left edge (ROOT needs one to draw the histogram the scale belongs to)
  const double_t cellWidthPixel = PadSizePixel(cellPad).first;
  cellPad->SetLeftMargin(0.);
  cellPad->SetRightMargin(1. - 1. / std::max(cellWidthPixel, 2.));
  const bool contentScale = mContentScales.count(static_cast<uint8_t>(memberPad->GetNumber())) > 0;
  cellPad->SetLogz(!contentScale && memberPad->GetLogz());  // ROOT colours the boxes of a 3d histogram linearly (the log z of its pad is the binned z)
  cellPad->Draw();
  cellPad->cd();
  // the setup of the panel (its palette): put in front of the scale once it is drawn, since drawing it without SAME clears the pad
  TExec* cellSetup{nullptr};
  if (auto* setup = dynamic_cast<TExec*>(memberPad->GetListOfPrimitives()->FindObject(("setup_pad_" + std::to_string(memberPad->GetNumber())).data()))) {
    cellSetup = new TExec(("setup_pad_" + std::to_string(padID)).data(), setup->GetTitle());
    cellSetup->SetBit(kCanDelete);
    cellSetup->Exec();
  }
  // the histogram of the scale has no cells to paint: its x axis lies beyond the frame (only its z axis is shown); the scale of a 3d histogram
  // (its contents) is that of a 2d histogram with its range, colour levels and the look of its scale (the title after ';' of its z title)
  TH1* scale{};
  const string scaleName = fmt::format("color_scale_pad_{}", padID);
  if (contentScale) {
    scale = new TH2D(scaleName.data(), "", 1, 0., 1., 1, 0., 1.);
    scale->SetDirectory(nullptr);
    scale->SetStats(false);
    scale->SetMinimum(source->GetMinimum());
    scale->SetMaximum(source->GetMaximum());
    if (source->TestBit(TH1::kUserContour)) {
      vector<double_t> levels(static_cast<size_t>(source->GetContour()));
      source->GetContour(levels.data());
      scale->SetContour(static_cast<int32_t>(levels.size()), levels.data());
    } else {
      scale->SetContour(source->GetContour());
    }
    // as the scale in the panel (StyleContentScale): ROOT's look of a z axis in the text of the panel, then that of 'C' (the look set on 'Z'
    // belongs to the binned z axis)
    const auto& member = plot[static_cast<uint8_t>(memberPad->GetNumber())];
    TAxis* scaleZ = scale->GetZaxis();
    scaleZ->ResetAttAxis("Z");
    scaleZ->SetTitleOffset(0.f);
    if (auto textFont = get_first(member.GetDefaultTextFont(), defaults.GetDefaultTextFont())) {
      scaleZ->SetTitleFont(*textFont);
      scaleZ->SetLabelFont(*textFont);
    }
    if (auto textColor = get_first(member.GetDefaultTextColor(), defaults.GetDefaultTextColor())) {
      scaleZ->SetTitleColor(textColor->ToIndex());
      scaleZ->SetLabelColor(textColor->ToIndex());
    }
    ApplyContentLook(scaleZ, member, defaults, get_first(member.GetDefaultTextAlpha(), defaults.GetDefaultTextAlpha()), false);
    // with pixel fonts the sizes of the panel's scale (its text size, the layout's title size, then those of 'C'), as below for a 2d scale
    const bool pixelLabels = scaleZ->GetLabelFont() % 10 == 3;
    const bool pixelTitle = scaleZ->GetTitleFont() % 10 == 3;
    const auto textSize = get_first(member.GetDefaultTextSize(), defaults.GetDefaultTextSize());
    const auto titleSize = LayoutValue(member, defaults, &Plot::Pad::layout_values_t::titleSize);
    if (textSize && pixelLabels) scaleZ->SetLabelSize(*textSize);
    if (titleSize && pixelTitle) scaleZ->SetTitleSize(*titleSize);
    for (const auto* content : AxisSettings(member, defaults, 'C')) {
      if (content->GetLabelSize() && pixelLabels) scaleZ->SetLabelSize(*content->GetLabelSize());
      if (content->GetTitleSize() && pixelTitle) scaleZ->SetTitleSize(*content->GetTitleSize());
    }
    TString title = source->GetZaxis()->GetTitle();
    title.Remove(0, (title.Index(";") >= 0) ? title.Index(";") + 1 : title.Length());
    scale->GetZaxis()->SetTitle(title);
  } else {
    scale = static_cast<TH1*>(source->Clone(scaleName.data()));
  }
  scale->SetDirectory(nullptr);
  scale->SetBit(kCanDelete);
  delete scale->GetListOfFunctions()->Remove(scale->GetListOfFunctions()->FindObject("palette"));
  scale->GetXaxis()->Set(scale->GetNbinsX(), 1e300, 2e300);
  for (TAxis* axis : {scale->GetXaxis(), scale->GetYaxis()}) {
    axis->SetLabelSize(0.f);
    axis->SetTickLength(0.f);
    axis->SetTitle("");
    axis->SetAxisColor(TColor::GetColorTransparent(kBlack, 0.f));
  }
  // the sizes of the scale are those of the cell (relative to its pad), unless the panel has pixel fonts
  TAxis* zAxis = scale->GetZaxis();
  optional<float_t> titleSize, labelSize, titleOffset, labelOffset, scaleOffset, scaleWidth;
  for (const auto* axis : AxisSettings(cell, defaults, 'Z')) {
    if (axis->GetTitleSize()) titleSize = axis->GetTitleSize();
    if (axis->GetLabelSize()) labelSize = axis->GetLabelSize();
    if (axis->GetTitleOffset()) titleOffset = axis->GetTitleOffset();
    if (axis->GetLabelOffset()) labelOffset = axis->GetLabelOffset();
    if (axis->GetColorScaleOffset()) scaleOffset = axis->GetColorScaleOffset();
    if (axis->GetColorScaleWidth()) scaleWidth = axis->GetColorScaleWidth();
  }
  if (!labelSize) labelSize = get_first(cell.GetDefaultTextSize(), defaults.GetDefaultTextSize());
  if (zAxis->GetTitleFont() % 10 != 3) {
    if (titleSize) zAxis->SetTitleSize(*titleSize);
    if (titleOffset) zAxis->SetTitleOffset(*titleOffset);
  }
  if (zAxis->GetLabelFont() % 10 != 3) {
    if (labelSize) zAxis->SetLabelSize(*labelSize);
    if (labelOffset) zAxis->SetLabelOffset(*labelOffset);
  }
  // TGaxis draws ticks as long as a fraction of the axis, across it in units of the width of the pad: with that fraction scaled they are
  // as long in the narrow pad of the cell as in a panel with a scale of its own (Panel().ColorScale(), which is wider by the cell)
  const double_t tickUnitPanel = (1. - memberPad->GetTopMargin() - memberPad->GetBottomMargin()) * (memberPad->GetAbsWNDC() + cellPad->GetAbsWNDC());
  const double_t tickUnitCell = (1. - cellPad->GetTopMargin() - cellPad->GetBottomMargin()) * cellPad->GetAbsWNDC();
  if (tickUnitCell > 0.) zAxis->SetTickLength(static_cast<float_t>(zAxis->GetTickLength() * tickUnitPanel / tickUnitCell));
  scale->Draw("COLZ");
  if (cellSetup) cellPad->GetListOfPrimitives()->AddFirst(cellSetup);
  cellPad->PaintModified();
  PlaceZTitle(cellPad, zAxis, {{scale->GetMinimum(), scale->GetMaximum(), static_cast<bool>(cellPad->GetLogz())}});
  if (auto* palette = dynamic_cast<TPave*>(scale->GetListOfFunctions()->FindObject("palette"))) {
    palette->SetX1NDC(scaleOffset.value_or(0.005f));
    palette->SetX2NDC(scaleOffset.value_or(0.005f) + scaleWidth.value_or(0.045f));
    palette->ConvertNDCtoPad();
  }
  cellPad->Modified();
}

//**************************************************************************************************
/**
 * Draws the title of the x axis (y axis) once for a row (column) of touching panels, if all of them show the same one: along the
 * frames of all of them, aligned as TGaxis aligns the title of one axis (at its end, centred with SetTitleCenter) and at the
 * distance TGaxis keeps from the axis. The titles of the panels themselves are removed.
 */
//**************************************************************************************************
void PlotPainter::DrawCommonTitle(TCanvas* canvas, char axisLabel, const vector<uint8_t>& pads, size_t index)
{
  const bool isX = (axisLabel == 'X');
  vector<std::pair<TPad*, TAxis*>> members;
  for (uint8_t padID : pads) {
    auto frame = mFrameHists.find(padID);
    auto* pad = dynamic_cast<TPad*>(canvas->GetPrimitive(("Pad_" + std::to_string(padID)).data()));
    if (frame == mFrameHists.end() || !pad) return;  // a panel without flat frame: every panel keeps its title
    members.emplace_back(pad, (isX != IsHBarFrame(pad, frame->second)) ? frame->second->GetXaxis() : frame->second->GetYaxis());
  }
  const string title = members.front().second->GetTitle();
  for (const auto& [pad, axis] : members) {
    if (title.empty() || title != axis->GetTitle() || axis->GetTitleSize() <= 0.f) return;  // panels with titles of their own keep them
  }
  // the frames of the members in NDC of the canvas, and the distance of the title from the axis in pixels (see TGaxis::PaintAxis)
  double_t low = 1., high = 0., axisPosition = 1.;
  double_t distance{};
  for (const auto& [pad, axis] : members) {
    const double_t x0 = pad->GetAbsXlowNDC() + pad->GetLeftMargin() * pad->GetAbsWNDC();
    const double_t x1 = pad->GetAbsXlowNDC() + (1. - pad->GetRightMargin()) * pad->GetAbsWNDC();
    const double_t y0 = pad->GetAbsYlowNDC() + pad->GetBottomMargin() * pad->GetAbsHNDC();
    const double_t y1 = pad->GetAbsYlowNDC() + (1. - pad->GetTopMargin()) * pad->GetAbsHNDC();
    low = std::min(low, isX ? x0 : y0);
    high = std::max(high, isX ? x1 : y1);
    axisPosition = std::min(axisPosition, isX ? y0 : x0);
    const auto [padWidthPixel, padHeightPixel] = PadSizePixel(pad);
    const bool pixelFont = axis->GetTitleFont() % 10 == 3;
    const double_t charHeight = pixelFont ? axis->GetTitleSize() * mScale : axis->GetTitleSize() * (isX ? padHeightPixel : padWidthPixel);
    double_t offset = axis->GetTitleOffset();
    if (isX) {
      if (offset == 0.) offset = gStyle->GetTitleOffset("X");
      distance = std::max(distance, 1.6 * charHeight * offset);
    } else if (offset == 0.) {
      distance = std::max(distance, charHeight + MaxLabelWidth(pad, axis, axisLabel));
    } else {
      distance = std::max(distance, 1.6 * charHeight * offset);
    }
  }
  TAxis* first = members.front().second;
  TPad* firstPad = members.front().first;
  const bool center = first->TestBit(TAxis::kCenterTitle);
  const double_t along = center ? 0.5 * (low + high) : high;
  const double_t canvasWidthPixel = canvas->GetWw();
  const double_t canvasHeightPixel = canvas->GetWh();
  const double_t across = isX ? axisPosition - distance / canvasHeightPixel : axisPosition - distance / canvasWidthPixel;
  auto* text = new TLatex(isX ? along : across, isX ? across : along, title.data());
  text->SetName(fmt::format("common_title_{}_{}", axisLabel, index).data());
  text->SetNDC();
  // as a pixel font (unscaled, see ApplyScale), so that the size does not depend on the canvas
  const double_t sizePixel = TextHeightPixel(first->GetTitleFont(), first->GetTitleSize(), firstPad) / mScale;
  text->SetTextFont(first->GetTitleFont() / 10 * 10 + 3);
  text->SetTextSize(static_cast<float_t>(sizePixel));
  text->SetTextColor(first->GetTitleColor());
  text->SetTextAlign(center ? 22 : 32);
  if (!isX) text->SetTextAngle(90.);
  text->SetBit(kCanDelete);
  canvas->cd();
  text->Draw();
  // the panels lose their own titles (also the copies of their frames that redraw the axes): on the frame the axis found above (with
  // HBAR the histogram's y axis is the horizontal one), on a copy the one holding the title (the copy of an HBAR frame has swapped axes)
  for (const auto& [pad, axis] : members) {
    const string frameName = "axis_hist_pad_" + std::to_string(pad->GetNumber());
    for (TObject* primitive : *pad->GetListOfPrimitives()) {
      auto* hist = dynamic_cast<TH1*>(primitive);
      if (!hist || frameName != hist->GetName()) continue;
      TAxis* own = (hist == axis->GetParent()) ? axis : (isX ? hist->GetXaxis() : hist->GetYaxis());
      TAxis* other = (own == hist->GetXaxis()) ? hist->GetYaxis() : hist->GetXaxis();
      ((hist == axis->GetParent() || title == own->GetTitle() || title != other->GetTitle()) ? own : other)->SetTitle("");
    }
    pad->Modified();
  }
}

//**************************************************************************************************
/**
 * Interpreter command for the setup of a pad (run at every paint): the commands on the histogram of that name in the pad, named h.
 */
//**************************************************************************************************
string PlotPainter::HistCommand(const string& histName, const string& commands)
{
  return fmt::format(" if (auto* h = dynamic_cast<TH1*>(gPad->GetPrimitive({}))) {{{} }}", CppQuoted(histName), commands);
}

//**************************************************************************************************
/**
 * A text as C++ string literal for interpreted code: in quotes, with its quotes and backslashes escaped.
 */
//**************************************************************************************************
string PlotPainter::CppQuoted(const string& text)
{
  string quoted = "\"";
  for (const char c : text) {
    if (c == '\n' || c == '\r') {  // a string literal cannot span lines
      quoted += (c == '\n') ? "\\n" : "\\r";
      continue;
    }
    if (c == '"' || c == '\\') quoted += '\\';
    quoted += c;
  }
  return quoted + '"';
}

//**************************************************************************************************
/**
 * Width and height of a pad in pixels.
 */
//**************************************************************************************************
std::pair<double_t, double_t> PlotPainter::PadSizePixel(const TVirtualPad* pad)
{
  return {pad->GetWw() * pad->GetAbsWNDC(), pad->GetWh() * pad->GetAbsHNDC()};
}

//**************************************************************************************************
/**
 * Width and height of a pad in whole pixels, as ROOT takes them to convert a text size relative to the pad (by the smaller of both).
 */
//**************************************************************************************************
std::pair<double_t, double_t> PlotPainter::TextPadSizePixel(const TVirtualPad* pad)
{
  return {pad->XtoPixel(pad->GetX2()), pad->YtoPixel(pad->GetY1())};
}

//**************************************************************************************************
/**
 * Height in pixels of a text in the pad: a pixel size (precision 3) is stored unscaled (ApplyScale multiplies it later),
 * a size relative to the pad already scales with it.
 */
//**************************************************************************************************
double_t PlotPainter::TextHeightPixel(int16_t textFont, float_t textSize, const TVirtualPad* pad) const
{
  if (textFont % 10 > 2) return mScale * textSize;
  const auto [width, height] = TextPadSizePixel(pad);
  return static_cast<float_t>(textSize * std::min(width, height));
}

//**************************************************************************************************
/**
 * Drops the empty groups of a text drawn by ROOT's TMathText (one with a backslash), on which it crashes.
 */
//**************************************************************************************************
void PlotPainter::DropEmptyGroups(string& text)
{
  if (text.find('\\') == string::npos || text.find('{') == string::npos) return;
  static const std::regex emptyGroup("\\{\\s*\\}");
  string result = text;
  while (std::regex_search(result, emptyGroup)) {
    result = std::regex_replace(result, emptyGroup, "");  // again for nested ones: {{}}
  }
  if (result == text) return;
  if (mReportedTexts.insert(text).second) {
    logger::warning("Text '{}' has an empty group {{}} and a backslash, on which ROOT crashes: drawn as '{}'.", text, result);
  }
  text = result;
}

//**************************************************************************************************
/**
 * Reports a setting that has no meaning where it is set, once per plot.
 */
//**************************************************************************************************
void PlotPainter::ReportIgnored(const string& setting, const string& reason, bool plural)
{
  if (mReportedIgnored.insert(setting).second) logger::warning("{} {} ignored: {}.", setting, (plural) ? "are" : "is", reason);
}
// of the data drawn: not for its copy that draws the frame, nor for an input prepared again (see Warn)
void PlotPainter::ReportIgnored(const item_state_t& state, const string& setting, const string& reason)
{
  if (state.padState.dataIndex != 0 && !state.repeated) ReportIgnored(setting, reason);
}

//**************************************************************************************************
/**
 * Warns about 1d histograms and graphs that lie entirely beyond one edge of the frame of a flat pad (called once the pad is updated,
 * so that its ranges are final): every bin or point with its error bars, a filled histogram, the area filled below a graph and its bars down to zero. Data beyond two edges is
 * not warned about, since its lines may cross the frame. At verbosity hint, for data partly in the frame: a hint at the bins (not empty)
 * or points within the x range of the frame whose values lie above or below it, cut off. One pass over the bins or points of each item.
 */
//**************************************************************************************************
void PlotPainter::ReportOutsideFrame(TPad* pad) const
{
  const bool countCut = !logger::muted() && logger::detail::verbosity() >= logger::detail::level::hint;
  // values at a range end are on the frame, also when they come back from a log axis a rounding error beyond it
  const auto countFrame = CountedFrame(pad);
  const double_t xMin = countFrame[0], yMin = countFrame[1], xMax = countFrame[2], yMax = countFrame[3];
  // for the hints at how the data sits in the frame: where the points lie along x, and their values (only collected for the hints)
  size_t pointsInFrame{}, pointsAtStart{};
  double_t xFirst{std::numeric_limits<double_t>::max()}, xLast{std::numeric_limits<double_t>::lowest()};
  vector<double_t> values;
  bool hasReferenceLine{};
  constexpr double_t kStartOfAxis{0.1};  // of the x range of the frame
  for (TObjLink* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
    TObject* obj = link->GetObject();
    hasReferenceLine = hasReferenceLine || TString(obj->GetName()).BeginsWith("0:");
    // the data of the pad: named <number>:<name>
    const string name = obj->GetName();
    const size_t colon = name.find(':');
    const bool isData = colon != string::npos && colon != 0 && std::all_of(name.begin(), name.begin() + colon, [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
    if (!isData) continue;
    bool left{}, right{}, below{}, above{}, inside{};
    const auto add = [&](double_t x1, double_t x2, double_t y1, double_t y2) {
      if (x2 < xMin) {
        left = true;
      } else if (x1 > xMax) {
        right = true;
      } else if (y2 < yMin) {
        below = true;
      } else if (y1 > yMax) {
        above = true;
      } else {
        inside = true;
      }
    };
    // the values within the x range of the frame, and those cut off at its top or bottom
    frame_count_t counted;
    double_t lowestCut{std::numeric_limits<double_t>::max()}, highestCut{std::numeric_limits<double_t>::lowest()};  // of the values cut off
    const auto count = [&](double_t x, double_t y) {
      counted.Add(x, y, countFrame, pad->GetLogy());
      if (x < xMin || x > xMax || !std::isfinite(y)) return;
      if (y > yMax) highestCut = std::max(highestCut, y);
      if (y < yMin && (!pad->GetLogy() || y > 0.)) lowestCut = std::min(lowestCut, y);
      if (y < yMin || y > yMax) return;
      ++pointsInFrame;
      if (x <= xMin + kStartOfAxis * (xMax - xMin)) ++pointsAtStart;
      xFirst = std::min(xFirst, x);
      xLast = std::max(xLast, x);
      values.push_back(y);
    };
    string unit;
    if (auto* hist = dynamic_cast<TH1*>(obj); hist && hist->GetDimension() == 1) {
      unit = "bins";
      const bool filled = hist->GetFillStyle() != 0 && hist->GetFillColor() != 0;
      for (int32_t bin = hist->GetXaxis()->GetFirst(); bin <= hist->GetXaxis()->GetLast() && (!inside || countCut); ++bin) {  // the bins drawn
        const double_t content = hist->GetBinContent(bin);
        if (!std::isfinite(content)) continue;
        if (countCut && content != 0.) count(hist->GetXaxis()->GetBinCenter(bin), content);
        double_t low = content - hist->GetBinErrorLow(bin);
        double_t high = content + hist->GetBinErrorUp(bin);
        if (filled) {
          low = std::min(low, 0.);
          high = std::max(high, 0.);
        }
        add(hist->GetXaxis()->GetBinLowEdge(bin), hist->GetXaxis()->GetBinUpEdge(bin), low, high);
      }
    } else if (auto* graph = dynamic_cast<TGraph*>(obj)) {
      // a band or boxes lie within the error bars of the points, a filled area or bars reach from the points to their base
      unit = "points";
      const optional<double_t> base = FillBase(pad, graph, link->GetOption());
      for (int32_t i = 0; i < graph->GetN() && (!inside || countCut); ++i) {
        const double_t x = graph->GetPointX(i);
        const double_t y = graph->GetPointY(i);
        if (countCut) count(x, y);
        const double_t low = y - std::max(graph->GetErrorYlow(i), 0.), high = y + std::max(graph->GetErrorYhigh(i), 0.);
        add(x - std::max(graph->GetErrorXlow(i), 0.), x + std::max(graph->GetErrorXhigh(i), 0.), (base) ? std::min(low, *base) : low, (base) ? std::max(high, *base) : high);
      }
    } else {
      continue;
    }
    auto definition = mDataDefinitions.find(obj);
    const string dataName = (definition != mDataDefinitions.end()) ? DataName(*definition->second) : name.substr(colon + 1);
    // (data wholly on one side of the frame gets the warning below instead)
    if ((inside || (left + right + below + above) != 1) && (counted.above || counted.below)) {
      string where = (counted.above) ? "above it" : "below it";
      if (counted.above && counted.below) where = fmt::format("above and below it ({} above)", counted.above);
      // how far they reach: the range that shows them
      string reach;
      if (highestCut > yMax) reach = fmt::format("up to {:.3g}", highestCut);
      if (lowestCut < yMin) reach += fmt::format("{}down to {:.3g}", (reach.empty()) ? "" : ", ", lowestCut);
      logger::hint("Plot {}: {} of the {} {} of data {} ({}) within the x range of the frame of pad {} lie {}: cut off{}.", mPlotLabel, counted.above + counted.below, counted.values, unit, name.substr(0, colon), dataName, pad->GetNumber(), where,
                   (reach.empty()) ? "" : fmt::format(" (they reach {}; the first data, or the data set with SetDefinesFrame, decides the frame: a Y range holding that shows them)", reach));
    }
    if (inside || (left + right + below + above) != 1) continue;
    const char* where = (left) ? "left of" : (right) ? "right of"
                                           : (below) ? "below"
                                                     : "above";
    logger::warning("Data {} lies entirely {} the frame of its pad (the first data, or the data set with SetDefinesFrame, decides the frame): nothing of it is visible.", dataName, where);
  }
  if (!countCut) return;
  // most points crowd at the start of a linear axis while the values span orders of magnitude: a log axis shows them
  constexpr size_t kEnoughPoints{10};
  constexpr double_t kCrowded{0.5}, kCrowdedY{0.8}, kSpanX{100.}, kSpanY{1000.};  // along y more: the tails of a peak lie low too
  if (!pad->GetLogx() && pointsInFrame >= kEnoughPoints && xFirst > 0. && xLast >= kSpanX * xFirst && pointsAtStart >= kCrowded * pointsInFrame) {
    logger::hint("Plot {}: {:.0f}% of the points of pad {} lie in the first tenth of its X axis while they span {:.3g} to {:.3g}: a log X axis (SetLog) spreads them.", mPlotLabel, 100. * pointsAtStart / pointsInFrame, pad->GetNumber(), xFirst, xLast);
  }
  if (!pad->GetLogy() && !hasReferenceLine && values.size() >= kEnoughPoints) {
    const auto [lowest, highest] = std::minmax_element(values.begin(), values.end());
    const auto atBottom = std::count_if(values.begin(), values.end(), [&](double_t value) { return value <= yMin + kStartOfAxis * (yMax - yMin); });
    const auto smallestPositive = std::min_element(values.begin(), values.end(), [](double_t a, double_t b) { return (a > 0.) && (b <= 0. || a < b); });
    if (*lowest >= 0. && *smallestPositive > 0. && *highest >= kSpanY * *smallestPositive && atBottom >= kCrowdedY * values.size()) {
      logger::hint("Plot {}: {:.0f}% of the values of pad {} lie in the lowest tenth of its Y axis while they span {:.3g} to {:.3g}: a log Y axis (SetLog) shows them.", mPlotLabel, 100. * atBottom / values.size(), pad->GetNumber(), *smallestPositive, *highest);
    }
  }
  // a pad with a reference line shows how close the values are to it: a few values far out that set the range hide that
  constexpr double_t kBulkOfHeight{0.25}, kFarOut{2.};
  if (hasReferenceLine && !pad->GetLogy() && values.size() >= kEnoughPoints) {
    std::sort(values.begin(), values.end());
    // the middle nine of ten values (with few values: all but the lowest and the highest)
    const double_t low = values[static_cast<size_t>(std::ceil(0.05 * (values.size() - 1)))], high = values[static_cast<size_t>(std::floor(0.95 * (values.size() - 1)))];
    const double_t bulk = high - low;
    if (bulk > 0. && bulk < kBulkOfHeight * (yMax - yMin) && (values.back() > high + kFarOut * bulk || values.front() < low - kFarOut * bulk)) {
      logger::hint("Plot {}: nine of ten values of pad {} lie between {:.3g} and {:.3g}, {:.0f}% of the height of its frame ({:.3g} to {:.3g}): a few values far out set the range; a Y range of about {:.3g} to {:.3g} shows the differences.", mPlotLabel, pad->GetNumber(), low, high,
                   100. * bulk / (yMax - yMin), yMin, yMax, low - 0.5 * bulk, high + 0.5 * bulk);
    }
  }
}

//**************************************************************************************************
/**
 * The value the fill of a graph drawn in a pad reaches to from its points: the base of the area filled below it (DrawFillBelow, the
 * polygon drawn for it starts there), zero for bars; none for a graph without such a fill.
 */
//**************************************************************************************************
optional<double_t> PlotPainter::FillBase(const TVirtualPad* pad, const TGraph* graph, TString option)
{
  if (graph->GetFillStyle() == 0 || graph->GetFillColor() == 0) return nullopt;
  option.ToUpper();
  if (option.Contains("B")) return 0.;
  const auto* area = dynamic_cast<TGraph*>(pad->GetListOfPrimitives()->FindObject((string("fill_") + graph->GetName()).data()));
  return (area && area->GetN() == graph->GetN() + 2) ? optional<double_t>{area->GetPointY(0)} : nullopt;
}

//**************************************************************************************************
/**
 * The frame of a pad the values are counted against, a billionth of its span wider (see the declaration).
 */
//**************************************************************************************************
std::array<double_t, 4> PlotPainter::CountedFrame(const TVirtualPad* pad)
{
  const double_t spanX = 1e-9 * (pad->GetUxmax() - pad->GetUxmin()), spanY = 1e-9 * (pad->GetUymax() - pad->GetUymin());
  return {FromPad(pad->GetUxmin() - spanX, pad->GetLogx()), FromPad(pad->GetUymin() - spanY, pad->GetLogy()), FromPad(pad->GetUxmax() + spanX, pad->GetLogx()), FromPad(pad->GetUymax() + spanY, pad->GetLogy())};
}

//**************************************************************************************************
/**
 * The values of a 1d histogram or graph drawn in a flat pad counted against its frame (see frame_count_t); nothing for other objects.
 */
//**************************************************************************************************
optional<PlotPainter::frame_count_t> PlotPainter::CountInFrame(const TObject* obj, const TVirtualPad* pad, bool hbar)
{
  auto frame = CountedFrame(pad);
  if (hbar) frame = {frame[1], frame[0], frame[3], frame[2]};
  const bool logValues = (hbar) ? pad->GetLogx() : pad->GetLogy();
  frame_count_t counted;
  if (const auto* hist = dynamic_cast<const TH1*>(obj); hist && hist->GetDimension() == 1) {
    for (int32_t bin = 1; bin <= hist->GetNbinsX(); ++bin) {
      const double_t content = hist->GetBinContent(bin);
      if (content != 0.) counted.Add(hist->GetXaxis()->GetBinCenter(bin), content, frame, logValues);
    }
  } else if (const auto* graph = dynamic_cast<const TGraph*>(obj)) {
    for (int32_t i = 0; i < graph->GetN(); ++i)
      counted.Add(graph->GetPointX(i), graph->GetPointY(i), frame, logValues);
  } else {
    return nullopt;
  }
  return counted;
}

//**************************************************************************************************
/**
 * Hints at data of a pad drawn alike, which nothing tells apart: the same drawing option and the same colours, styles and sizes of lines,
 * markers and fills (2d data, coloured by the palette, and the reference function are not compared). Only at verbosity hint.
 */
//**************************************************************************************************
void PlotPainter::HintAlikeData(TPad* pad) const
{
  if (logger::muted() || logger::detail::verbosity() < logger::detail::level::hint) return;
  // the look of each data item: its first primitive, named <number>:<name>
  using look_t = std::tuple<string, Color_t, Style_t, Width_t, Color_t, Style_t, Size_t, Color_t, Style_t>;
  std::map<uint32_t, look_t> looks;
  for (TObjLink* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
    TObject* obj = link->GetObject();
    const string name = obj->GetName();
    const size_t colon = name.find(':');
    const bool isData = colon != string::npos && colon != 0 && colon <= 5 && std::all_of(name.begin(), name.begin() + colon, [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
    if (!isData) continue;
    const auto number = static_cast<uint32_t>(std::stoul(name.substr(0, colon)));
    if (number == 0) continue;  // the reference function
    const auto* hist = dynamic_cast<TH1*>(obj);
    if ((hist && hist->GetDimension() > 1) || obj->InheritsFrom(TGraph2D::Class()) || obj->InheritsFrom(TF2::Class())) continue;
    const auto* line = dynamic_cast<TAttLine*>(obj);
    const auto* marker = dynamic_cast<TAttMarker*>(obj);
    const auto* fill = dynamic_cast<TAttFill*>(obj);
    if (!line || !marker || !fill) continue;
    // the drawing option without SAME (all but the first data have it)
    TString option = link->GetOption();
    option.ToUpper();
    option.ReplaceAll("SAME", "");
    option.ReplaceAll(" ", "");
    looks.emplace(number, look_t{option.Data(), line->GetLineColor(), line->GetLineStyle(), line->GetLineWidth(), marker->GetMarkerColor(), marker->GetMarkerStyle(), marker->GetMarkerSize(), fill->GetFillColor(), fill->GetFillStyle()});
  }
  for (auto it = looks.begin(); it != looks.end(); ++it) {
    const auto alike = std::find_if(looks.begin(), it, [&](const auto& earlier) { return earlier.second == it->second; });
    if (alike != it) {
      logger::hint("Plot {}: data {} and {} of pad {} look alike (the same drawing option, colours and styles): nothing tells them apart.", mPlotLabel, alike->first, it->first, pad->GetNumber());
    }
  }
}

//**************************************************************************************************
/**
 * Hints at 1d data squeezed into a small part of the height of a flat pad with a linear y axis and only 1d data (counted are the values
 * within the x range of the frame with their error bars, a filled histogram, the area filled below a graph and its bars down to zero, and functions between their lowest and highest
 * value there): all data of the pad within less than a tenth of the y range, so that it looks flat (a range set too wide); data without
 * any spread is left alone. Only at verbosity hint.
 */
//**************************************************************************************************
void PlotPainter::HintSqueezedData(TPad* pad) const
{
  if (logger::muted() || logger::detail::verbosity() < logger::detail::level::hint || pad->GetLogy()) return;
  const auto frame = CountedFrame(pad);
  const double_t frameHeight = frame[3] - frame[1];
  if (!(frameHeight > 0.)) return;
  // the lowest and highest value of the data within the frame
  optional<std::pair<double_t, double_t>> extent;
  for (TObjLink* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
    TObject* obj = link->GetObject();
    const auto* mapHist = dynamic_cast<TH1*>(obj);
    if ((mapHist && mapHist->GetDimension() > 1) || obj->InheritsFrom(TGraph2D::Class())) return;  // a map fills the frame
    const string name = obj->GetName();
    const size_t colon = name.find(':');
    const bool isData = colon != string::npos && colon != 0 && colon <= 5 && std::all_of(name.begin(), name.begin() + colon, [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
    if (!isData) continue;
    if (name.substr(0, colon) == "0") continue;  // the reference function
    auto add = [&](double_t x, double_t low, double_t high) {
      if (x < frame[0] || x > frame[2] || !std::isfinite(low) || !std::isfinite(high)) return;
      low = std::max(low, frame[1]);
      high = std::min(high, frame[3]);
      if (low > high) return;
      extent = (extent) ? std::pair{std::min(extent->first, low), std::max(extent->second, high)} : std::pair{low, high};
    };
    if (auto* hist = dynamic_cast<TH1*>(obj); hist && hist->GetDimension() == 1) {
      const bool filled = hist->GetFillStyle() != 0 && hist->GetFillColor() != 0;
      for (int32_t bin = hist->GetXaxis()->GetFirst(); bin <= hist->GetXaxis()->GetLast(); ++bin) {  // the bins drawn
        const double_t content = hist->GetBinContent(bin);
        if (content == 0. && !filled) continue;
        const double_t low = content - hist->GetBinErrorLow(bin), high = content + hist->GetBinErrorUp(bin);
        add(hist->GetXaxis()->GetBinCenter(bin), (filled) ? std::min(low, 0.) : low, (filled) ? std::max(high, 0.) : high);
      }
    } else if (auto* graph = dynamic_cast<TGraph*>(obj)) {
      const optional<double_t> base = FillBase(pad, graph, link->GetOption());  // a filled area or bars reach to it
      for (int32_t i = 0; i < graph->GetN(); ++i) {
        const double_t y = graph->GetPointY(i);
        const double_t low = y - std::max(graph->GetErrorYlow(i), 0.), high = y + std::max(graph->GetErrorYhigh(i), 0.);
        add(graph->GetPointX(i), (base) ? std::min(low, *base) : low, (base) ? std::max(high, *base) : high);
      }
    } else if (auto* func = dynamic_cast<TF1*>(obj); func && func->GetNdim() == 1) {
      const double_t xLow = std::max(frame[0], func->GetXmin()), xHigh = std::min(frame[2], func->GetXmax());
      if (xLow < xHigh) add(0.5 * (xLow + xHigh), func->GetMinimum(xLow, xHigh), func->GetMaximum(xLow, xHigh));
    }
  }
  // data without any spread (a constant, a single point) looks flat in every range
  if (extent && extent->second > extent->first && extent->second - extent->first < frameHeight / 10.) {
    logger::hint("Plot {}: the data of pad {} fill only {:.2g}% of the height of its y axis and look flat: a narrower y range (or the automatic one) shows them.", mPlotLabel, pad->GetNumber(), 100. * (extent->second - extent->first) / frameHeight);
  }
}

//**************************************************************************************************
/**
 * The colour the data of a pad lies on: the fill of the frame, else of the pad, else of the canvas (a fill without fill style or with
 * alpha 0 shows what is behind it).
 */
//**************************************************************************************************
Color_t PlotPainter::BackgroundColor(TPad* pad)
{
  auto filled = [](Style_t style, Color_t index) {
    const TColor* color = gROOT->GetColor(index);
    return style != 0 && style != 4000 && (!color || color->GetAlpha() > 0.f);
  };
  if (filled(pad->GetFrameFillStyle(), pad->GetFrameFillColor())) return pad->GetFrameFillColor();
  if (filled(pad->GetFillStyle(), pad->GetFillColor())) return pad->GetFillColor();
  return pad->GetCanvas()->GetFillColor();
}

//**************************************************************************************************
/**
 * Hints at 1d data drawn invisible: every part its drawing option draws (markers, lines and error bars, fill) has alpha 0, a size or width 0
 * (markers drawn as a dot have no size; a fill area without fill style is drawn as its outline), or the colour of the background (the
 * frame's fill, else the pad's, else the canvas's; not in a pad with a map, which the data lies on). Only at verbosity hint.
 */
//**************************************************************************************************
void PlotPainter::HintInvisibleData(TPad* pad) const
{
  if (logger::muted() || logger::detail::verbosity() < logger::detail::level::hint) return;
  auto rgba = [](Color_t index) -> std::array<float_t, 4> {
    const TColor* color = gROOT->GetColor(index);
    return (color) ? std::array<float_t, 4>{color->GetRed(), color->GetGreen(), color->GetBlue(), color->GetAlpha()} : std::array<float_t, 4>{0.f, 0.f, 0.f, 1.f};
  };
  auto hollow = [](Style_t style) { return style == 0 || style == 4000; };
  const auto background = rgba(BackgroundColor(pad));
  // data drawn on a map lies on its colours, not on the background
  bool onMap = false;
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    auto* hist = dynamic_cast<TH1*>(obj);
    if ((hist && hist->GetDimension() > 1) || obj->InheritsFrom(TGraph2D::Class())) onMap = true;
  }
  // why a part cannot be seen, empty if it can
  auto unseen = [&](Color_t index) -> string {
    const auto color = rgba(index);
    if (color[3] == 0.f) return "alpha 0";
    // the same in pictures (8 bits per channel): ROOT's colour 10, the frame fill of the base plots, is white at 0.999
    auto same = [&](size_t i) { return std::abs(color[i] - background[i]) < 1.f / 255.f; };
    if (!onMap && same(0) && same(1) && same(2)) return "the colour of the background";
    return "";
  };
  for (TObjLink* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
    TObject* obj = link->GetObject();
    const string name = obj->GetName();
    const size_t colon = name.find(':');
    const bool isData = colon != string::npos && colon != 0 && colon <= 5 && std::all_of(name.begin(), name.begin() + colon, [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
    if (!isData || name.substr(0, colon) == "0") continue;
    const auto* hist = dynamic_cast<TH1*>(obj);
    if ((hist && hist->GetDimension() > 1) || obj->InheritsFrom(TGraph2D::Class()) || obj->InheritsFrom(TF2::Class())) continue;
    const auto* line = dynamic_cast<TAttLine*>(obj);
    const auto* marker = dynamic_cast<TAttMarker*>(obj);
    const auto* fill = dynamic_cast<TAttFill*>(obj);
    if (!line || !marker || !fill) continue;
    const legend_symbol_t symbol = GetLegendSymbol(obj, link->GetOption());
    const string elements = str_upper(symbol.elements);
    if (elements.empty()) {
      // lines and outlines of width 0 are no part of the symbol: data drawn with nothing else is not seen
      if (line->GetLineWidth() <= 0) logger::hint("Plot {}: data {} of pad {} is drawn invisible (lines: line width 0).", mPlotLabel, name.substr(0, colon), pad->GetNumber());
      continue;
    }
    string reasons;
    bool visible = false;
    auto look = [&](const string& part, const string& why) {
      if (why.empty()) {
        visible = true;
      } else {
        reasons += ((reasons.empty()) ? "" : "; ") + part + ": " + why;
      }
    };
    if (str_contains(elements, "P")) {
      const Style_t style = marker->GetMarkerStyle();
      const bool dot = style == 1 || style == 6 || style == 7;
      look("markers", (!dot && marker->GetMarkerSize() <= 0.f) ? "marker size 0" : unseen(marker->GetMarkerColor()));
    }
    if (str_contains(elements, "L") || str_contains(elements, "E")) look("lines", (line->GetLineWidth() <= 0) ? "line width 0" : unseen(line->GetLineColor()));
    if (str_contains(elements, "F")) {
      // a hollow box is drawn as its outline in the line colour, a hollow fill area (a band) in the fill colour
      if (hollow(fill->GetFillStyle())) {
        look("fill", unseen((symbol.outline == outline_t::thin) ? line->GetLineColor() : fill->GetFillColor()));
      } else {
        look("fill", unseen(fill->GetFillColor()));
      }
    }
    if (!visible && !reasons.empty()) logger::hint("Plot {}: data {} of pad {} is drawn invisible ({}).", mPlotLabel, name.substr(0, colon), pad->GetNumber(), reasons);
  }
}

//**************************************************************************************************
/**
 * Hints at legends and texts of a pad whose left or upper edges nearly meet: a few pixels apart, which looks like a slip where the
 * same position was meant. Only at verbosity hint.
 */
//**************************************************************************************************
void PlotPainter::HintBoxAlignment(TPad* pad) const
{
  if (logger::muted() || logger::detail::verbosity() < logger::detail::level::hint) return;
  struct placed_box_t {
    string name;
    std::array<double_t, 2> edges;  // left and upper (in units of the pad): where the content starts; right and lower ends are ragged
    bool atSetPosition;             // not placed automatically: there is a position to change
  };
  auto atSetPosition = [&](double_t x, double_t y) {
    return std::any_of(mBoxesAtSetPosition.begin(), mBoxesAtSetPosition.end(), [&](const auto& box) { return std::get<0>(box) == pad && std::abs(std::get<1>(box) - x) < 1e-9 && std::abs(std::get<2>(box) - y) < 1e-9; });
  };
  vector<placed_box_t> boxes;
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    auto* pave = dynamic_cast<TPave*>(obj);
    const string name = obj->GetName();
    const bool isLegend = name.rfind("LegendBox_", 0) == 0;
    if (!pave || (!isLegend && name.rfind("TextBox_", 0) != 0)) continue;
    // in NDC: those not painted yet still hold them as given
    double_t x1 = pave->GetX1NDC(), x2 = pave->GetX2NDC(), y1 = pave->GetY1NDC(), y2 = pave->GetY2NDC();
    if (x1 == 0. && x2 == 0. && y1 == 0. && y2 == 0.) x1 = pave->GetX1(), x2 = pave->GetX2(), y1 = pave->GetY1(), y2 = pave->GetY2();
    boxes.push_back({fmt::format("{} {}", (isLegend) ? "legend" : "text", name.substr(name.find('_') + 1)), {x1, y2}, atSetPosition(x1, y2)});
  }
  const auto [padWidthPixel, padHeightPixel] = PadSizePixel(pad);
  constexpr std::array<const char*, 2> kEdgeNames{"left", "upper"};
  // apart by more than a rounding step and less than what reads as two positions (pixels of the plot at scale 1)
  constexpr double_t kMinApart{1.5}, kMaxApart{10.};
  for (size_t i = 0; i < boxes.size(); ++i) {
    for (size_t j = i + 1; j < boxes.size(); ++j) {
      if (!boxes[i].atSetPosition && !boxes[j].atSetPosition) continue;  // both placed automatically
      for (size_t edge = 0; edge < 2; ++edge) {
        const double_t apart = std::abs(boxes[i].edges[edge] - boxes[j].edges[edge]) * ((edge == 0) ? padWidthPixel : padHeightPixel) / mScale;
        if (apart <= kMinApart || apart >= kMaxApart) continue;
        logger::hint("Plot {}: {} and {} of pad {} nearly share their {} edge ({:.3g} and {:.3g} in units of the pad, {:.0f} pixels apart): the same position aligns them.", mPlotLabel, boxes[i].name, boxes[j].name, pad->GetNumber(),
                     kEdgeNames[edge], boxes[i].edges[edge], boxes[j].edges[edge], apart);
        break;  // one hint for a pair of boxes
      }
    }
  }
}

//**************************************************************************************************
/**
 * Where the points of 1d data (graph points, filled bins of a histogram) lie in the frame of their pad: x and y as fractions of the
 * frame, those inside it only (none for polar graphs and 3d views).
 */
//**************************************************************************************************
vector<std::pair<double_t, double_t>> PlotPainter::PointsInFrame(TPad* pad, const TObject* obj)
{
  vector<std::pair<double_t, double_t>> points;
  const double_t xLow = pad->GetUxmin(), xHigh = pad->GetUxmax(), yLow = pad->GetUymin(), yHigh = pad->GetUymax();
  if (xHigh <= xLow || yHigh <= yLow || pad->GetView() || obj->InheritsFrom(TGraphPolar::Class())) return points;  // no frame of x and y
  auto add = [&](double_t x, double_t y) {
    if ((pad->GetLogx() && x <= 0.) || (pad->GetLogy() && y <= 0.) || !std::isfinite(x) || !std::isfinite(y)) return;
    const double_t fx = (pad->XtoPad(x) - xLow) / (xHigh - xLow), fy = (pad->YtoPad(y) - yLow) / (yHigh - yLow);
    if (fx >= 0. && fx <= 1. && fy >= 0. && fy <= 1.) points.emplace_back(fx, fy);
  };
  if (const auto* hist = dynamic_cast<const TH1*>(obj); hist && hist->GetDimension() == 1) {
    for (int32_t bin = 1; bin <= hist->GetNbinsX(); ++bin) {
      if (hist->GetBinContent(bin) != 0.) add(hist->GetXaxis()->GetBinCenter(bin), hist->GetBinContent(bin));
    }
  } else if (const auto* graph = dynamic_cast<const TGraph*>(obj)) {
    for (int32_t i = 0; i < graph->GetN(); ++i) {
      add(graph->GetPointX(i), graph->GetPointY(i));
    }
  }
  return points;
}

//**************************************************************************************************
/**
 * Hints at how the data of a pad drawn with markers reads: marker styles ROOT draws much smaller than others at the same marker size,
 * markers wider than the distance of their points (they merge into a band), and data of the same marker or line style in colours
 * hard to tell apart. Only at verbosity hint.
 */
//**************************************************************************************************
void PlotPainter::HintMarkers(TPad* pad) const
{
  if (logger::muted() || logger::detail::verbosity() < logger::detail::level::hint) return;
  // the area ROOT's marker styles cover at one marker size, in units of the full circle (measured from markers painted at size 4)
  auto inkOfStyle = [](Style_t style) {
    switch (style) {
      case 20:
      case 24:
        return 1.;
      case 21:
      case 25:
        return 1.19;
      case 22:
      case 26:
        return 0.58;
      case 23:
      case 32:
        return 0.61;
      case 29:
      case 30:
        return 0.31;
      case 33:
      case 27:
        return 0.39;
      case 34:
      case 28:
        return 0.68;
      case 47:
      case 46:
        return 0.74;
      default:
        return 0.;  // not judged
    }
  };
  auto lab = [](Color_t index) -> optional<std::array<double_t, 3>> {
    const TColor* color = gROOT->GetColor(index);
    if (!color) return nullopt;
    auto linear = [](double_t v) { return (v <= 0.04045) ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
    auto f = [](double_t t) { return (t > 0.008856) ? std::cbrt(t) : 7.787 * t + 16. / 116.; };
    const double_t r = linear(color->GetRed()), g = linear(color->GetGreen()), b = linear(color->GetBlue());
    const double_t x = f((0.4124 * r + 0.3576 * g + 0.1805 * b) / 0.95047), y = f(0.2126 * r + 0.7152 * g + 0.0722 * b), z = f((0.0193 * r + 0.1192 * g + 0.9505 * b) / 1.08883);
    return std::array<double_t, 3>{116. * y - 16., 500. * (x - y), 200. * (y - z)};
  };
  struct drawn_t {
    string number;
    bool hasMarker;
    Style_t style;  // of the markers, else of the line
    double_t ink;   // area of a marker in units of a full circle of size 1
    float_t size;
    std::array<double_t, 3> color;
  };
  vector<drawn_t> drawn;
  constexpr double_t kCloseColors{24.}, kEqualColors{1.};  // distance in the Lab colour space; neighbouring shades of a ROOT colour (kRed+1 and kRed+2, kBlack and kGray+3) are 21 to 23 apart
  const auto background = lab(BackgroundColor(pad)).value_or(std::array<double_t, 3>{100., 0., 0.});
  bool onMap{};
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    const auto* hist = dynamic_cast<TH1*>(obj);
    onMap = onMap || (hist && hist->GetDimension() > 1) || obj->InheritsFrom(TGraph2D::Class());
  }
  const auto [padWidthPixel, padHeightPixel] = PadSizePixel(pad);
  const auto frame = FrameInPad(pad);
  const double_t frameWidth = (frame[2] - frame[0]) * padWidthPixel / mScale, frameHeight = (frame[3] - frame[1]) * padHeightPixel / mScale;  // pixels at scale 1
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    const string name = obj->GetName();
    const size_t colon = name.find(':');
    if (mDataDefinitions.find(obj) == mDataDefinitions.end() || colon == string::npos || name.compare(0, colon, "0") == 0) continue;
    const auto* hist = dynamic_cast<TH1*>(obj);
    const auto* line = dynamic_cast<TAttLine*>(obj);
    const auto* marker = dynamic_cast<TAttMarker*>(obj);
    if ((hist && hist->GetDimension() > 1) || !line || !marker || (!hist && !obj->InheritsFrom(TGraph::Class()))) continue;
    const string symbol = GetLegendSymbol(obj, DrawOption(pad, obj)).elements;
    const bool hasMarker = symbol.find('P') != string::npos;
    if (!hasMarker && symbol.find('L') == string::npos) continue;
    const auto color = lab((hasMarker) ? marker->GetMarkerColor() : line->GetLineColor());
    if (!color) continue;
    // too close to the background in lightness to read (yellow or cyan on white), or drawn with the one-pixel dot; the colour of the
    // background itself has the hint of invisible data, and data on a map does not lie on the background
    constexpr double_t kFaint{19.};  // difference in lightness (L of the Lab colour space, 0 to 100); on white: kYellow 3, kCyan 9, kGreen 12, kOrange 16, kGray 18
    const double_t toBackground = std::hypot((*color)[0] - background[0], (*color)[1] - background[1], (*color)[2] - background[2]);
    if (!onMap && toBackground >= kEqualColors && std::abs((*color)[0] - background[0]) < kFaint) {
      logger::hint("Plot {}: data {} of pad {} is drawn in a colour that hardly stands out from the background of the frame: a darker colour reads, also in grey scale.", mPlotLabel, name.substr(0, colon), pad->GetNumber());
    }
    if (hasMarker && marker->GetMarkerStyle() == 1) {
      logger::hint("Plot {}: data {} of pad {} is drawn with the dot marker of one pixel: a marker with a size (a full circle) can be seen.", mPlotLabel, name.substr(0, colon), pad->GetNumber());
    }
    drawn.push_back({name.substr(0, colon), hasMarker, (hasMarker) ? marker->GetMarkerStyle() : line->GetLineStyle(), (hasMarker) ? inkOfStyle(marker->GetMarkerStyle()) * marker->GetMarkerSize() * marker->GetMarkerSize() : 0., marker->GetMarkerSize(), *color});
    // markers wider than the distance of the points (ROOT draws a marker of size 1 eight pixels wide)
    constexpr size_t kManyPoints{30};
    constexpr double_t kMerging{0.33};  // each marker covered by two thirds: half covered markers are common in spectra with many bins
    const auto points = PointsInFrame(pad, obj);
    if (!hasMarker || points.size() < kManyPoints) continue;
    vector<double_t> distances;
    for (size_t i = 1; i < points.size(); ++i) {
      distances.push_back(std::hypot((points[i].first - points[i - 1].first) * frameWidth, (points[i].second - points[i - 1].second) * frameHeight));
    }
    std::nth_element(distances.begin(), distances.begin() + distances.size() / 2, distances.end());
    const double_t apart = distances[distances.size() / 2], width = 8. * marker->GetMarkerSize();  // the size as set: scaled after the hints
    if (apart < kMerging * width) {
      logger::hint("Plot {}: the {} points of data {} of pad {} lie {:.1f} pixels apart and their markers are {:.0f} pixels wide: they merge into a band. Smaller markers, a line or band as draw option, or wider bins show the shape.", mPlotLabel, points.size(), name.substr(0, colon), pad->GetNumber(), apart,
                   width);
    }
  }
  // marker styles that look much smaller than the largest of the pad
  constexpr double_t kMuchSmaller{0.45};  // stars and diamonds beside circles, squares, triangles or crosses of the same marker size
  const auto largest = std::max_element(drawn.begin(), drawn.end(), [](const drawn_t& a, const drawn_t& b) { return a.ink < b.ink; });
  for (const drawn_t& data : drawn) {
    if (!data.hasMarker || data.ink <= 0. || data.ink >= kMuchSmaller * largest->ink) continue;
    logger::hint("Plot {}: the markers of data {} of pad {} cover {:.0f}% of the area of those of data {} (ROOT draws this marker style smaller): SetMarkerSize({:.2g}) evens them.", mPlotLabel, data.number, pad->GetNumber(), 100. * data.ink / largest->ink, largest->number,
                 data.size * std::sqrt(largest->ink / data.ink));
  }
  // the same marker or line style in colours close to each other (equal looks have their own hint)
  for (size_t i = 0; i < drawn.size(); ++i) {
    for (size_t j = i + 1; j < drawn.size(); ++j) {
      if (drawn[i].hasMarker != drawn[j].hasMarker || drawn[i].style != drawn[j].style) continue;
      const double_t distance = std::hypot(drawn[i].color[0] - drawn[j].color[0], drawn[i].color[1] - drawn[j].color[1], drawn[i].color[2] - drawn[j].color[2]);
      if (distance < kEqualColors || distance >= kCloseColors) continue;
      logger::hint("Plot {}: data {} and data {} of pad {} have the same {} style and colours hard to tell apart: a different {} or a colour further away separates them.", mPlotLabel, drawn[i].number, drawn[j].number, pad->GetNumber(), (drawn[i].hasMarker) ? "marker" : "line",
                   (drawn[i].hasMarker) ? "marker" : "line style");
    }
  }
}

//**************************************************************************************************
/**
 * Hints at how the legends and texts of a pad are written: a text size clearly below that of the axis labels (shrunk to make things
 * fit, it reads badly and the figure loses its common size); legend rows in the reverse order of their curves, rows showing the name
 * of an object, rows with the same label, and rows that all repeat the same words. Only at verbosity hint.
 */
//**************************************************************************************************
void PlotPainter::HintBoxTexts(TPad* pad) const
{
  if (logger::muted() || logger::detail::verbosity() < logger::detail::level::hint) return;
  const auto [padWidthPixel, padHeightPixel] = PadSizePixel(pad);
  // text sizes in pixels of the plot at scale 1 (a relative size is a fraction of the smaller side of the pad; sizes in pixels are
  // scaled after the hints)
  auto pixels = [&, padWidth = padWidthPixel, padHeight = padHeightPixel](Font_t font, float_t size) { return (font % 10 <= 2) ? size * std::min(padWidth, padHeight) / mScale : size; };
  double_t labelSize{};
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    if (!obj->InheritsFrom(TH1::Class()) || !TString(obj->GetName()).BeginsWith("axis_hist")) continue;
    for (const TAxis* axis : {static_cast<TH1*>(obj)->GetXaxis(), static_cast<TH1*>(obj)->GetYaxis()}) {
      if (labelSize == 0. && axis->GetLabelSize() > 0.f) labelSize = pixels(axis->GetLabelFont(), axis->GetLabelSize());
    }
  }
  constexpr double_t kSmallText{0.7};  // of the axis label size
  // the names of the objects drawn in the pad (<number>:<name>:<data source>), with and without their folder
  std::set<string> objectNames;
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    const string name = obj->GetName();
    const size_t first = name.find(':'), second = name.find(':', first + 1);
    if (first == string::npos || second == string::npos || mDataDefinitions.find(obj) == mDataDefinitions.end()) continue;
    const string objectName = name.substr(first + 1, second - first - 1);
    objectNames.insert(objectName);
    objectNames.insert(objectName.substr(objectName.rfind('/') + 1));
  }
  static const std::regex markup(R"(#[A-Za-z]+(\[[^\]]*\])?|[{}_^])");
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    const string name = obj->GetName();
    const bool isLegend = name.rfind("LegendBox_", 0) == 0;
    const auto* text = dynamic_cast<TAttText*>(obj);
    if (!text || !obj->InheritsFrom(TPave::Class()) || (!isLegend && name.rfind("TextBox_", 0) != 0)) continue;
    const string boxName = fmt::format("{} {}", (isLegend) ? "legend" : "text", name.substr(name.find('_') + 1));
    const double_t textSize = (text->GetTextSize() > 0.f) ? pixels(text->GetTextFont(), text->GetTextSize()) : 0.;
    if (labelSize > 0. && textSize > 0. && textSize < kSmallText * labelSize) {
      logger::hint("Plot {}: the text of {} of pad {} has {:.0f}% of the size of the axis labels ({:.0f} of {:.0f} pixels): shorter texts or fewer rows fit at the common size, small text reads badly.", mPlotLabel, boxName, pad->GetNumber(), 100. * textSize / labelSize, textSize,
                   labelSize);
    }
    if (!isLegend) continue;
    // rows in the opposite order of the curves they stand for: each row is matched to the data of the pad with its look, and the data
    // are ranked by their mean height in the frame; only an order reversed throughout, with the curves clearly apart, is named
    {
      vector<double_t> heights;  // of the data of the rows, top row first
      bool matched = static_cast<TLegend*>(obj)->GetNColumns() == 1;
      for (TObject* entryObject : *static_cast<TLegend*>(obj)->GetListOfPrimitives()) {
        const auto* entry = static_cast<TLegendEntry*>(entryObject);
        if (!matched || string(entry->GetLabel()).empty()) continue;
        const TObject* match{};
        int32_t matches{};
        for (TObject* data : *pad->GetListOfPrimitives()) {
          const auto* line = dynamic_cast<TAttLine*>(data);
          const auto* marker = dynamic_cast<TAttMarker*>(data);
          const auto* fill = dynamic_cast<TAttFill*>(data);
          if (!line || !marker || !fill || mDataDefinitions.find(data) == mDataDefinitions.end() || TString(data->GetName()).BeginsWith("0:")) continue;
          // the parts of the look the symbol of the row shows
          const TString symbol = TString(entry->GetOption()).Strip(TString::kBoth);
          const bool sameLine = !(symbol.Contains("l", TString::kIgnoreCase) || symbol.Contains("e", TString::kIgnoreCase)) || (line->GetLineColor() == entry->GetLineColor() && line->GetLineStyle() == entry->GetLineStyle());
          const bool sameMarker = !symbol.Contains("p", TString::kIgnoreCase) || (marker->GetMarkerColor() == entry->GetMarkerColor() && marker->GetMarkerStyle() == entry->GetMarkerStyle());
          const bool sameFill = !symbol.Contains("f", TString::kIgnoreCase) || fill->GetFillColor() == entry->GetFillColor();
          if (symbol.IsNull() || !sameLine || !sameMarker || !sameFill) continue;
          match = data;
          ++matches;
        }
        const auto points = (matches == 1) ? PointsInFrame(pad, match) : vector<std::pair<double_t, double_t>>{};
        if (points.empty()) {
          matched = false;
          continue;
        }
        heights.push_back(std::accumulate(points.begin(), points.end(), 0., [](double_t sum, const auto& point) { return sum + point.second; }) / points.size());
      }
      constexpr double_t kClearlyApart{0.015};  // of the height of the frame, between neighbours
      bool reversed = matched && heights.size() >= 3;
      for (size_t i = 1; reversed && i < heights.size(); ++i) {
        reversed = heights[i] > heights[i - 1] + kClearlyApart;
      }
      if (reversed) logger::hint("Plot {}: the rows of {} of pad {} run from the lowest curve to the highest: in the order of the curves, top down, the eye finds them.", mPlotLabel, boxName, pad->GetNumber());
    }
    // words every row repeats (compared as written, measured without the markup)
    vector<vector<string>> rows;
    std::set<string> labels, twice;
    double_t meanLength{};
    for (TObject* entry : *static_cast<TLegend*>(obj)->GetListOfPrimitives()) {
      const string label = static_cast<TLegendEntry*>(entry)->GetLabel();
      if (label.empty()) continue;
      // a name as programmers write them (with an underscore or camel case), not a word that happens to name the object
      static const std::regex identifier("^[A-Za-z0-9./]*(_|[a-z][A-Z])[A-Za-z0-9_./]*$");
      if (objectNames.count(label) && std::regex_match(label, identifier)) logger::hint("Plot {}: the row '{}' of {} of pad {} shows the name of the object, not what it is: give the data a label.", mPlotLabel, label, boxName, pad->GetNumber());
      if (!labels.insert(label).second && twice.insert(label).second) logger::hint("Plot {}: {} of pad {} has more than one row '{}': a reader cannot tell them apart by their label.", mPlotLabel, boxName, pad->GetNumber(), label);
      std::istringstream words(label);
      rows.emplace_back(std::istream_iterator<string>{words}, std::istream_iterator<string>{});
      meanLength += std::regex_replace(label, markup, "").size();
    }
    if (rows.size() < 3) continue;
    meanLength /= rows.size();
    string repeated;
    size_t repeatedLength{};
    for (const string& word : rows.front()) {
      const bool inAllRows = std::all_of(rows.begin(), rows.end(), [&word](const vector<string>& row) { return std::find(row.begin(), row.end(), word) != row.end(); });
      if (!inAllRows) continue;
      repeated += ((repeated.empty()) ? "" : " ") + word;
      repeatedLength += std::regex_replace(word, markup, "").size() + 1;
    }
    constexpr double_t kLongRow{20.}, kRepeatedShare{0.35};  // characters; share of a row
    if (meanLength >= kLongRow && repeatedLength >= kRepeatedShare * meanLength) {
      logger::hint("Plot {}: all {} rows of {} of pad {} repeat '{}': said once, in a legend title or a text, the rows get short.", mPlotLabel, rows.size(), boxName, pad->GetNumber(), repeated);
    }
  }
}

//**************************************************************************************************
/**
 * Hints at an input shown in two pads with different looks (e.g. data and its ratio below it): the colour of what stands for it
 * (its markers, else its line, else its fill) and, where both pads draw markers, the marker style. A reader takes what looks different
 * for different data. Compared are 1d data; an input several data of a pad show (ratios to different denominators) is fine when any of
 * them matches. Only at verbosity hint.
 */
//**************************************************************************************************
void PlotPainter::HintLooksAcrossPads(TCanvas* canvas) const
{
  if (logger::muted() || logger::detail::verbosity() < logger::detail::level::hint) return;
  struct look_t {
    int32_t pad;
    string number;
    std::array<float_t, 4> color;  // rgb and alpha of the main colour
    optional<Style_t> markerStyle;
  };
  std::map<string, vector<look_t>> looks;  // by input
  struct reference_t {
    optional<std::array<float_t, 4>> lineColor;  // of the reference line
    std::set<string> denominators;               // the inputs the ratios of the pad divide by
  };
  std::map<int32_t, reference_t> references;  // by pad
  auto rgba = [](Color_t index) -> optional<std::array<float_t, 4>> {
    const TColor* color = gROOT->GetColor(index);
    if (!color) return nullopt;
    return std::array<float_t, 4>{color->GetRed(), color->GetGreen(), color->GetBlue(), color->GetAlpha()};
  };
  auto alike = [](const std::array<float_t, 4>& a, const std::array<float_t, 4>& b) {
    constexpr float_t step = 1.f / 255.f;
    bool equal = true;
    for (size_t k = 0; k < 4; ++k) {
      equal = equal && std::abs(a[k] - b[k]) <= step;
    }
    return equal;
  };
  for (TObject* padObj : *canvas->GetListOfPrimitives()) {
    auto* pad = dynamic_cast<TPad*>(padObj);
    if (!pad) continue;
    for (TObject* obj : *pad->GetListOfPrimitives()) {
      const auto definition = mDataDefinitions.find(obj);
      const string name = obj->GetName();
      const size_t colon = name.find(':');
      if (colon != string::npos && name.compare(0, colon, "0") == 0) {
        if (const auto* referenceLine = dynamic_cast<TAttLine*>(obj)) references[pad->GetNumber()].lineColor = rgba(referenceLine->GetLineColor());
        continue;
      }
      if (definition == mDataDefinitions.end() || colon == string::npos) continue;
      if (const auto* ratio = dynamic_cast<const Plot::Pad::Ratio*>(definition->second.get())) {
        const auto& projInfo = ratio->GetDenomProjInfo();
        references[pad->GetNumber()].denominators.insert(ratio->GetDenomName() + ratio->GetDenomDataInfo().GetNameSuffix() + ":" + ratio->GetDenomDataSource() + ((projInfo) ? projInfo->GetNameSuffix() : ""));
      }
      const auto* hist = dynamic_cast<TH1*>(obj);
      if ((hist && hist->GetDimension() > 1) || obj->InheritsFrom(TGraph2D::Class()) || obj->InheritsFrom(TF2::Class())) continue;
      const auto* line = dynamic_cast<TAttLine*>(obj);
      const auto* marker = dynamic_cast<TAttMarker*>(obj);
      const auto* fill = dynamic_cast<TAttFill*>(obj);
      if (!line || !marker || !fill) continue;
      const string symbol = GetLegendSymbol(obj, DrawOption(pad, obj)).elements;
      const bool hasMarker = symbol.find('P') != string::npos;
      const Color_t index = (hasMarker) ? marker->GetMarkerColor() : ((symbol.find('L') != string::npos || symbol.find('F') == string::npos) ? line->GetLineColor() : fill->GetFillColor());
      const auto color = rgba(index);
      if (!color) continue;
      looks[name.substr(colon + 1)].push_back({pad->GetNumber(), name.substr(0, colon), *color, (hasMarker) ? optional<Style_t>{marker->GetMarkerStyle()} : nullopt});
    }
  }
  for (const auto& [input, shown] : looks) {
    for (auto first = shown.begin(); first != shown.end(); ++first) {
      // the first data of each later pad showing this input, when none of that pad looks like any of this pad
      for (auto second = std::next(first); second != shown.end(); ++second) {
        const bool firstOfPads = std::none_of(shown.begin(), first, [&](const look_t& look) { return look.pad == first->pad; }) && std::none_of(std::next(first), second, [&](const look_t& look) { return look.pad == second->pad; });
        if (second->pad == first->pad || !firstOfPads) continue;
        // a pair that looks alike settles it; otherwise what differs is named by the closest pair
        bool sameLook{}, sameColor{}, sameMarker{};
        for (const look_t& a : shown) {
          for (const look_t& b : shown) {
            if (a.pad != first->pad || b.pad != second->pad) continue;
            const bool equalColor = alike(a.color, b.color);
            const bool equalMarker = !a.markerStyle || !b.markerStyle || *a.markerStyle == *b.markerStyle;
            sameLook = sameLook || (equalColor && equalMarker);
            sameColor = sameColor || equalColor;
            sameMarker = sameMarker || equalMarker;
          }
        }
        if (sameLook) continue;
        logger::hint("Plot {}: data {} of pad {} and data {} of pad {} show the same input ({}) with different {}: what looks different is taken for different data.", mPlotLabel, first->number, first->pad, second->number, second->pad, input,
                     (!sameColor && !sameMarker) ? "colours and markers" : ((!sameColor) ? "colours" : ((!sameMarker) ? "markers" : "colours or markers")));
      }
    }
  }
  // a reference line all ratios of a pad share stands for the data they divide by: where another pad shows that data in a colour
  // (black and greys are left alone, a grey line beside black data is common), the line in another colour belongs to nothing
  for (const auto& [padID, reference] : references) {
    if (!reference.lineColor || reference.denominators.size() != 1) continue;
    const auto shown = looks.find(*reference.denominators.begin());
    if (shown == looks.end()) continue;
    // the input is shown in several looks (also modified, e.g. scaled): a line in the colour of one of them reads as that one
    const auto& lineColor = *reference.lineColor;
    const bool lineLooksAsData = std::any_of(shown->second.begin(), shown->second.end(), [&, ratioPad = padID](const look_t& look) { return look.pad != ratioPad && alike(look.color, lineColor); });
    if (lineLooksAsData) continue;
    for (const look_t& look : shown->second) {
      const auto [low, high] = std::minmax({look.color[0], look.color[1], look.color[2]});
      if (look.pad == padID || high - low < 0.25f) continue;
      if (!alike(look.color, *reference.lineColor)) {
        logger::hint("Plot {}: the reference line of pad {} is not in the colour of the data its ratios divide by ({}, data {} of pad {}): in that colour the line reads as that data.", mPlotLabel, padID, shown->first, look.number, look.pad);
      }
      break;
    }
  }
}

//**************************************************************************************************
/**
 * Replaces the placeholders of a label (<mean>, <entries[d]>, <mean:2@1>, ...) by the values of the data of a legend row (rowData) or,
 * in a text, of the data they name (findData).
 */
//**************************************************************************************************
void PlotPainter::ReplacePlaceholders(string& str, TNamed* rowData, const std::function<TNamed*(uint16_t, const optional<uint8_t>&)>& findData)
{
  // <word>, with a range in x in parentheses, a format in brackets (which may contain '>', e.g. [>8.2f]) and a reference :data@pad,
  // the last two in either order: groups 1 word, 2 range, 3 format before the reference, 4 data, 5 pad, 6 format after the reference
  static const string words = "name|title|source|projection|selection|entries|integral|mean|stddev|median|maximum|minimum|underflow|overflow|scale|date";
  static const std::regex wordRegex(words);
  static const std::regex placeholderRegex("<(" + words + ")(?:\\(([^()<>\\[\\]]*)\\))?(?:\\[([^\\]]*)\\])?(?::(\\d{1,9})(?:@(\\d{1,9}))?)?(?:\\[([^\\]]*)\\])?>");
  // what may be meant as a placeholder but is none: a known word with a malformed reference or format (<mean:1@>, <mean: 1>), or an
  // unknown word with a reference, e.g. a typo as <meen:1> (an unknown word with brackets alone, e.g. <x[cm]>, may be text)
  static const std::regex candidateRegex("<([A-Za-z]+)((?:\\[[^\\]]*\\]|[^<>\\[])*)>");
  static const std::regex referenceRegex("(?:\\[[^\\]]*\\])?:\\d+(?:@\\d+)?(?:\\[[^\\]]*\\])?");
  for (auto it = std::sregex_iterator(str.begin(), str.end(), candidateRegex); it != std::sregex_iterator(); ++it) {
    if (std::regex_match(it->str(), placeholderRegex)) continue;
    const string word = (*it)[1].str();
    const string suffix = (*it)[2].str();
    if (std::regex_match(word, wordRegex)) {
      if (!suffix.empty() && (suffix[0] == ':' || suffix[0] == '@' || suffix[0] == '[' || suffix[0] == '(')) {
        logger::warning("Placeholder {} is not valid: the data is named as <{}:1> or <{}:1@2> (data 1 of pad 2), a format in brackets as <{}[.2f]>, a range in x before both as <{}(2,5)>.", it->str(), word, word, word, word);
      }
    } else if (std::regex_match(suffix, referenceRegex)) {
      logger::warning("Placeholder {} is not valid: known are <name>, <title>, <source>, <projection>, <selection>, <entries>, <integral>, <mean>, <stddev>, <median>, <maximum>, <minimum>, <underflow>, <overflow>, <scale>, <date>.", it->str());
    }
  }

  string result;
  size_t lastEnd = 0;  // offset into the original str, just past the previous match

  for (auto match = std::sregex_iterator(str.begin(), str.end(), placeholderRegex); match != std::sregex_iterator(); ++match) {
    const string matchStr = match->str();
    const string word = (*match)[1].str();
    const size_t matchPos = match->position();

    // copy the untouched text since the previous match, then compute the replacement
    result.append(str, lastEnd, matchPos - lastEnd);

    // the day the plot is made needs no data: ISO by default, or in a format of strftime (<date[%d.%m.%Y]>)
    if (word == "date") {
      const string given = ((*match)[3].matched) ? (*match)[3].str() : ((*match)[6].matched) ? (*match)[6].str()
                                                                                             : "%Y-%m-%d";
      const std::time_t now = std::time(nullptr);
      std::array<char, 128> text{};
      if (std::strftime(text.data(), text.size(), given.data(), std::localtime(&now)) == 0) {
        logger::warning("Placeholder {}: [{}] gives no date, e.g. [%d.%m.%Y] or [%B %Y].", matchStr, given);
        result += matchStr;
      } else {
        result += text.data();
      }
      lastEnd = matchPos + matchStr.size();
      continue;
    }

    // the data: that of the legend row, or in a text the one named by number (<mean:2>: data 2 of the pad, <mean:1@4>: data 1 of pad 4)
    TNamed* data_ptr = rowData;
    if (const auto& dataRef = (*match)[4]; dataRef.matched) {
      const auto& padRef = (*match)[5];
      data_ptr = nullptr;
      const auto dataID = std::stoul(dataRef.str());
      const auto padNumber = (padRef.matched) ? std::stoul(padRef.str()) : 0ul;
      if (!findData) {
        logger::warning("Placeholder {}: the data can be named in texts, legend titles and legend rows without data only, a legend label shows the data of its row.", matchStr);
      } else if (dataID <= std::numeric_limits<uint16_t>::max() && padNumber <= std::numeric_limits<uint8_t>::max()) {
        data_ptr = findData(static_cast<uint16_t>(dataID), (padRef.matched) ? optional<uint8_t>(static_cast<uint8_t>(padNumber)) : nullopt);
      }
      if (findData && !data_ptr) logger::warning("Placeholder {}: there is no data {} drawn in {}.", matchStr, dataID, (padRef.matched) ? "pad " + padRef.str() : "this pad");
    } else if (!data_ptr) {
      logger::warning("Placeholder {} in a text needs the number of its data (also in a legend title or a legend row without data), e.g. <mean:1> for data 1 of the pad or <mean:1@2> for data 1 of pad 2.", matchStr);
    }
    if (!data_ptr) {
      result += matchStr;  // left as it is
      lastEnd = matchPos + matchStr.size();
      continue;
    }

    string replaceStr = matchStr;
    optional<double_t> value;  // the number shown by the placeholders of numbers
    auto drawnName = [&]() {
      auto definition = mDataDefinitions.find(data_ptr);
      const string name = data_ptr->GetName();
      return (definition != mDataDefinitions.end()) ? DataName(*definition->second) : name.substr(name.find(':') + 1);
    };
    const bool isText = (word == "name" || word == "title" || word == "source" || word == "projection" || word == "selection");
    if (isText && ((*match)[3].matched || (*match)[6].matched)) {
      logger::warning("Placeholder {}: <{}> is a text, a format in brackets applies to numbers only. It is ignored.", matchStr, word);
    }
    // a range in x, (min,max) with either end left out: the bins reaching into it, the points within it
    optional<double_t> rangeMin, rangeMax;
    bool hasRange = (*match)[2].matched;
    if (hasRange) {
      const string range = (*match)[2].str();
      const size_t comma = range.find(',');
      auto end = [](const string& text, optional<double_t>& value) {
        if (text.find_first_not_of(' ') == string::npos) return true;
        char* rest = nullptr;
        value = std::strtod(text.data(), &rest);
        return rest != text.data() && string(rest).find_first_not_of(' ') == string::npos && std::isfinite(*value);
      };
      const bool takesRange = (word == "integral" || word == "mean" || word == "stddev" || word == "median" || word == "maximum" || word == "minimum");
      if (!takesRange) {
        logger::warning("Placeholder {}: a range applies to <integral>, <mean>, <stddev>, <median>, <maximum> and <minimum> only. It is ignored.", matchStr);
        hasRange = false;
      } else if (comma == string::npos || !end(range.substr(0, comma), rangeMin) || !end(range.substr(comma + 1), rangeMax) || (!rangeMin && !rangeMax) ||
                 (rangeMin && rangeMax && !(*rangeMin < *rangeMax))) {
        logger::warning("Placeholder {}: ({}) is no range in x, e.g. (2,5), (2,) or (,5). It is ignored.", matchStr, range);
        rangeMin.reset();
        rangeMax.reset();
        hasRange = false;
      }
    }
    if (word == "name" || word == "source" || word == "projection" || word == "selection") {
      // from the definition of the data (the drawn object is named "<index>:<name>[<request>]:<data source>[<projection>]"):
      // its name, data source, what is filled (variables in the notation of TTree::Draw, "y:x") and which entries or bins
      replaceStr.clear();
      auto definition = mDataDefinitions.find(data_ptr);
      if (definition == mDataDefinitions.end()) {
        // not drawn data: nothing to describe
      } else if (const auto& data = *definition->second; word == "name") {
        replaceStr = data.GetName();
      } else if (word == "source") {
        if (!is_user_defined(data.GetDataSource())) replaceStr = data.GetDataSource();
      } else {
        const auto& dataInfo = data.GetDataInfo();
        const auto& projInfo = data.GetProjInfo();
        // axes of the histogram before a projection: the variables of a tree request, else the axis titles of the input histogram,
        // and x, y, z and "axis 3", ... (THn) where there is no title
        auto titles = mProjectionAxisTitles.find(data_ptr);
        if (auto source = mSourceHists.find(data_ptr); titles == mProjectionAxisTitles.end() && source != mSourceHists.end()) {
          titles = mProjectionAxisTitles.find(source->second.get());
        }
        auto axisName = [&](uint8_t axis) -> string {
          if (axis < dataInfo.dataDims.size()) return dataInfo.dataDims[axis].var;
          if (titles != mProjectionAxisTitles.end() && axis < titles->second.size() && !titles->second[axis].empty()) return titles->second[axis];
          return (axis < 3) ? string(1, static_cast<char>('x' + axis)) : "axis " + std::to_string(axis);
        };
        if (word == "projection") {
          if (projInfo && !projInfo->dims.empty()) {
            if (projInfo->isProfile && *projInfo->isProfile) replaceStr = "prof. ";
            for (auto axis = projInfo->dims.rbegin(); axis != projInfo->dims.rend(); ++axis) {
              replaceStr += ((axis == projInfo->dims.rbegin()) ? "" : ":") + axisName(*axis);
            }
          } else if (!dataInfo.dataDims.empty()) {
            if (dataInfo.isProfileNoScatter && *dataInfo.isProfileNoScatter) replaceStr = dataInfo.isEfficiency.value_or(false) ? "eff. " : "prof. ";
            const bool isScatter = dataInfo.isProfileNoScatter && !*dataInfo.isProfileNoScatter;
            const size_t nDims = (isScatter && dataInfo.dataDims.size() != 3) ? 2 : dataInfo.dataDims.size();  // a scatter: x and y (and z), not their errors
            for (size_t dim = nDims; dim-- > 0;) {
              replaceStr += ((dim == nDims - 1) ? "" : ":") + dataInfo.dataDims[dim].var;
            }
          }
          if (dataInfo.weight && !replaceStr.empty()) replaceStr += " (" + *dataInfo.weight + ")";
        } else {
          vector<string> parts;
          if (dataInfo.filters) {
            for (const auto& filter : *dataInfo.filters) {
              parts.push_back((dataInfo.filters->size() > 1 && str_contains(filter, "||")) ? "(" + filter + ")" : filter);
            }
          }
          if (!parts.empty()) parts = {join_strings(parts, " && ")};
          if (dataInfo.entries.max) parts.push_back(fmt::format("entries [{}, {})", dataInfo.entries.min.value_or(0), *dataInfo.entries.max));
          if (projInfo) {
            for (const auto& [axis, low, high] : projInfo->ranges) {
              if (high < low) continue;  // all bins (ProfileX() and the like)
              if (projInfo->isUserCoord && *projInfo->isUserCoord) {
                parts.push_back(fmt::format("{} < {} < {}", low, axisName(axis), high));
              } else {
                parts.push_back(fmt::format("bins {}-{} of {}", static_cast<int32_t>(low), static_cast<int32_t>(high), axisName(axis)));
              }
            }
          }
          replaceStr = join_strings(parts, ", ");
        }
      }
    } else if (word == "title") {
      replaceStr = data_ptr->GetTitle();
    } else if (word == "scale") {
      // the factor given to Scale (1 without it)
      auto definition = mDataDefinitions.find(data_ptr);
      value = (definition != mDataDefinitions.end()) ? definition->second->Modify().scaleFactor.value_or(1.) : 1.;
    } else if (auto* hist = dynamic_cast<TH1*>(data_ptr);
               hist && !((word == "mean" || word == "stddev" || word == "median") && hist->GetXaxis()->GetLabels()) &&
               !((word == "median" || word == "underflow" || word == "overflow") && hist->GetDimension() != 1) && !(hasRange && dynamic_cast<TH2Poly*>(hist))) {
      // (bins with labels are categories: ROOT gives no mean and spread for them, 0; such a placeholder is not available; neither are
      // the median and the flow bins of data of more than one dimension, nor a range for the polygons of a TH2Poly)
      const bool isMax = word == "maximum";
      // a range in x is set on the axis for the computation only (the bins reaching into it, as the drawn range)
      TAxis* axis = hist->GetXaxis();
      const int32_t oldFirst = axis->GetFirst();
      const int32_t oldLast = axis->GetLast();
      const bool hadRange = axis->TestBit(TAxis::kAxisRange);
      bool emptyRange = false;
      if (hasRange) {
        auto [first, last] = BinRange(axis, rangeMin, rangeMax);
        first = std::max(first, 1);
        last = std::min(last, axis->GetNbins());
        emptyRange = first > last;
        if (!emptyRange) axis->SetRange(first, last);
      }
      auto restoreRange = make_scope_guard([&]() {
        if (!hasRange || emptyRange) return;
        axis->SetRange(oldFirst, oldLast);
        axis->SetBit(TAxis::kAxisRange, hadRange);
      });
      if (emptyRange) {
        logger::warning("Placeholder {}: its range contains no bins of {}.", matchStr, drawnName());
      } else if (word == "entries") {
        value = hist->GetEntries();
      } else if (word == "underflow" || word == "overflow") {
        // as read, where the flow bins were cleared for drawing
        const auto flows = mFlowContents.find(hist);
        const bool under = (word == "underflow");
        value = (flows == mFlowContents.end()) ? hist->GetBinContent((under) ? 0 : hist->GetNbinsX() + 1) : (under) ? flows->second.first
                                                                                                                    : flows->second.second;
      } else if (word == "median") {
        // within the bins shown (or of the range), the contents spread evenly over each bin
        double_t total = 0.;
        for (int32_t bin = axis->GetFirst(); bin <= axis->GetLast(); ++bin)
          total += hist->GetBinContent(bin);
        value = 0.;
        double_t below = 0.;
        for (int32_t bin = axis->GetFirst(); total > 0. && bin <= axis->GetLast(); ++bin) {
          const double_t content = hist->GetBinContent(bin);
          if (content > 0. && below + content >= 0.5 * total) {
            value = axis->GetBinLowEdge(bin) + axis->GetBinWidth(bin) * (0.5 * total - below) / content;
            break;
          }
          below += content;
        }
      } else if (word == "integral") {
        value = hist->Integral();
      } else if (auto* poly = dynamic_cast<TH2Poly*>(hist); poly && (word == "mean" || word == "stddev")) {
        // from the polygons at their centres: ROOT's statistics of a TH2Poly read the cells of its TH2 grid, which hold nothing;
        // the spread in a second pass around the mean (sumWX2 / sumW - mean² cancels to a residue where it should be 0)
        auto sumOverPolygons = [poly](auto term) {
          double_t sum{};
          for (int32_t bin = 1; bin <= poly->GetNumberOfBins(); ++bin) {
            auto* polyBin = static_cast<TH2PolyBin*>(poly->GetBins()->At(bin - 1));
            sum += polyBin->GetContent() * term(0.5 * (polyBin->GetXMin() + polyBin->GetXMax()));
          }
          return sum;
        };
        const double_t sumW = sumOverPolygons([](double_t) { return 1.; });
        const double_t mean = (sumW != 0.) ? sumOverPolygons([](double_t x) { return x; }) / sumW : 0.;
        if (word == "mean") {
          value = mean;
        } else {
          value = (sumW != 0.) ? std::sqrt(std::max(sumOverPolygons([mean](double_t x) { return (x - mean) * (x - mean); }) / sumW, 0.)) : 0.;
        }
      } else if (word == "mean") {
        value = hist->GetMean();
      } else if (word == "stddev") {
        value = hist->GetStdDev();
      } else if (poly) {
        // maximum and minimum from the polygons, not the cells of the TH2 grid (GetMaximumBin)
        double_t extreme = (isMax) ? -std::numeric_limits<double_t>::infinity() : std::numeric_limits<double_t>::infinity();
        for (int32_t bin = 1; bin <= poly->GetNumberOfBins(); ++bin) {
          extreme = (isMax) ? std::max(extreme, poly->GetBinContent(bin)) : std::min(extreme, poly->GetBinContent(bin));
        }
        value = std::isfinite(extreme) ? extreme : 0.;
      } else {
        // from the bins: GetMaximum()/GetMinimum() would return the frame limits stored on the drawn histogram
        value = hist->GetBinContent((isMax) ? hist->GetMaximumBin() : hist->GetMinimumBin());
      }
    } else if (auto* graph = dynamic_cast<TGraph*>(data_ptr); graph && (word == "entries" || (graph->GetN() > 0 && (word == "maximum" || word == "minimum")))) {
      // for graphs only the unambiguous ones: number of points and smallest / largest y value of the points inside the frame (outside of
      // it they are not drawn)
      if (word == "entries") {
        value = graph->GetN();
      } else {
        const bool isMax = word == "maximum";
        // the horizontal range of the painted frame
        std::pair<double_t, double_t> frameRange{-std::numeric_limits<double_t>::infinity(), std::numeric_limits<double_t>::infinity()};
        if (const auto frame = mGraphFrames.find(graph); frame != mGraphFrames.end()) {
          const auto [framePad, frameHist] = frame->second;
          if (graph->InheritsFrom(TGraphPolar::Class())) {
            const TAxis* frameX = frameHist->GetXaxis();
            frameRange = {frameX->GetBinLowEdge(frameX->GetFirst()), frameX->GetBinUpEdge(frameX->GetLast())};
          } else {
            frameRange = {FromPad(framePad->GetUxmin(), framePad->GetLogx()), FromPad(framePad->GetUxmax(), framePad->GetLogx())};
          }
        }
        double_t extreme = (isMax) ? -std::numeric_limits<double_t>::infinity() : std::numeric_limits<double_t>::infinity();
        for (int32_t i = 0; i < graph->GetN(); ++i) {
          const double_t x = graph->GetX()[i];
          if (hasRange) {
            if ((rangeMin && x < *rangeMin) || (rangeMax && x > *rangeMax)) continue;
          } else if (x < frameRange.first || x > frameRange.second) {
            continue;
          }
          extreme = (isMax) ? std::max(extreme, graph->GetY()[i]) : std::min(extreme, graph->GetY()[i]);
        }
        if (std::isfinite(extreme)) {
          value = extreme;
        } else {
          logger::warning("Placeholder {}: {} contains no points of {}.", matchStr, (hasRange) ? "its range" : "the frame", drawnName());
        }
      }
    } else if (auto* graph2d = dynamic_cast<TGraph2D*>(data_ptr); graph2d && (word == "entries" || (graph2d->GetN() > 0 && (word == "maximum" || word == "minimum")))) {
      // as for graphs: the number of points and the smallest / largest z of the points inside the frame
      if (word == "entries") {
        value = graph2d->GetN();
      } else {
        const bool isMax = word == "maximum";
        const auto frame = mGraphFrames.find(graph2d);
        TPad* framePad = (frame != mGraphFrames.end()) ? frame->second.first : nullptr;
        auto outsideFrame = [framePad](double_t x, double_t y) {
          return x < FromPad(framePad->GetUxmin(), framePad->GetLogx()) || x > FromPad(framePad->GetUxmax(), framePad->GetLogx()) || y < FromPad(framePad->GetUymin(), framePad->GetLogy()) ||
                 y > FromPad(framePad->GetUymax(), framePad->GetLogy());
        };
        double_t extreme = (isMax) ? -std::numeric_limits<double_t>::infinity() : std::numeric_limits<double_t>::infinity();
        for (int32_t i = 0; i < graph2d->GetN(); ++i) {
          const double_t x = graph2d->GetX()[i];
          const double_t y = graph2d->GetY()[i];
          if (hasRange) {
            if ((rangeMin && x < *rangeMin) || (rangeMax && x > *rangeMax)) continue;
          } else if (framePad && outsideFrame(x, y)) {
            continue;
          }
          extreme = (isMax) ? std::max(extreme, graph2d->GetZ()[i]) : std::min(extreme, graph2d->GetZ()[i]);
        }
        if (std::isfinite(extreme)) {
          value = extreme;
        } else {
          logger::warning("Placeholder {}: {} contains no points of {}.", matchStr, (hasRange) ? "its range" : "the frame", drawnName());
        }
      }
    } else {
      logger::warning("Placeholder {} is not available for {} {}.", matchStr, data_ptr->ClassName(), drawnName());
    }

    if (value) {
      // the format in brackets as in printf or fmt (<mean[.2f]>, <entries[d]>), without '%' and spaces; general ('g') by default
      const string given = ((*match)[3].matched) ? (*match)[3].str() : (*match)[6].str();
      string format = given;
      format.erase(remove(format.begin(), format.end(), '%'), format.end());
      format.erase(remove(format.begin(), format.end(), ' '), format.end());
      const bool integerFormat = !format.empty() && (format.back() == 'd' || format.back() == 'i');
      if (integerFormat) format.back() = 'd';  // printf's i is d for fmt
      if (!integerFormat && format.find_first_of("eEfFgG") == string::npos) format += "g";
      // all values are doubles; integer formats need an integer argument, which holds up to 9.2e18: a value beyond that (or one that is
      // no number) is written as a double without decimals
      const bool asInteger = integerFormat && std::abs(*value) < 9.2e18;
      if (integerFormat && !asInteger) format.replace(format.size() - 1, 1, ".0f");
      format = "{:" + format + "}";
      try {
        replaceStr = (asInteger) ? fmt::format(fmt::runtime(format), std::llround(*value)) : fmt::format(fmt::runtime(format), *value);
      } catch (const fmt::format_error&) {
        logger::error("Placeholder {}: [{}] is not a format for a number, e.g. [.2f], [.3e], [>8.1f] or [d].", matchStr, given);
      }
    }

    result += replaceStr;
    lastEnd = matchPos + matchStr.size();
    // a placeholder that resolves to nothing takes one separating space with it, so "<name> <projection> <selection>" ends without a space
    if (replaceStr.empty()) {
      if (!result.empty() && result.back() == ' ' && (lastEnd >= str.size() || str[lastEnd] == ' ')) {
        result.pop_back();
      } else if (result.empty() && lastEnd < str.size() && str[lastEnd] == ' ') {
        ++lastEnd;
      }
    }
  }
  result.append(str, lastEnd, string::npos);  // copy whatever remains after the last match

  str = std::move(result);
}

//**************************************************************************************************
/**
 * The red, green and blue of nColors spread evenly over a gradient (the same interpolation as in GradientPaletteCommand).
 */
//**************************************************************************************************
vector<tuple<double_t, double_t, double_t>> PlotPainter::GradientRGB(int32_t nColors, const vector<tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints)
{
  if (rgbEndpoints.size() < 2) {
    logger::error("A colour gradient needs at least two endpoints, got {}.", rgbEndpoints.size());
    return {};
  }
  if (nColors < 1) {
    logger::error("Number of gradient colours must be positive, got {}.", nColors);
    return {};
  }
  vector<tuple<double_t, double_t, double_t>> rgb;
  rgb.reserve(nColors);
  for (int32_t i = 0; i < nColors; ++i) {
    const double_t x = (nColors > 1) ? static_cast<double_t>(i) / (nColors - 1) : 0.;
    size_t k = 0;
    while (k < rgbEndpoints.size() - 2 && x > std::get<3>(rgbEndpoints[k + 1]))
      ++k;
    const auto& [r1, g1, b1, s1] = rgbEndpoints[k];
    const auto& [r2, g2, b2, s2] = rgbEndpoints[k + 1];
    const double_t t = (s2 > s1) ? std::clamp((x - s1) / (s2 - s1), 0., 1.) : 0.;  // the end colours beyond the first and last stop
    rgb.emplace_back(r1 + t * (r2 - r1), g1 + t * (g2 - g1), b1 + t * (b2 - b1));
  }
  return rgb;
}

//**************************************************************************************************
/**
 * nColors colours spread evenly over a gradient between rgb endpoints, with the given alpha.
 */
//**************************************************************************************************
vector<int16_t> PlotPainter::GenerateGradientColors(int32_t nColors, const vector<tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, float_t alpha)
{
  // colours are looked up by value, so identical gradients share them
  vector<int16_t> gradientColors;
  for (const auto& [r, g, b] : GradientRGB(nColors, rgbEndpoints)) {
    gradientColors.push_back(static_cast<int16_t>(TColor::GetColor(static_cast<float_t>(r), static_cast<float_t>(g), static_cast<float_t>(b), alpha)));
  }
  return gradientColors;
}

}  // end namespace SciRooPlot

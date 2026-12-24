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

#include "DataTransforms.h"

#include "SciRooPlot/Logger.h"

#include <TArray.h>
#include <TAxis.h>
#include <TF1.h>
#include <TGraph.h>
#include <TGraph2D.h>
#include <TGraph2DAsymmErrors.h>
#include <TGraph2DErrors.h>
#include <TGraphAsymmErrors.h>
#include <TGraphBentErrors.h>
#include <TGraphErrors.h>
#include <TGraphMultiErrors.h>
#include <TH1.h>
#include <TH1D.h>
#include <TH2.h>
#include <TH2Poly.h>
#include <TH3.h>
#include <TList.h>
#include <TMath.h>
#include <TProfile2D.h>
#include <TProfile3D.h>
#include <TSpline.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <numeric>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "util/ScopeGuard.h"
#include "util/Strings.h"

namespace SciRooPlot::transforms
{
using std::array;
using std::nullopt;
using std::optional;
using std::string;
using std::tuple;
using std::unique_ptr;
using std::vector;
using util::plural;

//**************************************************************************************************
/**
 * Bin range of a histogram axis for a user range: the bins reaching into it, as TAxis::SetRangeUser selects them, but without the
 * under- and overflow bin of a range reaching beyond the axis (ROOT would draw them as bins).
 */
//**************************************************************************************************
bool SetBinRange(TAxis* axis, const optional<double_t>& min, const optional<double_t>& max)
{
  const auto [first, last] = BinRange(axis, min, max);
  axis->SetRange(first, last);
  return std::max(first, 1) <= std::min(last, axis->GetNbins());  // false: no bin in the range, ROOT then selects all bins
}

//**************************************************************************************************
/**
 * The first and last bin of a range on the axis, both within the axis. Without a limit, the bin the axis shows there now.
 */
//**************************************************************************************************
std::pair<int32_t, int32_t> BinRange(const TAxis* axis, const optional<double_t>& min, const optional<double_t>& max)
{
  int32_t first = axis->GetFirst();
  int32_t last = axis->GetLast();
  constexpr double_t tolerance = 1e-9;  // of a bin: an end read back from a log axis lies a rounding error beside the edge it stands for
  if (min) {
    first = axis->FindFixBin(*min);
    if (axis->GetBinUpEdge(first) - *min <= tolerance * axis->GetBinWidth(first)) ++first;
    first = std::max(first, 1);
  }
  if (max) {
    last = axis->FindFixBin(*max);
    if (*max - axis->GetBinLowEdge(last) <= tolerance * axis->GetBinWidth(last)) --last;
    last = std::min(last, axis->GetNbins());
  }
  return {first, last};
}

//**************************************************************************************************
/**
 * Restricts the bin range of a histogram axis to the bins within the frame (a bin reaching into the frame stays, as with TAxis::SetRangeUser):
 * ROOT clips only bars and fill areas of a histogram to the frame, not its markers, error bars and curves. False if no bin of its range
 * lies within the frame: the range stays as it is (TAxis::SetRange would take an empty range as all bins).
 */
//**************************************************************************************************
bool LimitToFrame(TAxis* axis, const TAxis* frameAxis)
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
  if (first > last) return false;
  if (first != axis->GetFirst() || last != axis->GetLast()) axis->SetRange(first, last);
  return true;
}

//**************************************************************************************************
/**
 * Gives a 2d or 3d histogram drawn in a 3d view the axes of the frame: ROOT stretches the bins shown over the whole box, wherever the axes
 * of the box begin and end. Bins beyond the frame are left out (one reaching over its end is split there), empty ones added where the
 * frame is wider than the histogram: the first as wide as its neighbour, so that a surface falls to zero beside the data. The bins left
 * out stay beside the range of the axis; dropHidden removes them, for drawing options that paint all bins (ISO).
 */
//**************************************************************************************************
void FitToView(TH1* hist, const TH1* frame, bool dropHidden)
{
  const int32_t dim = hist->GetDimension();
  if (dim != frame->GetDimension() || hist->InheritsFrom(TH2Poly::Class())) return;
  constexpr double_t relTol = 1e-9;  // of a bin
  array<vector<double_t>, 3> edges;
  bool newBins = false;
  auto axisOf = [](auto* h, int32_t i) { return (i == 0) ? h->GetXaxis() : ((i == 1) ? h->GetYaxis() : h->GetZaxis()); };
  auto same = [&](double_t a, double_t b, double_t width) { return std::abs(a - b) <= relTol * width; };
  for (int32_t i = 0; i < dim; ++i) {
    const TAxis* axis = axisOf(hist, i);
    const TAxis* frameAxis = axisOf(frame, i);
    const double_t frameMin = frameAxis->GetBinLowEdge(frameAxis->GetFirst());
    const double_t frameMax = frameAxis->GetBinUpEdge(frameAxis->GetLast());
    auto& axisEdges = edges[i];
    for (int32_t bin = 1; bin <= axis->GetNbins() + 1; ++bin)
      axisEdges.push_back(axis->GetBinLowEdge(bin));
    const double_t firstWidth = axisEdges[1] - axisEdges[0];
    const double_t lastWidth = axisEdges.back() - axisEdges[axisEdges.size() - 2];
    vector<double_t> added;
    for (const double_t end : {frameMin, frameMax}) {
      const double_t width = axis->GetBinWidth(axis->FindFixBin(end));
      const bool isEdge = std::any_of(axisEdges.begin(), axisEdges.end(), [&](double_t edge) { return same(edge, end, width); });
      if (!isEdge) added.push_back(end);
    }
    const bool hidesBins = dropHidden && (axisEdges.front() < frameMin - relTol * firstWidth || axisEdges.back() > frameMax + relTol * lastWidth);
    if (added.empty() && !hidesBins) continue;
    newBins = true;
    const double_t below = axisEdges.front() - firstWidth, above = axisEdges.back() + lastWidth;
    if (frameMin < below && !same(frameMin, below, firstWidth)) added.push_back(below);
    if (frameMax > above && !same(frameMax, above, lastWidth)) added.push_back(above);
    axisEdges.insert(axisEdges.end(), added.begin(), added.end());
    std::sort(axisEdges.begin(), axisEdges.end());
    if (hidesBins) {
      const double_t tolerance = relTol * std::min(firstWidth, lastWidth);
      axisEdges.erase(std::remove_if(axisEdges.begin(), axisEdges.end(), [&](double_t edge) { return edge < frameMin - tolerance || edge > frameMax + tolerance; }), axisEdges.end());
    }
  }
  if (newBins) {
    unique_ptr<TH1> old(static_cast<TH1*>(hist->Clone()));
    old->SetDirectory(nullptr);
    double_t stats[TH1::kNstat] = {};
    hist->GetStats(stats);
    const double_t entries = hist->GetEntries();
    auto nBins = [&](int32_t i) { return static_cast<int32_t>(edges[i].size()) - 1; };
    if (dim == 3) {
      hist->SetBins(nBins(0), edges[0].data(), nBins(1), edges[1].data(), nBins(2), edges[2].data());
    } else {
      hist->SetBins(nBins(0), edges[0].data(), nBins(1), edges[1].data());
    }
    hist->Reset("ICES");
    // the bin of the histogram as it was for one of the new bins, nothing for an added one
    array<vector<optional<int32_t>>, 3> oldBins;
    for (int32_t i = 0; i < 3; ++i) {
      if (i >= dim) {
        oldBins[i] = {0};
        continue;
      }
      const TAxis* oldAxis = axisOf(old.get(), i);
      oldBins[i].push_back(0);
      for (int32_t bin = 1; bin <= nBins(i); ++bin) {
        const int32_t oldBin = oldAxis->FindFixBin(axisOf(hist, i)->GetBinCenter(bin));
        oldBins[i].push_back((oldBin < 1 || oldBin > oldAxis->GetNbins()) ? nullopt : optional(oldBin));
      }
      oldBins[i].push_back(oldAxis->GetNbins() + 1);
    }
    // the contents as they are stored: for a profile the sums, with the entries they are divided by
    const auto* oldContents = dynamic_cast<const TArray*>(old.get());
    auto* contents = dynamic_cast<TArray*>(hist);
    auto copyProfile = [&](auto* profile, const auto* oldProfile, int32_t bin, int32_t oldBin) {
      profile->SetBinEntries(bin, oldProfile->GetBinEntries(oldBin));
      if (oldProfile->GetBinSumw2()->fN > 0 && profile->GetBinSumw2()->fN > 0) profile->GetBinSumw2()->fArray[bin] = oldProfile->GetBinSumw2()->fArray[oldBin];
    };
    for (size_t z = 0; z < oldBins[2].size(); ++z) {
      for (size_t y = 0; y < oldBins[1].size(); ++y) {
        for (size_t x = 0; x < oldBins[0].size(); ++x) {
          if (!oldBins[0][x] || !oldBins[1][y] || !oldBins[2][z]) continue;
          const int32_t bin = hist->GetBin(static_cast<int32_t>(x), static_cast<int32_t>(y), static_cast<int32_t>(z));
          const int32_t oldBin = old->GetBin(*oldBins[0][x], *oldBins[1][y], *oldBins[2][z]);
          contents->SetAt(oldContents->GetAt(oldBin), bin);
          if (old->GetSumw2N() && hist->GetSumw2N()) hist->GetSumw2()->fArray[bin] = old->GetSumw2()->fArray[oldBin];
          if (auto* profile2d = dynamic_cast<TProfile2D*>(hist)) copyProfile(profile2d, static_cast<const TProfile2D*>(old.get()), bin, oldBin);
          if (auto* profile3d = dynamic_cast<TProfile3D*>(hist)) copyProfile(profile3d, static_cast<const TProfile3D*>(old.get()), bin, oldBin);
        }
      }
    }
    hist->PutStats(stats);
    hist->SetEntries(entries);
  }
  for (int32_t i = 0; i < dim; ++i) {
    axisOf(hist, i)->SetRange(0, 0);
    LimitToFrame(axisOf(hist, i), axisOf(frame, i));
  }
}

//**************************************************************************************************
/**
 * Conversions between 1d histograms and graphs, so both can be drawn with the same drawing option aliases.
 * The converted object replaces the original and keeps its name, title, axis titles and appearance.
 * The histogram is kept by the caller (its statistics box and placeholders), the graph is deleted.
 */
//**************************************************************************************************
TGraph* ToGraph(const TH1* hist)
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
  frame->SetMinimum((hist->GetMinimumStored() != kUnsetRange) ? hist->GetMinimumStored() : graph->GetHistogram()->GetMinimum());
  frame->SetMaximum((hist->GetMaximumStored() != kUnsetRange) ? hist->GetMaximumStored() : graph->GetHistogram()->GetMaximum());
  graph->SetHistogram(frame);  // deletes the automatic one
  graph->SetBit(kCanDelete);
  return graph;
}

//**************************************************************************************************
/**
 * Moves the points of a graph in x by a fraction of the width of their bins, or of the distance to the nearest other point without bins.
 * On a log axis the widths are those seen, so all points move by the same part of their bin.
 */
//**************************************************************************************************
void ShiftPoints(TGraph* graph, double_t shift, const TAxis* bins, bool logX)
{
  auto shown = [logX](double_t x) { return (logX) ? std::log(x) : x; };
  const vector<double_t> x(graph->GetX(), graph->GetX() + graph->GetN());
  // the axes stay those of the points where they are
  graph->GetHistogram();
  for (int32_t point = 0; point < graph->GetN(); ++point) {
    if (logX && x[point] <= 0.) continue;  // not on the axis
    double_t width = std::numeric_limits<double_t>::infinity();
    if (const int32_t bin = (bins) ? bins->FindFixBin(x[point]) : 0; bins && (!logX || bins->GetBinLowEdge(bin) > 0.)) {
      width = shown(bins->GetBinUpEdge(bin)) - shown(bins->GetBinLowEdge(bin));
    } else {
      for (const double_t other : x) {
        if (other != x[point] && (!logX || other > 0.)) width = std::min(width, std::abs(shown(other) - shown(x[point])));
      }
    }
    if (!std::isfinite(width)) continue;  // a single point
    const double_t moved = shown(x[point]) + shift * width;
    graph->GetX()[point] = (logX) ? std::exp(moved) : moved;
  }
}

//**************************************************************************************************
/**
 * Graph of a 1d histogram for the clipped aliases (only the bins in the range of its x axis):
 * the steps (two points per bin, at its edges) for hist_clipped and hist_open_clipped, for hist_clipped also the vertical lines at the outer edges,
 * which go down out of the frame (see ClippedBase) until the frame is final (then to ROOT's base line, see FinishPad); the bin centres for
 * curve_clipped. ROOT cuts the lines of the graph at the frame.
 */
//**************************************************************************************************
TGraph* ToClippedGraph(const TH1* hist, draw_option_t alias, bool logY)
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
double_t ClippedBase(const TGraph* graph, bool logY)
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
TH1* ToHist(TGraph* graph, draw_option_t option, draw_option_t fallback, bool warn, int32_t hintPad)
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
    if (hasErrorsX && overlaps && warn) logger::hint({"overlapping-x-errors", hintPad}, "The x errors of graph {} overlap: the bin edges are placed in the middle of the overlaps.", graph->GetName());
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
    if (midpointBins && warn) logger::hint({"midpoint-bins", hintPad}, "The x errors of graph {} do not define bin edges: it is drawn with bins half way between the points.", graph->GetName());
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
 * The histogram ROOT paints a 2d graph through (its triangles interpolated), replacing the graph.
 */
//**************************************************************************************************
TH1* ToHist(TGraph2D* graph)
{
  TH2D* samples = graph->GetHistogram();
  const string name = graph->GetName(), title = graph->GetTitle();
  auto* hist = new TH2D(name.data(), title.data(), samples->GetNbinsX(), samples->GetXaxis()->GetXmin(), samples->GetXaxis()->GetXmax(), samples->GetNbinsY(), samples->GetYaxis()->GetXmin(), samples->GetYaxis()->GetXmax());
  hist->SetDirectory(nullptr);
  for (int32_t bin = 0; bin < samples->GetNcells(); ++bin) {
    hist->SetBinContent(bin, samples->GetBinContent(bin));
  }
  hist->SetMinimum(samples->GetMinimumStored());
  hist->SetMaximum(samples->GetMaximumStored());
  CopyStyle(*graph, *hist);
  hist->SetBit(kCanDelete);
  delete graph;
  return hist;
}

//**************************************************************************************************
/**
 * The letter of an axis by its number (0: x, 1: y, 2: z), empty for others.
 */
//**************************************************************************************************
string GetAxisStr(int16_t i)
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
bool Divide(TGraph* numerator, TGraph* denominator, bool binomialErrors, bool verbose, int32_t /*hintPad*/, const shown_range_t& shown, const TH1* denominatorBins)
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
  // another graph in place of the denominator (its filled bins, its points sorted): its arrays from then on
  auto replaceDenominator = [&](TGraph* graph) {
    denominator = graph;
    denomN = graph->GetN();
    denomX = graph->GetX();
    denomY = graph->GetY();
    denomEy = graph->GetEY();
    denomEyLow = graph->GetEYlow();
    denomEyHigh = graph->GetEYhigh();
  };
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
      replaceDenominator(filled);
    }
    if (denomN < 2) {
      logger::error("Cannot interpolate {} for the division: it has {}, at least 2 are needed.", denominator->GetName(), plural(denomN, (denominatorBins) ? "filled bin" : "point"));
      return false;
    }
    // spline interpolation requires sorted values
    if (!denominator->TestBit(TGraph::kIsSortedX)) {
      sortedDenom.reset(static_cast<TGraph*>(denominator->Clone(denominator->GetName())));  // keeps the name for messages
      SortGraph(sortedDenom.get());
      replaceDenominator(sortedDenom.get());
    }
    // a spline needs strictly increasing x: with a repeated x (steps, bands) every interpolated value is NaN and the ratio empty
    for (int32_t i = 1; i < denomN; ++i) {
      if (denomX[i] == denomX[i - 1]) {
        logger::error("Cannot divide {} by graph {}: it has two points at x = {}, so it cannot be interpolated at the x values of {}.", numerator->GetName(), denominator->GetName(), denomX[i], numerator->GetName());
        return false;
      }
    }

    // values of one sign are interpolated through their logarithms, as a spectrum falling over orders of magnitude is far straighter
    // there (and a spline through the values overshoots); the errors as an envelope around the values, relative to them in this case
    const vector<double_t> knotX(denomX, denomX + denomN);
    vector<double_t> knotY(denomY, denomY + denomN);
    const bool allNegative = std::all_of(knotY.begin(), knotY.end(), [](double_t y) { return y < 0.; });
    const bool inLogs = allNegative || std::all_of(knotY.begin(), knotY.end(), [](double_t y) { return y > 0.; });
    vector<double_t> errorLow, errorHigh;
    for (int32_t i = 0; i < denomN; ++i) {
      const double_t scale = (inLogs) ? 1. / std::abs(knotY[i]) : 1.;
      if (denomEy) {
        errorLow.push_back(scale * denomEy[i]);
        errorHigh.push_back(scale * denomEy[i]);
      } else if (denomEyLow && denomEyHigh) {
        errorLow.push_back(scale * denomEyLow[i]);
        errorHigh.push_back(scale * denomEyHigh[i]);
      }
      if (inLogs) knotY[i] = std::log(std::abs(knotY[i]));
    }
    auto makeSpline = [denomN](vector<double_t> x, vector<double_t> y) { return TSpline3("denomSpline", x.data(), y.data(), denomN); };
    const TSpline3 denomSpline = makeSpline(knotX, knotY);
    const bool errorlessDenom = errorLow.empty();
    optional<TSpline3> errorSplineLow;
    optional<TSpline3> errorSplineHigh;
    if (!errorlessDenom) {
      errorSplineLow.emplace(makeSpline(knotX, errorLow));
      errorSplineHigh.emplace(makeSpline(knotX, errorHigh));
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
      if (const double_t distance = std::max(xMin - numX[i], numX[i] - xMax); distance > 0. && shown.Contains(numX[i]) && !(denominatorBins && inEmptyBin[i])) {
        ++nOutside;
        maxDistance = std::max(maxDistance, distance);
      }
      denomY[i] = denomSpline.Eval(numX[i]);
      if (inLogs) denomY[i] = (allNegative) ? -std::exp(denomY[i]) : std::exp(denomY[i]);
      if (errorlessDenom) continue;
      const double_t scale = (inLogs) ? std::abs(denomY[i]) : 1.;
      const double_t low = scale * std::abs(errorSplineLow->Eval(numX[i]));
      const double_t high = scale * std::abs(errorSplineHigh->Eval(numX[i]));
      if (denomEy) {
        denomEy[i] = std::sqrt(0.5 * (low * low + high * high));
      } else if (denomEyLow && denomEyHigh) {
        denomEyLow[i] = low;
        denomEyHigh[i] = high;
      }
    }
    if (nOutside) {
      if (verbose) logger::warning("{} of {} points of {} are outside the range [{:g}, {:g}] of {} (up to {:.3g} beyond); the denominator is extrapolated there.", nOutside, numN, numerator->GetName(), xMin, xMax, denominator->GetName(), maxDistance);
    }
    // few points of a steep denominator do not tell what lies between them: the spline over the logarithm of the distance to the lower
    // edge of the first point (straight for a power law) then gives something else, by more than the errors
    if (verbose && inLogs) {
      constexpr double_t kApart{0.05};
      const double_t xStart = knotX[0] - 0.5 * (knotX[1] - knotX[0]);
      vector<double_t> logX(denomN);
      std::transform(knotX.begin(), knotX.end(), logX.begin(), [&](double_t x) { return std::log(x - xStart); });
      const TSpline3 logSpline = makeSpline(logX, knotY);
      int32_t nApart{};
      double_t furthest{}, furthestX{};
      for (int32_t i = 0; i < numN; ++i) {
        if (numX[i] < knotX.front() || numX[i] > knotX.back() || !shown.Contains(numX[i]) || (denominatorBins && inEmptyBin[i])) continue;
        const double_t value = std::abs(denomY[i]);
        const double_t apart = std::abs(std::exp(logSpline.Eval(std::log(numX[i] - xStart))) / value - 1.);
        const double_t error = (denomEy) ? denomEy[i] : ((denomEyLow && denomEyHigh) ? std::max(denomEyLow[i], denomEyHigh[i]) : 0.);
        if (apart <= std::max(kApart, error / value)) continue;
        ++nApart;
        if (apart > furthest) furthest = apart, furthestX = numX[i];
      }
      if (nApart) {
        logger::warning("{} cannot be interpolated reliably for {} of {} points of {}: its values change strongly between its few points, and the ratio there is uncertain (by {} at x = {:.3g}). Divide by data with more points or at the same x values.",
                        denominator->GetName(), nApart, numN, numerator->GetName(), (furthest < 1.) ? fmt::format("{:.0f}%", 100. * furthest) : "more than 100%", furthestX);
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

bool Divide(TH1* numerator, TGraph* denominator, bool binomialErrors, bool verbose, int32_t hintPad, const shown_range_t& shown, const TH1* denominatorBins)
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
  if (!Divide(&numeratorGraph, denominator, binomialErrors, verbose, hintPad, shown, denominatorBins)) return false;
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

bool Divide(TGraph* numerator, TH1* denominator, bool binomialErrors, bool verbose, int32_t hintPad, const shown_range_t& shown)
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
  return Divide(numerator, &denominatorGraph, binomialErrors, verbose, hintPad, shown, denominator);
}

bool Divide(TH1* numerator, TH1* denominator, bool binomialErrors, bool verbose, int32_t hintPad, const shown_range_t& shown)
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
    for (int16_t dim = 0; verbose && dim < numerator->GetDimension(); ++dim) {
      TAxis* a = GetAxis(numerator, dim);
      TAxis* b = GetAxis(denominator, dim);
      for (int32_t i = 1; a->IsAlphanumeric() && b->IsAlphanumeric() && i <= a->GetNbins(); ++i) {
        if (strcmp(a->GetBinLabel(i), b->GetBinLabel(i)) != 0) {
          logger::warning("The bin labels of {} and {} differ (bin {} of the {} axis: {} and {}): the bins are divided by position, not by label.", numerator->GetName(),
                          denominator->GetName(), i, GetAxisStr(dim), a->GetBinLabel(i), b->GetBinLabel(i));
          break;
        }
      }
    }
    // without stored errors TH1::Divide takes the content, not its absolute value, as squared error: a negative bin gets a NaN error
    for (TH1* operand : {numerator, denominator}) {
      if (!operand->GetSumw2N()) operand->Sumw2();
    }
    // ROOT warns of different bin limits where the same bins are given by their number on one side and by their edges on the other
    auto quiet = util::ignore_root_messages_below(kError);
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
    if (verbose && logger::detail::hints_wanted()) {
      for (int32_t bin = 1; bin <= numerator->GetNbinsX(); ++bin) {
        const int32_t matched = denominator->GetXaxis()->FindFixBin(numerator->GetXaxis()->GetBinCenter(bin));
        if (matched < 1 || matched > denominator->GetNbinsX()) continue;
        const double_t width = numerator->GetXaxis()->GetBinWidth(bin);
        if (TMath::AreEqualRel(width, denominator->GetXaxis()->GetBinWidth(matched), 1e-9)) continue;
        logger::hint({"bin-widths-differ", hintPad}, "The bins of {} and {} differ in width (at {:.4g}: {:.4g} and {:.4g}): their ratio is right for densities, for counts it is off by the ratio of the widths (rebin both sides of the ratio with Both(), or divide them by the bin width with DivideBinWidth()).",
                     numerator->GetName(), denominator->GetName(), numerator->GetXaxis()->GetBinCenter(bin), width, denominator->GetXaxis()->GetBinWidth(matched));
        break;
      }
    }
    TGraphErrors denominatorGraph(denominator);
    denominatorGraph.SetName(denominator->GetName());  // used in messages
    return Divide(numerator, &denominatorGraph, binomialErrors, verbose && !empty, hintPad, shown, denominator);
  }
  logger::error("Cannot divide {} by {}: their binnings differ (interpolated division of {}d histograms is not supported).", numerator->GetName(), denominator->GetName(), numerator->GetDimension());
  return false;
}

bool Divide(TH1* numerator, TF1* denominator, bool binomialErrors, bool verbose, int32_t /*hintPad*/, const shown_range_t& shown)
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
    if (!inside && !underOrOverflow && content != 0. && shown.Contains(xyz[0])) ++nOutside;
    if (inside && !denom && shown.Contains(xyz[0])) ++nZero;
    numerator->SetBinContent(bin, (denom) ? content / denom : 0.);
    numerator->SetBinError(bin, (denom) ? error / std::abs(denom) : 0.);
    return inside;
  };
  if (auto* poly = dynamic_cast<TH2Poly*>(numerator)) {
    // the cells of a TH2Poly are its polygons (the centre of their bounding box); its sea bins (negative numbers) have no position
    for (TObject* obj : PolyBins(poly)) {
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

bool Divide(TGraph* numerator, TF1* denominator, bool binomialErrors, bool verbose, int32_t /*hintPad*/, const shown_range_t& shown)
{
  if (denominator->GetNdim() > 1) {
    logger::error("Cannot divide graph {} by the higher dimensional function {}.", numerator->GetName(), denominator->GetName());
    return false;
  }
  // the points outside the range of the function are left out
  auto countShown = [numerator, &shown]() { return std::count_if(numerator->GetX(), numerator->GetX() + numerator->GetN(), [&shown](double_t x) { return shown.Contains(x); }); };
  const auto nPoints = countShown();
  RemoveGraphPointsOutside(numerator, denominator->GetXmin(), denominator->GetXmax(), nullopt, nullopt);
  const auto nInside = countShown();
  if (nInside < nPoints && verbose) {
    logger::warning("{} points of {} lie outside the range of function {} and are left out of the ratio.", nPoints - nInside, numerator->GetName(), denominator->GetName());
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
void RemoveGraphPoint(TGraph* graph, int32_t i)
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
 * The arrays of errors of a graph (and displacements of bent errors), null for those its class does not have (not for a TGraphMultiErrors).
 */
//**************************************************************************************************
vector<double_t*> ErrorArrays(TGraph* graph)
{
  vector<double_t*> arrays{graph->GetEX(), graph->GetEY(), graph->GetEXlow(), graph->GetEXhigh(), graph->GetEYlow(), graph->GetEYhigh()};
  if (auto* bent = dynamic_cast<TGraphBentErrors*>(graph)) arrays.insert(arrays.end(), {bent->GetEXlowd(), bent->GetEXhighd(), bent->GetEYlowd(), bent->GetEYhighd()});
  return arrays;
}

//**************************************************************************************************
/**
 * Removes the points i of a graph for which remove(i) is true, the others keeping their order: in one pass over the arrays of the graph
 * (values, errors, displacements of bent errors), a TGraphMultiErrors point by point (see RemoveGraphPoint).
 */
//**************************************************************************************************
void RemoveGraphPoints(TGraph* graph, const std::function<bool(int32_t)>& remove)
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
  vector<double_t*> arrays = ErrorArrays(graph);
  arrays.insert(arrays.end(), {graph->GetX(), graph->GetY()});
  for (double_t* values : arrays) {
    if (!values) continue;  // the arrays a class does not have (TGraph's getters give nullptr)
    for (size_t k = 0; k < kept.size(); ++k)
      values[k] = values[kept[k]];
  }
  graph->Set(static_cast<int32_t>(kept.size()));  // keeps the first points of every array of the class
}

//**************************************************************************************************
/**
 * The values y at positions x with nSteps - 1 values more between each two, on straight lines or a smooth curve: between two points a cubic whose slopes at
 * them are those of the parabolas through each point and its two neighbours (the slope of the line at the ends and where x turns or stands still).
 */
//**************************************************************************************************
vector<double_t> RefinedValues(const vector<double_t>& x, const vector<double_t>& y, int32_t nSteps, bool isSmooth)
{
  const int32_t nLines = static_cast<int32_t>(x.size()) - 1;
  // how much steeper than line i the curve is at the end it has in common with line k (times the width of line i)
  auto steeper = [&](int32_t i, int32_t k) {
    if (!isSmooth || k < 0 || k == nLines) return 0.;
    const double_t width = x[i + 1] - x[i], otherWidth = x[k + 1] - x[k];
    if (width * otherWidth <= 0.) return 0.;
    return width * ((y[k + 1] - y[k]) * width / otherWidth - (y[i + 1] - y[i])) / (width + otherWidth);
  };
  vector<double_t> values{y.front()};
  values.reserve(nLines * nSteps + 1);
  for (int32_t i = 0; i < nLines; ++i) {
    const double_t first = steeper(i, i - 1), last = steeper(i, i + 1);
    for (int32_t step = 1; step < nSteps; ++step) {
      const double_t t = static_cast<double_t>(step) / nSteps;
      values.push_back(y[i] + (y[i + 1] - y[i]) * t + t * (1. - t) * ((1. - t) * first - t * last));
    }
    values.push_back(y[i + 1]);
  }
  return values;
}

//**************************************************************************************************
/**
 * Puts nSteps - 1 points between each two of a graph, with errors such that the band of its errors, drawn straight between the points, is
 * smooth in a pad with these log scales (or goes straight between the given points: isSmooth false). The given points keep their values and
 * y errors. What a log scale cannot show is put at the lower end of the frame (its ranges in axis values).
 */
//**************************************************************************************************
void RefineBand(TGraph* graph, int32_t nSteps, bool isSmooth, bool logX, bool logY, const std::pair<double_t, double_t>& frameX, const std::pair<double_t, double_t>& frameY)
{
  const int32_t n = graph->GetN();
  if (n < 2) return;
  auto* multi = dynamic_cast<TGraphMultiErrors*>(graph);
  if (multi) {
    multi->GetEYlow();  // the sums of the errors of one made by its streamer (see RemoveGraphPoint)
    multi->GetEYhigh();
  }
  auto toPad = [](double_t value, bool isLog, double_t min) { return (isLog) ? std::log10((value > 0.) ? value : min) : value; };
  const int32_t nSets = (multi) ? multi->GetNYErrors() : 1;
  vector<double_t> x(n), values(n);
  for (int32_t i = 0; i < n; ++i)
    x[i] = toPad(graph->GetPointX(i), logX, frameX.first);
  auto refined = [&](auto valueAt) {
    for (int32_t i = 0; i < n; ++i)
      values[i] = toPad(valueAt(i), logY, frameY.first);
    vector<double_t> curve = RefinedValues(x, values, nSteps, isSmooth);
    for (double_t& value : curve)
      value = (logY) ? std::pow(10., value) : value;
    return curve;
  };
  const vector<double_t> center = refined([&](int32_t i) { return graph->GetPointY(i); });
  vector<vector<double_t>> low, high;  // of each set of errors
  for (int32_t e = 0; e < nSets; ++e) {
    low.push_back(refined([&](int32_t i) { return graph->GetPointY(i) - ((multi) ? multi->GetErrorYlow(i, e) : graph->GetErrorYlow(i)); }));
    high.push_back(refined([&](int32_t i) { return graph->GetPointY(i) + ((multi) ? multi->GetErrorYhigh(i, e) : graph->GetErrorYhigh(i)); }));
  }

  // the points as given, from the last to the first at their new places, and those between them
  const int32_t nPoints = (n - 1) * nSteps + 1;
  if (multi) {
    // TGraphMultiErrors::SetPoint makes room for the point in all arrays but its error sets, and writes beyond their ends (ROOT bug)
    struct ErrorSetsOf : TGraphMultiErrors {
      static void Resize(TGraphMultiErrors& graph, int32_t size)
      {
        for (auto errors : {&ErrorSetsOf::fEyL, &ErrorSetsOf::fEyH}) {
          for (TArrayD& values : graph.*errors)
            values.Set(std::max(size, values.GetSize()));
        }
      }
    };
    ErrorSetsOf::Resize(*multi, nPoints);
  }
  graph->SetPoint(nPoints - 1, graph->GetPointX(n - 1), graph->GetPointY(n - 1));  // makes room for all
  const vector<double_t*> arrays = (multi) ? vector<double_t*>{} : ErrorArrays(graph);
  for (int32_t i = nPoints - 1; i >= 0; --i) {
    const int32_t from = i / nSteps, step = i % nSteps;
    if (step == 0) {
      graph->SetPoint(i, graph->GetPointX(from), graph->GetPointY(from));
      if (multi) {
        multi->SetPointEX(i, multi->GetErrorXlow(from), multi->GetErrorXhigh(from));
        for (int32_t e = 0; e < nSets; ++e)
          multi->SetPointEY(i, e, multi->GetErrorYlow(from, e), multi->GetErrorYhigh(from, e));
      }
      for (double_t* errors : arrays) {
        if (errors) errors[i] = errors[from];
      }
      continue;
    }
    const double_t padX = x[from] + (x[from + 1] - x[from]) * step / nSteps;
    const double_t pointX = (logX) ? std::pow(10., padX) : padX;
    if (multi) {
      // ROOT leaves out the points of a TGraphMultiErrors beyond the frame, though their errors reach into it: these lie on its edge
      auto inFrame = [](double_t value, const std::pair<double_t, double_t>& frame) {
        const double_t inside = 1e-9 * (frame.second - frame.first);
        return std::clamp(value, frame.first + inside, frame.second - inside);
      };
      const double_t pointY = inFrame(center[i], frameY);
      graph->SetPoint(i, inFrame(pointX, frameX), pointY);
      multi->SetPointEX(i, 0., 0.);
      for (int32_t e = 0; e < nSets; ++e)
        multi->SetPointEY(i, e, std::max(0., pointY - low[e][i]), std::max(0., high[e][i] - pointY));
      continue;
    }
    for (double_t* errors : arrays) {
      if (errors) errors[i] = 0.;
    }
    if (graph->GetEY()) {  // one error for both sides
      graph->SetPoint(i, pointX, 0.5 * (low[0][i] + high[0][i]));
      graph->GetEY()[i] = 0.5 * std::abs(high[0][i] - low[0][i]);
    } else {
      graph->SetPoint(i, pointX, center[i]);
      if (graph->GetEYlow()) graph->GetEYlow()[i] = std::max(0., center[i] - low[0][i]);
      if (graph->GetEYhigh()) graph->GetEYhigh()[i] = std::max(0., high[0][i] - center[i]);
    }
  }
}

//**************************************************************************************************
/**
 * Sorts the points of a graph in x. TGraphMultiErrors::Sort leaves the y errors where they are (ROOT bug): its points are put in order
 * here, each with its errors.
 */
//**************************************************************************************************
void SortGraph(TGraph* graph)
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
void RemoveGraphPoint(TGraph2D* graph, int32_t i)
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
 * Removes the points i of a 2d graph for which remove(i) is true, point by point from the back (the indices before stay valid):
 * TGraph2D::RemovePoint also drops the triangulation and histogram made from the points.
 */
//**************************************************************************************************
void RemoveGraphPoints(TGraph2D* graph, const std::function<bool(int32_t)>& remove)
{
  for (int32_t i = graph->GetN() - 1; i >= 0; --i) {
    if (remove(i)) RemoveGraphPoint(graph, i);
  }
}

//**************************************************************************************************
/**
 * Removes the points of a graph (1d or 2d) outside of the given x and y limits. The order of the points is kept (it matters for lines). With keepAll,
 * a graph without any point inside keeps all of them (as a histogram keeps its bins): false then.
 */
//**************************************************************************************************
template <typename GraphT>
bool RemovePointsOutside(GraphT* graph, optional<double_t> minX, optional<double_t> maxX, optional<double_t> minY, optional<double_t> maxY, bool keepAll)
{
  if (!minX && !maxX && !minY && !maxY) return true;
  auto outside = [&](int32_t i) {
    const double_t x = graph->GetX()[i];
    const double_t y = graph->GetY()[i];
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
bool RemoveGraphPointsOutside(TGraph* graph, optional<double_t> minX, optional<double_t> maxX, optional<double_t> minY, optional<double_t> maxY, bool keepAll)
{
  return RemovePointsOutside(graph, minX, maxX, minY, maxY, keepAll);
}
bool RemoveGraphPointsOutside(TGraph2D* graph, optional<double_t> minX, optional<double_t> maxX, optional<double_t> minY, optional<double_t> maxY, bool keepAll)
{
  return RemovePointsOutside(graph, minX, maxX, minY, maxY, keepAll);
}

//**************************************************************************************************
/**
 * Scales histogram axis by a constant value.
 */
//**************************************************************************************************
void ScaleAxis(TH1* hist, int16_t axisIndex, double_t scaleFactor)
{
  // the statistics follow the axis: the sums over the entries (their means and spreads are exact, as those of the input), each times
  // the factor for every power of the scaled coordinate
  double_t stats[TH1::kNstat] = {};
  hist->GetStats(stats);
  const int32_t dim = hist->GetDimension();
  // the sums of w·x and w·x² of the axis, then those of its products with the other axes (TH1::GetStats: w, w², wx, wx², wy, wy², wxy,
  // wz, wz², wxz, wyz)
  static const int32_t first[3] = {2, 4, 7};
  static const int32_t mixed[3][2] = {{6, 9}, {6, 10}, {9, 10}};
  stats[first[axisIndex]] *= scaleFactor;
  stats[first[axisIndex] + 1] *= scaleFactor * scaleFactor;
  if (dim >= 2 && axisIndex < 2) stats[6] *= scaleFactor;
  if (dim == 3) {
    for (const int32_t index : mixed[axisIndex]) {
      if (index != 6) stats[index] *= scaleFactor;
    }
  }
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
  hist->PutStats(stats);
}

//**************************************************************************************************
/**
 * Rescales the point coordinates (and associated errors) of a graph along one axis by a constant factor.
 */
//**************************************************************************************************
void ScaleGraphAxis(TGraph* graph, int16_t axis, double_t scaleFactor)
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
void ScaleBentDisplacements(TGraphBentErrors* graph, int16_t axis, int32_t i, double_t factor)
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
optional<multi_error_sums_t> MultiErrorSums(TGraph* graph)
{
  if (!dynamic_cast<TGraphMultiErrors*>(graph)) return nullopt;
  const int32_t n = graph->GetN();
  return multi_error_sums_t{{graph->GetEYlow(), graph->GetEYlow() + n}, {graph->GetEYhigh(), graph->GetEYhigh() + n}};
}

void SwapMultiErrors(TGraph* graph, optional<multi_error_sums_t>& sums, int32_t i)
{
  if (!sums) return;
  auto* multi = static_cast<TGraphMultiErrors*>(graph);
  std::swap(sums->first[i], sums->second[i]);
  for (int32_t e = 0; e < multi->GetNYErrors(); ++e) {
    std::swap(multi->GetEYlow(e)[i], multi->GetEYhigh(e)[i]);
  }
}

void ScaleMultiErrors(TGraph* graph, const optional<multi_error_sums_t>& sums)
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
void ScaleGraphAxis(TGraph2D* graph, int16_t axis, double_t scaleFactor)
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
TF1* ScaleFunc(TF1* func, double_t domainFactorX, double_t contentFactor)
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

TF2* ScaleFunc(TF2* func, double_t domainFactorX, double_t domainFactorY, double_t contentFactor)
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

TF3* ScaleFunc(TF3* func, double_t domainFactorX, double_t domainFactorY, double_t domainFactorZ, double_t contentFactor)
{
  func->AddToGlobalList(false);
  auto origFunc = std::shared_ptr<TF3>(func);
  // a function read from a file without its formula is 0 outside its range, also where a step of the grid ROOT paints it with ends beyond it by rounding
  auto within = [](double_t value, double_t min, double_t max) {
    const double_t rounding = 1e-9 * (max - min);
    return (value < min - rounding || value > max + rounding) ? value : std::clamp(value, min, max);
  };
  auto* newFunc = new TF3(
    origFunc->GetName(),
    [origFunc, domainFactorX, domainFactorY, domainFactorZ, contentFactor, within](double_t* x, double_t*) {
      return contentFactor * origFunc->Eval(within(x[0] / domainFactorX, origFunc->GetXmin(), origFunc->GetXmax()),
                                            within(x[1] / domainFactorY, origFunc->GetYmin(), origFunc->GetYmax()),
                                            within(x[2] / domainFactorZ, origFunc->GetZmin(), origFunc->GetZmax()));
    },
    origFunc->GetXmin() * domainFactorX, origFunc->GetXmax() * domainFactorX,
    origFunc->GetYmin() * domainFactorY, origFunc->GetYmax() * domainFactorY,
    origFunc->GetZmin() * domainFactorZ, origFunc->GetZmax() * domainFactorZ, 0, 3, TF1::EAddToList::kNo);
  CopyFuncAttributes(origFunc.get(), newFunc, contentFactor);
  return newFunc;
}

const TList& PolyBins(TH2Poly* poly)
{
  static const TList noBins;
  return (poly->GetBins()) ? *poly->GetBins() : noBins;
}

}  // end namespace SciRooPlot::transforms

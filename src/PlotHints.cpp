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

#include "PlotHints.h"

#include "SciRooPlot/Logger.h"

#include <TCanvas.h>
#include <TF1.h>
#include <TF2.h>
#include <TGraph.h>
#include <TGraph2D.h>
#include <TGraphPolar.h>
#include <TH1.h>
#include <TH2Poly.h>
#include <TH3.h>
#include <TLatex.h>
#include <TLegend.h>
#include <TLegendEntry.h>
#include <TPave.h>
#include <TPaveText.h>
#include <TProfile3D.h>
#include <TROOT.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "BoxPlacer.h"
#include "DataTransforms.h"
#include "util/Strings.h"

namespace SciRooPlot
{
using std::nullopt;
using std::optional;
using std::string;
using std::vector;
using util::join_strings;
using util::plural;
using util::str_contains;
using util::str_starts_with;
using util::str_upper;

//**************************************************************************************************
/**
 * Warns about a box at a position set for it that lies wholly outside of its pad; hints at one that reaches beyond its pad (it is drawn: the part
 * outside is cut off) or lies on drawn data. The hints only when they are printed: the look at the data costs the occupancy grid of the pad.
 */
//**************************************************************************************************
void PlotHints::HintAtPlacedBox(TPad* pad, const string& boxType, coordinates_t coordinates, double_t upperLeftX, double_t upperLeftY, double_t widthNDC, double_t heightNDC, double_t insetX, double_t insetY) const
{
  // a box wholly outside of its pad is not visible at all (e.g. a position given in pixels)
  if (upperLeftX >= 1. || upperLeftY <= 0. || upperLeftX + widthNDC <= 0. || upperLeftY - heightNDC >= 1.) {
    logger::warning("The {} lies wholly outside of its pad (upper left corner ({:.3g}, {:.3g}), size {:.3g} x {:.3g}, in units of the pad) and is not visible. {}", boxType, upperLeftX, upperLeftY, widthNDC, heightNDC,
                    (coordinates == user_coordinates) ? "Its position in user coordinates is beyond the ranges of the axes." : "Positions in pad or frame coordinates are fractions from 0 to 1.");
    return;
  }
  if (!logger::detail::hints_shown()) return;
  // an upper left corner (in NDC) as the position to set for the box, in its coordinates: to a thousandth of the pad, frame or axis
  // range at least
  auto position = [&](double_t x, double_t y) -> string {
    const auto [setX, setY] = BoxPlacer::PositionToSet(coordinates, pad, x, y);
    const bool inUser = coordinates == user_coordinates && !pad->GetView();
    auto digits = [&](double_t value, double_t range, bool log) {
      if (!inUser || log || !(range > 0.)) return fmt::format("{:.3g}", value);
      const double_t step = std::pow(10., std::floor(std::log10(range)) - 3.);
      return fmt::format("{:.10g}", std::round(value / step) * step);
    };
    const char* system = (inUser) ? "user" : ((coordinates == pad_coordinates) ? "pad" : "frame");
    return fmt::format("({}, {}) in {} coordinates", digits(setX, pad->GetX2() - pad->GetX1(), pad->GetLogx()), digits(setY, pad->GetY2() - pad->GetY1(), pad->GetLogy()), system);
  };
  // where the automatic placement would put it, when there is room beside the data and the other boxes (the remedy named in the hints)
  auto remedy = [&]() -> string {
    const auto freeArea = BoxPlacer(mPainter).FreeAreaInFrame(pad);
    double_t freeX{}, freeY{};
    bool onData{};
    if (pad->GetView() || !BoxPlacer(mPainter).FindFreeSpace(pad, freeArea, widthNDC, heightNDC, best_corner, freeX, freeY, onData) || onData) return "";
    return fmt::format(" There is free room for it with its upper left corner at {}, where SetAutoPlacement() puts it.", position(freeX, freeY + heightNDC));
  };
  if (BoxPlacer::BeyondPad(upperLeftX, upperLeftY, widthNDC, heightNDC)) {
    const auto frame = PlotPainter::FrameInPad(pad);
    logger::hint({"box-beyond-pad", pad->GetNumber()}, "The {} reaches beyond its pad (upper left corner ({:.3g}, {:.3g}), size {:.3g} x {:.3g}, in units of the pad): the part outside of it is cut off.{}", boxType, upperLeftX, upperLeftY, widthNDC, heightNDC,
                 (widthNDC > frame[2] - frame[0]) ? " It is wider than the frame at any position: shorter rows, or a text split into more lines, make it fit." : remedy());
  }
  if (BoxPlacer(mPainter).CoversData(pad, upperLeftX, upperLeftY - heightNDC, widthNDC, heightNDC)) {
    logger::hint({"box-on-data", pad->GetNumber()}, "The {} at the position set for it lies on drawn data (upper left corner ({:.3g}, {:.3g}), size {:.3g} x {:.3g}, in units of the pad).{}", boxType, upperLeftX, upperLeftY, widthNDC, heightNDC, remedy());
  } else if (BoxPlacer(mPainter).CoversData(pad, upperLeftX + insetX, upperLeftY - heightNDC + insetY, widthNDC - 2. * insetX, heightNDC - 2. * insetY, true)) {
    logger::hint({"box-touches-data", pad->GetNumber()}, "The {} at the position set for it touches drawn data, less than 10 pixels away from it (upper left corner ({:.3g}, {:.3g}), size {:.3g} x {:.3g}, in units of the pad).{}", boxType, upperLeftX, upperLeftY, widthNDC, heightNDC, remedy());
  }
  // a box inside the frame whose content (insetX, insetY: the margin around it, none for a box with a border) reaches into the ticks of
  // the frame, or across the axis and its labels; or keeps less room to the ticks than the automatic placement although a small shift
  // away from them is free: squeezed where it need not be. A pad without axes has no ticks to keep away from: one without data (boxes
  // only), and the square around the disc of a polar map, where a text sits in a corner or across the edge of that square
  bool hasTicks{};
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    auto* hist = dynamic_cast<TH1*>(obj);
    if (!hist) continue;
    if (str_starts_with(hist->GetName(), PlotPainter::kAxisHistPrefix)) hasTicks = true;
    if (hist->GetDimension() == 2 && PlotPainter::IsFlatPolar(PlotPainter::DrawOption(pad, hist))) {
      hasTicks = false;
      break;
    }
  }
  if (!pad->GetView() && hasTicks) {
    constexpr double_t kOnTicks{0.5};       // in tick lengths: texts beside the tips of the ticks are common and look fine
    constexpr double_t kCloseToTicks{1.2};  // in tick lengths: less than a fifth of a tick beyond their tips
    constexpr double_t kVisibleShift{5.};   // pixels of the plot at scale 1: a smaller shift is not worth a hint
    constexpr double_t tolerance = 1e-6;
    const auto frame = PlotPainter::FrameInPad(pad);
    const auto ticks = BoxPlacer(mPainter).FreeAreaInFrame(pad, kOnTicks);
    const auto close = BoxPlacer(mPainter).FreeAreaInFrame(pad, kCloseToTicks);
    const auto airy = BoxPlacer(mPainter).FreeAreaInFrame(pad);  // where it is moved to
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
        logger::hint({"box-on-ticks", pad->GetNumber()}, "The {} at the position set for it lies on the ticks at the {} edge of the frame, or beyond it (upper left corner ({:.3g}, {:.3g}), size {:.3g} x {:.3g}, in units of the pad; half a tick length inside the frame is ({:.3g}, {:.3g}) to ({:.3g}, {:.3g})).{}",
                     boxType, onTicks, upperLeftX, upperLeftY, widthNDC, heightNDC, ticks[0], ticks[1], ticks[2], ticks[3], remedy());
      }
      const bool fits = content[0] + shift[0] >= airy[0] - tolerance && content[2] + shift[0] <= airy[2] + tolerance && content[1] + shift[1] >= airy[1] - tolerance && content[3] + shift[1] <= airy[3] + tolerance;
      const auto [padWidthPixel, padHeightPixel] = PlotPainter::PadSizePixel(pad);
      const double_t pixelX = shift[0] * padWidthPixel / mPainter.mScale, pixelY = shift[1] * padHeightPixel / mPainter.mScale;
      if (std::max(std::abs(pixelX), std::abs(pixelY)) >= kVisibleShift && fits && !BoxPlacer(mPainter).CoversData(pad, content[0] + shift[0], content[1] + shift[1], content[2] - content[0], content[3] - content[1], true)) {
        string moved;
        if (std::abs(pixelX) >= 1.) moved += fmt::format("{:.0f} pixels to the {}", std::abs(pixelX), (pixelX > 0.) ? "right" : "left");
        if (std::abs(pixelY) >= 1.) moved += fmt::format("{}{:.0f} pixels {}", (moved.empty()) ? "" : " and ", std::abs(pixelY), (pixelY > 0.) ? "up" : "down");
        logger::hint({"box-near-ticks", pad->GetNumber()}, "The {} at the position set for it is close to the ticks at the {} edge of the frame while there is room: moved {} (its upper left corner to {}) it gets the air the automatic placement leaves.", boxType, closeToTicks, moved, position(upperLeftX + shift[0], upperLeftY + shift[1]));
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
      logger::hint({"box-on-box", pad->GetNumber()}, "The {} at the position set for it lies on another box of the pad (upper left corner ({:.3g}, {:.3g}), size {:.3g} x {:.3g}, in units of the pad).{}", boxType, upperLeftX, upperLeftY, widthNDC, heightNDC,
                   remedy());
      break;
    }
  }
}

//**************************************************************************************************
/**
 * Warns about 1d histograms and graphs that lie entirely beyond one edge of the frame of a flat pad (called once the pad is updated,
 * so that its ranges are final): every bin or point with its error bars, a filled histogram, the area filled below a graph and its bars down to zero. Data beyond two edges is
 * not warned about, since its lines may cross the frame. A histogram drawn with markers or error bars whose bins within the x range of
 * the frame are all empty shows nothing either: warned about. For data partly in the frame: a hint at the bins (not empty) or points
 * within the x range of the frame whose values lie above or below it, cut off, else at the error bars ending a little beyond it; where
 * the plot chose no y range (chosenRange) the bins or points are a warning at the verbosities that show no hints. One pass over the bins
 * or points of each item.
 */
//**************************************************************************************************
void PlotHints::ReportOutsideFrame(TPad* pad, bool chosenRange) const
{
  const bool collectHints = logger::detail::hints_shown();
  const bool warnCut = !collectHints && !chosenRange && !logger::muted() && !logger::detail::is_accepted({"data-cut-off", pad->GetNumber()});
  const bool countCut = collectHints || warnCut;
  // values at a range end are on the frame, also when they come back from a log axis a rounding error beyond it
  const auto countFrame = PlotPainter::CountedFrame(pad);
  const double_t xMin = countFrame[0], yMin = countFrame[1], xMax = countFrame[2], yMax = countFrame[3];
  // for the hints at how the data sits in the frame: where the points lie along x, and their values (only collected for the hints)
  size_t pointsInFrame{}, pointsAtStart{};
  double_t xFirst{std::numeric_limits<double_t>::max()}, xLast{std::numeric_limits<double_t>::lowest()};
  vector<double_t> values;
  bool hasReferenceLine{};
  constexpr double_t kStartOfAxis{0.1};  // of the x range of the frame
  for (TObjLink* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
    TObject* obj = link->GetObject();
    // the data of the pad: named <number>:<name>
    const auto number = PlotPainter::DataNumber(obj);
    hasReferenceLine = hasReferenceLine || number == 0u;
    if (!number) continue;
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
    PlotPainter::frame_count_t counted;
    double_t lowestCut{std::numeric_limits<double_t>::max()}, highestCut{std::numeric_limits<double_t>::lowest()};  // of the values cut off
    // the error bars of values in the frame that end a little beyond it (one ending far out belongs to a value that says little)
    constexpr double_t kLittleBeyond{0.25};  // of the height of the frame
    const bool errorBars = collectHints && str_contains(str_upper(PlotPainter::GetLegendSymbol(obj, link->GetOption()).elements), "E");
    const bool fromZero = std::abs(yMin) < 1e-6 * (yMax - yMin);  // (the counted frame is a rounding error larger)
    size_t barsCut{};
    double_t lowestBar{yMin}, highestBar{yMax};
    const auto countBar = [&](double_t x, double_t y, const std::pair<double_t, double_t>& bar) {
      if (!errorBars || x < xMin || x > xMax || !(y >= yMin && y <= yMax)) return;
      const auto height = [&](double_t value) { return (pad->GetLogy()) ? std::log10(value) : value; };
      const double_t little = kLittleBeyond * (height(yMax) - height(yMin));
      const bool above = bar.second > yMax && height(bar.second) <= height(yMax) + little;
      const bool below = !pad->GetLogy() && !fromZero && bar.first < yMin && bar.first >= yMin - little;  // (an axis starting at zero is meant to)
      if (above) highestBar = std::max(highestBar, bar.second);
      if (below) lowestBar = std::min(lowestBar, bar.first);
      if (above || below) ++barsCut;
    };
    const auto count = [&](double_t x, double_t y) {
      counted.Add(x, y, countFrame, pad->GetLogy());
      if (x < xMin || x > xMax || !std::isfinite(y)) return;
      if (y > yMax) highestCut = std::max(highestCut, y);
      if (y < yMin && (!pad->GetLogy() || y > 0.)) lowestCut = std::min(lowestCut, y);
      if (y < yMin || y > yMax || !collectHints) return;
      ++pointsInFrame;
      if (x <= xMin + kStartOfAxis * (xMax - xMin)) ++pointsAtStart;
      xFirst = std::min(xFirst, x);
      xLast = std::max(xLast, x);
      values.push_back(y);
    };
    string unit;
    bool skipsEmpty{};
    if (auto* hist = dynamic_cast<TH1*>(obj); hist && hist->GetDimension() == 1) {
      unit = "bins";
      const optional<double_t> base = FillBase(pad, hist, link->GetOption());
      // an empty bin shows nothing where markers or error bars are drawn (unless with E0 or P0); steps, a line, a curve and bars show
      // it at zero
      const TString option = PlotPainter::SymbolOption(link->GetOption());
      skipsEmpty = (option.Contains("E") || option.Contains("P") || PlotPainter::HasErrors(hist)) && !option.Contains("HIST") && !option.Contains("L") && !option.Contains("C") && !option.Contains("B") && !option.Contains("E0") && !option.Contains("P0");
      for (int32_t bin = hist->GetXaxis()->GetFirst(); bin <= hist->GetXaxis()->GetLast() && (!inside || countCut); ++bin) {  // the bins drawn
        const double_t content = hist->GetBinContent(bin);
        if (!std::isfinite(content)) continue;
        if (content == 0. && skipsEmpty) continue;
        if (countCut && content != 0.) count(hist->GetXaxis()->GetBinCenter(bin), content);
        const auto [low, high] = VerticalExtent(hist, bin, base, DrawsErrors(hist, link->GetOption()));
        add(hist->GetXaxis()->GetBinLowEdge(bin), hist->GetXaxis()->GetBinUpEdge(bin), low, high);
        countBar(hist->GetXaxis()->GetBinCenter(bin), content, VerticalExtent(hist, bin, nullopt, true));
      }
    } else if (auto* graph = dynamic_cast<TGraph*>(obj)) {
      // a band or boxes lie within the error bars of the points, a filled area or bars reach from the points to their base
      unit = "points";
      const optional<double_t> base = FillBase(pad, graph, link->GetOption());
      for (int32_t i = 0; i < graph->GetN() && (!inside || countCut); ++i) {
        const double_t x = graph->GetPointX(i);
        const double_t y = graph->GetPointY(i);
        if (countCut) count(x, y);
        const bool withErrors = DrawsErrors(graph, link->GetOption());
        const auto [low, high] = VerticalExtent(graph, i, base, withErrors);
        add(x - ((withErrors) ? std::max(graph->GetErrorXlow(i), 0.) : 0.), x + ((withErrors) ? std::max(graph->GetErrorXhigh(i), 0.) : 0.), low, high);
        countBar(x, y, VerticalExtent(graph, i, nullopt, withErrors));
      }
    } else {
      continue;
    }
    const string dataName = mPainter.NameOf(obj);
    // (data wholly on one side of the frame gets the warning below instead; on a log axis the values below it are a tail cut on purpose)
    if (pad->GetLogy()) {
      counted.below = 0;
      lowestCut = yMin;
    }
    if ((inside || (left + right + below + above) != 1) && (counted.above || counted.below)) {
      string where = (counted.above) ? "above it" : "below it";
      if (counted.above && counted.below) where = fmt::format("above and below it ({} above)", counted.above);
      // how far they reach: the range that shows them
      string reach;
      if (highestCut > yMax) reach = fmt::format("up to {:.3g}", highestCut);
      if (lowestCut < yMin) reach += fmt::format("{}down to {:.3g}", (reach.empty()) ? "" : ", ", lowestCut);
      // (not for a rounding error: values beyond the frame by less than a pixel)
      constexpr double_t kVisible{0.002};  // of the height of the frame
      auto height = [&](double_t y) { return (pad->GetLogy()) ? std::log10(y) : y; };
      const double_t beyond = std::max((counted.above) ? height(highestCut) - height(yMax) : 0., (counted.below) ? height(yMin) - height(lowestCut) : 0.);
      if (warnCut && beyond > kVisible * (height(yMax) - height(yMin))) {
        logger::warning("{} of the {} {} of data {} in pad {} lie {} the frame and are cut off: the first data decides its range. All of them are shown with {}.", counted.above + counted.below, counted.values, unit, dataName, pad->GetNumber(),
                        (counted.above && counted.below) ? "above or below" : ((counted.above) ? "above" : "below"), RangeCall(pad->GetNumber(), 'Y', std::min(yMin, lowestCut), std::max(yMax, highestCut), pad->GetLogy()));
      }
      logger::hint({"data-cut-off", pad->GetNumber()}, "{} of the {} {} of data {} ({}) within the x range of the frame of pad {} lie {}: cut off{}.", counted.above + counted.below, counted.values, unit, *number, dataName, pad->GetNumber(), where,
                   (reach.empty()) ? "" : fmt::format(" (they reach {}; the first data, or the data set with SetDefinesFrame, decides the frame: a Y range holding that shows them: {})", reach, RangeCall(pad->GetNumber(), 'Y', std::min(yMin, lowestCut), std::max(yMax, highestCut), pad->GetLogy())));
    } else if (barsCut) {
      logger::hint({"error-bars-cut", pad->GetNumber()}, "Error bars of data {} ({}) end beyond the frame of pad {}, cut off at {} {}: {} shows them.", *number, dataName, pad->GetNumber(), barsCut, (barsCut == 1) ? unit.substr(0, unit.size() - 1) : unit, RangeCall(pad->GetNumber(), 'Y', lowestBar, highestBar, pad->GetLogy()));
    }
    if (skipsEmpty && !inside && (left + right + below + above) == 0) {
      // (a histogram without any content is as empty in every range: nothing to point at)
      const auto* hist = static_cast<const TH1*>(obj);
      bool filled{};
      for (int32_t bin = 1; bin <= hist->GetNbinsX() && !filled; ++bin)
        filled = hist->GetBinContent(bin) != 0.;
      if (!filled) continue;
      logger::warning("Data {} has no bin with content within the x range of the frame of its pad (the first data, or the data set with SetDefinesFrame, decides the frame): nothing of it is visible.", dataName);
      continue;
    }
    if (inside || (left + right + below + above) != 1) continue;
    const char* where = (left) ? "left of" : (right) ? "right of"
                                           : (below) ? "below"
                                                     : "above";
    logger::warning("Data {} lies entirely {} the frame of its pad (the first data, or the data set with SetDefinesFrame, decides the frame): nothing of it is visible.", dataName, where);
  }
  if (!collectHints) return;
  // most points crowd at the start of a linear axis while the values span orders of magnitude: a log axis shows them
  constexpr size_t kEnoughPoints{10};
  constexpr double_t kCrowded{0.5}, kCrowdedY{0.8}, kSpanX{100.}, kSpanY{1000.};  // along y more: the tails of a peak lie low too
  if (!pad->GetLogx() && pointsInFrame >= kEnoughPoints && xFirst > 0. && xLast >= kSpanX * xFirst && pointsAtStart >= kCrowded * pointsInFrame) {
    logger::hint({"log-x", pad->GetNumber()}, "{:.0f}% of the points of pad {} lie in the first tenth of its X axis while they span {:.3g} to {:.3g}: a log X axis (plot[{}]['X'].SetLog()) spreads them.", 100. * pointsAtStart / pointsInFrame, pad->GetNumber(), xFirst, xLast, pad->GetNumber());
  }
  if (!pad->GetLogy() && !hasReferenceLine && values.size() >= kEnoughPoints) {
    const auto [lowest, highest] = std::minmax_element(values.begin(), values.end());
    const auto atBottom = std::count_if(values.begin(), values.end(), [&](double_t value) { return value <= yMin + kStartOfAxis * (yMax - yMin); });
    const auto smallestPositive = std::min_element(values.begin(), values.end(), [](double_t a, double_t b) { return (a > 0.) && (b <= 0. || a < b); });
    if (*lowest >= 0. && *smallestPositive > 0. && *highest >= kSpanY * *smallestPositive && atBottom >= kCrowdedY * values.size()) {
      logger::hint({"log-y", pad->GetNumber()}, "{:.0f}% of the values of pad {} lie in the lowest tenth of its Y axis while they span {:.3g} to {:.3g}: a log Y axis (plot[{}]['Y'].SetLog()) shows them.", 100. * atBottom / values.size(), pad->GetNumber(), *smallestPositive, *highest, pad->GetNumber());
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
      logger::hint({"outliers-set-range", pad->GetNumber()}, "Nine of ten values of pad {} lie between {:.3g} and {:.3g}, {:.0f}% of the height of its frame ({:.3g} to {:.3g}): a few values far out set the range; {} shows the differences (the values far out are then cut off on purpose: plot[{}].AcceptHint(\"data-cut-off\")).", pad->GetNumber(), low, high,
                   100. * bulk / (yMax - yMin), yMin, yMax, RangeCall(pad->GetNumber(), 'Y', low - 0.4 * bulk, high + 0.4 * bulk, false), pad->GetNumber());
    }
  }
}

//**************************************************************************************************
/**
 * Warns about the axes of a pad ROOT cannot draw, which leaves the pad empty: those without extent (a histogram with automatic range that
 * was never filled, a function from 1 to 1) and those whose ends are infinite or not a number (values next to the largest number, a
 * broken input) or closer together than ROOT can divide. Returns whether there is one.
 */
//**************************************************************************************************
bool PlotHints::ReportUndrawableAxis(TPad* pad, const TH1* axisHist) const
{
  bool found{};
  const auto look = [&](char axisLabel, double_t min, double_t max) {
    constexpr double_t kSmallestExtent{1e-196};  // ROOT squares and divides it for the labels
    if (std::isfinite(min) && std::isfinite(max) && std::isfinite(max - min) && max - min > kSmallestExtent) return;
    logger::warning("The {} axis of pad {} goes from {} to {}: ROOT cannot draw such an axis, the pad stays empty.", axisLabel, pad->GetNumber(), min, max);
    found = true;
  };
  look('X', axisHist->GetXaxis()->GetXmin(), axisHist->GetXaxis()->GetXmax());
  if (axisHist->GetDimension() > 1) {
    look('Y', axisHist->GetYaxis()->GetXmin(), axisHist->GetYaxis()->GetXmax());
  } else if (!pad->GetView()) {
    look('Y', pad->GetUymin(), pad->GetUymax());
  }
  if (axisHist->GetDimension() > 2) look('Z', axisHist->GetZaxis()->GetXmin(), axisHist->GetZaxis()->GetXmax());
  return found;
}

//**************************************************************************************************
/**
 * Warns about 2d and 3d data and functions of which nothing is seen in the frame of a pad, flat or a 3d view (called once the pad is
 * updated): no bin with content in the ranges of the axes, or none that reaches the lower end of the colour scale; a 1d function or the
 * points of a 2d graph beyond one edge, a 2d function defined elsewhere; a 3d function without a zero in the ranges, whose surface is
 * all ROOT draws of it. Data without any content is empty in every range: not warned about.
 */
//**************************************************************************************************
void PlotHints::ReportUnseen(TPad* pad, const TH1* axisHist) const
{
  const bool inView = pad->GetView() != nullptr;
  auto frame = PlotPainter::CountedFrame(pad);
  if (inView) {
    const TAxis *x = axisHist->GetXaxis(), *y = axisHist->GetYaxis();
    frame = {x->GetBinLowEdge(x->GetFirst()), y->GetBinLowEdge(y->GetFirst()), x->GetBinUpEdge(x->GetLast()), y->GetBinUpEdge(y->GetLast())};
  }
  const double_t xMin = frame[0], yMin = frame[1], xMax = frame[2], yMax = frame[3];
  for (TObjLink* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
    TObject* obj = link->GetObject();
    const auto number = PlotPainter::DataNumber(obj);
    if (!number || number == 0u) continue;
    const auto outside = [&](double_t x1, double_t x2, double_t y1, double_t y2) -> string {
      if (x2 < xMin) return "left of";
      if (x1 > xMax) return "right of";
      if (y2 < yMin) return "below";
      return (y1 > yMax) ? "above" : "";
    };
    string where;
    if (auto* hist = dynamic_cast<TH1*>(obj); hist && hist->GetDimension() > 1) {
      bool filled{}, inRange{}, visible{};
      if (auto* poly = dynamic_cast<TH2Poly*>(hist)) {
        for (auto* bin : TRangeDynCast<TH2PolyBin>(poly->GetBins())) {
          if (!bin || bin->GetContent() == 0.) continue;
          filled = true;
          if (outside(bin->GetXMin(), bin->GetXMax(), bin->GetYMin(), bin->GetYMax()).empty()) visible = inRange = true;
        }
      } else {
        const auto shown = [&](const TAxis* axis, double_t min, double_t max, int32_t bin) {
          if (inView) return bin >= axis->GetFirst() && bin <= axis->GetLast();
          const double_t edge = 1e-3 * axis->GetBinWidth(bin);  // a bin that ends where the frame begins is not in it
          return axis->GetBinUpEdge(bin) - min > edge && max - axis->GetBinLowEdge(bin) > edge;
        };
        // colours and boxes start at the minimum of the scale, texts are written whatever it is
        const bool fromMinimum = !inView && axisHist->GetDimension() == 2 && axisHist->GetMinimumStored() != kUnsetRange && !TString(link->GetOption()).Contains("TEXT", TString::kIgnoreCase);
        double_t minimum = (fromMinimum) ? axisHist->GetMinimumStored() : std::numeric_limits<double_t>::lowest();
        // cells below the lowest of the levels set or stored are left out
        if (!inView && hist->TestBit(TH1::kUserContour) && hist->GetContour() > 0 && TString(link->GetOption()).Contains("COL", TString::kIgnoreCase)) minimum = std::max(minimum, hist->GetContourLevel(0));
        const auto look = [&](bool all) {  // at the bins in the ranges, or at all of them
          for (int32_t z = 1; z <= hist->GetNbinsZ(); ++z) {
            if (!all && inView && hist->GetDimension() == 3 && !shown(hist->GetZaxis(), 0., 0., z)) continue;
            for (int32_t y = 1; y <= hist->GetNbinsY(); ++y) {
              if (!all && !shown(hist->GetYaxis(), yMin, yMax, y)) continue;
              for (int32_t x = 1; x <= hist->GetNbinsX(); ++x) {
                if (!all && !shown(hist->GetXaxis(), xMin, xMax, x)) continue;
                const double_t content = hist->GetBinContent(x, y, z);
                if (content == 0. || !std::isfinite(content)) continue;
                filled = true;
                if (all) return;
                inRange = true;
                if (content >= minimum) {
                  visible = true;
                  return;
                }
              }
            }
          }
        };
        look(false);
        if (!filled) look(true);
        // a log scale has no colour for negative cells: ROOT gives them the one of the smallest values
        if (!inView && pad->GetLogz() && hist->GetDimension() == 2 && TString(link->GetOption()).Contains("COL", TString::kIgnoreCase)) {
          size_t nNegative{};
          for (int32_t y = 1; y <= hist->GetNbinsY(); ++y) {
            for (int32_t x = 1; x <= hist->GetNbinsX(); ++x) {
              if (hist->GetBinContent(x, y) < 0. && shown(hist->GetXaxis(), xMin, xMax, x) && shown(hist->GetYaxis(), yMin, yMax, y)) ++nNegative;
            }
          }
          if (nNegative > 0) {
            logger::warning("{} of data {} in the frame of its pad {} negative: on the log Z axis {} the colour of the smallest values.", (nNegative == 1) ? "1 bin" : fmt::format("{} bins", nNegative), mPainter.NameOf(obj),
                            (nNegative == 1) ? "is" : "are", (nNegative == 1) ? "it has" : "they have");
          }
        }
        // (an iso surface loses the bins beyond the axes, see FitToView: its statistics tell that there were some)
        if (!filled && inView) {
          double_t stats[TH1::kNstat]{};
          hist->GetStats(stats);
          filled = stats[(hist->InheritsFrom(TProfile3D::Class())) ? 11 : 0] != 0.;  // (the sum of the contents, of a profile that of its values)
        }
      }
      if (visible || !filled) continue;
      if (inRange) {
        logger::warning("The contents of data {} in the frame of its pad all lie below its Z axis or colour levels: nothing of it is visible.", mPainter.NameOf(obj));
      } else {
        logger::warning("Data {} has no bin with content within the frame of its pad: nothing of it is visible.", mPainter.NameOf(obj));
      }
      continue;
    }
    if (auto* graph = dynamic_cast<TGraph2D*>(obj); graph && graph->GetN() > 0) {
      const auto [x1, x2] = std::minmax_element(graph->GetX(), graph->GetX() + graph->GetN());
      const auto [y1, y2] = std::minmax_element(graph->GetY(), graph->GetY() + graph->GetN());
      where = outside(*x1, *x2, *y1, *y2);
    } else if (auto* func = dynamic_cast<TF1*>(obj); func && func->GetNdim() == 3) {
      double_t low[3]{}, high[3]{};
      func->GetRange(low[0], low[1], low[2], high[0], high[1], high[2]);
      constexpr int32_t kSteps{30};  // as many as ROOT draws the surface with
      bool positive{}, negative{};
      const auto at = [&](int32_t axis, int32_t step) { return low[axis] + (high[axis] - low[axis]) * step / kSteps; };
      for (int32_t i = 0; i < (kSteps + 1) * (kSteps + 1) * (kSteps + 1) && !(positive && negative); ++i) {
        const double_t value = func->Eval(at(0, i % (kSteps + 1)), at(1, i / (kSteps + 1) % (kSteps + 1)), at(2, i / (kSteps + 1) / (kSteps + 1)));
        positive = positive || value >= 0.;
        negative = negative || value <= 0.;
      }
      if (!positive || !negative) logger::warning("Function {} is zero nowhere in the ranges of the axes of its pad: nothing is drawn, as a 3d function is drawn as the surface where it is zero.", mPainter.NameOf(obj));
      continue;
    } else if (func && !inView) {
      double_t x1{}, x2{}, y1{yMin}, y2{yMax}, z1{}, z2{};
      func->GetRange(x1, y1, z1, x2, y2, z2);
      if (func->GetNdim() == 1) {
        y1 = std::numeric_limits<double_t>::max();
        y2 = std::numeric_limits<double_t>::lowest();
        constexpr int32_t kSteps{100};
        const double_t from = std::max(x1, xMin), to = std::min(x2, xMax);
        for (int32_t i = 0; i <= kSteps && from <= to; ++i) {
          const double_t value = func->Eval(from + (to - from) * i / kSteps);
          if (!(std::abs(value) <= PlotPainter::kLargestFunctionValue)) continue;
          y1 = std::min(y1, value);
          y2 = std::max(y2, value);
        }
        if (from <= to && y1 > y2) continue;  // nowhere a number ROOT can draw: said when it is drawn
      }
      where = outside(x1, x2, y1, y2);
    }
    if (where.empty()) continue;
    logger::warning("Data {} lies entirely {} the frame of its pad (the first data, or the data set with SetDefinesFrame, decides the frame): nothing of it is visible.", mPainter.NameOf(obj), where);
  }
}

//**************************************************************************************************
/**
 * The value the fill of a graph drawn in a pad reaches to from its points: the base of the area filled below it (DrawFillBelow, the
 * polygon drawn for it starts there), zero for bars; none for a graph without such a fill.
 */
//**************************************************************************************************
optional<double_t> PlotHints::FillBase(const TVirtualPad* pad, const TObject* obj, TString option)
{
  const auto* graph = dynamic_cast<const TGraph*>(obj);
  option.ToUpper();
  if (graph && option.Contains("B")) return 0.;  // bars are drawn from zero also without a fill, as outlines
  const auto* fill = dynamic_cast<const TAttFill*>(obj);
  if (!fill || fill->GetFillStyle() == 0 || fill->GetFillColor() == 0) return nullopt;
  if (!graph) return 0.;  // a filled histogram
  const auto* area = dynamic_cast<TGraph*>(pad->GetListOfPrimitives()->FindObject((string("fill_") + graph->GetName()).data()));
  return (area && area->GetN() == graph->GetN() + 2) ? optional<double_t>{area->GetPointY(0)} : nullopt;
}

//**************************************************************************************************
/**
 * Whether the option draws the errors of a 1d histogram or graph: a histogram with an E, or with stored errors unless HIST is given
 * (THistPainter::MakeChopt), a graph unless X is given (lines, curves, bars and areas alone).
 */
//**************************************************************************************************
bool PlotHints::DrawsErrors(const TObject* obj, const string& drawOption)
{
  const TString option = PlotPainter::SymbolOption(drawOption);
  if (obj->InheritsFrom(TH1::Class())) return (option.Contains("E") || (!option.Contains("HIST") && PlotPainter::HasErrors(obj))) && PlotPainter::HasErrors(obj, true);
  return !option.Contains("X");
}

std::pair<double_t, double_t> PlotHints::VerticalExtent(const TObject* obj, int32_t i, const optional<double_t>& fillBase, bool withErrors)
{
  double_t low{}, high{};
  if (const auto* hist = dynamic_cast<const TH1*>(obj)) {
    const double_t content = hist->GetBinContent(i);
    low = content - ((withErrors) ? hist->GetBinErrorLow(i) : 0.);
    high = content + ((withErrors) ? hist->GetBinErrorUp(i) : 0.);
  } else if (const auto* graph = dynamic_cast<const TGraph*>(obj)) {
    const double_t y = graph->GetPointY(i);
    low = y - ((withErrors) ? std::max(graph->GetErrorYlow(i), 0.) : 0.);  // -1 for graphs without errors
    high = y + ((withErrors) ? std::max(graph->GetErrorYhigh(i), 0.) : 0.);
  }
  if (fillBase) {
    low = std::min(low, *fillBase);
    high = std::max(high, *fillBase);
  }
  return {low, high};
}

//**************************************************************************************************
/**
 * The line, marker and fill of 1d data (a histogram, graph or function); none for 2d and 3d data, coloured by the palette.
 */
//**************************************************************************************************
optional<PlotHints::attributes_t> PlotHints::Attributes1d(const TObject* obj)
{
  const auto* hist = dynamic_cast<const TH1*>(obj);
  if ((hist && hist->GetDimension() > 1) || obj->InheritsFrom(TGraph2D::Class()) || obj->InheritsFrom(TF2::Class())) return nullopt;
  const auto* line = dynamic_cast<const TAttLine*>(obj);
  const auto* marker = dynamic_cast<const TAttMarker*>(obj);
  const auto* fill = dynamic_cast<const TAttFill*>(obj);
  if (!line || !marker || !fill) return nullopt;
  return attributes_t{line, marker, fill};
}

//**************************************************************************************************
/**
 * Hints at data of a pad drawn alike, which nothing tells apart: the same drawing option and the same colours, styles and sizes of lines,
 * markers and fills (2d data, coloured by the palette, and the reference function are not compared). Only at verbosity hint.
 */
//**************************************************************************************************
void PlotHints::HintAlikeData(TPad* pad) const
{
  if (!logger::detail::hints_shown()) return;
  // the look of each data item: its first primitive, named <number>:<name>
  using look_t = std::tuple<string, Color_t, Style_t, Width_t, Color_t, Style_t, Size_t, Color_t, Style_t>;
  std::map<uint32_t, look_t> looks;
  for (TObjLink* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
    TObject* obj = link->GetObject();
    const auto number = PlotPainter::DataNumber(obj);
    if (!number || number == 0u) continue;  // not data, or the reference function
    const auto attributes = Attributes1d(obj);
    if (!attributes) continue;
    const auto [line, marker, fill] = *attributes;
    // the drawing option without SAME (all but the first data have it)
    TString option = link->GetOption();
    option.ToUpper();
    option.ReplaceAll("SAME", "");
    option.ReplaceAll(" ", "");
    looks.emplace(*number, look_t{option.Data(), line->GetLineColor(), line->GetLineStyle(), line->GetLineWidth(), marker->GetMarkerColor(), marker->GetMarkerStyle(), marker->GetMarkerSize(), fill->GetFillColor(), fill->GetFillStyle()});
  }
  for (auto it = looks.begin(); it != looks.end(); ++it) {
    const auto alike = std::find_if(looks.begin(), it, [&](const auto& earlier) { return earlier.second == it->second; });
    if (alike != it) {
      logger::hint({"data-alike", pad->GetNumber()}, "Data {} and {} of pad {} look alike (the same drawing option, colours and styles): nothing tells them apart; SetColor or SetMarkerStyle on data {} does.", alike->first, it->first, pad->GetNumber(), it->first);
    }
  }
}

//**************************************************************************************************
/**
 * Hints at 1d data squeezed into a small part of the height of a flat pad with a linear y axis and only 1d data (counted are the values
 * within the x range of the frame with their error bars, a filled histogram, the area filled below a graph and its bars down to zero, and functions between their lowest and highest
 * value there): all data of the pad within less than a tenth of the y range, so that it looks flat (a range set too wide); data without
 * any spread is left alone. Likewise along a linear x axis: all data (bins with contents, points, functions) within less than a quarter of
 * its width, the rest of the frame empty (a range set too wide, or a histogram booked wider than it was filled). Only at verbosity hint.
 */
//**************************************************************************************************
void PlotHints::HintSqueezedData(TPad* pad) const
{
  if (!logger::detail::hints_shown()) return;
  const auto frame = PlotPainter::CountedFrame(pad);
  const double_t frameHeight = frame[3] - frame[1];
  if (!(frameHeight > 0.)) return;
  // the lowest and highest value of the data within the frame, and where along x the data lies
  optional<std::pair<double_t, double_t>> extent, extentX;
  auto addX = [&](double_t low, double_t high) {
    low = std::max(low, frame[0]);
    high = std::min(high, frame[2]);
    if (low <= high) extentX = (extentX) ? std::pair{std::min(extentX->first, low), std::max(extentX->second, high)} : std::pair{low, high};
  };
  for (TObjLink* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
    TObject* obj = link->GetObject();
    const auto* mapHist = dynamic_cast<TH1*>(obj);
    if ((mapHist && mapHist->GetDimension() > 1) || obj->InheritsFrom(TGraph2D::Class())) return;  // a map fills the frame
    const auto number = PlotPainter::DataNumber(obj);
    if (!number || number == 0u) continue;  // not data, or the reference function
    auto add = [&](double_t x, double_t low, double_t high) {
      if (x < frame[0] || x > frame[2] || !std::isfinite(low) || !std::isfinite(high)) return;
      low = std::max(low, frame[1]);
      high = std::min(high, frame[3]);
      if (low > high) return;
      extent = (extent) ? std::pair{std::min(extent->first, low), std::max(extent->second, high)} : std::pair{low, high};
    };
    if (auto* hist = dynamic_cast<TH1*>(obj); hist && hist->GetDimension() == 1) {
      const optional<double_t> base = FillBase(pad, hist, link->GetOption());
      for (int32_t bin = hist->GetXaxis()->GetFirst(); bin <= hist->GetXaxis()->GetLast(); ++bin) {  // the bins drawn
        if (hist->GetBinContent(bin) != 0.) addX(hist->GetXaxis()->GetBinLowEdge(bin), hist->GetXaxis()->GetBinUpEdge(bin));
        if (hist->GetBinContent(bin) == 0. && !base) continue;
        const auto [low, high] = VerticalExtent(hist, bin, base, DrawsErrors(hist, link->GetOption()));
        add(hist->GetXaxis()->GetBinCenter(bin), low, high);
      }
    } else if (auto* graph = dynamic_cast<TGraph*>(obj)) {
      const optional<double_t> base = FillBase(pad, graph, link->GetOption());  // a filled area or bars reach to it
      for (int32_t i = 0; i < graph->GetN(); ++i) {
        const auto [low, high] = VerticalExtent(graph, i, base, DrawsErrors(graph, link->GetOption()));
        add(graph->GetPointX(i), low, high);
        addX(graph->GetPointX(i), graph->GetPointX(i));
      }
    } else if (auto* func = dynamic_cast<TF1*>(obj); func && func->GetNdim() == 1) {
      const double_t xLow = std::max(frame[0], func->GetXmin()), xHigh = std::min(frame[2], func->GetXmax());
      if (xLow < xHigh) add(0.5 * (xLow + xHigh), func->GetMinimum(xLow, xHigh), func->GetMaximum(xLow, xHigh));
      addX(func->GetXmin(), func->GetXmax());
    }
  }
  // data without any spread (a constant, a single point) looks flat in every range
  if (!pad->GetLogy() && extent && extent->second > extent->first && extent->second - extent->first < frameHeight / 10.) {
    logger::hint({"flat-data", pad->GetNumber()}, "The data of pad {} fill only {:.2g}% of the height of its y axis and look flat: {} shows them (where the range is set, leaving it out gives the automatic one).", pad->GetNumber(),
                 100. * (extent->second - extent->first) / frameHeight, RangeCall(pad->GetNumber(), 'Y', extent->first, extent->second, false));
  }
  const double_t frameWidth = frame[2] - frame[0];
  if (!pad->GetLogx() && extentX && extentX->second > extentX->first && extentX->second - extentX->first < frameWidth / 4.) {
    logger::hint({"narrow-x", pad->GetNumber()}, "The data of pad {} lie within {:.2g}% of the width of its x axis, from {:.3g} to {:.3g}, the rest of the frame is empty: {} shows them.", pad->GetNumber(), 100. * (extentX->second - extentX->first) / frameWidth, extentX->first,
                 extentX->second, RangeCall(pad->GetNumber(), 'X', extentX->first, extentX->second, false));
  }
}

//**************************************************************************************************
/**
 * Hints at the histograms of a frame drawn with HBAR (bins along the vertical axis, bars along the horizontal one), as for other frames:
 * bars cut off at the left or right of the frame, and bars within less than a quarter of the height of a linear axis, the rest empty.
 * Only at verbosity hint.
 */
//**************************************************************************************************
void PlotHints::HintHBars(TPad* pad) const
{
  if (!logger::detail::hints_shown()) return;
  const auto frame = PlotPainter::CountedFrame(pad);  // pad coordinates: x the values, y the bins
  const double_t valueMin = frame[0], binMin = frame[1], valueMax = frame[2], binMax = frame[3];
  optional<std::pair<double_t, double_t>> extent;  // along the bins, of those with contents
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    const auto number = PlotPainter::DataNumber(obj);
    auto* hist = dynamic_cast<TH1*>(obj);
    if (!number || number == 0u || !hist || hist->GetDimension() != 1 || !PlotPainter::IsHBarFrame(pad, hist)) continue;
    size_t bins{}, left{}, right{};
    double_t lowestCut{std::numeric_limits<double_t>::max()}, highestCut{std::numeric_limits<double_t>::lowest()};
    for (int32_t bin = hist->GetXaxis()->GetFirst(); bin <= hist->GetXaxis()->GetLast(); ++bin) {  // the bins drawn
      const double_t content = hist->GetBinContent(bin), center = hist->GetXaxis()->GetBinCenter(bin);
      if (!std::isfinite(content) || content == 0. || center < binMin || center > binMax) continue;
      ++bins;
      const double_t low = std::max(hist->GetXaxis()->GetBinLowEdge(bin), binMin), high = std::min(hist->GetXaxis()->GetBinUpEdge(bin), binMax);
      extent = (extent) ? std::pair{std::min(extent->first, low), std::max(extent->second, high)} : std::pair{low, high};
      if (content > valueMax) {
        ++right;
        highestCut = std::max(highestCut, content);
      } else if (content < valueMin && (!pad->GetLogx() || content > 0.)) {
        ++left;
        lowestCut = std::min(lowestCut, content);
      }
    }
    if (left + right == 0 || left + right == bins) continue;  // (none cut off, or the whole histogram beyond the frame: set on purpose)
    const string dataName = mPainter.NameOf(obj);
    const string where = (left && right) ? fmt::format("beyond its left and right edges ({} on the right)", right) : ((right) ? "beyond its right edge" : "beyond its left edge");
    const double_t newMin = (left) ? lowestCut : valueMin, newMax = (right) ? highestCut : valueMax;
    logger::hint({"data-cut-off", pad->GetNumber()}, "{} of the {} bins of data {} ({}) within the y range of the frame of pad {} reach {}: cut off (an X range holding them: {}).", left + right, bins, *number, dataName, pad->GetNumber(), where,
                 RangeCall(pad->GetNumber(), 'X', newMin, newMax, pad->GetLogx()));
  }
  const double_t frameHeight = binMax - binMin;
  if (!pad->GetLogy() && extent && extent->second > extent->first && extent->second - extent->first < frameHeight / 4.) {
    logger::hint({"narrow-x", pad->GetNumber()}, "The bars of pad {} lie within {:.2g}% of the height of its y axis, from {:.3g} to {:.3g}, the rest of the frame is empty: {} shows them.", pad->GetNumber(), 100. * (extent->second - extent->first) / frameHeight, extent->first,
                 extent->second, RangeCall(pad->GetNumber(), 'Y', extent->first, extent->second, false));
  }
}

//**************************************************************************************************
/**
 * The red, green, blue and alpha of a colour index; none for an index without colour.
 */
//**************************************************************************************************
optional<std::array<float_t, 4>> PlotHints::Rgba(Color_t index)
{
  const TColor* color = gROOT->GetColor(index);
  if (!color) return nullopt;
  return std::array<float_t, 4>{color->GetRed(), color->GetGreen(), color->GetBlue(), color->GetAlpha()};
}

//**************************************************************************************************
/**
 * What tells 1d data apart in a pad: the colour of its markers, else of its line, else of its fill, and its marker style (none for other
 * objects and for a colour ROOT does not know).
 */
//**************************************************************************************************
optional<PlotHints::main_look_t> PlotHints::MainLook(TPad* pad, TObject* obj)
{
  const auto attributes = Attributes1d(obj);
  if (!attributes) return nullopt;
  const auto [line, marker, fill] = *attributes;
  const string symbol = PlotPainter::GetLegendSymbol(obj, PlotPainter::DrawOption(pad, obj)).elements;
  const bool hasMarker = symbol.find('P') != string::npos;
  const char colorOf = (hasMarker) ? 'P' : ((symbol.find('L') != string::npos || symbol.find('F') == string::npos) ? 'L' : 'F');
  const auto color = Rgba((colorOf == 'P') ? marker->GetMarkerColor() : ((colorOf == 'L') ? line->GetLineColor() : fill->GetFillColor()));
  if (!color) return nullopt;
  return main_look_t{*color, colorOf, (hasMarker) ? optional<Style_t>{marker->GetMarkerStyle()} : nullopt};
}

//**************************************************************************************************
/**
 * The colour the data of a pad lies on: the fill of the frame, else of the pad, else of the canvas (a fill without fill style or with
 * alpha 0 shows what is behind it).
 */
//**************************************************************************************************
Color_t PlotHints::BackgroundColor(TPad* pad)
{
  auto filled = [](Style_t style, Color_t index) {
    const TColor* color = gROOT->GetColor(index);
    return !IsHollow(style) && (!color || color->GetAlpha() > 0.f);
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
void PlotHints::HintInvisibleData(TPad* pad) const
{
  if (!logger::detail::hints_shown()) return;
  auto rgba = [](Color_t index) { return Rgba(index).value_or(std::array<float_t, 4>{0.f, 0.f, 0.f, 1.f}); };  // an undefined colour as black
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
    const auto number = PlotPainter::DataNumber(obj);
    if (!number || number == 0u) continue;  // not data, or the reference function
    const auto attributes = Attributes1d(obj);
    if (!attributes) continue;
    const auto [line, marker, fill] = *attributes;
    const PlotPainter::legend_symbol_t symbol = PlotPainter::GetLegendSymbol(obj, link->GetOption());
    const string elements = str_upper(symbol.elements);
    if (elements.empty()) {
      // lines and outlines of width 0 are no part of the symbol: data drawn with nothing else is not seen
      if (line->GetLineWidth() == 0) logger::hint({"invisible-data", pad->GetNumber()}, "Data {} of pad {} is drawn invisible (lines: line width 0).", *number, pad->GetNumber());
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
    if (str_contains(elements, "L") || str_contains(elements, "E")) look("lines", (line->GetLineWidth() == 0) ? "line width 0" : unseen(line->GetLineColor()));
    if (str_contains(elements, "F")) {
      // a hollow box is drawn as its outline in the line colour, a hollow fill area (a band) in the fill colour
      if (IsHollow(fill->GetFillStyle())) {
        look("fill", unseen((symbol.outline == PlotPainter::outline_t::thin) ? line->GetLineColor() : fill->GetFillColor()));
      } else {
        look("fill", unseen(fill->GetFillColor()));
      }
    }
    if (!visible && !reasons.empty()) logger::hint({"invisible-data", pad->GetNumber()}, "Data {} of pad {} is drawn invisible ({}).", *number, pad->GetNumber(), reasons);
  }
}

//**************************************************************************************************
/**
 * Hints at bands and error boxes with a fill colour or an alpha of their own but no fill style, for which the pad gives none either (the
 * default of the shipped base plots): ROOT draws only their outline. Boxes in a colour without alpha may be meant as open boxes.
 */
//**************************************************************************************************
void PlotHints::HintHollowFill(TPad* pad) const
{
  if (!logger::detail::hints_shown()) return;
  for (const TObject* obj : *pad->GetListOfPrimitives()) {
    const auto number = PlotPainter::DataNumber(obj);
    const auto definition = mPainter.mPaint.dataDefinitions.find(obj);
    const auto* fill = dynamic_cast<const TAttFill*>(obj);
    if (!number || number == 0u || definition == mPainter.mPaint.dataDefinitions.end() || !fill || !IsHollow(fill->GetFillStyle())) continue;
    const auto kind = PlotPainter::ColouredWithoutFill(*definition->second);
    if (!kind) continue;
    const bool isBand = *kind == band;
    logger::hint({"hollow-fill", pad->GetNumber()}, "Only the outline of the {} of data {} of pad {} is drawn, a colour without fill style fills nothing: SetFillStyle(1001) fills {} (SetFillStyle(0) where the outline is meant).", (isBand) ? "band" : "boxes", *number, pad->GetNumber(),
                 (isBand) ? "it" : "them");
  }
}

//**************************************************************************************************
/**
 * Hints at markers with lines or error bars in another colour where the data sets only one of the two colours: the other one comes from the
 * default colours of its pad. Colours that are both set are meant.
 */
//**************************************************************************************************
void PlotHints::HintTwoColours(TPad* pad) const
{
  if (!logger::detail::hints_shown()) return;
  for (TObjLink* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
    TObject* obj = link->GetObject();
    const auto number = PlotPainter::DataNumber(obj);
    const auto definition = mPainter.mPaint.dataDefinitions.find(obj);
    if (!number || number == 0u || definition == mPainter.mPaint.dataDefinitions.end()) continue;
    const auto set = PlotPainter::OnlyColourSet(*definition->second);
    if (!set) continue;
    const auto attributes = Attributes1d(obj);
    if (!attributes) continue;
    const string elements = str_upper(PlotPainter::GetLegendSymbol(obj, link->GetOption()).elements);
    const bool errorBars = str_contains(elements, "E");
    if (!str_contains(elements, "P") || !(errorBars || str_contains(elements, "L"))) continue;
    auto line = Rgba(attributes->line->GetLineColor()), marker = Rgba(attributes->marker->GetMarkerColor());
    if (!line || !marker) continue;
    (*line)[3] = (*marker)[3];  // only the colours: one of them may be meant paler
    if (Alike(*line, *marker)) continue;
    const char* lines = (errorBars) ? "error bars" : "lines";
    logger::hint({"marker-line-colours", pad->GetNumber()}, "The {} of data {} of pad {} have another colour than its markers: only the colour of the {} is set, the other one is a default of the pad. SetColor sets both.", lines, *number, pad->GetNumber(), (*set == 'P') ? "markers" : lines);
  }
}

//**************************************************************************************************
/**
 * Hints at legends and texts of a pad whose left or upper edges nearly meet: a few pixels apart, which looks like a slip where the
 * same position was meant. Only at verbosity hint.
 */
//**************************************************************************************************
void PlotHints::HintBoxAlignment(TPad* pad) const
{
  if (!logger::detail::hints_shown()) return;
  struct placed_box_t {
    string name;
    std::array<double_t, 2> edges;  // left and upper (in units of the pad): where the content starts; right and lower ends are ragged
    bool atSetPosition;             // not placed automatically: there is a position to change
  };
  auto atSetPosition = [&](double_t x, double_t y) {
    return std::any_of(mPainter.mPaint.boxesAtSetPosition.begin(), mPainter.mPaint.boxesAtSetPosition.end(), [&](const auto& box) { return std::get<0>(box) == pad && std::abs(std::get<1>(box) - x) < 1e-9 && std::abs(std::get<2>(box) - y) < 1e-9; });
  };
  vector<placed_box_t> boxes;
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    auto* pave = dynamic_cast<TPave*>(obj);
    const string name = obj->GetName();
    const bool isLegend = str_starts_with(name, PlotPainter::kLegendBoxPrefix);
    if (!pave || (!isLegend && !str_starts_with(name, PlotPainter::kTextBoxPrefix))) continue;
    // in NDC: those not painted yet still hold them as given
    double_t x1 = pave->GetX1NDC(), x2 = pave->GetX2NDC(), y1 = pave->GetY1NDC(), y2 = pave->GetY2NDC();
    if (x1 == 0. && x2 == 0. && y1 == 0. && y2 == 0.) x1 = pave->GetX1(), x2 = pave->GetX2(), y1 = pave->GetY1(), y2 = pave->GetY2();
    boxes.push_back({fmt::format("{} {}", (isLegend) ? "legend" : "text", PlotPainter::BoxLabel(name)), {x1, y2}, atSetPosition(x1, y2)});
  }
  const auto [padWidthPixel, padHeightPixel] = PlotPainter::PadSizePixel(pad);
  constexpr std::array<const char*, 2> kEdgeNames{"left", "upper"};
  // apart by more than a rounding step and less than what reads as two positions (pixels of the plot at scale 1)
  constexpr double_t kMinApart{1.5}, kMaxApart{10.};
  for (size_t i = 0; i < boxes.size(); ++i) {
    for (size_t j = i + 1; j < boxes.size(); ++j) {
      if (!boxes[i].atSetPosition && !boxes[j].atSetPosition) continue;  // both placed automatically
      for (size_t edge = 0; edge < 2; ++edge) {
        const double_t apart = std::abs(boxes[i].edges[edge] - boxes[j].edges[edge]) * ((edge == 0) ? padWidthPixel : padHeightPixel) / mPainter.mScale;
        if (apart <= kMinApart || apart >= kMaxApart) continue;
        logger::hint({"boxes-misaligned", pad->GetNumber()}, "Boxes {} and {} of pad {} nearly share their {} edge ({:.3g} and {:.3g} in units of the pad, {:.0f} pixels apart): the same position aligns them.", boxes[i].name, boxes[j].name, pad->GetNumber(),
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
vector<std::pair<double_t, double_t>> PlotHints::PointsInFrame(TPad* pad, const TObject* obj)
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
    for (int32_t bin = hist->GetXaxis()->GetFirst(); bin <= hist->GetXaxis()->GetLast(); ++bin) {  // the bins drawn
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
void PlotHints::HintMarkers(TPad* pad) const
{
  if (!logger::detail::hints_shown()) return;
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
    uint32_t number;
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
  const auto [padWidthPixel, padHeightPixel] = PlotPainter::PadSizePixel(pad);
  const auto frame = PlotPainter::FrameInPad(pad);
  const double_t frameWidth = (frame[2] - frame[0]) * padWidthPixel / mPainter.mScale, frameHeight = (frame[3] - frame[1]) * padHeightPixel / mPainter.mScale;  // pixels at scale 1
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    const auto number = PlotPainter::DataNumber(obj);
    if (mPainter.mPaint.dataDefinitions.find(obj) == mPainter.mPaint.dataDefinitions.end() || !number || number == 0u) continue;
    const auto* hist = dynamic_cast<TH1*>(obj);
    const auto* line = dynamic_cast<TAttLine*>(obj);
    const auto* marker = dynamic_cast<TAttMarker*>(obj);
    if ((hist && hist->GetDimension() > 1) || !line || !marker || (!hist && !obj->InheritsFrom(TGraph::Class()))) continue;
    const string symbol = PlotPainter::GetLegendSymbol(obj, PlotPainter::DrawOption(pad, obj)).elements;
    const bool hasMarker = symbol.find('P') != string::npos;
    if (!hasMarker && symbol.find('L') == string::npos) continue;
    const auto color = lab((hasMarker) ? marker->GetMarkerColor() : line->GetLineColor());
    if (!color) continue;
    // too close to the background in lightness to read (yellow or cyan on white), or drawn with the one-pixel dot; the colour of the
    // background itself has the hint of invisible data, and data on a map does not lie on the background
    constexpr double_t kFaint{19.};  // difference in lightness (L of the Lab colour space, 0 to 100); on white: kYellow 3, kCyan 9, kGreen 12, kOrange 16, kGray 18
    const double_t toBackground = std::hypot((*color)[0] - background[0], (*color)[1] - background[1], (*color)[2] - background[2]);
    if (!onMap && toBackground >= kEqualColors && std::abs((*color)[0] - background[0]) < kFaint) {
      logger::hint({"faint-colour", pad->GetNumber()}, "Data {} of pad {} is drawn in a colour that hardly stands out from the background of the frame: a darker colour (SetColor, e.g. kGreen + 2 or kOrange + 7) reads, also in grey scale.", *number, pad->GetNumber());
    }
    if (hasMarker && marker->GetMarkerStyle() == 1) {
      logger::hint({"dot-marker", pad->GetNumber()}, "Data {} of pad {} is drawn with the dot marker of one pixel: SetMarkerStyle(kFullCircle) draws a marker that can be seen.", *number, pad->GetNumber());
    }
    // where the points lie, and how far apart they are (the median distance of neighbours, in pixels at scale 1)
    const auto points = PointsInFrame(pad, obj);
    const double_t apart = [&, frameWidth = frameWidth, frameHeight = frameHeight]() {
      vector<double_t> distances;
      for (size_t i = 1; i < points.size(); ++i) {
        distances.push_back(std::hypot((points[i].first - points[i - 1].first) * frameWidth, (points[i].second - points[i - 1].second) * frameHeight));
      }
      if (distances.empty()) return std::numeric_limits<double_t>::max();
      std::nth_element(distances.begin(), distances.begin() + distances.size() / 2, distances.end());
      return distances[distances.size() / 2];
    }();
    // error bars as wide as the markers: the markers vanish in them (bars of the colour of the markers, ROOT draws them from the edge of the
    // marker); not for points so close that their markers form a curve anyway
    if (hasMarker && symbol.find('E') != string::npos && marker->GetMarkerStyle() != 1 && PlotPainter::HasErrors(obj, true)) {
      const auto markerColor = Rgba(marker->GetMarkerColor()), lineColor = Rgba(line->GetLineColor());
      const double_t markerWidth = 8. * marker->GetMarkerSize(), lineWidth = line->GetLineWidth();  // as set: both scaled after the hints
      if (markerColor && lineColor && Alike(*markerColor, *lineColor) && lineWidth >= markerWidth && apart >= 2. * markerWidth) {
        // thinner lines only where a line of at least one pixel is half as wide as the markers
        const double_t thinnerWidth = std::floor(0.5 * markerWidth);
        const string thinner = (thinnerWidth >= 1.) ? fmt::format(" or thinner lines (SetLineWidth({:.0f}))", thinnerWidth) : "";
        logger::hint({"markers-in-error-bars", pad->GetNumber()}, "The error bars of data {} of pad {} are {:.0f} pixels wide and its markers {:.0f}: the markers vanish in the bars. Larger markers (SetMarkerSize({:.2g})){} show them.", *number, pad->GetNumber(),
                     lineWidth, markerWidth, std::ceil(10. * 1.5 * lineWidth / 8.) / 10., thinner);
      }
    }
    // markers on the upper or lower line of the frame: values at a range end (an efficiency of 1 with the range ending at 1) cannot be
    // told from values beyond it; not at a linear axis starting or ending at zero, the natural end of values that cannot cross it
    // (counts, probabilities), and not along x, where a scan often starts and ends at the frame
    if (hasMarker && marker->GetMarkerStyle() != 1) {
      constexpr double_t kOnFrame{1.};                               // pixels at scale 1: the line of the frame runs through the middle of the marker
      const double_t low = pad->GetUymin(), high = pad->GetUymax();  // log axes: in decades
      const auto atZero = [&](double_t end) { return !pad->GetLogy() && std::abs(end) < 1e-3 * (high - low); };
      const bool lowAtZero = atZero(low), highAtZero = atZero(high);
      const auto onLow = (lowAtZero) ? 0 : std::count_if(points.begin(), points.end(), [&](const auto& point) { return point.second * frameHeight < kOnFrame; });
      const auto onHigh = (highAtZero) ? 0 : std::count_if(points.begin(), points.end(), [&](const auto& point) { return (1. - point.second) * frameHeight < kOnFrame; });
      if (onLow + onHigh > 0) {
        // a range with room for the markers: a twentieth of the frame more at the edges they sit on
        const double_t room = 0.05 * (high - low);
        double_t newLow = (onLow) ? low - room : low, newHigh = (onHigh) ? high + room : high;
        if (pad->GetLogy()) {
          newLow = std::pow(10., newLow);
          newHigh = std::pow(10., newHigh);
        }
        const char* edges = (onLow && onHigh) ? "lower and upper edges" : (onLow) ? "lower edge"
                                                                                  : "upper edge";
        logger::hint({"points-on-frame", pad->GetNumber()}, "{} of the {} points of data {} of pad {} {} on the {} of the frame, its line runs through their markers: {} leaves room for them.", onLow + onHigh, points.size(), *number, pad->GetNumber(),
                     (onLow + onHigh == 1) ? "sits" : "sit", edges, RangeCall(pad->GetNumber(), 'Y', newLow, newHigh, pad->GetLogy(), false));
      }
    }
    drawn.push_back({*number, hasMarker, (hasMarker) ? marker->GetMarkerStyle() : line->GetLineStyle(), (hasMarker) ? inkOfStyle(marker->GetMarkerStyle()) * marker->GetMarkerSize() * marker->GetMarkerSize() : 0., marker->GetMarkerSize(), *color});
    // markers wider than the distance of the points (ROOT draws a marker of size 1 eight pixels wide)
    constexpr size_t kManyPoints{30};
    constexpr double_t kMerging{0.33};  // each marker covered by two thirds: half covered markers are common in spectra with many bins
    if (!hasMarker || points.size() < kManyPoints) continue;
    const double_t width = 8. * marker->GetMarkerSize();  // the size as set: scaled after the hints
    if (apart < kMerging * width) {
      // the size that no longer merges, rounded down to the two digits written; below 0.2 a marker is too small to see
      const double_t fitting = marker->GetMarkerSize() * apart / (kMerging * width);
      const double_t digits = std::pow(10., 1. - std::floor(std::log10(fitting)));
      const double_t smaller = std::floor(fitting * digits) / digits;
      const string smallerCall = (smaller >= 0.2) ? fmt::format("Smaller markers (SetMarkerSize({:.2g})), d", smaller) : "D";
      logger::hint({"merging-markers", pad->GetNumber()}, "The {} points of data {} of pad {} lie {:.1f} pixels apart and their markers are {:.0f} pixels wide: they merge into a band. {}rawing option line or band (SetDrawOption), or wider bins (RebinX(2)) show the shape.", points.size(),
                   *number, pad->GetNumber(), apart, width, smallerCall);
    }
  }
  // marker styles that look much smaller than the largest of the pad
  constexpr double_t kMuchSmaller{0.45};  // stars and diamonds beside circles, squares, triangles or crosses of the same marker size
  const auto largest = std::max_element(drawn.begin(), drawn.end(), [](const drawn_t& a, const drawn_t& b) { return a.ink < b.ink; });
  for (const drawn_t& data : drawn) {
    // (markers of the same style in another size are set so)
    if (!data.hasMarker || data.ink <= 0. || data.ink >= kMuchSmaller * largest->ink || data.style == largest->style) continue;
    logger::hint({"small-markers", pad->GetNumber()}, "The markers of data {} of pad {} cover {:.0f}% of the area of those of data {} (ROOT draws this marker style smaller): SetMarkerSize({:.2g}) evens them.", data.number, pad->GetNumber(), 100. * data.ink / largest->ink, largest->number,
                 data.size * std::sqrt(largest->ink / data.ink));
  }
  // the same marker or line style in colours close to each other (equal looks have their own hint): the first pair, and how many more there
  // are (a gradient over the data of a pad gives nearly as many pairs as there are, all with the same remedy)
  optional<std::pair<const drawn_t*, const drawn_t*>> closePair;
  size_t nClosePairs{};
  for (size_t i = 0; i < drawn.size(); ++i) {
    for (size_t j = i + 1; j < drawn.size(); ++j) {
      if (drawn[i].hasMarker != drawn[j].hasMarker || drawn[i].style != drawn[j].style) continue;
      const double_t distance = std::hypot(drawn[i].color[0] - drawn[j].color[0], drawn[i].color[1] - drawn[j].color[1], drawn[i].color[2] - drawn[j].color[2]);
      if (distance < kEqualColors || distance >= kCloseColors) continue;
      if (!closePair) closePair = {&drawn[i], &drawn[j]};
      ++nClosePairs;
    }
  }
  if (closePair) {
    const auto [first, second] = *closePair;
    const string more = (nClosePairs > 1) ? fmt::format(" (and {} more pair{})", nClosePairs - 1, (nClosePairs > 2) ? "s" : "") : "";
    logger::hint({"close-colours", pad->GetNumber()}, "Data {} and data {} of pad {}{} have the same {} style and colours hard to tell apart: {} or a colour further away (SetColor) on data {} separates them.", first->number, second->number, pad->GetNumber(), more,
                 (first->hasMarker) ? "marker" : "line", (first->hasMarker) ? "another marker (SetMarkerStyle)" : "another line style (SetLineStyle)", second->number);
  }
}

//**************************************************************************************************
/**
 * Hints at 1d data of a pad that cannot be seen since data drawn after it covers all of it: its markers, error bars, lines and fill lie
 * within the opaque fill of later data (a filled histogram, the area below a graph, error boxes and bands) or under the filled markers
 * of later data (circles and squares, at least as large). Data beyond the frame has its own warning. Only at verbosity hint.
 */
//**************************************************************************************************
void PlotHints::HintCoveredData(TPad* pad) const
{
  if (!logger::detail::hints_shown()) return;
  const double_t xLow = pad->GetUxmin(), xHigh = pad->GetUxmax(), yLow = pad->GetUymin(), yHigh = pad->GetUymax();
  if (xHigh <= xLow || yHigh <= yLow || pad->GetView()) return;  // no frame of x and y
  const auto [padWidthPixel, padHeightPixel] = PlotPainter::PadSizePixel(pad);
  const auto frame = PlotPainter::FrameInPad(pad);
  const double_t frameWidth = (frame[2] - frame[0]) * padWidthPixel / mPainter.mScale, frameHeight = (frame[3] - frame[1]) * padHeightPixel / mPainter.mScale;  // pixels at scale 1
  // user coordinates in pixels of the frame from its lower left corner (values not on a log axis far outside)
  auto pixelX = [&, frameWidth = frameWidth](double_t x) { return (pad->GetLogx() && x <= 0.) ? -1e9 : (pad->XtoPad(x) - xLow) / (xHigh - xLow) * frameWidth; };
  auto pixelY = [&, frameHeight = frameHeight](double_t y) { return (pad->GetLogy() && y <= 0.) ? -1e9 : (pad->YtoPad(y) - yLow) / (yHigh - yLow) * frameHeight; };
  // what one bin or point draws, in pixels: the centre of its marker, its radius (0 without markers) and the rectangle its error bars,
  // lines and fill span
  struct drawn_point_t {
    double_t x, y, radius;
    std::array<double_t, 4> extent;  // left, lower, right, upper
  };
  // what covers what is drawn before: rectangles of fill, bands of fill between points (lower and upper edge interpolated between
  // them, sorted by x), and filled markers (centre and radius)
  struct cover_t {
    vector<std::array<double_t, 4>> rectangles;
    vector<std::array<double_t, 3>> band;  // x, lower, upper
    vector<std::array<double_t, 3>> markers;
  };
  struct item_t {
    uint32_t number;
    vector<drawn_point_t> points;
    cover_t cover;
  };
  constexpr double_t kTolerance{1.};  // pixels: rounding of the painted positions
  // marker styles that cover a marker of another style at least as small: the full circle (and the scalable dot) and the full square
  auto covering = [](Style_t style) { return style == 20 || style == 8 || style == 21; };
  vector<item_t> items;
  for (TObjLink* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
    TObject* obj = link->GetObject();
    const auto number = PlotPainter::DataNumber(obj);
    if (!number || number == 0u) continue;  // not data, or the reference function
    const auto attributes = Attributes1d(obj);
    auto* hist = dynamic_cast<TH1*>(obj);
    auto* graph = dynamic_cast<TGraph*>(obj);
    if (!attributes || (!hist && !graph) || obj->InheritsFrom(TGraphPolar::Class())) continue;
    const TAttMarker* marker = attributes->marker;
    const TAttFill* fill = attributes->fill;
    const string option = PlotPainter::SymbolOption(link->GetOption());
    const string elements = PlotPainter::GetLegendSymbol(obj, link->GetOption()).elements;
    auto has = [&elements](char c) { return elements.find(c) != string::npos; };
    const bool markers = has('P'), errors = has('E'), lines = has('L'), filled = has('F');
    const Style_t style = marker->GetMarkerStyle();
    const double_t radius = (!markers) ? 0. : (style == 1 || style == 6 || style == 7) ? 1.
                                                                                       : 4. * marker->GetMarkerSize();  // 8 pixels wide at size 1
    // the fill hides what lies below it when it is solid and opaque
    const auto fillColor = Rgba(fill->GetFillColor());
    const bool opaque = filled && fill->GetFillStyle() == 1001 && fillColor && (*fillColor)[3] == 1.f;
    // error boxes and bands span the errors, other fills reach to their base
    const bool boxes = (hist) ? str_contains(option, "E2") : str_contains(option, "2") || str_contains(option, "5");
    const bool band = (hist) ? str_contains(option, "E3") || str_contains(option, "E4") || str_contains(option, "E5") || str_contains(option, "E6") : str_contains(option, "3") || str_contains(option, "4");
    const optional<double_t> base = (boxes || band) ? nullopt : FillBase(pad, obj, link->GetOption());
    item_t item{*number, {}, {}};
    auto add = [&](double_t x, double_t y, double_t xLeft, double_t xRight, double_t yLow, double_t yHigh, double_t lineLeft, double_t lineRight) {
      if (!std::isfinite(x) || !std::isfinite(y)) return;
      const double_t px = pixelX(x), py = pixelY(y);
      std::array<double_t, 4> extent{px, py, px, py};
      auto widen = [&extent](double_t left, double_t lower, double_t right, double_t upper) {
        extent = {std::min(extent[0], left), std::min(extent[1], lower), std::max(extent[2], right), std::max(extent[3], upper)};
      };
      if (errors || boxes || band) widen(pixelX(xLeft), pixelY(yLow), pixelX(xRight), pixelY(yHigh));
      if (lines) widen(pixelX(lineLeft), py, pixelX(lineRight), py);
      if (filled && base) widen(px, pixelY(*base), px, pixelY(*base));
      // only what lies in the frame is seen
      if (extent[2] < 0. || extent[0] > frameWidth || extent[3] < 0. || extent[1] > frameHeight) return;
      item.points.push_back({px, py, radius, extent});
      if (opaque && boxes) item.cover.rectangles.push_back({pixelX(xLeft), pixelY(yLow), pixelX(xRight), pixelY(yHigh)});
      if (opaque && band) item.cover.band.push_back({px, pixelY(yLow), pixelY(yHigh)});
      if (opaque && base && hist) item.cover.rectangles.push_back({pixelX(lineLeft), std::min(py, pixelY(*base)), pixelX(lineRight), std::max(py, pixelY(*base))});
      if (opaque && base && graph) item.cover.band.push_back({px, std::min(py, pixelY(*base)), std::max(py, pixelY(*base))});
      if (markers && covering(style)) {
        const auto markerColor = Rgba(marker->GetMarkerColor());
        if (markerColor && (*markerColor)[3] == 1.f) item.cover.markers.push_back({px, py, radius});
      }
    };
    if (hist) {
      if (hist->GetDimension() != 1) continue;
      for (int32_t bin = hist->GetXaxis()->GetFirst(); bin <= hist->GetXaxis()->GetLast(); ++bin) {
        const double_t content = hist->GetBinContent(bin);
        if (content == 0. && !base) continue;
        const double_t left = hist->GetXaxis()->GetBinLowEdge(bin), right = hist->GetXaxis()->GetBinUpEdge(bin);
        add(hist->GetXaxis()->GetBinCenter(bin), content, left, right, content - hist->GetBinErrorLow(bin), content + hist->GetBinErrorUp(bin), left, right);
      }
    } else {
      for (int32_t i = 0; i < graph->GetN(); ++i) {
        const double_t x = graph->GetPointX(i), y = graph->GetPointY(i);
        // lines run to the neighbouring points
        const double_t before = (i > 0) ? graph->GetPointX(i - 1) : x, after = (i + 1 < graph->GetN()) ? graph->GetPointX(i + 1) : x;
        add(x, y, x - std::max(graph->GetErrorXlow(i), 0.), x + std::max(graph->GetErrorXhigh(i), 0.), y - std::max(graph->GetErrorYlow(i), 0.), y + std::max(graph->GetErrorYhigh(i), 0.), std::min({before, x, after}), std::max({before, x, after}));
      }
    }
    std::sort(item.cover.band.begin(), item.cover.band.end());
    items.push_back(std::move(item));
  }
  // whether what a point draws lies under what an item covers
  auto covers = [&](const cover_t& cover, const drawn_point_t& point) {
    // the rectangle of the point with its marker
    const std::array<double_t, 4> spans{std::min(point.extent[0], point.x - point.radius), std::min(point.extent[1], point.y - point.radius), std::max(point.extent[2], point.x + point.radius), std::max(point.extent[3], point.y + point.radius)};
    for (const auto& r : cover.rectangles) {
      if (spans[0] >= r[0] - kTolerance && spans[2] <= r[2] + kTolerance && spans[1] >= r[1] - kTolerance && spans[3] <= r[3] + kTolerance) return true;
    }
    if (cover.band.size() >= 2 && spans[0] >= cover.band.front()[0] - kTolerance && spans[2] <= cover.band.back()[0] + kTolerance) {
      // the band at the left end, the centre and the right end of the point (its edges run straight between the points)
      bool inside = true;
      for (const double_t x : {std::max(spans[0], cover.band.front()[0]), std::clamp(point.x, cover.band.front()[0], cover.band.back()[0]), std::min(spans[2], cover.band.back()[0])}) {
        auto next = std::lower_bound(cover.band.begin(), cover.band.end(), x, [](const auto& p, double_t value) { return p[0] < value; });
        if (next == cover.band.begin()) ++next;
        if (next == cover.band.end()) --next;
        const auto& a = *(next - 1);
        const auto& b = *next;
        const double_t t = (b[0] > a[0]) ? (x - a[0]) / (b[0] - a[0]) : 0.;
        const double_t lower = a[1] + t * (b[1] - a[1]), upper = a[2] + t * (b[2] - a[2]);
        if (spans[1] < lower - kTolerance || spans[3] > upper + kTolerance) inside = false;
      }
      if (inside) return true;
    }
    for (const auto& m : cover.markers) {
      // the marker within the covering one, and the ends of the error bars and lines too
      const double_t within = m[2] + kTolerance;
      if (std::hypot(point.x - m[0], point.y - m[1]) + point.radius > within) continue;
      bool inside = true;
      for (const auto& [x, y] : std::array<std::pair<double_t, double_t>, 4>{{{point.extent[0], point.y}, {point.extent[2], point.y}, {point.x, point.extent[1]}, {point.x, point.extent[3]}}}) {
        if (std::hypot(x - m[0], y - m[1]) > within) inside = false;
      }
      if (inside) return true;
    }
    return false;
  };
  for (size_t i = 0; i < items.size(); ++i) {
    if (items[i].points.empty()) continue;
    std::set<uint32_t> coveredBy;
    const bool hidden = std::all_of(items[i].points.begin(), items[i].points.end(), [&](const drawn_point_t& point) {
      for (size_t j = i + 1; j < items.size(); ++j) {
        if (covers(items[j].cover, point)) {
          coveredBy.insert(items[j].number);
          return true;
        }
      }
      return false;
    });
    if (!hidden) continue;
    vector<string> names;
    for (const uint32_t number : coveredBy)
      names.push_back(fmt::format("{}", number));
    logger::hint({"covered-data", pad->GetNumber()}, "Data {} of pad {} cannot be seen: data {} drawn after it {} it. Adding data {} after {}, a fill alpha below 1 (SetFillAlpha(0.5)) or smaller markers (SetMarkerSize) on data {} shows it.", items[i].number, pad->GetNumber(),
                 join_strings(names, " and "), (coveredBy.size() > 1) ? "cover" : "covers", items[i].number, (coveredBy.size() > 1) ? "them" : "it", join_strings(names, " and "));
  }
}

//**************************************************************************************************
/**
 * Hints at how the legends and texts of a pad are written: a text size clearly below that of the axis labels (shrunk to make things
 * fit, it reads badly and the figure loses its common size); legend rows in the reverse order of their curves, rows showing the name
 * of an object, rows with the same label, and rows that all repeat the same words. Only at verbosity hint.
 */
//**************************************************************************************************
void PlotHints::HintBoxTexts(TPad* pad) const
{
  if (!logger::detail::hints_shown()) return;
  const auto [padWidthPixel, padHeightPixel] = PlotPainter::PadSizePixel(pad);
  // text sizes in pixels of the plot at scale 1 (a relative size is a fraction of the smaller side of the pad; sizes in pixels are
  // scaled after the hints)
  auto pixels = [&, padWidth = padWidthPixel, padHeight = padHeightPixel](Font_t font, float_t size) { return (font % 10 <= 2) ? size * std::min(padWidth, padHeight) / mPainter.mScale : size; };
  double_t labelSize{};
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    if (!obj->InheritsFrom(TH1::Class()) || !str_starts_with(obj->GetName(), PlotPainter::kAxisHistPrefix)) continue;
    for (const TAxis* axis : {static_cast<TH1*>(obj)->GetXaxis(), static_cast<TH1*>(obj)->GetYaxis()}) {
      if (labelSize == 0. && axis->GetLabelSize() > 0.f) labelSize = pixels(axis->GetLabelFont(), axis->GetLabelSize());
    }
  }
  constexpr double_t kSmallText{0.7};  // of the axis label size
  // the names of the objects drawn in the pad (<number>:<name>:<data source>), with and without their folder
  std::set<string> objectNames;
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    const string drawnName = PlotPainter::DrawnName(obj);
    const size_t colon = drawnName.find(':');
    if (!PlotPainter::DataNumber(obj) || colon == string::npos || mPainter.mPaint.dataDefinitions.find(obj) == mPainter.mPaint.dataDefinitions.end()) continue;
    const string objectName = drawnName.substr(0, colon);
    objectNames.insert(objectName);
    objectNames.insert(objectName.substr(objectName.rfind('/') + 1));
  }
  static const std::regex markup(R"(#[A-Za-z]+(\[[^\]]*\])?|[{}_^])");
  for (TObject* obj : *pad->GetListOfPrimitives()) {
    const string name = obj->GetName();
    const bool isLegend = str_starts_with(name, PlotPainter::kLegendBoxPrefix);
    const auto* text = dynamic_cast<TAttText*>(obj);
    if (!text || !obj->InheritsFrom(TPave::Class()) || (!isLegend && !str_starts_with(name, PlotPainter::kTextBoxPrefix))) continue;
    const string boxName = fmt::format("{} {}", (isLegend) ? "legend" : "text", PlotPainter::BoxLabel(name));
    const double_t textSize = (text->GetTextSize() > 0.f) ? pixels(text->GetTextFont(), text->GetTextSize()) : 0.;
    if (labelSize > 0. && textSize > 0. && textSize < kSmallText * labelSize) {
      logger::hint({"small-text", pad->GetNumber()}, "The text of {} of pad {} has {:.0f}% of the size of the axis labels ({:.0f} of {:.0f} pixels): a text size of {:.2g} times the one set (SetTextSize) matches them; shorter texts or fewer rows make room for it.", boxName, pad->GetNumber(), 100. * textSize / labelSize,
                   textSize, labelSize, labelSize / textSize);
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
          if (!line || !marker || !fill || mPainter.mPaint.dataDefinitions.find(data) == mPainter.mPaint.dataDefinitions.end() || PlotPainter::DataNumber(data) == 0u) continue;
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
      if (reversed) logger::hint({"legend-order", pad->GetNumber()}, "The rows of {} of pad {} run from the lowest curve to the highest: in the order of the curves, top down, the eye finds them (the rows follow the order in which the data are added).", boxName, pad->GetNumber());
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
      if (objectNames.count(label) && std::regex_match(label, identifier)) logger::hint({"object-name", pad->GetNumber()}, "The row '{}' of {} of pad {} shows the name of the object, not what it is: SetLegendLabel(\"...\") on the data (or a label in AddData) says what it shows.", label, boxName, pad->GetNumber());
      if (!labels.insert(label).second && twice.insert(label).second) logger::hint({"duplicate-rows", pad->GetNumber()}, "The {} of pad {} has more than one row '{}': a reader cannot tell them apart by their label: SetLegendLabel(\"...\") names each.", boxName, pad->GetNumber(), label);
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
      logger::hint({"repeated-words", pad->GetNumber()}, "All {} rows of {} of pad {} repeat '{}': said once, in the legend title (AddLegend(\"...\")) or a text, the rows get short.", rows.size(), boxName, pad->GetNumber(), repeated);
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
void PlotHints::HintLooksAcrossPads(TCanvas* canvas) const
{
  if (!logger::detail::hints_shown()) return;
  struct look_t {
    int32_t pad;
    uint32_t number;
    std::array<float_t, 4> color;  // rgb and alpha of the main colour
    char colorOf;                  // the attribute it is of: P marker, L line, F fill
    optional<Style_t> markerStyle;
    bool chosen;  // a colour or marker style set in the definition
  };
  std::map<string, vector<look_t>> looks;  // by input
  struct reference_t {
    optional<std::array<float_t, 4>> lineColor;  // of the reference line
    std::set<string> denominators;               // the inputs the ratios of the pad divide by
  };
  std::map<int32_t, reference_t> references;  // by pad
  const auto alike = &PlotHints::Alike;
  for (TObject* padObj : *canvas->GetListOfPrimitives()) {
    auto* pad = dynamic_cast<TPad*>(padObj);
    if (!pad) continue;
    for (TObject* obj : *pad->GetListOfPrimitives()) {
      const auto definition = mPainter.mPaint.dataDefinitions.find(obj);
      const auto number = PlotPainter::DataNumber(obj);
      if (number == 0u) {
        if (const auto* referenceLine = dynamic_cast<TAttLine*>(obj)) references[pad->GetNumber()].lineColor = Rgba(referenceLine->GetLineColor());
        continue;
      }
      if (definition == mPainter.mPaint.dataDefinitions.end() || !number) continue;
      if (const auto* ratio = dynamic_cast<const Plot::Pad::Ratio*>(definition->second.get())) {
        references[pad->GetNumber()].denominators.insert(PlotPainter::DenominatorKey(*ratio));
      }
      const auto mainLook = MainLook(pad, obj);
      if (!mainLook) continue;
      looks[PlotPainter::DrawnName(obj)].push_back({pad->GetNumber(), *number, mainLook->color, mainLook->colorOf, mainLook->markerStyle, PlotPainter::SetsLook(*definition->second)});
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
            // two looks the plot chose itself (e.g. the ratio of a base plot in the first default colour) are left alone
            sameLook = sameLook || (!a.chosen && !b.chosen);
            const bool equalColor = a.colorOf != b.colorOf || alike(a.color, b.color);  // (a line colour is no fill colour)
            const bool equalMarker = !a.markerStyle || !b.markerStyle || *a.markerStyle == *b.markerStyle;
            sameLook = sameLook || (equalColor && equalMarker);
            sameColor = sameColor || equalColor;
            sameMarker = sameMarker || equalMarker;
          }
        }
        if (sameLook) continue;
        logger::hint({"inconsistent-look", second->pad}, "Data {} of pad {} and data {} of pad {} show the same input ({}) with different {}: what looks different is taken for different data; the same SetColor and SetMarkerStyle on both show it is the same.", first->number, first->pad, second->number, second->pad, input,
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
    if (std::max({lineColor[0], lineColor[1], lineColor[2]}) < 0.1f) continue;  // a black line reads as no data
    const bool lineLooksAsData = std::any_of(shown->second.begin(), shown->second.end(), [&, ratioPad = padID](const look_t& look) { return look.pad != ratioPad && alike(look.color, lineColor); });
    if (lineLooksAsData) continue;
    for (const look_t& look : shown->second) {
      const auto [low, high] = std::minmax({look.color[0], look.color[1], look.color[2]});
      if (look.pad == padID || high - low < 0.25f) continue;
      if (!alike(look.color, *reference.lineColor)) {
        logger::hint({"reference-line-colour", padID}, "The reference line of pad {} is not in the colour of the data its ratios divide by ({}, data {} of pad {}): in that colour the line reads as that data; the colour of that data, or black (SetLine on the reference function), keeps it apart.", padID, shown->first, look.number, look.pad);
      }
      break;
    }
  }
}

//**************************************************************************************************
/**
 * Hints at what a reader needs to read a plot and that a picture shows only to whoever knows what is missing: data of several inputs in
 * different colours without a legend anywhere in the plot, axes of a flat frame with labels but without title, and maps drawn in colours without a colour
 * scale anywhere in the plot. Only at verbosity hint.
 */
//**************************************************************************************************
void PlotHints::HintUnreadable(TCanvas* canvas) const
{
  if (!logger::detail::hints_shown()) return;
  bool hasLegend{}, hasScale{};
  std::set<int32_t> padsWithLegend;                                            // a legend can name the colours of a map (categories, regions)
  std::map<int32_t, std::set<std::tuple<Color_t, Color_t, Color_t>>> colours;  // by pad: line, marker and fill colour of each 1d data item
  std::map<int32_t, std::set<string>> inputs;                                  // by pad: the inputs of those (one shown twice is one)
  vector<std::pair<int32_t, uint32_t>> colouredMaps;                           // pad and number of maps drawn in colours
  for (TObject* padObj : *canvas->GetListOfPrimitives()) {
    auto* pad = dynamic_cast<TPad*>(padObj);
    if (!pad) continue;
    for (TObjLink* link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
      TObject* obj = link->GetObject();
      if (util::str_starts_with(obj->GetName(), PlotPainter::kLegendBoxPrefix)) {
        hasLegend = true;
        padsWithLegend.insert(pad->GetNumber());
      }
      if (auto* hist = dynamic_cast<TH1*>(obj)) {
        const TObject* palette = hist->GetListOfFunctions()->FindObject("palette");
        hasScale = hasScale || (palette && palette->InheritsFrom("TPaletteAxis"));
      }
      const auto number = PlotPainter::DataNumber(obj);
      if (!number || number == 0u) continue;  // not data, or the reference function
      if (const auto attributes = Attributes1d(obj)) {
        colours[pad->GetNumber()].emplace(attributes->line->GetLineColor(), attributes->marker->GetMarkerColor(), attributes->fill->GetFillColor());
        inputs[pad->GetNumber()].insert(PlotPainter::DrawnName(obj));
        continue;
      }
      // a map in colours: COL, or contours filled with colours (CONT, CONT0, CONT4; CONT1 to CONT3 draw lines)
      TString option = link->GetOption();
      option.ToUpper();
      const bool map = (dynamic_cast<TH2*>(obj) && !dynamic_cast<TH3*>(obj)) || obj->InheritsFrom(TGraph2D::Class());
      const bool filledContours = option.Contains("CONT") && !option.Contains("CONT1") && !option.Contains("CONT2") && !option.Contains("CONT3");
      // a strip of one row or column is a key of its own (labelled along its axis)
      const auto* hist = dynamic_cast<TH1*>(obj);
      const bool strip = hist && (hist->GetNbinsX() == 1 || hist->GetNbinsY() == 1);
      if (map && !strip && !pad->GetView() && (option.Contains("COL") || filledContours)) colouredMaps.emplace_back(pad->GetNumber(), *number);
    }
  }
  if (!hasLegend) {
    for (const auto& [padID, looks] : colours) {
      // (one input in two looks, as points with error boxes, needs no legend)
      if (looks.size() > 1 && inputs[padID].size() > 1) logger::hint({"no-legend", padID}, "Pad {} draws data in {} different colours, and the plot has no legend: nothing tells the reader what they are. plot[{}].AddLegend() lists them by their labels.", padID, looks.size(), padID);
    }
  }
  if (!hasScale) {
    for (const auto& [padID, number] : colouredMaps) {
      if (!padsWithLegend.count(padID)) logger::hint({"no-colour-scale", padID}, "Data {} of pad {} is a map drawn in colours, and the plot has no colour scale: its colours cannot be read as values. SetDrawOption(colz) on it adds one.", number, padID);
    }
  }
  // a title common to several panels is drawn once beside them, their own titles are empty
  auto commonTitle = [&](char axisLabel) {
    for (TObject* obj : *canvas->GetListOfPrimitives()) {
      if (util::str_starts_with(obj->GetName(), fmt::format("common_title_{}_", axisLabel))) return true;
    }
    return false;
  };
  const bool commonX = commonTitle('X'), commonY = commonTitle('Y');
  vector<string> untitled;
  string firstUntitled;  // the call that titles the first of them
  for (const auto& [padID, frame] : mPainter.mResult.frameHists) {
    auto* pad = PlotPainter::FindPad(canvas, padID);
    if (!pad || pad->GetView()) continue;
    const bool hbars = PlotPainter::IsHBarFrame(pad, frame);
    for (char axisLabel : {'X', 'Y'}) {
      const TAxis* axis = ((axisLabel == 'X') != hbars) ? frame->GetXaxis() : frame->GetYaxis();
      // labels shown (not hidden beside a touching panel), and they are numbers: bin labels name their bins themselves, a time axis tells
      // what it is by its labels
      if ((axisLabel == 'X') ? commonX : commonY) continue;
      if (logger::detail::is_accepted({"untitled-axis", padID})) continue;
      if (axis->GetLabelSize() > 0.f && !axis->GetLabels() && !axis->GetTimeDisplay() && std::string_view(axis->GetTitle()).empty()) {
        untitled.push_back(fmt::format("the {} axis of pad {}", axisLabel, padID));
        if (firstUntitled.empty()) firstUntitled = fmt::format("plot[{}]['{}']", padID, axisLabel);
      }
    }
  }
  if (!untitled.empty()) {
    untitled.front().front() = 'T';
    logger::hint({"untitled-axis", 0}, "{} {} labels but no title: a reader needs the quantity and its unit, e.g. {}.SetTitle(\"<quantity> (<unit>)\") (on pad 0: for all pads).", util::join_strings(untitled, ", "), (untitled.size() == 1) ? "has" : "have",
                 firstUntitled);
  }
}

//**************************************************************************************************
/**
 * The pads of a plot whose data stands upright in a flat frame (no 3d view, no maps, no horizontal bars), grouped by the range of an axis:
 * touching pads showing one range together, every other pad alone.
 */
//**************************************************************************************************
vector<vector<TPad*>> PlotHints::PadsByRange(TCanvas* canvas, char axisLabel) const
{
  vector<vector<TPad*>> groups;
  for (const auto& [padID, frame] : mPainter.mResult.frameHists) {
    auto* pad = PlotPainter::FindPad(canvas, padID);
    if (!pad || pad->GetView() || PlotPainter::IsHBarFrame(pad, frame)) continue;
    bool flat{true};
    for (const TObject* obj : *pad->GetListOfPrimitives()) {
      const auto* hist = dynamic_cast<const TH1*>(obj);
      if ((hist && hist->GetDimension() > 1) || obj->InheritsFrom(TGraph2D::Class()) || obj->InheritsFrom(TGraphPolar::Class())) flat = false;
    }
    if (!flat) continue;
    const auto range = PlotPainter::FrameRange(pad, axisLabel);
    const bool shares = mPainter.mRangeSetters.count({padID, axisLabel}) > 0;
    auto group = std::find_if(groups.begin(), groups.end(), [&](const auto& pads) {
      TPad* first = pads.front();
      return shares && mPainter.mRangeSetters.count({static_cast<uint8_t>(first->GetNumber()), axisLabel}) && PlotPainter::FrameRange(first, axisLabel) == range;
    });
    if (group != groups.end()) {
      group->push_back(pad);
    } else {
      groups.push_back({pad});
    }
  }
  return groups;
}

//**************************************************************************************************
/**
 * Hints at stored histograms and graphs whose last few filled bins or points lie beyond the x range of the frame: a range that ends too early
 * drops measured values without a trace. Not where the data itself sets its range or is made from a tree (its binning is a choice of the plot), nor
 * where much of the data lies outside, which is a zoom. One hint for pads sharing the axis, about the data reaching furthest.
 */
//**************************************************************************************************
void PlotHints::HintCutTails(TCanvas* canvas) const
{
  if (!logger::detail::hints_shown()) return;
  constexpr double_t kZoom{0.1};  // of the filled bins or points of the data
  for (const auto& pads : PadsByRange(canvas, 'X')) {
    struct tail_t {
      size_t cut{}, values{};
      double_t low{}, high{};  // the x range holding all of them
      string data;
      const char* unit{};
    };
    optional<tail_t> worst;
    const auto frame = PlotPainter::CountedFrame(pads.front());
    const bool log = pads.front()->GetLogx();
    const auto shown = PlotPainter::FrameValues(pads.front(), 'X');
    for (TPad* pad : pads) {
      for (const TObject* obj : *pad->GetListOfPrimitives()) {
        const auto number = PlotPainter::DataNumber(obj);
        const auto definition = mPainter.mPaint.dataDefinitions.find(obj);
        if (!number || number == 0u || definition == mPainter.mPaint.dataDefinitions.end()) continue;
        const auto& data = *definition->second;
        if (PlotPainter::SetsXValues(data)) continue;
        tail_t tail;
        std::tie(tail.low, tail.high) = shown;
        const auto add = [&](double_t x, double_t low, double_t high) {
          if (log && x <= 0.) return;
          ++tail.values;
          if (x >= frame[0] && x <= frame[2]) return;
          ++tail.cut;
          tail.low = (log && low <= 0.) ? std::min(tail.low, x) : std::min(tail.low, low);
          tail.high = std::max(tail.high, high);
        };
        if (const auto* hist = dynamic_cast<const TH1*>(obj)) {
          tail.unit = "filled bins";
          for (int32_t bin = 1; bin <= hist->GetNbinsX(); ++bin) {
            if (hist->GetBinContent(bin) != 0.) add(hist->GetXaxis()->GetBinCenter(bin), hist->GetXaxis()->GetBinLowEdge(bin), hist->GetXaxis()->GetBinUpEdge(bin));
          }
        } else if (const auto* graph = dynamic_cast<const TGraph*>(obj)) {
          // (a curve may run on beyond the frame: what is missing of it is seen)
          const TString option = PlotPainter::SymbolOption(PlotPainter::DrawOption(pad, obj));
          if (!option.Contains("P")) continue;
          tail.unit = "points";
          for (int32_t i = 0; i < graph->GetN(); ++i)
            add(graph->GetPointX(i), graph->GetPointX(i), graph->GetPointX(i));
        }
        if (tail.cut == 0 || tail.cut > kZoom * tail.values) continue;
        if (worst && tail.cut <= worst->cut) continue;
        tail.data = fmt::format("{} ({}) of pad {}", *number, PlotPainter::DataName(data), pad->GetNumber());
        worst = tail;
      }
    }
    if (!worst) continue;
    const int32_t padID = pads.front()->GetNumber();
    logger::hint({"cut-tail", padID}, "{} of the {} {} of data {} not shown, beyond the ends of the X axis ({:.4g} to {:.4g}): {} shows all of them (where the range was asked for: plot[{}].AcceptHint(\"cut-tail\")).", worst->cut, worst->values, worst->unit, worst->data, shown.first, shown.second,
                 RangeCall(padID, 'X', worst->low, worst->high, log, false), padID);
  }
}

//**************************************************************************************************
/**
 * Hints at a y range that ends far above the data although the boxes there leave room for a higher picture of it, with the range that uses
 * it, and at a reference line drawn on the upper or lower edge of the frame. Pads with a reference line keep their range around it; the
 * pads sharing the range are looked at together.
 */
//**************************************************************************************************
void PlotHints::HintHeadroom(TCanvas* canvas) const
{
  if (!logger::detail::hints_shown()) return;
  constexpr double_t kStretch{1.4}, kOnFrame{0.06};
  for (const auto& pads : PadsByRange(canvas, 'Y')) {
    const int32_t padID = pads.front()->GetNumber();
    const bool log = pads.front()->GetLogy();
    const auto [low, high] = PlotPainter::FrameRange(pads.front(), 'Y');  // on a log axis the exponents
    const auto value = [log = log](double_t position) { return (log) ? std::pow(10., position) : position; };
    bool hasReferenceLine{};
    double_t height{}, stretch{std::numeric_limits<double_t>::max()};
    for (TPad* pad : pads) {
      for (const TObject* obj : *pad->GetListOfPrimitives()) {
        if (PlotPainter::DataNumber(obj) != 0u) continue;
        hasReferenceLine = true;
        const auto* line = dynamic_cast<const TF1*>(obj);
        if (!line || line->GetNdim() != 1) continue;
        const double_t start = line->Eval(PlotPainter::CountedFrame(pad)[0]), end = line->Eval(PlotPainter::CountedFrame(pad)[2]);
        if (start != end || (log && start <= 0.)) continue;
        const double_t position = (((log) ? std::log10(start) : start) - low) / (high - low);
        const bool lower = position >= 0. && position < kOnFrame, upper = position <= 1. && position > 1. - kOnFrame;
        if (!lower && !upper) continue;
        logger::hint({"reference-line-on-frame", pad->GetNumber()}, "The reference line of pad {} at {:.3g} runs along the {} edge of the frame and looks like a part of it: {} keeps them apart, or plot[{}].SetRefFunc(\"\") leaves the line out.", pad->GetNumber(), start, (lower) ? "lower" : "upper",
                     RangeCall(pad->GetNumber(), 'Y', (lower) ? value(low - 0.1 * (high - low)) : value(low), (upper) ? value(high + 0.1 * (high - low)) : value(high), log, false), pad->GetNumber());
      }
      const auto headroom = BoxPlacer(mPainter).Headroom(pad);
      if (!headroom) continue;
      height = std::max(height, headroom->height);
      stretch = std::min(stretch, headroom->stretch);
    }
    if (hasReferenceLine || height == 0. || stretch < kStretch) continue;
    logger::hint({"empty-headroom", padID}, "The data of pad {} reaches only {:.0f}% of the height of the frame, more room than the boxes above it need: {} draws it {:.1f} times as high.", padID, 100. * height, RangeCall(padID, 'Y', value(low), value(low + (high - low) / stretch), log, false), stretch);
  }
}

//**************************************************************************************************
/**
 * Hints at texts that ROOT draws other than meant: LaTeX of other programs ($ is drawn as it is; a backslash makes it TMathText, drawn
 * in another font and without its spaces; TLatex writes #alpha, p_{T}, and has no #mathrm or #text), and axis titles or lines of a text that read as names in code
 * (pt_reco, nTracks) instead of the quantity. Only at verbosity hint.
 */
//**************************************************************************************************
void PlotHints::HintTextSyntax(TCanvas* canvas) const
{
  if (!logger::detail::hints_shown()) return;
  // a name as programmers write them: words joined by underscores (one of at least two characters after one, p_T is TLatex), or camel case
  // over at least six characters (not PbPb, MeV)
  static const std::regex snakeCase("^[A-Za-z][A-Za-z0-9]*(_[A-Za-z0-9]+)*_[A-Za-z0-9]{2,}(_[A-Za-z0-9]+)*$");
  static const std::regex camelCase("^[A-Za-z0-9]*[a-z][A-Z][A-Za-z0-9]*$");
  // a line of text is often a name written that way (MadGraph, FastJet): there only a name starting in lower case is one of code (nTracks)
  static const std::regex lowerCamelCase("^[a-z][a-z0-9]*[A-Z][A-Za-z0-9]*$");
  static const std::regex otherLatex(R"(\\[A-Za-z]+)");
  // the commands of LaTeX that TLatex has under the same name (it draws an unknown #name as it is written)
  static const std::set<string> tlatexCommands{
    "alpha", "beta", "gamma", "delta", "epsilon", "varepsilon", "zeta", "eta", "theta", "vartheta", "iota", "kappa", "lambda", "mu", "nu", "xi", "omicron", "pi", "rho", "sigma", "varsigma", "tau", "upsilon", "phi", "varphi", "chi", "psi", "omega",
    "Alpha", "Beta", "Gamma", "Delta", "Epsilon", "Zeta", "Eta", "Theta", "Iota", "Kappa", "Lambda", "Mu", "Nu", "Xi", "Omicron", "Pi", "Rho", "Sigma", "Tau", "Upsilon", "Phi", "Chi", "Psi", "Omega",
    "frac", "sqrt", "times", "pm", "mp", "leq", "geq", "neq", "approx", "equiv", "propto", "infty", "rightarrow", "leftarrow", "leftrightarrow", "Rightarrow", "Leftarrow", "uparrow", "downarrow",
    "bullet", "circ", "hbar", "partial", "nabla", "int", "sum", "prod", "in", "notin", "subset", "supset", "cup", "cap", "wedge", "vee", "forall", "exists", "angle", "perp", "parallel",
    "oplus", "otimes", "odot", "oslash", "aleph", "bar", "vec", "hat", "tilde", "dot", "ddot", "left", "right",
    "subseteq", "supseteq", "surd", "Uparrow", "Downarrow", "Leftrightarrow", "copyright", "AA", "aa", "Box", "diamond", "backslash", "check", "acute", "grave"};
  enum class kind_t { title,
                      line,
                      row };
  auto check = [&](int32_t padID, const string& what, const string& text, kind_t kind) {
    if (text.empty()) return;
    if (text.find('$') != string::npos) {
      logger::hint({"latex-syntax", padID}, "{} ('{}') contains $: ROOT draws it as it is. TLatex needs no math mode: #alpha, p_{{T}}, x^{{2}}, #sqrt{{s}}.", what, text);
    } else if (std::smatch command; std::regex_search(text, command, otherLatex)) {
      const string name = command.str().substr(1);
      logger::hint({"latex-syntax", padID}, "{} ('{}') contains {}: with a backslash ROOT draws it as TMathText, in another font and without its spaces. {}", what, text, command.str(),
                   (tlatexCommands.count(name)) ? fmt::format("TLatex writes #{}.", name) : fmt::format("TLatex has no #{}: it has its own commands (#alpha, #frac{{a}}{{b}}, #sqrt{{s}}, #it{{p}}_{{T}}), plain text needs none.", name));
    }
    if (kind == kind_t::row) return;
    if (std::regex_match(text, snakeCase) || (text.size() >= 6 && std::regex_match(text, (kind == kind_t::title) ? camelCase : lowerCamelCase))) {
      logger::hint({"code-name", padID}, "{} ('{}') reads as a name in code, not as the quantity: a reader needs what it is{}.", what, text,
                   (kind == kind_t::title) ? " and its unit, e.g. SetTitle(\"#it{p}_{T} (GeV/#it{c})\")" : ", e.g. #it{N}_{ch} in place of nTracks");
    }
  };
  for (const auto& [padID, frame] : mPainter.mResult.frameHists) {
    for (const char axisLabel : {'X', 'Y', 'Z'}) {
      const TAxis* axis = (axisLabel == 'X') ? frame->GetXaxis() : ((axisLabel == 'Y') ? frame->GetYaxis() : frame->GetZaxis());
      check(padID, fmt::format("The title of the {} axis of pad {}", axisLabel, padID), axis->GetTitle(), kind_t::title);
    }
  }
  for (TObject* obj : *canvas->GetListOfPrimitives()) {
    if (util::str_starts_with(obj->GetName(), "common_title_")) check(0, "A common axis title", static_cast<TLatex*>(obj)->GetTitle(), kind_t::title);
    auto* pad = dynamic_cast<TPad*>(obj);
    if (!pad) continue;
    for (TObject* primitive : *pad->GetListOfPrimitives()) {
      const string name = primitive->GetName();
      const string boxName = fmt::format("{} {} of pad {}", (str_starts_with(name, PlotPainter::kLegendBoxPrefix)) ? "Legend" : "Text", PlotPainter::BoxLabel(name), pad->GetNumber());
      if (auto* legend = dynamic_cast<TLegend*>(primitive); legend && str_starts_with(name, PlotPainter::kLegendBoxPrefix)) {
        for (TObject* entry : *legend->GetListOfPrimitives()) {
          check(pad->GetNumber(), "A row of " + boxName, static_cast<TLegendEntry*>(entry)->GetLabel(), kind_t::row);
        }
      } else if (auto* text = dynamic_cast<TPaveText*>(primitive); text && str_starts_with(name, PlotPainter::kTextBoxPrefix)) {
        for (TObject* line : *text->GetListOfLines()) {
          check(pad->GetNumber(), "A line of " + boxName, line->GetTitle(), kind_t::line);
        }
      }
    }
  }
}

//**************************************************************************************************
/**
 * The call that sets the range of an axis to hold low to high (values of the axis), the remedy named in hints, in the pad whose range
 * setting decides (the first setting one of the pads sharing the axis, else the pad itself): with a little room at both
 * ends unless they have it already (room false), none below zero for values from zero on. Rounded outwards, so that it still holds them:
 * a linear range to the digit after the first one of its width (two digits after it with room false), a log range to three digits,
 * printed with all the digits the rounding keeps.
 */
//**************************************************************************************************
string PlotHints::RangeCall(int32_t padID, char axisLabel, double_t low, double_t high, bool log, bool room) const
{
  // pads sharing the axis have one range: a call in another pad than the one setting it would be ignored
  if (const auto setter = mPainter.mRangeSetters.find({static_cast<uint8_t>(padID), axisLabel}); setter != mPainter.mRangeSetters.end()) {
    padID = setter->second;
  }
  // value rounded down or up to a multiple of 10^exponent (a rounding error past a multiple is none), and the digits it needs then (all
  // digits before the point)
  auto rounded = [](double_t value, int32_t exponent, bool up) {
    const double_t step = std::pow(10., exponent), steps = value / step;
    return ((up) ? std::ceil(steps - 1e-9) : std::floor(steps + 1e-9)) * step;
  };
  auto digits = [](double_t value, int32_t exponent) { return (value == 0.) ? 1 : std::max(1, static_cast<int32_t>(std::floor(std::log10(std::abs(value)))) + 1 - std::min(exponent, 0)); };
  auto call = [&](double_t lower, int32_t lowerExponent, double_t upper, int32_t upperExponent) {
    return fmt::format("plot[{}]['{}'].SetRange({:.{}g}, {:.{}g})", padID, axisLabel, lower, digits(lower, lowerExponent), upper, digits(upper, upperExponent));
  };
  if (!(high > low)) return call(low, -6, high, -6);
  if (log && low > 0.) {
    if (room) {
      low /= 1.2;
      high *= 1.2;
    }
    const int32_t lowExponent = static_cast<int32_t>(std::floor(std::log10(low))) - 2, highExponent = static_cast<int32_t>(std::floor(std::log10(high))) - 2;
    return call(rounded(low, lowExponent, false), lowExponent, rounded(high, highExponent, true), highExponent);
  }
  if (room) {
    const double_t extra = 0.05 * (high - low);
    low = (low > -1e-6 * (high - low) && low < extra) ? 0. : low - extra;  // (a frame from zero ends a rounding error below it)
    high += extra;
  }
  const int32_t exponent = static_cast<int32_t>(std::floor(std::log10(high - low))) - ((room) ? 1 : 2);  // (ends with room kept closer)
  return call(rounded(low, exponent, false), exponent, rounded(high, exponent, true), exponent);
}

//**************************************************************************************************
/**
 * Whether two colours are the same, up to their rounding to 8 bits.
 */
//**************************************************************************************************
bool PlotHints::Alike(const std::array<float_t, 4>& a, const std::array<float_t, 4>& b)
{
  constexpr float_t step = 1.f / 255.f;
  bool equal = true;
  for (size_t k = 0; k < 4; ++k) {
    equal = equal && std::abs(a[k] - b[k]) <= step;
  }
  return equal;
}

//**************************************************************************************************
/**
 * The look of each 1d data item of a painted plot (its main colour and marker, whether they are set in its definition, the inputs beside it)
 * and the x title of its pad when it gives the frame: what the hints at an input looking different in the plots of a run compare. A pad that accepts
 * one of these hints leaves out what that hint compares, a pad that accepts both is left out.
 */
//**************************************************************************************************
vector<PlotPainter::input_look_t> PlotHints::InputLooks(TCanvas* canvas) const
{
  vector<PlotPainter::input_look_t> looks;
  for (TObject* padObj : *canvas->GetListOfPrimitives()) {
    auto* pad = dynamic_cast<TPad*>(padObj);
    if (!pad) continue;
    // each of the two hints is accepted on its own
    const bool comparesLook = !logger::detail::is_accepted({"look-across-plots", pad->GetNumber()}), comparesTitle = !logger::detail::is_accepted({"title-across-plots", pad->GetNumber()});
    if (!comparesLook && !comparesTitle) continue;
    const auto frame = mPainter.mResult.frameHists.find(static_cast<uint8_t>(pad->GetNumber()));
    for (TObject* obj : *pad->GetListOfPrimitives()) {
      const auto definition = mPainter.mPaint.dataDefinitions.find(obj);
      const auto number = PlotPainter::DataNumber(obj);
      const auto mainLook = MainLook(pad, obj);
      if (definition == mPainter.mPaint.dataDefinitions.end() || !number || number == 0u || !mainLook) continue;
      PlotPainter::input_look_t look{PlotPainter::DrawnName(obj), pad->GetNumber(), mainLook->color, mainLook->colorOf, mainLook->markerStyle, PlotPainter::SetsLook(*definition->second), nullopt};
      look.comparesLook = comparesLook;
      if (*number == 1u && frame != mPainter.mResult.frameHists.end() && !pad->GetView() && comparesTitle) {
        look.xTitle = frame->second->GetXaxis()->GetTitle();
      }
      looks.push_back(std::move(look));
    }
    std::set<string> padInputs;
    for (auto it = looks.rbegin(); it != looks.rend() && it->pad == pad->GetNumber(); ++it) {
      padInputs.insert(it->input);
    }
    for (auto it = looks.rbegin(); it != looks.rend() && it->pad == pad->GetNumber(); ++it) {
      it->padInputs = padInputs;
    }
  }
  return looks;
}

}  // end namespace SciRooPlot

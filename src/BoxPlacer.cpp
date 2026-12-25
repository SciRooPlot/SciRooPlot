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

#include "BoxPlacer.h"

#include "SciRooPlot/Logger.h"

#include <TArrow.h>
#include <TBox.h>
#include <TEllipse.h>
#include <TF1.h>
#include <TFrame.h>
#include <TGraph.h>
#include <TGraph2D.h>
#include <TGraphMultiErrors.h>
#include <TGraphPolar.h>
#include <TGraphPolargram.h>
#include <TH1.h>
#include <TH2.h>
#include <TH2Poly.h>
#include <TLatex.h>
#include <TLegend.h>
#include <TLine.h>
#include <TPave.h>
#include <TPolyLine.h>
#include <TStyle.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "DataTransforms.h"
#include "util/Strings.h"

namespace SciRooPlot
{
using std::nullopt;
using std::optional;
using std::string;
using std::vector;
using transforms::CopyStyle;
using util::str_starts_with;
using util::str_upper;

//**************************************************************************************************
/**
 * The NDC of a width and a height of 1 set for a box (SetSize, SetWidth, SetHeight): the frame in frame coordinates, the pad otherwise.
 */
//**************************************************************************************************
std::pair<double_t, double_t> BoxPlacer::SizeUnit(coordinates_t coordinates, const TVirtualPad* pad)
{
  if (coordinates != frame_coordinates) return {1., 1.};
  const auto [x1, y1, x2, y2] = PlotPainter::FrameInPad(pad);
  return {x2 - x1, y2 - y1};
}

//**************************************************************************************************
/**
 * Upper left corner (in NDC) of a box of the given size: at the position set for it (converted from frame or user coordinates)
 * or placed automatically within the frame of the pad (borderX, borderY: width of its border, half of which sticks out on each side).
 */
//**************************************************************************************************
std::pair<double_t, double_t> BoxPlacer::PlaceBox(const optional<box_placement_t>& placement, double_t x, double_t y, coordinates_t coordinates, TPad* pad, double_t widthNDC, double_t heightNDC, double_t borderX, double_t borderY, const string& boxType) const
{
  if (placement) {
    const auto [lowerLeftX, lowerLeftY] = FindBoxPosition(pad, widthNDC + borderX, heightNDC + borderY, *placement, boxType);
    return {lowerLeftX + 0.5 * borderX, lowerLeftY + 0.5 * borderY + heightNDC};
  }
  // a 3d view has no user coordinates in the pad (ROOT's would be those of its internal view)
  if (coordinates == user_coordinates && pad->GetView()) {
    logger::hint({"box-in-3d", pad->GetNumber()}, "The {} at ({}, {}) in user coordinates is placed in frame coordinates: a 3d view has no user coordinates in its pad.", boxType, x, y);
  }
  if (coordinates == frame_coordinates || (coordinates == user_coordinates && pad->GetView())) {
    const auto [x1, y1, x2, y2] = PlotPainter::FrameInPad(pad);
    return {x1 + x * (x2 - x1), y1 + y * (y2 - y1)};
  }
  if (coordinates == user_coordinates) {
    if (mPainter.mPaint.polarMaps.count(pad)) {
      logger::hint({"box-on-polar", pad->GetNumber()}, "The {} at ({}, {}) in user coordinates is placed in the square frame around the polar map of its pad, whose x and y run over the ranges of angle and radius: not at that angle and radius of the map.", boxType,
                   x, y);
    }
    // pad coordinates are log10 of the axis values on a log axis (XtoPad/YtoPad, as ROOT places objects in user coordinates);
    // a value at or below zero has none: ROOT puts it at the frame edge
    if ((pad->GetLogx() && x <= 0.) || (pad->GetLogy() && y <= 0.)) {
      logger::hint({"box-at-log-edge", pad->GetNumber()}, "The {} at ({}, {}) in user coordinates is put at the edge of the frame: a log axis has no position for values at or below zero.", boxType, x, y);
    }
    return {(pad->XtoPad(x) - pad->GetX1()) / (pad->GetX2() - pad->GetX1()), (pad->YtoPad(y) - pad->GetY1()) / (pad->GetY2() - pad->GetY1())};
  }
  return {x, y};
}

//**************************************************************************************************
/**
 * The position to set for a box, in its coordinates, that puts its upper left corner at (x, y) in NDC: what PlaceBox converts back.
 */
//**************************************************************************************************
std::pair<double_t, double_t> BoxPlacer::PositionToSet(coordinates_t coordinates, TPad* pad, double_t x, double_t y)
{
  if (coordinates == frame_coordinates || (coordinates == user_coordinates && pad->GetView())) {
    const auto [x1, y1, x2, y2] = PlotPainter::FrameInPad(pad);
    return {(x - x1) / (x2 - x1), (y - y1) / (y2 - y1)};
  }
  if (coordinates == user_coordinates) {
    return {pad->PadtoX(pad->GetX1() + x * (pad->GetX2() - pad->GetX1())), pad->PadtoY(pad->GetY1() + y * (pad->GetY2() - pad->GetY1()))};
  }
  return {x, y};
}

//**************************************************************************************************
/**
 * The area of a pad (x1, y1, x2, y2 in NDC) the automatic placement puts boxes into: the frame without the ticks of the axes and a small
 * gap (distanceToFrame in units of the tick length; 1: the frame without its ticks); the polar grid of polar graphs fills the pad, which has no frame and no ticks at its edges: the pad without a small gap.
 */
//**************************************************************************************************
std::array<double_t, 4> BoxPlacer::FreeAreaInFrame(TPad* pad, double_t distanceToFrame) const
{
  TH1* axisHist{};
  bool polarGrid{};
  for (auto* obj : *pad->GetListOfPrimitives()) {
    if (obj->InheritsFrom(TH1::Class()) && str_starts_with(obj->GetName(), PlotPainter::kAxisHistPrefix)) {
      axisHist = static_cast<TH1*>(obj);
    } else if (obj->InheritsFrom(TGraphPolargram::Class())) {
      polarGrid = true;
    }
  }
  // the ticks of an axis labelled with SetLabels are those of its pieces
  auto tickLength = [&](char axisLabel, const TAxis* axis) -> double_t {
    if (auto chosen = mPainter.mPaint.labelTickLengths.find({pad, axisLabel}); chosen != mPainter.mPaint.labelTickLengths.end()) {
      return chosen->second;
    }
    return (axis) ? axis->GetTickLength() : gStyle->GetTickLength(string(1, axisLabel).data());
  };
  // the axes as the pad shows them: a frame of horizontal bars has the x axis of its histogram at the left
  const bool hbar = axisHist && PlotPainter::IsHBarFrame(pad, axisHist);
  const TAxis* histX = (axisHist) ? axisHist->GetXaxis() : nullptr;
  const TAxis* histY = (axisHist) ? axisHist->GetYaxis() : nullptr;
  // (below zero: ticks pointing out of the frame; a box keeps the same distance to the frame)
  const double_t tickLengthX = std::abs(tickLength('X', (hbar) ? histY : histX));  // ticks on the x axis (vertical)
  const double_t tickLengthY = std::abs(tickLength('Y', (hbar) ? histX : histY));  // ticks on the y axis (horizontal)
  const auto [frameX1, frameY1, frameX2, frameY2] = PlotPainter::FrameInPad(pad);
  constexpr double_t kDistanceToPadEdge{0.015};  // without ticks: a small gap to the edge of the pad
  const double_t distanceX = (polarGrid) ? kDistanceToPadEdge : distanceToFrame * tickLengthY * (frameX2 - frameX1);
  const double_t distanceY = (polarGrid) ? kDistanceToPadEdge : distanceToFrame * tickLengthX * (frameY2 - frameY1);
  return {frameX1 + distanceX, frameY1 + distanceY, frameX2 - distanceX, frameY2 - distanceY};
}

//**************************************************************************************************
/**
 * The smallest share of the frame to be left free above the data so that a box of this width (NDC) which takes this share of the height of
 * the frame, with the gaps around it, fits at the upper edge: beside a peak the data below the box is lower than the peak, and less room
 * than the height of the box is enough. Places taken by other boxes are left out.
 */
//**************************************************************************************************
double_t BoxPlacer::RoomForBox(TPad* pad, const std::array<double_t, 4>& freeArea, double_t width, double_t share) const
{
  const auto occupancy = OccupiedCells(pad);
  const auto frame = PlotPainter::FrameInPad(pad);
  const double_t bottom = frame[1] * occupancy.ny, top = frame[3] * occupancy.ny;
  const auto firstRow = static_cast<int32_t>(std::ceil(bottom)), lastRow = std::min(static_cast<int32_t>(std::floor(top)), occupancy.ny);
  // by column: how high the data reaches (as a share of the height of the frame), and whether a box lies where this one would
  vector<double_t> reached(occupancy.nx, 0.);
  vector<bool> taken(occupancy.nx, false);
  for (int32_t i = 0; i < occupancy.nx; ++i) {
    for (int32_t j = firstRow; j < lastRow; ++j) {
      const uint8_t kinds = occupancy.blocked[i + static_cast<size_t>(j) * occupancy.nx];
      if (kinds & (occupancy_t::kObject | occupancy_t::kShape)) reached[i] = (std::min<double_t>(j + 1, top) - bottom) / (top - bottom);
      if ((kinds & occupancy_t::kBox) && j + 1 > top - share * (top - bottom)) taken[i] = true;
    }
  }
  const double_t highest = *std::max_element(reached.begin(), reached.end());
  double_t room{share};
  const auto columns = static_cast<int32_t>(std::ceil(width * occupancy.nx)) + 1;
  for (auto first = static_cast<int32_t>(std::floor(freeArea[0] * occupancy.nx)); first + columns <= std::ceil(freeArea[2] * occupancy.nx) && first + columns <= occupancy.nx; ++first) {
    const auto from = taken.begin() + first, to = from + columns;
    if (std::find(from, to, true) != to) continue;
    const double_t below = *std::max_element(reached.begin() + first, reached.begin() + first + columns);
    if (below > 0.) room = std::min(room, 1. - highest * std::min(1., (1. - share) / below));
  }
  return std::max(room, 0.);
}

//**************************************************************************************************
/**
 * Whether a box (upper left corner and size in units of the pad) reaches beyond its pad.
 */
//**************************************************************************************************
bool BoxPlacer::BeyondPad(double_t upperLeftX, double_t upperLeftY, double_t widthNDC, double_t heightNDC)
{
  constexpr double_t tolerance = 1e-9;
  return upperLeftX < -tolerance || upperLeftY - heightNDC < -tolerance || upperLeftX + widthNDC > 1. + tolerance || upperLeftY > 1. + tolerance;
}

//**************************************************************************************************
/**
 * Position of a box of the given size (in NDC, including its border) that is placed automatically within the frame of the pad.
 * Without enough free space, the box is placed beside the other boxes on top of the data, or if there is no such room in the top left
 * corner of the frame (with a warning).
 * Returns the lower left corner of the box in NDC.
 */
//**************************************************************************************************
std::pair<double_t, double_t> BoxPlacer::FindBoxPosition(TPad* pad, double_t width, double_t height, box_placement_t placement, const string& boxType) const
{
  pad->cd();

  const auto freeArea = FreeAreaInFrame(pad);

  // find box position that does not collide with any of the drawn objects
  const double_t freeWidthNDC = freeArea[2] - freeArea[0];
  const double_t freeHeightNDC = freeArea[3] - freeArea[1];
  // (a size below zero: a pad whose range is too narrow for ROOT to convert to pixels)
  const bool fitsIntoFrame = (width >= 0. && height >= 0. && width <= freeWidthNDC && height <= freeHeightNDC);
  double_t lowerLeftX{};
  double_t lowerLeftY{};
  bool coversData{};
  const bool found = fitsIntoFrame && FindFreeSpace(pad, freeArea, width, height, placement, lowerLeftX, lowerLeftY, coversData);
  if (found && !coversData) return {lowerLeftX, lowerLeftY};
  if (found) {
    // the share of the frame that holds the box above the data, with the gap of the placement on both sides: named as the remedy while
    // it is small; a box that needs a third of the frame or more is better made smaller than given an emptied frame
    const auto frame = PlotPainter::FrameInPad(pad);
    const double_t room = std::ceil(100. * RoomForBox(pad, freeArea, width, (height + 2. * (frame[3] - freeArea[3])) / (frame[3] - frame[1]))) / 100.;
    constexpr double_t kSmallRoom{0.35};
    string remedy;
    if (!pad->GetView() && room < kSmallRoom) {
      remedy = fmt::format(" Room above the data holds it: SetRoomAboveMax({:.2f}) on the Y axis (with a set range: a maximum that leaves that share of the frame free; other boxes there need their room on top of it; SetRoomBelowMin for room below the data).", room);
    } else if (!pad->GetView()) {
      remedy = fmt::format(" It needs {:.0f}% of the height of the frame: fewer or shorter rows or lines, or columns in a legend, make it smaller; room for it as it is (SetRoomAboveMax({:.2f}) on the Y axis) leaves the frame half empty.", 100. * room, room);
    }
    logger::hint({"no-free-space", pad->GetNumber()}, "There is no free space for the {} inside the frame: it lies on the data, beside the other boxes (lower left corner ({:.3g}, {:.3g}), in units of the pad).{}", boxType, lowerLeftX, lowerLeftY, remedy);
    return {lowerLeftX, lowerLeftY};
  }
  // just place it in the top left corner of the frame
  if (fitsIntoFrame) {
    logger::hint({"no-free-space", pad->GetNumber()}, "There is no free space for the {} inside the frame, not even beside the other boxes: it lies on the data and the other boxes in the top left corner of the frame.", boxType);
  } else {
    logger::hint({"box-too-large", pad->GetNumber()}, "The {} ({:.2f} x {:.2f}) is larger than the space inside the frame ({:.2f} x {:.2f}, in units of the pad size): it lies in the top left corner of the frame, on the data; use fewer lines, more columns or a smaller text size.",
                 boxType, width, height, freeWidthNDC, freeHeightNDC);
  }
  return {freeArea[0], freeArea[3] - height};
}

//**************************************************************************************************
/**
 * The grid of OccupiedCells over a pad, and the cells that what is drawn in it occupies.
 */
//**************************************************************************************************
struct BoxPlacer::occupancy_marker_t {
  static constexpr uint8_t kObject = occupancy_t::kObject, kMap = occupancy_t::kMap, kBox = occupancy_t::kBox, kShape = occupancy_t::kShape;
  TPad* pad;
  double_t scale;  // of the plot (mPainter.mScale)
  double_t cellSize;
  double_t padWidthPixel;
  double_t padHeightPixel;
  int32_t nx;
  int32_t ny;
  double_t cellsPerX;  // conversion from pad coordinates to (fractional) grid cells
  double_t cellsPerY;
  vector<uint8_t> blocked;
  const PlotPainter& painter;

  double_t CellX(double_t x) const { return (x - pad->GetX1()) * cellsPerX; }
  double_t CellY(double_t y) const { return (y - pad->GetY1()) * cellsPerY; }
  // conversion from user coordinates to pad coordinates (on a log axis values at or below zero are at the frame edge, as ROOT puts them)
  double_t PadX(double_t x) const { return (!pad->GetLogx() || x > 0.) ? PlotPainter::ToPad(x, pad->GetLogx()) : pad->GetUxmin(); }
  double_t PadY(double_t y) const { return (!pad->GetLogy() || y > 0.) ? PlotPainter::ToPad(y, pad->GetLogy()) : pad->GetUymin(); }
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
  void MarkRect(double_t x1, double_t y1, double_t x2, double_t y2, uint8_t value) { SetRect(CellX(PadX(x1)), CellY(PadY(y1)), CellX(PadX(x2)), CellY(PadY(y2)), value); }  // in user coordinates
  // a point, with a marker of that size: ROOT draws 8 pixels per unit of the size, times mPainter.mScale (ApplyScale, after the placement)
  void MarkPoint(double_t x, double_t y, float_t markerSize = 0.f)
  {
    const double_t halfCells = 4. * markerSize * scale / cellSize;
    SetRect(CellX(x) - halfCells, CellY(y) - halfCells, CellX(x) + halfCells, CellY(y) + halfCells, kObject);
  }
  // a line (in pad coordinates) with the width it is drawn with: a line wider than one pixel (ROOT's width, times mPainter.mScale) reaches beyond its cell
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
  // a bar or an error box (in pad coordinates): a hollow one is outlined with the line width, half of which lies outside of it
  void MarkBar(double_t x1, double_t y1, double_t x2, double_t y2, const TAttFill* fill, double_t lineWidth)
  {
    const double_t halfCells = (fill->GetFillStyle() == 0) ? 0.5 * std::max(lineWidth - 1., 0.) * scale / cellSize : 0.;
    double_t cx1 = CellX(x1), cy1 = CellY(y1), cx2 = CellX(x2), cy2 = CellY(y2);
    if (cx1 > cx2) std::swap(cx1, cx2);
    if (cy1 > cy2) std::swap(cy1, cy2);
    SetRect(cx1 - halfCells, cy1 - halfCells, cx2 + halfCells, cy2 + halfCells, kObject);
  }
  // the ticks across both ends of a vertical error bar (gStyle's end error size in pixels, times mPainter.mScale)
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
    const TString option = str_upper(PlotPainter::DrawOption(pad, obj));
    return option.Contains("CONT") && !PlotPainter::IsFilledContour(option.Data()) && !option.Contains("COL");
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
      const double_t x = std::clamp(PlotPainter::FromPad(pad->GetX1() + (i1 - 0.5 + 0.5 * a) / cellsPerX, pad->GetLogx()), xMin, xMax);
      for (int32_t b = 0; b < nCornersY; ++b) {
        const double_t y = std::clamp(PlotPainter::FromPad(pad->GetY1() + (j1 - 0.5 + 0.5 * b) / cellsPerY, pad->GetLogy()), yMin, yMax);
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
        for (auto* obj : transforms::PolyBins(poly)) {
          auto* bin = static_cast<TH2PolyBin*>(obj);
          if (bin->GetContent() != 0.) MarkRect(bin->GetXMin(), bin->GetYMin(), bin->GetXMax(), bin->GetYMax(), kMap);
        }
        return;
      }
      TAxis* xAxis = hist->GetXaxis();
      TAxis* yAxis = hist->GetYaxis();
      // a polar map (POL, THistPainter::PaintColorLevels): each bin a crown in the ellipse inscribed in the frame, x the angle from the right
      // over a full turn, y the radius
      if (PlotPainter::IsFlatPolar(PlotPainter::DrawOption(pad, hist))) {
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
          MarkRect(xAxis->GetBinLowEdge(binX), yAxis->GetBinLowEdge(binY), xAxis->GetBinUpEdge(binX), yAxis->GetBinUpEdge(binY), kMap);
        }
      }
      return;
    }
    if (hist->GetDimension() != 1) return;
    // error bars as ROOT draws them (THistPainter::MakeChopt): with an E in the option, also after HIST, or with stored errors unless HIST
    // is given; SAME, TEXT etc. contain an E but are no error option
    const TString option = PlotPainter::SymbolOption(PlotPainter::DrawOption(pad, hist));
    TAxis* axis = hist->GetXaxis();
    // bar charts (THistPainter::PaintBar and PaintBarH): boxes from the frame edge to the content, also without fill style
    if (const bool isHorizontal = option.Contains("HBAR"); isHorizontal || option.Contains("BAR")) {
      for (int32_t bin = axis->GetFirst(); bin <= axis->GetLast(); ++bin) {
        double_t low = (isHorizontal) ? PadY(axis->GetBinLowEdge(bin)) : PadX(axis->GetBinLowEdge(bin));
        const double_t up = (isHorizontal) ? PadY(axis->GetBinUpEdge(bin)) : PadX(axis->GetBinUpEdge(bin));
        const double_t width = (up - low) * hist->GetBarWidth();
        low += hist->GetBarOffset() * (up - low);
        if (isHorizontal) {
          MarkBar(pad->GetUxmin(), low, PadX(hist->GetBinContent(bin)), low + width, hist, hist->GetLineWidth());
        } else {
          MarkBar(low, pad->GetUymin(), low + width, PadY(hist->GetBinContent(bin)), hist, hist->GetLineWidth());
        }
      }
      return;
    }
    // an error option without any error to draw (all zero, as ROOT computes them: the square root of the content without Sumw2): ROOT
    // draws the steps instead (or the markers)
    const bool hasErrors = (option.Contains("E") || (!option.Contains("HIST") && PlotPainter::HasErrors(hist))) && PlotPainter::HasErrors(hist, true);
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
    // the lines from both ends of the steps down to the base of a fill (TGraphPainter::PaintGrapHist; not with "]["), where the steps
    // end inside the frame (at its edges they lie on it)
    if (hasSteps && !TString(PlotPainter::DrawOption(pad, hist)).Contains("][")) {
      for (const bool atEnd : {false, true}) {
        const int32_t bin = (atEnd) ? axis->GetLast() : axis->GetFirst();
        const double_t x = PadX((atEnd) ? axis->GetBinUpEdge(bin) : axis->GetBinLowEdge(bin));
        if (x > pad->GetUxmin() && x < pad->GetUxmax()) MarkLine(x, FillBaseY(), x, PadY(hist->GetBinContent(bin)), lineWidth);
      }
    }
    // the error bars along x are left out with X0 (not a symbol: the option as drawn has it)
    TString drawn = PlotPainter::DrawOption(pad, hist);
    drawn.ToUpper();
    const bool hasXErrors = !drawn.Contains("X0");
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
      } else if (hasSteps || (hasErrors && hasXErrors)) {
        MarkLine(xLow, y, xUp, y, lineWidth);  // the step, or the error bar in x (not drawn with X0)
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
        MarkBar(xLow, low, xUp, high, hist, lineWidth);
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
    const TString option = PlotPainter::SymbolOption(PlotPainter::DrawOption(pad, (drawn) ? drawn : graph));
    // with X only the points are drawn: no bars, boxes or bands; a smooth curve swings beyond its points, the errors are room for it
    const bool hasErrors = !option.Contains("X") || option.Contains("C");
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
        MarkBar(PadX(graph->GetPointX(i) - halfWidth), FillBaseY(), PadX(graph->GetPointX(i) + halfWidth), PadY(graph->GetPointY(i)), graph, lineWidth);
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
      if (!hasErrors) continue;
      if (hasErrorBoxes) {
        MarkBar(PadX(xUser - exLow), PadY(yUser - eyLow), PadX(xUser + exHigh), PadY(yUser + eyHigh), graph, lineWidth);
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
      MarkRect(xMin, yMin, xMax, yMax, kMap);
      return;
    }
    if (func->GetNdim() != 1) return;
    double_t xMin{}, xMax{};
    func->GetRange(xMin, xMax);
    const int32_t nPoints = std::max(func->GetNpx(), 2);
    // with a fill colour and style ROOT fills the curve down to the base of a fill (as a histogram drawn as curve)
    const bool isFilled = func->GetFillColor() != 0 && func->GetFillStyle() != 0;
    vector<std::pair<double_t, double_t>> polygon;
    const bool logX = pad->GetLogx() && xMax > 0.;  // in steps of the axis, as ROOT samples it
    const double_t padMin = PadX(xMin), padMax = PadX(xMax);
    double_t xPrev{}, yPrev{};
    for (int32_t i = 0; i < nPoints; ++i) {
      const double_t x = padMin + (padMax - padMin) * i / (nPoints - 1);
      const double_t xUser = PlotPainter::FromPad(x, logX);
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
  // a shape drawn through points (pad coordinates): its outline, and if it is filled the inside
  void MarkOutline(const vector<std::pair<double_t, double_t>>& points, double_t lineWidth, bool filled)
  {
    for (size_t i = 0; i + 1 < points.size(); ++i) {
      MarkLine(points[i].first, points[i].second, points[i + 1].first, points[i + 1].second, lineWidth, kShape);
    }
    if (filled) MarkPolygon(points, kShape);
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
        MarkRect(box->GetX1(), box->GetY1(), box->GetX2(), box->GetY2(), kShape);
      } else if (auto* line = dynamic_cast<TLine*>(obj)) {
        // lines and arrows
        if (!line->TestBit(TLine::kLineNDC)) MarkLine(PadX(line->GetX1()), PadY(line->GetY1()), PadX(line->GetX2()), PadY(line->GetY2()), line->GetLineWidth(), kShape);
      } else if (auto* polyline = dynamic_cast<TPolyLine*>(obj)) {  // polygons (shapes): the outline, and with a fill the inside
        vector<std::pair<double_t, double_t>> points;
        for (int32_t i = 0; i < polyline->GetN(); ++i) {
          points.emplace_back(PadX(polyline->GetX()[i]), PadY(polyline->GetY()[i]));
        }
        MarkOutline(points, polyline->GetLineWidth(), polyline->GetFillStyle() != 0 && TString(polyline->GetOption()).Contains("f"));
      } else if (auto* ellipse = dynamic_cast<TEllipse*>(obj)) {
        // the outline, and with a fill the inside (as a polygon of the drawn curve: ROOT adds the radii in axis values, a log axis bends it)
        vector<std::pair<double_t, double_t>> points;
        const double_t phiMin = ellipse->GetPhimin(), phiMax = ellipse->GetPhimax(), theta = ellipse->GetTheta() * TMath::DegToRad();
        for (int32_t i = 0; i <= 72; ++i) {
          const double_t phi = (phiMin + (phiMax - phiMin) * i / 72.) * TMath::DegToRad();
          const double_t dx = ellipse->GetR1() * std::cos(phi), dy = ellipse->GetR2() * std::sin(phi);
          points.emplace_back(PadX(ellipse->GetX1() + dx * std::cos(theta) - dy * std::sin(theta)), PadY(ellipse->GetY1() + dx * std::sin(theta) + dy * std::cos(theta)));
        }
        MarkOutline(points, ellipse->GetLineWidth(), ellipse->GetFillStyle() != 0);
      } else if (auto* subPad = dynamic_cast<TPad*>(obj); subPad && str_starts_with(subPad->GetName(), PlotPainter::kImageBoxPrefix)) {
        // images placed before (position in NDC of this pad)
        SetRect(subPad->GetXlowNDC() * nx, subPad->GetYlowNDC() * ny, (subPad->GetXlowNDC() + subPad->GetWNDC()) * nx, (subPad->GetYlowNDC() + subPad->GetHNDC()) * ny, kBox);
      } else if (auto* hist = dynamic_cast<TH1*>(obj)) {
        if (!str_starts_with(hist->GetName(), PlotPainter::kAxisHistPrefix) && !TString(hist->GetName()).Contains("hframe")) MarkHist(hist);
      } else if (auto* grid = dynamic_cast<TGraphPolargram*>(obj)) {
        // the polar grid (TGraphPolargram::PaintPolarDivisions): a disc of radius 1 around the origin of the pad, and its labels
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
        MarkRect(graph2d->GetXmin(), graph2d->GetYmin(), graph2d->GetXmax(), graph2d->GetYmax(), kMap);
      } else if (auto* func = dynamic_cast<TF1*>(obj)) {
        MarkFunc(func);
      } else if (auto* latex = dynamic_cast<TLatex*>(obj); latex && !latex->TestBit(TText::kTextNDC)) {
        MarkText(latex);  // the values at the points (points_text)
      }
    }
  }
  // a text at a position in axis values, tilted around it
  void MarkText(TLatex* latex)
  {
    const auto [wPixel, hPixel] = painter.GetTextDimensions(*latex, pad);
    const double_t w = wPixel, h = hPixel, angle = latex->GetTextAngle() * TMath::DegToRad();
    const double_t left = -0.5 * (latex->GetTextAlign() / 10 - 1) * w, bottom = -0.5 * (latex->GetTextAlign() % 10 - 1) * h;
    const double_t userPerPixelX = (pad->GetX2() - pad->GetX1()) / padWidthPixel;
    const double_t userPerPixelY = (pad->GetY2() - pad->GetY1()) / padHeightPixel;
    vector<std::pair<double_t, double_t>> corners;
    for (const auto& [x, y] : {std::pair{left, bottom}, {left + w, bottom}, {left + w, bottom + h}, {left, bottom + h}}) {
      corners.emplace_back(PadX(latex->GetX()) + (x * std::cos(angle) - y * std::sin(angle)) * userPerPixelX, PadY(latex->GetY()) + (x * std::sin(angle) + y * std::cos(angle)) * userPerPixelY);
    }
    MarkOutline(corners, 1., true);
  }
  // the labels of a polar grid (TGraphPolargram::PaintPolarDivisions): at radius 1 + offset, aligned so that each reaches away from the
  // disc (FindAlign); made and measured as ROOT writes them (fractions of pi in radian mode, else the angle with %5.3g, own labels set with
  // SetPolarLabel unknown)
  void MarkPolarLabels(TGraphPolargram* grid)
  {
    const double_t userPerPixelX = (pad->GetX2() - pad->GetX1()) / padWidthPixel;
    const double_t userPerPixelY = (pad->GetY2() - pad->GetY1()) / padHeightPixel;
    const bool ortho = grid->TestBit(TGraphPolargram::kLabelOrtho);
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
        MarkRect(x1, y1, x1 + length * userPerPixelX, y1 + length * userPerPixelY, kShape);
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
      MarkRect(x1, y1, x1 + w, y1 + h, kShape);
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
BoxPlacer::occupancy_t BoxPlacer::OccupiedCells(TPad* pad) const
{
  const double_t cellSize = 10. * mPainter.mScale;  // grid cell size in pixels (as in TPad::PlaceBox), scaled so that boxes are placed the same way at any scale
  // size of the pad in pixels (GetWw and GetWh alone are the size of the whole canvas)
  const auto [padWidthPixel, padHeightPixel] = PlotPainter::PadSizePixel(pad);
  const int32_t nx = static_cast<int32_t>(padWidthPixel / cellSize);
  const int32_t ny = static_cast<int32_t>(padHeightPixel / cellSize);
  if (nx <= 0 || ny <= 0) return {};
  occupancy_marker_t marker{pad, mPainter.mScale, cellSize, padWidthPixel, padHeightPixel, nx, ny, nx / (pad->GetX2() - pad->GetX1()), ny / (pad->GetY2() - pad->GetY1()),
                            vector<uint8_t>(static_cast<size_t>(nx) * ny, 0u), mPainter};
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
bool BoxPlacer::CoversData(TPad* pad, double_t lowerLeftX, double_t lowerLeftY, double_t width, double_t height, bool touching) const
{
  const auto occupancy = OccupiedCells(pad);
  const int32_t nx = occupancy.nx, ny = occupancy.ny;
  if (nx <= 0 || ny <= 0) return false;
  // the cells wholly inside the box and the frame (data is somewhere in a marked cell; ROOT clips the data at the frame): data next to the
  // box or beyond the frame does not count
  const auto frame = PlotPainter::FrameInPad(pad);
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
 * How high the data of a pad (curves, points, bars and shapes) reaches in its frame, and how far it could be stretched upwards from the
 * lower edge of the frame: until it meets a box above it, or comes closer to the upper edge than a twentieth of the height. Seen on the grid of the
 * placement, column by column, so that a box beside a peak does not hold the peak down. None without data in the frame.
 */
//**************************************************************************************************
optional<BoxPlacer::headroom_t> BoxPlacer::Headroom(TPad* pad) const
{
  const auto occupancy = OccupiedCells(pad);
  if (occupancy.nx <= 0 || occupancy.ny <= 0) return nullopt;
  constexpr double_t kRoomAtTop{0.05};
  const auto frame = PlotPainter::FrameInPad(pad);
  const double_t bottom = frame[1] * occupancy.ny, top = frame[3] * occupancy.ny;
  const auto cell = [&](double_t position, int32_t n) { return std::clamp(static_cast<int32_t>(position), 0, n); };
  const int32_t firstRow = cell(std::ceil(bottom), occupancy.ny), lastRow = cell(std::floor(top), occupancy.ny);
  double_t highest{bottom}, stretch{std::numeric_limits<double_t>::max()};
  for (int32_t i = cell(std::ceil(frame[0] * occupancy.nx), occupancy.nx); i < cell(std::floor(frame[2] * occupancy.nx), occupancy.nx); ++i) {
    double_t reached{bottom};  // the upper edge of the highest cell with data so far in this column
    for (int32_t j = firstRow; j < lastRow; ++j) {
      const uint8_t kinds = occupancy.blocked[i + static_cast<size_t>(j) * occupancy.nx];
      if (kinds & (occupancy_t::kObject | occupancy_t::kShape)) reached = std::min<double_t>(j + 1, top);
      if ((kinds & occupancy_t::kBox) && reached > bottom) stretch = std::min(stretch, std::max(1., (j - bottom) / (reached - bottom)));
    }
    if (reached > bottom) stretch = std::min(stretch, std::max(1., (1. - kRoomAtTop) * (top - bottom) / (reached - bottom)));
    highest = std::max(highest, reached);
  }
  if (highest <= bottom) return nullopt;
  return headroom_t{(highest - bottom) / (top - bottom), stretch};
}

//**************************************************************************************************
/**
 * Finds a position for a box of the given size (in NDC) within the free area (x1, y1, x2, y2 in NDC) that does not overlap with anything drawn
 * (OccupiedCells; replaces TPad::PlaceBox).
 * The box is placed at the free position closest to the given corner of the frame
 * or (for best_corner) closest to the corner where it fits best.
 * Without such a position, the box goes on top of maps (filled bins of 2d data) and then on top of anything but the other boxes
 * (coversData set).
 * Returns the lower left corner of the box in NDC.
 */
//**************************************************************************************************
bool BoxPlacer::FindFreeSpace(TPad* pad, const std::array<double_t, 4>& freeArea, double_t width, double_t height, box_placement_t placement, double_t& lowerLeftX, double_t& lowerLeftY, bool& coversData) const
{
  const auto occupancy = OccupiedCells(pad);
  const int32_t nx = occupancy.nx, ny = occupancy.ny;
  coversData = false;
  if (nx <= 0 || ny <= 0) return false;
  const auto& blocked = occupancy.blocked;
  constexpr uint8_t kAvoided = occupancy_t::kObject | occupancy_t::kShape, kMap = occupancy_t::kMap, kBox = occupancy_t::kBox;
  const double_t padWidthPixel = PlotPainter::PadSizePixel(pad).first;  // no structured binding: captured below
  const double_t padHeightPixel = PlotPainter::PadSizePixel(pad).second;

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
  fillSum(kAvoided | kMap | kBox);
  search();
  if (!found && hasMaps) {
    // a map filling the frame: on top of it, avoiding only the other objects
    fillSum(kAvoided | kBox);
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

}  // end namespace SciRooPlot

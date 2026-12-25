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

#ifndef SRC_PLOTHINTS_H_
#define SRC_PLOTHINTS_H_

#include <TString.h>

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "PlotPainter.h"

namespace SciRooPlot
{
//**************************************************************************************************
/**
 * Warnings and hints about a painted plot that look at what is drawn: data outside of the frame or squeezed into a part of it, data that
 * looks alike or cannot be seen, markers, boxes and texts, and looks that differ across the pads. Made for each look from the painter of
 * the plot.
 */
//**************************************************************************************************
class PlotHints
{
 public:
  explicit PlotHints(const PlotPainter& painter) : mPainter(painter) {}
  // 1d histograms and graphs of a flat pad that lie entirely beyond one edge of its frame (the first data decides the frame): warned,
  // as is data partly cut off at its top or bottom where the plot chose no y range (chosenRange); a hint otherwise
  void ReportOutsideFrame(TPad* pad, bool chosenRange) const;
  // axes without extent or with infinite ends, which ROOT leaves out with all that is drawn; whether there is one
  bool ReportUndrawableAxis(TPad* pad, const TH1* axisHist) const;
  // 2d and 3d data and functions of which nothing lies in the frame, flat or a 3d view (its axes: those of axisHist)
  void ReportUnseen(TPad* pad, const TH1* axisHist) const;
  void HintAlikeData(TPad* pad) const;
  void HintSqueezedData(TPad* pad) const;
  void HintHBars(TPad* pad) const;
  void HintInvisibleData(TPad* pad) const;
  void HintHollowFill(TPad* pad) const;
  void HintTwoColours(TPad* pad) const;
  void HintBoxAlignment(TPad* pad) const;
  void HintBoxTexts(TPad* pad) const;
  void HintMarkers(TPad* pad) const;
  void HintCoveredData(TPad* pad) const;
  void HintLooksAcrossPads(TCanvas* canvas) const;
  void HintUnreadable(TCanvas* canvas) const;
  void HintCutTails(TCanvas* canvas) const;
  void HintHeadroom(TCanvas* canvas) const;
  void HintTextSyntax(TCanvas* canvas) const;
  std::vector<PlotPainter::input_look_t> InputLooks(TCanvas* canvas) const;
  static bool Alike(const std::array<float_t, 4>& a, const std::array<float_t, 4>& b);  // the same colour, up to rounding to 8 bits
  void HintAtPlacedBox(TPad* pad, const std::string& boxType, coordinates_t coordinates, double_t upperLeftX, double_t upperLeftY, double_t widthNDC, double_t heightNDC, double_t insetX = 0., double_t insetY = 0.) const;

 private:
  // the value the fill of a 1d histogram or graph reaches to (none if it is not filled): zero for a filled histogram or bars, the base of
  // the polygon below a filled graph (DrawFillBelow); option: what the object is drawn with
  static std::optional<double_t> FillBase(const TVirtualPad* pad, const TObject* obj, TString option);
  // how far bin or point i of a 1d histogram or graph reaches along y: its error bars, and to the base of its fill
  static bool DrawsErrors(const TObject* obj, const std::string& drawOption);
  static std::pair<double_t, double_t> VerticalExtent(const TObject* obj, int32_t i, const std::optional<double_t>& fillBase, bool withErrors);
  struct attributes_t {
    const TAttLine* line;
    const TAttMarker* marker;
    const TAttFill* fill;
  };
  static std::optional<attributes_t> Attributes1d(const TObject* obj);
  std::string RangeCall(int32_t padID, char axisLabel, double_t low, double_t high, bool log, bool room = true) const;  // the call setting a range that holds low to high
  std::vector<std::vector<TPad*>> PadsByRange(TCanvas* canvas, char axisLabel) const;                                   // the pads with a flat frame of upright data, those sharing the range of the axis together
  static std::optional<std::array<float_t, 4>> Rgba(Color_t index);
  struct main_look_t {
    std::array<float_t, 4> color;        // rgb and alpha of the main colour
    char colorOf;                        // the attribute it is of: P marker, L line, F fill
    std::optional<Style_t> markerStyle;  // drawn with markers
  };
  static std::optional<main_look_t> MainLook(TPad* pad, TObject* obj);
  // a fill style that fills nothing: none (0) or fully transparent (4000, see TAttFill::SetFillStyle)
  static bool IsHollow(Style_t style) { return style == 0 || style == 4000; }
  static Color_t BackgroundColor(TPad* pad);
  static std::vector<std::pair<double_t, double_t>> PointsInFrame(TPad* pad, const TObject* obj);

  const PlotPainter& mPainter;
};
}  // end namespace SciRooPlot
#endif  // SRC_PLOTHINTS_H_

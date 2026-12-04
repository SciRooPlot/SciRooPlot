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
  // 1d histograms and graphs of a flat pad that lie entirely beyond one edge of its frame (the first data decides the frame): warned
  void ReportOutsideFrame(TPad* pad) const;
  void HintAlikeData(TPad* pad) const;
  void HintSqueezedData(TPad* pad) const;
  void HintInvisibleData(TPad* pad) const;
  void HintBoxAlignment(TPad* pad) const;
  void HintBoxTexts(TPad* pad) const;
  void HintMarkers(TPad* pad) const;
  void HintLooksAcrossPads(TCanvas* canvas) const;
  void HintAtPlacedBox(TPad* pad, const std::string& boxType, coordinates_t coordinates, double_t upperLeftX, double_t upperLeftY, double_t widthNDC, double_t heightNDC, double_t insetX = 0., double_t insetY = 0.) const;

 private:
  static std::optional<double_t> FillBase(const TVirtualPad* pad, const TGraph* graph, TString option);
  static Color_t BackgroundColor(TPad* pad);
  static std::vector<std::pair<double_t, double_t>> PointsInFrame(TPad* pad, const TObject* obj);

  const PlotPainter& mPainter;
};
}  // end namespace SciRooPlot
#endif  // SRC_PLOTHINTS_H_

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

#ifndef SRC_DATATRANSFORMS_H_
#define SRC_DATATRANSFORMS_H_

#include "SciRooPlot/Plot.h"

#include <TArrayD.h>
#include <TAttFill.h>
#include <TAttLine.h>
#include <TAttMarker.h>
#include <TF2.h>
#include <TF3.h>

#include <functional>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

class TAxis;
class TGraph;
class TGraph2D;
class TGraphBentErrors;
class TH1;
class TH2Poly;
class TList;

namespace SciRooPlot
{
// the minimum and maximum ROOT keeps for a histogram or graph whose range is not set (TH1::GetMinimumStored, TGraph::GetMinimum)
inline constexpr double_t kUnsetRange{-1111.};
// the fill style that fills an area with its colour
inline constexpr Style_t kSolidFill{1001};
}  // end namespace SciRooPlot

//**************************************************************************************************
/**
 * Transformations of the data the painter draws that need nothing of the plot: conversions between histograms and graphs, divisions,
 * bin ranges, removing and scaling points of graphs, scaling axes and functions.
 */
//**************************************************************************************************
namespace SciRooPlot::transforms
{
void RemoveGraphPoints(TGraph* graph, const std::function<bool(int32_t)>& remove);
void SortGraph(TGraph* graph);
void RemoveGraphPoint(TGraph* graph, int32_t i);
std::vector<double_t*> ErrorArrays(TGraph* graph);
std::vector<double_t> RefinedValues(const std::vector<double_t>& x, const std::vector<double_t>& y, int32_t nSteps, bool isSmooth);
void RefineBand(TGraph* graph, int32_t nSteps, bool isSmooth, bool logX, bool logY, const std::pair<double_t, double_t>& frameX, const std::pair<double_t, double_t>& frameY);
void RemoveGraphPoint(TGraph2D* graph, int32_t i);
bool RemoveGraphPointsOutside(TGraph* graph, std::optional<double_t> minX, std::optional<double_t> maxX, std::optional<double_t> minY, std::optional<double_t> maxY, bool keepAll = false);
void RemoveGraphPoints(TGraph2D* graph, const std::function<bool(int32_t)>& remove);
bool RemoveGraphPointsOutside(TGraph2D* graph, std::optional<double_t> minX, std::optional<double_t> maxX, std::optional<double_t> minY, std::optional<double_t> maxY, bool keepAll = false);
void ScaleGraphAxis(TGraph* graph, int16_t axis, double_t scaleFactor);
void ScaleBentDisplacements(TGraphBentErrors* graph, int16_t axis, int32_t i, double_t factor);
using multi_error_sums_t = std::pair<std::vector<double_t>, std::vector<double_t>>;
std::optional<multi_error_sums_t> MultiErrorSums(TGraph* graph);
void SwapMultiErrors(TGraph* graph, std::optional<multi_error_sums_t>& sums, int32_t i);
void ScaleMultiErrors(TGraph* graph, const std::optional<multi_error_sums_t>& sums);
void ScaleGraphAxis(TGraph2D* graph, int16_t axis, double_t scaleFactor);
void ScaleAxis(TH1* hist, int16_t axisIndex, double_t scaleFactor);
TF1* ScaleFunc(TF1* func, double_t domainFactorX, double_t contentFactor);
TF2* ScaleFunc(TF2* func, double_t domainFactorX, double_t domainFactorY, double_t contentFactor);
TF3* ScaleFunc(TF3* func, double_t domainFactorX, double_t domainFactorY, double_t domainFactorZ, double_t contentFactor);
// the polygons of a TH2Poly (a TH2Poly without any has no list)
const TList& PolyBins(TH2Poly* poly);

// the x range of a ratio that is drawn (a side not set: no limit)
struct shown_range_t {
  std::optional<double_t> min;
  std::optional<double_t> max;
  bool Contains(double_t x) const { return (!min || x >= *min) && (!max || x <= *max); }
};

// warnings about the division are given only with verbose (the frame of a ratio pad is a second copy of the same division), hints for
// pad hintPad (for Pad::AcceptHint)
// a histogram denominator (denominatorBins: its graph is the denominator) is interpolated through its filled bins only, and the ratio is
// undefined in its empty bins
// shown: points outside of it are not counted in the warnings
bool Divide(TGraph* numerator, TGraph* denominator, bool binomialErrors = false, bool verbose = true, int32_t hintPad = 0, const shown_range_t& shown = {}, const TH1* denominatorBins = nullptr);
bool Divide(TH1* numerator, TH1* denominator, bool binomialErrors = false, bool verbose = true, int32_t hintPad = 0, const shown_range_t& shown = {});
bool Divide(TH1* numerator, TGraph* denominator, bool binomialErrors = false, bool verbose = true, int32_t hintPad = 0, const shown_range_t& shown = {}, const TH1* denominatorBins = nullptr);
bool Divide(TGraph* numerator, TH1* denominator, bool binomialErrors = false, bool verbose = true, int32_t hintPad = 0, const shown_range_t& shown = {});
bool Divide(TH1* numerator, TF1* denominator, bool binomialErrors = false, bool verbose = true, int32_t hintPad = 0, const shown_range_t& shown = {});
bool Divide(TGraph* numerator, TF1* denominator, bool binomialErrors = false, bool verbose = true, int32_t hintPad = 0, const shown_range_t& shown = {});

TGraph* ToGraph(const TH1* hist);
// moves the points of a graph in x by a fraction of the width of their bins, or of the distance to the nearest point without bins (nullptr)
void ShiftPoints(TGraph* graph, double_t shift, const TAxis* bins, bool logX);
TH1* ToHist(TGraph* graph, draw_option_t option, draw_option_t fallback, bool warn, int32_t hintPad = 0);  // fallback: drawn with it without bins; hints for pad hintPad
TH1* ToHist(TGraph2D* graph);
TGraph* ToClippedGraph(const TH1* hist, draw_option_t alias, bool logY);
double_t ClippedBase(const TGraph* graph, bool logY);
bool SetBinRange(TAxis* axis, const std::optional<double_t>& min, const std::optional<double_t>& max);
std::pair<int32_t, int32_t> BinRange(const TAxis* axis, const std::optional<double_t>& min, const std::optional<double_t>& max);
bool LimitToFrame(TAxis* axis, const TAxis* frameAxis);
void FitToView(TH1* hist, const TH1* frame, bool dropHidden);

//**************************************************************************************************
/**
 * Copies the line, fill and marker attributes of an object; for functions also title, number of points and contour levels, scaled by the content factor as TH1::Scale scales them
 * (CopyFuncAttributes).
 */
//**************************************************************************************************
template <typename From, typename To>
void CopyStyle(const From& from, To& to)
{
  from.TAttLine::Copy(to);
  from.TAttFill::Copy(to);
  from.TAttMarker::Copy(to);
}

template <typename FuncT>
void CopyFuncAttributes(FuncT* from, FuncT* to, double_t contentFactor)
{
  CopyStyle(*from, *to);
  to->SetTitle(from->GetTitle());
  to->SetNpx(from->GetNpx());
  if constexpr (std::is_base_of_v<TF2, FuncT>) {
    to->SetNpy(from->GetNpy());
    if constexpr (std::is_base_of_v<TF3, FuncT>) to->SetNpz(from->GetNpz());
    if (const int32_t nLevels = from->GetContour(); nLevels > 0) {
      std::vector<double_t> levels(nLevels);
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
 * Axis i (0, 1, 2: x, y, z) of a histogram, and the letter ROOT names it by in the options of projections.
 */
//**************************************************************************************************
template <typename T>
TAxis* GetAxis(T* histPtr, int16_t i)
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
std::string GetAxisStr(int16_t i);

}  // end namespace SciRooPlot::transforms
#endif  // SRC_DATATRANSFORMS_H_

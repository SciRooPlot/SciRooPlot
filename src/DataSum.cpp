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

#include "DataSum.h"

#include <TAxis.h>
#include <TClass.h>
#include <TEfficiency.h>
#include <TH1.h>
#include <TH2.h>
#include <TH2Poly.h>
#include <TH3.h>
#include <THn.h>
#include <THnSparse.h>
#include <TList.h>
#include <TProfile.h>
#include <TProfile2D.h>
#include <TProfile2Poly.h>
#include <TProfile3D.h>

#include <fmt/core.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "util/ScopeGuard.h"
#include "util/Strings.h"

namespace SciRooPlot
{
using std::nullopt;
using std::optional;
using std::string;
using std::unique_ptr;
using std::vector;

//**************************************************************************************************
/**
 * How the binning of two axes differs (nullopt: it does not): the number of bins, their edges and their labels.
 */
//**************************************************************************************************
static optional<string> axis_difference(const TAxis& axis, const TAxis& other)
{
  auto describe = [](const TAxis& a) { return fmt::format("{} from {:g} to {:g}", util::plural(a.GetNbins(), "bin"), a.GetXmin(), a.GetXmax()); };
  if (axis.GetNbins() != other.GetNbins()) return fmt::format("{} instead of {}", describe(other), describe(axis));
  for (int32_t bin = 1; bin <= axis.GetNbins() + 1; ++bin) {
    const double_t tolerance = 1e-6 * axis.GetBinWidth(std::min(bin, axis.GetNbins()));
    if (std::abs(axis.GetBinLowEdge(bin) - other.GetBinLowEdge(bin)) <= tolerance) continue;
    const bool sameRange = std::abs(axis.GetXmin() - other.GetXmin()) <= tolerance && std::abs(axis.GetXmax() - other.GetXmax()) <= tolerance;
    return (sameRange) ? fmt::format("other bin edges ({:g} instead of {:g})", other.GetBinLowEdge(bin), axis.GetBinLowEdge(bin)) : fmt::format("{} instead of {}", describe(other), describe(axis));
  }
  if (!axis.GetLabels() && !other.GetLabels()) return nullopt;
  for (int32_t bin = 1; bin <= axis.GetNbins(); ++bin) {
    const string label = axis.GetBinLabel(bin);
    const string otherLabel = other.GetBinLabel(bin);
    if (label != otherLabel) return fmt::format("other labels ('{}' instead of '{}' at bin {})", otherLabel, label, bin);
  }
  return nullopt;
}

//**************************************************************************************************
/**
 * Adds a histogram or profile (see add_data).
 */
//**************************************************************************************************
static optional<string> add_histogram(unique_ptr<TObject>& sum, TH1& further)
{
  auto* hist = static_cast<TH1*>(sum.get());
  auto* poly = dynamic_cast<TH2Poly*>(hist);
  if (poly) {
    auto* furtherPoly = static_cast<TH2Poly*>(&further);
    auto sameBins = [&]() {
      if (poly->GetNumberOfBins() != furtherPoly->GetNumberOfBins()) return false;
      for (int32_t i = 0; i < poly->GetNumberOfBins(); ++i) {
        auto* bin = static_cast<TH2PolyBin*>(poly->GetBins()->At(i));
        auto* other = static_cast<TH2PolyBin*>(furtherPoly->GetBins()->At(i));
        const double_t tolerance = 1e-6 * std::max(bin->GetXMax() - bin->GetXMin(), bin->GetYMax() - bin->GetYMin());
        for (const double_t difference : {bin->GetXMin() - other->GetXMin(), bin->GetXMax() - other->GetXMax(), bin->GetYMin() - other->GetYMin(), bin->GetYMax() - other->GetYMax()}) {
          if (std::abs(difference) > tolerance) return false;
        }
      }
      return true;
    };
    if (!sameBins()) return "it has other bins";
  } else {
    const vector<std::pair<const char*, const TAxis* (TH1::*)() const>> axes{{"x", &TH1::GetXaxis}, {"y", &TH1::GetYaxis}, {"z", &TH1::GetZaxis}};
    for (int32_t i = 0; i < hist->GetDimension(); ++i) {
      const auto& [name, axis] = axes[i];
      if (auto difference = axis_difference(*(hist->*axis)(), *(further.*axis)())) return fmt::format("its {} axis has {}", name, *difference);
    }
  }
  if (hist->InheritsFrom(TProfile2Poly::Class())) {
    TList list;
    list.Add(&further);
    static_cast<TProfile2Poly*>(hist)->Merge(&list);
    return nullopt;
  }

  // small integers overflow
  const string className = hist->ClassName();
  if (hist->InheritsFrom("TArrayC") || hist->InheritsFrom("TArrayS") || hist->InheritsFrom("TArrayI")) {
    TH1* converted{};
    switch (hist->GetDimension()) {
      case 1:
        hist->TH1::Copy(*(converted = new TH1D));
        break;
      case 2:
        static_cast<TH2*>(hist)->TH2::Copy(*(converted = new TH2D));
        break;
      default:
        static_cast<TH3*>(hist)->TH3::Copy(*(converted = new TH3D));
        break;
    }
    converted->SetDirectory(nullptr);
    sum.reset(converted);
    hist = converted;
  }
  // with a range set on an axis ROOT takes the mean and width of that range only: the ranges are set aside
  const vector<TAxis*> sumAxes{hist->GetXaxis(), hist->GetYaxis(), hist->GetZaxis()};
  vector<std::pair<int32_t, int32_t>> ranges;
  for (auto* axis : sumAxes) {
    ranges.emplace_back((axis->TestBit(TAxis::kAxisRange)) ? axis->GetFirst() : 0, axis->GetLast());
    axis->SetRange();
  }
  for (auto* axis : {further.GetXaxis(), further.GetYaxis(), further.GetZaxis()})
    axis->SetRange();
  const bool added = hist->Add(&further);
  for (size_t i = 0; i < sumAxes.size(); ++i) {
    if (ranges[i].first) sumAxes[i]->SetRange(ranges[i].first, ranges[i].second);
  }
  // a fit stored with the histogram of one input does not describe the sum
  if (hist->GetListOfFunctions()) hist->GetListOfFunctions()->Delete();
  if (!added) return "ROOT cannot add them";
  return nullopt;
}

//**************************************************************************************************
/**
 * Adds a histogram of many dimensions, dense or sparse (see add_data).
 */
//**************************************************************************************************
static optional<string> add_histogram(unique_ptr<TObject>& sum, THnBase& further)
{
  auto* hist = static_cast<THnBase*>(sum.get());
  const int32_t nDim = hist->GetNdimensions();
  if (nDim != further.GetNdimensions()) return fmt::format("it has {} instead of {}", util::plural(further.GetNdimensions(), "dimension"), nDim);
  for (int32_t i = 0; i < nDim; ++i) {
    if (auto difference = axis_difference(*hist->GetAxis(i), *further.GetAxis(i))) return fmt::format("its axis {} has {}", i, *difference);
  }
  // small integers overflow
  const string className = hist->ClassName();
  const bool isSparse = hist->InheritsFrom(THnSparse::Class());
  auto isOneOf = [&className](const vector<string>& endings) { return std::any_of(endings.begin(), endings.end(), [&className](const string& ending) { return util::str_ends_with(className, ending); }); };
  if (isOneOf({"<TArrayC>", "<TArrayS>", "<TArrayI>", "<char>", "<short>", "<int>", "THnSparseC", "THnSparseS", "THnSparseI", "THnC", "THnS", "THnI"})) {
    vector<int32_t> nBins(nDim);
    vector<double_t> min(nDim), max(nDim);
    for (int32_t i = 0; i < nDim; ++i) {
      nBins[i] = hist->GetAxis(i)->GetNbins();
      min[i] = hist->GetAxis(i)->GetXmin();
      max[i] = hist->GetAxis(i)->GetXmax();
    }
    unique_ptr<THnBase> converted;
    if (isSparse) {
      converted = std::make_unique<THnSparseD>(hist->GetName(), hist->GetTitle(), nDim, nBins.data(), min.data(), max.data());
    } else {
      converted = std::make_unique<THnD>(hist->GetName(), hist->GetTitle(), nDim, nBins.data(), min.data(), max.data());
    }
    for (int32_t i = 0; i < nDim; ++i)
      hist->GetAxis(i)->Copy(*converted->GetAxis(i));
    converted->Add(hist);
    sum = std::move(converted);
    hist = static_cast<THnBase*>(sum.get());
  }
  hist->Add(&further);
  return nullopt;
}

//**************************************************************************************************
/**
 * Adds data of the same name from a further input (see the header).
 */
//**************************************************************************************************
optional<string> add_data(unique_ptr<TObject>& sum, TObject& further)
{
  auto isKind = [&](const TClass* kind) { return sum->InheritsFrom(kind) && further.InheritsFrom(kind); };
  auto isSame = [&](const TClass* kind) { return sum->InheritsFrom(kind) == further.InheritsFrom(kind); };
  const string otherKind = fmt::format("it is a {} instead of a {}", further.ClassName(), sum->ClassName());
  if (isKind(TH1::Class())) {
    const bool sameKind = static_cast<TH1*>(sum.get())->GetDimension() == static_cast<TH1&>(further).GetDimension() && isSame(TH2Poly::Class()) && isSame(TProfile::Class()) &&
                          isSame(TProfile2D::Class()) && isSame(TProfile3D::Class()) && isSame(TProfile2Poly::Class());
    return (sameKind) ? add_histogram(sum, static_cast<TH1&>(further)) : otherKind;
  }
  if (isKind(THnBase::Class())) return add_histogram(sum, static_cast<THnBase&>(further));
  if (isKind(TEfficiency::Class())) {
    auto& efficiency = static_cast<TEfficiency&>(*sum);
    auto& other = static_cast<TEfficiency&>(further);
    unique_ptr<TObject> total(efficiency.GetCopyTotalHisto());
    unique_ptr<TObject> otherTotal(other.GetCopyTotalHisto());
    if (efficiency.GetDimension() != other.GetDimension()) return otherKind;
    for (auto* hist : {total.get(), otherTotal.get()})
      static_cast<TH1*>(hist)->SetDirectory(nullptr);
    if (auto difference = add_histogram(total, static_cast<TH1&>(*otherTotal))) return difference;
    efficiency += other;
    return nullopt;
  }
  return otherKind;
}
}  // end namespace SciRooPlot

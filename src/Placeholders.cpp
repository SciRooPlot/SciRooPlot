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

#include "Placeholders.h"

#include "SciRooPlot/Logger.h"

#include <TF1.h>
#include <TGraph.h>
#include <TGraph2D.h>
#include <TGraphPolar.h>
#include <TH1.h>
#include <TH2Poly.h>
#include <TPad.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <ctime>
#include <limits>
#include <optional>
#include <regex>
#include <string>
#include <utility>
#include <vector>

#include "DataTransforms.h"
#include "Validation.h"
#include "util/ScopeGuard.h"
#include "util/Strings.h"

namespace SciRooPlot
{
using std::nullopt;
using std::optional;
using std::string;
using std::vector;
using transforms::BinRange;
using util::join_strings;
using util::make_scope_guard;
using util::str_contains;

//**************************************************************************************************
/**
 * Replaces the placeholders of a label (<mean>, <entries[d]>, <mean:2@1>, ...) by the values of the data of a legend row (rowData) or,
 * in a text, of the data they name (findData).
 */
//**************************************************************************************************
void Placeholders::Replace(string& str, TNamed* rowData, const std::function<TNamed*(uint16_t, const optional<uint8_t>&)>& findData) const
{
  // <word>, with a range in x in parentheses, a format in brackets (which may contain '>', e.g. [>8.2f]) and a reference :data@pad,
  // the last two in either order: groups 1 word, 2 range, 3 format before the reference, 4 data, 5 pad, 6 format after the reference
  static const string words = "name|title|source|projection|selection|entries|integral|mean|stddev|median|maximum|minimum|underflow|overflow|scale|par|parerr|chi2|ndf|date";
  static const std::regex wordRegex(words);
  static const std::regex placeholderRegex(placeholder_pattern(words, "\\d{1,9}", "\\d{1,9}", true));
  WarnInvalid(str, placeholderRegex, wordRegex);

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
    const bool isText = (word == "name" || word == "title" || word == "source" || word == "projection" || word == "selection");
    if (isText && ((*match)[3].matched || (*match)[6].matched)) {
      logger::warning("Placeholder {}: <{}> is a text, a format in brackets applies to numbers only. It is ignored.", matchStr, word);
    }
    // a range in x, (min,max) with either end left out: the bins reaching into it, the points within it
    optional<double_t> rangeMin, rangeMax;
    bool hasRange = (*match)[2].matched;
    const bool isParameter = (word == "par" || word == "parerr");  // the parentheses name the parameter: <par(0)>, <parerr(Sigma)>
    if (isParameter) {
      hasRange = false;
    } else if (hasRange) {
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
    const placeholder_t placeholder{matchStr, word, hasRange, rangeMin, rangeMax};
    if (word == "name" || word == "source" || word == "projection" || word == "selection") {
      replaceStr = Text(word, data_ptr);
    } else if (word == "title") {
      replaceStr = data_ptr->GetTitle();
    } else if (word == "scale") {
      // the factor given to Scale (1 without it), times that of the axis of the values (ScaleY of 1d data, ScaleZ of 2d data), which
      // scales them the same way
      value = 1.;
      if (auto definition = mPainter.mPaint.dataDefinitions.find(data_ptr); definition != mPainter.mPaint.dataDefinitions.end()) {
        const auto& modify = PlotPainter::ModifiersOf(*definition->second);
        int32_t dim = 0;
        if (auto* hist = dynamic_cast<TH1*>(data_ptr)) {
          dim = hist->GetDimension();
        } else if (auto* func = dynamic_cast<TF1*>(data_ptr)) {
          dim = func->GetNdim();
        } else if (dynamic_cast<TGraph2D*>(data_ptr)) {
          dim = 2;
        } else if (dynamic_cast<TGraph*>(data_ptr)) {
          dim = 1;
        }
        const auto& valueAxis = (dim == 1) ? modify.scaleAxisY : modify.scaleAxisZ;
        value = modify.scaleFactor.value_or(1.) * ((dim == 1 || dim == 2) ? valueAxis.value_or(1.) : 1.);
      }
    } else if (isParameter || word == "chi2" || word == "ndf") {
      value = FitValue(matchStr, word, (*match)[2].str(), data_ptr);
    } else if (auto* hist = dynamic_cast<TH1*>(data_ptr);
               hist && !((word == "mean" || word == "stddev" || word == "median") && hist->GetXaxis()->GetLabels()) &&
               !((word == "median" || word == "underflow" || word == "overflow") && hist->GetDimension() != 1) && !(hasRange && dynamic_cast<TH2Poly*>(hist))) {
      // (bins with labels are categories: ROOT gives no mean and spread for them, 0; such a placeholder is not available; neither are
      // the median and the flow bins of data of more than one dimension, nor a range for the polygons of a TH2Poly)
      value = HistValue(placeholder, hist);
    } else if (auto* graph = dynamic_cast<TGraph*>(data_ptr); graph && (word == "entries" || (graph->GetN() > 0 && (word == "maximum" || word == "minimum")))) {
      // for graphs only the unambiguous ones: number of points and smallest / largest y value of the points inside the frame (outside of
      // it they are not drawn)
      value = GraphValue(placeholder, graph);
    } else if (auto* graph2d = dynamic_cast<TGraph2D*>(data_ptr); graph2d && (word == "entries" || (graph2d->GetN() > 0 && (word == "maximum" || word == "minimum")))) {
      value = Graph2DValue(placeholder, graph2d);
    } else {
      logger::warning("Placeholder {} is not available for {} {}.", matchStr, data_ptr->ClassName(), mPainter.NameOf(data_ptr));
    }

    if (value) replaceStr = Formatted(*value, ((*match)[3].matched) ? (*match)[3].str() : (*match)[6].str(), matchStr);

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
 * Warns about what may be meant as a placeholder but is none (placeholderRegex, wordRegex: the placeholders and their words).
 */
//**************************************************************************************************
void Placeholders::WarnInvalid(const string& str, const std::regex& placeholderRegex, const std::regex& wordRegex)
{
  // what may be meant as a placeholder but is none: a known word with a malformed reference or format (<mean:1@>, <mean: 1>), or an
  // unknown word with a reference, e.g. a typo as <meen:1> (an unknown word with brackets alone, e.g. <x[cm]>, may be text)
  static const std::regex candidateRegex("<([A-Za-z]+2?)((?:\\[[^\\]]*\\]|[^<>\\[])*)>");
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
      logger::warning("Placeholder {} is not valid: known are <name>, <title>, <source>, <projection>, <selection>, <entries>, <integral>, <mean>, <stddev>, <median>, <maximum>, <minimum>, <underflow>, <overflow>, <scale>, <par(0)>, <parerr(0)>, <chi2>, <ndf>, <date>.", it->str());
    }
  }
}

//**************************************************************************************************
/**
 * The text of <name>, <source>, <projection> and <selection> for the drawn data.
 */
//**************************************************************************************************
string Placeholders::Text(const string& word, TNamed* drawn) const
{
  // from the definition of the data (the drawn object is named "<index>:<name>[<request>]:<data source>[<projection>]"):
  // its name, data source, what is filled (variables in the notation of TTree::Draw, "y:x") and which entries or bins
  string text;
  auto definition = mPainter.mPaint.dataDefinitions.find(drawn);
  if (definition == mPainter.mPaint.dataDefinitions.end()) {
    // not drawn data: nothing to describe
  } else if (const auto& data = *definition->second; word == "name") {
    text = PlotPainter::Describe(data).name;
  } else if (word == "source") {
    if (!is_user_defined(data.GetDataSource())) text = data.GetDataSource();
  } else {
    const auto& dataInfo = PlotPainter::Describe(data).dataInfo;
    const auto& projInfo = PlotPainter::Describe(data).projInfo;
    // axes of the histogram before a projection: the variables of a tree request, else the axis titles of the input histogram,
    // and x, y, z and "axis 3", ... (THn) where there is no title
    auto titles = mPainter.mPaint.projectionInputs.find(drawn);
    if (auto source = mPainter.mPaint.sourceHists.find(drawn); titles == mPainter.mPaint.projectionInputs.end() && source != mPainter.mPaint.sourceHists.end()) {
      titles = mPainter.mPaint.projectionInputs.find(source->second.get());
    }
    auto axisName = [&](uint8_t axis) -> string {
      if (axis < dataInfo.dataDims.size()) return dataInfo.dataDims[axis].var;
      if (titles != mPainter.mPaint.projectionInputs.end() && axis < titles->second.axisTitles.size() && !titles->second.axisTitles[axis].empty()) return titles->second.axisTitles[axis];
      return (axis < 3) ? string(1, static_cast<char>('x' + axis)) : "axis " + std::to_string(axis);
    };
    if (word == "projection") {
      if (projInfo && !projInfo->dims.empty()) {
        if (projInfo->isProfile.value_or(false)) text = "prof. ";
        for (auto axis = projInfo->dims.rbegin(); axis != projInfo->dims.rend(); ++axis) {
          text += ((axis == projInfo->dims.rbegin()) ? "" : ":") + axisName(*axis);
        }
      } else if (!dataInfo.dataDims.empty()) {
        if (dataInfo.isProfileNoScatter.value_or(false)) text = dataInfo.isEfficiency.value_or(false) ? "eff. " : "prof. ";
        const bool isScatter = dataInfo.IsScatter();
        const size_t nDims = (isScatter && dataInfo.dataDims.size() != 3) ? 2 : dataInfo.dataDims.size();  // a scatter: x and y (and z), not their errors
        for (size_t dim = nDims; dim-- > 0;) {
          text += ((dim == nDims - 1) ? "" : ":") + dataInfo.dataDims[dim].var;
        }
      }
      if (dataInfo.weight && !text.empty()) text += " (" + *dataInfo.weight + ")";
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
        for (size_t i = 0; i < projInfo->ranges.size(); ++i) {
          if (titles == mPainter.mPaint.projectionInputs.end() || i >= titles->second.rangeEnds.size()) break;
          const auto& [low, high] = titles->second.rangeEnds[i];
          if (low.empty() && high.empty()) continue;  // all bins (ProfileX() and the like)
          string title = axisName(std::get<0>(projInfo->ranges[i]));
          if (titles->second.isLabelled[i]) {
            parts.push_back((low == high) ? low : low + " to " + high);
            continue;
          }
          // the unit of the axis title, in parentheses or brackets at its end, goes to the end: 0.6 < p_T < 1 GeV/c
          static const std::regex titleWithUnit("(.*\\S)\\s+(?:\\(([^()]+)\\)|\\[([^\\[\\]]+)\\])\\s*");
          string unit;
          if (std::smatch match; std::regex_match(title, match, titleWithUnit)) {
            unit = " " + ((match[2].matched) ? match[2].str() : match[3].str());
            title = match[1].str();
          }
          parts.push_back((low.empty()) ? title + " < " + high + unit : (high.empty()) ? title + " > " + low + unit
                                                                                       : low + " < " + title + " < " + high + unit);
        }
      }
      text = join_strings(parts, ", ");
    }
  }
  return text;
}

//**************************************************************************************************
/**
 * The number of a placeholder of a histogram (nullopt, with a warning, if its range holds no bins).
 */
//**************************************************************************************************
optional<double_t> Placeholders::HistValue(const placeholder_t& placeholder, TH1* hist) const
{
  optional<double_t> value;
  const bool isMax = placeholder.word == "maximum";
  // a range in x is set on the axis for the computation only (the bins reaching into it, as the drawn range)
  TAxis* axis = hist->GetXaxis();
  const int32_t oldFirst = axis->GetFirst();
  const int32_t oldLast = axis->GetLast();
  const bool hadRange = axis->TestBit(TAxis::kAxisRange);
  bool emptyRange = false;
  if (placeholder.hasRange) {
    auto [first, last] = BinRange(axis, placeholder.rangeMin, placeholder.rangeMax);
    first = std::max(first, 1);
    last = std::min(last, axis->GetNbins());
    emptyRange = first > last;
    if (!emptyRange) axis->SetRange(first, last);
  }
  auto restoreRange = make_scope_guard([&]() {
    if (!placeholder.hasRange || emptyRange) return;
    axis->SetRange(oldFirst, oldLast);
    axis->SetBit(TAxis::kAxisRange, hadRange);
  });
  if (emptyRange) {
    logger::warning("Placeholder {}: its range contains no bins of {}.", placeholder.text, mPainter.NameOf(hist));
  } else if (placeholder.word == "entries") {
    value = hist->GetEntries();
  } else if (placeholder.word == "underflow" || placeholder.word == "overflow") {
    // as read, where the flow bins were cleared for drawing
    const auto flows = mPainter.mPaint.flowContents.find(hist);
    const bool under = (placeholder.word == "underflow");
    value = (flows == mPainter.mPaint.flowContents.end()) ? hist->GetBinContent((under) ? 0 : hist->GetNbinsX() + 1) : (under) ? flows->second.first
                                                                                                                               : flows->second.second;
  } else if (placeholder.word == "median") {
    // within the bins shown (or of the range), the contents spread evenly over each bin; of densities (DivideBinWidth, or normalised
    // as one) the bins count with their contents times their widths, which the median of what they are the density of takes
    bool isDensity = false;
    if (auto definition = mPainter.mPaint.dataDefinitions.find(hist); definition != mPainter.mPaint.dataDefinitions.end()) {
      const auto& modify = PlotPainter::ModifiersOf(*definition->second);
      isDensity = (modify.divideBinWidth.value_or(false) || modify.scaleBinWidthNorm.value_or(false)) && !modify.cumulative;
    }
    auto amount = [&](int32_t bin) { return hist->GetBinContent(bin) * ((isDensity) ? axis->GetBinWidth(bin) : 1.); };
    double_t total = 0.;
    for (int32_t bin = axis->GetFirst(); bin <= axis->GetLast(); ++bin)
      total += amount(bin);
    value = 0.;
    double_t below = 0.;
    for (int32_t bin = axis->GetFirst(); total > 0. && bin <= axis->GetLast(); ++bin) {
      const double_t content = amount(bin);
      if (content > 0. && below + content >= 0.5 * total) {
        value = axis->GetBinLowEdge(bin) + axis->GetBinWidth(bin) * (0.5 * total - below) / content;
        break;
      }
      below += content;
    }
  } else if (placeholder.word == "integral") {
    value = hist->Integral();
  } else if (auto* poly = dynamic_cast<TH2Poly*>(hist); poly && (placeholder.word == "mean" || placeholder.word == "stddev")) {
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
    if (placeholder.word == "mean") {
      value = mean;
    } else {
      value = (sumW != 0.) ? std::sqrt(std::max(sumOverPolygons([mean](double_t x) { return (x - mean) * (x - mean); }) / sumW, 0.)) : 0.;
    }
  } else if (placeholder.word == "mean") {
    value = hist->GetMean();
  } else if (placeholder.word == "stddev") {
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
  return value;
}

//**************************************************************************************************
/**
 * A parameter (by number or name, given in parentheses), its error, the chi2 or the number of degrees of freedom of the function drawn or
 * of the last one fitted to the drawn histogram or graph (nullopt, with a warning, if there is none).
 */
//**************************************************************************************************
optional<double_t> Placeholders::FitValue(const string& placeholder, const string& word, const string& parameter, TNamed* drawn) const
{
  auto* func = dynamic_cast<TF1*>(drawn);
  if (!func) {
    const auto* hist = dynamic_cast<TH1*>(drawn);
    const auto* graph = dynamic_cast<TGraph*>(drawn);
    const TList* functions = (hist) ? hist->GetListOfFunctions() : (graph) ? graph->GetListOfFunctions()
                                                                           : nullptr;
    for (TObjLink* link = (functions) ? functions->LastLink() : nullptr; link && !func; link = link->Prev()) {
      func = dynamic_cast<TF1*>(link->GetObject());
    }
  }
  if (!func) {
    logger::warning("Placeholder {}: no fitted function is stored with {}, or modifiers changed the data it was fitted to.", placeholder, mPainter.NameOf(drawn));
    return nullopt;
  }
  if (word == "chi2" || word == "ndf") {
    if (func->GetNDF() == 0 && func->GetChisquare() == 0.) {
      logger::warning("Placeholder {}: the function {} was not fitted.", placeholder, func->GetName());
      return nullopt;
    }
    return (word == "chi2") ? func->GetChisquare() : func->GetNDF();
  }
  int32_t index = func->GetParNumber(parameter.data());
  if (index < 0 && !parameter.empty() && parameter.size() < 6 && parameter.find_first_not_of("0123456789") == string::npos) index = std::stoi(parameter);
  if (index < 0 || index >= func->GetNpar()) {
    vector<string> known;
    for (int32_t i = 0; i < func->GetNpar(); ++i) {
      known.push_back(fmt::format("{} ({})", i, func->GetParName(i)));
    }
    logger::warning("Placeholder {}: the function {} has the parameters {}, named by number or name as <par(0)>.", placeholder, func->GetName(), (known.empty()) ? "none" : join_strings(known, ", "));
    return nullopt;
  }
  return (word == "par") ? func->GetParameter(index) : func->GetParError(index);
}

//**************************************************************************************************
/**
 * The number of points of a graph or the largest / smallest y of its points in the frame or range (nullopt, with a warning, if there are none).
 */
//**************************************************************************************************
optional<double_t> Placeholders::GraphValue(const placeholder_t& placeholder, TGraph* graph) const
{
  optional<double_t> value;
  if (placeholder.word == "entries") {
    value = graph->GetN();
  } else {
    const bool isMax = placeholder.word == "maximum";
    // the horizontal range of the painted frame
    std::pair<double_t, double_t> frameRange{-std::numeric_limits<double_t>::infinity(), std::numeric_limits<double_t>::infinity()};
    if (const auto frame = mPainter.mPaint.graphFrames.find(graph); frame != mPainter.mPaint.graphFrames.end()) {
      const auto [framePad, frameHist] = frame->second;
      if (graph->InheritsFrom(TGraphPolar::Class())) {
        const TAxis* frameX = frameHist->GetXaxis();
        frameRange = {frameX->GetBinLowEdge(frameX->GetFirst()), frameX->GetBinUpEdge(frameX->GetLast())};
      } else {
        frameRange = PlotPainter::FrameValues(framePad, 'X');
      }
    }
    double_t extreme = (isMax) ? -std::numeric_limits<double_t>::infinity() : std::numeric_limits<double_t>::infinity();
    for (int32_t i = 0; i < graph->GetN(); ++i) {
      const double_t x = graph->GetX()[i];
      if (placeholder.hasRange) {
        if ((placeholder.rangeMin && x < *placeholder.rangeMin) || (placeholder.rangeMax && x > *placeholder.rangeMax)) continue;
      } else if (x < frameRange.first || x > frameRange.second) {
        continue;
      }
      extreme = (isMax) ? std::max(extreme, graph->GetY()[i]) : std::min(extreme, graph->GetY()[i]);
    }
    if (std::isfinite(extreme)) {
      value = extreme;
    } else {
      logger::warning("Placeholder {}: {} contains no points of {}.", placeholder.text, (placeholder.hasRange) ? "its range" : "the frame", mPainter.NameOf(graph));
    }
  }
  return value;
}

//**************************************************************************************************
/**
 * The number of points of a 2d graph or the largest / smallest z of its points in the frame or range (nullopt, with a warning, if there are none).
 */
//**************************************************************************************************
optional<double_t> Placeholders::Graph2DValue(const placeholder_t& placeholder, TGraph2D* graph2d) const
{
  optional<double_t> value;
  if (placeholder.word == "entries") {
    value = graph2d->GetN();
  } else {
    const bool isMax = placeholder.word == "maximum";
    const auto frame = mPainter.mPaint.graphFrames.find(graph2d);
    TPad* framePad = (frame != mPainter.mPaint.graphFrames.end()) ? frame->second.first : nullptr;
    auto outsideFrame = [framePad](double_t x, double_t y) {
      const auto [xMin, xMax] = PlotPainter::FrameValues(framePad, 'X');
      const auto [yMin, yMax] = PlotPainter::FrameValues(framePad, 'Y');
      return x < xMin || x > xMax || y < yMin || y > yMax;
    };
    double_t extreme = (isMax) ? -std::numeric_limits<double_t>::infinity() : std::numeric_limits<double_t>::infinity();
    for (int32_t i = 0; i < graph2d->GetN(); ++i) {
      const double_t x = graph2d->GetX()[i];
      const double_t y = graph2d->GetY()[i];
      if (placeholder.hasRange) {
        if ((placeholder.rangeMin && x < *placeholder.rangeMin) || (placeholder.rangeMax && x > *placeholder.rangeMax)) continue;
      } else if (framePad && outsideFrame(x, y)) {
        continue;
      }
      extreme = (isMax) ? std::max(extreme, graph2d->GetZ()[i]) : std::min(extreme, graph2d->GetZ()[i]);
    }
    if (std::isfinite(extreme)) {
      value = extreme;
    } else {
      logger::warning("Placeholder {}: {} contains no points of {}.", placeholder.text, (placeholder.hasRange) ? "its range" : "the frame", mPainter.NameOf(graph2d));
    }
  }
  return value;
}

//**************************************************************************************************
/**
 * The value in the format given in brackets (given), as in printf or fmt (<mean[.2f]>, <entries[d]>), without '%' and spaces; general ('g')
 * by default. The placeholder as it is for a format that is none for a number.
 */
//**************************************************************************************************
string Placeholders::Formatted(double_t value, const string& given, const string& placeholder)
{
  string format = given;
  format.erase(remove(format.begin(), format.end(), '%'), format.end());
  format.erase(remove(format.begin(), format.end(), ' '), format.end());
  const bool integerFormat = !format.empty() && (format.back() == 'd' || format.back() == 'i');
  if (integerFormat) format.back() = 'd';  // printf's i is d for fmt
  if (!integerFormat && format.find_first_of("eEfFgG") == string::npos) format += "g";
  // printf's flag '-' aligns to the left, which is '<' for fmt (its '-' is the sign shown anyway); not in a format that aligns as fmt does
  if (const size_t flag = format.find('-'); flag < format.find_first_not_of("-+#0") && format.find_first_of("<>^") == string::npos) {
    format.erase(flag, 1);
    format.insert(0, "<");
  }
  // all values are doubles; integer formats need an integer argument, which holds up to 9.2e18: a value beyond that (or one that is
  // no number) is written as a double without decimals
  const bool asInteger = integerFormat && std::abs(value) < 9.2e18;
  if (integerFormat && !asInteger) format.replace(format.size() - 1, 1, ".0f");
  format = "{:" + format + "}";
  try {
    return (asInteger) ? fmt::format(fmt::runtime(format), std::llround(value)) : fmt::format(fmt::runtime(format), value);
  } catch (const fmt::format_error&) {
    logger::error("Placeholder {}: [{}] is not a format for a number, e.g. [.2f], [.3e], [>8.1f] or [d].", placeholder, given);
  }
  return placeholder;
}

}  // end namespace SciRooPlot

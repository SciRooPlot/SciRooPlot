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

#ifndef SRC_DATAFRAMEREQUEST_H_
#define SRC_DATAFRAMEREQUEST_H_

#include "SciRooPlot/Logger.h"
#include "SciRooPlot/Plot.h"

#include <ROOT/RDataFrame.hxx>
#include <ROOT/RResultHandle.hxx>
#include <TEfficiency.h>
#include <TGraph.h>
#include <TGraph2D.h>
#include <TH1.h>
#include <THnBase.h>
#include <TProfile.h>
#include <TProfile2D.h>

#include <fmt/format.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "util/Binning.h"
#include "util/Strings.h"

namespace SciRooPlot
{
// calls f with a value of the basic type of a column as RDataFrame names it (branches as ROOT does, defined columns as C++ does, RNTuple
// fields with fixed widths); false for other types (strings, collections, classes, long double)
template <typename F>
bool with_basic_type(const std::string& type, F&& f)
{
  auto as = [&](auto value, std::initializer_list<const char*> names) {
    for (const char* name : names) {
      if (type == name) return f(value), true;
    }
    return false;
  };
  return as(Float_t{}, {"Float_t", "float", "Float16_t"}) || as(Double_t{}, {"Double_t", "double", "Double32_t"}) || as(Int_t{}, {"Int_t", "int"}) ||
         as(UInt_t{}, {"UInt_t", "unsigned int"}) || as(Short_t{}, {"Short_t", "short"}) || as(UShort_t{}, {"UShort_t", "unsigned short"}) ||
         as(Char_t{}, {"Char_t", "char"}) || as(UChar_t{}, {"UChar_t", "unsigned char"}) || as(static_cast<signed char>(0), {"signed char"}) ||
         as(Long64_t{}, {"Long64_t", "long long"}) || as(ULong64_t{}, {"ULong64_t", "unsigned long long"}) || as(Long_t{}, {"Long_t", "long"}) ||
         as(ULong_t{}, {"ULong_t", "unsigned long"}) || as(Bool_t{}, {"Bool_t", "bool"}) || as(std::int32_t{}, {"std::int32_t"}) ||
         as(std::uint32_t{}, {"std::uint32_t"}) || as(std::int64_t{}, {"std::int64_t"}) || as(std::uint64_t{}, {"std::uint64_t"}) ||
         as(std::int16_t{}, {"std::int16_t"}) || as(std::uint16_t{}, {"std::uint16_t"}) || as(std::int8_t{}, {"std::int8_t"}) || as(std::uint8_t{}, {"std::uint8_t"});
}

//**************************************************************************************************
/**
 * Counts rows as Count() of RDataFrame, whose counters of all threads lie side by side in memory: with several requests the threads spend
 * a third of their time waiting for each other to count.
 */
//**************************************************************************************************
class RowCounter : public ROOT::Detail::RDF::RActionImpl<RowCounter>
{
 public:
  using Result_t = ULong64_t;

  static ROOT::RDF::RResultPtr<ULong64_t> Book(ROOT::RDF::RNode& node) { return node.Book<>(RowCounter(node.GetNSlots())); }

  explicit RowCounter(uint32_t nSlots) : mCounts(nSlots) {}
  std::shared_ptr<ULong64_t> GetResultPtr() const { return mResult; }
  void Initialize() {}
  void InitTask(TTreeReader*, unsigned int) {}
  void Exec(unsigned int slot) { ++mCounts[slot].n; }
  void Finalize()
  {
    for (const auto& count : mCounts) {
      *mResult += count.n;
    }
  }
  std::string GetActionName() const { return "RowCounter"; }

 private:
  struct alignas(128) count_t {  // the cache lines of the processors: 64 or 128 bytes
    ULong64_t n{};
  };
  std::vector<count_t> mCounts;
  std::shared_ptr<ULong64_t> mResult{std::make_shared<ULong64_t>()};
};

//**************************************************************************************************
/**
 * One data request (projection, profile, scatter plot) of a tree or table, booked on an RDataFrame.
 * All requests of one tree or table are booked on the same data frame so the data is read only once.
 * Template since the type of the request info is only accessible to PlotManager.
 */
//**************************************************************************************************
template <typename DataInfo>
class DataFrameRequest
{
 public:
  DataFrameRequest(const DataInfo* info, std::string context, std::string objName) : mInfo(info), mContext(std::move(context)), mObjName(std::move(objName)) {}

  // reasonOf: why ROOT refused an expression (e.g. its compiler error), given in the message naming the expression (empty: none known)
  bool Prepare(ROOT::RDF::RNode node, const std::vector<std::string>& requiredColumns = {}, const std::function<std::string(const std::exception&)>& reasonOf = {});
  // names written in expressions that stand for columns of another name (alias.matched: RDataFrame allows no '.' in defined names)
  void SetRenames(std::vector<std::pair<std::string, std::string>> renames) { mRenames = std::move(renames); }
  bool NeedsAutoRange() const;
  bool Book(bool reportRanges);  // reportRanges: say what the automatic ranges leave out or cannot hold (not when the request is read again)

  const DataInfo* GetInfo() const { return mInfo; }
  const std::vector<ROOT::RDF::RResultHandle>& GetHandles() const { return mHandles; }
  bool IsBooked() const { return static_cast<bool>(mGetResult); }
  TObject* GetResult() const { return mGetResult(); }  // the caller takes ownership
  std::optional<ULong64_t> GetEntriesPreFilter() { return (mEntriesPreFilter) ? std::optional<ULong64_t>(**mEntriesPreFilter) : std::nullopt; }
  ULong64_t GetEntriesPostFilter() { return **mEntriesPostFilter; }

  // the rows with a match in joined trees: those with a value in a column of a joined tree, or SRP_MATCHED_<alias> true (a joined tree
  // keeping rows without a match)
  static ROOT::RDF::RNode FilterMatched(ROOT::RDF::RNode node, const std::string& column)
  {
    if (!util::str_starts_with(column, "SRP_MATCHED_")) return node.FilterAvailable(column);
    auto isMatched = [](bool matched) { return matched; };
    return node.Filter(isMatched, {column});
  }

 private:
  using data_dim_t = Plot::Pad::Data::data_dim_t;

  std::string AvailableColumns(ROOT::RDF::RNode& node) const;
  std::string Rename(const std::string& code) const;
  template <typename T>
  void SetResult(ROOT::RDF::RResultPtr<T> result);
  template <typename T>
  void SetEfficiency(ROOT::RDF::RResultPtr<T> passed, ROOT::RDF::RResultPtr<T> total);

  // range of the finite values of an axis, and the number of the others (inf, nan), for the automatic binning
  struct auto_range_t {
    double_t min{std::numeric_limits<double_t>::infinity()};
    double_t max{-std::numeric_limits<double_t>::infinity()};
    ULong64_t nNonFinite{};
  };

  const DataInfo* mInfo{};
  std::vector<std::pair<std::string, std::string>> mRenames;  // name in expressions -> column
  std::string mContext;                                       // e.g. 'tree source:name', used in messages
  std::string mObjName;                                       // name of the resulting object
  std::optional<ROOT::RDF::RNode> mNode;
  std::vector<data_dim_t> mDims;
  std::string mHistTitle;
  std::vector<std::string> mAxisTitles;
  bool mIsProfile{};
  bool mIsEfficiency{};  // as a profile, its last expression saying which rows passed
  bool mIsScatter{};
  bool mHasWeights{};
  bool mIsTyped{true};  // all values are stored as double: the actions are booked with their types (not compiled by the interpreter)
  std::optional<ROOT::RDF::RResultPtr<ULong64_t>> mEntriesPreFilter;
  std::optional<ROOT::RDF::RResultPtr<ULong64_t>> mEntriesPostFilter;
  std::vector<std::function<auto_range_t()>> mAutoRanges;  // per axis: gives the result of the range pass (empty if the axis has its own range)
  std::vector<bool> mIsIntegerAxis;                        // the values of the axis are integers
  std::function<TObject*()> mGetResult;
  std::vector<ROOT::RDF::RResultHandle> mHandles;
};

// list of the columns available in a data frame, to be appended to messages about invalid expressions
template <typename DataInfo>
std::string DataFrameRequest<DataInfo>::AvailableColumns(ROOT::RDF::RNode& node) const
{
  constexpr size_t kMaxColumns = 30;
  std::vector<std::string> columns;
  for (const auto& column : node.GetColumnNames()) {
    if (!util::str_starts_with(column, "SRP_")) columns.push_back(column);
  }
  for (const auto& [name, column] : mRenames) {
    if (node.HasColumn(column) && !util::str_ends_with(name, "." + column)) columns.push_back(name);  // not <tree>.column beside the column
  }
  std::sort(columns.begin(), columns.end());
  std::string list;
  for (size_t i = 0; i < std::min(columns.size(), kMaxColumns); ++i) {
    list += ((i) ? ", " : "") + columns[i];
  }
  if (columns.size() > kMaxColumns) list += fmt::format(", ... ({} more)", columns.size() - kMaxColumns);
  return " (available columns: " + list + ")";
}

// an expression with the names that stand for other columns replaced (as whole names, not as part of a longer name or member, nor in a
// string or character literal)
template <typename DataInfo>
std::string DataFrameRequest<DataInfo>::Rename(const std::string& code) const
{
  auto isNameChar = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
  // whether a position is inside a literal ('1'000' is a digit separator, not a character)
  auto inLiteral = [](const std::string& text, size_t pos) {
    char quote{};
    for (size_t i = 0; i < pos; ++i) {
      const char c = text[i];
      if (quote) {
        if (c == '\\') {
          ++i;
        } else if (c == quote) {
          quote = 0;
        }
      } else if (c == '"' || (c == '\'' && (i == 0 || !std::isdigit(static_cast<unsigned char>(text[i - 1]))))) {
        quote = c;
      }
    }
    return quote != 0;
  };
  std::string result = code;
  for (const auto& [name, column] : mRenames) {
    for (size_t pos = result.find(name); pos != std::string::npos; pos = result.find(name, pos)) {
      const size_t end = pos + name.size();
      if ((pos == 0 || (!isNameChar(result[pos - 1]) && result[pos - 1] != '.')) && (end == result.size() || !isNameChar(result[end])) && !inLiteral(result, pos)) {
        result.replace(pos, name.size(), column);
        pos += column.size();
      } else {
        ++pos;
      }
    }
  }
  return result;
}

// book everything that is needed before the final result can be booked (defines, filters, entry counts, auto-detection of axis ranges)
template <typename DataInfo>
bool DataFrameRequest<DataInfo>::Prepare(ROOT::RDF::RNode node, const std::vector<std::string>& requiredColumns, const std::function<std::string(const std::exception&)>& reasonOf)
{
  // ": reason (available columns: ...)" for the message about an expression ROOT refused
  auto refusal = [&](const std::exception& exception) {
    const std::string reason = (reasonOf) ? reasonOf(exception) : "";
    return ((reason.empty()) ? "" : ": " + reason) + AvailableColumns(node);
  };
  const auto& dataInfo = *mInfo;
  if (dataInfo.isProfileNoScatter) {
    mIsProfile = *dataInfo.isProfileNoScatter;
    mIsScatter = !mIsProfile;
  }
  bool isProjection = (!mIsProfile && !mIsScatter);

  mDims = dataInfo.dataDims;  // copy since it will be modified (the binning is checked where it is defined)
  mIsEfficiency = mIsProfile && dataInfo.isEfficiency.value_or(false);
  if (mIsProfile && mDims.size() > 3) {
    logger::error("Too many dimensions specified for {} of {} ({}).", (mIsEfficiency) ? "efficiency" : "profile", mContext, dataInfo.GetDescription());
    return false;
  }

  // ROOT takes any code containing "return" as the body of a function instead of an expression to be returned: an expression
  // like "[](double a) { double b = 2 * a; return b; }(pt)" would get the type void, which breaks the event loop of all requests
  // and the interpreter. Such an expression is given an explicit return statement; code with a statement outside of all braces
  // (a ';' followed by more code or a statement keyword, e.g. "double b = 2 * pt; return b;") stays a function body.
  auto toRootCode = [this](const std::string& rawCode) {
    const std::string code = Rename(rawCode);
    if (!util::str_contains(code, "return")) return code;
    auto isWord = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
    int32_t depth{};
    char quote{};  // inside a string or character literal
    bool hadSemicolon{};
    for (size_t i = 0; i < code.size(); ++i) {
      const char c = code[i];
      if (quote) {
        if (c == '\\') {
          ++i;
        } else if (c == quote) {
          quote = 0;
        }
        continue;
      }
      if (c == '"' || (c == '\'' && (i == 0 || !std::isdigit(static_cast<unsigned char>(code[i - 1]))))) {
        quote = c;
      } else if (c == '{') {
        ++depth;
      } else if (c == '}') {
        --depth;
      } else if (!depth && c == ';') {
        hadSemicolon = true;
      } else if (!depth && hadSemicolon && !std::isspace(static_cast<unsigned char>(c))) {
        return code;
      } else if (!depth && isWord(c) && (i == 0 || !isWord(code[i - 1]))) {
        size_t end = i;
        while (end < code.size() && isWord(code[end]))
          ++end;
        const std::string word = code.substr(i, end - i);
        if (word == "return" || word == "if" || word == "for" || word == "while" || word == "do" || word == "switch") return code;
        i = end - 1;
      }
    }
    return "return " + code + ";";
  };

  if (dataInfo.definitions.keys && dataInfo.definitions.values) {
    for (size_t i = 0; i < dataInfo.definitions.keys->size(); ++i) {
      const auto& column = dataInfo.definitions.keys->at(i);
      const auto expression = toRootCode(dataInfo.definitions.values->at(i));
      // an existing column is replaced (e.g. to correct or recalibrate it)
      try {
        node = (node.HasColumn(column)) ? node.Redefine(column, expression) : node.Define(column, expression);
      } catch (const std::runtime_error& e) {
        logger::error("Illegal expression {} in Define {} for {}{}.", dataInfo.definitions.values->at(i), column, mContext, refusal(e));
        return false;
      }
    }
  }
  if (dataInfo.entries.max) {
    if (dataInfo.entries.min) {
      node = node.Range(*dataInfo.entries.min, *dataInfo.entries.max);
    } else {
      node = node.Range(*dataInfo.entries.max);
    }
  }
  // rows without values in these columns (no matching row in a joined tree) are skipped like filtered rows, after the entry range
  for (const auto& column : requiredColumns) {
    node = FilterMatched(node, column);
  }
  if (dataInfo.filters) {
    mEntriesPreFilter = RowCounter::Book(node);
    for (const auto& filter : *dataInfo.filters) {
      try {
        node = node.Filter(toRootCode(filter));
      } catch (const std::runtime_error& e) {
        // RDataFrame refuses a filter of another type than bool (e.g. an int column) without a compiler error
        if (util::str_contains(e.what(), "does not evaluate to bool")) {
          // a column name compared as it is, an expression in parentheses (n ? 1 : 0 != 0 would compare the 0 only)
          const bool isName = std::all_of(filter.begin(), filter.end(), [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '.'; });
          logger::error("Filter expression {} for {} does not give a bool: write a condition (e.g. {} != 0).", filter, mContext, (isName) ? filter : "(" + filter + ")");
        } else {
          logger::error("Illegal filter expression {} for {}{}.", filter, mContext, refusal(e));
        }
        return false;
      }
    }
  }
  mEntriesPostFilter = RowCounter::Book(node);

  size_t axisID = 1;
  mAutoRanges.resize(mDims.size());
  mIsIntegerAxis.resize(mDims.size());
  auto isIntegerType = [](const std::string& typeName) {
    const std::string type = util::str_lower(typeName);
    if (util::str_contains(type, "float") || util::str_contains(type, "double")) return false;
    return util::str_contains(type, "int") || util::str_contains(type, "long") || util::str_contains(type, "short") || util::str_contains(type, "char") || util::str_contains(type, "bool");
  };
  // a column holding the value of an expression: a scalar is stored as double, so that the actions below can be booked with their types known
  // (ROOT compiles an action booked by column names with its interpreter, which takes about half a second per combination of
  // action and value types; an action with its types given is compiled into the library). The type of the expression itself is read
  // from a column that nothing evaluates (an unused column costs no time in the event loop). Collections keep their type (see below).
  auto defineValue = [&](const std::string& colName, const std::string& expression, std::string& columnType) {
    // a plain column of a basic type is converted with compiled code, so that such requests do not involve the interpreter at all
    // (its first use in a process costs about half a second, every further compilation a tenth); this also takes columns whose names are
    // no C++ identifiers (CSV headers like "pT [GeV]"), which an expression cannot name
    if (const std::string column = Rename(expression); node.HasColumn(column)) {
      columnType = node.GetColumnType(column);
      const bool isBasic = with_basic_type(columnType, [&](auto value) {
        using value_t = decltype(value);
        node = node.Define(colName, [](value_t v) { return static_cast<double>(v); }, {column});
      });
      if (isBasic) return true;
      // other types (collections, strings, long double, classes) take the general way below
    }
    const std::string typeColumn = colName + "_TYPE";
    node = node.Define(typeColumn, toRootCode(expression));
    columnType = node.GetColumnType(typeColumn);
    const bool isScalar = !util::str_contains(columnType, "RVec") && !util::str_contains(columnType, "vector") && !util::str_contains(columnType, "string");
    const std::string code = toRootCode(expression);
    if (!isScalar) {
      node = node.Define(colName, code);
      return false;
    }
    // an expression is cast directly, code with a return (a function body) is called as a lambda
    node = node.Define(colName, (util::str_contains(code, "return")) ? fmt::format("return static_cast<double>([&]() {{ {} }}());", code) : fmt::format("static_cast<double>({})", code));
    return true;
  };
  // the axis titles are separated by ';', inside a title (an expression that is a function body) ROOT reads it as #;
  auto asTitle = [](const std::string& var) {
    std::string title;
    for (char c : var) {
      if (c == ';') title += '#';
      title += c;
    }
    return title;
  };
  for (auto& dataDim : mDims) {
    std::string colName = "SRP_AXIS_" + std::to_string(axisID);
    std::string columnType;
    bool isDouble{};
    try {
      isDouble = defineValue(colName, dataDim.var, columnType);
    } catch (const std::runtime_error& e) {
      logger::error("Illegal expression {} for {}{}.", dataDim.var, mContext, refusal(e));
      return false;
    }
    if (util::str_contains(columnType, "string")) {
      logger::error("Expression {} for {} is not numeric.", dataDim.var, mContext);
      return false;
    }
    mIsIntegerAxis[axisID - 1] = isIntegerType(columnType);
    mIsTyped = mIsTyped && isDouble;
    const bool isBinned = isProjection || (mIsProfile && axisID < mDims.size());
    if (isBinned && dataDim.nBins && dataDim.edges.size() == 2 && !dataDim.edges[0] && !dataDim.edges[1]) {
      // auto-detect bin edges given the data
      if (mIsIntegerAxis[axisID - 1] && !isDouble) {
        auto min = node.Min(colName);
        auto max = node.Max(colName);
        mAutoRanges[axisID - 1] = [min, max]() mutable { return auto_range_t{*min, *max, 0}; };
      } else {
        // a single inf would make the range infinite, a nan makes it depend on the order of the rows (which varies with multi-threading):
        // the range is taken from the finite values only, the others are counted for a warning
        auto bookFiniteRange = [&](auto value) {
          using value_t = decltype(value);
          auto range = node.Aggregate(
            [](auto_range_t& acc, value_t v) {
              if (std::isfinite(v)) {
                acc.min = std::min<double_t>(acc.min, v);
                acc.max = std::max<double_t>(acc.max, v);
              } else {
                ++acc.nNonFinite;
              }
            },
            [](const auto_range_t& a, const auto_range_t& b) { return auto_range_t{std::min(a.min, b.min), std::max(a.max, b.max), a.nNonFinite + b.nNonFinite}; },
            colName, auto_range_t{});
          mAutoRanges[axisID - 1] = [range]() mutable { return *range; };
        };
        if (isDouble) {
          bookFiniteRange(double_t{});  // scalars of any type are stored as double
        } else {
          // collections (RVec<float> etc.) with jitted code, the finite values as a column of their own
          const bool isCollection = util::str_contains(columnType, "RVec") || util::str_contains(columnType, "vector");
          const std::string finiteName = colName + "_FINITE";
          const std::string nonFiniteName = colName + "_NONFINITE";
          // the explicit return is needed, since ROOT takes code containing a return (here the one of the lambda) as a function body;
          // a std::vector (only from a Define: branches are read as RVecs) is copied into an RVecD, since Filter and Map take RVecs only;
          // the lambda parameter has a name no column has (RDataFrame replaces column names in jitted code, also a parameter x by a column x)
          const bool isStdVector = !util::str_contains(columnType, "RVec") && util::str_contains(columnType, "vector");
          const std::string asRVec = (isStdVector) ? fmt::format("ROOT::RVecD({0}.begin(), {0}.end())", colName) : colName;
          auto finiteNode = (isCollection) ? node.Define(finiteName, fmt::format("return ROOT::VecOps::Filter({}, [](double SRP_value) {{ return std::isfinite(SRP_value); }});", asRVec))
                                           : node.Define(finiteName, colName).Filter(fmt::format("std::isfinite({})", finiteName));
          auto min = finiteNode.Min(finiteName);
          auto max = finiteNode.Max(finiteName);
          auto nNonFinite = node.Define(nonFiniteName, (isCollection) ? fmt::format("return static_cast<ULong64_t>(ROOT::VecOps::Sum(!ROOT::VecOps::Map({}, [](double SRP_value) {{ return std::isfinite(SRP_value); }})));", asRVec)
                                                                      : fmt::format("static_cast<ULong64_t>(!std::isfinite({}))", colName))
                              .Sum<ULong64_t>(nonFiniteName);
          mAutoRanges[axisID - 1] = [min, max, nNonFinite]() mutable { return auto_range_t{*min, *max, *nNonFinite}; };
        }
      }
    }
    if (mIsEfficiency && axisID == mDims.size()) {
      mHistTitle += ";efficiency";
    } else if (mIsProfile && axisID == mDims.size()) {
      mHistTitle += ";#LT " + asTitle(dataDim.var) + " #GT";
    } else {
      mHistTitle += ";" + asTitle(dataDim.var);
    }
    mAxisTitles.push_back(dataDim.var);
    ++axisID;
  }
  // a THn (more than 3 dimensions) has no axis for the counts: ROOT reports a title for it as an error
  if (!mIsProfile && !mIsScatter && mDims.size() <= 3) {
    mHistTitle += (dataInfo.weight) ? ";weighted counts" : ";counts";
  }
  if (dataInfo.weight && !mIsScatter) {
    try {
      std::string columnType;
      mIsTyped = defineValue("SRP_AXIS_W", *dataInfo.weight, columnType) && mIsTyped;
    } catch (const std::runtime_error& e) {
      logger::error("Illegal weight expression {} for {}{}.", *dataInfo.weight, mContext, refusal(e));
      return false;
    }
    mHasWeights = true;
  }
  mNode = node;
  return true;
}

// whether an axis range needs to be determined from the data before the result can be booked
template <typename DataInfo>
bool DataFrameRequest<DataInfo>::NeedsAutoRange() const
{
  return std::any_of(mAutoRanges.begin(), mAutoRanges.end(), [](const auto& range) { return static_cast<bool>(range); });
}

// store the result of the booked action and its handle
template <typename DataInfo>
template <typename T>
void DataFrameRequest<DataInfo>::SetResult(ROOT::RDF::RResultPtr<T> result)
{
  mHandles.emplace_back(result);
  mGetResult = [result, name = mObjName, title = mHistTitle, axisTitles = mAxisTitles]() mutable -> TObject* {
    auto* obj = static_cast<T*>(result->Clone(name.data()));
    if constexpr (std::is_base_of_v<TH1, T>) {
      obj->SetDirectory(nullptr);
    } else if constexpr (std::is_base_of_v<TGraph, T>) {
      obj->SetTitle(title.data());
    } else if constexpr (std::is_base_of_v<THnBase, T>) {
      // THnBase::SetTitle leaves #; in the axis titles as #semicolon: they are set one by one
      for (int32_t i = 0; i < obj->GetNdimensions(); ++i) {
        obj->GetAxis(i)->SetTitle(axisTitles[i].data());
      }
    }
    return obj;
  };
}

// an efficiency from the histogram of the rows that passed and the one of all rows (none, with an error, if ROOT cannot divide them)
template <typename DataInfo>
template <typename T>
void DataFrameRequest<DataInfo>::SetEfficiency(ROOT::RDF::RResultPtr<T> passed, ROOT::RDF::RResultPtr<T> total)
{
  mHandles.emplace_back(passed);
  mHandles.emplace_back(total);
  mGetResult = [passed, total, name = mObjName, title = mHistTitle, context = mContext]() mutable -> TObject* {
    // weights that are not all positive can leave more passed than there are in total
    if (!TEfficiency::CheckConsistency(*passed, *total)) {
      logger::error("No efficiency for {}: with these weights some bins hold more rows that passed than rows in total.", context);
      return nullptr;
    }
    auto* efficiency = new TEfficiency(*passed, *total);
    // the only intervals ROOT has for weighted rows (it would take them anyway, with a warning at every bin)
    if (efficiency->UsesWeights()) efficiency->SetStatisticOption(TEfficiency::kFNormal);
    efficiency->SetDirectory(nullptr);
    efficiency->SetName(name.data());
    efficiency->SetTitle(title.data());
    return efficiency;
  };
}

// book the final result (once the axis ranges are known)
template <typename DataInfo>
bool DataFrameRequest<DataInfo>::Book(bool reportRanges)
{
  ROOT::RDF::RNode& node = *mNode;  // a non-dependent type: the typed actions below need no template keyword (clang)
  auto& dataDims = mDims;
  for (size_t i = 0; i < dataDims.size(); ++i) {
    if (mAutoRanges[i]) {
      const auto [min, max, nNonFinite] = mAutoRanges[i]();
      if (nNonFinite && reportRanges) {
        logger::warning("{} of {} in {} {} not finite (inf or nan): the axis range is determined without {}.", util::plural(static_cast<size_t>(nNonFinite), "value"), dataDims[i].var, mContext, (nNonFinite > 1) ? "are" : "is", (nNonFinite > 1) ? "them" : "it");
      }
      if (mIsIntegerAxis[i] && min <= max) {
        std::tie(dataDims[i].nBins, dataDims[i].edges[0], dataDims[i].edges[1]) = util::integer_binning(min, max, dataDims[i].nBins);
      } else if (const auto range = util::auto_axis_range(min, max)) {
        std::tie(dataDims[i].edges[0], dataDims[i].edges[1]) = *range;
      } else {
        if (reportRanges) logger::error("The values of {} in {} reach from {:g} to {:g}, too far for an axis: give it a range (or leave such values out with a filter).", dataDims[i].var, mContext, min, max);
        return false;
      }
    }
  }
  const char* title = mHistTitle.data();
  using D = double_t;
  const bool typed = mIsTyped;

  if (mIsScatter) {
    if (dataDims.size() == 2) {
      SetResult((typed) ? node.Graph<D, D>("SRP_AXIS_1", "SRP_AXIS_2") : node.Graph("SRP_AXIS_1", "SRP_AXIS_2"));
    } else if (dataDims.size() == 3) {
      // points in 3d: RDataFrame has no action for a TGraph2D, the values are collected and the graph made from them
      if (!typed) {
        logger::error("A scatter plot in 3d needs scalar values: {} ({}).", mContext, mInfo->GetDescription());
        return false;
      }
      auto x = node.Take<D>("SRP_AXIS_1");
      auto y = node.Take<D>("SRP_AXIS_2");
      auto z = node.Take<D>("SRP_AXIS_3");
      mHandles.emplace_back(x);
      mHandles.emplace_back(y);
      mHandles.emplace_back(z);
      mGetResult = [x, y, z, name = mObjName, title = mHistTitle]() mutable -> TObject* {
        auto* graph = new TGraph2D(static_cast<int32_t>(x->size()), x->data(), y->data(), z->data());
        graph->SetName(name.data());
        graph->SetTitle(title.data());
        graph->SetDirectory(nullptr);
        return graph;
      };
    } else if (dataDims.size() == 4) {
      SetResult((typed) ? node.GraphAsymmErrors<D, D, D, D, D, D>("SRP_AXIS_1", "SRP_AXIS_2", "SRP_AXIS_3", "SRP_AXIS_3", "SRP_AXIS_4", "SRP_AXIS_4")
                        : node.GraphAsymmErrors("SRP_AXIS_1", "SRP_AXIS_2", "SRP_AXIS_3", "SRP_AXIS_3", "SRP_AXIS_4", "SRP_AXIS_4"));
    } else if (dataDims.size() == 6) {
      SetResult((typed) ? node.GraphAsymmErrors<D, D, D, D, D, D>("SRP_AXIS_1", "SRP_AXIS_2", "SRP_AXIS_3", "SRP_AXIS_4", "SRP_AXIS_5", "SRP_AXIS_6")
                        : node.GraphAsymmErrors("SRP_AXIS_1", "SRP_AXIS_2", "SRP_AXIS_3", "SRP_AXIS_4", "SRP_AXIS_5", "SRP_AXIS_6"));
    } else {
      logger::error("Invalid number of columns for scatter plot of {}.", mContext);
      return false;
    }
    return true;
  }

  const bool hasWeights = mHasWeights;
  // an efficiency counts rows: all of them and those whose last expression holds (as a filter of its own, the other requests see all rows)
  if (mIsEfficiency && !typed) {
    logger::error("An efficiency needs one value per row for its axes, the expression that says which rows passed and the weight: {} ({}).", mContext, mInfo->GetDescription());
    return false;
  }
  auto passedRows = [&](const char* column) -> ROOT::RDF::RNode { return node.Filter([](double_t value) { return value != 0.; }, {column}); };
  // ROOT merges the profiles filled by its threads wrongly when one of them was filled with weights of 1 only (it has no sums of squared
  // weights then, TProfile::Merge leaves them out): weighted profiles have them from the start
  auto fillWeighted = [&](auto profile, const std::vector<std::string>& columns) {
    profile.Sumw2();
    if constexpr (std::is_same_v<decltype(profile), TProfile>) {
      return (typed) ? node.Fill<D, D, D>(std::move(profile), columns) : node.Fill(std::move(profile), columns);
    } else {
      return (typed) ? node.Fill<D, D, D, D>(std::move(profile), columns) : node.Fill(std::move(profile), columns);
    }
  };
  // fixed bins as bin edges, for the models that take only one kind of binning for all axes
  auto toVariableBins = [](auto& dataDim) {
    if (!dataDim.nBins) return;
    const double_t binWidth = (dataDim.edges[1] - dataDim.edges[0]) / dataDim.nBins;
    std::vector<double_t> edges = {dataDim.edges[0]};
    for (int32_t i = 1; i <= dataDim.nBins; ++i) {
      edges.push_back(dataDim.edges[0] + i * binWidth);
    }
    dataDim.edges = std::move(edges);
    dataDim.nBins = 0;
  };
  auto nEdges = [](const auto& dim) { return static_cast<int32_t>(dim.edges.size()) - 1; };
  // a 1d histogram or profile model for fixed or variable bins
  auto model1d = [title, nEdges](auto model, const auto& dim) {
    using Model = decltype(model);
    if (dim.nBins) return Model("tmp", title, dim.nBins, dim.edges[0], dim.edges[1]);
    return Model("tmp", title, nEdges(dim), dim.edges.data());
  };
  // a 2d histogram or profile model for fixed or variable bins on either axis
  auto model2d = [title, nEdges](auto model, const auto& dim1, const auto& dim2) {
    using Model = decltype(model);
    if (dim1.nBins && dim2.nBins) return Model("tmp", title, dim1.nBins, dim1.edges[0], dim1.edges[1], dim2.nBins, dim2.edges[0], dim2.edges[1]);
    if (dim1.nBins) return Model("tmp", title, dim1.nBins, dim1.edges[0], dim1.edges[1], nEdges(dim2), dim2.edges.data());
    if (dim2.nBins) return Model("tmp", title, nEdges(dim1), dim1.edges.data(), dim2.nBins, dim2.edges[0], dim2.edges[1]);
    return Model("tmp", title, nEdges(dim1), dim1.edges.data(), nEdges(dim2), dim2.edges.data());
  };
  if (dataDims.size() == 1) {
    auto histModel = model1d(ROOT::RDF::TH1DModel(), dataDims.at(0));
    if (hasWeights) {
      SetResult((typed) ? node.Histo1D<D, D>(histModel, "SRP_AXIS_1", "SRP_AXIS_W") : node.Histo1D(histModel, "SRP_AXIS_1", "SRP_AXIS_W"));
    } else {
      SetResult((typed) ? node.Histo1D<D>(histModel, "SRP_AXIS_1") : node.Histo1D(histModel, "SRP_AXIS_1"));
    }
  } else if (dataDims.size() == 2) {
    auto& dataDim1 = dataDims.at(0);
    auto& dataDim2 = dataDims.at(1);
    if (mIsEfficiency) {
      auto histModel = model1d(ROOT::RDF::TH1DModel(), dataDim1);
      auto book = [&](ROOT::RDF::RNode rows) { return (hasWeights) ? rows.Histo1D<D, D>(histModel, "SRP_AXIS_1", "SRP_AXIS_W") : rows.Histo1D<D>(histModel, "SRP_AXIS_1"); };
      SetEfficiency(book(passedRows("SRP_AXIS_2")), book(node));
    } else if (mIsProfile) {
      auto profileModel = model1d(ROOT::RDF::TProfile1DModel(), dataDim1);
      if (hasWeights) {
        SetResult(fillWeighted(*profileModel.GetProfile(), {"SRP_AXIS_1", "SRP_AXIS_2", "SRP_AXIS_W"}));
      } else {
        SetResult((typed) ? node.Profile1D<D, D>(profileModel, "SRP_AXIS_1", "SRP_AXIS_2") : node.Profile1D(profileModel, "SRP_AXIS_1", "SRP_AXIS_2"));
      }
    } else {
      auto histModel = model2d(ROOT::RDF::TH2DModel(), dataDim1, dataDim2);
      if (hasWeights) {
        SetResult((typed) ? node.Histo2D<D, D, D>(histModel, "SRP_AXIS_1", "SRP_AXIS_2", "SRP_AXIS_W") : node.Histo2D(histModel, "SRP_AXIS_1", "SRP_AXIS_2", "SRP_AXIS_W"));
      } else {
        SetResult((typed) ? node.Histo2D<D, D>(histModel, "SRP_AXIS_1", "SRP_AXIS_2") : node.Histo2D(histModel, "SRP_AXIS_1", "SRP_AXIS_2"));
      }
    }
  } else if (dataDims.size() == 3) {
    auto& dataDim1 = dataDims.at(0);
    auto& dataDim2 = dataDims.at(1);
    auto& dataDim3 = dataDims.at(2);

    if (mIsEfficiency) {
      auto histModel = model2d(ROOT::RDF::TH2DModel(), dataDim1, dataDim2);
      auto book = [&](ROOT::RDF::RNode rows) {
        return (hasWeights) ? rows.Histo2D<D, D, D>(histModel, "SRP_AXIS_1", "SRP_AXIS_2", "SRP_AXIS_W") : rows.Histo2D<D, D>(histModel, "SRP_AXIS_1", "SRP_AXIS_2");
      };
      SetEfficiency(book(passedRows("SRP_AXIS_3")), book(node));
    } else if (mIsProfile) {
      auto profileModel = model2d(ROOT::RDF::TProfile2DModel(), dataDim1, dataDim2);
      if (hasWeights) {
        SetResult(fillWeighted(*profileModel.GetProfile(), {"SRP_AXIS_1", "SRP_AXIS_2", "SRP_AXIS_3", "SRP_AXIS_W"}));
      } else {
        SetResult((typed) ? node.Profile2D<D, D, D>(profileModel, "SRP_AXIS_1", "SRP_AXIS_2", "SRP_AXIS_3") : node.Profile2D(profileModel, "SRP_AXIS_1", "SRP_AXIS_2", "SRP_AXIS_3"));
      }
    } else {
      auto histModel = ROOT::RDF::TH3DModel();
      if (dataDim1.nBins && dataDim2.nBins && dataDim3.nBins) {
        histModel = ROOT::RDF::TH3DModel("tmp", title, dataDim1.nBins, dataDim1.edges[0], dataDim1.edges[1], dataDim2.nBins, dataDim2.edges[0], dataDim2.edges[1], dataDim3.nBins, dataDim3.edges[0], dataDim3.edges[1]);
      } else {
        for (auto& dataDim : dataDims) {
          toVariableBins(dataDim);
        }
        histModel = ROOT::RDF::TH3DModel("tmp", title, static_cast<int32_t>(dataDim1.edges.size()) - 1, dataDim1.edges.data(), static_cast<int32_t>(dataDim2.edges.size()) - 1, dataDim2.edges.data(), static_cast<int32_t>(dataDim3.edges.size()) - 1, dataDim3.edges.data());
      }
      if (hasWeights) {
        SetResult((typed) ? node.Histo3D<D, D, D, D>(histModel, "SRP_AXIS_1", "SRP_AXIS_2", "SRP_AXIS_3", "SRP_AXIS_W") : node.Histo3D(histModel, "SRP_AXIS_1", "SRP_AXIS_2", "SRP_AXIS_3", "SRP_AXIS_W"));
      } else {
        SetResult((typed) ? node.Histo3D<D, D, D>(histModel, "SRP_AXIS_1", "SRP_AXIS_2", "SRP_AXIS_3") : node.Histo3D(histModel, "SRP_AXIS_1", "SRP_AXIS_2", "SRP_AXIS_3"));
      }
    }
  } else {
    auto histModel = ROOT::RDF::THnDModel();
    bool allFixed = true;
    std::vector<int32_t> nBinsVec;
    std::vector<double_t> xMinVec;
    std::vector<double_t> xMaxVec;
    for (auto& dataDim : dataDims) {
      if (!dataDim.nBins) {
        allFixed = false;
        nBinsVec.push_back(static_cast<int32_t>(dataDim.edges.size()) - 1);
      } else {
        nBinsVec.push_back(dataDim.nBins);
        xMinVec.push_back(dataDim.edges[0]);
        xMaxVec.push_back(dataDim.edges[1]);
      }
    }

    if (allFixed) {
      histModel = ROOT::RDF::THnDModel("tmp", title, static_cast<int32_t>(dataDims.size()), nBinsVec, xMinVec, xMaxVec);
    } else {
      std::vector<std::vector<double_t>> xBins;
      for (auto& dataDim : dataDims) {
        toVariableBins(dataDim);
        xBins.push_back(dataDim.edges);
      }
      histModel = ROOT::RDF::THnDModel("tmp", title, static_cast<int32_t>(dataDims.size()), nBinsVec, xBins);
    }
    std::vector<std::string> colNames;
    for (size_t i = 0; i < dataDims.size(); ++i) {
      colNames.push_back("SRP_AXIS_" + std::to_string(i + 1));
    }
    if (hasWeights) {
      colNames.push_back("SRP_AXIS_W");
    }
    // up to 7 columns typed (more dimensions are rare)
    switch ((typed) ? colNames.size() : 0) {
      case 4:
        SetResult(node.HistoND<D, D, D, D>(histModel, colNames));
        break;
      case 5:
        SetResult(node.HistoND<D, D, D, D, D>(histModel, colNames));
        break;
      case 6:
        SetResult(node.HistoND<D, D, D, D, D, D>(histModel, colNames));
        break;
      case 7:
        SetResult(node.HistoND<D, D, D, D, D, D, D>(histModel, colNames));
        break;
      default:
        SetResult(node.HistoND(histModel, colNames));
    }
  }
  return true;
}
}  // end namespace SciRooPlot
#endif  // SRC_DATAFRAMEREQUEST_H_

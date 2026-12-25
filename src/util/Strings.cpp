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

#include "util/Strings.h"

#include "SciRooPlot/Logger.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <regex>
#include <string>
#include <utility>
#include <vector>

using std::string;
using std::vector;

namespace SciRooPlot::util
{
vector<string> split_string(const string& text, char delimiter)
{
  vector<string> fields;
  if (text.empty()) return fields;
  for (size_t start = 0;;) {
    const size_t end = text.find(delimiter, start);
    fields.push_back(text.substr(start, end - start));
    if (end == string::npos) return fields;
    start = end + 1;
  }
}

string join_strings(const vector<string>& items, const string& separator)
{
  string joined;
  for (size_t i = 0; i < items.size(); ++i) {
    joined += ((i) ? separator : "") + items[i];
  }
  return joined;
}

size_t edit_distance(const string& a, const string& b)
{
  // rows i - 2, i - 1 and i of the table of distances between the first i characters of a and the first j of b
  vector<size_t> beforePrevious(b.size() + 1), previous(b.size() + 1), current(b.size() + 1);
  for (size_t j = 0; j <= b.size(); ++j)
    previous[j] = j;
  for (size_t i = 1; i <= a.size(); ++i) {
    current[0] = i;
    for (size_t j = 1; j <= b.size(); ++j) {
      const size_t replaced = previous[j - 1] + (a[i - 1] != b[j - 1]);
      current[j] = std::min({previous[j] + 1, current[j - 1] + 1, replaced});
      if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) current[j] = std::min(current[j], beforePrevious[j - 2] + 1);
    }
    std::swap(beforePrevious, previous);
    std::swap(previous, current);
  }
  return previous[b.size()];
}

//**************************************************************************************************
/**
 * The words of a line, whatever spaces and tabs are between them (those within double quotes belong to a word).
 */
//**************************************************************************************************
vector<string> split_words(const string& line)
{
  vector<string> words;
  bool quoted{}, inWord{};
  for (char c : line) {
    if (c == '"') quoted = !quoted;
    if (!quoted && (c == ' ' || c == '\t' || c == '\r')) {
      inWord = false;
      continue;
    }
    if (!inWord) words.emplace_back();
    inWord = true;
    words.back() += c;
  }
  return words;
}

string formula_error(const string& formula, bool isCode)
{
  static const std::regex digitSeparator(R"((\d)'(?=\d))");
  const string code = std::regex_replace(formula, digitSeparator, "$1");
  string open;     // the brackets not closed yet
  char quote = 0;  // of the text or character the position is in
  for (size_t i = 0; i < code.size(); ++i) {
    const char c = code[i];
    if (quote) {
      if (c == '\\') ++i;
      if (c == quote) quote = 0;
    } else if (c == '\'' || c == '"') {
      quote = c;
    } else if (c == '/' && i + 1 < code.size() && (code[i + 1] == '/' || code[i + 1] == '*')) {
      if (!isCode) return fmt::format("/{} starts a comment", code[i + 1]);
      const bool isLine = (code[i + 1] == '/');
      i = code.find((isLine) ? "\n" : "*/", i + 2);
      if (i == string::npos && !isLine) return "a /* is not closed";
      if (i == string::npos) break;
      if (!isLine) ++i;
    } else if (c == '(' || c == '[' || c == '{') {
      open += c;
    } else if (c == ')' || c == ']' || c == '}') {
      const char partner = (c == ')') ? '(' : ((c == ']') ? '[' : '{');
      if (open.empty() || open.back() != partner) return fmt::format("a {} closes no {}", c, partner);
      open.pop_back();
    }
  }
  if (quote) return fmt::format("a {} has no partner", quote);
  return (open.empty()) ? "" : fmt::format("a {} is not closed", open.back());
}

string expression_pitfall(const string& expression)
{
  // without strings and characters, and without the types of templates (static_cast<int>(x), std::pow<2, 3>(x)): their < and commas are none
  static const std::regex literals(R"("(\\.|[^"\\])*"|'(\\.|[^'\\])*')");
  static const std::regex templates(R"(([A-Za-z_]\w*)<[\w:,\s\*&]*>\s*(?=[({:>,]))");
  string code = std::regex_replace(expression, literals, "\"\"");
  if (str_contains(code, "return") || str_contains(code, ";")) return "";  // the body of a function, not a formula
  if (code.find("::") != string::npos || code.find("_cast") != string::npos) {
    for (string previous; previous != code;) {
      previous = code;
      code = std::regex_replace(code, templates, "$1");
    }
  }
  // per level of brackets the < or > since the last && , || or comma
  vector<char> comparisons{0};
  for (size_t i = 0; i < code.size(); ++i) {
    const char c = code[i];
    const char next = (i + 1 < code.size()) ? code[i + 1] : ' ';
    if (c == '(' || c == '[' || c == '{') {
      comparisons.push_back(0);
    } else if (c == ')' || c == ']' || c == '}') {
      if (comparisons.size() > 1) comparisons.pop_back();
    } else if (c == ',') {
      if (comparisons.size() == 1) return "only what follows the comma counts (write a number with a decimal point, conditions with && between them)";
      comparisons.back() = 0;
    } else if ((c == '&' || c == '|') && next == c) {
      comparisons.back() = 0;
      ++i;
    } else if (c == '?' || c == ':') {
      comparisons.back() = 0;
    } else if ((c == '<' || c == '>') && next == c) {
      ++i;  // a shift
    } else if (c == '-' && next == '>') {
      ++i;
    } else if (c == '<' || c == '>') {
      if (comparisons.back() == c) return fmt::format("a {0} x {0} b compares the result of a {0} x (0 or 1) with b (write a {0} x && x {0} b)", c);
      comparisons.back() = c;
    }
  }
  static const std::regex loneNumber(R"((\|\||&&)\s*[-+]?\d+(\.\d*)?\s*(?=$|\)|\|\||&&))");
  std::smatch match;
  if (std::regex_search(code, match, loneNumber)) return "a number after || or && is a condition of its own, always true but for 0 (write x == 1 || x == -1)";
  // not after a factor: x*1/2 is (x*1)/2
  static const std::regex wholeNumbers(R"((^|[(+\-,<>=&|?:])\s*(\d+)\s*/\s*(\d+)(?![\w.]))");
  for (std::sregex_iterator it(code.begin(), code.end(), wholeNumbers), end; it != end; ++it) {
    const string numerator = (*it)[2].str();
    const string denominator = (*it)[3].str();
    if (numerator.size() > 9 || denominator.size() > 9) continue;
    const int64_t divisor = std::stoll(denominator);
    if (divisor && std::stoll(numerator) % divisor) return fmt::format("{0}/{1} is {2}, a division of whole numbers (write {0}./{1})", numerator, denominator, std::stoll(numerator) / divisor);
  }
  return "";
}
}  // end namespace SciRooPlot::util

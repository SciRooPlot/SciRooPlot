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

#include <algorithm>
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
}  // end namespace SciRooPlot::util

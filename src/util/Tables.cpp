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

#include "util/Tables.h"

#include "SciRooPlot/Logger.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unistd.h>
#include <utility>
#include <vector>

#include "util/Strings.h"

using std::nullopt;
using std::optional;
using std::shared_ptr;
using std::string;
using std::vector;

namespace SciRooPlot::util
{
const vector<string> kTableFileEndings = [] {
  vector<string> endings = split_string(SCIROOPLOT_TABLE_ENDINGS, ' ');
  for (auto& ending : endings)
    ending.insert(0, ".");
  return endings;
}();
bool has_table_ending(const string& name)
{
  return str_ends_with(str_lower(name), kTableFileEndings);
}

// text without the blanks around it
static string trim(const string& line, const char* blanks = " \t\r")
{
  const auto begin = line.find_first_not_of(blanks);
  if (begin == string::npos) return {};
  return line.substr(begin, line.find_last_not_of(blanks) - begin + 1);
}
// split a line into fields (delimiters within double quotes do not count)
static vector<string> split(const string& line, char delimiter)
{
  vector<string> fields(1);
  bool quoted = false;
  for (char c : line) {
    if (c == '"') quoted = !quoted;
    if (c == delimiter && !quoted) {
      fields.emplace_back();
    } else {
      fields.back() += c;
    }
  }
  return fields;
}

//**************************************************************************************************
/**
 * How ROOT's csv reader is to read a table file, checked as the data sources read it (see the header): fileName is the file read,
 * inputFileName the one named in messages (another one where fileName is a copy). A table with blanks ROOT would take for something else
 * needs a copy without them: the result is then empty, without a message, and copyDelimiter set to a space (columns aligned with several
 * blanks) or to the delimiter with blanks beside it. The names of the columns are given in columns.
 */
//**************************************************************************************************
static optional<ROOT::RDF::RCsvDS::ROptions> table_options(const string& fileName, const string& inputFileName, char& copyDelimiter, vector<string>& columns)
{
  std::error_code existsError;
  if (!std::filesystem::exists(inputFileName, existsError)) {
    logger::error("File {} does not exist{}.", inputFileName, existsError ? " or cannot be read (" + existsError.message() + ")" : "");
    return nullopt;
  }
  // first data lines (incl. header) with their line numbers, skipping blank lines and comments
  std::ifstream file(fileName);
  const int openError = errno;
  vector<std::pair<size_t, string>> lines;
  string line;
  size_t lineNumber = 0;
  size_t commentAmongRows = 0;                      // the first comment line after the header: ROOT then needs '#' as its comment character
  size_t hashInLine = 0;                            // the first line of the header or the rows with a '#' within it (a value such as a label in ROOT's latex)
  bool hasBom = false;                              // Excel's "CSV UTF-8" starts the file with a byte order mark, which ROOT makes part of the first column name
  vector<std::pair<size_t, string>> commentsAbove;  // the comment lines before the first data line, without their '#'
  while (lines.size() < 100 && std::getline(file, line)) {
    ++lineNumber;
    if (lineNumber == 1 && str_starts_with(line, "\xEF\xBB\xBF")) {
      hasBom = true;
      line.erase(0, 3);
    }
    const string content = trim(line);
    if (content.empty()) continue;
    if (content[0] == '#') {
      if (!lines.empty() && !commentAmongRows) commentAmongRows = lineNumber;
      if (lines.empty()) commentsAbove.emplace_back(lineNumber, content.substr(1));
      continue;
    }
    if (!hashInLine && content.find('#') != string::npos) hashInLine = lineNumber;
    lines.emplace_back(lineNumber, line);  // trimmed once the delimiter is known
  }
  if (lines.empty()) {
    std::error_code directoryError;
    if (!file.is_open()) {
      logger::error("Table {} cannot be read: {}.", inputFileName, std::strerror(openError));
      return nullopt;
    }
    logger::error((std::filesystem::is_directory(inputFileName, directoryError)) ? "Table {} is a folder, not a file." : "Table {} does not contain any data.", inputFileName);
    return nullopt;
  }

  // the delimiter must give the same number of fields in all lines, the one giving most fields wins. Tabs at the ends of a line are
  // blanks like spaces; where the lines of a tab-separated table have the same number of fields only with them, they delimit empty first
  // and last cells (in the header: a column without name) and are kept
  const char* const kBlanksButTabs = " \r";
  char delimiter = ',';
  size_t nFields = 1;
  bool keepEdgeTabs = false;
  for (char candidate : {',', ';', '\t', '|', ' '}) {
    // blanks beside another delimiter do not delimit (a , b)
    const auto touchesDelimiter = [&](const string& word) { return word.front() == delimiter || word.back() == delimiter; };
    const auto headerWords = split_words(lines[0].second);
    if (candidate == ' ' && nFields > 1 && std::any_of(headerWords.begin(), headerWords.end(), touchesDelimiter)) break;
    for (bool keepTabs : {false, true}) {
      if (keepTabs && candidate != '\t') break;
      auto countFields = [&](const string& text) { return split((keepTabs) ? trim(text, kBlanksButTabs) : trim(text), candidate).size(); };
      const size_t nHeaderFields = countFields(lines[0].second);
      if (nHeaderFields <= nFields) continue;
      const bool consistent = std::all_of(lines.begin() + 1, lines.end(), [&](const auto& entry) { return countFields(entry.second) == nHeaderFields; });
      if (!consistent) continue;
      delimiter = candidate;
      nFields = nHeaderFields;
      keepEdgeTabs = keepTabs;
      break;
    }
  }
  bool leadingTab = false;  // ROOT must not trim that end of the lines then
  bool trailingTab = false;
  // spaces beyond a kept tab stay a cell of their own for ROOT (it trims tabs along with spaces, or nothing): the first such line
  struct blank_beside_tab_t {
    size_t line = 0;
    bool atStart = false;
  } blankBesideTab;
  auto trimRow = [&](const string& row, size_t number) {
    if (!keepEdgeTabs) return trim(row);
    string content = trim(row, kBlanksButTabs);
    leadingTab = leadingTab || content.front() == '\t';
    trailingTab = trailingTab || content.back() == '\t';
    if (!blankBesideTab.line) {
      const string written = trim(row, "\r");
      if (content.front() == '\t' && written.front() == ' ') blankBesideTab = {number, true};
      if (content.back() == '\t' && written.back() == ' ') blankBesideTab = {number, false};
    }
    return content;
  };
  for (auto& entry : lines) {
    entry.second = trimRow(entry.second, entry.first);
  }
  // the names of the columns in a comment (# x y): the header of a table whose first row holds numbers only
  auto isNumber = [](const string& value) {
    char* end{};
    std::strtod(value.data(), &end);
    return !value.empty() && end == value.data() + value.size();
  };
  auto allNumbers = [&](const vector<string>& fields) { return std::all_of(fields.begin(), fields.end(), [&](const string& field) { return isNumber(trim(field)); }); };
  bool headerInComment = false;
  if (nFields > 1 && allNumbers(split(lines[0].second, delimiter))) {
    // from the comment line right above the rows up, as long as they have a name for each column: units may stand below the names
    std::pair<size_t, string> header;
    size_t nFitting{};
    for (auto comment = commentsAbove.rbegin(); comment != commentsAbove.rend(); ++comment) {
      auto fields = (delimiter == ' ' || delimiter == '\t') ? split_words(comment->second) : split(comment->second, delimiter);
      for (auto& field : fields)
        field = trim(field);
      const bool fits = fields.size() == nFields && std::none_of(fields.begin(), fields.end(), [&](const string& field) { return field.empty() || isNumber(field); }) &&
                        std::set<string>(fields.begin(), fields.end()).size() == nFields;
      if (!fits) break;
      header = {comment->first, join_strings(fields, string(1, delimiter))};
      ++nFitting;
    }
    headerInComment = nFitting > 0;
    if (nFitting > 1) {
      logger::warning("Table {}: {} comment lines above its values could name the columns; line {} is taken for their names ({}).", inputFileName, nFitting, header.first, header.second);
    }
    if (headerInComment) lines.insert(lines.begin(), header);
  }
  // as many words in every line as in the header, but not one blank between them everywhere: aligned columns
  if (nFields == 1 || delimiter == ' ') {
    const size_t nWords = split_words(lines[0].second).size();
    const bool sameWords = nWords > 1 && std::all_of(lines.begin(), lines.end(), [&](const auto& entry) { return split_words(entry.second).size() == nWords; });
    if (sameWords && nFields != nWords) {
      copyDelimiter = ' ';
      return nullopt;
    }
  }
  // blanks beside the delimiter (1, 2.5), which ROOT makes part of the names and values (a cell of blanks between tabs alone needs no
  // copy: it is named below)
  const auto hasBlanks = [&](const vector<string>& fields) {
    return delimiter != ' ' && std::any_of(fields.begin(), fields.end(), [&](const string& field) { return field != trim(field) && (delimiter != '\t' || !trim(field).empty()); });
  };
  const bool needsCopy = std::any_of(lines.begin(), lines.end(), [&](const auto& entry) { return hasBlanks(split(entry.second, delimiter)); });
  if (needsCopy) {
    copyDelimiter = delimiter;
    return nullopt;
  }
  auto delimiterName = [](char c) -> string {
    if (c == '\t') return "tab";
    if (c == ' ') return "space";
    return string("'") + c + "'";
  };
  auto describeMismatch = [&](char c, size_t nExpected, size_t badLine, size_t nFound) {
    return fmt::format("the header has {} fields separated by {}, but line {} has {}", nExpected, delimiterName(c), badLine, nFound);
  };
  if (nFields == 1) {
    // no consistent delimiter: report what goes wrong with the delimiter that is most frequent in the header
    char guess = ',';
    size_t maxCount = 0;
    for (char candidate : {',', ';', '\t', '|', ' '}) {
      size_t count = split(lines[0].second, candidate).size() - 1;
      if (count > maxCount) {
        maxCount = count;
        guess = candidate;
      }
    }
    if (maxCount) {
      // blanks may align the columns: the values count, not the blanks between them
      auto count = [&](const string& content) { return (guess == ' ') ? split_words(content).size() : split(content, guess).size(); };
      const size_t nExpected = count(lines[0].second);
      for (const auto& [number, content] : lines) {
        const size_t n = count(content);
        if (n == nExpected) continue;
        logger::error("Could not read table {}: {}.", inputFileName, describeMismatch(guess, nExpected, number, n));
        return nullopt;
      }
    }
  }

  // ROOT takes the type of a column from its first value: an integer makes it an integer column, so later decimals are truncated
  // (0.5 is read as 0) and inf or nan cannot be read, while numbers it does not recognise as such (1e-3, inf, nan) make it a text column.
  // Such columns are declared as floating point, from all values of the table (checked as long as the type of the column is open).
  // An integer beyond 64 bits is such a number too: ROOT takes it for an integer and then cannot read it.
  enum class column_kind_t { open,
                             integer,
                             text_like,
                             done };
  const auto columnNames = split(lines[0].second, delimiter);
  vector<column_kind_t> columnKinds(columnNames.size(), column_kind_t::open);
  vector<bool> forceDouble(columnNames.size(), false);
  vector<bool> hasEmptyCell(columnNames.size(), false);         // an integer column with an empty cell is read as floating point: ROOT stores 0 for it otherwise
  vector<bool> startsBeyondInteger(columnNames.size(), false);  // declared as text if the column holds text: ROOT takes its type from the first value
  auto isInteger = [](const string& value) {
    const size_t start = (value[0] == '+' || value[0] == '-') ? 1 : 0;
    return value.size() > start && value.find_first_not_of("0123456789", start) == string::npos;
  };
  auto fitsInteger = [](const string& value) {
    errno = 0;
    std::strtoll(value.data(), nullptr, 10);
    return errno != ERANGE;
  };
  // as ROOT: integers and numbers with a decimal point are numeric, everything else text (no regular expression: it cannot match a value of
  // 100000 characters)
  auto isDecimal = [&](const string& value) {
    return value.find('.') != string::npos && value.find_first_not_of("+-.0123456789eE") == string::npos && isNumber(value);
  };
  // a number followed by a comment ("2 # first") where ROOT takes the column type from it (the first value) or where it ends a column of
  // text-like numbers makes the column text: '#' starts a comment only on a line of its own (it is kept within values)
  struct comment_after_value_t {
    size_t line = 0;
    size_t column = 0;
    string value;
  } commentAfterValue;
  auto noteCommentAfterValue = [&](const string& value, size_t column, size_t number) {
    if (commentAfterValue.line) return;
    const size_t hash = value.find('#');
    if (hash == string::npos || hash == 0 || !std::isspace(static_cast<unsigned char>(value[hash - 1]))) return;
    const string before = trim(value.substr(0, hash));
    if (!before.empty() && isNumber(before)) commentAfterValue = {number, column, value};
  };
  // a cell of spaces only is a value for ROOT, not an empty cell: a column of numbers cannot be read with it (the first such line per column)
  vector<size_t> blankCell(columnNames.size(), 0);
  vector<bool> isText(columnNames.size(), false);
  // ROOT reads a cell of a numeric column up to the first character that belongs to no number and drops the rest without a word ("99,5" is 99,
  // "2024-05-03" is 2024), and takes anything but true for false in a column of true and false: such a column is declared as text
  struct bad_cell_t {
    size_t line = 0;
    string value;
  };
  vector<bad_cell_t> badCell(columnNames.size());
  vector<bool> isBoolean(columnNames.size(), false);
  auto isBool = [](const string& value) { return value == "true" || value == "false"; };
  // digits with at most one point need no conversion to be known as a number
  auto isPlainNumber = [](const string& value) {
    size_t nDigits = 0;
    size_t nPoints = 0;
    for (size_t i = (value[0] == '-') ? 1 : 0; i < value.size(); ++i) {
      if (value[i] >= '0' && value[i] <= '9') {
        ++nDigits;
      } else if (value[i] != '.' || ++nPoints > 1) {
        return false;
      }
    }
    return nDigits > 0;
  };
  auto unquote = [](const string& value) {
    return (value.size() > 1 && value.front() == '"' && value.back() == '"') ? value.substr(1, value.size() - 2) : value;
  };
  auto checkTypes = [&](const vector<string>& fields, size_t number) {
    for (size_t column = 0; column < std::min(fields.size(), columnKinds.size()); ++column) {
      if (!blankCell[column] && !fields[column].empty() && is_blank(fields[column])) blankCell[column] = number;
      column_kind_t& kind = columnKinds[column];
      if (kind == column_kind_t::done && (isText[column] || badCell[column].line)) continue;
      const string value = unquote(trim(fields[column]));
      if (value.empty()) {  // the type comes from the values that are there
        hasEmptyCell[column] = true;
        continue;
      }
      if (kind == column_kind_t::done) {
        if (isBoolean[column] ? !isBool(value) : !isPlainNumber(value) && !isNumber(value)) badCell[column] = {number, value};
      } else if (kind == column_kind_t::open) {
        if (isInteger(value) && fitsInteger(value)) {
          kind = column_kind_t::integer;
        } else if (isDecimal(value) || !isNumber(value)) {
          isBoolean[column] = isBool(value);
          isText[column] = !isNumber(value) && !isBoolean[column];
          if (isText[column]) noteCommentAfterValue(value, column, number);
          kind = column_kind_t::done;
        } else {
          kind = column_kind_t::text_like;
          forceDouble[column] = true;
          startsBeyondInteger[column] = isInteger(value);
        }
      } else if (kind == column_kind_t::integer) {
        if (!isInteger(value) || !fitsInteger(value)) {
          forceDouble[column] = isNumber(value);
          if (!forceDouble[column]) badCell[column] = {number, value};
          kind = column_kind_t::done;
        }
      } else if (!isNumber(value)) {  // text-like numbers: a column with real text stays text
        noteCommentAfterValue(value, column, number);
        isText[column] = true;
        forceDouble[column] = false;
        kind = column_kind_t::done;
      }
    }
  };
  for (size_t i = 1; i < lines.size(); ++i) {
    checkTypes(split(lines[i].second, delimiter), lines[i].first);
  }
  // check the remaining lines as well, ROOT's csv reader does not tolerate a varying number of fields
  while (std::getline(file, line)) {
    ++lineNumber;
    const string content = trim(line);
    if (content.empty()) continue;
    if (content[0] == '#') {  // a comment also after the lines above (ROOT then needs to know)
      if (!commentAmongRows) commentAmongRows = lineNumber;
      continue;
    }
    if (!hashInLine && content.find('#') != string::npos) hashInLine = lineNumber;
    const auto fields = split(trimRow(line, lineNumber), delimiter);
    if (fields.size() != nFields) {
      if (delimiter == ' ' && split_words(content).size() == nFields) {  // aligned, though one blank was enough in the first lines
        copyDelimiter = ' ';
        return nullopt;
      }
      logger::error("Could not read table {}: {}.", inputFileName, describeMismatch(delimiter, nFields, lineNumber, fields.size()));
      return nullopt;
    }
    if (hasBlanks(fields)) {
      copyDelimiter = delimiter;
      return nullopt;
    }
    checkTypes(fields, lineNumber);
  }
  if (commentAfterValue.line && columnKinds[commentAfterValue.column] == column_kind_t::done && !forceDouble[commentAfterValue.column]) {
    logger::warning("Table {}: line {} has a comment after a number ('{}'): column {} is read as text, since '#' starts a comment only on a line of its own.",
                    inputFileName, commentAfterValue.line, commentAfterValue.value, trim(columnNames[commentAfterValue.column]));
  }
  for (size_t column = 0; column < columnKinds.size(); ++column) {
    if (columnKinds[column] == column_kind_t::integer && hasEmptyCell[column]) forceDouble[column] = true;  // the empty cells become NaN
  }

  for (size_t column = 0; column < columnNames.size(); ++column) {
    const auto& [number, value] = badCell[column];
    if (!number || blankCell[column]) continue;
    const size_t comma = value.find(',');
    const bool decimalComma = comma != string::npos && comma > 0 && comma + 1 < value.size() && value.find(',', comma + 1) == string::npos && value.find_first_not_of("+-0123456789,") == string::npos && value.size() - comma != 4;
    logger::warning("Table {}: '{}' in column {} (line {}) is not {}: the column is read as text; {}.", inputFileName, value, trim(columnNames[column]), number,
                    (isBoolean[column]) ? "true or false" : "a number", (decimalComma) ? "use decimal points instead of decimal commas" : "correct the cell, or leave it empty for a missing value");
  }

  for (size_t column = 0; column < columnNames.size(); ++column) {
    if (!blankCell[column] || isText[column] || columnKinds[column] == column_kind_t::open) continue;
    logger::warning("Table {} has a cell of spaces in column {} (line {}), which is not read as an empty cell (a column of numbers cannot be read with it); remove the spaces.", inputFileName,
                    trim(columnNames[column]), blankCell[column]);
  }
  if (blankBesideTab.line) {
    logger::warning("Table {} has spaces {} line {}, which are not read as an empty cell (a column of numbers cannot be read with them); remove them.", inputFileName,
                    (blankBesideTab.atStart) ? "before the tab starting" : "after the tab ending", blankBesideTab.line);
  }

  // numbers with decimal commas cannot be read by ROOT (they end up as text)
  if (delimiter != ',' && lines.size() > 1) {
    for (const auto& field : split(lines[1].second, delimiter)) {
      const string value = trim(field);
      const size_t comma = value.find(',');
      if (comma != string::npos && comma + 1 < value.size() && isInteger(value.substr(0, comma)) && value.find_first_not_of("0123456789", comma + 1) == string::npos) {
        logger::warning("Table {} seems to use decimal commas (e.g. '{}'), which are not read as numbers; use decimal points instead.", inputFileName, value);
        break;
      }
    }
  }

  // ROOT always takes the first row for the header
  if (allNumbers(columnNames)) {
    logger::warning("Table {} has no header: its first row (line {}) is taken for the names of the columns; write a line with their names above it (without '#').", inputFileName, lines[0].first);
  }

  // a column is found by its name: ROOT reads the first of that name
  std::set<string> knownNames, repeatedNames;
  for (const auto& field : columnNames) {
    const string name = trim(field);
    if (!name.empty() && !knownNames.insert(name).second) repeatedNames.insert(name);
  }
  if (!allNumbers(columnNames) && !repeatedNames.empty()) {
    logger::warning("Table {} has more than one column named {}: the first of them is read; give the others another name.", inputFileName,
                    join_strings(vector<string>(repeatedNames.begin(), repeatedNames.end()), ", "));
  }

  // ROOT cuts every line at its first comment character: comment lines before the header are skipped by number instead, which keeps a '#'
  // within a value; with comment lines among the rows that cannot be read
  if (commentAmongRows && hashInLine) {
    logger::error("Could not read table {}: line {} contains a '#', which starts a comment in a table with comment lines among its rows (line {}); remove the comment lines or the '#'.",
                  inputFileName, hashInLine, commentAmongRows);
    return nullopt;
  }

  ROOT::RDF::RCsvDS::ROptions options;
  auto columnName = [&](const string& field) {
    string name = trim(field);
    if (name.size() > 1 && name.front() == '"' && name.back() == '"') name = name.substr(1, name.size() - 2);
    return name;
  };
  for (size_t column = 0; column < columnNames.size(); ++column) {
    const string name = columnName(columnNames[column]);
    columns.push_back(name);
    if (name.empty()) continue;
    if (badCell[column].line) {
      options.fColumnTypes[name] = 'T';
    } else if (forceDouble[column]) {
      options.fColumnTypes[name] = 'D';
    } else if (startsBeyondInteger[column]) {
      options.fColumnTypes[name] = 'T';
    }
  }
  options.fSkipFirstNLines = lines[0].first - 1;  // the blank and comment lines before the header (also one with the byte order mark)
  // (also where ROOT does not trim the lines: the names are those of the trimmed header)
  if (headerInComment) {
    options.fHeaders = false;
    options.fSkipFirstNLines = lines[1].first - 1;
  }
  if (headerInComment || (hasBom && lines[0].first == 1) || leadingTab || trailingTab) {
    for (const auto& field : columnNames) {
      options.fColumnNames.push_back(columnName(field));
    }
  }
  options.fDelimiter = delimiter;
  options.fLeftTrim = !leadingTab;  // as for the checks above: only the line as a whole is trimmed (ROOT takes tabs for blanks too)
  options.fRightTrim = !trailingTab;
  if (commentAmongRows) options.fComment = '#';
  options.fLinesChunkSize = 50000;
  return options;
}

//**************************************************************************************************
/**
 * A temporary file for the copy of a table: its name and what removes it once nobody holds that anymore (null: it cannot be made).
 */
//**************************************************************************************************
static std::pair<string, shared_ptr<void>> make_table_copy()
{
  std::error_code tempError;
  string copyName = (std::filesystem::temp_directory_path(tempError) / "scirooplot-table-XXXXXX").string();
  const int descriptor = (tempError) ? -1 : mkstemp(copyName.data());
  if (descriptor < 0) return {};
  close(descriptor);
  return {copyName, shared_ptr<void>(new string(copyName), [](void* name) {
            std::error_code removeError;
            std::filesystem::remove(*static_cast<string*>(name), removeError);
            delete static_cast<string*>(name);
          })};
}

//**************************************************************************************************
/**
 * A table file as ROOT's csv reader is to read it (see the header); columns aligned with several blanks or with blanks beside their
 * delimiter are written to a temporary copy with only the delimiter between the values, line by line, so that messages name the lines of
 * the table.
 */
//**************************************************************************************************
optional<table_file_t> open_table(const string& inputFileName)
{
  char copyDelimiter{};
  vector<string> columns;
  if (const auto options = table_options(inputFileName, inputFileName, copyDelimiter, columns)) return table_file_t{inputFileName, *options, columns, nullptr};
  if (!copyDelimiter) return nullopt;

  const bool isAligned = copyDelimiter == ' ';
  const string reason = (isAligned) ? "its columns are aligned with several blanks" : "it has blanks beside its delimiters";
  const auto [copyName, copy] = make_table_copy();
  if (!copy) {
    logger::error("Could not read table {}: {}, and no temporary file can be made to read them; use exactly one delimiter between the values.", inputFileName, reason);
    return nullopt;
  }
  std::ifstream input(inputFileName);
  std::ofstream output(copyName);
  for (string line; std::getline(input, line);) {
    const auto first = line.find_first_not_of(" \t\r");
    if (first != string::npos && line[first] == '#') {
      output << line << '\n';
      continue;
    }
    // (tabs at the ends of a line can delimit empty cells)
    auto fields = (isAligned) ? split_words(line) : split((copyDelimiter == '\t') ? line : trim(line), copyDelimiter);
    for (auto& field : fields) {
      field = trim(field);
    }
    output << join_strings(fields, string(1, copyDelimiter)) << '\n';
  }
  output.close();
  if (!output) {
    logger::error("Could not read table {}: {}, and the temporary copy {} cannot be written (disk full?).", inputFileName, reason, copyName);
    return nullopt;
  }
  columns.clear();
  const auto options = table_options(copyName, inputFileName, copyDelimiter, columns);
  return (options) ? optional<table_file_t>{{copyName, *options, columns, copy}} : nullopt;
}

//**************************************************************************************************
/**
 * Several tables read as one (see the header): each is checked for itself, the types of the columns are then those of all rows.
 */
//**************************************************************************************************
optional<table_file_t> open_table(const vector<string>& inputFileNames)
{
  if (inputFileNames.size() == 1) return open_table(inputFileNames.front());
  const auto [copyName, copy] = make_table_copy();
  if (!copy) {
    logger::error("Could not read table {} with those of the same name: no temporary file can be made to merge them.", inputFileNames.front());
    return nullopt;
  }
  std::ofstream output(copyName);
  optional<table_file_t> first;
  for (const auto& inputFileName : inputFileNames) {
    const auto table = open_table(inputFileName);
    if (!table) return nullopt;
    if (!first) {
      first = table;
      vector<string> names;
      for (const auto& column : table->columns)
        names.push_back((column.find(table->options.fDelimiter) != string::npos) ? "\"" + column + "\"" : column);
      output << join_strings(names, string(1, table->options.fDelimiter)) << '\n';
    } else if (table->columns != first->columns || table->options.fDelimiter != first->options.fDelimiter) {
      if (table->columns != first->columns) {
        logger::error("Cannot merge table {} with {}: its columns are {} instead of {}.", inputFileName, inputFileNames.front(), join_strings(table->columns, ", "), join_strings(first->columns, ", "));
      } else {
        logger::error("Cannot merge table {} with {}: its columns have another delimiter.", inputFileName, inputFileNames.front());
      }
      return nullopt;
    }
    std::ifstream input(table->fileName);
    string line;
    // the lines before the rows, with the names of the columns (written once)
    const int64_t nLinesAbove = table->options.fSkipFirstNLines + ((table->options.fHeaders) ? 1 : 0);
    for (int64_t number = 0; number < nLinesAbove && std::getline(input, line);)
      ++number;
    while (std::getline(input, line)) {
      const auto start = line.find_first_not_of(" \t\r");
      if (start != string::npos && line[start] != '#') output << line << '\n';
    }
  }
  output.close();
  if (!output) {
    logger::error("Could not read table {} with those of the same name: the temporary copy {} cannot be written (disk full?).", inputFileNames.front(), copyName);
    return nullopt;
  }
  char copyDelimiter{};
  vector<string> columns;
  // what is to be said of the single tables has been said
  logger::mute_scope muted;
  const auto options = table_options(copyName, copyName, copyDelimiter, columns);
  return (options) ? optional<table_file_t>{{copyName, *options, columns, copy}} : nullopt;
}
}  // end namespace SciRooPlot::util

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

#ifndef SRC_UTIL_TABLES_H_
#define SRC_UTIL_TABLES_H_

#include <ROOT/RCsvDS.hxx>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace SciRooPlot::util
{
// the endings of table files (text files of columns) among the inputs of a data source (SCIROOPLOT_TABLE_ENDINGS of CMakeLists.txt)
extern const std::vector<std::string> kTableFileEndings;
// a file name with one of these endings, in any case (data.CSV as data.csv), like ROOT files
bool has_table_ending(const std::string& name);
// how ROOT's csv reader reads a table file: the delimiter is the candidate that splits all lines (incl. header) into the same number of
// fields; lines starting with '#' are comments if the first lines contain any (one with the names of the columns right above rows of numbers is the header); columns of numbers ROOT would truncate or read as text are
// floating point. Columns aligned with several spaces or tabs, or with blanks beside their delimiter (1, 2), are read from a copy with only the
// delimiter between the values. Files with a
// varying number of fields are refused, since ROOT's csv reader cannot handle them (nullopt with an error).
struct table_file_t {
  std::string fileName;  // the file ROOT is to read
  ROOT::RDF::RCsvDS::ROptions options;
  std::vector<std::string> columns;  // their names
  std::shared_ptr<void> copy;        // removes the copy, if there is one, once nobody reads it anymore
};
std::optional<table_file_t> open_table(const std::string& inputFileName);
// the rows of several tables with the same columns and delimiter one after the other, as a temporary copy (one table: open_table)
std::optional<table_file_t> open_table(const std::vector<std::string>& inputFileNames);
}  // end namespace SciRooPlot::util

#endif  // SRC_UTIL_TABLES_H_

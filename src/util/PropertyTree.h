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

#ifndef SRC_UTIL_PROPERTYTREE_H_
#define SRC_UTIL_PROPERTYTREE_H_

#include <boost/property_tree/info_parser.hpp>
#include <boost/property_tree/ptree.hpp>
#include <boost/property_tree/stream_translator.hpp>

#include <filesystem>
#include <fstream>
#include <locale>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <type_traits>

#include "util/Paths.h"
#include "util/Strings.h"
#include "util/TypeTraits.h"

namespace SciRooPlot::util
{
// numbers are written independent of the locale (a program may set one with a decimal comma or digits grouped in thousands), as they are read
template <typename T>
void put_value(boost::property_tree::ptree& tree, const std::string& label, const T& value)
{
  if constexpr (std::is_arithmetic_v<T>) {
    tree.put(label, value, boost::property_tree::stream_translator<char, std::char_traits<char>, std::allocator<char>, T>(std::locale::classic()));
  } else {
    tree.put(label, value);
  }
}

template <typename T>
void put_in_tree(boost::property_tree::ptree& tree, const std::optional<T>& var, const std::string& label)
{
  if constexpr (is_vector<T>{})  // vectors are stored as comma separated strings
  {
    if (var) tree.put(label, vector_to_string(*var));
  } else if constexpr (std::is_enum<T>::value) {  // in case using enum types of the framework
    if (var) put_value(tree, label, static_cast<typename std::underlying_type<T>::type>(*var));
  } else {
    if (var) put_value(tree, label, *var);
  }
}

template <typename T>
void read_from_tree(const boost::property_tree::ptree& tree, std::optional<T>& var, const std::string& label)
{
  auto value = tree.get_optional<std::string>(label);
  if (!value) return;
  // every value is parsed as a whole (via string_to_type, which also reads the inf and nan the writer puts out): a bad value throws naming its key
  try {
    if constexpr (is_vector<T>{}) {  // vectors are stored as comma separated strings
      var = string_to_vector<typename T::value_type>(*value);
    } else if constexpr (std::is_enum<T>::value) {  // in case using enum types of the framework
      var = static_cast<T>(string_to_type<typename std::underlying_type<T>::type>(*value));
    } else if constexpr (std::is_same_v<T, std::string>) {
      var = *value;
    } else if constexpr (std::is_same_v<T, char>) {  // an axis name
      if (value->size() != 1) logger::throw_invalid_argument("Cannot parse '{}' as a single character.", *value);
      var = value->front();
    } else {
      var = string_to_type<T>(*value);
    }
  } catch (const std::exception& e) {
    logger::throw_invalid_argument("Bad value '{}' of {}: {}", *value, label, without_final_period(e.what()));  // the callers end the message
  }
}

// writes the tree to a temporary file beside the file and renames it, so an interrupted write cannot leave a truncated file behind
// (throws if it fails, leaving no temporary file)
inline void write_info_file(const std::string& file, const boost::property_tree::ptree& tree)
{
  const std::string tmpFile = temporary_file(file);
  try {
    std::ostringstream text;
    boost::property_tree::write_info(text, tree);
    std::ofstream out(tmpFile);
    if (!out) throw std::runtime_error("the file cannot be created");
    out << text.str();
    out.close();  // the end of the text is written here: a full disk or quota shows only now
    if (!out) throw std::runtime_error("the file cannot be written completely (is the disk or quota full?)");
    std::filesystem::rename(tmpFile, written_file(file));
  } catch (const std::exception&) {
    std::error_code ec;
    std::filesystem::remove(tmpFile, ec);
    throw;
  }
}

template <typename T>
std::optional<T> get_from_tree(const boost::property_tree::ptree& tree, const std::string& label)
{
  std::optional<T> var;
  read_from_tree(tree, var, label);
  return var;
}

}  // end namespace SciRooPlot::util
#endif  // SRC_UTIL_PROPERTYTREE_H_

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

#ifndef SRC_UTIL_STRINGS_H_
#define SRC_UTIL_STRINGS_H_

#include "SciRooPlot/Logger.h"

#include <fmt/format.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <vector>

#include "util/TypeTraits.h"

namespace SciRooPlot::util
{
// the fields between the delimiters, empty ones included (",a,,b," gives "", a, "", b, ""); an empty string has none
std::vector<std::string> split_string(const std::string& text, char delimiter);
std::vector<std::string> split_words(const std::string& line);  // at any spaces and tabs between them (not within double quotes)
std::string join_strings(const std::vector<std::string>& items, const std::string& separator);
// the number of single characters to insert, delete or replace, or neighbours to swap, that turn one string into the other (optimal string
// alignment distance): how far a mistyped name is from the meant one
size_t edit_distance(const std::string& a, const std::string& b);

// what is written in a C++ expression as in mathematics but means something else, with the way to write it ("" for none): a < x < b
// compares the true or false of a < x with b, a comma drops what stands before it, 1/2 is 0, a number after || or && is a condition of its own
std::string expression_pitfall(const std::string& expression);

// what makes a formula one that ROOT must not see, since it crashes or never returns compiling it: brackets that do not match, a quotation
// mark without its partner, a comment (one that ends is fine in C++ code); empty if there is nothing of that kind
std::string formula_error(const std::string& formula, bool isCode = false);

// a count with its noun: 1 file, 2 files (2 passes with suffix "es")
inline std::string plural(size_t n, const std::string& word, const std::string& suffix = "s")
{
  return fmt::format("{} {}{}", n, word, (n == 1) ? "" : suffix);
}

// the text as a json string, in quotes; the colour codes of terminal output are left out, a byte that is not part of UTF-8 (a title in
// Latin-1) is taken as the Latin-1 character it is
inline std::string json_string(std::string_view text)
{
  std::string quoted = "\"";
  // the length of the UTF-8 sequence starting at i, 0 if there is none
  auto sequence = [&text](size_t i) -> size_t {
    const auto lead = static_cast<unsigned char>(text[i]);
    size_t length = 0;
    if (lead >= 0xc2 && lead <= 0xdf) length = 2;
    if (lead >= 0xe0 && lead <= 0xef) length = 3;
    if (lead >= 0xf0 && lead <= 0xf4) length = 4;
    if (length == 0 || i + length > text.size()) return 0;
    // no overlong form, no surrogate, nothing beyond U+10FFFF: the second byte decides
    const auto second = static_cast<unsigned char>(text[i + 1]);
    if ((lead == 0xe0 && second < 0xa0) || (lead == 0xed && second > 0x9f) || (lead == 0xf0 && second < 0x90) || (lead == 0xf4 && second > 0x8f)) return 0;
    for (size_t k = 1; k < length; ++k) {
      if ((static_cast<unsigned char>(text[i + k]) & 0xc0) != 0x80) return 0;
    }
    return length;
  };
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (static_cast<unsigned char>(c) >= 0x80) {
      const size_t length = sequence(i);
      if (length) {
        quoted += text.substr(i, length);
        i += length - 1;
      } else {
        quoted += fmt::format("\\u{:04x}", static_cast<unsigned char>(c));
      }
    } else if (c == '\033') {
      while (i < text.size() && text[i] != 'm')
        ++i;
    } else if (c == '"' || c == '\\') {
      quoted += '\\';
      quoted += c;
    } else if (c == '\n') {
      quoted += "\\n";
    } else if (static_cast<unsigned char>(c) < 0x20) {
      quoted += fmt::format("\\u{:04x}", static_cast<int>(c));
    } else {
      quoted += c;
    }
  }
  return quoted + '"';
}

// the text in lower case (ASCII letters only)
inline std::string str_lower(std::string text)
{
  std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return text;
}

// empty or only whitespace
inline bool is_blank(std::string_view str)
{
  return str.find_first_not_of(" \t\n\r") == std::string_view::npos;
}
// a name usable in expressions: letters, digits and _, not starting with a digit
inline bool is_identifier(std::string_view str)
{
  return !str.empty() && !std::isdigit(static_cast<unsigned char>(str[0])) && std::all_of(str.begin(), str.end(), [](unsigned char c) { return std::isalnum(c) || c == '_'; });
}
// a text as the name of a plot, with _ for each character such a name cannot hold
inline std::string as_plot_name(std::string text)
{
  std::replace_if(text.begin(), text.end(), [](unsigned char c) { return !std::isalnum(c) && c != '_' && c != '-'; }, '_');
  return text;
}
inline bool str_contains(std::string_view str, std::string_view substr)
{
  return str.find(substr) != std::string_view::npos;
}

inline bool str_contains(const std::string& str, const std::vector<std::string>& substrs)
{
  return std::any_of(substrs.begin(), substrs.end(),
                     [&](const std::string& substr) { return str_contains(str, substr); });
}

inline std::string str_upper(std::string str)
{
  std::transform(str.begin(), str.end(), str.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  return str;
}

inline bool str_starts_with(std::string_view str, std::string_view prefix)
{
  return str.size() >= prefix.size() && str.compare(0, prefix.size(), prefix) == 0;
}

inline bool str_starts_with(const std::string& str, const std::vector<std::string>& prefixes)
{
  return std::any_of(prefixes.begin(), prefixes.end(),
                     [&](const std::string& prefix) { return str_starts_with(str, prefix); });
}

inline bool str_ends_with(std::string_view str, std::string_view suffix)
{
  return str.size() >= suffix.size() && str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0;
}

inline bool str_ends_with(const std::string& str, const std::vector<std::string>& suffixes)
{
  return std::any_of(suffixes.begin(), suffixes.end(),
                     [&](const std::string& suffix) { return str_ends_with(str, suffix); });
}

template <typename T>
inline std::string number_to_string(const T& value)
{
  if constexpr (std::is_floating_point_v<T>) {
    return fmt::format("{}", value);
  } else if constexpr (std::is_arithmetic_v<T>) {
    return std::to_string(value);
  } else {  // a class with a stream operator (e.g. color_t)
    std::ostringstream stream;
    stream << value;
    return stream.str();
  }
}

template <typename... Ts>
std::string tuple_to_string(const std::tuple<Ts...>& items)
{
  std::string itemString;
  std::apply([&](auto&&... item) { ((itemString += number_to_string(item) + ","), ...); }, items);
  itemString.pop_back();
  return itemString;
}

template <typename T>
std::string vector_to_string(const std::vector<T>& items)
{
  std::string itemString;
  for (const auto& item : items) {
    if constexpr (is_tuple<T>::value) {
      itemString += tuple_to_string(item);
      if (&item != &items.back()) itemString += ";";
    } else {
      if constexpr (std::is_same_v<std::string, T>) {
        // the list separator and the escape character are escaped within the items (e.g. a '$' in a filter expression)
        for (const char c : item) {
          if (c == '$' || c == '\\') itemString += '\\';
          itemString += c;
        }
        if (&item != &items.back()) itemString += "$";
        if (items.size() == 1 && item.empty()) itemString = "\\";  // one empty item: an escape of nothing (an empty string is no item)
      } else {
        itemString += number_to_string(item);
        if (&item != &items.back()) itemString += ",";
      }
    }
  }
  return itemString;
}

// a message without its final period, for messages that end it themselves
inline std::string without_final_period(std::string message)
{
  if (!message.empty() && message.back() == '.') message.pop_back();
  return message;
}

template <typename T>
T string_to_type(const std::string& str)
{
  if constexpr (std::is_floating_point_v<T>) {
    std::istringstream stream(str);
    stream.imbue(std::locale::classic());  // independent of the locale (a Python program may set one)
    T value{};
    // the whole string must be the number ("0,15" or "2.5abc" are no numbers, not their prefix)
    if (!(stream >> value) || !(stream >> std::ws).eof()) {
      // the words number_to_string writes for infinity and NaN, which the stream does not read
      if (str == "inf" || str == "+inf") return std::numeric_limits<T>::infinity();
      if (str == "-inf") return -std::numeric_limits<T>::infinity();
      if (str == "nan" || str == "-nan") return std::numeric_limits<T>::quiet_NaN();
      logger::throw_invalid_argument("Cannot parse '{}' as a number.", str);
    }
    return value;
  } else if constexpr (!std::is_arithmetic_v<T>) {  // a class with a stream operator (e.g. color_t)
    std::istringstream stream(str);
    T value{};
    if (!(stream >> value) || !(stream >> std::ws).eof()) {
      logger::throw_invalid_argument("Cannot parse '{}'.", str);
    }
    return value;
  } else if constexpr (std::is_same_v<T, bool>) {
    if (str == "true" || str == "1") return true;
    if (str == "false" || str == "0") return false;
    logger::throw_invalid_argument("Cannot parse '{}' as true or false.", str);
  } else {
    static_assert(sizeof(T) < sizeof(int64_t), "string_to_type: integer type too wide for this parser");
    size_t parsedLength{};
    int64_t parsed{};
    try {
      parsed = std::stoll(str, &parsedLength);
    } catch (const std::exception&) {
      parsedLength = 0;
    }
    if (parsedLength == 0 || parsedLength != str.size()) logger::throw_invalid_argument("Cannot parse '{}' as an integer.", str);
    if (parsed < static_cast<int64_t>(std::numeric_limits<T>::min()) ||
        parsed > static_cast<int64_t>(std::numeric_limits<T>::max())) {
      logger::throw_out_of_range("Value {} is out of range for this field.", str);
    }
    return static_cast<T>(parsed);
  }
}

template <typename Tuple>
Tuple string_to_tuple(const std::string& itemString)
{
  std::array<std::string, std::tuple_size_v<Tuple>> numbers;
  std::string curItemStr;
  std::istringstream stream(itemString);
  size_t i = 0;
  while (i < numbers.size() && std::getline(stream, curItemStr, ',')) {
    numbers[i] = curItemStr;
    ++i;
  }
  if (i != numbers.size()) {
    logger::throw_invalid_argument("Expected {} comma-separated values but found {} in '{}'.", numbers.size(), i, itemString);
  }
  Tuple items;
  i = 0;
  std::apply([&](auto&... item) { ((item = string_to_type<std::decay_t<decltype(item)>>(numbers[i++])), ...); }, items);
  return items;
}

template <typename T>
std::vector<T> string_to_vector(std::string itemString)
{
  // safety in case user put some blank spaces between numbers
  if constexpr (!std::is_same_v<T, std::string>) {
    itemString.erase(
      std::remove_if(itemString.begin(), itemString.end(),
                     [](unsigned char c) { return std::isspace(c); }),
      itemString.end());
  }
  std::vector<T> items;

  std::string curItemStr;
  std::istringstream stream(itemString);
  if constexpr (std::is_same_v<T, std::string>) {
    if (!itemString.empty()) {
      bool escaped = false;
      for (const char c : itemString) {
        if (escaped) {
          curItemStr += c;
          escaped = false;
        } else if (c == '\\') {
          escaped = true;
        } else if (c == '$') {
          items.push_back(curItemStr);
          curItemStr.clear();
        } else {
          curItemStr += c;
        }
      }
      items.push_back(curItemStr);
    }
  } else if constexpr (is_tuple<T>::value) {
    while (std::getline(stream, curItemStr, ';')) {
      items.push_back(string_to_tuple<T>(curItemStr));
    }
  } else {
    while (std::getline(stream, curItemStr, ',')) {
      items.push_back(string_to_type<T>(curItemStr));
    }
  }
  return items;
}

}  // end namespace SciRooPlot::util
#endif  // SRC_UTIL_STRINGS_H_

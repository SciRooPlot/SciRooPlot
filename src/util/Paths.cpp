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

#include "util/Paths.h"

#include "SciRooPlot/Logger.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "util/Strings.h"

using std::array;
using std::string;
using std::vector;

namespace SciRooPlot::util
{
vector<string> split_input_path(const string& input)
{
  const string lower = str_lower(input);  // the ending in any case (file.ROOT:folder)
  if (is_remote(input)) {
    // a remote file may carry a query (file.root?authz=...): the folder follows after it
    for (size_t pos = lower.find(".root"); pos != string::npos; pos = lower.find(".root", pos + 1)) {
      size_t end = pos + 5;
      if (end < input.size() && input[end] == '?') end = input.find(':', end);
      if (end == string::npos || end == input.size()) return {input};
      if (input[end] == ':') return {input.substr(0, end), input.substr(end + 1)};
    }
    return {input};
  }
  const size_t first = lower.find(".root:");
  if (first == string::npos) return {input};
  std::error_code ec;
  for (size_t pos = first; pos != string::npos; pos = lower.find(".root:", pos + 1)) {
    if (std::filesystem::is_regular_file(input.substr(0, pos + 5), ec)) return {input.substr(0, pos + 5), input.substr(pos + 6)};
  }
  if (std::filesystem::exists(input, ec)) return {input};
  return {input.substr(0, first + 5), input.substr(first + 6)};
}

// expands a leading ~ and environment variables ($VAR, ${VAR}) like bash; wildcards are matched where the paths are used
// nullopt if a variable is not set (reported here, or only named in unsetVariable where the logger cannot be used yet)
std::optional<string> expand_path(const string& path, string* unsetVariable)
{
  string expandedPath;
  size_t pos = 0;
  if (path == "~" || str_starts_with(path, "~/")) {
    if (const char* home = std::getenv("HOME")) {
      expandedPath = home;
      pos = 1;
    }
  }
  while (pos < path.size()) {
    const size_t dollar = path.find('$', pos);
    expandedPath += path.substr(pos, dollar - pos);
    if (dollar == string::npos) break;
    size_t nameStart = dollar + 1;
    size_t nameEnd = nameStart;
    size_t next = 0;
    if (nameStart < path.size() && path[nameStart] == '{') {
      nameEnd = path.find('}', ++nameStart);
      if (nameEnd == string::npos) nameEnd = nameStart;  // unterminated: kept as it is
      next = nameEnd + 1;
    } else if (nameStart < path.size() && (std::isalpha(static_cast<unsigned char>(path[nameStart])) || path[nameStart] == '_')) {
      while (nameEnd < path.size() && (std::isalnum(static_cast<unsigned char>(path[nameEnd])) || path[nameEnd] == '_'))
        ++nameEnd;
      next = nameEnd;
    }
    if (nameEnd == nameStart) {
      // no variable name: the $ is part of the path
      expandedPath += '$';
      pos = dollar + 1;
      continue;
    }
    const string name = path.substr(nameStart, nameEnd - nameStart);
    const char* value = std::getenv(name.data());
    if (!value) {
      if (unsetVariable) {
        *unsetVariable = name;
      } else {
        logger::error("Environment variable {} used in path {} is not set.", name, path);
      }
      return std::nullopt;
    }
    expandedPath += value;
    pos = next;
  }
  return expandedPath;
}
bool make_cache_folder(const string& folder, std::error_code& ec)
{
  std::filesystem::create_directories(folder, ec);
  if (ec) return false;
  const auto tag = std::filesystem::path(folder) / "CACHEDIR.TAG";
  if (!std::filesystem::exists(tag, ec) && !ec) {
    std::ofstream out(tag);
    out << "Signature: 8a477f597d28d172789f06886806bc55\n# This file is a cache directory tag created by SciRooPlot (srp cache).\n";
  }
  return !ec;
}

string written_file(const string& file, bool warn)
{
  namespace fs = std::filesystem;
  std::error_code ec;
  fs::path path = file;
  for (int32_t nLinks = 0; fs::is_symlink(path, ec); ++nLinks) {
    if (nLinks == 40) {  // the limit of the system (ELOOP)
      if (warn) logger::warning("{} is a symbolic link in a loop: it is replaced by the file written.", file);
      return file;
    }
    const fs::path target = fs::read_symlink(path, ec);
    if (ec) return file;
    path = (target.is_absolute()) ? target : path.parent_path() / target;  // a relative target from the folder of the link
  }
  return path.string();
}
bool is_complete_file(const string& file)
{
  static const std::map<string, string> ends{{".pdf", "%%EOF"}, {".eps", "%%EOF"}, {".ps", "%%EOF"}, {".svg", "</svg>"}, {".png", "IEND\xAE\x42\x60\x82"}, {".gif", ";"}, {".html", "</html>"}, {".xml", "</root>"}, {".json", "\n}"}, {".C", "}"}};
  const string extension = std::filesystem::path(file).extension().string();
  const auto end = ends.find(extension);
  const bool isRootFile = extension == ".root";
  if (end == ends.end() && !isRootFile) return true;
  std::ifstream stream(file, std::ios::binary | std::ios::ate);
  constexpr std::streamoff kTail{64};  // the end with line ends after it
  const std::streamoff size = stream.tellg();
  if (size <= 0) return false;
  if (isRootFile) {
    // its header (big endian): "root", the version (from 1000000 on with positions of 8 bytes), where the records begin and end,
    // and where the list of its free parts is, which ROOT writes last (0 if it could not)
    array<unsigned char, 28> header{};
    stream.seekg(0);
    if (!stream.read(reinterpret_cast<char*>(header.data()), header.size())) return false;
    const auto number = [&](size_t first, size_t nBytes) {
      uint64_t value{};
      for (size_t i = first; i < first + nBytes; ++i)
        value = value * 256 + header[i];
      return value;
    };
    constexpr uint64_t kLargeFile{1000000};
    const size_t nBytes = (number(4, 4) < kLargeFile) ? 4 : 8;
    return number(12, nBytes) <= static_cast<uint64_t>(size) && number(12 + nBytes, nBytes) != 0;
  }
  stream.seekg(std::max<std::streamoff>(size - kTail, 0));
  string tail{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
  tail.erase(tail.find_last_not_of(" \r\n") + 1);
  return str_ends_with(tail, end->second);
}

bool write_file(const string& file, const string& text)
{
  const string tmpFile = temporary_file(file);
  std::ofstream out(tmpFile);
  out << text;
  out.close();
  std::error_code ec;
  if (out && replace_file(tmpFile, file, ec)) return true;
  std::filesystem::remove(tmpFile, ec);
  return false;
}

}  // end namespace SciRooPlot::util

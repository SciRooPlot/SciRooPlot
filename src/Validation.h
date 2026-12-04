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

#ifndef SRC_VALIDATION_H_
#define SRC_VALIDATION_H_

#include <algorithm>
#include <optional>
#include <regex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace SciRooPlot
{
// output modes of GeneratePlots, explained by srp help; a + joins the plots into one file: pdf+ a pdf, root+ a ROOT file, gif+ an
// animation (also gif+<centiseconds between frames>[++[<repeats>]])
inline const std::vector<std::string>& plot_modes()
{
  static const std::vector<std::string> modes{"show", "spread", "print", "data", "macro", "pdf", "pdf+", "eps", "ps", "svg", "png", "jpg", "gif", "gif+", "html", "json", "xml", "root", "root+"};
  return modes;
}

// the modes writing one file per plot (they can be given together: pdf,png)
inline const std::vector<std::string>& file_per_plot_modes()
{
  static const std::vector<std::string> modes{"pdf", "eps", "ps", "svg", "png", "jpg", "gif", "html", "json", "xml", "root"};
  return modes;
}

// the modes of a list separated by commas (pdf,png): each must write one file per plot and be given once; empty if the list is not valid
inline std::vector<std::string> combined_plot_modes(const std::string& mode)
{
  const auto& fileModes = file_per_plot_modes();
  std::vector<std::string> modes;
  size_t start = 0;
  while (start <= mode.size()) {
    const size_t end = std::min(mode.find(',', start), mode.size());
    const std::string part = mode.substr(start, end - start);
    if (std::find(fileModes.begin(), fileModes.end(), part) == fileModes.end() || std::find(modes.begin(), modes.end(), part) != modes.end()) return {};
    modes.push_back(part);
    start = end + 1;
  }
  return (modes.size() > 1) ? modes : std::vector<std::string>{};
}

inline bool is_valid_plot_mode(const std::string& mode)
{
  if (std::find(plot_modes().begin(), plot_modes().end(), mode) != plot_modes().end()) return true;
  if (mode.find(',') != std::string::npos) return !combined_plot_modes(mode).empty();
  // an animation: gif+<centiseconds>, played once, or with ++ looping endlessly, with ++<repeats> that many times (gif+: 50 centiseconds)
  // (ROOT keeps both numbers in 16 bits: up to four digits each)
  static const std::regex gifMode(R"(gif\+\d{1,4}(\+\+\d{0,4})?)");
  return std::regex_match(mode, gifMode);
}

// what is wrong with a mode that is_valid_plot_mode refuses
inline std::string invalid_plot_mode_message(const std::string& mode)
{
  if (mode.find(',') != std::string::npos) {
    return "Invalid plot modes '" + mode + "': modes given together must each write one file per plot (pdf, eps, ps, svg, png, jpg, gif, html, json, xml, root) and be named once.";
  }
  return "Invalid plot mode '" + mode + "' (srp help lists the modes).";
}

// one mode of GeneratePlots (a valid one, not several given together), parsed once
struct plot_mode_t {
  enum kind_t { show,
                spread,
                print,
                data,
                macro,
                pdf,
                pdf_joined,
                eps,
                ps,
                svg,
                png,
                jpg,
                gif,
                gif_joined,
                html,
                json,
                xml,
                root,
                root_joined };
  std::string name;  // as given (gif+20++3 with its timing)
  kind_t kind{pdf};
  // gif+[<centiseconds>[++[<repeats>]]]: how long a frame is shown, whether the animation is played more than once, how often ("" endlessly)
  std::string gifDelay{"50"};
  bool gifLoops{};
  std::string gifRepeats;

  explicit plot_mode_t(const std::string& mode) : name(mode)
  {
    static const std::vector<std::pair<std::string, kind_t>> kinds{
      {"show", show}, {"spread", spread}, {"print", print}, {"data", data}, {"macro", macro}, {"pdf", pdf}, {"pdf+", pdf_joined}, {"eps", eps}, {"ps", ps}, {"svg", svg}, {"png", png}, {"jpg", jpg}, {"gif", gif}, {"html", html}, {"json", json}, {"xml", xml}, {"root", root}, {"root+", root_joined}};
    for (const auto& [modeName, modeKind] : kinds) {
      if (modeName != mode) continue;
      kind = modeKind;
      return;
    }
    kind = gif_joined;  // gif+<centiseconds>[++[<repeats>]]
    const size_t loopPos = mode.find("++");
    if (mode.size() > 4) gifDelay = mode.substr(4, (loopPos == std::string::npos) ? std::string::npos : loopPos - 4);
    gifLoops = (loopPos != std::string::npos);
    if (gifLoops) gifRepeats = mode.substr(loopPos + 2);
  }
  bool operator==(kind_t other) const { return kind == other; }
  bool operator!=(kind_t other) const { return kind != other; }
  bool IsInteractive() const { return kind == show || kind == spread; }  // the plots are shown in windows
  bool NeedsDisplay() const { return IsInteractive() || kind == macro; }
  bool IsBitmap() const { return kind == png || kind == jpg || kind == gif || kind == gif_joined; }
  bool IsPdf() const { return kind == pdf || kind == pdf_joined; }
};

// returns the first illegal character (for non-ASCII characters the complete UTF-8 sequence, so it can be printed)
inline std::optional<std::string> find_illegal_name_char(const std::string& name, bool allowSlash = false)
{
  static constexpr std::string_view kAllowedChars =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-/";
  const std::string_view allowed =
    allowSlash ? kAllowedChars : kAllowedChars.substr(0, kAllowedChars.size() - 1);
  const auto pos = name.find_first_not_of(allowed);
  if (pos == std::string::npos) return std::nullopt;
  size_t length = 1;
  while (static_cast<unsigned char>(name[pos]) >= 0x80 && pos + length < name.size() && (static_cast<unsigned char>(name[pos + length]) & 0xC0) == 0x80) {
    ++length;  // continuation bytes of a multi-byte UTF-8 character
  }
  return name.substr(pos, length);
}
}  // end namespace SciRooPlot
#endif  // SRC_VALIDATION_H_

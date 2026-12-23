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

#ifndef INCLUDE_SCIROOPLOT_LOGGER_H_
#define INCLUDE_SCIROOPLOT_LOGGER_H_

#include <fmt/core.h>
#include <fmt/format.h>

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(__clang__) || defined(__GNUC__)
#include <cxxabi.h>
#endif

namespace SciRooPlot
{
namespace logger
{
namespace detail
{
// the levels of `srp verbosity` (or SCIROOPLOT_VERBOSITY for one process) and the modes of `srp color`, read from the user settings by
// the library; hints are what a plot shows at a glance (a box on the data, labels running into each other): for whoever cannot look
enum level : int {
  silent,
  error,
  warning,
  info,
  log,
  hint,
  debug,
};
enum color_mode : int {
  bright,
  dark,
  off,
};
int verbosity();
int color();
}  // end namespace detail

enum class Color {
  Black,
  Red,
  Green,
  Yellow,
  Blue,
  Magenta,
  Cyan,
  White
};

inline std::string_view begin_color(Color c)
{
  if (detail::color() == detail::color_mode::off) {
    return "";
  }
  bool bright = detail::color() == detail::color_mode::bright;
  switch (c) {
    case Color::Black:
      return bright ? "\033[90m" : "\033[38;5;16m";
    case Color::Red:
      return bright ? "\033[91m" : "\033[38;5;160m";
    case Color::Green:
      return bright ? "\033[92m" : "\033[38;5;28m";
    case Color::Yellow:
      return bright ? "\033[93m" : "\033[38;5;136m";
    case Color::Blue:
      return bright ? "\033[94m" : "\033[38;5;25m";
    case Color::Magenta:
      return bright ? "\033[95m" : "\033[38;5;125m";
    case Color::Cyan:
      return bright ? "\033[96m" : "\033[38;5;30m";
    case Color::White:
      return bright ? "\033[97m" : "\033[37m";
    default:
      return "";
  }
}

inline std::string_view end_color()
{
  if (detail::color() == detail::color_mode::off) {
    return "";
  }
  return "\033[0m";
}

namespace detail
{
// the plot the lines printed now belong to (Plot::Label, empty for none), and the plot of the last line printed
inline std::string& plot_context()
{
  static std::string label;
  return label;
}
inline std::string& printed_context()
{
  static std::string label;
  return label;
}
// before a line: a header naming its plot when the line before belonged to another plot or to none; the lines of the other stream
// printed so far go out first, so that a log of both (2>&1) keeps their order
inline void announce_plot(std::FILE* stream, std::string_view tag)
{
  std::fflush((stream == stdout) ? stderr : stdout);
  if (plot_context() != printed_context() && !plot_context().empty()) fmt::print(stream, "{}{}:\n", tag, plot_context());
  printed_context() = plot_context();
}
// after the tag of a line about a plot (below the header naming it): a dash, so that the line reads as belonging to it
inline std::string_view under_plot() { return (plot_context().empty()) ? "" : " - "; }
}  // end namespace detail

// while it exists, the lines printed belong to this plot (an empty label: to none)
class plot_scope
{
 public:
  explicit plot_scope(std::string label) : mOuter(std::exchange(detail::plot_context(), std::move(label))) {}
  ~plot_scope() { detail::plot_context() = std::move(mOuter); }
  plot_scope(const plot_scope&) = delete;
  plot_scope& operator=(const plot_scope&) = delete;

 private:
  std::string mOuter;
};

// output the user asked for (command output, listings, settings) is always shown: the verbosity applies to the log messages below
template <typename... Args>
inline void print(std::string_view fmt_str, Args&&... args)
{
  detail::announce_plot(stdout, "       | ");
  fmt::print("       | {}", detail::under_plot());
  fmt::print(fmt::runtime(fmt_str), std::forward<Args>(args)...);
  fmt::print("\n");
}

template <typename... Args>
inline void print_inline(std::string_view fmt_str, Args&&... args)
{
  fmt::print(fmt::runtime(fmt_str), std::forward<Args>(args)...);
}

inline void print_separator()
{
  logger::print("{:-<60}", "-");
}

// while set, infos, hints and warnings are not printed (e.g. while a plot is painted a second time: the first paint gave them already)
inline bool& muted()
{
  static bool isMuted{};
  return isMuted;
}

// the warnings given for a plot in its window, so that painting it again there (on another scale) gives only new ones: while it
// is in use the warnings are recorded, and with givesNew those not recorded yet are printed though the messages are muted
struct warning_memory_t {
  std::set<std::string> texts{};
  bool givesNew{};
};
// set while the warnings of a plot in a window are remembered
inline warning_memory_t*& warning_memory()
{
  static warning_memory_t* memory{};
  return memory;
}

// the errors given while something is done a first time, so that doing it again gives only new ones (a plot painted twice, a run in
// several modes): recorded, then muted. A memory set up while another one is in use (outer) lets pass only what that one does
struct error_memory_t {
  std::set<std::string> texts{};
  bool muteRecorded{};
  error_memory_t* outer{};
  // whether an error with this text is printed
  bool Pass(const std::string& text)
  {
    if (outer && !outer->Pass(text)) return false;
    return (muteRecorded) ? !texts.count(text) : (texts.insert(text), true);
  }
};
// set while errors are remembered
inline error_memory_t*& error_memory()
{
  static error_memory_t* memory{};
  return memory;
}

namespace detail
{
// the answer to a double-click or key in a window: an info line, shown at any verbosity (it was asked for)
template <typename... Args>
inline void answer(std::string_view fmt_str, Args&&... args)
{
  detail::announce_plot(stdout, "[ INFO ] ");
  fmt::print("[ INFO ] {}", detail::under_plot());
  fmt::print(fmt::runtime(fmt_str), std::forward<Args>(args)...);
  fmt::print("\n");
}
}  // end namespace detail

template <typename... Args>
inline void info(std::string_view fmt_str, Args&&... args)
{
  if (!muted() && detail::verbosity() >= detail::level::info) {
    detail::announce_plot(stdout, "[ INFO ] ");
    fmt::print("[ INFO ] {}", detail::under_plot());
    fmt::print(fmt::runtime(fmt_str), std::forward<Args>(args)...);
    fmt::print("\n");
  }
}

template <typename... Args>
inline void log(std::string_view fmt_str, Args&&... args)
{
  if (detail::verbosity() >= detail::level::log) {
    detail::announce_plot(stdout, fmt::format("{}[ LOG  ]{} ", begin_color(Color::Green), end_color()));
    fmt::print("{}[ LOG  ]{} {}", begin_color(Color::Green), end_color(), detail::under_plot());
    fmt::print(fmt::runtime(fmt_str), std::forward<Args>(args)...);
    fmt::print("\n");
  }
}

template <typename... Args>
inline void debug(std::string_view fmt_str, Args&&... args)
{
  if (detail::verbosity() >= detail::level::debug) {
    detail::announce_plot(stderr, fmt::format("{}[ DEBU ]{} ", begin_color(Color::Cyan), end_color()));
    fmt::print(stderr, "{}[ DEBU ]{} {}", begin_color(Color::Cyan), end_color(), detail::under_plot());
    fmt::print(stderr, fmt::runtime(fmt_str), std::forward<Args>(args)...);
    fmt::print(stderr, "\n");
  }
}

// what a hint is about: its id (printed after it, for Pad::AcceptHint) and the pad it is about (0 for the plot as a whole or unknown)
struct hint_id_t {
  std::string_view id;
  int pad{};
};
namespace detail
{
// the hints accepted for the plot painted now, by pad (pad 0: for all pads)
inline std::map<int, std::set<std::string, std::less<>>>& accepted_hints()
{
  static std::map<int, std::set<std::string, std::less<>>> accepted;
  return accepted;
}
inline bool is_accepted(const hint_id_t& about)
{
  for (const int pad : {0, about.pad}) {
    const auto it = accepted_hints().find(pad);
    if (it != accepted_hints().end() && it->second.count(about.id)) return true;
  }
  return false;
}
// a message kept for the run report (SCIROOPLOT_REPORT): its level, its hint id and pad (hints), its text and the plot it belongs to
struct reported_message_t {
  std::string level;
  std::string id;
  int pad{};
  std::string text;
  std::string plot;
};
// where the messages of a run go while a run report is written (none otherwise)
inline std::vector<reported_message_t>*& reported_messages()
{
  static std::vector<reported_message_t>* messages{};
  return messages;
}
// whether hints are worked out: printed from verbosity hint on, or kept for the run report whatever the verbosity
inline bool hints_wanted() { return verbosity() >= level::hint || reported_messages(); }
inline void report(std::string_view level, const hint_id_t& about, std::string text)
{
  if (reported_messages()) reported_messages()->push_back({std::string(level), std::string(about.id), about.pad, std::move(text), plot_context()});
}
// the hints given since the last reset, and the plots they belong to
struct hint_count_t {
  size_t hints{};
  std::set<std::string> plots{};
};
inline hint_count_t& hint_count()
{
  static hint_count_t count;
  return count;
}
// prints, counts and reports a hint
inline void give_hint(const hint_id_t& about, std::string text)
{
  const bool printed = verbosity() >= level::hint;
  if (printed) {
    announce_plot(stderr, fmt::format("{}[ HINT ]{} ", begin_color(Color::Blue), end_color()));
    fmt::print(stderr, "{}[ HINT ]{} {}{}", begin_color(Color::Blue), end_color(), under_plot(), text);
    if (!about.id.empty()) fmt::print(stderr, " [{}]", about.id);
    fmt::print(stderr, "\n");
    ++hint_count().hints;
    hint_count().plots.insert(plot_context());
  }
  report("hint", about, std::move(text));
}
// while set, hints are given though the other messages are muted (a plot painted a second time: its hints are those of the picture
// it ends with, the hints of the first paint are held back and dropped)
inline bool& hints_unmuted()
{
  static bool unmuted{};
  return unmuted;
}
inline bool hints_muted() { return muted() && !hints_unmuted(); }
// where hints go while they are held back (none otherwise): given later with give_hint, or dropped
struct held_hint_t {
  hint_id_t about;
  std::string text;
};
inline std::vector<held_hint_t>*& held_hints()
{
  static std::vector<held_hint_t>* held{};
  return held;
}
}  // end namespace detail

template <typename... Args>
inline void hint(hint_id_t about, std::string_view fmt_str, Args&&... args)
{
  if (detail::hints_muted() || detail::is_accepted(about)) return;
  const bool printed = detail::verbosity() >= detail::level::hint;
  if (!printed && !detail::reported_messages()) return;
  std::string text = fmt::format(fmt::runtime(fmt_str), std::forward<Args>(args)...);
  if (detail::held_hints()) {
    detail::held_hints()->push_back({about, std::move(text)});
    return;
  }
  detail::give_hint(about, std::move(text));
}
// a hint of a plotting program, without an id (a text, not a string_view: braces like {"id", 1} must not make one)
template <typename... Args>
inline void hint(const char* fmt_str, Args&&... args)
{
  hint(hint_id_t{}, fmt_str, std::forward<Args>(args)...);
}
namespace detail
{
// the line closing the hints of a run ("3 hints in 2 plots."): shown with the hints, itself none (not counted, not in the run report)
template <typename... Args>
inline void hint_summary(std::string_view fmt_str, Args&&... args)
{
  if (detail::verbosity() < detail::level::hint) return;
  detail::announce_plot(stderr, fmt::format("{}[ HINT ]{} ", begin_color(Color::Blue), end_color()));
  fmt::print(stderr, "{}[ HINT ]{} {}", begin_color(Color::Blue), end_color(), detail::under_plot());
  fmt::print(stderr, fmt::runtime(fmt_str), std::forward<Args>(args)...);
  fmt::print(stderr, "\n");
}
}  // end namespace detail

template <typename... Args>
inline void warning(std::string_view fmt_str, Args&&... args)
{
  warning_memory_t* given = warning_memory();
  const bool onlyNew = muted() && given && given->givesNew;
  if (muted() && !onlyNew) return;
  const bool printed = detail::verbosity() >= detail::level::warning;
  if (!printed && !detail::reported_messages()) return;
  std::string text = fmt::format(fmt::runtime(fmt_str), std::forward<Args>(args)...);
  if (given && !given->texts.insert(text).second && onlyNew) return;
  if (printed) {
    detail::announce_plot(stderr, fmt::format("{}[ WARN ]{} ", begin_color(Color::Yellow), end_color()));
    fmt::print(stderr, "{}[ WARN ]{} {}{}\n", begin_color(Color::Yellow), end_color(), detail::under_plot(), text);
  }
  // a new warning of a plot painted again belongs to no plot of the run: printed, not counted
  if (!onlyNew) detail::report("warning", {}, std::move(text));
}

template <typename... Args>
inline void error(std::string_view fmt_str, Args&&... args)
{
  const bool printed = detail::verbosity() >= detail::level::error;
  if (!printed && !detail::reported_messages()) return;
  std::string text = fmt::format(fmt::runtime(fmt_str), std::forward<Args>(args)...);
  if (error_memory() && !error_memory()->Pass(text)) return;
  if (printed) {
    const std::string tag = fmt::format("{}[ ERR  ]{} ", begin_color(Color::Red), end_color());
    detail::announce_plot(stderr, tag);
    fmt::print(stderr, "{}{}{}\n", tag, detail::under_plot(), text);
  }
  detail::report("error", {}, std::move(text));
}

template <typename... Args>
[[noreturn]] inline void throw_invalid_argument(std::string_view fmt_str, Args&&... args)
{
  throw std::invalid_argument(fmt::format(fmt::runtime(fmt_str), std::forward<Args>(args)...));
}

template <typename... Args>
[[noreturn]] inline void throw_out_of_range(std::string_view fmt_str, Args&&... args)
{
  throw std::out_of_range(fmt::format(fmt::runtime(fmt_str), std::forward<Args>(args)...));
}

template <typename... Args>
[[noreturn]] inline void throw_logic_error(std::string_view fmt_str, Args&&... args)
{
  throw std::logic_error(fmt::format(fmt::runtime(fmt_str), std::forward<Args>(args)...));
}

template <typename T>
inline std::string type_name()
{
#if defined(__clang__) || defined(__GNUC__)
  int status = 0;
  std::unique_ptr<char[], void (*)(void*)> res{
    abi::__cxa_demangle(typeid(T).name(), nullptr, nullptr, &status),
    std::free};
  return status == 0 ? res.get() : typeid(T).name();
#else
  return typeid(T).name();
#endif
}

template <typename T>
inline void check_type(const T&, std::string_view name = "")
{
  fmt::print("{}[ TYPE ]{} ", begin_color(Color::Cyan), end_color());
  fmt::print("Variable {}{}has type {}", name, name.empty() ? "" : " ", type_name<T>());
  fmt::print("\n");
}

inline void here(const char* file, const char* function, int line)
{
  fmt::print("{}[ HERE ]{} ", begin_color(Color::Cyan), end_color());
  fmt::print("Line {} in function {} ({})", line, function, file);
  fmt::print("\n");
}
}  // end namespace logger

// debug helpers for development, uncomment to use (macros, since they need the location of the call or the name of the variable)
// #define HERE() SciRooPlot::logger::here(__FILE__, __FUNCTION__, __LINE__);
// #define CHECK_TYPE(var) SciRooPlot::logger::check_type(var, #var);

}  // end namespace SciRooPlot
#endif  // INCLUDE_SCIROOPLOT_LOGGER_H_

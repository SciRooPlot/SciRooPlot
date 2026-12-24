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

#ifndef SRC_UTIL_SCOPEGUARD_H_
#define SRC_UTIL_SCOPEGUARD_H_

#include <TError.h>
#include <TList.h>
#include <TROOT.h>
#include <TVirtualX.h>

#include <algorithm>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace SciRooPlot::util
{
// calls the given function when it goes out of scope (unless dismissed)
template <typename F>
class ScopeGuard
{
 public:
  explicit ScopeGuard(F onExit) : mOnExit(std::move(onExit)) {}
  ~ScopeGuard()
  {
    if (mActive) mOnExit();
  }

  ScopeGuard(const ScopeGuard&) = delete;
  ScopeGuard& operator=(const ScopeGuard&) = delete;
  ScopeGuard& operator=(ScopeGuard&&) = delete;

  ScopeGuard(ScopeGuard&& other) noexcept : mOnExit(std::move(other.mOnExit)), mActive(other.mActive)
  {
    other.mActive = false;
  }

  void Dismiss() { mActive = false; }

 private:
  F mOnExit;
  bool mActive{true};
};

template <typename F>
ScopeGuard<std::decay_t<F>> make_scope_guard(F&& onExit)
{
  return ScopeGuard<std::decay_t<F>>(std::forward<F>(onExit));
}

// ROOT messages below the given level are suppressed until the end of the scope (a higher level set already is kept)
inline auto ignore_root_messages_below(Int_t level)
{
  auto guard = make_scope_guard([previous = gErrorIgnoreLevel]() { gErrorIgnoreLevel = previous; });
  gErrorIgnoreLevel = std::max(gErrorIgnoreLevel, level);
  return guard;
}

// the filters of the open filter_root_messages scopes (the innermost last) and the handler set before the first one
struct root_message_filters_t {
  std::mutex mutex;
  std::vector<std::function<bool(Int_t, Bool_t, const char*, const char*)>> drops;
  ErrorHandlerFunc_t outer{};
};
inline root_message_filters_t& root_message_filters()
{
  static root_message_filters_t filters;
  return filters;
}

// ROOT messages for which drop(level, abort, location, message) is true are dropped until the end of the scope, the others go on to the
// handler set before (ROOT's default if there is none); nested scopes ask the innermost first. Messages of other threads pass the same filters.
template <typename P>
auto filter_root_messages(P drop)
{
  auto& filters = root_message_filters();
  {
    std::lock_guard<std::mutex> lock(filters.mutex);
    if (filters.drops.empty()) {
      filters.outer = SetErrorHandler([](Int_t level, Bool_t abort, const char* location, const char* msg) {
        auto& current = root_message_filters();
        ErrorHandlerFunc_t outer{};
        {
          std::lock_guard<std::mutex> lock(current.mutex);
          for (auto it = current.drops.rbegin(); it != current.drops.rend(); ++it) {
            if ((*it)(level, abort, location, msg)) return;
          }
          outer = current.outer;
        }
        (outer) ? outer(level, abort, location, msg) : DefaultErrorHandler(level, abort, location, msg);
      });
    }
    filters.drops.emplace_back(std::move(drop));
  }
  return make_scope_guard([]() {
    auto& current = root_message_filters();
    std::lock_guard<std::mutex> lock(current.mutex);
    current.drops.pop_back();
    if (current.drops.empty()) SetErrorHandler(current.outer);
  });
}

// ROOT's batch graphics, which draw nothing, with their answers to InheritsFrom kept: ROOT's painter asks at every change of a fill colour
// (each cell of a map) whether they are those of macOS, and looks up that class among all it knows each time
class BatchGraphics : public TVirtualX
{
 public:
  BatchGraphics() : TVirtualX("Batch", "ROOT Interface to batch graphics") {}
  using TVirtualX::InheritsFrom;
  Bool_t InheritsFrom(const char* className) const override
  {
    auto known = mInherits.find(className);
    if (known == mInherits.end()) known = mInherits.emplace(className, TVirtualX::InheritsFrom(className)).first;
    return known->second;
  }

 private:
  mutable std::map<std::string, bool, std::less<>> mInherits;
};

// ROOT paints through its batch graphics until the end of the scope (if on), as batch canvases need: once a window was opened, gVirtualX
// is the interface to the display, and since ROOT 6.40 painting a batch canvas through it crashes
inline auto use_batch_graphics(bool on = true)
{
  static BatchGraphics batchGraphics;
  auto guard = make_scope_guard([displayGraphics = gVirtualX]() { gVirtualX = displayGraphics; });
  if (on) gVirtualX = &batchGraphics;
  return guard;
}

// ROOT's message handlers are set aside until the end of the scope: every warning or error of a ROOT object is counted by them, without a
// lock, so two threads warning at once can corrupt the memory (e.g. those reading the files of a chain in parallel)
inline auto set_aside_root_message_handlers()
{
  auto* handlers = gROOT->GetListOfMessageHandlers();
  std::vector<TObject*> setAside;
  if (handlers) {
    for (auto* handler : *handlers)
      setAside.push_back(handler);
    handlers->Clear("nodelete");
  }
  return make_scope_guard([setAside]() {
    auto* handlers = gROOT->GetListOfMessageHandlers();
    if (!handlers) return;
    for (auto* handler : setAside)
      handlers->Add(handler);
  });
}

// ROOT runs single-threaded until the end of the scope (if on)
inline auto disable_implicit_mt(bool on = true)
{
  const bool reenable = on && ROOT::IsImplicitMTEnabled();
  const UInt_t nThreads = ROOT::GetThreadPoolSize();
  if (reenable) ROOT::DisableImplicitMT();
  return make_scope_guard([reenable, nThreads]() { if (reenable) ROOT::EnableImplicitMT(nThreads); });
}
}  // end namespace SciRooPlot::util
#endif  // SRC_UTIL_SCOPEGUARD_H_

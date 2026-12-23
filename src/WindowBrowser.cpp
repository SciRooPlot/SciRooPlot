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

#include "SciRooPlot/Logger.h"
#include "SciRooPlot/PanelLayout.h"

#if __has_include(<ROOT/RVersion.hxx>)  // RVersion.h is deprecated where it exists
#include <ROOT/RVersion.hxx>
#else
#include <RVersion.h>
#endif
#include <TCanvas.h>
#include <TError.h>
#include <TGClient.h>
#include <TH1.h>
#include <TROOT.h>
#include <TRootCanvas.h>
#include <TSystem.h>
#include <termios.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <csignal>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unistd.h>
#include <utility>
#include <vector>

#include "Config.h"
#include "PlotManagerImpl.h"
#include "PlotPainter.h"
#include "Validation.h"
#include "WindowBrowser.h"
#include "util/Paths.h"
#include "util/ScopeGuard.h"
#include "util/Strings.h"

using std::map;
using std::nullopt;
using std::optional;
using std::shared_ptr;
using std::string;
using std::vector;

namespace SciRooPlot
{
using util::filter_root_messages;
using util::make_scope_guard;
using util::str_ends_with;
using util::str_starts_with;
using util::use_batch_graphics;

//**************************************************************************************************
/**
 * Only the modes with windows probe the display: the probe maps a window, which takes the focus. It also determines the OS dependent
 * offset between window and frame (GetWindowTopY gives the current coordinates of the window, but SetWindowPosition moves the frame
 * instead of the window).
 */
//**************************************************************************************************
bool PlotManager::WindowBrowser::HasDisplay()
{
  if (!mHasDisplay) {
    mHasDisplay = false;
    TCanvas dummyCanvas("dummyCanvas", "dummyCanvas", 1, 1);
    if (auto canvasImp = dynamic_cast<TRootCanvas*>(dummyCanvas.GetCanvasImp())) {
      mHasDisplay = true;
      canvasImp->UnmapWindow();
      dummyCanvas.SetCanvasSize(1, 1);
      dummyCanvas.SetWindowPosition(50, 50);
      mWindowOffsetY = dummyCanvas.GetWindowTopY() - canvasImp->GetY();
    }
  }
  return *mHasDisplay;
}

//**************************************************************************************************
/**
 * Every GeneratePlots call starts without plots browsed, detached or with log scales switched.
 */
//**************************************************************************************************
void PlotManager::WindowBrowser::Start()
{
  mExitInteractiveBrowsing = false;
  mDetached.reset();
  mBrowseCanvases.clear();
  mWindowLogScales.clear();
  mWindowWarnings.clear();
}

//**************************************************************************************************
/**
 * Mode show: the plots are made when browsing reaches them (GeneratePlot browses through the ones made and returns when another one is
 * needed).
 */
//**************************************************************************************************
void PlotManager::WindowBrowser::Browse(const vector<Plot*>& selectedPlots, const plot_mode_t& mode, const std::function<void(Plot*)>& reportFailure)
{
  mBrowseCanvases.assign(selectedPlots.size(), nullptr);
  mBrowseSkip.assign(selectedPlots.size(), false);
  mBrowseIndex = 0;
  mBrowseForward = true;
  mShownIndex.reset();
  mBrowseHistory.clear();
  mBrowsePosition.reset();
  while (!mExitInteractiveBrowsing) {
    // a plot made before, which browsing comes back to past a plot that failed, is shown as it is: it gave its messages when it was made
    if (mBrowseCanvases[mBrowseIndex]) {
      BrowseShown();
      continue;
    }
    if (!mManager.GeneratePlot(*selectedPlots[mBrowseIndex], mode)) {
      reportFailure(selectedPlots[mBrowseIndex]);
      mBrowseSkip[mBrowseIndex] = true;  // continue in the direction browsing went
      auto next = NextBrowseIndex(mBrowseIndex, mBrowseForward);
      if (!next) break;
      mBrowseIndex = *next;
    }
  }
}

//**************************************************************************************************
/**
 * The browsing window is hidden once browsing has ended, windows kept open stay until the user closes them.
 */
//**************************************************************************************************
void PlotManager::WindowBrowser::Finish()
{
  ShowDetached();
  for (const auto& browsed : mBrowseCanvases) {
    if (!browsed) continue;
    Hide(browsed.get());
  }
  WaitForOpenWindows();
}

//**************************************************************************************************
/**
 * Modes show and spread: a plot made again keeps the log scales switched in its window with key l.
 */
//**************************************************************************************************
void PlotManager::WindowBrowser::ApplyLogScales(Plot& fullPlot) const
{
  if (auto switched = mWindowLogScales.find(fullPlot.GetUniqueName()); switched != mWindowLogScales.end()) {
    for (const auto& [axis, isLog] : switched->second) {
      fullPlot[axis.first][axis.second].SetLog(isLog);
    }
  }
}

//**************************************************************************************************
/**
 * Shows the plot in a window instead of saving it: in mode spread next to the others, in mode show in the browsing window, where
 * the keys move to other plots until the window is closed.
 */
//**************************************************************************************************
bool PlotManager::WindowBrowser::BrowseInteractively(const Plot& fullPlot, const plot_mode_t& mode, shared_ptr<TCanvas> canvas)
{
  mManager.LogCreated(fullPlot);
  if (mode == plot_mode_t::spread) {
    OpenWindow(canvas);
    gSystem->ProcessEvents();  // draws the window, and the windows already open react while the next plot is made
    const char terminalKey = TerminalKey();
    if (terminalKey == 'q' || terminalKey == 'x') {
      CloseOpenWindows();
      mExitInteractiveBrowsing = true;  // no further plots
    }
    if (terminalKey == 'h') LogWindowKeys();
    return true;
  }
  KeepOnClose(canvas.get());
  mBrowseCanvases[mBrowseIndex] = canvas;
  BrowseShown();
  return true;
}

//**************************************************************************************************
/**
 * Mode show: the plot browsing is at (made already) is shown in the browsing window, where the keys move to other plots; returns when
 * one of them has to be made, or browsing ends.
 */
//**************************************************************************************************
void PlotManager::WindowBrowser::BrowseShown()
{
  // the plot is shown in the browsing window (where the previous plot was), which keeps it until browsing moves on
  size_t current = mBrowseIndex;
  shared_ptr<TCanvas> canvas = mBrowseCanvases[current];
  // a plot that could not be made in between leaves no pad selected, which would end the loop below at once
  if (!gROOT->GetSelectedPad()) gROOT->SetSelectedPad(canvas.get());
  if (mBrowsePosition) {
    ShowAt(canvas.get(), mBrowsePosition->first, mBrowsePosition->second);
  } else {
    canvas->Show();
  }
  if (mShownIndex && *mShownIndex != current && mBrowseCanvases[*mShownIndex]) Hide(mBrowseCanvases[*mShownIndex].get());
  mShownIndex = current;
  // the plots under the one shown, as on a stack: detaching the plot uncovers the one shown before it
  auto putOnTop = [this](size_t index) {
    mBrowseHistory.erase(std::remove(mBrowseHistory.begin(), mBrowseHistory.end(), index), mBrowseHistory.end());
    mBrowseHistory.push_back(index);
  };
  putOnTop(current);
  ShowDetached();
  bool boxClicked = false;
  // an event stays the canvas' current one until the next: the one a canvas has when it is shown again is old (e.g. the key that left it)
  auto oldEvent = CanvasEvent(canvas.get());
  // browsing moves on to plot target, at mBrowsePosition: shown at once if it was made already, otherwise GeneratePlots makes it (returns true)
  auto browseTo = [&](size_t target) {
    mBrowseIndex = target;
    if (!mBrowseCanvases[target]) return true;
    if (mShownIndex) Hide(canvas.get());
    current = target;
    canvas = mBrowseCanvases[current];
    ShowAt(canvas.get(), mBrowsePosition->first, mBrowsePosition->second);
    mShownIndex = current;
    putOnTop(current);
    oldEvent = CanvasEvent(canvas.get());
    ShowDetached();
    return false;
  };
  while (!gSystem->ProcessEvents() && gROOT->GetSelectedPad()) {
    bool closeAll = false;
    HandleOpenWindows(closeAll);
    const char terminalKey = TerminalKey();
    const bool newEvent = (CanvasEvent(canvas.get()) != oldEvent);
    const char windowKey = (newEvent && canvas->GetEvent() == kKeyPress) ? static_cast<char>(canvas->GetEventX()) : 0;
    const char key = (terminalKey) ? terminalKey : windowKey;
    if (closeAll || key == 'x' || terminalKey == 'q') {
      CloseOpenWindows();
      mExitInteractiveBrowsing = true;
      break;
    }
    if (IsClosed(canvas.get()) || windowKey == 'q') {
      mExitInteractiveBrowsing = true;
      break;
    }
    if (key == 'h') {
      // asked for: shown at any verbosity
      logger::print("Keys in the window or the terminal: s next plot, a previous plot, d moves the plot into a window of its own, c copies the plot to the clipboard, p saves it (as pdf, or in the mode of srp plotmode), q quits, x closes all windows.");
      logger::print("In the window: l with the pointer on an axis switches its log scale.");
      logger::print("A double-click on the right or left half browses as well, one on a box or shape reports its position, one on an axis or colour scale its range.");
      oldEvent = ConsumeEvent(canvas.get());
      gSystem->Sleep(20);
      continue;
    }
    if (key == 'c' || key == 'p' || windowKey == 'l') {
      if (key == 'c') {
        CopyToClipboard(canvas.get());
      } else if (key == 'p') {
        SaveShown(canvas.get());
      } else if (auto repainted = SwitchLog(canvas.get())) {
        mBrowseCanvases[current] = repainted;
        canvas = repainted;
      }
      oldEvent = ConsumeEvent(canvas.get());
      gSystem->Sleep(20);
      continue;
    }
    bool isClick = newEvent && canvas->GetEvent() == kButton1Double;
    bool isValidKey = (key == 'a' || key == 's');
    bool isDetachKey = (key == 'd');
    if (isDetachKey && *NextBrowseIndex(current, true) == current) {
      oldEvent = CanvasEvent(canvas.get());  // the last plot left to browse stays in the browsing window
    } else if (isDetachKey) {
      // the plot moves into a window of its own, one step right and down from the browsing window, and is in front;
      // the browsing window shows the plot shown before it (the next one if there was none). Window managers put the window mapped last in front:
      // the plot is hidden and shown in its window only after the browsing window shows the other plot (ShowDetached)
      const int32_t browseX = canvas->GetWindowTopX();
      const int32_t browseY = canvas->GetWindowTopY();
      Hide(canvas.get());
      mDetached = {canvas, {browseX, browseY}};
      mBrowsePosition = std::make_pair(browseX, browseY);
      logger::info("Detached plot {}.", LabelOf(canvas.get()));
      mBrowseSkip[current] = true;  // no longer browsed
      mBrowseCanvases[current] = nullptr;
      mShownIndex.reset();
      mBrowseHistory.pop_back();
      mBrowseForward = true;
      if (browseTo((mBrowseHistory.empty()) ? *NextBrowseIndex(current, true) : mBrowseHistory.back())) break;
    } else if (auto report = (isClick) ? ClickReport(canvas.get()) : nullopt) {
      logger::plot_scope aboutPlot(LabelOf(canvas.get()));
      if (!boxClicked) logger::detail::answer("{}", *report);  // asked for: shown at any verbosity
      boxClicked = true;
    } else if (isClick || isValidKey) {
      // browsing goes round: after the last plot comes the first one, before the first one the last one (plots in between are not made)
      mBrowseForward = (isValidKey) ? (key == 's') : ((double_t)canvas->GetEventX() / (double_t)canvas->GetWw() > 0.5);
      auto target = NextBrowseIndex(current, mBrowseForward);
      if (target && *target != current) {
        mBrowsePosition = std::make_pair(canvas->GetWindowTopX(), canvas->GetWindowTopY());
        if (browseTo(*target)) break;
      } else {
        oldEvent = CanvasEvent(canvas.get());  // a single plot: nothing to change to
      }
    } else {
      boxClicked = false;
    }
    gSystem->Sleep(20);
  }
}

//**************************************************************************************************
/**
 * Windows closed by the user are only hidden and marked as closed: the canvases stay owned by SciRooPlot, which deletes them.
 * (By default ROOT deletes a closed canvas itself.) The mark is the unique ID, which canvases do not use otherwise.
 */
//**************************************************************************************************
void PlotManager::WindowBrowser::KeepOnClose(TCanvas* canvas)
{
  canvas->SetUniqueID(0);
  if (auto rc = dynamic_cast<TRootCanvas*>(canvas->GetCanvasImp())) {
    rc->DontCallClose();
    rc->Connect("CloseWindow()", "TCanvas", canvas, "SetUniqueID(=1)");
    rc->Connect("CloseWindow()", "TRootCanvas", rc, "UnmapWindow()");
  }
}
bool PlotManager::WindowBrowser::IsClosed(const TCanvas* canvas)
{
  return canvas->GetUniqueID() == 1;
}
void PlotManager::WindowBrowser::Close(TCanvas* canvas)
{
  canvas->SetUniqueID(1);
  Hide(canvas);
}
void PlotManager::WindowBrowser::Hide(TCanvas* canvas)
{
  if (auto rc = dynamic_cast<TRootCanvas*>(canvas->GetCanvasImp())) rc->UnmapWindow();
}
void PlotManager::WindowBrowser::CloseOpenWindows()
{
  for (auto& window : mOpenWindows) {
    if (!IsClosed(window.canvas.get())) Close(window.canvas.get());
  }
}
// an event stays the canvas' current one until the next: comparing with the one handled tells whether there is a new one
PlotManager::WindowBrowser::canvas_event_t PlotManager::WindowBrowser::CanvasEvent(const TCanvas* canvas)
{
  return {canvas->GetEvent(), canvas->GetEventX(), canvas->GetEventY()};
}
// a key that was handled is no longer the canvas' current event: the same key pressed again is a new one
PlotManager::WindowBrowser::canvas_event_t PlotManager::WindowBrowser::ConsumeEvent(TCanvas* canvas)
{
  canvas->HandleInput(kNoEvent, 0, 0);
  return CanvasEvent(canvas);
}

//**************************************************************************************************
/**
 * Shows a window with the top left corner of its drawing area at the given screen position (as GetWindowTopX/Y give it).
 * Window managers add a decoration and may place a window by their own rules when it is mapped: the window is moved until it is
 * where it should be (at most three corrections, waiting at most 0.5 s for the window to be mapped).
 */
//**************************************************************************************************
void PlotManager::WindowBrowser::ShowAt(TCanvas* canvas, int32_t topX, int32_t topY) const
{
  int32_t x = topX;
  int32_t y = topY - mWindowOffsetY;  // first guess, SetWindowPosition places the window frame
  canvas->SetWindowPosition(x, y);
  canvas->Show();
  auto canvasImp = dynamic_cast<TRootCanvas*>(canvas->GetCanvasImp());
  for (int32_t i = 0; i < 25 && canvasImp && !canvasImp->IsMapped(); ++i) {
    gSystem->ProcessEvents();
    gSystem->Sleep(20);
  }
  gSystem->ProcessEvents();
  for (int32_t correction = 0; correction < 3; ++correction) {
    const int32_t shownX = canvas->GetWindowTopX();
    const int32_t shownY = canvas->GetWindowTopY();
    if (shownX == topX && shownY == topY) break;
    x += topX - shownX;
    y += topY - shownY;
    canvas->SetWindowPosition(x, y);
    // the window manager moves the window asynchronously: wait until it has (at most 0.2 s)
    for (int32_t i = 0; i < 10 && canvas->GetWindowTopX() == shownX && canvas->GetWindowTopY() == shownY; ++i) {
      gSystem->Sleep(20);
      gSystem->ProcessEvents();
    }
  }
}

//**************************************************************************************************
/**
 * Opens a window that stays open until the user closes it. The windows are placed as a cascade, each shifted by one step to the right
 * and down from where the previous one is, so the titles of the ones below stay visible; the first one is placed in the top left
 * corner of the screen (as far as the window manager allows, e.g. below a panel), or one step from the window at followTop (the top
 * left corner of its drawing area, as GetWindowTopX/Y give it). Without cascade, the window is always placed one step from followTop. A window reaching beyond the bottom of the screen starts a new cascade
 * at the height of the first window (shifted to the right), one beyond the right edge starts at its left edge. The cascade follows
 * where the windows actually are.
 */
//**************************************************************************************************
void PlotManager::WindowBrowser::OpenWindow(shared_ptr<TCanvas> canvas, optional<std::pair<int32_t, int32_t>> followTop, bool cascade)
{
  KeepOnClose(canvas.get());
  constexpr int32_t step = 30;
  auto previous = std::find_if(mOpenWindows.rbegin(), mOpenWindows.rend(), [](const auto& window) { return !IsClosed(window.canvas.get()); });
  if (cascade && previous != mOpenWindows.rend()) followTop = std::make_pair(previous->canvas->GetWindowTopX(), previous->canvas->GetWindowTopY());
  if (!followTop) {
    // the first window goes to the top left corner, where the window manager allows it (e.g. below a panel)
    canvas->SetWindowPosition(0, 0);
    canvas->Show();
    const auto event = CanvasEvent(canvas.get());
    mOpenWindows.push_back({std::move(canvas), event});
    return;
  }
  int32_t topX = followTop->first + step;
  int32_t topY = followTop->second + step;
  auto first = std::find_if(mOpenWindows.begin(), mOpenWindows.end(), [](const auto& window) { return !IsClosed(window.canvas.get()); });
  if (first != mOpenWindows.end()) {
    if (topY + static_cast<int32_t>(canvas->GetWindowHeight()) > static_cast<int32_t>(gClient->GetDisplayHeight())) topY = first->canvas->GetWindowTopY();
    if (topX + static_cast<int32_t>(canvas->GetWindowWidth()) > static_cast<int32_t>(gClient->GetDisplayWidth())) topX = first->canvas->GetWindowTopX();
  }
  ShowAt(canvas.get(), topX, topY);
  const auto event = CanvasEvent(canvas.get());  // e.g. the key that detached it
  mOpenWindows.push_back({std::move(canvas), event});
}

//**************************************************************************************************
/**
 * Shows the plot detached last in its own window, one step right and down from where the browsing window was.
 */
//**************************************************************************************************
void PlotManager::WindowBrowser::ShowDetached()
{
  if (!mDetached) return;
  auto [canvas, browseTop] = *mDetached;
  mDetached.reset();
  OpenWindow(canvas, browseTop, false);
}

//**************************************************************************************************
/**
 * The plot browsing moves on to from plot index (circular, skipping detached plots and those that could not be made).
 */
//**************************************************************************************************
optional<size_t> PlotManager::WindowBrowser::NextBrowseIndex(size_t index, bool forward) const
{
  const size_t nPlots = mBrowseSkip.size();
  for (size_t step = 1; step <= nPlots; ++step) {
    const size_t candidate = (forward) ? (index + step) % nPlots : (index + nPlots - step) % nPlots;
    if (!mBrowseSkip[candidate]) return candidate;
  }
  return nullopt;
}

//**************************************************************************************************
/**
 * The plot shown in a canvas (titled <name>:<group>), nullptr if there is none.
 */
//**************************************************************************************************
Plot* PlotManager::WindowBrowser::PlotOf(const TCanvas* canvas)
{
  const string uniqueName = canvas->GetTitle();
  auto plot = std::find_if(mManager.mPlots.begin(), mManager.mPlots.end(), [&](const Plot& candidate) { return candidate.GetUniqueName() == uniqueName; });
  return (plot != mManager.mPlots.end()) ? &*plot : nullptr;
}

//**************************************************************************************************
/**
 * The plot shown in a canvas as messages name it (Plot::Label).
 */
//**************************************************************************************************
string PlotManager::WindowBrowser::LabelOf(const TCanvas* canvas)
{
  const auto [plotName, group] = Impl::NameAndGroup(canvas->GetTitle());  // <name>:<group>
  return Plot::Label(plotName, group);
}

//**************************************************************************************************
/**
 * The line a double-click in show mode prints: for a legend, text, statistics box, image or shape its position (PositionReport), for an
 * axis of a flat frame or a colour scale the range shown (zooms made by hand included), as the call that sets it, to be copied into the
 * code: "Pad 1, x axis: plot[1]['X'].SetRange(0.5, 20)". Pads sharing the axis have one range: the line names the first of them setting
 * it in the code (as key l does for the log scale). Nothing elsewhere, nor on the axes of a 3d view (a click there browses).
 */
//**************************************************************************************************
optional<string> PlotManager::WindowBrowser::ClickReport(TCanvas* canvas)
{
  TObject* selected = canvas->GetSelected();
  TVirtualPad* pad = canvas->GetSelectedPad();
  if (auto report = mManager.PositionReport(selected, pad)) return report;
  const auto* axis = dynamic_cast<TAxis*>(selected);
  const string axisName = (axis) ? axis->GetName() : "";
  const bool isScale = selected && selected->InheritsFrom("TPaletteAxis");
  if ((axisName != "xaxis" && axisName != "yaxis" && !isScale) || !pad || pad->GetView() || !str_starts_with(pad->GetName(), "Pad_")) return nullopt;
  Plot* plot = PlotOf(canvas);
  auto fullPlot = (plot) ? mManager.FullPlot(*plot) : nullopt;
  if (!fullPlot) return nullopt;
  // the axis as the pad shows it and the code sets it: with hbars the x axis of the histogram is the vertical one (Y)
  char axisLabel = (isScale) ? 'Z' : PlotPainter::PadAxis(pad, axis);
  double_t min{}, max{};
  if (isScale) {
    // the ends of the scale as TPaletteAxis::Paint takes them, with its floor of a log scale, from the histogram of the pad holding
    // the scale (TPaletteAxis lives in libHistPainter, which is not linked: not asked for its histogram)
    const TH1* hist{};
    for (TObject* primitive : *pad->GetListOfPrimitives()) {
      const auto* candidate = dynamic_cast<TH1*>(primitive);
      if (candidate && candidate->GetListOfFunctions()->FindObject(selected)) hist = candidate;
    }
    if (!hist) return nullopt;
    min = hist->GetMinimum(), max = hist->GetMaximum();
    if (pad->GetLogz() && min <= 0. && max > 0.) min = std::min(1., 0.001 * max);
  } else {
    const bool isX = (axisLabel == 'X');
    min = (isX) ? pad->GetUxmin() : pad->GetUymin(), max = (isX) ? pad->GetUxmax() : pad->GetUymax();
    if ((isX) ? pad->GetLogx() : pad->GetLogy()) min = std::pow(10., min), max = std::pow(10., max);
  }
  // a ColorScale() cell shows the scale of another pad, the scale of a 3d histogram is its contents (C)
  auto padID = static_cast<uint8_t>(pad->GetNumber());
  const auto& pads = fullPlot->GetPads();
  if (auto cell = pads.find(padID); isScale && cell != pads.end() && cell->second.GetColorScaleOf().value_or(0) > 0) {
    padID = static_cast<uint8_t>(*cell->second.GetColorScaleOf());
  }
  if (auto scalePad = pads.find(padID); isScale && scalePad != pads.end() && PlotPainter::IsContentScale(scalePad->second, mManager.mReader.Buffer())) {
    axisLabel = 'C';
  }
  // the plot gave the warnings about the axes it shares when it was made
  std::map<char, vector<Plot::shared_group_t>> sharedAxes;
  {
    auto unmute = make_scope_guard([wasMuted = std::exchange(logger::muted(), true)]() { logger::muted() = wasMuted; });
    sharedAxes = fullPlot->GetSharedAxes();
  }
  const uint8_t setterPad = Impl::RangeSetter(*fullPlot, sharedAxes, padID, axisLabel);
  // four digits, more where the range is narrow against its values (so that its ends stay apart)
  const double_t largest = std::max(std::abs(min), std::abs(max));
  const int32_t digits = std::min(15, 4 + ((max > min && largest > 0.) ? std::max(0, static_cast<int32_t>(std::ceil(std::log10(largest / (max - min))))) : 0));
  return fmt::format("{}Pad {}, {} axis{}: {}plot[{}]['{}'].SetRange({:.{}g}, {:.{}g}){}", logger::begin_color(logger::Color::Yellow), pad->GetNumber(), static_cast<char>(std::tolower(axisLabel)),
                     logger::end_color(), logger::begin_color(logger::Color::Green), setterPad, axisLabel, min, digits, max, digits, logger::end_color());
}

//**************************************************************************************************
/**
 * Handles the pending events of the windows kept open ('q' closes one, 'x' all of them, a double-click reports a position or a range); returns whether any is still open.
 */
//**************************************************************************************************
bool PlotManager::WindowBrowser::HandleOpenWindows(bool& closeAll)
{
  bool anyOpen = false;
  for (auto& window : mOpenWindows) {
    TCanvas* canvas = window.canvas.get();
    if (IsClosed(canvas)) continue;
    if (auto event = CanvasEvent(canvas); event != window.handledEvent) {  // each event is handled once
      window.handledEvent = event;
      if (canvas->GetEvent() == kKeyPress) {
        const char key = static_cast<char>(canvas->GetEventX());
        window.handledEvent = ConsumeEvent(canvas);
        if (key == 'q') {
          Close(canvas);
          continue;
        }
        if (key == 'x') closeAll = true;
        if (key == 'h') LogWindowKeys();
        if (key == 'c') CopyToClipboard(canvas);
        if (key == 'p') SaveShown(canvas);
        if (auto repainted = (key == 'l') ? SwitchLog(canvas) : nullptr) {
          window.canvas = repainted;
          window.handledEvent = CanvasEvent(repainted.get());
        }
      } else if (auto report = (canvas->GetEvent() == kButton1Double) ? ClickReport(canvas) : nullopt) {
        logger::plot_scope aboutPlot(LabelOf(canvas));
        logger::detail::answer("{}", *report);  // asked for: shown at any verbosity
      }
    }
    anyOpen = true;
  }
  return anyOpen;
}

//**************************************************************************************************
/**
 * Lists the keys of the windows kept open (key h in such a window, or in the terminal while they are open).
 */
//**************************************************************************************************
void PlotManager::WindowBrowser::LogWindowKeys()
{
  // asked for: shown at any verbosity
  logger::print("Keys: q closes the window, x closes all windows (q or x in the terminal: all), c copies the plot to the clipboard, p saves it (as pdf, or in the mode of srp plotmode), l with the pointer on an axis switches its log scale.");
  logger::print("A double-click on a box or shape reports its position, one on an axis or colour scale its range.");
}

//**************************************************************************************************
/**
 * Key l in a window: switches the log scale of the axis under the pointer (an x, y or z axis, or a colour scale) and gives the plot
 * painted with it, as GeneratePlot paints it with that setting (ranges, boxes and shapes follow), shown in the place of the canvas; null
 * if the pointer is on no axis or the plot could not be painted. Prints the line that sets the scale shown, to be copied into the code (as a double-click does for a
 * position). Pads sharing the axis switch together, and the line names the pad of them whose setting the code has to change.
 */
//**************************************************************************************************
shared_ptr<TCanvas> PlotManager::WindowBrowser::SwitchLog(TCanvas* canvas)
{
  // the object the pointer is on: the axis of a histogram (the frame, or data drawn in a 3d view), or the colour scale of 2d data
  TObject* selected = canvas->GetSelected();
  TVirtualPad* selectedPad = canvas->GetSelectedPad();
  const string padName = (selectedPad) ? selectedPad->GetName() : "";
  const auto* axisObject = dynamic_cast<TAxis*>(selected);
  const string axisName = (axisObject) ? axisObject->GetName() : "";
  char axisLabel{};
  if (selectedPad && (axisName == "xaxis" || axisName == "yaxis" || axisName == "zaxis")) {
    axisLabel = PlotPainter::PadAxis(selectedPad, axisObject);  // as the pad shows it: with hbars the x axis of the histogram is Y
  } else if (selected && selected->InheritsFrom("TPaletteAxis")) {
    axisLabel = 'Z';
  }
  Plot* plot = PlotOf(canvas);
  logger::plot_scope aboutPlot(LabelOf(canvas));
  auto fullPlot = (axisLabel && str_starts_with(padName, "Pad_") && plot) ? mManager.FullPlot(*plot) : nullopt;
  if (!fullPlot) {
    // asked for: shown at any verbosity (not in a 3d view, which ROOT turns with this key)
    if (!selectedPad || !selectedPad->GetView()) logger::detail::answer("Key l switches the log scale of the axis under the pointer: move the pointer onto an axis.");
    return nullptr;
  }
  auto padID = static_cast<uint8_t>(selectedPad->GetNumber());
  const bool isLog = !((axisLabel == 'X') ? selectedPad->GetLogx() : (axisLabel == 'Y') ? selectedPad->GetLogy()
                                                                                        : selectedPad->GetLogz());
  // a ColorScale() cell shows the scale of another pad
  const auto& pads = fullPlot->GetPads();
  if (auto pad = pads.find(padID); axisLabel == 'Z' && pad != pads.end() && pad->second.GetColorScaleOf().value_or(0) > 0) {
    padID = static_cast<uint8_t>(*pad->second.GetColorScaleOf());
  }
  // pads sharing the axis have one scale: the first of them setting it in the code decides (ApplySharedAxes), else the pad itself
  vector<uint8_t> group{padID};
  std::map<char, vector<Plot::shared_group_t>> sharedAxes;
  {
    // the plot gave the warnings about the axes it shares when it was made
    auto unmute = make_scope_guard([wasMuted = std::exchange(logger::muted(), true)]() { logger::muted() = wasMuted; });
    sharedAxes = fullPlot->GetSharedAxes();
  }
  if (auto shared = sharedAxes.find(axisLabel); shared != sharedAxes.end()) {
    for (const auto& candidate : shared->second) {
      if (std::find(candidate.pads.begin(), candidate.pads.end(), padID) != candidate.pads.end()) group = candidate.pads;
    }
  }
  auto& switched = mWindowLogScales[plot->GetUniqueName()];
  const auto switchedBefore = switched;
  uint8_t setterPad = padID;
  for (auto member = group.rbegin(); member != group.rend(); ++member) {
    auto pad = pads.find(*member);
    auto axis = (pad != pads.end()) ? pad->second.GetAxes().find(axisLabel) : map<char, Plot::Pad::Axis>::const_iterator{};
    if (pad != pads.end() && axis != pad->second.GetAxes().end() && axis->second.GetLog() && !switched.count({*member, axisLabel})) setterPad = *member;
  }
  for (uint8_t member : group) {
    switched[{member, axisLabel}] = isLog;
  }
  shared_ptr<TCanvas> repainted;
  // the plot gave its messages when it was made: not again for the same plot on another scale, nor counted again; a warning that
  // only the other scale brings is given
  bool isRepainted{};
  {
    auto& given = mWindowWarnings[plot->GetUniqueName()];
    auto unmute = make_scope_guard([&given, wasMuted = std::exchange(logger::muted(), true), gaveNew = std::exchange(given.givesNew, true)]() {
      logger::muted() = wasMuted;
      given.givesNew = gaveNew;
    });
    isRepainted = mManager.GeneratePlot(*plot, plot_mode_t("show"), &repainted) && repainted;
  }
  if (!isRepainted) {
    mManager.ReportFailedPlot(*plot);
    mWindowLogScales[plot->GetUniqueName()] = switchedBefore;  // the plot shown stays
    return nullptr;
  }
  const bool isPython = str_ends_with(Config::Get().Program(mManager.mProjectName), ".py");
  const string argument = (isLog) ? "" : (isPython) ? "False"
                                                    : "false";
  // asked for: shown at any verbosity
  logger::detail::answer("{}Pad {}, {} axis{}: {}plot[{}]['{}'].SetLog({}){}", logger::begin_color(logger::Color::Yellow), selectedPad->GetNumber(), static_cast<char>(std::tolower(axisLabel)), logger::end_color(),
                         logger::begin_color(logger::Color::Green), setterPad, axisLabel, argument, logger::end_color());
  // the pointer is still on the axis: the next key l switches it back without moving the pointer first
  if (auto* pad = dynamic_cast<TPad*>(repainted->GetListOfPrimitives()->FindObject(padName.data()))) {
    const TObject* parent = (axisObject) ? axisObject->GetParent() : nullptr;
    TObject* onAxis{nullptr};
    for (auto* primitive : *pad->GetListOfPrimitives()) {
      auto* hist = dynamic_cast<TH1*>(primitive);
      if (!hist || onAxis) continue;
      if (!axisObject) {
        onAxis = hist->GetListOfFunctions()->FindObject("palette");
      } else if (parent && string(parent->GetName()) == hist->GetName()) {
        onAxis = (axisName == "xaxis") ? hist->GetXaxis() : (axisName == "yaxis") ? hist->GetYaxis()
                                                                                  : hist->GetZaxis();
      }
    }
    if (onAxis) {
      repainted->SetSelected(onAxis);
      repainted->SetSelectedPad(pad);
    }
  }
  // the plot painted again takes the place of the one shown
  KeepOnClose(repainted.get());
  ShowAt(repainted.get(), canvas->GetWindowTopX(), canvas->GetWindowTopY());
  Hide(canvas);
  return repainted;
}

//**************************************************************************************************
/**
 * Key c in a window: copies the plot as shown to the clipboard, as a png picture (to be pasted into slides, mails or chats), with the
 * tool of the system: osascript on macOS, wl-copy on Wayland, else xclip.
 */
//**************************************************************************************************
void PlotManager::WindowBrowser::CopyToClipboard(TCanvas* canvas)
{
  const string label = LabelOf(canvas);
  std::error_code ec;
  const string file = (std::filesystem::temp_directory_path(ec) / fmt::format("scirooplot_clipboard_{}.png", gSystem->GetPid())).string();
#ifdef __APPLE__
  const string command = fmt::format("osascript -e 'set the clipboard to (read (POSIX file \"{}\") as «class PNGf»)' >/dev/null 2>&1", file);
#else
  auto available = [](const char* tool) { return gSystem->Exec(fmt::format("command -v {} >/dev/null 2>&1", tool).data()) == 0; };
  const char* tool = (gSystem->Getenv("WAYLAND_DISPLAY") && available("wl-copy")) ? "wl-copy" : "xclip";
  if (!available(tool)) {
    logger::warning("Plot {} was not copied to the clipboard: this needs xclip (on Wayland wl-copy).", label);
    return;
  }
  const string command = (string(tool) == "xclip") ? fmt::format("xclip -selection clipboard -t image/png -i '{}' >/dev/null 2>&1", file) : fmt::format("wl-copy --type image/png < '{}' >/dev/null 2>&1", file);
#endif
  // the picture as mode png writes it (ROOT takes one of a canvas on screen from the window system instead)
  {
    const bool wasBatch = gROOT->IsBatch();
    gROOT->SetBatch(true);
    auto batchGuard = make_scope_guard([wasBatch]() { gROOT->SetBatch(wasBatch); });
    auto infoGuard = filter_root_messages([](Int_t level, Bool_t, const char*, const char*) { return level <= kInfo; });
    canvas->Print(file.data());
  }
  const bool copied = std::filesystem::exists(file, ec) && gSystem->Exec(command.data()) == 0;
  std::filesystem::remove(file, ec);
  if (copied) {
    logger::detail::answer("Copied plot {} to the clipboard.", label);  // asked for: shown at any verbosity
  } else {
    logger::warning("Plot {} could not be copied to the clipboard.", label);
  }
}

//**************************************************************************************************
/**
 * Key p in a window: saves the plot shown in the output directory, as the mode stored with srp plotmode writes it if that mode writes a
 * file per plot (also several, pdf,png), else as a pdf. The plot is painted for the file as in a run of that mode, with the log scales
 * switched in its window (key l), without zooms made by hand. What the plot reports was said when it was shown: only errors are given.
 */
//**************************************************************************************************
void PlotManager::WindowBrowser::SaveShown(TCanvas* canvas)
{
  Plot* plot = PlotOf(canvas);
  if (!plot) return;
  const string label = Plot::Label(*plot);
  if (mManager.mWriter.OutputFolder().empty() && !Config::Get().OutputDirOverride()) {
    logger::error("Plot {} was not saved: no output directory was specified (set one with {}).", label, mManager.mWriter.HowToSetOutputDirectory());
    return;
  }
  const string& stored = Config::Get().PlotMode();
  vector<string> modes = combined_plot_modes(stored);
  if (modes.empty()) {
    const auto& fileModes = file_per_plot_modes();
    modes = {(std::find(fileModes.begin(), fileModes.end(), stored) != fileModes.end()) ? stored : "pdf"};
  }
  // ROOT writes html files from 6.42 on (GeneratePlots refuses the mode before)
  if constexpr (ROOT_VERSION_CODE < ROOT_VERSION(6, 42, 0)) {
    if (std::find(modes.begin(), modes.end(), "html") != modes.end()) {
      logger::error("Plot {} was not saved: mode html (srp plotmode) needs ROOT 6.42 or newer.", label);
      return;
    }
  }
  // painted as for files (batch graphics, the scale of files); ROOT paints the plots on screen with the sizes of gStyle of now
  auto styleGuard = make_scope_guard(PlotPainter::StyleSetter());
  auto graphicsGuard = use_batch_graphics();
  auto batchGuard = make_scope_guard([wasBatch = gROOT->IsBatch()]() { gROOT->SetBatch(wasBatch); });
  auto quietGuard = make_scope_guard([this, wasMuted = logger::muted(), wasFurther = mManager.mFurtherMode]() {
    logger::muted() = wasMuted;
    mManager.mFurtherMode = wasFurther;
  });
  logger::muted() = true;
  mManager.mFurtherMode = true;  // no "Created plot"
  vector<string> files;
  for (const auto& mode : modes) {
    mManager.mWriter.ForgetLastWrittenFile();
    if (mManager.GeneratePlot(*plot, plot_mode_t(mode)) && !mManager.mWriter.LastWrittenFile().empty()) files.push_back(mManager.mWriter.InOutputFolder(mManager.mWriter.LastWrittenFile()));
  }
  canvas->cd();
  if (files.empty()) {
    logger::error("Plot {} could not be saved.", label);
    return;
  }
  logger::detail::answer("Saved plot {} to {}.", label, util::join_strings(files, ", "));  // asked for: shown at any verbosity
}

//**************************************************************************************************
/**
 * Waits until the user has closed all windows kept open ('q' closes one, 'x' all of them).
 */
//**************************************************************************************************
void PlotManager::WindowBrowser::WaitForOpenWindows()
{
  const bool anyOpen = std::any_of(mOpenWindows.begin(), mOpenWindows.end(), [](const auto& window) { return !IsClosed(window.canvas.get()); });
  if (!anyOpen) {
    mOpenWindows.clear();
    return;
  }
  logger::info("Waiting until all windows are closed (key q closes one, x all of them; q or x in the terminal closes all).");
  while (!gSystem->ProcessEvents()) {
    bool closeAll = false;
    const char terminalKey = TerminalKey();
    if (!HandleOpenWindows(closeAll) || closeAll || terminalKey == 'q' || terminalKey == 'x') break;
    if (terminalKey == 'h') LogWindowKeys();
    gSystem->Sleep(20);
  }
  mOpenWindows.clear();
}

//**************************************************************************************************
/**
 * Keys typed in the terminal steer the windows as well: while windows are open, the terminal delivers single keys without echo.
 * Only for a terminal of a process in the foreground (a process in the background reading the terminal would be stopped).
 * The settings are restored when the windows are closed, at exit, and on the signals that end the program (e.g. Ctrl-C).
 */
//**************************************************************************************************
static termios sSavedTerminal{};  // the settings before the keys were switched on (static: the signal handler restores them)
static bool sTerminalKeysOn{false};
static std::array<struct sigaction, 4> sSavedSignalActions{};
static constexpr std::array<int, 4> sTerminatingSignals{SIGINT, SIGTERM, SIGHUP, SIGQUIT};
void PlotManager::WindowBrowser::SetTerminalKeys(bool on)
{
  if (!on) {
    if (!sTerminalKeysOn) return;
    tcsetattr(STDIN_FILENO, TCSANOW, &sSavedTerminal);
    sTerminalKeysOn = false;
    for (size_t i = 0; i < sTerminatingSignals.size(); ++i) {
      sigaction(sTerminatingSignals[i], &sSavedSignalActions[i], nullptr);
    }
    return;
  }
  if (sTerminalKeysOn || !isatty(STDIN_FILENO) || tcgetpgrp(STDIN_FILENO) != getpgrp() || tcgetattr(STDIN_FILENO, &sSavedTerminal) != 0) return;
  termios keys = sSavedTerminal;
  keys.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO);
  keys.c_cc[VMIN] = 0;  // read() returns at once, also without a key
  keys.c_cc[VTIME] = 0;
  if (tcsetattr(STDIN_FILENO, TCSANOW, &keys) != 0) return;
  sTerminalKeysOn = true;
  static bool atExitRegistered{false};
  if (!atExitRegistered) {
    std::atexit([]() { SetTerminalKeys(false); });
    atExitRegistered = true;
  }
  struct sigaction restoreAndEnd{};
  restoreAndEnd.sa_handler = [](int signal) {
    tcsetattr(STDIN_FILENO, TCSANOW, &sSavedTerminal);
    std::signal(signal, SIG_DFL);
    std::raise(signal);
  };
  for (size_t i = 0; i < sTerminatingSignals.size(); ++i) {
    sigaction(sTerminatingSignals[i], &restoreAndEnd, &sSavedSignalActions[i]);
  }
}
char PlotManager::WindowBrowser::TerminalKey()
{
  char key{};
  if (!sTerminalKeysOn || tcgetpgrp(STDIN_FILENO) != getpgrp() || read(STDIN_FILENO, &key, 1) != 1) return 0;
  return key;
}

}  // end namespace SciRooPlot

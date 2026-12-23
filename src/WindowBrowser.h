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

#ifndef SRC_WINDOWBROWSER_H_
#define SRC_WINDOWBROWSER_H_

#include "SciRooPlot/PlotManager.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "Validation.h"

class TCanvas;

namespace SciRooPlot
{
//**************************************************************************************************
/**
 * The windows of modes show and spread: browsing through the plots, windows kept open, and the keys and clicks that steer them.
 */
//**************************************************************************************************
class PlotManager::WindowBrowser
{
 public:
  explicit WindowBrowser(Impl& manager) : mManager(manager) {}

  // a graphical display is available (probed by the first call, which maps a window)
  bool HasDisplay();
  // a GeneratePlots call in a mode with windows begins: nothing browsed or switched yet
  void Start();
  // mode show: the plots are made when browsing reaches them (each failure reported, browsing goes on in its direction)
  void Browse(const std::vector<Plot*>& selectedPlots, const plot_mode_t& mode, const std::function<void(Plot*)>& reportFailure);
  // the canvas of a plot made: browsed (mode show) or kept open (mode spread); false if the user ended browsing
  bool BrowseInteractively(const Plot& fullPlot, const plot_mode_t& mode, std::shared_ptr<TCanvas> canvas);
  bool ExitRequested() const { return mExitInteractiveBrowsing; }
  // browsing has ended: the browsing window is hidden, windows kept open stay until the user closes them
  void Finish();
  // the log scales switched in the window of the plot with key l
  void ApplyLogScales(Plot& fullPlot) const;
  void ForgetCanvases() { mBrowseCanvases.clear(); }
  // the warnings the plot gave in its window
  logger::warning_memory_t& GivenWarnings(const Plot& plot) { return mWindowWarnings[plot.GetUniqueName()]; }
  static void SetTerminalKeys(bool on);

 private:
  Impl& mManager;
  static void KeepOnClose(TCanvas* canvas);
  static bool IsClosed(const TCanvas* canvas);
  void ShowAt(TCanvas* canvas, int32_t topX, int32_t topY) const;
  static void Close(TCanvas* canvas);
  static void Hide(TCanvas* canvas);
  void CloseOpenWindows();
  using canvas_event_t = std::tuple<int32_t, int32_t, int32_t>;  // event, x, y
  static canvas_event_t CanvasEvent(const TCanvas* canvas);
  static canvas_event_t ConsumeEvent(TCanvas* canvas);
  void OpenWindow(std::shared_ptr<TCanvas> canvas, std::optional<std::pair<int32_t, int32_t>> followTop = std::nullopt, bool cascade = true);
  void ShowDetached();
  void BrowseShown();  // mode show: the plot browsing is at, made already, is shown and the keys handled until another one has to be made
  std::optional<size_t> NextBrowseIndex(size_t index, bool forward) const;
  bool HandleOpenWindows(bool& closeAll);
  static void LogWindowKeys();
  std::shared_ptr<TCanvas> SwitchLog(TCanvas* canvas);
  static void CopyToClipboard(TCanvas* canvas);
  void SaveShown(TCanvas* canvas);
  std::optional<std::string> ClickReport(TCanvas* canvas);
  Plot* PlotOf(const TCanvas* canvas);
  static std::string LabelOf(const TCanvas* canvas);
  void WaitForOpenWindows();
  static char TerminalKey();
  struct open_window_t {
    std::shared_ptr<TCanvas> canvas;
    canvas_event_t handledEvent;  // the last event handled (it stays the canvas' current one until the next)
  };
  std::vector<open_window_t> mOpenWindows;  // windows open until the user closes them: all plots in mode "spread", plots detached in mode "show"
  bool mExitInteractiveBrowsing{false};
  std::optional<std::pair<std::shared_ptr<TCanvas>, std::pair<int32_t, int32_t>>> mDetached;  // in mode "show": plot detached, shown once the browsing window shows another one (with the browsing window's top)
  // mode "show": the selected plots, made when browsing reaches them
  std::vector<std::shared_ptr<TCanvas>> mBrowseCanvases;       // per selected plot, null if not made (or detached)
  std::vector<bool> mBrowseSkip;                               // per selected plot: detached or could not be made
  size_t mBrowseIndex{};                                       // the plot to show next
  bool mBrowseForward{true};                                   // the direction browsing went last
  std::optional<size_t> mShownIndex;                           // the plot in the browsing window
  std::vector<size_t> mBrowseHistory;                          // the plots shown, the one shown last at the end (each once)
  std::optional<std::pair<int32_t, int32_t>> mBrowsePosition;  // the top left corner of the browsing window
  // modes "show" and "spread": plot (unique name) -> the log scales switched in its window with key l, per pad and axis
  std::map<std::string, std::map<std::pair<uint8_t, char>, bool>> mWindowLogScales;
  std::map<std::string, logger::warning_memory_t> mWindowWarnings;  // modes "show" and "spread": plot (unique name) -> the warnings given for it
  int32_t mWindowOffsetY{};
  std::optional<bool> mHasDisplay;  // a graphical display is available (required for modes "show", "spread" and "macro"), determined by the first GeneratePlots in such a mode
};

}  // end namespace SciRooPlot
#endif  // SRC_WINDOWBROWSER_H_

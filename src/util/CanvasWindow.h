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

#ifndef SRC_UTIL_CANVASWINDOW_H_
#define SRC_UTIL_CANVASWINDOW_H_

#include <cstdint>
#include <string>

class TCanvas;
class TRootCanvas;

namespace SciRooPlot::util
{
//**************************************************************************************************
/**
 * The window of a canvas in ROOT's classic graphics (none in batch mode and for the web canvas). ROOT loads its library of windows
 * (libGui) with the first window; called through the interpreter, its functions do not make every program using SciRooPlot load it:
 * that starts the interpreter and connects to the display, which takes longer than all srp does for most commands.
 */
//**************************************************************************************************
class CanvasWindow
{
 public:
  explicit CanvasWindow(const TCanvas& canvas);
  explicit operator bool() const { return mWindow; }

  void Unmap() { Call("UnmapWindow"); }
  bool IsMapped() const;
  int32_t GetY() const;
  void Resize(int32_t width, int32_t height);
  // fits the window to the size of its canvas
  void FitCanvas() { Call("FitCanvas"); }
  // closing the window hides it and calls this slot of the canvas, instead of deleting both
  void HideOnClose(TCanvas* canvas, const char* slot);

 private:
  void Call(const char* function, const std::string& arguments = "");
  TRootCanvas* mWindow{nullptr};
};
}  // end namespace SciRooPlot::util

#endif  // SRC_UTIL_CANVASWINDOW_H_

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

#include "util/CanvasWindow.h"

#include <TCanvas.h>
#include <TCanvasImp.h>
#include <TRootCanvas.h>
#include <TVirtualX.h>

#include <fmt/format.h>

#include <string>

using std::string;

namespace SciRooPlot::util
{
CanvasWindow::CanvasWindow(const TCanvas& canvas)
{
  // not a cast to TRootCanvas, which needs the library
  const auto* window = dynamic_cast<const TObject*>(canvas.GetCanvasImp());
  if (window && window->InheritsFrom("TRootCanvas")) mWindow = static_cast<TRootCanvas*>(canvas.GetCanvasImp());
}
void CanvasWindow::Call(const char* function, const string& arguments)
{
  mWindow->Execute(function, arguments.data());
}
bool CanvasWindow::IsMapped() const
{
  WindowAttributes_t attributes{};
  gVirtualX->GetWindowAttributes(mWindow->GetId(), attributes);
  return attributes.fMapState != kIsUnmapped;
}
int32_t CanvasWindow::GetY() const
{
  return mWindow->GetY();
}
void CanvasWindow::Resize(int32_t width, int32_t height)
{
  Call("Resize", fmt::format("{}, {}", width, height));
}
void CanvasWindow::HideOnClose(TCanvas* canvas, const char* slot)
{
  Call("DontCallClose");
  mWindow->Connect("CloseWindow()", "TCanvas", canvas, slot);
  mWindow->Connect("CloseWindow()", "TRootCanvas", mWindow, "UnmapWindow()");
}
}  // namespace SciRooPlot::util

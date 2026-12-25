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

#include "util/PaintCommand.h"

#include "SciRooPlot/Logger.h"

#include <TCanvas.h>
#include <TInterpreter.h>
#include <TVirtualPad.h>

#include <map>
#include <string>

using std::string;

namespace SciRooPlot::util
{
PaintCommand::PaintCommand(const string& name, const string& webCommand, const string& command)
  : TExec(name.data(), fmt::format("if (gPad->GetCanvas()->IsWeb()) {{ {} }}{}", webCommand, (command.empty()) ? "" : fmt::format(" else {{ {} }}", command)).data()),
    mHasWebCommand(true),
    mCommand(command)
{
}

//**************************************************************************************************
/**
 * Runs the command, compiled as a function the first time any object with this command runs.
 */
//**************************************************************************************************
void PaintCommand::Exec(const char* command)
{
  using function_t = void (*)();
  static std::map<string, function_t> functions;
  const bool isWeb = gPad && gPad->GetCanvas() && gPad->GetCanvas()->IsWeb();
  const string code = (mHasWebCommand && !isWeb) ? mCommand : GetTitle();
  if (command && *command) {
    TExec::Exec(command);
    return;
  }
  if (code.empty()) return;
  auto entry = functions.find(code);
  if (entry == functions.end()) {
    const string name = fmt::format("SciRooPlotPaintCommand{}", functions.size());
    const bool compiled = gInterpreter->Declare(fmt::format("extern \"C\" void {}() {{ {} }}", name, code).data());
    entry = functions.emplace(code, (compiled) ? reinterpret_cast<function_t>(gInterpreter->FindSym(name.data())) : nullptr).first;
  }
  if (entry->second) {
    entry->second();
  } else {
    TExec::Exec();
  }
}

}  // namespace SciRooPlot::util

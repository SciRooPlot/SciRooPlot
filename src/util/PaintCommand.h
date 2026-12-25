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

#ifndef SRC_UTIL_PAINTCOMMAND_H_
#define SRC_UTIL_PAINTCOMMAND_H_

#include <TExec.h>

#include <string>

namespace SciRooPlot::util
{
// A TExec whose command is compiled once per program: a TExec sends its command to the interpreter at every paint, which takes some
// milliseconds and some 10 kB that ROOT never frees. To ROOT it is a TExec, as which it is also written to files and macros.
class PaintCommand : public TExec
{
 public:
  PaintCommand(const std::string& name, const std::string& command) : TExec(name.data(), command.data()) {}
  // for a canvas in a web browser and for any other (empty: nothing to do there): only the command of the canvas painted is compiled
  PaintCommand(const std::string& name, const std::string& webCommand, const std::string& command);
  void Exec(const char* command = "") override;

 private:
  bool mHasWebCommand{};
  std::string mCommand;  // for the other canvases, if there is one for the web
};

}  // namespace SciRooPlot::util

#endif  // SRC_UTIL_PAINTCOMMAND_H_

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

#ifndef SRC_PLACEHOLDERS_H_
#define SRC_PLACEHOLDERS_H_

#include <functional>
#include <optional>
#include <string>

#include "PlotPainter.h"

class TNamed;

namespace SciRooPlot
{
//**************************************************************************************************
/**
 * The placeholders of labels and texts (<mean>, <entries[d]>, <mean:2@1>, ...): replaced by the values of the data the painter of the plot
 * drew. Made for each label from that painter.
 */
//**************************************************************************************************
class Placeholders
{
 public:
  explicit Placeholders(const PlotPainter& painter) : mPainter(painter) {}
  // rowData: the data of a legend row; findData (for texts): the data a placeholder names (<mean:2>, <mean:1@4>), by number and pad
  void Replace(std::string& str, TNamed* rowData, const std::function<TNamed*(uint16_t, const std::optional<uint8_t>&)>& findData = {}) const;

 private:
  const PlotPainter& mPainter;
};
}  // end namespace SciRooPlot
#endif  // SRC_PLACEHOLDERS_H_

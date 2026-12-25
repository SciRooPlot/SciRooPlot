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

#ifndef SRC_DATASUM_H_
#define SRC_DATASUM_H_

#include <memory>
#include <optional>
#include <string>

class TObject;

namespace SciRooPlot
{
// Adds data of the same name from a further input to sum: histograms, profiles, efficiencies and histograms of many dimensions with the
// same axes. Returns why the two cannot be added (nullopt: added). Counts stored as integers of up to 32 bits are summed as double_t.
std::optional<std::string> add_data(std::unique_ptr<TObject>& sum, TObject& further);
}  // end namespace SciRooPlot
#endif  // SRC_DATASUM_H_

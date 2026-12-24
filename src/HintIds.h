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

#ifndef SRC_HINTIDS_H_
#define SRC_HINTIDS_H_

#include <array>
#include <string_view>

namespace SciRooPlot
{
// the ids of the hints, printed after each hint: Pad::AcceptHint takes them (a test checks that every hint given has its id here)
inline constexpr std::array kHintIds{
  std::string_view{"bin-widths-differ"},
  std::string_view{"box-at-log-edge"},
  std::string_view{"box-beyond-pad"},
  std::string_view{"box-in-3d"},
  std::string_view{"box-near-ticks"},
  std::string_view{"box-on-box"},
  std::string_view{"box-on-data"},
  std::string_view{"box-on-polar"},
  std::string_view{"box-on-ticks"},
  std::string_view{"box-too-large"},
  std::string_view{"box-touches-data"},
  std::string_view{"boxes-misaligned"},
  std::string_view{"close-colours"},
  std::string_view{"code-name"},
  std::string_view{"colour-scale-edge"},
  std::string_view{"covered-data"},
  std::string_view{"crowded-labels"},
  std::string_view{"cut-tail"},
  std::string_view{"data-alike"},
  std::string_view{"data-cut-off"},
  std::string_view{"distorted-ellipse"},
  std::string_view{"dot-marker"},
  std::string_view{"duplicate-rows"},
  std::string_view{"empty-box"},
  std::string_view{"empty-headroom"},
  std::string_view{"error-bars-cut"},
  std::string_view{"faint-colour"},
  std::string_view{"few-labels"},
  std::string_view{"flat-data"},
  std::string_view{"function-not-drawn"},
  std::string_view{"graph-without-errors"},
  std::string_view{"hidden-labels"},
  std::string_view{"hollow-fill"},
  std::string_view{"ignored-setting"},
  std::string_view{"inconsistent-look"},
  std::string_view{"invisible-data"},
  std::string_view{"latex-syntax"},
  std::string_view{"legend-order"},
  std::string_view{"legend-two-rows"},
  std::string_view{"log-no-power"},
  std::string_view{"log-one-power"},
  std::string_view{"log-x"},
  std::string_view{"log-y"},
  std::string_view{"long-title"},
  std::string_view{"look-across-plots"},
  std::string_view{"marker-line-colours"},
  std::string_view{"markers-in-error-bars"},
  std::string_view{"merging-markers"},
  std::string_view{"midpoint-bins"},
  std::string_view{"narrow-x"},
  std::string_view{"no-colour-scale"},
  std::string_view{"no-effect"},
  std::string_view{"no-free-space"},
  std::string_view{"no-legend"},
  std::string_view{"object-name"},
  std::string_view{"outliers-set-range"},
  std::string_view{"overlapping-x-errors"},
  std::string_view{"points-on-frame"},
  std::string_view{"reference-line-colour"},
  std::string_view{"reference-line-on-frame"},
  std::string_view{"repeated-words"},
  std::string_view{"shape-at-log-edge"},
  std::string_view{"shapes-on-polar"},
  std::string_view{"small-markers"},
  std::string_view{"small-text"},
  std::string_view{"squeezed-panel"},
  std::string_view{"title-across-plots"},
  std::string_view{"title-beyond-pad"},
  std::string_view{"unsorted-graph"},
  std::string_view{"untitled-axis"},
  std::string_view{"y-range-cut"},
};
}  // end namespace SciRooPlot
#endif  // SRC_HINTIDS_H_

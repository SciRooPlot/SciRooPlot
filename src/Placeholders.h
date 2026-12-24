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
#include <regex>
#include <string>

#include "PlotPainter.h"

class TGraph;
class TGraph2D;
class TH1;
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
  // a placeholder of numbers as found in the label: its text, its word and its range in x ((min,max), either end may be left out)
  struct placeholder_t {
    std::string text;
    std::string word;
    bool hasRange{};
    std::optional<double_t> rangeMin;
    std::optional<double_t> rangeMax;
  };
  static void WarnInvalid(const std::string& str, const std::regex& placeholderRegex, const std::regex& wordRegex);
  std::string Text(const std::string& word, TNamed* drawn) const;  // <name>, <source>, <projection>, <selection>
  std::optional<double_t> HistValue(const placeholder_t& placeholder, TH1* hist) const;
  std::optional<double_t> FitValue(const std::string& placeholder, const std::string& word, const std::string& parameter, TNamed* drawn) const;
  std::optional<double_t> GraphValue(const placeholder_t& placeholder, TGraph* graph) const;
  std::optional<double_t> Graph2DValue(const placeholder_t& placeholder, TGraph2D* graph2d) const;
  static std::string Formatted(double_t value, const std::string& given, const std::string& placeholder);

  const PlotPainter& mPainter;
};
}  // end namespace SciRooPlot
#endif  // SRC_PLACEHOLDERS_H_

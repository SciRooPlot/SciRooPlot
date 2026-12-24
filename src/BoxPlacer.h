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

#ifndef SRC_BOXPLACER_H_
#define SRC_BOXPLACER_H_

#include <TPad.h>

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "PlotPainter.h"

namespace SciRooPlot
{
//**************************************************************************************************
/**
 * Places the boxes of a pad (legends, texts, statistics boxes, images): at the position set for them, or automatically into free space of
 * the frame, found on a grid of the cells occupied by what is drawn. Made for each placement from the painter of the plot.
 */
//**************************************************************************************************
class BoxPlacer
{
 public:
  explicit BoxPlacer(const PlotPainter& painter) : mPainter(painter) {}
  static std::pair<double_t, double_t> SizeUnit(coordinates_t coordinates, const TVirtualPad* pad);  // the NDC of a size of 1 set for a box
  // placement: of a box placed automatically; x, y: the position set for it otherwise
  std::pair<double_t, double_t> PlaceBox(const std::optional<box_placement_t>& placement, double_t x, double_t y, coordinates_t coordinates, TPad* pad, double_t widthNDC, double_t heightNDC, double_t borderX, double_t borderY, const std::string& boxType) const;
  static std::pair<double_t, double_t> PositionToSet(coordinates_t coordinates, TPad* pad, double_t x, double_t y);  // of a box, for an upper left corner in NDC
  static bool BeyondPad(double_t upperLeftX, double_t upperLeftY, double_t widthNDC, double_t heightNDC);
  bool CoversData(TPad* pad, double_t lowerLeftX, double_t lowerLeftY, double_t width, double_t height, bool touching = false) const;
  std::array<double_t, 4> FreeAreaInFrame(TPad* pad, double_t distanceToFrame = 1.9) const;
  // how much of the height of the frame the data takes up (from its lower edge to the highest point drawn), and by what factor the data
  // could be stretched upwards before it meets the boxes above it or the room to be left below the upper edge
  struct headroom_t {
    double_t height{};
    double_t stretch{};
  };
  std::optional<headroom_t> Headroom(TPad* pad) const;
  bool FindFreeSpace(TPad* pad, const std::array<double_t, 4>& freeArea, double_t width, double_t height, box_placement_t placement, double_t& lowerLeftX, double_t& lowerLeftY, bool& coversData) const;

 private:
  double_t RoomForBox(TPad* pad, const std::array<double_t, 4>& freeArea, double_t width, double_t share) const;
  // the cells of a grid over a pad occupied by what is drawn, by kind: bit 1 for objects, bit 2 for filled bins of maps (a box goes on top
  // of a map only if there is no other room), bit 3 for boxes placed before (avoided also by a box that has to go on top of the data),
  // bit 4 for shapes (avoided like objects, but no data a box covers)
  struct occupancy_t {
    static constexpr uint8_t kObject{1u}, kMap{2u}, kBox{4u}, kShape{8u};
    int32_t nx{};
    int32_t ny{};
    std::vector<uint8_t> blocked;
  };
  struct occupancy_marker_t;  // the grid of OccupiedCells and how it is marked (BoxPlacer.cpp)
  occupancy_t OccupiedCells(TPad* pad) const;
  void FindBoxPosition(TPad* pad, double_t width, double_t height, box_placement_t placement, const std::string& boxType, double_t& lowerLeftX, double_t& lowerLeftY) const;

  const PlotPainter& mPainter;
};

}  // end namespace SciRooPlot
#endif  // SRC_BOXPLACER_H_

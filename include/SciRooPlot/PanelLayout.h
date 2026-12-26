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

#ifndef INCLUDE_SCIROOPLOT_PANELLAYOUT_H_
#define INCLUDE_SCIROOPLOT_PANELLAYOUT_H_

#include <cmath>
#include <cstdint>
#include <vector>

namespace SciRooPlot
{
class Plot;

//**************************************************************************************************
/**
 * One axis frame of a layout. Sizes are given in units of the standard panel (see PanelLayout::SetPanelSize).
 */
//**************************************************************************************************
class Panel
{
 public:
  explicit Panel(double_t width = 1., double_t height = 1.);  // width and height, 1 is a standard panel
  Panel& ColorScale();                                        // leaves room for a colour scale on the right
  // covers several columns or rows of the grid: listed once, where it starts, and left out in the rows below; its size follows from what it covers
  Panel& Span(uint8_t columns, uint8_t rows = 1);
  Panel& SpacingAbove(double_t pixel);  // space to the touching panels above, pixels (default: that of the layout)
  Panel& SpacingLeft(double_t pixel);   // space to the touching panels on the left, pixels (default: that of the layout)

 private:
  friend class PanelLayout;
  friend Panel Gap();
  friend Panel Empty();
  friend Panel Empty(double_t width, double_t height);
  friend Panel Hole();
  friend Panel Hole(double_t width, double_t height);
  friend Panel ColorScale();
  friend Panel ColorScale(uint8_t padID);
  bool IsPanel() const { return !mEmpty && !mScaleCell; }  // a panel with axes (no empty cell, no colour scale)
  double_t mWidth{1.};
  double_t mHeight{1.};
  double_t mSpacingAbove{-1.};  // negative: the spacing of the layout
  double_t mSpacingLeft{-1.};
  uint8_t mColumns{1};
  uint8_t mRows{1};
  bool mSized{true};  // the size takes part in defining the widths of the columns and heights of the rows
  bool mColorScale{false};
  bool mGap{false};
  bool mEmpty{false};
  bool mHole{false};  // an empty cell without pad
  bool mScaleCell{false};
  uint8_t mScaleOf{};  // 0: the panel to the left
};

// separates panels, which then keep their own axes: between the panels of a row, or as only cell of a row
Panel Gap();

// cell without axes, a pad for texts; the panels around it show their axes towards it
Panel Empty();
// as Empty, with a size of its own, e.g. a strip for a legend above three panels: Empty(1, 0.25).Span(3)
Panel Empty(double_t width, double_t height);

// as Empty, but without a pad (it takes no pad number)
Panel Hole();
// as Hole, with a size of its own
Panel Hole(double_t width, double_t height);

// cell with one colour scale for all panels sharing the z axis (Plot::ShareAxis) with the panel on its left, or for that panel alone
Panel ColorScale();
// as ColorScale, for the pad with this number
Panel ColorScale(uint8_t padID);

//**************************************************************************************************
/**
 * Arrangement of panels (rows from top to bottom, panels from left to right) and the lengths of the
 * standard plot. All lengths are pixels of the plot at scale 1 (see srp screenscale and srp bitmapscale);
 * a plot made from a layout has them in every panel, so that plots of different layouts look the same.
 * Panels that touch share the axis between them (Plot::ShareAxis: x within a column, y within a row) and their inner labels and
 * titles are hidden (a 3d view or a polar drawing shares no axis and keeps its own; a flat panel beside one keeps them hidden, with a
 * hint); the outer title of a row (x) or column (y) of touching panels is drawn once for all of them (SetCommonTitles).
 * All panels of a column share the width, all panels of a row the height (cells spanning several columns or rows excepted).
 * The pads of the resulting plot are numbered in reading order, gaps and holes have no pad.
 * Lengths are floating-point pixels of the canvas (the unit of ROOT's line widths and pixel fonts), the defaults are
 * the proportions of the standard 788 x 788 pixel plot: text 0.04 x 788 = 31.52 pixel, axis titles 0.05 x 788 = 39.4, ...
 * Note that ROOT renders text with whole-pixel font sizes (0.92 x size, rounded), so text sizes that differ by less
 * than a pixel can render identically or jump by one pixel.
 */
//**************************************************************************************************
class PanelLayout
{
 public:
  explicit PanelLayout(std::vector<std::vector<Panel>> rows = {{Panel()}});     // rows of panels from top to bottom
  PanelLayout(const PanelLayout& sizes, std::vector<std::vector<Panel>> rows);  // sizes of another layout, other panels

  PanelLayout& SetPanelSize(double_t pixel);                                              // frame of a standard panel, pixels (default: 638)
  PanelLayout& SetMargins(double_t top, double_t bottom, double_t left, double_t right);  // space around the panels, for labels and titles, pixels (default: 32, 118, 118, 32)
  PanelLayout& SetColorScaleMargin(double_t pixel);                                       // space on the right of a panel with colour scale, pixels (default: 268)
  PanelLayout& SetColorScaleOffset(double_t pixel);                                       // distance of the colour scale from the frame, pixels (default: 5.12)
  PanelLayout& SetColorScaleWidth(double_t pixel);                                        // width of the colour scale, pixels (default: 46.08)
  PanelLayout& SetPanelSpacing(double_t pixel);                                           // space between touching panels, which still share their axes, pixels (default: 0)
  PanelLayout& SetTextSize(double_t pixel);                                               // axis labels, legends and texts, pixels (default: 31.52)
  PanelLayout& SetTitleSize(double_t pixel);                                              // axis titles, pixels (default: 39.4)
  PanelLayout& SetTickLength(double_t pixel);                                             // pixels (default: 19.15)
  PanelLayout& SetLabelOffset(double_t pixel);                                            // distance of the labels from the axis, pixels (default: 3.94)
  PanelLayout& SetXTitleOffset(double_t pixel);                                           // distance of the middle of the title from the axis, pixels (default: 63.04)
  PanelLayout& SetYTitleOffset(double_t pixel);                                           // as SetXTitleOffset, 0: next to the widest label (default: 0)
  PanelLayout& SetZTitleOffset(double_t pixel);                                           // distance of the title from the colour scale, pixels, 0: next to the widest label (default: 0)
  PanelLayout& SetLineWidth(float_t width);                                               // pixels (default: 5)
  PanelLayout& SetMarkerSize(float_t size);                                               // 1 is 8 pixels (default: 1.4)
  PanelLayout& SetCommonTitles(bool common = true);                                       // one title for touching panels in a row or column that have the same one (default: on)

 private:
  friend class Panel;
  friend class Plot;
  struct grid_t;  // the arrangement read into a grid (PanelLayout.cpp)
  void ApplyTo(Plot& plot) const;
  grid_t ReadGrid() const;                                  // the cells, their pads and the gaps between them
  void ApplyGeometry(Plot& plot, grid_t& grid) const;       // canvas size, pad positions and the lengths in every pad
  void ApplyLook(Plot& plot, const grid_t& grid) const;     // the look of the shipped plots on pad 0
  void ApplySharing(Plot& plot, const grid_t& grid) const;  // shared axes and common titles of touching panels
  // false (reported) for negative (or zero) values (value: what is set, in messages)
  static bool ValidLength(const char* setter, double_t pixel, bool zeroAllowed, const char* value = "length");
  static bool ValidOffset(const char* setter, double_t pixel);  // false (reported) for NaN and infinity (negative is fine)

  std::vector<std::vector<Panel>> mRows;
  double_t mPanelSize{638.};
  double_t mMarginTop{32.};
  double_t mMarginBottom{118.};
  double_t mMarginLeft{118.};
  double_t mMarginRight{32.};
  double_t mColorScaleMargin{268.};
  double_t mColorScaleOffset{5.12};  // ROOT's colour scale of a 1024 pixel wide pad: 0.005 and 0.045 of the pad width
  double_t mColorScaleWidth{46.08};
  double_t mPanelSpacing{0.};
  double_t mTextSize{31.52};
  double_t mTitleSize{39.4};
  double_t mTickLength{19.15};
  double_t mLabelOffset{3.94};
  double_t mXTitleOffset{63.04};
  double_t mYTitleOffset{0.};
  double_t mZTitleOffset{0.};
  float_t mLineWidth{5.};
  float_t mMarkerSize{1.4};
  bool mCommonTitles{true};
};

}  // end namespace SciRooPlot
#endif  // INCLUDE_SCIROOPLOT_PANELLAYOUT_H_

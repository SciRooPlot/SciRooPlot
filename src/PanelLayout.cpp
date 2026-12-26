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

#include "SciRooPlot/PanelLayout.h"

#include "SciRooPlot/Logger.h"
#include "SciRooPlot/Plot.h"

#include <Rtypes.h>
#include <TAttLine.h>
#include <TAttMarker.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

using std::string;
using std::vector;

namespace SciRooPlot
{

//**************************************************************************************************
/**
 * Constructor from the size of the panel in units of the standard panel.
 */
//**************************************************************************************************
Panel::Panel(double_t width, double_t height) : mWidth(width), mHeight(height)
{
  if (!(width > 0.) || !(height > 0.) || !std::isfinite(width) || !std::isfinite(height)) {
    logger::throw_invalid_argument("Panel sizes must be positive and finite (got {} x {}).", width, height);
  }
}

//**************************************************************************************************
/**
 * User accessors for the panel. A value that cannot be used is reported and ignored.
 */
//**************************************************************************************************
Panel& Panel::ColorScale()
{
  mColorScale = true;
  return *this;
}

Panel& Panel::Span(uint8_t columns, uint8_t rows)
{
  if (columns == 0 || rows == 0) {
    logger::warning("Panel::Span({}, {}) is ignored: a panel spans at least one column and one row.", columns, rows);
    return *this;
  }
  mColumns = columns;
  mRows = rows;
  return *this;
}

Panel& Panel::SpacingAbove(double_t pixel)
{
  if (PanelLayout::ValidLength("Panel::SpacingAbove", pixel, true)) mSpacingAbove = pixel;
  return *this;
}

Panel& Panel::SpacingLeft(double_t pixel)
{
  if (PanelLayout::ValidLength("Panel::SpacingLeft", pixel, true)) mSpacingLeft = pixel;
  return *this;
}

//**************************************************************************************************
/**
 * The special cells of a layout: gaps, empty cells, holes and cells with a colour scale (see PanelLayout.h).
 */
//**************************************************************************************************
Panel Gap()
{
  Panel gap;
  gap.mGap = true;
  gap.mSized = false;
  return gap;
}

Panel Empty()
{
  Panel empty;
  empty.mEmpty = true;
  empty.mSized = false;
  return empty;
}

Panel Empty(double_t width, double_t height)
{
  Panel empty(width, height);
  empty.mEmpty = true;
  return empty;
}

Panel Hole()
{
  Panel hole = Empty();
  hole.mHole = true;
  return hole;
}

Panel Hole(double_t width, double_t height)
{
  Panel hole = Empty(width, height);
  hole.mHole = true;
  return hole;
}

Panel ColorScale()
{
  Panel cell;
  cell.mScaleCell = true;
  cell.mSized = false;
  return cell;
}

Panel ColorScale(uint8_t padID)
{
  if (padID == 0) logger::throw_invalid_argument("ColorScale(padID): the pads are counted from 1.");
  Panel cell = ColorScale();
  cell.mScaleOf = padID;
  return cell;
}

//**************************************************************************************************
/**
 * Constructors from rows of panels, with the standard lengths or those of another layout.
 */
//**************************************************************************************************
PanelLayout::PanelLayout(vector<vector<Panel>> rows) : mRows(std::move(rows)) {}

PanelLayout::PanelLayout(const PanelLayout& sizes, vector<vector<Panel>> rows) : PanelLayout(sizes)
{
  mRows = std::move(rows);
}

//**************************************************************************************************
/**
 * Whether a length can be used: a finite number that is not negative or, where not allowed, zero. Otherwise it is reported and the value
 * set before stays.
 */
//**************************************************************************************************
bool PanelLayout::ValidLength(const char* setter, double_t pixel, bool zeroAllowed, const char* value)
{
  const string what = fmt::format("{} of {}", value, setter);
  if (!Plot::CheckNotNegative(pixel, what)) return false;
  if (zeroAllowed || pixel > 0.) return true;
  logger::warning("The {} ({}) is ignored: it is not positive.", what, Plot::Shown(pixel));
  return false;
}

//**************************************************************************************************
/**
 * Whether an offset or tick length can be used: any finite number, also a negative one (outward ticks, labels inside).
 */
//**************************************************************************************************
bool PanelLayout::ValidOffset(const char* setter, double_t pixel)
{
  return Plot::CheckFinite(pixel, fmt::format("length of {}", setter));
}

//**************************************************************************************************
/**
 * User accessors for the lengths of the layout, in pixels of the plot. A value that cannot be used is reported and ignored.
 */
//**************************************************************************************************
PanelLayout& PanelLayout::SetPanelSize(double_t pixel)
{
  if (ValidLength("PanelLayout::SetPanelSize", pixel, false)) mPanelSize = pixel;
  return *this;
}

PanelLayout& PanelLayout::SetMargins(double_t top, double_t bottom, double_t left, double_t right)
{
  // one invalid margin: none is set (as Pad::SetMargins)
  bool valid = ValidLength("PanelLayout::SetMargins", top, true, "top margin");
  valid = ValidLength("PanelLayout::SetMargins", bottom, true, "bottom margin") && valid;
  valid = ValidLength("PanelLayout::SetMargins", left, true, "left margin") && valid;
  valid = ValidLength("PanelLayout::SetMargins", right, true, "right margin") && valid;
  if (!valid) return *this;
  mMarginTop = top;
  mMarginBottom = bottom;
  mMarginLeft = left;
  mMarginRight = right;
  return *this;
}

PanelLayout& PanelLayout::SetColorScaleMargin(double_t pixel)
{
  if (ValidLength("PanelLayout::SetColorScaleMargin", pixel, true)) mColorScaleMargin = pixel;
  return *this;
}

PanelLayout& PanelLayout::SetColorScaleOffset(double_t pixel)
{
  if (ValidOffset("PanelLayout::SetColorScaleOffset", pixel)) mColorScaleOffset = pixel;
  return *this;
}

PanelLayout& PanelLayout::SetColorScaleWidth(double_t pixel)
{
  if (ValidLength("PanelLayout::SetColorScaleWidth", pixel, true)) mColorScaleWidth = pixel;
  return *this;
}

PanelLayout& PanelLayout::SetPanelSpacing(double_t pixel)
{
  if (ValidLength("PanelLayout::SetPanelSpacing", pixel, true)) mPanelSpacing = pixel;
  return *this;
}

PanelLayout& PanelLayout::SetTextSize(double_t pixel)
{
  if (ValidLength("PanelLayout::SetTextSize", pixel, false)) mTextSize = pixel;
  return *this;
}

PanelLayout& PanelLayout::SetTitleSize(double_t pixel)
{
  if (ValidLength("PanelLayout::SetTitleSize", pixel, false)) mTitleSize = pixel;
  return *this;
}

PanelLayout& PanelLayout::SetTickLength(double_t pixel)
{
  if (ValidOffset("PanelLayout::SetTickLength", pixel)) mTickLength = pixel;
  return *this;
}

PanelLayout& PanelLayout::SetLabelOffset(double_t pixel)
{
  if (ValidOffset("PanelLayout::SetLabelOffset", pixel)) mLabelOffset = pixel;
  return *this;
}

PanelLayout& PanelLayout::SetXTitleOffset(double_t pixel)
{
  if (ValidOffset("PanelLayout::SetXTitleOffset", pixel)) mXTitleOffset = pixel;
  return *this;
}

PanelLayout& PanelLayout::SetYTitleOffset(double_t pixel)
{
  if (ValidOffset("PanelLayout::SetYTitleOffset", pixel)) mYTitleOffset = pixel;
  return *this;
}

PanelLayout& PanelLayout::SetZTitleOffset(double_t pixel)
{
  if (ValidOffset("PanelLayout::SetZTitleOffset", pixel)) mZTitleOffset = pixel;
  return *this;
}

PanelLayout& PanelLayout::SetLineWidth(float_t width)
{
  if (ValidLength("PanelLayout::SetLineWidth", width, true, "line width")) mLineWidth = Plot::RoundWidth(width, "line width of PanelLayout::SetLineWidth");
  return *this;
}

PanelLayout& PanelLayout::SetMarkerSize(float_t size)
{
  if (ValidLength("PanelLayout::SetMarkerSize", size, true, "marker size")) mMarkerSize = size;
  return *this;
}

PanelLayout& PanelLayout::SetCommonTitles(bool common)
{
  mCommonTitles = common;
  return *this;
}

//**************************************************************************************************
/**
 * The arrangement of the layout read into a grid, and the space between its columns and rows.
 */
//**************************************************************************************************
struct PanelLayout::grid_t {
  struct cell_t {
    const Panel* panel;
    size_t row;  // first row and column of its block
    size_t col;
  };
  // space between neighbouring columns and rows: the part belonging to the first pad, the part belonging to the second one,
  // and whether the two panels share the axis between them
  struct separation_t {
    double_t first{};
    double_t second{};
    bool shared{};
  };
  vector<cell_t> cells;           // in reading order: cell i is pad padOf[i]
  vector<vector<int32_t>> owner;  // [row][column]: the cell covering the position (-1: free)
  vector<int8_t> gapAfterColumn;  // gap between column c and c + 1: 1 or 0, -1 while only spanned over
  vector<bool> gapAfterRow;       // gap between row r and r + 1
  vector<uint8_t> padOf;          // the pad numbers of the cells in reading order (0: a hole, no pad)
  size_t nRows = 0;
  size_t nCols = 0;
  // filled by ApplyGeometry
  vector<bool> colOwnScale;  // a column whose panels have a colour scale
  vector<bool> colScale;     // a column of ColorScale() cells
  vector<separation_t> colSep;
  vector<separation_t> rowSep;
};

//**************************************************************************************************
/**
 * Arranges the pads of the plot as the layout gives them and applies the look of the shipped plots.
 */
//**************************************************************************************************
void PanelLayout::ApplyTo(Plot& plot) const
{
  grid_t grid = ReadGrid();
  ApplyGeometry(plot, grid);
  ApplyLook(plot, grid);
  ApplySharing(plot, grid);
}

//**************************************************************************************************
/**
 * Reads the arrangement into a grid and numbers the pads.
 */
//**************************************************************************************************
PanelLayout::grid_t PanelLayout::ReadGrid() const
{
  // read the arrangement into a grid: every listed cell (one pad) covers a block of grid positions, starting at the first
  // position of its row that no cell spanning down from a row above covers; rows containing only gaps separate grid rows
  grid_t grid;
  auto& cells = grid.cells;
  auto& owner = grid.owner;
  auto& gapAfterColumn = grid.gapAfterColumn;
  auto& gapAfterRow = grid.gapAfterRow;
  auto& nRows = grid.nRows;
  auto& nCols = grid.nCols;
  bool pendingRowGap = false;
  for (size_t r = 0; r < mRows.size(); ++r) {
    const auto& row = mRows[r];
    if (row.empty()) logger::throw_invalid_argument("Layout: row {} is empty.", r + 1);
    const bool gapRow = std::all_of(row.begin(), row.end(), [](const Panel& cell) { return cell.mGap; });
    if (gapRow) {
      if (nRows == 0) logger::throw_invalid_argument("Layout: the first row must contain panels.");
      if (pendingRowGap) logger::throw_invalid_argument("Layout: two gap rows after row {}.", nRows);
      pendingRowGap = true;
      continue;
    }
    const size_t gridRow = nRows++;
    if (gridRow > 0) gapAfterRow.push_back(pendingRowGap);
    pendingRowGap = false;
    if (owner.size() <= gridRow) owner.emplace_back();
    auto isFree = [&](size_t col) { return col >= owner[gridRow].size() || owner[gridRow][col] < 0; };
    vector<size_t> gaps;  // columns after which this row lists a gap
    size_t col = 0;
    bool lastWasGap = true;
    for (const auto& cell : row) {
      if (cell.mGap) {
        if (lastWasGap) logger::throw_invalid_argument("Layout: row {} has a gap at its beginning or two gaps in a row.", r + 1);
        gaps.push_back(col - 1);
        lastWasGap = true;
        continue;
      }
      lastWasGap = false;
      while (!isFree(col))
        ++col;
      const auto index = static_cast<int32_t>(cells.size());
      cells.push_back({&cell, gridRow, col});
      for (size_t rr = gridRow; rr < gridRow + cell.mRows; ++rr) {
        if (owner.size() <= rr) owner.emplace_back();
        if (owner[rr].size() < col + cell.mColumns) owner[rr].resize(col + cell.mColumns, -1);
        for (size_t cc = col; cc < col + cell.mColumns; ++cc) {
          if (owner[rr][cc] >= 0) logger::throw_invalid_argument("Layout: a cell of row {} overlaps a cell spanning down from a row above.", r + 1);
          owner[rr][cc] = index;
        }
      }
      col += cell.mColumns;
    }
    if (gridRow == 0) {
      nCols = owner[0].size();
      gapAfterColumn.assign(nCols - 1, -1);
    }
    auto& positions = owner[gridRow];
    const auto covered = std::count_if(positions.begin(), positions.end(), [](int32_t index) { return index >= 0; });
    if (positions.size() > nCols || static_cast<size_t>(covered) != nCols) {
      logger::throw_invalid_argument("Layout: row {} covers {} columns, the first row {}.", r + 1, std::max(positions.size(), static_cast<size_t>(covered)), nCols);
    }
    if (!gaps.empty() && gaps.back() + 1 >= nCols) logger::throw_invalid_argument("Layout: row {} ends with a gap.", r + 1);
    // the gaps must be at the same places in all rows; a row tells for the boundaries right of the cells it lists
    for (size_t c = 0; c + 1 < nCols; ++c) {
      if (positions[c] == positions[c + 1] || cells[positions[c]].row != gridRow) continue;
      const int8_t gap = std::find(gaps.begin(), gaps.end(), c) != gaps.end() ? 1 : 0;
      if (gapAfterColumn[c] >= 0 && gapAfterColumn[c] != gap) {
        logger::throw_invalid_argument("Layout: the gaps of row {} are not at the same places as in the rows above.", r + 1);
      }
      gapAfterColumn[c] = gap;
    }
  }
  if (nRows == 0) logger::throw_invalid_argument("Layout: no panels.");
  if (pendingRowGap) logger::throw_invalid_argument("Layout: the last row must contain panels.");
  if (owner.size() > nRows) logger::throw_invalid_argument("Layout: a cell spans below the last row.");
  // the pad numbers of the cells in reading order (0: a hole, no pad)
  auto& padOf = grid.padOf;
  padOf.assign(cells.size(), 0);
  size_t nPads = 0;
  for (size_t i = 0; i < cells.size(); ++i) {
    if (cells[i].panel->mHole) continue;
    if (++nPads > std::numeric_limits<uint8_t>::max()) {
      logger::throw_invalid_argument("Layout: more than {} pads.", std::numeric_limits<uint8_t>::max());
    }
    padOf[i] = static_cast<uint8_t>(nPads);
  }
  return grid;
}

//**************************************************************************************************
/**
 * Computes the canvas size and the pads of the plot from the arrangement and the lengths of the layout.
 *
 * The lengths of the layout are pixels of the canvas, while ROOT defines most of them relative to the
 * pad (see TAttText::Modify and TGaxis::PaintAxis): text sizes as fractions of the smaller pad side,
 * tick lengths as fractions of the axis length drawn perpendicular to it (i.e. in pixels scaled by the
 * pad aspect ratio), label and title offsets as fractions of the pad size perpendicular to the axis
 * (title offsets additionally in units of 1.6 x title size). All of these are converted per pad from its
 * size in pixels, such that they have the same length in every panel (also the distance and the width of the colour
 * scale, fractions of the pad width in ROOT). Line widths and marker sizes are
 * pixels in ROOT already and taken over as they are. All edges are rounded to whole pixels before any
 * fraction is computed, so that neighbouring panels line up exactly.
 */
//**************************************************************************************************
void PanelLayout::ApplyGeometry(Plot& plot, grid_t& grid) const
{
  using separation_t = grid_t::separation_t;
  const auto& cells = grid.cells;
  const auto& owner = grid.owner;
  const auto& padOf = grid.padOf;
  const auto& gapAfterColumn = grid.gapAfterColumn;
  const auto& gapAfterRow = grid.gapAfterRow;
  const size_t nRows = grid.nRows;
  const size_t nCols = grid.nCols;
  // sizes of the columns and rows in pixels, from the cells that cover a single one (and whether a column has a colour scale,
  // of its panels or as ColorScale() cells: these have the width of the room of a colour scale)
  vector<double_t> colWidth(nCols, 0.);
  vector<double_t> rowHeight(nRows, 0.);
  auto& colOwnScale = grid.colOwnScale;
  auto& colScale = grid.colScale;
  colOwnScale.assign(nCols, false);
  colScale.assign(nCols, false);
  for (const auto& [cell, r, c] : cells) {
    if (cell->mScaleCell) {
      if (cell->mColumns > 1) logger::throw_invalid_argument("Layout: a ColorScale() cell spans one column (row {}, column {}).", r + 1, c + 1);
      colScale[c] = true;
      colWidth[c] = mColorScaleMargin;
    }
  }
  for (const auto& [cell, r, c] : cells) {
    if (cell->mColorScale) colOwnScale[c + cell->mColumns - 1] = true;
    if (cell->IsPanel()) {
      for (size_t cc = c; cc < c + cell->mColumns; ++cc) {
        if (colScale[cc]) logger::throw_invalid_argument("Layout: column {} holds a ColorScale() cell and a panel.", cc + 1);
      }
    }
    if (!cell->mSized) continue;
    // a ColorScale() column has the width of the scale: an empty cell or hole there only sets the row height
    if (cell->mColumns == 1 && !colScale[c]) {
      const double_t width = cell->mWidth * mPanelSize;
      if (colWidth[c] == 0.) {
        colWidth[c] = width;
      } else if (std::abs(colWidth[c] - width) > 1e-6) {
        logger::throw_invalid_argument("Layout: the panels of column {} have different widths.", c + 1);
      }
    }
    if (cell->mRows == 1) {
      const double_t height = cell->mHeight * mPanelSize;
      if (rowHeight[r] == 0.) {
        rowHeight[r] = height;
      } else if (std::abs(rowHeight[r] - height) > 1e-6) {
        logger::throw_invalid_argument("Layout: the panels of row {} have different heights.", r + 1);
      }
    }
  }
  for (size_t c = 0; c < nCols; ++c) {
    if (colWidth[c] == 0. && colScale[c]) logger::throw_invalid_argument("Layout: the ColorScale() cell of column {} has no width (SetColorScaleMargin is 0).", c + 1);
    if (colWidth[c] == 0.) logger::throw_invalid_argument("Layout: column {} has no width: it holds only empty cells without size or cells spanning further columns.", c + 1);
  }
  for (size_t r = 0; r < nRows; ++r) {
    if (rowHeight[r] == 0.) logger::throw_invalid_argument("Layout: row {} has no height: it holds only empty cells without size or cells spanning further rows.", r + 1);
  }

  auto& colSep = grid.colSep;
  auto& rowSep = grid.rowSep;
  colSep.resize(nCols > 1 ? nCols - 1 : 0);
  rowSep.resize(nRows > 1 ? nRows - 1 : 0);
  // the space between touching panels at each boundary: the one the cells along it give (Panel::SpacingLeft, SpacingAbove), else SetPanelSpacing
  vector<double_t> colSpacing(colSep.size(), -1.);
  vector<double_t> rowSpacing(rowSep.size(), -1.);
  auto takeSpacing = [](vector<double_t>& spacings, double_t given, size_t index, const char* setter, size_t r, size_t c) {
    if (given < 0.) return;
    if (index == 0) logger::throw_invalid_argument("Layout: {} of the cell in row {}, column {}: there is no cell on that side.", setter, r + 1, c + 1);
    double_t& spacing = spacings[index - 1];
    if (spacing >= 0. && spacing != given) {
      logger::throw_invalid_argument("Layout: {}({}) of the cell in row {}, column {}: another cell along the same boundary gives {}.", setter, given, r + 1, c + 1, spacing);
    }
    spacing = given;
  };
  for (const auto& [cell, r, c] : cells) {
    takeSpacing(colSpacing, cell->mSpacingLeft, c, "SpacingLeft", r, c);
    takeSpacing(rowSpacing, cell->mSpacingAbove, r, "SpacingAbove", r, c);
  }
  auto touching = [this](double_t spacing) {
    const double_t half = (spacing < 0. ? mPanelSpacing : spacing) / 2.;
    return separation_t{half, half, true};
  };
  for (size_t c = 0; c + 1 < nCols; ++c) {
    if (gapAfterColumn[c] == 1) {
      colSep[c] = separation_t{colOwnScale[c] ? mColorScaleMargin : mMarginRight, mMarginLeft, false};
    } else if (colScale[c + 1]) {
      // the cell of a colour scale holds its room: it starts at the frames on its left, after the own scale of a panel there
      colSep[c] = separation_t{colOwnScale[c] ? mColorScaleMargin : 0., 0., false};
    } else if (colScale[c]) {
      colSep[c] = separation_t{0., mMarginLeft, false};
    } else if (colOwnScale[c]) {
      colSep[c] = separation_t{mColorScaleMargin, mMarginLeft, false};
    } else {
      colSep[c] = touching(colSpacing[c]);
    }
    if (!colSep[c].shared && colSpacing[c] >= 0.) {
      logger::throw_invalid_argument("Layout: SpacingLeft in column {}: a gap or a colour scale lies left of it, the space is for touching panels.", c + 2);
    }
  }
  for (size_t r = 0; r + 1 < nRows; ++r) {
    rowSep[r] = gapAfterRow[r] ? separation_t{mMarginBottom, mMarginTop, false} : touching(rowSpacing[r]);
    if (gapAfterRow[r] && rowSpacing[r] >= 0.) logger::throw_invalid_argument("Layout: SpacingAbove in row {}: a gap lies above it, the space is for touching panels.", r + 2);
  }

  // edges of the axis frames and boundaries between the pads, rounded to pixels (x from the left, y from the top)
  auto edges = [](double_t lowMargin, const vector<double_t>& sizes, const vector<separation_t>& separations, double_t highMargin,
                  vector<double_t>& low, vector<double_t>& high, vector<double_t>& boundary) {
    double_t pos = lowMargin;
    for (size_t i = 0; i < sizes.size(); ++i) {
      pos = std::round(pos);  // each size rounded on its own: equal panels get equal frames
      low.push_back(pos);
      pos += std::round(sizes[i]);
      high.push_back(pos);
      if (i + 1 < sizes.size()) {
        boundary.push_back(std::round(pos + separations[i].first));
        pos += separations[i].first + separations[i].second;
      }
    }
    return std::round(pos + highMargin);
  };
  vector<double_t> frameLeft, frameRight, boundaryX;
  vector<double_t> frameTop, frameBottom, boundaryY;
  const double_t canvasWidth = edges(mMarginLeft, colWidth, colSep, colScale.back() ? 0. : (colOwnScale.back() ? mColorScaleMargin : mMarginRight), frameLeft, frameRight, boundaryX);
  const double_t canvasHeight = edges(mMarginTop, rowHeight, rowSep, mMarginBottom, frameTop, frameBottom, boundaryY);
  constexpr double_t kMaxSide{32767.};  // of a canvas, in pixels
  if (!(canvasWidth <= kMaxSide && canvasHeight <= kMaxSide)) {
    logger::throw_invalid_argument("Layout: the plot would be {:g} x {:g} pixels, a side of it can be at most {:g}.", canvasWidth, canvasHeight, kMaxSide);
  }
  plot.SetDimensions(static_cast<int32_t>(canvasWidth), static_cast<int32_t>(canvasHeight), true);

  // one pad per cell except holes, numbered in reading order
  struct neighbors_t {
    bool panel{};  // a panel touches this side
    bool empty{};  // an empty cell touches this side
    bool scale{};  // a ColorScale() cell touches this side
  };
  auto neighbors = [&](size_t r0, size_t r1, size_t c0, size_t c1) {  // the cells covering the given block of positions
    neighbors_t side;
    for (size_t r = r0; r <= r1; ++r) {
      for (size_t c = c0; c <= c1; ++c) {
        const Panel* other = cells[owner[r][c]].panel;
        (other->mScaleCell ? side.scale : (other->mEmpty ? side.empty : side.panel)) = true;
      }
    }
    return side;
  };
  auto rightMargin = [&](size_t col) { return colOwnScale[col] ? mColorScaleMargin : mMarginRight; };  // room right of a frame for labels or the colour scale
  const bool singlePanel = (nRows == 1 && nCols == 1);
  for (size_t i = 0; i < cells.size(); ++i) {
    const auto& [cell, r0, c0] = cells[i];
    if (cell->mHole) continue;
    const uint8_t padID = padOf[i];
    const size_t r1 = r0 + cell->mRows - 1;
    const size_t c1 = c0 + cell->mColumns - 1;
    const neighbors_t left = (c0 > 0) ? neighbors(r0, r1, c0 - 1, c0 - 1) : neighbors_t{};
    const neighbors_t right = (c1 + 1 < nCols) ? neighbors(r0, r1, c1 + 1, c1 + 1) : neighbors_t{};
    const neighbors_t above = (r0 > 0) ? neighbors(r0 - 1, r0 - 1, c0, c1) : neighbors_t{};
    const neighbors_t below = (r1 + 1 < nRows) ? neighbors(r1 + 1, r1 + 1, c0, c1) : neighbors_t{};
    // a pad reaches to the canvas edge on the outside and to the boundary towards its neighbours; next to empty cells only
    // a panel keeps the margin for its labels, and an empty cell gets what the labels of the panels around it do not need
    double_t x0{}, x1{}, y0{}, y1{};
    if (cell->mScaleCell) {
      x0 = frameLeft[c0];
      x1 = frameRight[c1];
      y0 = (r0 == 0) ? 0. : (!above.panel ? frameTop[r0] - mMarginTop : boundaryY[r0 - 1]);
      y1 = (r1 + 1 == nRows) ? canvasHeight : (!below.panel ? frameBottom[r1] + mMarginBottom : boundaryY[r1]);
    } else if (cell->mEmpty) {
      x0 = (c0 == 0) ? 0. : (left.panel ? frameRight[c0 - 1] + rightMargin(c0 - 1) : boundaryX[c0 - 1]);
      x1 = (c1 + 1 == nCols) ? canvasWidth : (right.panel ? frameLeft[c1 + 1] - mMarginLeft : boundaryX[c1]);
      y0 = (r0 == 0) ? 0. : (above.panel ? frameBottom[r0 - 1] + mMarginBottom : boundaryY[r0 - 1]);
      y1 = (r1 + 1 == nRows) ? canvasHeight : (below.panel ? frameTop[r1 + 1] - mMarginTop : boundaryY[r1]);
    } else {
      x0 = (c0 == 0) ? 0. : (!left.panel && !left.scale ? frameLeft[c0] - mMarginLeft : boundaryX[c0 - 1]);
      x1 = (c1 + 1 == nCols) ? canvasWidth : (!right.panel && !right.scale ? std::min(frameRight[c1] + rightMargin(c1), canvasWidth) : boundaryX[c1]);
      y0 = (r0 == 0) ? 0. : (!above.panel ? frameTop[r0] - mMarginTop : boundaryY[r0 - 1]);
      y1 = (r1 + 1 == nRows) ? canvasHeight : (!below.panel ? frameBottom[r1] + mMarginBottom : boundaryY[r1]);
    }
    x0 = std::round(x0);
    x1 = std::round(x1);
    y0 = std::round(y0);
    y1 = std::round(y1);
    if (cell->mEmpty && (x1 <= x0 || y1 <= y0)) {
      // no pad is created, otherwise it would be drawn over the whole plot for lack of a position
      logger::warning("Layout: the empty cell in row {}, column {} leaves no space for pad {}.", r0 + 1, c0 + 1, padID);
      continue;
    }
    Plot::Pad& pad = plot[padID];
    pad.SetPosition(x0 / canvasWidth, 1. - y1 / canvasHeight, x1 / canvasWidth, 1. - y0 / canvasHeight);
    if (cell->mScaleCell) {
      // the scale is drawn along the frames it belongs to (the vertical margins) at the distance of the scale of a panel from its frame
      const double_t width = x1 - x0;
      const double_t height = y1 - y0;
      const double_t minSide = std::min(width, height);
      uint8_t scaleOf = cell->mScaleOf;
      if (scaleOf == 0 && c0 > 0) {
        const auto leftCell = static_cast<size_t>(owner[r0][c0 - 1]);
        if (cells[leftCell].panel->IsPanel()) scaleOf = padOf[leftCell];
      }
      pad.mColorScaleOf = scaleOf;  // 0: no panel to show (warned when drawn)
      pad.SetMargins((frameTop[r0] - y0) / height, (y1 - frameBottom[r1]) / height, 0.f, 0.f);
      pad.SetDefaultTextSize(mTextSize / minSide);
      pad['Z']
        .SetTitleSize(mTitleSize / minSide)
        .SetTitleOffset(mZTitleOffset * minSide / (1.6 * mTitleSize * width))
        .SetLabelOffset(0.005 * (mMarginLeft + mPanelSize + mColorScaleMargin) / width)  // ROOT's 0.005 of the standard pad with a colour scale
        .SetColorScaleOffset(static_cast<float_t>(mColorScaleOffset / width))
        .SetColorScaleWidth(static_cast<float_t>(mColorScaleWidth / width));
      continue;
    }
    if (cell->mEmpty) {
      pad.mIsEmptyCell = true;
      pad.SetDefaultTextSize(mTextSize / std::min(x1 - x0, y1 - y0));
      continue;
    }

    // the sizes of a single panel become the defaults of the plot (pad 0), such that they also apply to pads added by the user
    Plot::Pad& target = singlePanel ? plot[0] : pad;
    const double_t width = x1 - x0;
    const double_t height = y1 - y0;
    const double_t minSide = std::min(width, height);
    const double_t frameWidth = frameRight[c1] - frameLeft[c0];
    const double_t frameHeight = frameBottom[r1] - frameTop[r0];
    target.SetMargins((frameTop[r0] - y0) / height, (y1 - frameBottom[r1]) / height, (frameLeft[c0] - x0) / width, (x1 - frameRight[c1]) / width);
    target.SetDefaultTextSize(mTextSize / minSide);
    // axes shared with a touching panel: labels and title are only shown once (a label next to a panel would run into its frame); the painter
    // hides them in flat frames (a 3d view or a polar drawing shares no axis and shows its own), so they are kept apart from the axis
    // settings: the panels touching below (x) and on the left (y), named in the warning about a flat panel beside a 3d view
    auto touchingPads = [&](size_t rFirst, size_t rLast, size_t cFirst, size_t cLast) {
      vector<uint8_t> pads;
      for (size_t r = rFirst; r <= rLast; ++r) {
        for (size_t c = cFirst; c <= cLast; ++c) {
          const auto other = static_cast<size_t>(owner[r][c]);
          if (cells[other].panel->IsPanel() && std::find(pads.begin(), pads.end(), padOf[other]) == pads.end()) pads.push_back(padOf[other]);
        }
      }
      return pads;
    };
    const bool hideX = below.panel && rowSep[r1].shared;
    const bool hideY = left.panel && colSep[c0 - 1].shared;
    if (hideX) pad.mHiddenNextTo['X'] = touchingPads(r1 + 1, r1 + 1, c0, c1);
    if (hideY) pad.mHiddenNextTo['Y'] = touchingPads(r0, r1, c0 - 1, c0 - 1);
    target['X']
      .SetTickLength(mTickLength * width / (frameWidth * height))
      .SetLabelOffset(mLabelOffset / height);
    target['Y']
      .SetTickLength(mTickLength * height / (frameHeight * width))
      .SetLabelOffset(mLabelOffset / width);
    if (!hideX) target['X'].SetTitleSize(mTitleSize / minSide);  // a hidden title gets it from the layout values where it is shown after all
    if (!hideY) target['Y'].SetTitleSize(mTitleSize / minSide);
    target['Z'].SetTitleSize(mTitleSize / minSide);  // also for the z axis of 3d views in panels without a colour scale
    // kept apart from the axis settings (see PlotPainter): the title offsets of a flat frame (a 3d view places its titles itself), and the look
    // of the colour scale, which for a 3d histogram is the C axis
    target.mLayoutValues.titleSize = static_cast<float_t>(mTitleSize / minSide);
    target.mLayoutValues.titleOffsetX = static_cast<float_t>(mXTitleOffset * minSide / (1.6 * mTitleSize * height));
    target.mLayoutValues.titleOffsetY = static_cast<float_t>((mYTitleOffset != 0.) ? mYTitleOffset * minSide / (1.6 * mTitleSize * width) : 0.);  // 0: automatic
    if (colOwnScale[c1]) {
      target.mLayoutValues.titleOffsetZ = static_cast<float_t>((mZTitleOffset != 0.) ? mZTitleOffset * minSide / (1.6 * mTitleSize * width) : 0.);  // 0: next to the labels
      target.mLayoutValues.colorScaleOffset = static_cast<float_t>(mColorScaleOffset / width);
      target.mLayoutValues.colorScaleWidth = static_cast<float_t>(mColorScaleWidth / width);
    }
    // touching panels of another length share no axis (see below), but the labels between them are hidden all the same
    auto otherLength = [&, cell = cell, r0 = r0, c0 = c0](size_t r, size_t c, bool sameRows) {
      const auto& [other, rr, cc] = cells[owner[r][c]];
      return other->IsPanel() && (sameRows ? (rr != r0 || other->mRows != cell->mRows) : (cc != c0 || other->mColumns != cell->mColumns));
    };
    bool unsharedLeft{}, unsharedBelow{};
    for (size_t r = r0; left.panel && colSep[c0 - 1].shared && r <= r1; ++r)
      unsharedLeft = unsharedLeft || otherLength(r, c0 - 1, true);
    for (size_t c = c0; below.panel && rowSep[r1].shared && c <= c1; ++c)
      unsharedBelow = unsharedBelow || otherLength(r1 + 1, c, false);
    for (const bool isBelow : {false, true}) {
      if (!((isBelow) ? unsharedBelow : unsharedLeft)) continue;
      logger::hint({"hidden-labels", padID}, "Layout: pad {} touches a panel of another {} {}: their {} axes cannot be shared, yet the labels between them are hidden. Separate them with a Gap().",
                   padID, isBelow ? "width" : "height", isBelow ? "below it" : "left of it", isBelow ? "x" : "y");
    }
  }
  plot[0].SetDefaultLineWidth(mLineWidth);
  plot[0].SetDefaultMarkerSize(mMarkerSize);
}

//**************************************************************************************************
/**
 * Applies the look of the shipped plots to the defaults of the plot (pad 0).
 */
//**************************************************************************************************
void PanelLayout::ApplyLook(Plot& plot, const grid_t& grid) const
{
  const auto& colOwnScale = grid.colOwnScale;
  const auto& colScale = grid.colScale;
  // the look of the shipped plots (a plot changes any of it with the ordinary setters): fonts, markers and axis conventions
  // (the colours of the data are those of every plot, PlotPainter::DefaultColors)
  plot.SetTransparent();
  plot[0].SetTransparent();
  plot[0].SetFrameFill(1001, 10);
  plot[0].SetDefaultTextFont(42);
  plot[0].SetDefaultMarkerStyles({kFullCircle});
  plot[0].SetDefaultLineStyles({kSolid});
  plot[0].SetDefaultFillStyles({0});
  // a label whose text would reach beyond its pad is dropped: at the edge shared by touching pads it would otherwise be cut in half
  // (a "10" reads as "1"), at the canvas edge cut off (a plot can switch it off per axis with SetHideClippedLabels(false))
  plot[0]['X'].SetOppositeTicks().SetMaxDigits(3).SetNoExponent().SetHideClippedLabels().SetMoreLogLabelsIfFew();
  plot[0]['Y'].SetOppositeTicks().SetMaxDigits(3).SetHideClippedLabels();
  plot[0]['Z'].SetMaxDigits(3);
  // the axes are drawn again on top of the data in layouts with colour scales (2d maps would cover the ticks)
  if (std::find(colOwnScale.begin(), colOwnScale.end(), true) != colOwnScale.end() || std::find(colScale.begin(), colScale.end(), true) != colScale.end()) plot[0].SetRedrawAxes();
}

//**************************************************************************************************
/**
 * Shares the axes of touching panels and groups the panels showing a common title.
 */
//**************************************************************************************************
void PanelLayout::ApplySharing(Plot& plot, const grid_t& grid) const
{
  const auto& cells = grid.cells;
  const auto& owner = grid.owner;
  const auto& padOf = grid.padOf;
  const auto& colSep = grid.colSep;
  const auto& rowSep = grid.rowSep;
  const size_t nRows = grid.nRows;
  const size_t nCols = grid.nCols;
  // touching panels share their axes: x within a column (panels touching above or below), y within a row (touching left or right);
  // and the outer title of a row (x) or column (y) of touching panels is drawn once: groups of the panels showing that title
  // (the x title of a panel without a touching panel below, the y title of one without a touching panel on its left)
  auto isPanel = [&](int32_t index) { return cells[index].panel->IsPanel(); };
  auto groupsOf = [&](auto&& joined) {  // the connected panels, joined(a, b) for neighbouring cells a and b
    vector<size_t> root(cells.size());
    for (size_t i = 0; i < root.size(); ++i)
      root[i] = i;
    auto find = [&](size_t i) {
      while (root[i] != i)
        i = root[i] = root[root[i]];
      return i;
    };
    for (size_t r = 0; r < nRows; ++r) {
      for (size_t c = 0; c < nCols; ++c) {
        const int32_t a = owner[r][c];
        if (r + 1 < nRows && owner[r + 1][c] != a && isPanel(a) && isPanel(owner[r + 1][c]) && joined(a, owner[r + 1][c], false)) root[find(a)] = find(owner[r + 1][c]);
        if (c + 1 < nCols && owner[r][c + 1] != a && isPanel(a) && isPanel(owner[r][c + 1]) && joined(a, owner[r][c + 1], true)) root[find(a)] = find(owner[r][c + 1]);
      }
    }
    std::map<size_t, vector<uint8_t>> groups;
    for (size_t i = 0; i < cells.size(); ++i) {
      if (isPanel(static_cast<int32_t>(i))) groups[find(i)].push_back(padOf[i]);
    }
    vector<vector<uint8_t>> result;
    for (auto& [first, pads] : groups) {
      if (pads.size() > 1) result.push_back(std::move(pads));
    }
    return result;
  };
  auto bottomRow = [&](int32_t index) { return cells[index].row + cells[index].panel->mRows - 1; };
  auto touchesBelow = [&](int32_t index) {
    const size_t r1 = bottomRow(index);
    if (r1 + 1 >= nRows || !rowSep[r1].shared) return false;
    for (size_t c = cells[index].col; c < cells[index].col + cells[index].panel->mColumns; ++c) {
      if (isPanel(owner[r1 + 1][c])) return true;
    }
    return false;
  };
  auto touchesLeft = [&](int32_t index) {
    const size_t c0 = cells[index].col;
    if (c0 == 0 || !colSep[c0 - 1].shared) return false;
    for (size_t r = cells[index].row; r <= bottomRow(index); ++r) {
      if (isPanel(owner[r][c0 - 1])) return true;
    }
    return false;
  };
  auto shared = [&](int32_t b, bool horizontal) {  // the separation in front of cell b (right of or below its neighbour)
    return horizontal ? colSep[cells[b].col - 1].shared : rowSep[cells[b].row - 1].shared;
  };
  // only panels of the same width share x (the same height y): a panel spanning two columns has another scale than the narrow ones
  auto sameColumns = [&](int32_t a, int32_t b) { return cells[a].col == cells[b].col && cells[a].panel->mColumns == cells[b].panel->mColumns; };
  auto sameRows = [&](int32_t a, int32_t b) { return cells[a].row == cells[b].row && cells[a].panel->mRows == cells[b].panel->mRows; };
  auto columns = groupsOf([&](int32_t a, int32_t b, bool horizontal) { return !horizontal && shared(b, horizontal) && sameColumns(a, b); });
  auto rows = groupsOf([&](int32_t a, int32_t b, bool horizontal) { return horizontal && shared(b, horizontal) && sameRows(a, b); });
  for (auto& pads : columns) {
    plot.mSharedAxes.push_back({'X', std::move(pads), true});
  }
  for (auto& pads : rows) {
    plot.mSharedAxes.push_back({'Y', std::move(pads), true});
  }
  if (!mCommonTitles) return;
  auto titleRows = groupsOf([&](int32_t a, int32_t b, bool horizontal) {
    return horizontal && shared(b, horizontal) && !touchesBelow(a) && !touchesBelow(b) && bottomRow(a) == bottomRow(b);
  });
  auto titleColumns = groupsOf([&](int32_t a, int32_t b, bool horizontal) {
    return !horizontal && shared(b, horizontal) && !touchesLeft(a) && !touchesLeft(b) && cells[a].col == cells[b].col;
  });
  for (auto& pads : titleRows) {
    plot.mCommonTitles.emplace_back('X', std::move(pads));
  }
  for (auto& pads : titleColumns) {
    plot.mCommonTitles.emplace_back('Y', std::move(pads));
  }
}

}  // end namespace SciRooPlot

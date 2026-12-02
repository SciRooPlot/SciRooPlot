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

#ifndef SRC_PLOTPAINTER_H_
#define SRC_PLOTPAINTER_H_

#include "SciRooPlot/Plot.h"

#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

class TH1;
class TH2;
class TH3;
class TGraph;
class TGraph2D;
class TGraphBentErrors;
class TProfile;
class TProfile2D;
class TF1;
class TF2;
class TF3;
class TCanvas;
class TObject;
class TLatex;
class TPad;
class TVirtualPad;
class TObjArray;
class TPaveStats;
class TPave;
class TLegend;
class TAxis;

namespace SciRooPlot
{

// supported input data types
// data defined in the plots (functions, also reference functions, and graphs given by their points): nothing to read from inputs
inline bool is_user_defined(const std::string& dataSource)
{
  return dataSource == kUserFunctions || dataSource == kUserGraphs;
}

using data_ptr_t = std::variant<TH1*, TH2*, TH3*, TGraph*, TGraph2D*, TProfile*, TProfile2D*, TF3*, TF2*, TF1*>;

// ROOT drawing options behind the aliases, per data type (an alias missing here cannot be drawn for that type)
// the colour maps, 3d views and contours of 2d histograms, which 2d graphs and 2d functions have as well (drawn from a histogram)
inline const std::map<draw_option_t, std::string> defaultDrawOptions_Map2d{
  {col, "COL"},
  {colz, "COLZ"},
  {col_clamped, "COL0"},  // contents below the minimum of the colour scale in its lowest colour, not left out (as above the maximum)
  {colz_clamped, "COLZ0"},
  {lego, "LEGO1 0"},
  {lego_col, "LEGO2 0"},
  {lego_colz, "LEGO2Z 0"},
  {lego_noborders, "LEGO3 0"},
  {surf, "SURF"},
  {surf_col, "SURF1"},
  {surf_colz, "SURF1Z"},
  {surf_fill, "SURF2"},
  {surf_fillz, "SURF2Z"},
  {surf_contours, "SURF3"},
  {surf_shaded, "SURF4"},
  {col_polar, "COL POL"},
  {colz_polar, "COLZ POL"},
  {lego_polar, "LEGO1 0 POL"},
  {lego_col_polar, "LEGO2 0 POL"},
  {surf_polar, "SURF POL"},
  {surf_col_polar, "SURF1 POL"},
  {cont, "CONT3"},
  {cont_col, "CONT1"},
  {cont_colz, "CONT1Z"},
  {cont_fill, "CONT0"},
  {cont_fillz, "CONTZ"},
  {cont_smooth, "CONT4"},
  {cont_smoothz, "CONT4Z"},
};
// the aliases of a 2d type: those of the maps and its own
inline std::map<draw_option_t, std::string> with_maps_2d(std::map<draw_option_t, std::string> own)
{
  own.insert(defaultDrawOptions_Map2d.begin(), defaultDrawOptions_Map2d.end());
  return own;
}

inline const std::map<draw_option_t, std::string> defaultDrawOptions_Hist2d = with_maps_2d({
  {colz_text, "COLZ TEXT"},  // the value written into each cell
  {box, "BOX"},
  {text, "TEXT"},
  {candle, "CANDLEX2"},                  // box, median, whiskers up to 1.5 IQR, outliers
  {candle_minmax, "CANDLEX1"},           // whiskers up to the extreme values, mean as circle
  {candle_mean, "CANDLEX3"},             // candle with the mean as circle
  {candle_notched, "CANDLEX4"},          // candle_mean with the uncertainty of the median
  {candle_points, "CANDLEX5"},           // candle with all points
  {candle_scatter, "CANDLEX6"},          // candle with all points scattered
  {candle_meanline, "CANDLEX(111101)"},  // box, mean as line (no median), whiskers up to the extreme values, outliers
  {violin, "VIOLINX2"},
  {violin_minmax, "VIOLINX1"},
});

// 3d histograms are drawn in 3d: a box per cell with a volume following the content (box), all cells as equal boxes coloured by the
// content (col, colz), or the iso surface at the mean content of the cells (iso)
inline const std::map<draw_option_t, std::string> defaultDrawOptions_Hist3d{
  {box, "BOX"},
  {col, "BOX2"},
  {colz, "BOX2Z"},
  {iso, "ISO"},
};

inline const std::map<draw_option_t, std::string> defaultDrawOptions_Hist{
  {points, "X0 E P"},
  {points_xerr, "E P"},
  {points_endcaps, "X0 E1 P"},
  {points_xerr_endcaps, "E1 P"},
  {points_text, "X0 E P"},  // the values are written above the error bars
  {line, "HIST L"},
  {curve, "HIST C"},
  {hist, "HIST"},
  {hist_open, "HIST ]["},
  {hbars, "HIST HBAR"},
  {area, "HIST LF2"},
  {area_smooth, "HIST CF"},
  {band, "E5"},
  {band_smooth, "E6"},
  {boxes, "E2"},
  {boxes_nomarkers, "E2"},  // the markers are removed before drawing
  {text, "HIST TEXT"},
};
// functions are sampled at SetNpx points and drawn like a histogram of them: a fill set for them fills the area between the curve and zero
inline const std::map<draw_option_t, std::string> defaultDrawOptions_Func{
  {points, "P"},
  {line, "L"},
  {curve, "C"},
  {area, "L"},
  {area_smooth, "C"},
};
// aliases missing for one of the 1d types are drawn by converting to the other type (bars: graph bars with gaps, text: histogram with the values)

// the x errors of graphs are removed before drawing for all points aliases without _xerr (as for histograms with X0),
// and area is drawn as the line through the points, with the polygon between them and zero filled below it (as HIST LF2 of histograms)
inline const std::map<draw_option_t, std::string> defaultDrawOptions_Graph{
  {points, "P Z"},
  {points_xerr, "P Z"},
  {points_endcaps, "P"},
  {points_xerr_endcaps, "P"},
  {points_line, "P Z L"},
  {points_text, "P Z"},  // the values are written above the error bars
  {points_arrows, "P Z |>"},
  {line, "X L"},
  {curve, "X C"},
  {curve_clipped, "X C"},    // histograms drawn as graph through the bin centres (a graph drawn as curve is cut at the frame anyway)
  {hist_clipped, "L"},       // histograms (also graphs converted to histograms) drawn as their steps
  {hist_open_clipped, "L"},  // without the vertical lines at the outer edges
  {bars, "X B"},
  {area, "X L"},
  {band, "3"},
  {band_smooth, "4"},
  {boxes, "P2"},
  {boxes_nomarkers, "2"},
  {brackets, "[]"},
};
// 1d aliases that draw no error bars (asymmetric errors of a graph drawn as histogram are not shown) and those that fill an area
inline const std::set<draw_option_t> aliasesWithoutErrors{line, curve, curve_clipped, hist, hist_open, hist_clipped, hist_open_clipped, bars, hbars, area, area_smooth, text};
inline const std::set<draw_option_t> aliasesFilling{hist, hist_open, hist_clipped, hist_open_clipped, bars, hbars, area, area_smooth, band, band_smooth, boxes, boxes_nomarkers};

// 2d graphs and 2d functions are drawn from a histogram interpolated (or sampled) on a grid, as 2d histograms; box and text would show
// the grid instead of the data, candles and violins a distribution that does not exist. Only graphs have their points and triangles:
// the Delaunay triangles as a filled surface (with the data's fill colour), as wire frame, or coloured by z, and the points as markers
// (points_col: coloured by z), all in 3d
inline const std::map<draw_option_t, std::string> defaultDrawOptions_Graph2d = with_maps_2d({
  {triangles, "TRI"},
  {triangles_wire, "TRIW"},
  {triangles_col, "TRI1"},
  {triangles_colz, "TRI1Z"},
  {triangles_fill, "TRI2"},
  {triangles_fillz, "TRI2Z"},
  // AXIS: the empty histogram the points and lines are painted from (TGraph2D::Paint) paints its cells of zero when the z range goes below
  // zero (a plane of colour behind PCOL, a mesh under LINE); with AXIS it paints only the points and lines
  {points, "P AXIS"},
  {points_col, "PCOL AXIS"},
  {points_colz, "PCOLZ AXIS"},
  {line, "LINE AXIS"},
});

inline const std::map<draw_option_t, std::string> defaultDrawOptions_Func2d = with_maps_2d({});

// 3d functions are drawn as the surface f(x, y, z) = 0, ROOT's only drawing of them (TF3::Paint), as the iso surface of 3d histograms
inline const std::map<draw_option_t, std::string> defaultDrawOptions_Func3d{
  {iso, "TF3"},
};

//**************************************************************************************************
/**
 * Paints plots with ROOT: a canvas per plot, from its definition and the inputs read for it.
 */
//**************************************************************************************************
class PlotPainter
{
 public:
  // scale: factor for the canvas size and all absolute sizes (line widths, marker sizes, pixel fonts),
  //        i.e. the plot looks the same at any scale, only with more or less pixels (used on screen and for bitmap files)
  // onScreen: the canvas is shown in a window, whose X11 backend has fixed dash patterns for line styles 2-4
  explicit PlotPainter(double_t scale = 1., bool onScreen = false) : mScale(scale), mOnScreen(onScreen) {}
  // the inputs by source and name (with the suffix of their data info)
  using data_buffer_t = std::unordered_map<std::string, std::unordered_map<std::string, std::unique_ptr<TObject>>>;
  std::unique_ptr<TCanvas> GeneratePlot(Plot& plot, const data_buffer_t& dataBuffer);
  static bool IsContentScale(const Plot::Pad& pad, const data_buffer_t& dataBuffer);  // the colour axis of the pad is the contents of a 3d histogram (C)
  static char PadAxis(TVirtualPad* pad, const TAxis* axis);                           // the axis of the pad (X horizontal, Y vertical) an axis of a histogram drawn in it shows
  // the colours the n-th data item of a pad takes when neither the data nor its pad nor pad 0 sets one
  static const std::vector<color_t>& DefaultColors();
  static void RestoreStyle();  // undo the scale of the last plot in gStyle (sUnscaledStyle)
  // sets the absolute sizes of gStyle back to those of now (the plots on screen keep theirs while a file is painted, key p)
  static std::function<void()> StyleSetter();
  // the frame of a pad as fractions of the pad (x1, y1, x2, y2); a 3d view: the pad within its margins; an empty layout cell: the pad
  static std::array<double_t, 4> FrameInPad(const TVirtualPad* pad);
  // the values of a 1d histogram (bins not empty) or graph within the x range of the frame (x1, y1, x2, y2 in axis values; a log y axis
  // shows none at or below zero), and how many of them lie above or below it
  struct frame_count_t {
    size_t values{}, above{}, below{};
    void Add(double_t x, double_t y, const std::array<double_t, 4>& frame, bool logY)
    {
      if (x < frame[0] || x > frame[2] || !std::isfinite(y) || (logY && y <= 0.)) return;
      ++values;
      above += (y > frame[3]);
      below += (y < frame[1]);
    }
  };
  // the frame values are counted against (x1, y1, x2, y2): a billionth of its span wider, since a value at a range end set by the user is
  // drawn on the edge, but comes back from a log axis a rounding error beyond it (10^log10(8) = 7.999...)
  static std::array<double_t, 4> CountedFrame(const TVirtualPad* pad);
  // the values of an object counted against its frame; hbar: a histogram drawn with HBAR, its bins along y and its values along x
  static std::optional<frame_count_t> CountInFrame(const TObject* obj, const TVirtualPad* pad, bool hbar = false);
  // the name of the data an object of the last painted plot draws, as messages give it (kept only at verbosity debug; empty otherwise)
  std::string DataLabel(const TObject* obj) const
  {
    auto label = mDataLabels.find(obj);
    return (label != mDataLabels.end()) ? label->second : "";
  }
  // added to the coordinate system kept as unique ID of a single-line text whose position is its alignment point (SetTextAlign)
  static constexpr uint32_t kAlignedAtPosition = 16;
  // an ellipse in fractions on a log pad is drawn as polygon: steps along its perimeter (an arc: the centre before and after them)
  static constexpr int32_t kEllipseSteps = 360;
  // the red, green and blue of nColors spread evenly over a gradient
  static std::vector<std::tuple<double_t, double_t, double_t>> GradientRGB(int32_t nColors, const std::vector<std::tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints);

  // axes shared between pads (Plot::ShareAxis): the groups, and the axes of pads whose range is the common one of their group
  // (set explicitly in the plot by the caller: they get no further room, which the common range includes already)
  void SetSharedAxes(std::map<char, std::vector<std::vector<uint8_t>>> groups, std::set<std::pair<uint8_t, char>> commonRanges = {})
  {
    mSharedAxes = std::move(groups);
    mCommonRanges = std::move(commonRanges);
  }
  // the pads with flat frames, from an earlier paint of the plot (see GetFlatPads): the labels and titles a layout hides towards touching panels
  // stay in the others, 3D views and polar drawings (unknown: hidden everywhere)
  // and the axes of flat frames left out of their groups (bin labels narrower than the common range), which show them as well
  void SetFlatPads(std::set<uint8_t> flatPads, std::set<std::pair<uint8_t, char>> unsharedAxes = {})
  {
    mFlatPads = std::move(flatPads);
    mUnsharedAxes = std::move(unsharedAxes);
  }
  // the axes of flat frames with bin labels (pad, axis of the pad): they cannot be widened, they share only a range they already show
  const std::set<std::pair<uint8_t, char>>& GetLabelledAxes() const { return mLabelledAxes; }
  std::set<uint8_t> GetFlatPads() const
  {
    std::set<uint8_t> pads;
    for (const auto& [padID, frame] : mFrameHists) {
      pads.insert(padID);
    }
    return pads;
  }
  // the pads whose colour axis is the contents of a 3d histogram (C, a range under Z in GetFrameRanges), not z
  const std::set<uint8_t>& GetContentScales() const { return mContentScales; }
  // the ranges of the frames as drawn (x and y of flat frames, the colour axis of 2d frames and 3d histograms under Z), keyed by pad and axis
  const std::map<std::pair<uint8_t, char>, std::pair<double_t, double_t>>& GetFrameRanges() const { return mFrameRanges; }
  // the pads drawing a map, each with the interpreter command setting its palette
  const std::map<uint8_t, std::string>& GetMapPalettes() const { return mMapPalettes; }

 private:
  struct pad_state_t;   // the locals of GeneratePlot for one pad (PlotPainter.cpp)
  struct item_state_t;  // and those for the data item drawn
  void MakePad(pad_state_t& padState, TCanvas* canvas, const Plot& plot);
  std::string MakePadSetup(pad_state_t& padState, std::optional<std::pair<double_t, double_t>>& webCandleRanges);
  bool CollectDrawData(pad_state_t& padState, std::unique_ptr<TH1>& emptyFrame);
  void AppendDrawOption(item_state_t& state);
  void DrawLegendsAndTexts(TCanvas* canvas, Plot& plot);
  std::string WebOnceCommand() const;
  std::string WebEachPaintCommand(TCanvas* canvas);
  std::string WebGlobalsCommand(bool webTitles, const std::optional<std::string>& webTextFormat, const std::optional<std::pair<double_t, double_t>>& webCandleRanges) const;
  void FinishPad(pad_state_t& padState);
  void FinishClippedSteps(pad_state_t& padState);
  void MoveColorScale(pad_state_t& padState);
  void RedrawAxes(pad_state_t& padState);
  void PlaceBoxes(pad_state_t& padState);
  void HintAxisLabels(pad_state_t& padState);
  void StyleContentScale(pad_state_t& padState);
  static bool ApplyContentLook(TAxis* zAxis, const Plot::Pad& pad, const Plot::Pad& padDefaults, const std::optional<float_t>& textAlpha, bool withSizes);
  void PlaceStatsBox(pad_state_t& padState, std::unique_ptr<TPaveStats> stats, const Plot::Pad::StatsBox& statsBox);
  template <typename T>
  void DrawItem(item_state_t& state, T data_ptr, std::optional<draw_option_t> optionAlias);
  template <typename T>
  void ResolveAlias(item_state_t& state, T data_ptr, std::optional<draw_option_t>& alias);
  template <typename T>
  std::string TakeAxesLetters(item_state_t& state, T data_ptr);
  void ApplyTextOptions(item_state_t& state, std::optional<draw_option_t> alias);
  template <typename T>
  bool MapDrawing(item_state_t& state, T data_ptr, std::optional<draw_option_t> optionAlias, std::optional<draw_option_t>& alias, const std::string& optionName,
                  std::string& projection);
  template <typename T>
  void PrepareDrawnCopy(item_state_t& state, T& data_ptr, std::optional<draw_option_t> alias);
  template <typename T>
  bool FitsFrame(item_state_t& state, T data_ptr, const std::string& optionName, const std::string& projection);
  template <typename T>
  void SetColorLevels(item_state_t& state, T data_ptr);
  static void DrawExec(const std::string& name, const std::string& command);
  template <typename T>
  TH1* StatsHistogram(item_state_t& state, T data_ptr, bool& showStats);
  template <typename T>
  void NameDrawnData(item_state_t& state, T data_ptr, TH1* statsHist);
  template <typename T>
  void KeepAtEveryPaint(item_state_t& state, T data_ptr, bool hasRangeX, bool hasRangeY);
  template <typename T>
  bool DrawFillBelow(item_state_t& state, T data_ptr, std::optional<draw_option_t> alias);
  template <typename T>
  void ExtendColorRange(item_state_t& state, T data_ptr);
  template <typename T>
  bool PaintData(item_state_t& state, T data_ptr, std::optional<draw_option_t> alias, bool projected);
  void AddLegendRow(item_state_t& state, bool hasFillBelow);
  template <typename T, typename... Args>
  bool NotDrawn(item_state_t& state, T data_ptr, Args&&... args);
  template <typename T>
  void DrawStatsBox(item_state_t& state, T data_ptr, TH1* statsHist);
  template <typename T>
  void DrawPointValues(item_state_t& state, T data_ptr);
  template <typename T>
  void DataRanges(item_state_t& state, T& data_ptr, std::optional<draw_option_t> alias, bool projected);
  template <typename T>
  void ApplyDataStyle(item_state_t& state, T data_ptr, std::optional<draw_option_t> alias);
  template <typename T>
  void SetUpFrame(item_state_t& state, T data_ptr, const std::string& polarGridOption);
  template <typename T>
  void FrameOfFunction(item_state_t& state, T data_ptr);
  void MakePolarFrame(item_state_t& state);
  template <typename T>
  void MakePolargram(item_state_t& state, T data_ptr, const std::string& polarGridOption);
  template <typename T>
  void SpanConstantFunction(item_state_t& state, T data_ptr);
  template <typename T>
  void RangeOfShownPoints(item_state_t& state, T data_ptr);
  template <typename T>
  void TakeFrameHistogram(item_state_t& state, T data_ptr);
  template <typename T>
  std::string FrameOption(item_state_t& state, T data_ptr);
  void WidenFrame(item_state_t& state, const std::string& drawOptAxis);
  void ApplyPolargramAxes(item_state_t& state);
  bool ReadContentAxis(item_state_t& state, double_t& min, double_t& max);
  template <typename T>
  void EmptyMapFrame(item_state_t& state, const std::pair<double_t, double_t>& graphRangeZ, const std::pair<double_t, double_t>& graphStoredZ);
  // the settings of an axis merged over pad 0 and the pad (MergeAxisSettings)
  struct merged_axis_t {
    std::optional<int16_t> textFontTitle;
    std::optional<float_t> textSizeTitle;
    std::optional<color_t> textColorTitle;
    std::optional<float_t> textAlphaTitle;
    std::optional<int16_t> textFontLabel;
    std::optional<float_t> textSizeLabel;
    std::optional<color_t> textColorLabel;
    std::optional<float_t> textAlphaLabel;
    std::optional<float_t> labelAngle;
    std::optional<double_t> userRangeMin;
    std::optional<double_t> userRangeMax;
    bool userTitleOffset{};
    bool userTitleCenter{};
    std::optional<color_t> axisColor;  // merged over pad 0 and the pad like the title and labels: an alpha of pad 0 stays with a colour of the pad
    std::optional<float_t> axisAlpha;
  };
  merged_axis_t MergeAxisSettings(pad_state_t& padState, char axisLabel, TAxis* axis_ptr);
  static double_t PositiveMinimumInFrame(TH1* axisHist_ptr, const std::optional<std::vector<std::array<double_t, 3>>>& graphPositivePoints,
                                         const std::optional<std::vector<std::array<double_t, 5>>>& polyPositiveBins);
  static void ApplyLabelAngle(TAxis* axis_ptr, char axisLabel, bool hbarFrame, uint8_t padID, float_t angle);
  template <typename T>
  void ApplyAxisSettings(pad_state_t& padState, char axisLabel, const std::optional<std::vector<std::array<double_t, 3>>>& graphPositivePoints,
                         const std::optional<std::vector<std::array<double_t, 5>>>& polyPositiveBins, const std::optional<double_t>& graphPositiveMinimumX);
  static void Paints3dGraph(const std::string& option, bool& triangles, bool& points);
  static bool IsFilledContour(const std::string& option);
  static bool IsFlatPolar(const std::string& option);
  static bool IsColorBoxes3d(const std::string& option);
  static bool IsView3d(const std::string& option);
  static std::pair<double_t, double_t> FuncRange(const item_state_t& state, char axisLabel, double_t frameMin, double_t frameMax, double_t funcMin, double_t funcMax,
                                                 const std::optional<double_t>& userMin, const std::optional<double_t>& userMax);
  static std::pair<double_t, double_t> FiniteRange(const item_state_t& state, TF1* func, double_t min, double_t max, bool forFrame);
  struct warn_at_t {
    bool frame{};  // a warning about data giving the frame, given when the frame is made (index 0)
  };
  template <typename... Args>
  static void Warn(const item_state_t& state, Args&&... args);
  template <typename... Args>
  static void Warn(warn_at_t at, const item_state_t& state, Args&&... args);
  static std::string DataName(const std::string& name, const std::string& dataSource, const std::optional<std::string>& label = std::nullopt);
  static std::string DataName(const Plot::Pad::Data& data);
  template <typename ObjT>
  void DropStoredFunctions(item_state_t& state, ObjT* ptr, const char* reason);
  template <typename PtrT>
  void ApplyModifiers(item_state_t& state, PtrT& ptr, const Plot::Pad::Data::modify_t& m);
  void IgnoreModifier(item_state_t& state, const TObject* obj, const std::string& setting, const std::string& reason);
  void WarnUnsupported(item_state_t& state, const TObject* obj, bool requested, const char* what);
  static void MultiplyFactor(std::optional<double_t>& product, const std::optional<double_t>& factor);
  template <typename PtrT>
  void ScaleDataAxis(item_state_t& state, PtrT ptr, int16_t axisIndex, const std::optional<double_t>& factor);
  template <typename PtrT>
  void RebinHist(item_state_t& state, PtrT ptr, const Plot::Pad::Data::modify_t& m);
  template <typename PtrT>
  void RebinToEdges(item_state_t& state, PtrT ptr, const Plot::Pad::Data::modify_t& m);
  template <typename PtrT>
  bool DivideByBinWidth(item_state_t& state, PtrT ptr, const Plot::Pad::Data::modify_t& m);
  template <typename PtrT>
  void SmoothHist(item_state_t& state, PtrT ptr, const Plot::Pad::Data::modify_t& m);
  template <typename PtrT>
  void NormalizeHist(item_state_t& state, PtrT& ptr, const Plot::Pad::Data::modify_t& m, bool isDensity);
  template <typename PtrT>
  void ApplyGraphModifiers(item_state_t& state, PtrT ptr, const Plot::Pad::Data::modify_t& m);
  template <typename PtrT>
  void ApplyGraph2DModifiers(item_state_t& state, PtrT ptr, const Plot::Pad::Data::modify_t& m);
  template <typename PtrT>
  void ApplyFuncModifiers(item_state_t& state, PtrT& ptr, const Plot::Pad::Data::modify_t& m);
  template <typename ObjT>
  void RemoveInvalid(item_state_t& state, ObjT* ptr, const std::string& name, bool checkFloatRange = true);
  bool PrepareOperand(item_state_t& state, data_ptr_t& operand, const Plot::Pad::Data::modify_t& operandModify, const std::string& name);
  bool PrepareRatioNumerator(item_state_t& state, data_ptr_t& numerator);
  template <typename T>
  void ProcessData(item_state_t& state, T&& data_ptr);
  template <class DataPtr>
  static size_t FrameDataIndex(const std::vector<DataPtr>& data, const data_buffer_t& dataBuffer);  // the data of a pad or those drawn
  static TObject* Input(const std::string& source, const std::string& key, const data_buffer_t& dataBuffer);
  static TObject* Input(const Plot::Pad::Data& data, const data_buffer_t& dataBuffer) { return Input(data.GetDataSource(), data.GetName() + data.GetDataInfo().GetNameSuffix(), dataBuffer); }
  std::optional<data_ptr_t> InputClone(TObject* input, const std::string& messageName, const std::optional<Plot::Pad::Data::proj_info_t>& projInfo, bool keepStoredRanges = false);
  std::optional<data_ptr_t> DenominatorClone(const Plot::Pad::Ratio& ratio, const data_buffer_t& dataBuffer);
  void AddAxisRoom(const Plot::Pad& pad, const Plot::Pad& padDefaults, uint8_t padID, TPad* pad_ptr, TH1* frame, const Plot::Pad::Data* refFunc, std::string& padSetup);
  static bool SpansFrame(const Plot::Pad::Data& data, char axisLabel);
  std::optional<std::pair<double_t, double_t>> DataExtent(TPad* pad_ptr, TH1* frame, const Plot::Pad::Data* refFunc, char axisLabel, bool isLog,
                                                          const std::array<double_t, 4>& ranges) const;
  void ApplyScale(TObject* obj, std::set<TObject*>& done, const std::string& drawOption = "");
  Width_t ScaleLineWidth(Width_t width) const;
  Style_t ScaleMarkerStyle(Style_t style) const;
  Style_t ScreenLineStyle(Style_t style) const;
  static TH1* ExtendFrameAxis(const TH1* frame, char axisLabel, std::optional<double_t> newMin, std::optional<double_t> newMax,
                              std::optional<double_t> rangeMin = std::nullopt, std::optional<double_t> rangeMax = std::nullopt);
  std::optional<data_ptr_t> GetDataClone(TObject* obj, const std::optional<Plot::Pad::Data::proj_info_t>& projInfo = std::nullopt, bool keepStoredRanges = false);
  template <typename T>
  std::optional<data_ptr_t> GetDataClone(TObject* obj);
  template <typename T, typename Next, typename... Rest>
  std::optional<data_ptr_t> GetDataClone(TObject* obj);
  std::optional<data_ptr_t> GetProjection(TObject* obj, Plot::Pad::Data::proj_info_t projInfo);

  static void RemoveGraphPoints(TGraph* graph, const std::function<bool(int32_t)>& remove);
  static void SortGraph(TGraph* graph);
  static void RemoveGraphPoint(TGraph* graph, int32_t i);
  static void RemoveGraphPoint(TGraph2D* graph, int32_t i);
  static bool RemoveGraphPointsOutside(TGraph* graph, std::optional<double_t> minX, std::optional<double_t> maxX, std::optional<double_t> minY, std::optional<double_t> maxY, bool keepAll = false);
  static void ScaleGraphAxis(TGraph* graph, int16_t axis, double_t scaleFactor);
  static void ScaleBentDisplacements(TGraphBentErrors* graph, int16_t axis, int32_t i, double_t factor);
  using multi_error_sums_t = std::pair<std::vector<double_t>, std::vector<double_t>>;
  static std::optional<multi_error_sums_t> MultiErrorSums(TGraph* graph);
  static void SwapMultiErrors(TGraph* graph, std::optional<multi_error_sums_t>& sums, int32_t i);
  static void ScaleMultiErrors(TGraph* graph, const std::optional<multi_error_sums_t>& sums);
  static void ScaleGraphAxis(TGraph2D* graph, int16_t axis, double_t scaleFactor);
  void ScaleAxis(TH1* hist, int16_t axisIndex, double_t scaleFactor);
  static TF1* ScaleFunc(TF1* func, double_t domainFactorX, double_t contentFactor);
  static TF2* ScaleFunc(TF2* func, double_t domainFactorX, double_t domainFactorY, double_t contentFactor);
  static TF3* ScaleFunc(TF3* func, double_t domainFactorX, double_t domainFactorY, double_t domainFactorZ, double_t contentFactor);

  // warnings about the division are given only with verbose (the frame of a ratio pad is a second copy of the same division)
  // a histogram denominator (denominatorBins: its graph is the denominator) is interpolated through its filled bins only, and the ratio is
  // undefined in its empty bins
  static bool Divide(TGraph* numerator, TGraph* denominator, bool binomialErrors = false, bool verbose = true, const TH1* denominatorBins = nullptr);
  static bool Divide(TH1* numerator, TH1* denominator, bool binomialErrors = false, bool verbose = true);
  static bool Divide(TH1* numerator, TGraph* denominator, bool binomialErrors = false, bool verbose = true, const TH1* denominatorBins = nullptr);
  static bool Divide(TGraph* numerator, TH1* denominator, bool binomialErrors = false, bool verbose = true);
  static bool Divide(TH1* numerator, TF1* denominator, bool binomialErrors = false, bool verbose = true);
  static bool Divide(TGraph* numerator, TF1* denominator, bool binomialErrors = false, bool verbose = true);

  static TGraph* ToGraph(const TH1* hist);
  static TH1* ToHist(TGraph* graph, draw_option_t option, draw_option_t fallback, bool warn, bool warnAsymmetric);  // fallback: drawn with it without bins; warnAsymmetric: the option shows the errors
  static TGraph* ToClippedGraph(const TH1* hist, draw_option_t alias, bool logY);
  static double_t ClippedBase(const TGraph* graph, bool logY);
  static bool SetBinRange(TAxis* axis, const std::optional<double_t>& min, const std::optional<double_t>& max);
  static std::pair<int32_t, int32_t> BinRange(const TAxis* axis, const std::optional<double_t>& min, const std::optional<double_t>& max);
  static void LimitToFrame(TAxis* axis, const TAxis* frameAxis);
  void CheckFontSizes(TList* list) const;
  std::tuple<uint32_t, uint32_t> GetTextDimensions(TLatex& text, TPad* pad);
  std::pair<double_t, double_t> GetTextExtentPixel(TLatex& text, TPad* pad);
  void HideClippedLabels(TPad* pad, TAxis* axis, char axisLabel);
  void DrawAxisLabels(pad_state_t& padState);
  static std::vector<double_t> LabelValues(TPad* pad, const TAxis* axis, char axisLabel);
  static std::vector<double_t> LabelValues(const TAxis* axis, double_t padMin, double_t padMax, bool isLog, double_t divisionScale = 1.);
  double_t MaxLabelWidth(TPad* pad, const TAxis* axis, char axisLabel);
  double_t MaxLabelWidth(TPad* pad, const TAxis* axis, const std::vector<double_t>& values, bool isLog);
  double_t LabelWidth(TPad* pad, const TAxis* axis, const std::string& text);
  static std::vector<std::string> LabelTexts(const TAxis* axis, const std::vector<double_t>& values, bool isLog);
  using label_range_t = std::tuple<double_t, double_t, bool>;  // minimum, maximum, log
  bool PlaceZTitle(TPad* pad, TAxis* zAxis, const std::vector<label_range_t>& ranges);
  static std::optional<float_t> LayoutValue(const Plot::Pad& pad, const Plot::Pad& padDefaults, Plot::Pad::layout_values_t::value_t value);
  static std::vector<const Plot::Pad::Axis*> AxisSettings(const Plot::Pad& pad, const Plot::Pad& padDefaults, char axisLabel);
  static std::optional<double_t> MinRange(const Plot::Pad& pad, const Plot::Pad& padDefaults, char axisLabel);
  static std::optional<double_t> MaxRange(const Plot::Pad& pad, const Plot::Pad& padDefaults, char axisLabel);
  static std::optional<bool> IsLog(const Plot::Pad& pad, const Plot::Pad& padDefaults, char axisLabel);
  bool ProfileMeans(data_ptr_t& data);
  void MoveRecords(const TObject* from, const TObject* to);
  void DropRecords(const TObject* obj);
  void DrawColorScaleCell(TCanvas* canvas, Plot& plot, uint8_t padID);
  static bool IsHBarFrame(TPad* pad, const TH1* frame);
  static bool IsViewFrame(TPad* pad, const TH1* frame);
  // the axis of the pad showing an axis of a frame drawn with HBAR (hbar), and back: x and y swapped
  static char HBarAxis(char axisLabel, bool hbar) { return (hbar && axisLabel != 'Z') ? ((axisLabel == 'X') ? 'Y' : 'X') : axisLabel; }
  void DrawCommonTitle(TCanvas* canvas, char axisLabel, const std::vector<uint8_t>& pads, size_t index);
  // rowData: the data of a legend row; findData (for texts): the data a placeholder names (<mean:2>, <mean:1@4>), by number and pad
  void ReplacePlaceholders(std::string& str, TNamed* rowData, const std::function<TNamed*(uint16_t, const std::optional<uint8_t>&)>& findData = {});
  // a text with a backslash is drawn by ROOT's TMathText, which crashes on an empty group ({}, { }): such groups are dropped, warned once per text
  void DropEmptyGroups(std::string& text);
  // a setting that has no meaning where it is set: said once per plot (settings of pad 0 reach every pad)
  void ReportIgnored(const std::string& setting, const std::string& reason, bool plural = false);
  void ReportIgnored(const item_state_t& state, const std::string& setting, const std::string& reason);
  // 1d histograms and graphs of a flat pad that lie entirely beyond one edge of its frame (the first data decides the frame): warned
  void ReportOutsideFrame(TPad* pad) const;
  void HintAlikeData(TPad* pad) const;
  void HintSqueezedData(TPad* pad) const;
  static Color_t BackgroundColor(TPad* pad);
  void HintInvisibleData(TPad* pad) const;
  void HintBoxAlignment(TPad* pad) const;
  void HintBoxTexts(TPad* pad) const;
  void HintMarkers(TPad* pad) const;
  static std::vector<std::pair<double_t, double_t>> PointsInFrame(TPad* pad, const TObject* obj);
  void HintLooksAcrossPads(TCanvas* canvas) const;
  // the outline of a fill symbol: the line of the data (as TLegend draws it), none, or thin and solid in the line colour (boxes)
  enum class outline_t { line,
                         none,
                         thin };
  struct legend_symbol_t {
    std::string elements;
    outline_t outline = outline_t::line;
  };
  static legend_symbol_t GetLegendSymbol(TObject* obj, std::string option);
  // parts of a drawing option that contain the letters of markers, lines, fills and error bars but draw nothing of that kind
  static constexpr std::array<const char*, 7> kNonSymbolTokens{"SAME", "TEXT", "PFC", "PLC", "PMC", "X0", "]["};
  static std::string SymbolOption(const std::string& option);
  static std::string DrawOption(TPad* pad, const TObject* obj);  // the option an object is drawn with in a pad
  static bool HasErrors(const TObject* obj, bool countErrors = false, bool xErrors = false);
  void DrawImage(const Plot::Pad::ImageBox& box, const Plot::Pad& pad, const Plot::Pad& padDefaults, TPad* pad_ptr, const std::string& name);
  bool DrawBox(std::variant<std::shared_ptr<Plot::Pad::LegendBox>, std::shared_ptr<Plot::Pad::TextBox>> box, const Plot::Pad& pad, const Plot::Pad& padDefaults, TPad* pad_ptr,
               const std::string& name);
  // the text attributes of a box: its own, else the defaults of its pad and of pad 0
  struct box_text_t {
    std::optional<int16_t> font;
    std::optional<float_t> size;
    std::optional<color_t> color;
    std::optional<float_t> alpha;
  };
  TPave* GenerateBox(std::variant<std::shared_ptr<Plot::Pad::LegendBox>, std::shared_ptr<Plot::Pad::TextBox>> box, coordinates_t coordinates, const box_text_t& text, TPad* pad,
                     const std::string& name);
  void AddLegendRows(TLegend* legend, const Plot::Pad::LegendBox& box, const std::vector<std::string>& lines, uint8_t nColumns, uint16_t nRows, bool orderTopDown,
                     int16_t textFont, float_t textSize, TPad* pad);
  std::pair<TObject*, std::string> FindDrawn(TPad* pad, uint16_t dataID, const std::optional<uint8_t>& padID) const;
  std::pair<int16_t, float_t> EntryText(const Plot::Pad::LegendEntry& entry, int16_t textFont, float_t textSize, const TVirtualPad* pad) const;
  void DrawShapes(const Plot::Pad& pad, const Plot::Pad& padDefaults, uint8_t padID, TPad* pad_ptr, Plot::Pad::Shape::layer_t layer, TObject* insertAfter);
  // the cells of a grid over a pad occupied by what is drawn, by kind: bit 1 for objects, bit 2 for filled bins of maps (a box goes on top
  // of a map only if there is no other room), bit 3 for boxes placed before (avoided also by a box that has to go on top of the data),
  // bit 4 for shapes (avoided like objects, but no data a box covers)
  struct occupancy_t {
    static constexpr uint8_t kObject{1u}, kMap{2u}, kBox{4u}, kShape{8u};
    int32_t nx{};
    int32_t ny{};
    std::vector<uint8_t> blocked;
  };
  struct occupancy_marker_t;  // the grid of OccupiedCells and how it is marked (PlotPainter.cpp)
  occupancy_t OccupiedCells(TPad* pad);
  bool CoversData(TPad* pad, double_t lowerLeftX, double_t lowerLeftY, double_t width, double_t height, bool touching = false);
  std::array<double_t, 4> FreeAreaInFrame(TPad* pad, double_t distanceToFrame = 1.9) const;
  bool FindFreeSpace(TPad* pad, const std::array<double_t, 4>& freeArea, double_t width, double_t height, box_placement_t placement, double_t& lowerLeftX, double_t& lowerLeftY, bool& coversData);
  void FindBoxPosition(TPad* pad, double_t width, double_t height, box_placement_t placement, const std::string& boxType, double_t& lowerLeftX, double_t& lowerLeftY);
  static std::pair<double_t, double_t> SizeUnit(coordinates_t coordinates, const TVirtualPad* pad);  // the NDC of a size of 1 set for a box
  template <typename BoxType>
  std::pair<double_t, double_t> PlaceBox(const BoxType& box, coordinates_t coordinates, TPad* pad, double_t widthNDC, double_t heightNDC, double_t borderX, double_t borderY, const std::string& boxType);
  void HintAtPlacedBox(TPad* pad, const std::string& boxType, double_t upperLeftX, double_t upperLeftY, double_t widthNDC, double_t heightNDC, double_t insetX = 0., double_t insetY = 0.);
  static bool BeyondPad(double_t upperLeftX, double_t upperLeftY, double_t widthNDC, double_t heightNDC);
  template <typename BoxType>
  static void ApplyBoxStyle(const BoxType& box, TPave* pave);
  static Color_t ColorWithAlpha(Color_t current, const std::optional<color_t>& color, const std::optional<float_t>& alpha);
  static std::string HistCommand(const std::string& histName, const std::string& commands);
  static std::string CppQuoted(const std::string& text);
  template <typename From, typename To>
  static void CopyStyle(const From& from, To& to);
  template <typename FuncT>
  static void CopyFuncAttributes(FuncT* from, FuncT* to, double_t contentFactor);
  static std::pair<double_t, double_t> PadSizePixel(const TVirtualPad* pad);
  static double_t FromPad(double_t padValue, bool isLog) { return (isLog) ? std::pow(10., padValue) : padValue; }  // pad coordinates of a log axis are decades
  static double_t ToPad(double_t value, bool isLog) { return (isLog) ? std::log10(value) : value; }
  static std::pair<double_t, double_t> TextPadSizePixel(const TVirtualPad* pad);
  double_t TextHeightPixel(int16_t textFont, float_t textSize, const TVirtualPad* pad) const;

  template <typename T>
  static TAxis* GetAxis(T* histPtr, int16_t i);
  static std::string GetAxisStr(int16_t i);

  static std::vector<int16_t> GenerateGradientColors(int32_t nColors, const std::vector<std::tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, float_t alpha = 1.);
  static void CollectCustomColors(TObject* obj, std::set<int32_t>& colors);
  static void ForEachContained(TObject* obj, const std::function<void(TObject*, const char*)>& visit);
  static std::string ColorDefinitionCommand(const std::set<int32_t>& colors);
  static std::string GradientPaletteCommand(int32_t nColors, const std::vector<std::tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, float_t alpha);

  double_t mScale{1.};
  bool mOnScreen{};
  std::string mPlotLabel;  // the plot in hints (Plot::Label)
  std::map<char, std::vector<std::vector<uint8_t>>> mSharedAxes;
  std::set<std::pair<uint8_t, char>> mCommonRanges;
  std::map<std::pair<uint8_t, char>, std::pair<double_t, double_t>> mFrameRanges;
  std::optional<std::set<uint8_t>> mFlatPads;
  std::map<uint8_t, TH1*> mFrameHists;               // the frame histograms of the flat frames (owned by their pads)
  std::set<std::pair<uint8_t, char>> mLabelledAxes;  // the axes with bin labels of the flat frames of this paint
  std::set<std::pair<uint8_t, char>> mUnsharedAxes;  // those left out of their groups (SetFlatPads): they show the labels a layout hides
  std::map<uint8_t, TH1*> mScaleHists;               // the frame histograms with a z axis, also in 3D views (owned by their pads)
  std::set<uint8_t> mContentScales;                  // the pads whose colour scale shows the contents of a 3d histogram (the C axis)
  std::set<uint8_t> mScalesInCells;                  // pads whose colour scale a ColorScale() cell shows instead of the pad
  // axes labelled with SetLabels: the tick length of their pieces (the frame axis has none), for the placement of boxes
  std::map<std::pair<const TVirtualPad*, char>, double_t> mLabelTickLengths;
  // the pads drawing a map: the command setting their palette
  std::map<uint8_t, std::string> mMapPalettes;
  // per pad, the shapes behind the data that the web canvas moves into the layer of the data (their drawn IDs)
  std::map<uint8_t, std::set<uint32_t>> mWebBehindShapes;
  // on screen: the free user-defined line styles that stand in for styles 2-4 (their dash strings from gStyle), 0 if there is none
  std::array<Style_t, 3> mScreenDashStyles{};
  std::set<std::pair<const TObject*, size_t>> mReportedStoredRanges;  // input axes whose stored range a projection of this plot does not apply (reported once)
  std::set<std::string> mReportedTexts;                               // texts whose empty groups were dropped (reported once)
  std::set<std::string> mReportedIgnored;                             // settings without meaning where they are set (reported once)
  std::set<std::string> mReportedInvalid;                             // NaN, infinite and too large values of data (reported once per plot)
  // histograms drawn as graphs (by an alias only graphs have), with the graph they are drawn as: their statistics box and placeholders refer to the histogram
  std::unordered_map<const TObject*, std::unique_ptr<TH1>> mSourceHists;
  // under- and overflow of the 1d histograms whose flow bins are cleared for drawing: for <underflow> and <overflow>
  std::unordered_map<const TObject*, std::pair<double_t, double_t>> mFlowContents;
  std::vector<std::unique_ptr<TObject>> mUndrawn;  // data that is not drawn (an empty graph): deleted with the plot's temporaries
  // data with a legend row and statistics box but nothing to paint (a histogram without filled bins drawn as a graph), with its option, by pad and number
  std::map<std::pair<const TVirtualPad*, uint16_t>, std::pair<TObject*, std::string>> mNotPainted;
  // definition of the drawn data (also for the histogram a graph is drawn from): for <name>, <source>, <projection> and <selection>
  std::unordered_map<const TObject*, std::shared_ptr<const Plot::Pad::Data>> mDataDefinitions;
  std::vector<std::tuple<const TPad*, double_t, double_t>> mBoxesAtSetPosition;  // pad and upper left corner (NDC) of the boxes of the plot not placed automatically
  std::unordered_map<const TObject*, std::string> mDataLabels;
  // axis titles of the input a projection was made from, keyed by the projection: <projection> and <selection> name the axes by them
  std::unordered_map<const TObject*, std::vector<std::string>> mProjectionAxisTitles;
  // the pad with the flat frame a graph or 2d graph is drawn in: <maximum> and <minimum> take the points inside the frame as painted (room
  // added to an axis widens it after the graph is drawn, horizontal bars show the contents along x), as those of histograms the bins in it
  // (a polar graph by the bins of its frame histogram: the pad of a polar frame has no such axes)
  std::unordered_map<const TObject*, std::pair<TPad*, const TH1*>> mGraphFrames;
  struct style_sizes_t {
    Width_t lineWidth;
    int32_t hatchesLineWidth;
    float_t endErrorSize;
    Style_t gridStyle;
    std::vector<std::string> lineStyles;
  };
  static inline std::optional<style_sizes_t> sUnscaledStyle;  // absolute sizes in gStyle before the scale of the last plot was applied
  static void SetStyleSizes(const style_sizes_t& sizes);
};
}  // end namespace SciRooPlot
#endif  // SRC_PLOTPAINTER_H_

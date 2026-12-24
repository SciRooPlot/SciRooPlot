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

#include "SciRooPlot/Logger.h"
#include "SciRooPlot/Plot.h"

#include <TPaveStats.h>

#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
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
class TPave;
class TLegend;
class TAxis;

namespace SciRooPlot
{

// data defined in the plots (functions, also reference functions, and graphs given by their points): nothing to read from inputs
inline bool is_user_defined(const std::string& dataSource)
{
  return dataSource == kUserFunctions || dataSource == kUserGraphs;
}

// the types of data that can be drawn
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
// aliases missing for one of the 1d types are drawn by converting to the other type (bars: graph bars with gaps, text: histogram with the values;
// band, band_smooth: the band of a graph, which gets points between its own, see RefineBands)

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
  {band_smooth, "3"},
  {boxes, "P2"},
  {boxes_nomarkers, "2"},
  {brackets, "[]"},
};
// 1d aliases that fill an area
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
  using pad_axis_t = std::pair<uint8_t, char>;  // a pad and one of its axes
  std::unique_ptr<TCanvas> GeneratePlot(Plot& plot, const data_buffer_t& dataBuffer);
  // the palette a pad is painted with (PaletteOf): a gradient (its endpoints, number of colours and alpha) or a ROOT palette with an alpha
  struct palette_t {
    std::optional<std::vector<std::tuple<float_t, float_t, float_t, float_t>>> rgbEndpoints;
    int32_t nColors{};
    int32_t rootPalette{};
    float_t alpha{1.f};
    bool operator==(const palette_t& other) const { return std::tie(rgbEndpoints, nColors, rootPalette, alpha) == std::tie(other.rgbEndpoints, other.nColors, other.rootPalette, other.alpha); }
    bool operator!=(const palette_t& other) const { return !(*this == other); }
  };
  static palette_t PaletteOf(const Plot::Pad& pad, const Plot::Pad& padDefaults);
  static bool IsContentScale(const Plot::Pad& pad, const data_buffer_t& dataBuffer);  // the colour axis of the pad is the contents of a 3d histogram (C)
  static char PadAxis(TVirtualPad* pad, const TAxis* axis);                           // the axis of the pad (X horizontal, Y vertical) an axis of a histogram drawn in it shows
  // the colours the n-th data item of a pad takes when neither the data nor its pad nor pad 0 sets one
  static const std::vector<color_t>& DefaultColors();
  static void RestoreStyle();  // undo the scale of the last plot in gStyle (sUnscaledStyle)
  // sets the absolute sizes of gStyle back to those of now (the plots on screen keep theirs while a file is painted, key p)
  static std::function<void()> StyleSetter();
  // the frame of a pad as fractions of the pad (x1, y1, x2, y2); a 3d view: the pad within its margins; an empty layout cell: the pad
  static std::array<double_t, 4> FrameInPad(const TVirtualPad* pad);
  static TPad* FindPad(TCanvas* canvas, uint8_t padID);  // null: the canvas has no pad of this number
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
  // set for a drawn graph with points between the given ones, which are every kBandSteps-th (see RefineBands)
  static constexpr uint32_t kRefined = BIT(22);
  static constexpr int32_t kBandSteps{20};
  // the values of an object counted against its frame; hbar: a histogram drawn with HBAR, its bins along y and its values along x
  static std::optional<frame_count_t> CountInFrame(const TObject* obj, const TVirtualPad* pad, bool hbar = false);
  // the name of the data an object of the last painted plot draws, as messages give it (kept only at verbosity debug; empty otherwise)
  std::string DataLabel(const TObject* obj) const
  {
    auto label = mResult.dataLabels.find(obj);
    return (label != mResult.dataLabels.end()) ? label->second : "";
  }
  // whether the definition of the data settles which x values it has: made from a tree or a projection, or with a range of its own
  static bool SetsXValues(const Plot::Pad::Data& data) { return data.GetProjInfo() || data.GetMinRangeX() || data.GetMaxRangeX(); }
  // band or boxes for data drawn that way with a fill colour (boxes: an alpha) of its own but without fill style
  static std::optional<draw_option_t> ColouredWithoutFill(const Plot::Pad::Data& data);
  // the colour the data sets itself where it sets only that of its markers (P) or of its lines (L) and takes the other one from its pad
  static std::optional<char> OnlyColourSet(const Plot::Pad::Data& data);
  // the objects of a pad are named <number>:<name> for the drawn data (0: the reference function), <prefix><label> for boxes and images,
  // <prefix><pad number> for the pad itself, the commands setting it up, the frame histogram and the colour scales
  static constexpr std::string_view kPadPrefix{"Pad_"};
  static constexpr std::string_view kPadSetupPrefix{"setup_pad_"};
  static constexpr std::string_view kLegendBoxPrefix{"LegendBox_"};
  static constexpr std::string_view kTextBoxPrefix{"TextBox_"};
  static constexpr std::string_view kImageBoxPrefix{"ImageBox_"};
  static constexpr std::string_view kStatsBoxPrefix{"stats_"};
  static constexpr std::string_view kAxisHistPrefix{"axis_hist_pad_"};
  static constexpr std::string_view kColorScalePrefix{"color_scale_pad_"};
  static constexpr std::string_view kContentScalePrefix{"content_scale_pad_"};
  static std::optional<uint32_t> DataNumber(const TObject* obj);  // the number of drawn data (none for other objects)
  static std::string DrawnName(const TObject* obj);               // the name of drawn data without its number
  std::string NameOf(const TObject* drawn) const;                 // drawn data in messages
  static std::string BoxLabel(const std::string& name);           // the label of a box or image (empty for other names)
  // the text font and size of boxes that neither they nor their pads set: Helvetica in pixels, 24 pixels
  static constexpr int16_t kTextFont{43};
  static constexpr float_t kTextSize{24.f};
  static constexpr double_t kEmptyLogDecades{1e-3};  // where the log axis of a frame without data starts, relative to its end
  // added to the coordinate system kept as unique ID of a single-line text whose position is its alignment point (SetTextAlign)
  static constexpr uint32_t kAlignedAtPosition = 16;
  // an ellipse in fractions on a log pad is drawn as polygon: steps along its perimeter (an arc: the centre before and after them)
  static constexpr int32_t kEllipseSteps = 360;
  // the red, green and blue of nColors spread evenly over a gradient
  static std::vector<std::tuple<double_t, double_t, double_t>> GradientRGB(int32_t nColors, const std::vector<std::tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints);

  // axes shared between pads (Plot::ShareAxis): the groups, and the axes of pads whose range is the common one of their group
  // (set explicitly in the plot by the caller: they get no further room, which the common range includes already)
  void SetSharedAxes(std::map<char, std::vector<std::vector<uint8_t>>> groups, std::set<pad_axis_t> commonRanges = {})
  {
    mSharedAxes = std::move(groups);
    mCommonRanges = std::move(commonRanges);
  }
  // for the axes of pads sharing them: the pad whose range setting decides (the hints name it)
  void SetRangeSetters(std::map<pad_axis_t, uint8_t> rangeSetters) { mRangeSetters = std::move(rangeSetters); }
  // the pads with flat frames, from an earlier paint of the plot (see GetFlatPads): the labels and titles a layout hides towards touching panels
  // stay in the others, 3d views and polar drawings (unknown: hidden everywhere)
  // and the axes of flat frames left out of their groups (bin labels narrower than the common range), which show them as well
  void SetFlatPads(std::set<uint8_t> flatPads, std::set<pad_axis_t> unsharedAxes = {})
  {
    mFlatPads = std::move(flatPads);
    mUnsharedAxes = std::move(unsharedAxes);
  }
  // the axes of flat frames with bin labels (pad, axis of the pad): they cannot be widened, they share only a range they already show
  const std::set<pad_axis_t>& GetLabelledAxes() const { return mResult.labelledAxes; }
  std::set<uint8_t> GetFlatPads() const
  {
    std::set<uint8_t> pads;
    for (const auto& [padID, frame] : mResult.frameHists) {
      pads.insert(padID);
    }
    return pads;
  }
  // the end of the bin a range end lies in (the end itself if the axis of the frame has no bins there)
  double_t BinEnd(TCanvas& canvas, uint8_t padID, char axisLabel, double_t end, bool upper) const;
  // the axes shared with other pads whose log scale the data of the pad cannot have, with the reason: pads with positive data in the group keep
  // it and give the common range, so whether it is ignored is known (and said) only by the caller
  const std::map<pad_axis_t, std::string>& GetDroppedLogs() const { return mResult.droppedLogs; }
  // the shared axes with one range end set beyond the data of their pad, with the warning that it is not used: true if it lies beyond the
  // data of the other pads too
  const std::map<pad_axis_t, std::string>& GetEmptyRanges() const { return mResult.emptyRanges; }
  // the pads whose colour axis is the contents of a 3d histogram (C, a range under Z in GetFrameRanges), not z
  const std::set<uint8_t>& GetContentScales() const { return mResult.contentScales; }
  // the ranges of the frames as drawn (x and y of flat frames, the colour axis of 2d frames and 3d histograms under Z), keyed by pad and axis
  const std::map<pad_axis_t, std::pair<double_t, double_t>>& GetFrameRanges() const { return mResult.frameRanges; }
  // the pads drawing a map, each with the interpreter command setting its palette
  const std::map<uint8_t, std::string>& GetMapPalettes() const { return mResult.mapPalettes; }
  // the code adapting the canvas (the current pad) to what JSROOT draws unlike ROOT
  const std::string& GetWebAdaptation() const { return mResult.webAdaptation; }
  // the look of each 1d data item of a plot, for the hints at an input that looks different in the plots of a run (from verbosity hint on)
  struct input_look_t {
    std::string input;  // name and data source as drawn
    int32_t pad{};
    std::array<float_t, 4> color{};      // rgb and alpha of the main colour
    char colorOf{};                      // the attribute it is of: P marker, L line, F fill (colours of different ones are not compared)
    std::optional<int16_t> markerStyle;  // drawn with markers
    bool set{};                          // colour or marker style set in the definition (not a default of the pad)
    std::optional<std::string> xTitle;   // of its pad, when it is the first data there (it gives the frame)
    std::set<std::string> padInputs;     // all inputs of its pad: what its colour tells apart there
    bool comparesLook{true};             // its look is compared with the other plots (its pad does not accept that hint)
  };
  const std::vector<input_look_t>& GetInputLooks() const { return mResult.inputLooks; }
  static double_t FromPad(double_t padValue, bool isLog) { return (isLog) ? std::pow(10., padValue) : padValue; }  // pad coordinates of a log axis are decades
  static double_t ToPad(double_t value, bool isLog) { return (isLog) ? std::log10(value) : value; }

 private:
  friend class BoxPlacer;
  friend class PlotHints;
  friend class Placeholders;
  // the fill colours a data item of a pad takes when it sets none
  using fill_defaults_t = std::function<const std::optional<std::vector<color_t>>&(const Plot::Pad& pad, const Plot::Pad::Data& data)>;
  struct used_defaults_t {
    uint16_t color, markerStyle, lineStyle, fillStyle;  // one colour entry per data item for marker, line and fill alike
  };
  // where data finds its default colours and styles: a pad with its lists, and the entries taken there before
  struct look_t {
    const Plot::Pad* pad{};
    used_defaults_t used{};
  };
  static bool TakesDefaultColor(const Plot::Pad::Data& data, const Plot::Pad& pad, const Plot::Pad& padDefaults, const fill_defaults_t& fillDefaults);
  static std::optional<Plot::Pad::data_ref_t> LookOf(const Plot::Pad::Data& data);  // the numerator of a ratio of drawn data
  static void SetGradientColors(Plot::Pad& pad, const Plot::Pad& padDefaults, const fill_defaults_t& fillDefaults);
  void CollectLooks(Plot& plot, const fill_defaults_t& fillDefaults);
  struct pad_state_t;   // what the steps drawing one pad share (PlotPainter.cpp)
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
  static void FinishFunctionCurves(pad_state_t& padState);
  void RefineBands();
  void MoveColorScale(pad_state_t& padState);
  void RedrawAxes(pad_state_t& padState);
  enum class box_pass_t : uint8_t {
    fixed,
    corner,
    best,
  };
  template <typename BoxType>
  static box_pass_t PassOf(const BoxType& box);
  template <typename BoxType>
  static bool IsPlacedLast(const Plot::Pad& pad, const BoxType& box);
  void PlaceBoxes(pad_state_t& padState);
  void HintAxisLabels(pad_state_t& padState);
  void ReportHiddenExponent(TPad* pad, uint8_t padID, uint8_t settingPad, const TAxis* axis, char axisLabel, int32_t exponent, double_t leftPixel, double_t bottomPixel) const;
  void ReportHiddenScaleExponent(TPad* pad, uint8_t padID, uint8_t settingPad) const;
  void StyleContentScale(pad_state_t& padState);
  static bool ApplyContentLook(TAxis* zAxis, const Plot::Pad& pad, const Plot::Pad& padDefaults, const std::optional<float_t>& textAlpha, bool withSizes);
  void PlaceStatsBox(const Plot::Pad& pad, const Plot::Pad& padDefaults, TPad* pad_ptr, std::unique_ptr<TPaveStats> stats, const Plot::Pad::StatsBox& statsBox);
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
  // whether the statistics box of the data shows its under- or overflow
  static bool ShowsFlows(const Plot::Pad::Data& data);
  void ClearFlows(TH1* hist);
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
  bool NotDrawn(T data_ptr, Args&&... args);
  template <typename T>
  void DrawStatsBox(item_state_t& state, T data_ptr, TH1* statsHist);
  template <typename T>
  void DrawPointValues(item_state_t& state, T data_ptr);
  template <typename T>
  void DataRanges(item_state_t& state, T& data_ptr, std::optional<draw_option_t> alias, bool projected);
  template <typename T>
  void ApplyDataStyle(item_state_t& state, T data_ptr, std::optional<draw_option_t> alias);
  template <typename T>
  bool DrawnWithFill(item_state_t& state, const T* object) const;
  template <typename T>
  void SetUpFrame(item_state_t& state, T data_ptr, const std::string& polarGridOption);
  template <typename T>
  void FrameOfFunction(item_state_t& state, T data_ptr);
  void MakePolarFrame(item_state_t& state);
  template <typename T>
  void MakePolargram(item_state_t& state, T data_ptr, const std::string& polarGridOption);
  template <typename T>
  void SpanConstantFunction(item_state_t& state, T data_ptr);
  static bool IsConstant(const TH1* hist, double_t low, double_t high);
  static void SpanConstantData(pad_state_t& padState, bool isHist);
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
  static std::vector<double_t> StepEdges(const item_state_t& state, double_t min, double_t max, int32_t nSteps);
  static std::pair<double_t, double_t> FiniteRange(const item_state_t& state, TF1* func, double_t min, double_t max, bool forFrame);
  static constexpr double_t kLargestFunctionValue = 1e300;  // beyond it the margins of an axis range become infinite
  static constexpr double_t kLargestTime{1e15};             // seconds: the calendar functions have no date for much larger ones (years are 32 bit)
  static void AvoidPoles(const item_state_t& state, TF1* func);
  static void LeaveOutUndefinedValues(const item_state_t& state, TF1* func);
  static void HandleUndefinedValues(const item_state_t& state, TF2* func);
  struct warn_at_t {
    bool frame{};  // a warning about data giving the frame, given when the frame is made (index 0)
  };
  template <typename... Args>
  static void Warn(const item_state_t& state, Args&&... args);
  template <typename... Args>
  static void Warn(warn_at_t at, const item_state_t& state, Args&&... args);
  template <typename... Args>
  static void Hint(logger::hint_id_t about, const item_state_t& state, Args&&... args);
  static std::string DataName(const std::string& name, const std::string& dataSource, const std::optional<std::string>& label = std::nullopt);
  static std::string DataName(const Plot::Pad::Data& data);
  static bool SetsLook(const Plot::Pad::Data& data);  // a colour or marker style is set in the definition of the data
  // what the placeholders show of the definition of drawn data (its getters are for the painter)
  struct data_description_t {
    const std::string& name;
    const Plot::Pad::Data::data_info_t& dataInfo;
    const std::optional<Plot::Pad::Data::proj_info_t>& projInfo;
    const std::optional<double_t>& scaleFactor;
  };
  static data_description_t Describe(const Plot::Pad::Data& data) { return {data.GetName(), data.GetDataInfo(), data.GetProjInfo(), data.Modify().scaleFactor}; }
  // the modifiers of data, for the placeholders of what they change
  static const auto& ModifiersOf(const Plot::Pad::Data& data) { return data.Modify(); }
  static std::string DenominatorKey(const Plot::Pad::Ratio& ratio);  // the input of a denominator: name with the suffixes of its data and projection, and source
  template <typename ObjT>
  void DropStoredFunctions(item_state_t& state, ObjT* ptr, const char* reason);
  template <typename PtrT>
  void ApplyModifiers(item_state_t& state, PtrT& ptr, const Plot::Pad::Data::modify_t& m);
  void IgnoreModifier(item_state_t& state, const TObject* obj, const std::string& setting, const std::string& reason);
  void WarnUnsupported(item_state_t& state, const TObject* obj, bool requested, const char* what);
  // reports the requested modifiers only histograms take (rebinning, DivideBinWidth, Cumulative, NormalizeColumns/Rows)
  void WarnUnsupportedBinning(item_state_t& state, const TObject* obj, const Plot::Pad::Data::modify_t& m);
  // the axes (x, y, z) the modifiers rebin, by groups of bins or to edges
  static std::array<bool, 3> RebinnedAxes(const Plot::Pad::Data::modify_t& m);
  // whether the modifiers compute new contents from the old ones (normalising, scaling, rebinning, Cumulative, DivideBinWidth); not
  // Smooth or ScaleX
  static bool ChangesContents(const Plot::Pad::Data::modify_t& m);
  template <typename PtrT>
  void StoreDoubles(PtrT& ptr);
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
  void DivideRatio(item_state_t& state, T& data_ptr);
  template <typename T>
  void ProcessData(item_state_t& state, T&& data_ptr);
  template <class DataPtr>
  static size_t FrameDataIndex(const std::vector<DataPtr>& data, const data_buffer_t& dataBuffer);  // the data of a pad or those drawn
  static TObject* Input(const std::string& source, const std::string& key, const data_buffer_t& dataBuffer);
  static TObject* Input(const Plot::Pad::Data& data, const data_buffer_t& dataBuffer) { return Input(data.GetDataSource(), data.GetName() + data.GetDataInfo().GetNameSuffix(), dataBuffer); }
  std::optional<data_ptr_t> InputClone(TObject* input, const std::string& messageName, const std::optional<Plot::Pad::Data::proj_info_t>& projInfo, bool keepStoredRanges = false);
  std::optional<data_ptr_t> DenominatorClone(const Plot::Pad::Ratio& ratio, const data_buffer_t& dataBuffer);
  void AddAxisRoom(pad_state_t& padState);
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
  static std::pair<int32_t, int32_t> ProjectedBins(const TAxis* axis, double_t start, double_t end, bool isUserCoord, bool isAveraged);
  std::optional<data_ptr_t> GetProjection(TObject* obj, Plot::Pad::Data::proj_info_t projInfo);

  void CheckFontSizes(TList* list) const;
  std::tuple<uint32_t, uint32_t> GetTextDimensions(TLatex& text, TPad* pad) const;
  std::pair<double_t, double_t> GetTextExtentPixel(TLatex& text, TPad* pad);
  void HideClippedLabels(TPad* pad, TAxis* axis, char axisLabel);
  void DrawAxisLabels(pad_state_t& padState);
  static std::vector<double_t> LabelValues(TPad* pad, const TAxis* axis, char axisLabel);
  static std::vector<double_t> LabelValues(const TAxis* axis, double_t padMin, double_t padMax, bool isLog, double_t divisionScale = 1.);
  double_t MaxLabelWidth(TPad* pad, const TAxis* axis, char axisLabel);
  double_t MaxLabelWidth(TPad* pad, const TAxis* axis, const std::vector<double_t>& values, bool isLog);
  double_t LabelWidth(TPad* pad, const TAxis* axis, const std::string& text);
  static double_t TimeOffset(const TAxis* axis);
  static int32_t LabelExponent(const TAxis* axis, const std::vector<double_t>& values, bool isLog);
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
  void ReplaceData(TObject* data, const TObject* replacement);
  void DropData(TObject* data);
  void DrawColorScaleCell(TCanvas* canvas, Plot& plot, uint8_t padID);
  static bool IsHBarFrame(TPad* pad, const TH1* frame);
  static bool IsViewFrame(TPad* pad, const TH1* frame);
  static void RequireDrawableView(TPad* pad, const TH1* frame);
  // the axis of the pad showing an axis of a frame drawn with HBAR (hbar), and back: x and y swapped
  static char HBarAxis(char axisLabel, bool hbar) { return (hbar && axisLabel != 'Z') ? ((axisLabel == 'X') ? 'Y' : 'X') : axisLabel; }
  void DrawCommonTitle(TCanvas* canvas, char axisLabel, const std::vector<uint8_t>& pads, size_t index);
  // a text with a backslash is drawn by ROOT's TMathText, which crashes on incomplete formulas ({}, {x, \sqrt): completed, warned once per text
  void CompleteFormula(std::string& text);
  static void StackLines(std::string& text);
  // a setting that has no meaning where it is set: said once per plot (settings of pad 0 reach every pad)
  void ReportIgnored(const std::string& setting, const std::string& reason, bool plural = false);
  void ReportIgnored(const item_state_t& state, const std::string& setting, const std::string& reason);
  void NoteIgnored(int32_t padID, const std::string& setting, const std::string& reason, bool plural = false);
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
  void DrawImage(const Plot::Pad& pad, const Plot::Pad& padDefaults, TPad* pad_ptr, const Plot::Pad::ImageBox& box, const std::string& name);
  void DrawBox(std::variant<std::shared_ptr<Plot::Pad::LegendBox>, std::shared_ptr<Plot::Pad::TextBox>> box, const Plot::Pad& pad, const Plot::Pad& padDefaults, uint8_t padID,
               TPad* pad_ptr, uint8_t index);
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
  std::pair<int16_t, float_t> ColumnLegendFont(int16_t font, float_t size, const TVirtualPad* pad) const;
  void DrawShapes(pad_state_t& padState, Plot::Pad::Shape::layer_t layer, TObject* insertAfter);
  template <typename BoxType>
  std::pair<double_t, double_t> PlaceBox(const BoxType& box, coordinates_t coordinates, TPad* pad, double_t widthNDC, double_t heightNDC, double_t borderX, double_t borderY, const std::string& boxType) const;
  template <typename BoxType>
  static void ApplyBoxStyle(const BoxType& box, TPave* pave);
  static Color_t ColorWithAlpha(Color_t current, const std::optional<color_t>& color, const std::optional<float_t>& alpha);
  static std::string HistCommand(const std::string& histName, const std::string& commands);
  static std::string CppQuoted(const std::string& text);
  static std::pair<double_t, double_t> PadSizePixel(const TVirtualPad* pad);
  static bool IsLogAxis(const TVirtualPad* pad, char axisLabel);  // X horizontal, Y vertical, Z
  static void SetLogAxis(TVirtualPad* pad, char axisLabel, bool log);
  static std::pair<double_t, double_t> FrameRange(const TVirtualPad* pad, char axisLabel);   // along X or Y, in pad coordinates
  static std::pair<double_t, double_t> FrameValues(const TVirtualPad* pad, char axisLabel);  // along X or Y, in axis values
  static std::pair<double_t, double_t> TextPadSizePixel(const TVirtualPad* pad);
  double_t TextHeightPixel(int16_t textFont, float_t textSize, const TVirtualPad* pad) const;

  static std::vector<int16_t> GenerateGradientColors(int32_t nColors, const std::vector<std::tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, float_t alpha = 1.);
  static void CollectCustomColors(TObject* obj, std::set<int32_t>& colors);
  static void ForEachContained(TObject* obj, const std::function<void(TObject*, const char*)>& visit);
  static std::string ColorDefinitionCommand(const std::set<int32_t>& colors);
  static std::string GradientPaletteCommand(int32_t nColors, const std::vector<std::tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, float_t alpha);

  double_t mScale{1.};
  bool mOnScreen{};
  // set by the caller before a paint (SetSharedAxes, SetFlatPads)
  std::map<char, std::vector<std::vector<uint8_t>>> mSharedAxes;
  std::set<pad_axis_t> mCommonRanges;
  std::map<pad_axis_t, uint8_t> mRangeSetters;
  std::optional<std::set<uint8_t>> mFlatPads;
  std::set<pad_axis_t> mUnsharedAxes;  // those left out of their groups (SetFlatPads): they show the labels a layout hides
  // what one GeneratePlot builds up while it paints: reset at its start and end (mPaint = {})
  struct paint_state_t {
    std::string plotLabel;                          // the plot in hints (Plot::Label)
    std::map<uint8_t, TH1*> scaleHists;             // the frame histograms with a z axis, also in 3d views (owned by their pads)
    std::map<Plot::Pad::data_ref_t, look_t> looks;  // of the numerators of ratios of drawn data (CollectLooks)
    std::set<uint8_t> scalesInCells;                // pads whose colour scale a ColorScale() cell shows instead of the pad
    // axes labelled with SetLabels: the tick length of their pieces (the frame axis has none), for the placement of boxes
    std::map<std::pair<const TVirtualPad*, char>, double_t> labelTickLengths;
    std::set<const TVirtualPad*> polarMaps;  // the pads whose frame is the square around a flat polar map
    // per pad, the shapes behind the data that the web canvas moves into the layer of the data (their drawn IDs)
    std::map<uint8_t, std::set<uint32_t>> webBehindShapes;
    // on screen: the free user-defined line styles that stand in for styles 2-4 (their dash strings from gStyle), 0 if there is none
    std::array<Style_t, 3> screenDashStyles{};
    // histograms drawn as graphs (by an alias only graphs have), with the graph they are drawn as: their statistics box and placeholders refer to the histogram
    std::unordered_map<const TObject*, std::unique_ptr<TH1>> sourceHists;
    // under- and overflow of the 1d histograms whose flow bins are cleared for drawing: for <underflow> and <overflow>
    std::unordered_map<const TObject*, std::pair<double_t, double_t>> flowContents;
    // the automatic statistics boxes placed once all pads are drawn, by pad (see IsPlacedLast)
    std::map<uint8_t, std::vector<std::pair<std::unique_ptr<TPaveStats>, std::shared_ptr<const Plot::Pad::StatsBox>>>> lateStatsBoxes;
    std::vector<std::unique_ptr<TObject>> undrawn;  // data that is not drawn (an empty graph): deleted with the plot's temporaries
    // data with a legend row and statistics box but nothing to paint (a histogram without filled bins drawn as a graph), with its option, by pad and number
    std::map<std::pair<const TVirtualPad*, uint16_t>, std::pair<TObject*, std::string>> notPainted;
    // definition of the drawn data (also for the histogram a graph is drawn from): for <name>, <source>, <projection> and <selection>
    std::unordered_map<const TObject*, std::shared_ptr<const Plot::Pad::Data>> dataDefinitions;
    std::vector<std::tuple<const TPad*, double_t, double_t>> boxesAtSetPosition;  // pad and upper left corner (NDC) of the boxes of the plot not placed automatically
    // the input a projection was made from, keyed by the projection, for <projection> and <selection>: its axis titles and, per range of the
    // projection, the lower and upper end of its bins (or their labels), empty where the range takes in the under- or overflow
    struct projection_input_t {
      std::vector<std::string> axisTitles;
      std::vector<std::pair<std::string, std::string>> rangeEnds;
      std::vector<bool> isLabelled;
    };
    std::unordered_map<const TObject*, projection_input_t> projectionInputs;
    // the pad with the flat frame a graph or 2d graph is drawn in: <maximum> and <minimum> take the points inside the frame as painted (room
    // added to an axis widens it after the graph is drawn, horizontal bars show the contents along x), as those of histograms the bins in it
    // (a polar graph by the bins of its frame histogram: the pad of a polar frame has no such axes)
    std::unordered_map<const TObject*, std::pair<TPad*, const TH1*>> graphFrames;
    std::vector<std::tuple<TPad*, TGraph*, bool>> bands;  // drawn as error band, smoothed or not: see RefineBands
  };
  paint_state_t mPaint;
  // what one GeneratePlot leaves for the caller (the getters above): reset at its start
  struct paint_result_t {
    std::map<pad_axis_t, std::pair<double_t, double_t>> frameRanges;
    std::map<uint8_t, TH1*> frameHists;          // the frame histograms of the flat frames (owned by their pads)
    std::set<pad_axis_t> labelledAxes;           // the axes with bin labels of the flat frames of this paint
    std::set<uint8_t> contentScales;             // the pads whose colour scale shows the contents of a 3d histogram (the C axis)
    std::map<uint8_t, std::string> mapPalettes;  // the pads drawing a map: the command setting their palette
    std::string webAdaptation;                   // see GetWebAdaptation
    // the shared axes whose log scale found no positive data, and why it is ignored
    std::map<pad_axis_t, std::string> droppedLogs;
    std::map<pad_axis_t, std::string> emptyRanges;  // the shared axes with one range end beyond the data, and the warning
    std::unordered_map<const TObject*, std::string> dataLabels;
    std::vector<input_look_t> inputLooks;
  };
  paint_result_t mResult;
  // what is reported once for all paints of the painter
  std::set<std::pair<const TObject*, size_t>> mReportedStoredRanges;                 // input axes whose stored range a projection of this plot does not apply (reported once)
  std::set<std::tuple<const TObject*, uint8_t, int32_t, int32_t>> mReportedCutBins;  // projection ranges of this plot ending within bins (reported once)
  std::set<std::string> mReportedTexts;                                              // texts drawn as completed formulas (reported once)
  std::set<std::string> mReportedIgnored;                                            // settings without meaning where they are set (reported once)
  std::set<std::string> mReportedInvalid;                                            // NaN, infinite and too large values of data (reported once per plot)
  struct style_sizes_t {
    Width_t lineWidth;
    int32_t hatchesLineWidth;
    float_t endErrorSize;
    Style_t gridStyle;
    std::vector<std::string> lineStyles;
  };
  static inline std::optional<style_sizes_t> sUnscaledStyle;  // absolute sizes in gStyle before the scale of the last plot was applied
  static style_sizes_t StyleSizes();
  static void SetStyleSizes(const style_sizes_t& sizes);
};
}  // end namespace SciRooPlot
#endif  // SRC_PLOTPAINTER_H_

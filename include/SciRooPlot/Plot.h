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

#ifndef INCLUDE_SCIROOPLOT_PLOT_H_
#define INCLUDE_SCIROOPLOT_PLOT_H_

// make root style property enums available to user
#include <Rtypes.h>
#include <TAttFill.h>
#include <TAttLine.h>
#include <TAttMarker.h>
#include <TAttText.h>
#include <TColor.h>

#include <boost/property_tree/ptree.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <deque>
#include <functional>
#include <initializer_list>
#include <iosfwd>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace SciRooPlot
{
// enums stored by name in plot files: enum_names<T> lists the names of the values (numbered from 0) and says what they name in messages
template <typename T>
struct enum_names;
template <typename T>
std::string enum_name(T value)
{
  return enum_names<T>::names[static_cast<std::size_t>(value)];
}
template <typename T>
std::optional<T> enum_from_name(const std::string& name)
{
  for (std::size_t i = 0; i < std::size(enum_names<T>::names); ++i) {
    if (name == enum_names<T>::names[i]) return static_cast<T>(i);
  }
  return std::nullopt;
}

// aliases for the drawing options of ROOT: the base word names the appearance, suffixes add one feature each
// (1d: _xerr also draws the x errors, _endcaps draws end caps on the error bars, _smooth smooths, _nomarkers omits the markers;
//  2d: _col colours the lines by the contents, _fill fills by the contents, a trailing z also draws the colour axis)
// an alias that a data type cannot draw is reported and the data is drawn with the default of ROOT
#define DRAW_OPTIONS       \
  OPT(points, 0)           \
  OPT(points_xerr)         \
  OPT(points_endcaps)      \
  OPT(points_xerr_endcaps) \
  OPT(points_line)         \
  OPT(points_text)         \
  OPT(points_arrows)       \
  OPT(points_col)          \
  OPT(points_colz)         \
  OPT(line)                \
  OPT(curve)               \
  OPT(curve_clipped)       \
  OPT(hist)                \
  OPT(hist_open)           \
  OPT(hist_clipped)        \
  OPT(hist_open_clipped)   \
  OPT(bars)                \
  OPT(hbars)               \
  OPT(area)                \
  OPT(area_smooth)         \
  OPT(band)                \
  OPT(band_smooth)         \
  OPT(boxes)               \
  OPT(boxes_nomarkers)     \
  OPT(brackets)            \
  OPT(text)                \
  OPT(col)                 \
  OPT(colz)                \
  OPT(colz_text)           \
  OPT(col_clamped)         \
  OPT(colz_clamped)        \
  OPT(box)                 \
  OPT(iso)                 \
  OPT(lego)                \
  OPT(lego_col)            \
  OPT(lego_colz)           \
  OPT(lego_noborders)      \
  OPT(surf)                \
  OPT(surf_col)            \
  OPT(surf_colz)           \
  OPT(surf_fill)           \
  OPT(surf_fillz)          \
  OPT(surf_contours)       \
  OPT(surf_shaded)         \
  OPT(col_polar)           \
  OPT(colz_polar)          \
  OPT(lego_polar)          \
  OPT(lego_col_polar)      \
  OPT(surf_polar)          \
  OPT(surf_col_polar)      \
  OPT(triangles)           \
  OPT(triangles_wire)      \
  OPT(triangles_col)       \
  OPT(triangles_colz)      \
  OPT(triangles_fill)      \
  OPT(triangles_fillz)     \
  OPT(cont)                \
  OPT(cont_col)            \
  OPT(cont_colz)           \
  OPT(cont_fill)           \
  OPT(cont_fillz)          \
  OPT(cont_smooth)         \
  OPT(cont_smoothz)        \
  OPT(candle)              \
  OPT(candle_minmax)       \
  OPT(candle_mean)         \
  OPT(candle_notched)      \
  OPT(candle_points)       \
  OPT(candle_scatter)      \
  OPT(candle_meanline)     \
  OPT(violin)              \
  OPT(violin_minmax)
enum draw_option_t : uint8_t {
#define OPT(name, ...) name,
  DRAW_OPTIONS
#undef OPT
};
template <>
struct enum_names<draw_option_t> {
  static constexpr const char* what = "drawing option";
  static constexpr const char* names[] = {
#define OPT(name, ...) #name,
    DRAW_OPTIONS
#undef OPT
  };
};

// automatic placement of a legend or text: as close as possible to the corner of the frame where it fits best or to the given corner
#define BOX_PLACEMENTS    \
  PLACEMENT(best_corner)  \
  PLACEMENT(top_left)     \
  PLACEMENT(top_right)    \
  PLACEMENT(bottom_right) \
  PLACEMENT(bottom_left)
enum box_placement_t : uint8_t {
#define PLACEMENT(name) name,
  BOX_PLACEMENTS
#undef PLACEMENT
};
template <>
struct enum_names<box_placement_t> {
  static constexpr const char* what = "box placement";
  static constexpr const char* names[] = {
#define PLACEMENT(name) #name,
    BOX_PLACEMENTS
#undef PLACEMENT
  };
};

// coordinate system of the position of a box or a shape: fractions of the pad (0 to 1), fractions of the frame ((0, 0) lower left,
// (1, 1) upper right corner, beyond them outside of the frame; a 3d view: the pad within its margins, an empty layout cell and a pad
// with a polar graph: the whole pad) or axis values; for all boxes or shapes of a pad (Pad::SetDefaultBoxCoordinates, SetDefaultShapeCoordinates)
#define COORDINATE_SYSTEMS       \
  COORDINATES(pad_coordinates)   \
  COORDINATES(frame_coordinates) \
  COORDINATES(user_coordinates)
enum coordinates_t : uint8_t {
#define COORDINATES(name) name,
  COORDINATE_SYSTEMS
#undef COORDINATES
};
template <>
struct enum_names<coordinates_t> {
  static constexpr const char* what = "coordinate system";
  static constexpr const char* names[] = {
#define COORDINATES(name) #name,
    COORDINATE_SYSTEMS
#undef COORDINATES
  };
};

// whose errors a ratio carries: both propagated (the default; binomial with Ratio::SetCorrelated), only those of the numerator (e.g. data
// over simulation, the simulation's uncertainty shown as its own ratio band) or only those of the denominator
#define RATIO_ERRORS        \
  RATIO_ERROR(both_errors)  \
  RATIO_ERROR(numer_errors) \
  RATIO_ERROR(denom_errors)
enum ratio_errors_t : uint8_t {
#define RATIO_ERROR(name) name,
  RATIO_ERRORS
#undef RATIO_ERROR
};
template <>
struct enum_names<ratio_errors_t> {
  static constexpr const char* what = "choice of ratio errors";
  static constexpr const char* names[] = {
#define RATIO_ERROR(name) #name,
    RATIO_ERRORS
#undef RATIO_ERROR
  };
};

// what the numbers of a projection range are if not values on the axis (Data::ProjectX, Project, ProfileX, ...): the numbers of its bins
// (an enum class: its value is not taken for a limit of the range)
enum class range_unit_t : uint8_t { bin_numbers };
inline constexpr range_unit_t bin_numbers = range_unit_t::bin_numbers;

class PanelLayout;

// a shared pointer whose copy is a copy of the object (by its Clone, if it has one: a Ratio stays a Ratio), so that a copied pad owns its parts
template <class T>
class clone_ptr : public std::shared_ptr<T>
{
 public:
  clone_ptr() = default;
  clone_ptr(std::nullptr_t) {}  // NOLINT(runtime/explicit)
  template <class U, class = std::enable_if_t<std::is_convertible_v<U*, T*>>>
  clone_ptr(std::shared_ptr<U> ptr);  // NOLINT(runtime/explicit): the pointer of a new object (a Ratio for a Data)
  clone_ptr(const clone_ptr& other) : std::shared_ptr<T>(other.Copy()) {}
  clone_ptr(clone_ptr&&) noexcept = default;
  clone_ptr& operator=(const clone_ptr& other)
  {
    if (this != &other) std::shared_ptr<T>::operator=(other.Copy());
    return *this;
  }
  clone_ptr& operator=(clone_ptr&&) noexcept = default;
  ~clone_ptr() = default;

 private:
  template <class U, class = void>
  struct has_clone : std::false_type {
  };
  template <class U>
  struct has_clone<U, std::void_t<decltype(std::declval<const U&>().Clone())>> : std::true_type {
  };
  std::shared_ptr<T> Copy() const
  {
    if (!*this) return nullptr;
    if constexpr (has_clone<T>::value) {
      return (*this)->Clone();
    } else {
      return std::make_shared<T>(**this);
    }
  }
};
template <class T>
template <class U, class>
clone_ptr<T>::clone_ptr(std::shared_ptr<U> ptr) : std::shared_ptr<T>(std::move(ptr))
{
}

//**************************************************************************************************
/**
 * A colour: an index of ROOT (kRed + 1, 632) or rgb components, given as "#rrggbb" or {r, g, b} (each from 0 to 1).
 * ROOT draws with indices only: an rgb colour gets one when the plot is drawn (TColor::GetColor finds an existing colour of the same rgb),
 * since the index of a newly created colour depends on the process and cannot be stored with the plot definition. Transparency is set with
 * the alpha setters, as for indices.
 */
//**************************************************************************************************
class color_t
{
 public:
  color_t() = default;                       // kWhite
  color_t(int16_t index) : mIndex(index) {}  // NOLINT(runtime/explicit): a ROOT colour index is a colour
  color_t(const std::string& hex);           // NOLINT(runtime/explicit): "#rrggbb"
  // a string literal (not const char*: SetColor(0) would then be ambiguous between the index and a null pointer)
  template <std::size_t N>
  color_t(const char (&hex)[N]);  // NOLINT(runtime/explicit)
  color_t(double_t red, double_t green, double_t blue);
  bool operator==(const color_t& other) const { return mIndex == other.mIndex && mRGB == other.mRGB; }
  bool operator!=(const color_t& other) const { return !(*this == other); }

  std::optional<int16_t> GetIndex() const { return mIndex; }
  std::string ToString() const;                // the index as number or "#rrggbb"
  int16_t ToIndex() const;                     // index for ROOT (an rgb colour is looked up or created)
  std::array<float_t, 3> ToFractions() const;  // rgb from 0 to 1 (of the ROOT colour for an index)

 private:
  std::optional<int16_t> mIndex{0};
  std::array<uint8_t, 3> mRGB{};
};
template <std::size_t N>
color_t::color_t(const char (&hex)[N]) : color_t(std::string(hex))
{
}
std::ostream& operator<<(std::ostream& stream, const color_t& color);
std::istream& operator>>(std::istream& stream, color_t& color);

// colour, transparency, style and size of one attribute of a drawn object
struct layout_t {
  std::optional<color_t> color;        // marker, line, fill, text, border colour
  std::optional<float_t> alpha;        // marker, line, fill, text, border alpha
  std::optional<int16_t> style;        // marker, line, fill, border style, text font
  std::optional<float_t> scale;        // marker size, line width, text size, border width (a fill has none)
  void Update(const layout_t& other);  // takes over the values set in other
  // the checked setters of all style setters (what names the attribute in messages: "marker", "default line", "frame border" ..., of its
  // owner where it has a name: " of h"): a value that is not valid is warned about and ignored, the value set before stays; the setters
  // of all values together set nothing if one of them is not valid (each such value warned about)
  void SetMarker(int16_t newStyle, float_t size, color_t newColor, float_t newAlpha, const std::string& what, const std::string& of = {});
  void SetLine(int16_t newStyle, float_t width, color_t newColor, float_t newAlpha, const std::string& what, const std::string& of = {});  // also borders
  void SetFill(int16_t newStyle, color_t newColor, float_t newAlpha, const std::string& what, const std::string& of = {});
  void SetText(int16_t font, float_t size, color_t newColor, float_t newAlpha, const std::string& what, const std::string& of = {});
  void SetAlpha(float_t newAlpha, const std::string& what, const std::string& of = {});
  void SetMarkerStyle(int16_t newStyle, const std::string& what, const std::string& of = {});
  void SetMarkerSize(float_t size, const std::string& what, const std::string& of = {});
  void SetWidth(float_t width, const std::string& what, const std::string& of = {});  // of a line or border (rounded)
  void SetFont(int16_t font, const std::string& what, const std::string& of = {});
  void SetTextSize(float_t size, const std::string& what, const std::string& of = {});
  // of in messages: " of <name>" for data and ratios ("The marker alpha of h (2) is ignored"), " of plot <name> from group <group>" for
  // plots, nothing for the others
  template <class Owner>
  static std::string Of(const Owner& owner);
};

//**************************************************************************************************
/**
 * Setters of the marker, line, fill, text and border attributes, shared by the classes that have them (Derived: the class returned for chaining).
 */
//**************************************************************************************************
template <class Derived>
class MarkerSetters
{
 public:
  Derived& SetMarker(int16_t style, float_t size, color_t color, float_t alpha = 1.f);
  Derived& SetMarkerColor(color_t color);
  Derived& SetMarkerAlpha(float_t alpha);  // 0 (transparent) to 1 (opaque)
  Derived& SetMarkerStyle(int16_t style);  // ROOT's marker number, e.g. kFullCircle
  Derived& SetMarkerSize(float_t size);    // 1 is 8 pixels (base plots: 1.4)

 protected:
  const auto& GetMarkerColor() const { return mMarker.color; }
  const auto& GetMarkerAlpha() const { return mMarker.alpha; }
  const auto& GetMarkerStyle() const { return mMarker.style; }
  const auto& GetMarkerSize() const { return mMarker.scale; }
  void ReadMarker(const boost::property_tree::ptree& tree);
  void PutMarker(boost::property_tree::ptree& tree) const;
  layout_t mMarker;
};

template <class Derived>
class LineSetters
{
 public:
  Derived& SetLine(int16_t style, float_t width, color_t color, float_t alpha = 1.f);
  Derived& SetLineColor(color_t color);
  Derived& SetLineAlpha(float_t alpha);  // 0 (transparent) to 1 (opaque)
  Derived& SetLineStyle(int16_t style);  // ROOT's line style, e.g. kSolid, kDashed, kDotted
  Derived& SetLineWidth(float_t width);  // pixels, whole numbers (base plots: 5)

 protected:
  const auto& GetLineColor() const { return mLine.color; }
  const auto& GetLineAlpha() const { return mLine.alpha; }
  const auto& GetLineStyle() const { return mLine.style; }
  const auto& GetLineWidth() const { return mLine.scale; }
  void ReadLine(const boost::property_tree::ptree& tree);
  void PutLine(boost::property_tree::ptree& tree) const;
  layout_t mLine;
};

template <class Derived>
class FillSetters
{
 public:
  Derived& SetFill(int16_t style, color_t color, float_t alpha = 1.f);
  Derived& SetFillColor(color_t color);
  Derived& SetFillStyle(int16_t style);  // ROOT's fill style: 1001 solid, 0 none, 3001 to 3025 patterns
  Derived& SetFillAlpha(float_t alpha);  // 0 (transparent) to 1 (opaque)

 protected:
  const auto& GetFillColor() const { return mFill.color; }
  const auto& GetFillAlpha() const { return mFill.alpha; }
  const auto& GetFillStyle() const { return mFill.style; }
  void ReadFill(const boost::property_tree::ptree& tree);
  void PutFill(boost::property_tree::ptree& tree) const;
  layout_t mFill;
};

template <class Derived>
class TextSetters
{
 public:
  Derived& SetText(int16_t font, float_t size, color_t color, float_t alpha = 1.f);
  Derived& SetTextColor(color_t color);
  Derived& SetTextAlpha(float_t alpha);  // 0 (transparent) to 1 (opaque)
  Derived& SetTextFont(int16_t font);    // ROOT's font number: 42 is Helvetica with sizes as fraction of the pad, 43 the same with sizes in pixels
  Derived& SetTextSize(float_t size);    // fraction of the shorter side of the pad, e.g. 0.04, or pixels for fonts ending in 3, e.g. 43

 protected:
  const auto& GetTextColor() const { return mText.color; }
  const auto& GetTextAlpha() const { return mText.alpha; }
  const auto& GetTextFont() const { return mText.style; }
  const auto& GetTextSize() const { return mText.scale; }
  void ReadText(const boost::property_tree::ptree& tree);
  void PutText(boost::property_tree::ptree& tree) const;
  layout_t mText;
};

template <class Derived>
class BorderSetters
{
 public:
  Derived& SetBorder(int16_t style, float_t width, color_t color, float_t alpha = 1.f);
  Derived& SetBorderColor(color_t color);
  Derived& SetBorderAlpha(float_t alpha);  // 0 (transparent) to 1 (opaque)
  Derived& SetBorderStyle(int16_t style);  // as SetLineStyle
  Derived& SetBorderWidth(float_t width);  // pixels, whole numbers; 0: no border

 protected:
  const auto& GetBorderColor() const { return mBorder.color; }
  const auto& GetBorderAlpha() const { return mBorder.alpha; }
  const auto& GetBorderStyle() const { return mBorder.style; }
  const auto& GetBorderWidth() const { return mBorder.scale; }
  void ReadBorder(const boost::property_tree::ptree& tree);
  void PutBorder(boost::property_tree::ptree& tree) const;
  layout_t mBorder;
};

// position of a box or an image (or its automatic placement), its size and the coordinate system of both
template <class Derived>
class PositionSetters
{
 public:
  Derived& SetPosition(double_t x, double_t y);                        // upper left corner, fractions of the frame unless other coordinates are set
  Derived& SetPadCoordinates();                                        // position and size as fractions of the pad
  Derived& SetFrameCoordinates();                                      // position and size as fractions of the frame, (0, 0) is its lower left and (1, 1) its upper right corner (default)
  Derived& SetUserCoordinates();                                       // position as axis values, size as fractions of the pad
  Derived& SetAutoPlacement(box_placement_t placement = best_corner);  // placed where it covers no data, close to the best or the given corner of the frame

 protected:
  double_t GetXPosition() const { return mX.value_or(0.); }
  double_t GetYPosition() const { return mY.value_or(0.); }
  const auto& GetWidth() const { return mWidth; }
  const auto& GetHeight() const { return mHeight; }
  const auto& GetPlacement() const { return mPlacement; }
  const auto& GetCoordinateSystem() const { return mCoordinateSystem; }  // none: the default of the pad
  bool IsAutoPlacement() const { return mPlacement.has_value(); }
  void ReadPosition(const boost::property_tree::ptree& tree);
  void PutPosition(boost::property_tree::ptree& tree) const;
  std::optional<double_t> mX;
  std::optional<double_t> mY;
  std::optional<double_t> mWidth;
  std::optional<double_t> mHeight;
  std::optional<coordinates_t> mCoordinateSystem;
  std::optional<box_placement_t> mPlacement;  // automatic placement (instead of the position given by x and y)
};

//**************************************************************************************************
/**
 * A plot: its size, its pads and what is drawn in them.
 */
//**************************************************************************************************
class Plot : public FillSetters<Plot>
{
 public:
  class Pad;

  Plot() = default;
  explicit Plot(const boost::property_tree::ptree& plotTree);
  explicit Plot(const std::string& name, const std::string& group = "", const std::optional<std::string>& basePlot = {});  // the group may have subgroups: "group/subgroup"
  Plot(const std::string& name, const PanelLayout& layout);                                                                // a base plot with the panels and sizes of the layout and the look of the shipped base plots
  Pad& operator[](uint8_t padID) { return mPads[padID]; }                                                                  // pad number, counted from 1; 0: defaults for all pads
  Pad& GetPad(uint8_t padID) { return mPads[padID]; }                                                                      // as plot[padID]
  void operator+=(const Plot& plot);                                                                                       // adds the pads and settings of the plot, which win over those set here
  friend Plot operator+(const Plot& basePlot, const Plot& plot);
  Plot(const Plot& other, const std::string& name, const std::optional<std::string>& group = {});  // copy with another name and, if given, another group
  void Print() const { Plot::Print(GetPropertyTree(), "Plot"); }

  Plot& SetName(const std::string& name);
  Plot& SetGroup(const std::string& group);                                         // may have subgroups: "group/subgroup"
  Plot& AppendGroup(const std::string& subgroup);                                   // adds a subgroup to the group
  Plot& SetDescription(const std::string& description);                             // what the plot shows, in a sentence; listed with the plot
  Plot& SetBasePlot(const std::string& basePlot);                                   // name of the base plot the plot builds on
  Plot& SetDimensions(int32_t width, int32_t height, bool fixAspectRatio = false);  // size of the plot, pixels; fixAspectRatio: keeps the proportions when its window is resized
  Plot& SetWidth(int32_t width);                                                    // pixels
  Plot& SetHeight(int32_t height);                                                  // pixels
  Plot& SetFixAspectRatio(bool fixAspectRatio = true);                              // keeps the proportions when the window is resized
  Plot& SetTransparent();                                                           // no background fill
  // the pads share range, log scale and time format of the axis ('X', 'Y' or 'Z'): what one of them (or pad 0) sets holds for all, without a
  // range they show the union of their ranges; touching panels of a base plot share x per column and y per row already; a pad listed again
  // leaves its earlier group, an empty list undoes all groups of the axis; 3d views (lego, surfaces) share only z, polar drawings nothing,
  // 3d histograms share the range of their colour axis 'C' in a z group
  Plot& ShareAxis(char axis, const std::vector<uint8_t>& pads);
  const std::string& GetName() const { return mName; }
  const std::string& GetGroup() const { return mGroup; }

 protected:
  friend class PlotManager;
  friend class PlotPainter;
  friend class PanelLayout;

  // accessors for internal use by manager and painter
  const auto& GetDescription() const { return mDescription; }
  const auto& GetBasePlotName() const { return mBasePlot; }
  const auto& GetUniqueName() const { return mUniqueName; }
  boost::property_tree::ptree GetPropertyTree() const;
  auto& GetPads() { return mPads; }
  const auto& GetPads() const { return mPads; }

  const auto& GetHeight() const { return mPlotDimensions.height; }
  const auto& GetWidth() const { return mPlotDimensions.width; }
  const auto& IsFixAspectRatio() const { return mPlotDimensions.fixAspectRatio; }
  uint16_t GetDataCount() const;
  // the plot with the ratios of its drawn data (AddRatio({1, 2}, {1, 1})) made from what these data are now; a ratio whose data the plot
  // does not have is left out, with what is wrong
  bool RefersToData() const;
  Plot WithRatioInputs(std::vector<std::string>& problems) const;
  // the groups of pads sharing an axis, as the layout and ShareAxis declared them (groups of at least two pads)
  struct shared_group_t {
    std::vector<uint8_t> pads;
    bool fromLayout{};
  };
  std::map<char, std::vector<shared_group_t>> GetSharedAxes() const;
  // rows (X) and columns (Y) of touching panels whose axis title is drawn once for all of them
  const auto& GetCommonTitles() const { return mCommonTitles; }

  static void Print(const boost::property_tree::ptree& pt, const std::string& name);

 private:
  struct dimension_t {
    std::optional<int32_t> width;
    std::optional<int32_t> height;
    std::optional<bool> fixAspectRatio;
  };
  void UpdateUniqueName();

  template <class>
  friend class MarkerSetters;
  template <class>
  friend class LineSetters;
  template <class>
  friend class FillSetters;
  template <class>
  friend class TextSetters;
  template <class>
  friend class BorderSetters;
  template <class>
  friend class PositionSetters;
  friend struct layout_t;

  // helpers (also used by the nested classes and the setter groups)
  static std::optional<std::string> NameError(const std::string& name, bool isGroup = false);
  static std::string NormalizeGroup(const std::string& group);
  // a plot in messages, after "plot": "<name> from group <group>" (coloured)
  static std::string Label(const std::string& name, const std::string& group);
  static std::string Label(const Plot& plot) { return Label(plot.mName, plot.mGroup); }
  static float_t RoundWidth(float_t width, const char* what);
  // a value that cannot mean anything is reported where it is set and ignored, so that what was set before stays (false: ignored)
  static bool CheckAlpha(float_t alpha, const std::string& what);
  static std::string Shown(double value);  // for messages: a float_t as it was given
  static bool CheckFinite(double value, const std::string& what);
  static bool CheckNotNegative(double value, const std::string& what);
  static bool CheckPositive(double value, const std::string& what);
  static bool CheckFraction(double value, const std::string& what);                     // 0 to 1
  static bool CheckCount(int64_t count, const std::string& what);                       // at least one
  static bool CheckEdges(const std::vector<double_t>& edges, const std::string& what);  // at least two, finite and increasing
  static bool CheckPixels(int64_t size, const std::string& what);                       // a side of a canvas: 1 to 32767 pixels
  static bool CheckFont(int16_t font, const std::string& what = "text font");
  static bool CheckMarkerStyle(int16_t style, const std::string& what);                 // ROOT's markers and their thicker versions up to line width 10
  static std::string DataPath(const std::string& name, const std::string& dataSource);  // the path of data in its source: no leading '/'
  // placeholders naming data (<mean:1>, <mean:1@2>) in texts, legend titles and rows without data
  static bool NamesOtherPads(const std::string& text);
  static void ShiftPlaceholders(std::string& text, uint16_t offset);
  static void ShiftPlaceholdersOfPads(std::string& text, const std::map<uint8_t, uint16_t>& offsets);
  // adds offsetOf(pad) to the data numbers of the placeholders naming data of the pad (ofPads false, pad 0) or of a pad (true, up to 999)
  static void ShiftDataNumbers(std::string& text, bool ofPads, const std::function<uint16_t(uint16_t)>& offsetOf);
  static void Quietly(bool quiet, const std::function<void()>& call);  // without messages if quiet
  static std::optional<float_t> RoundWidth(const std::optional<float_t>& width, const char* what);
  // the value of a key, left unset (with a warning naming the key) if the check of its setter refuses it
  template <typename T, typename Value>
  static void ReadValid(const boost::property_tree::ptree& tree, std::optional<T>& target, const std::string& key, bool (*check)(Value value, const std::string& what));
  static void ReadWidthFromTree(const boost::property_tree::ptree& tree, std::optional<float_t>& target, const char* key);
  // keys <prefix>color, <prefix>alpha, <prefix><style> and <prefix><scale> (none without scale key, a width is rounded)
  static void ReadLayout(const boost::property_tree::ptree& tree, layout_t& layout, const std::string& prefix, const char* style, const char* scale = nullptr);
  static void PutLayout(boost::property_tree::ptree& tree, const layout_t& layout, const std::string& prefix, const char* style, const char* scale = nullptr);
  // an enum of enum_names stored by its name (an unknown name stops loading the plot)
  template <typename T>
  static void ReadNamed(const boost::property_tree::ptree& tree, std::optional<T>& value, const char* key);
  template <typename T>
  static void PutNamed(boost::property_tree::ptree& tree, const std::optional<T>& value, const char* key);
  // a pad number of a saved plot (a number above 255 would wrap around and replace another pad)
  static uint8_t CheckedPadID(int64_t padID);

  std::string mName;
  std::string mGroup;
  std::string mUniqueName;
  std::optional<std::string> mDescription;
  std::optional<std::string> mBasePlot;
  dimension_t mPlotDimensions;
  std::map<uint8_t, Pad> mPads;
  struct shared_axis_t {
    char axis{};
    std::vector<uint8_t> pads;  // empty: undoes the groups of the axis declared before
    bool fromLayout{};          // declared by the layout (touching panels) or the base plot, not with ShareAxis
  };
  std::vector<shared_axis_t> mSharedAxes;                            // in the order of the declarations: a later one wins
  std::vector<std::pair<char, std::vector<uint8_t>>> mCommonTitles;  // declared by the layout
};

//**************************************************************************************************
/**
 * A part of a plot with its own axes, data, legends and texts.
 */
//**************************************************************************************************
class Plot::Pad : public FillSetters<Pad>
{
 public:
  class Data;
  using data_ref_t = std::pair<uint32_t, uint32_t>;  // {pad, data}: data drawn in the plot, counting from 1
  class Ratio;
  class Axis;
  template <class BoxType>
  class Box;
  class TextBox;
  class LegendBox;
  class LegendEntry;
  class StatsBox;
  class Shape;
  class ImageBox;

  Pad() = default;
  explicit Pad(const boost::property_tree::ptree& padTree);
  Pad(const Pad& other) = default;  // with copies of the data, boxes and shapes
  Pad(Pad&&) = default;
  Pad& operator=(const Pad& other) = default;
  Pad& operator=(Pad&&) = default;
  // adds the settings, data, boxes and shapes of the pad (its data after those of this pad: the data numbers of its legend rows and
  // texts are shifted, placeholders naming other pads keep them), e.g. p[2] += p[1]
  void operator+=(const Pad& pad);
  // 'X', 'Y', 'Z', or 'C': the content of a 3d histogram, whose z axis is binned: its colour scale (range, title, title and label look,
  // SetColorScaleOffset/SetColorScaleWidth; the settings of Z are those of the binned axis only; ROOT colours the boxes linearly, so no log scale)
  Axis& operator[](const char axis);
  Data& operator()(uint16_t dataID);  // as GetData
  void Print() const { Plot::Print(GetPropertyTree(), "Pad"); }

  Data& AddData(const std::string& name, const std::string& dataSource, const std::optional<std::string>& label = {});  // label: text of its legend row, may hold values of the data: "mean = <mean[.2f]>"
  Data& AddData(const Data& data, const std::optional<std::string>& label = {});                                        // data prepared before, e.g. from a template
  Data& AddFunction(const std::string& function, const std::optional<std::string>& label = {});                         // formula as for a TF1, e.g. "sin(x)/x"; of x and y: a 2d function

  Data& AddPoints(const std::vector<double_t>& x, const std::vector<double_t>& y, const std::optional<std::string>& label = {});  // points at (x[i], y[i])
  Data& AddPoints(const std::vector<std::pair<double_t, double_t>>& positions, const std::optional<std::string>& label = {});     // points given as pairs (x, y)

  // looks like the numerator; without a data source the denominator takes that of the numerator
  Ratio& AddRatio(const Data& numerator, const Data& denominator, const std::optional<std::string>& label = {});
  Ratio& AddRatio(const Ratio& ratio, const std::optional<std::string>& label = {});  // ratio prepared before
  // of data drawn in the plot, given as {pad, data} (both counting from 1), e.g. AddRatio({1, 2}, {1, 1}): the inputs, selections, modifiers
  // and look are those the data have when the plot is made; what is set on the ratio wins and leaves the data as they are
  Ratio& AddRatio(data_ref_t numeratorRef, data_ref_t denominatorRef, const std::optional<std::string>& label = {});
  Ratio& AddRatio(data_ref_t numeratorRef, const Data& denominator, const std::optional<std::string>& label = {});
  Ratio& AddRatio(const Data& numerator, data_ref_t denominatorRef, const std::optional<std::string>& label = {});
  // names and data sources of numerator and denominator
  Ratio& AddRatio(const std::string& numeratorName, const std::string& numeratorDataSource,
                  const std::string& denominatorName, const std::string& denominatorDataSource,
                  const std::optional<std::string>& label = {});

  TextBox& AddText(double_t xPos, double_t yPos, const std::string& text);                // upper left corner, fractions of the frame
  TextBox& AddText(double_t xPos, double_t yPos, const std::vector<std::string>& lines);  // upper left corner, fractions of the frame, one text per line
  TextBox& AddText(const std::string& text);                                              // placed automatically where it covers no data
  TextBox& AddText(const std::vector<std::string>& lines);                                // placed automatically where it covers no data, one text per line
  TextBox& AddText(box_placement_t placement, const std::string& text);                   // as close as possible to this corner of the frame
  TextBox& AddText(box_placement_t placement, const std::vector<std::string>& lines);     // as close as possible to this corner of the frame, one text per line
  // (for braced lists of lines, which would otherwise be ambiguous with std::string's iterator constructor)
  TextBox& AddText(double_t xPos, double_t yPos, std::initializer_list<std::string> lines);
  TextBox& AddText(std::initializer_list<std::string> lines);
  TextBox& AddText(box_placement_t placement, std::initializer_list<std::string> lines);
  LegendBox& AddLegend(double_t xPos, double_t yPos, const std::optional<std::string>& title = {});  // upper left corner, fractions of the frame; its rows are the data with a label
  LegendBox& AddLegend(const std::optional<std::string>& title = {});                                // placed automatically where it covers no data; its rows are the data with a label
  LegendBox& AddLegend(box_placement_t placement, const std::optional<std::string>& title = {});     // as close as possible to this corner of the frame; its rows are the data with a label
  ImageBox& AddImage(double_t xPos, double_t yPos, const std::string& path);                         // image file (png, jpg, ...), upper left corner, fractions of the frame; default width: 0.2 of the frame
  ImageBox& AddImage(const std::string& path);                                                       // image file, placed automatically where it covers no data
  ImageBox& AddImage(box_placement_t placement, const std::string& path);                            // image file, as close as possible to this corner of the frame

  // shapes: drawn in the pad but not data (never in the axis ranges, not numbered with the data, no legend row)

  Shape& AddLine(std::pair<double_t, double_t> pos1, std::pair<double_t, double_t> pos2);       // from pos1 to pos2 in axis values, not cut at the frame
  Shape& AddArrow(std::pair<double_t, double_t> pos1, std::pair<double_t, double_t> pos2);      // from pos1 to pos2 in axis values, not cut at the frame
  Shape& AddVerticalLine(double_t x);                                                           // over the height of the frame
  Shape& AddHorizontalLine(double_t y);                                                         // over the width of the frame
  Shape& AddRegion(std::pair<double_t, double_t> pos1, std::pair<double_t, double_t> pos2);     // rectangle between two corners in axis values, cut at the frame
  Shape& AddRegionX(double_t x1, double_t x2);                                                  // from x1 to x2 over the height of the frame
  Shape& AddRegionY(double_t y1, double_t y2);                                                  // from y1 to y2 over the width of the frame
  Shape& AddEllipse(std::pair<double_t, double_t> center, double_t radiusX, double_t radiusY);  // centre and radii in axis values
  Shape& AddPolygon(const std::vector<std::pair<double_t, double_t>>& points);                  // corners in axis values, closed automatically, cut at the frame

  Axis& GetAxis(const char axis);          // 'X', 'Y', 'Z', or 'C' for the colour scale of a 3d histogram
  Data& GetData(uint16_t dataID);          // number in the order added, counted from 1
  LegendBox& GetLegend(uint8_t legendID);  // number in the order added, counted from 1
  TextBox& GetText(uint8_t textID);        // number in the order added, counted from 1
  Shape& GetShape(uint8_t shapeID);        // number in the order added, counted from 1
  ImageBox& GetImage(uint8_t imageID);     // number in the order added, counted from 1

  Data& SetRefFunc(const std::string& refFunc);                            // function drawn behind the data, e.g. "1" in a ratio pad; "": none, also not that of the base plot
  Data& SetFrame(const std::string& name, const std::string& dataSource);  // data that only defines the axes: not drawn, not numbered
  Data& SetFrame(const Data& data);                                        // data that only defines the axes: not drawn, not numbered

  Pad& SetPosition(double_t xlow, double_t ylow, double_t xup, double_t yup);  // lower left and upper right corner, fractions of the plot
  Pad& SetMargins(float_t top, float_t bottom, float_t left, float_t right);   // space around the frame, fractions of the pad
  Pad& SetTopMargin(float_t top);                                              // fraction of the pad height
  Pad& SetBottomMargin(float_t bottom);                                        // fraction of the pad height
  Pad& SetRightMargin(float_t right);                                          // fraction of the pad width
  Pad& SetLeftMargin(float_t left);                                            // fraction of the pad width
  Pad& SetView(double_t theta, double_t phi);                                  // direction of 3d views, degrees: theta above the x-y plane, phi around the z axis (ROOT: 30, 30)
  Pad& SetPalette(int32_t palette, std::optional<float_t> alpha = {});         // colours of 2d and 3d data: ROOT's palette, e.g. kBird; alpha: 0 (transparent) to 1 (opaque)
  // gradient through (r, g, b, position), all from 0 to 1 (default: 255 colours)
  Pad& SetPalette(const std::vector<std::tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, std::optional<float_t> alpha = {}, std::optional<int32_t> nColors = {});
  // gradient through (colour, position), positions from 0 to 1 (default: 255 colours)
  Pad& SetPalette(const std::vector<std::pair<color_t, float_t>>& gradient, std::optional<float_t> alpha = {}, std::optional<int32_t> nColors = {});
  Pad& SetDefaultTextSize(float_t size);  // fraction of the shorter side of the pad, e.g. 0.04, or pixels for fonts ending in 3, e.g. 43
  Pad& SetDefaultTextColor(color_t color);
  Pad& SetDefaultTextAlpha(float_t alpha);                                                                                 // 0 (transparent) to 1 (opaque)
  Pad& SetDefaultTextFont(int16_t font);                                                                                   // ROOT's font number: 42 is Helvetica with sizes as fraction of the pad, 43 the same with sizes in pixels
  Pad& SetDefaultAlpha(float_t alpha);                                                                                     // of markers, lines and fills, 0 (transparent) to 1 (opaque)
  Pad& SetDefaultColors(const std::vector<color_t>& colors);                                                               // for markers, lines and fills: one per data in the order added, then again from the first
  Pad& SetDefaultColors(std::initializer_list<color_t> colors) { return SetDefaultColors(std::vector<color_t>(colors)); }  // a braced list of colours (also hex strings)
  // for markers, lines and fills: gradient through (r, g, b, position), over nColors colours (default: one per data)
  Pad& SetDefaultColors(const std::vector<std::tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, std::optional<float_t> alpha = {}, std::optional<int32_t> nColors = {});
  // for markers, lines and fills: gradient through (colour, position), over nColors colours (default: one per data)
  Pad& SetDefaultColors(const std::vector<std::pair<color_t, float_t>>& gradient, std::optional<float_t> alpha = {}, std::optional<int32_t> nColors = {});
  Pad& SetDefaultMarkerAlpha(float_t alpha);                                                                                           // 0 (transparent) to 1 (opaque)
  Pad& SetDefaultMarkerSize(float_t size);                                                                                             // 1 is 8 pixels (base plots: 1.4)
  Pad& SetDefaultMarkerColors(const std::vector<color_t>& colors);                                                                     // one per data in the order added, then again from the first
  Pad& SetDefaultMarkerColors(std::initializer_list<color_t> colors) { return SetDefaultMarkerColors(std::vector<color_t>(colors)); }  // a braced list of colours (also hex strings)
  // gradient through (r, g, b, position), over nColors colours (default: one per data)
  Pad& SetDefaultMarkerColors(const std::vector<std::tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, std::optional<float_t> alpha = {}, std::optional<int32_t> nColors = {});
  // gradient through (colour, position), over nColors colours (default: one per data)
  Pad& SetDefaultMarkerColors(const std::vector<std::pair<color_t, float_t>>& gradient, std::optional<float_t> alpha = {}, std::optional<int32_t> nColors = {});
  Pad& SetDefaultMarkerStyles(const std::vector<int16_t>& styles);                                                                 // one per data in the order added, then again from the first
  Pad& SetDefaultLineAlpha(float_t alpha);                                                                                         // 0 (transparent) to 1 (opaque)
  Pad& SetDefaultLineWidth(float_t width);                                                                                         // pixels, whole numbers (base plots: 5)
  Pad& SetDefaultLineColors(const std::vector<color_t>& colors);                                                                   // one per data in the order added, then again from the first
  Pad& SetDefaultLineColors(std::initializer_list<color_t> colors) { return SetDefaultLineColors(std::vector<color_t>(colors)); }  // a braced list of colours (also hex strings)
  // gradient through (r, g, b, position), over nColors colours (default: one per data)
  Pad& SetDefaultLineColors(const std::vector<std::tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, std::optional<float_t> alpha = {}, std::optional<int32_t> nColors = {});
  // gradient through (colour, position), over nColors colours (default: one per data)
  Pad& SetDefaultLineColors(const std::vector<std::pair<color_t, float_t>>& gradient, std::optional<float_t> alpha = {}, std::optional<int32_t> nColors = {});
  Pad& SetDefaultLineStyles(const std::vector<int16_t>& styles);                                                                   // one per data in the order added, then again from the first
  Pad& SetDefaultFillAlpha(float_t alpha);                                                                                         // 0 (transparent) to 1 (opaque)
  Pad& SetDefaultFillColors(const std::vector<color_t>& colors);                                                                   // one per data in the order added, then again from the first
  Pad& SetDefaultFillColors(std::initializer_list<color_t> colors) { return SetDefaultFillColors(std::vector<color_t>(colors)); }  // a braced list of colours (also hex strings)
  // gradient through (r, g, b, position), over nColors colours (default: one per data)
  Pad& SetDefaultFillColors(const std::vector<std::tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, std::optional<float_t> alpha = {}, std::optional<int32_t> nColors = {});
  // gradient through (colour, position), over nColors colours (default: one per data)
  Pad& SetDefaultFillColors(const std::vector<std::pair<color_t, float_t>>& gradient, std::optional<float_t> alpha = {}, std::optional<int32_t> nColors = {});
  Pad& SetDefaultFillStyles(const std::vector<int16_t>& styles);  // one per data in the order added, then again from the first
  Pad& SetDefaultCandleBoxRange(float_t range);                   // fraction of the entries within the box of a candle (ROOT: 0.5)
  Pad& SetDefaultCandleWhiskerRange(float_t range);               // fraction of the entries within the whiskers of candle_minmax and candle_meanline (ROOT: 1)
  Pad& SetDefaultBoxCoordinates(coordinates_t coordinates);       // of legends, texts, statistics boxes and images that set none (default: frame_coordinates)
  Pad& SetDefaultShapeCoordinates(coordinates_t coordinates);     // of shapes that set none (default: user_coordinates)
  Pad& SetTransparent();                                          // no background fill
  Pad& SetFrameFill(int16_t style, color_t color, float_t alpha = 1.f);
  Pad& SetFrameFillColor(color_t color);
  Pad& SetFrameFillStyle(int16_t style);  // as SetFillStyle
  Pad& SetFrameFillAlpha(float_t alpha);  // 0 (transparent) to 1 (opaque)
  Pad& SetFrameBorder(int16_t style, float_t width, color_t color, float_t alpha = 1.f);
  Pad& SetFrameBorderColor(color_t color);
  Pad& SetFrameBorderAlpha(float_t alpha);  // 0 (transparent) to 1 (opaque)
  Pad& SetFrameBorderStyle(int16_t style);  // as SetLineStyle
  Pad& SetFrameBorderWidth(float_t width);  // pixels, whole numbers; 0: no border
  Pad& SetFrameTransparent();               // no fill inside the frame
  Pad& SetRedrawAxes(bool redraw = true);   // draws the axes again on top of the data, which may cover their ticks (base plots: on for 2d)
  Pad& AcceptHint(const std::string& id);   // the hint with this id (printed after it) is meant and not given again for this pad; pad 0: for all pads

 protected:
  friend class PlotManager;
  friend class PlotPainter;
  friend class Plot;
  friend class PanelLayout;

  boost::property_tree::ptree GetPropertyTree() const;

  auto& GetData() { return mData; }
  const auto& GetData() const { return mData; }
  auto& GetLegendBoxes() { return mLegendBoxes; }
  const auto& GetLegendBoxes() const { return mLegendBoxes; }
  auto& GetTextBoxes() { return mTextBoxes; }
  const auto& GetTextBoxes() const { return mTextBoxes; }
  auto& GetShapes() { return mShapes; }
  const auto& GetShapes() const { return mShapes; }
  auto& GetImageBoxes() { return mImageBoxes; }
  const auto& GetImageBoxes() const { return mImageBoxes; }
  static std::vector<std::tuple<float_t, float_t, float_t, float_t>> GradientEndpoints(const std::vector<std::pair<color_t, float_t>>& gradient);
  static bool CheckGradient(const std::vector<std::tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, std::optional<int32_t> nColors, const std::string& setter);
  uint16_t GetDataCount() const { return mData.size(); }

  const auto& GetAxes() const { return mAxes; }
  const auto& GetXLow() const { return mPosition.xlow; }
  const auto& GetYLow() const { return mPosition.ylow; }
  const auto& GetXUp() const { return mPosition.xup; }
  const auto& GetYUp() const { return mPosition.yup; }
  const auto& GetMarginTop() const { return mMargins.top; }
  const auto& GetMarginBottom() const { return mMargins.bottom; }
  const auto& GetMarginLeft() const { return mMargins.left; }
  const auto& GetMarginRight() const { return mMargins.right; }
  const auto& GetViewTheta() const { return mView.theta; }
  const auto& GetViewPhi() const { return mView.phi; }
  const auto& GetPalette() const { return mPalette.index; }
  const auto& GetPaletteGradient() const { return mPalette.colorGradient; }
  const auto& GetFrameFillColor() const { return mFrameFill.color; }
  const auto& GetFrameFillStyle() const { return mFrameFill.style; }
  const auto& GetFrameFillAlpha() const { return mFrameFill.alpha; }
  const auto& GetFrameBorderColor() const { return mFrameBorder.color; }
  const auto& GetFrameBorderAlpha() const { return mFrameBorder.alpha; }
  const auto& GetFrameBorderStyle() const { return mFrameBorder.style; }
  const auto& GetFrameBorderWidth() const { return mFrameBorder.scale; }
  const auto& GetDefaultTextColor() const { return mText.color; }
  const auto& GetDefaultTextAlpha() const { return mText.alpha; }
  const auto& GetDefaultTextFont() const { return mText.style; }
  const auto& GetDefaultTextSize() const { return mText.scale; }
  const auto& GetDefaultMarkerSize() const { return mMarkerDefaults.scale; }
  const auto& GetDefaultMarkerAlpha() const { return mMarkerDefaults.alpha; }
  const auto& GetDefaultMarkerStyles() const { return mMarkerDefaults.styles; }
  const auto& GetDefaultMarkerColors() const { return mMarkerDefaults.colors; }
  const auto& GetDefaultMarkerColorsGradient() const { return mMarkerDefaults.colorGradient; }
  const auto& GetDefaultLineWidth() const { return mLineDefaults.scale; }
  const auto& GetDefaultLineAlpha() const { return mLineDefaults.alpha; }
  const auto& GetDefaultLineColors() const { return mLineDefaults.colors; }
  const auto& GetDefaultLineColorsGradient() const { return mLineDefaults.colorGradient; }
  const auto& GetDefaultLineStyles() const { return mLineDefaults.styles; }
  const auto& GetDefaultFillAlpha() const { return mFillDefaults.alpha; }
  const auto& GetDefaultFillColors() const { return mFillDefaults.colors; }
  const auto& GetDefaultFillColorsGradient() const { return mFillDefaults.colorGradient; }
  const auto& GetDefaultFillStyles() const { return mFillDefaults.styles; }
  const auto& GetDefaultCandleBoxRange() const { return mCandleOptionDefaults.boxRange; }
  const auto& GetDefaultCandleWhiskerRange() const { return mCandleOptionDefaults.whiskerRange; }
  const auto& GetDefaultBoxCoordinates() const { return mBoxCoordinates; }
  const auto& GetDefaultShapeCoordinates() const { return mShapeCoordinates; }
  const auto& GetRedrawAxes() const { return mRedrawAxes; }
  const auto& GetAcceptedHints() const { return mAcceptedHints; }
  bool GetIsEmptyCell() const { return mIsEmptyCell; }
  const auto& GetColorScaleOf() const { return mColorScaleOf; }
  const auto& GetHiddenNextTo() const { return mHiddenNextTo; }
  const auto& GetRefFunc() const { return mRefFunc; }
  const auto& GetFrame() const { return mFrame; }

 private:
  struct pad_position_t {
    std::optional<double_t> xlow;
    std::optional<double_t> ylow;
    std::optional<double_t> xup;
    std::optional<double_t> yup;
  };
  struct pad_margin_t {
    std::optional<float_t> top;
    std::optional<float_t> bottom;
    std::optional<float_t> left;
    std::optional<float_t> right;
  };
  struct pad_view_t {
    std::optional<double_t> theta;
    std::optional<double_t> phi;
  };
  struct gradient_color_t {
    std::optional<std::vector<std::tuple<float_t, float_t, float_t, float_t>>> rgbEndpoints;
    std::optional<float_t> alpha;
    std::optional<int32_t> nColors;
    void Read(const boost::property_tree::ptree& tree, const std::string& prefix);  // <prefix>endpoints, <prefix>alpha, <prefix>num_colors
    void Put(boost::property_tree::ptree& tree, const std::string& prefix) const;
  };
  struct view_defaults_t {
    std::optional<float_t> scale;
    std::optional<float_t> alpha;
    std::optional<std::vector<int16_t>> styles;
    std::optional<std::vector<color_t>> colors;
    gradient_color_t colorGradient;
    void SetColors(const std::vector<color_t>& colorList);                             // replaces a gradient
    void SetGradient(const gradient_color_t& gradient);                                // replaces the colour list and its alpha
    void Update(const view_defaults_t& other);                                         // takes over the values set in other
    void ReadColors(const boost::property_tree::ptree& tree, const std::string& key);  // <key> and <key>_gradient_*
    void PutColors(boost::property_tree::ptree& tree, const std::string& key) const;
  };
  struct palette_defaults_t {
    std::optional<int32_t> index;
    gradient_color_t colorGradient;
  };
  struct candle_defaults_t {
    std::optional<double_t> boxRange;
    std::optional<double_t> whiskerRange;
  };

  // properties
  pad_position_t mPosition;
  pad_margin_t mMargins;
  pad_view_t mView;
  layout_t mFrameFill;
  layout_t mFrameBorder;
  layout_t mText;

  // user defined default data representation
  view_defaults_t mMarkerDefaults;
  view_defaults_t mLineDefaults;
  view_defaults_t mFillDefaults;
  candle_defaults_t mCandleOptionDefaults;
  std::optional<coordinates_t> mBoxCoordinates;
  std::optional<coordinates_t> mShapeCoordinates;
  palette_defaults_t mPalette;
  std::optional<bool> mRedrawAxes;
  std::optional<std::vector<std::string>> mAcceptedHints;
  bool mIsEmptyCell{};                   // an Empty() cell of a PanelLayout: room for a legend or a text, nothing to warn about when left blank
  std::optional<uint8_t> mColorScaleOf;  // a ColorScale() cell of a PanelLayout: shows the colour scale of the z group of this pad
  // set by a PanelLayout, kept apart from the axis settings: title offsets for a flat frame (a 3d view has its own) and the defaults of the
  // colour scale (also of a 3d histogram, whose scale is the C axis)
  struct layout_values_t {
    using value_t = std::optional<float_t> layout_values_t::*;
    std::optional<float_t> titleSize;
    std::optional<float_t> titleOffsetX;
    std::optional<float_t> titleOffsetY;
    std::optional<float_t> titleOffsetZ;
    std::optional<float_t> colorScaleOffset;
    std::optional<float_t> colorScaleWidth;
    static value_t TitleOffset(char axis);  // of 'X', 'Y' or 'Z' (none for 'C')
    void Update(const layout_values_t& other);
    void Read(const boost::property_tree::ptree& padTree);  // under the key layout_values
    void Put(boost::property_tree::ptree& padTree) const;
    static const std::array<std::pair<const char*, value_t>, 6>& Keys();
  };
  layout_values_t mLayoutValues;

  // a panel of a PanelLayout: the axes whose labels and title are hidden, with the panels touching there (x: below, y: on the left);
  // hidden in a flat frame (a 3d view or a polar drawing keeps its own)
  std::map<char, std::vector<uint8_t>> mHiddenNextTo;

  std::map<char, Axis> mAxes;
  std::vector<clone_ptr<Data>> mData;
  clone_ptr<Data> mRefFunc;
  clone_ptr<Data> mFrame;
  static void ReplaceData(std::shared_ptr<Data>& slot, const Data& data);  // copies into an existing object: references to it stay valid

  std::vector<clone_ptr<LegendBox>> mLegendBoxes;
  std::vector<clone_ptr<TextBox>> mTextBoxes;
  std::vector<clone_ptr<Shape>> mShapes;
  std::vector<clone_ptr<ImageBox>> mImageBoxes;

  Shape& AddShape(const Shape& shape);
  static void CheckChildID(size_t childID, size_t nChildren, const char* kind, const char* kindPlural);  // throws for an ID outside 1 to nChildren
  // the alpha or gradient of the given defaults (what, setter: named in the warnings)
  Pad& SetDefaultAlphaOf(std::initializer_list<view_defaults_t*> defaults, float_t alpha, const char* what);
  Pad& SetDefaultGradientOf(std::initializer_list<view_defaults_t*> defaults, const gradient_color_t& gradient, const std::string& setter);
};

//**************************************************************************************************
/**
 * A row of a legend: the row of a data item (styled with Data::GetLegendEntry or SetLegendEntry) or a row added with LegendBox::AddEntry.
 */
//**************************************************************************************************
class Plot::Pad::LegendEntry : public MarkerSetters<LegendEntry>, public LineSetters<LegendEntry>, public FillSetters<LegendEntry>, public TextSetters<LegendEntry>
{
 public:
  LegendEntry() = default;
  explicit LegendEntry(const boost::property_tree::ptree& legendEntryTree);
  void Print() const { Plot::Print(GetPropertyTree(), "LegendEntry"); }

  LegendEntry& SetLabel(const std::string& label);                    // text of the row; for the row of a data item use Data::SetLegendLabel
  LegendEntry& SetRefData(uint16_t refDataID);                        // number of the data whose symbol and values the row shows
  LegendEntry& SetSymbolElements(const std::string& symbolElements);  // letters: L line, P marker, F fill, E error bar (default: as the data is drawn)
  LegendEntry& AddSymbolOf(uint16_t dataID);                          // the symbol also shows that of other data, e.g. a line over its band
  LegendEntry& AddSymbolOf(const std::vector<uint16_t>& dataIDs);     // the symbol also shows those of several other data
  LegendEntry& AtTop();                                               // row before all others
  LegendEntry& BeforeData(uint16_t dataID);                           // row before that of the data with this number
  LegendEntry& AfterData(uint16_t dataID);                            // row after that of the data with this number, e.g. a model drawn under the data but listed after it
  LegendEntry& SetColor(color_t color);                               // marker, line and fill
  LegendEntry& SetAlpha(float_t alpha);                               // marker, line and fill, 0 (transparent) to 1 (opaque)

 protected:
  friend class PlotPainter;
  friend class LegendBox;
  friend class Data;
  friend class Pad;
#define LEGEND_ROW_POSITIONS \
  POSITION(top)              \
  POSITION(before)           \
  POSITION(after)
  enum class position_t : uint8_t {
#define POSITION(name) name,
    LEGEND_ROW_POSITIONS
#undef POSITION
  };
  static bool CheckSymbolElements(const std::string& symbolElements);  // false (with a warning) for letters other than L, P, F, E
  static bool CheckDataID(uint16_t dataID, const char* setter);        // false (with a warning) for 0
  // the rows a LegendBox makes itself: an extra row with its label, the row of a data item
  explicit LegendEntry(const std::optional<std::string>& label, const std::optional<uint16_t>& refDataID = {}, const std::optional<std::string>& symbolElements = {});
  void operator+=(const LegendEntry& legendEntry);
  void ShiftPosition(uint16_t offset);  // the data numbers grow by offset (the pad is added to one whose data come first)
  void ShiftSymbolOf(uint16_t offset);

  boost::property_tree::ptree GetPropertyTree() const;
  const auto& GetRefDataID() const { return mRefDataID; }
  const auto& GetRefPadID() const { return mRefPadID; }
  const auto& GetLabel() const { return mLabel; }
  const auto& GetSymbolElements() const { return mSymbolElements; }
  const auto& GetSymbolOf() const { return mSymbolOf; }

 private:
  std::optional<std::string> mLabel;
  std::optional<uint16_t> mRefDataID;
  std::optional<uint8_t> mRefPadID;  // the data of the row is drawn in another pad
  std::optional<std::string> mSymbolElements;
  std::vector<uint16_t> mSymbolOf;  // the data (in the pad of the row's data) whose symbols are added
  std::optional<position_t> mPosition;
  uint16_t mPositionDataID{};  // the data the position is relative to (for before and after)
};

//**************************************************************************************************
/**
 * Data to draw: what is read, how it is modified and how it looks.
 */
//**************************************************************************************************
class Plot::Pad::Data : public MarkerSetters<Data>, public LineSetters<Data>, public FillSetters<Data>
{
 public:
  Data() = default;
  // NOLINTNEXTLINE(runtime/explicit): {"name"} as denominator of a ratio
  Data(const std::string& name, const std::string& dataSource = {}, const std::optional<std::string>& label = {});  // without data source only as denominator of a ratio: that of the numerator
  explicit Data(const boost::property_tree::ptree& dataTree);

  virtual ~Data() = default;
  Data(const Data& other) = default;
  Data(Data&&) = default;
  Data& operator=(const Data& other);  // plot[1](2) = plot[2](1): a ratio takes over a whole ratio; a ratio and other data do not replace each other (throws)
  Data& operator=(Data&& other) = default;
  virtual std::shared_ptr<Data> Clone() const { return std::make_shared<Data>(*this); }
  void Print() const { Plot::Print(GetPropertyTree(), "Data"); }

  // copy of this data as template, with another name and, if given, another data source; of a ratio: its numerator with the look of the ratio
  Data operator()(const std::string& name, const std::optional<std::string>& dataSource = {}) const;

  Ratio& AsRatio();  // for ratios got with plot[padID](dataID); throws for other data
  const std::string& GetDataSource() const { return mDataSource; }

  Data& SetDataSource(const std::string& dataSource);
  Data& ApplyStyle(const Data& style);                   // takes over the look set in other data: colours, markers, lines, drawing option, legend row, ranges, ...
  Data& SetRangeX(double_t min, double_t max);           // draws the data only in this range
  Data& SetRangeX();                                     // removes the range set before
  Data& SetMaxRangeX(double_t max);                      // upper end only, the lower one stays as it is
  Data& SetMinRangeX(double_t min);                      // lower end only, the upper one stays as it is
  Data& SetRangeY(double_t min, double_t max);           // draws the data only in this range; lines of a 1d histogram go on along its edge, its points are all drawn
  Data& SetRangeY();                                     // removes the range set before
  Data& SetMaxRangeY(double_t max);                      // upper end only, the lower one stays as it is
  Data& SetMinRangeY(double_t min);                      // lower end only, the upper one stays as it is
  Data& SetLegendLabel(const std::string& legendLabel);  // text of the legend row, may hold values of the data: "mean = <mean[.2f]>"; "": no row
  Data& SetLegend(uint8_t legendID);                     // number of the legend in the pad, counted from 1 (default: 1)
  Data& SetLegendEntry(const LegendEntry& legendEntry);  // look and place of the legend row, prepared before
  LegendEntry& GetLegendEntry();                         // legend row of the data, to change its look or place
  Data& SetDrawOption(const std::string& drawOption);    // option string as in ROOT, e.g. "HIST C"
  Data& SetDrawOption(draw_option_t optionAlias);        // how the data is drawn, e.g. points, curve, band, colz
  Data& SetDrawOption();                                 // removes the option set before, the default fits the data
  Data& SetTextFormat(const std::string& textFormat);    // format of values written by text and points_text, e.g. ".2f" (default: "g")
  Data& SetTextAngle(float_t angle);                     // angle of values written by text and points_text, 0 to 90 degrees
  Data& SetShiftX(double_t shift);                       // draws the points beside their x position, by this fraction of the bin width (graphs: of the distance to the nearest point), e.g. 0.1
  // statistics box of a histogram; letters of TStyle::SetOptStat, e.g. e entries, m mean, r standard deviation; title: its first line
  Data& SetShowStats(const std::string& format = "emr", const std::optional<std::string>& title = {});
  Data& SetStatsBox(const StatsBox& statsBox);               // place and look of the statistics box
  Data& SetColor(color_t color);                             // marker, line and fill
  Data& SetAlpha(float_t alpha);                             // marker, line and fill, 0 (transparent) to 1 (opaque)
  Data& SetDefinesFrame(bool define = true);                 // the axes follow this data instead of the first; the last one set in a pad wins
  Data& SetKeepInputStyle(bool keep = true);                 // markers, lines and fills stored with the input win over the defaults of the pad
  Data& SetContours(const std::vector<double>& contours);    // colour levels at these values; the first map of the pad also sets those of the colour scale
  Data& SetContours(int32_t nContours);                      // number of equal colour levels
  Data& SetNpx(int32_t nx, std::optional<int32_t> ny = {});  // number of points a function is drawn with, in x and y (ROOT: 100 for 1d, 30 for 2d; AddFunction: 1000 for 1d)
  // a braced list of levels: {5} is one level at 5
  Data& SetContours(std::initializer_list<double> contours) { return SetContours(std::vector<double>(contours)); }

  // data modifiers

  Data& Normalize();                                     // sum of the bins becomes 1; with DivideBinWidth the area
  Data& Normalize(double_t min, double_t max);           // as Normalize, but only the bins (points) in this x range count; an infinite limit leaves its side open
  Data& NormalizeArea();                                 // area (contents times bin widths) becomes 1, for data already divided by the bin widths; for counts use Density
  Data& NormalizeArea(double_t min, double_t max);       // as NormalizeArea, but only the bins (points) in this x range count; an infinite limit leaves its side open
  Data& NormalizeToMaximum();                            // highest bin becomes 1
  Data& NormalizeToMaximum(double_t min, double_t max);  // as NormalizeToMaximum, but only the bins (points) in this x range count; an infinite limit leaves its side open
  // a bool is no limit of the range
  template <typename T, typename U, typename = std::enable_if_t<std::is_same_v<T, bool> || std::is_same_v<U, bool>>>
  Data& Normalize(T, U) = delete;
  template <typename T, typename U, typename = std::enable_if_t<std::is_same_v<T, bool> || std::is_same_v<U, bool>>>
  Data& NormalizeArea(T, U) = delete;
  template <typename T, typename U, typename = std::enable_if_t<std::is_same_v<T, bool> || std::is_same_v<U, bool>>>
  Data& NormalizeToMaximum(T, U) = delete;
  Data& NormalizeColumns();                                              // 2d histograms: sum of the bins at each x becomes 1
  Data& NormalizeRows();                                                 // 2d histograms: sum of the bins at each y becomes 1
  Data& Scale(double_t scaleFactor);                                     // multiplies the contents
  Data& DivideBinWidth(bool divideBinWidth = true);                      // divides the contents by the bin widths (2d: areas)
  Data& Density();                                                       // probability density from counts: as DivideBinWidth and Normalize
  Data& RebinX(uint16_t nGroup);                                         // merges groups of this many bins
  Data& RebinY(uint16_t nGroup);                                         // merges groups of this many bins
  Data& RebinZ(uint16_t nGroup);                                         // merges groups of this many bins
  Data& RebinXY(uint16_t nGroupX, uint16_t nGroupY);                     // as RebinX and RebinY
  Data& RebinXYZ(uint16_t nGroupX, uint16_t nGroupY, uint16_t nGroupZ);  // as RebinX, RebinY and RebinZ
  Data& RebinX(const std::vector<double_t>& edges);                      // merges the bins between these edges, which must be bin edges of the input
  Data& RebinY(const std::vector<double_t>& edges);                      // merges the bins between these edges, which must be bin edges of the input
  Data& RebinZ(const std::vector<double_t>& edges);                      // merges the bins between these edges, which must be bin edges of the input
  Data& ScaleX(double_t scaleFactor);                                    // multiplies the x values, e.g. to change the unit
  Data& ScaleY(double_t scaleFactor);                                    // multiplies the y values; 1d data: as Scale
  Data& ScaleZ(double_t scaleFactor);                                    // multiplies the z values; 2d data: as Scale
  Data& Smooth(uint16_t nIterSmooth = 1);                                // number of times ROOT's smoothing is applied (2d: only once)
  Data& Cumulative(bool forward = true);                                 // running sum of the bins of a 1d histogram, from the first bin or with false from the last

  // projections and profiles of histograms: without a range the whole axis is taken, for a projection with its under- and overflow, which a
  // range of axis values never includes

  // histogram along the axes dims (0: x, 1: y, ...); ranges (axis, min, max) of the others: axis values, or bin numbers with bin_numbers as last
  // argument
  virtual Data& Project(const std::vector<uint8_t>& dims, const std::vector<std::tuple<uint8_t, double_t, double_t>>& ranges = {}, std::optional<range_unit_t> unit = {});
  virtual Data& ProjectX();                                                                     // onto x, over all y (and z)
  virtual Data& ProjectX(double_t minY, double_t maxY, std::optional<range_unit_t> unit = {});  // onto x, over this range in y; with bin_numbers as last argument in bins
  virtual Data& ProjectY();                                                                     // onto y, over all x (and z)
  virtual Data& ProjectY(double_t minX, double_t maxX, std::optional<range_unit_t> unit = {});  // onto y, over this range in x; with bin_numbers as last argument in bins

  // mean of the only axis besides dims, along the axes dims; ranges as for Project
  virtual Data& Profile(const std::vector<uint8_t>& dims, const std::vector<std::tuple<uint8_t, double_t, double_t>>& ranges = {}, std::optional<range_unit_t> unit = {});
  // mean of averagedAxis along the axes dims; ranges as for Project
  virtual Data& Profile(uint8_t averagedAxis, const std::vector<uint8_t>& dims, const std::vector<std::tuple<uint8_t, double_t, double_t>>& ranges = {}, std::optional<range_unit_t> unit = {});
  virtual Data& ProfileX();                                                                     // 2d histograms: mean of y along x
  virtual Data& ProfileX(double_t minY, double_t maxY, std::optional<range_unit_t> unit = {});  // as ProfileX, over this range in y; with bin_numbers as last argument in bins
  virtual Data& ProfileY();                                                                     // 2d histograms: mean of x along y
  virtual Data& ProfileY(double_t minX, double_t maxX, std::optional<range_unit_t> unit = {});  // as ProfileY, over this range in x; with bin_numbers as last argument in bins
  // (for braced lists of axes like Project({2}, {{0, 10, 50}}), which would otherwise be ambiguous with the tree overloads)
  Data& Project(std::initializer_list<uint8_t> dims, const std::vector<std::tuple<uint8_t, double_t, double_t>>& ranges = {}, std::optional<range_unit_t> unit = {});
  Data& Profile(std::initializer_list<uint8_t> dims, const std::vector<std::tuple<uint8_t, double_t, double_t>>& ranges = {}, std::optional<range_unit_t> unit = {});
  Data& Profile(uint8_t averagedAxis, std::initializer_list<uint8_t> dims, const std::vector<std::tuple<uint8_t, double_t, double_t>>& ranges = {}, std::optional<range_unit_t> unit = {});

  struct data_dim_t {
    data_dim_t() = default;
    // template instead of plain const char* so a literal 0 will not crash at runtime
    // implicit, so a plain variable can be passed: Project1D("pt")
    template <typename Str, typename = std::enable_if_t<std::is_same_v<Str, const char*> || std::is_same_v<Str, char*>>>
    data_dim_t(Str _var, int32_t _nBins = 100, const std::vector<double_t>& _range = {0, 0}) : var(_var), edges(_range), nBins(_nBins)  // NOLINT(runtime/explicit)
    {
    }
    data_dim_t(const std::string& _var, int32_t _nBins = 100, const std::vector<double_t>& _range = {0, 0}) : var(_var), edges(_range), nBins(_nBins) {}  // NOLINT(runtime/explicit)
    // two different edges are one bin (as (var, 1, {low, high})): nBins 0 marks bin edges, which need at least three
    data_dim_t(const std::string& _var, const std::vector<double_t>& _edges) : var(_var), edges(_edges), nBins((_edges.size() == 2 && _edges[0] != _edges[1]) ? 1 : 0) {}
    std::string var{};
    std::vector<double_t> edges{};
    int32_t nBins{0};
  };

  virtual Data& Project(const std::vector<data_dim_t>& dataDims, std::optional<std::string> weight = {});  // histogram of up to three columns of a tree or table; weight: expression each row counts with
  // (for braced lists of columns like Project({"x", "y"}), which would otherwise be ambiguous with the histogram overload)
  Data& Project(std::initializer_list<data_dim_t> dataDims, std::optional<std::string> weight = {});
  virtual Data& Project1D(data_dim_t x, std::optional<std::string> weight = {});                // histogram of a column or expression of a tree or table, e.g. "sqrt(x*x + y*y)"; weight: expression each row counts with
  virtual Data& Project2D(data_dim_t x, data_dim_t y, std::optional<std::string> weight = {});  // 2d histogram of two columns or expressions; weight: expression each row counts with

  virtual Data& Scatter(const std::string& x, const std::string& y);                                                    // graph with a point per row of a tree or table, from columns or expressions
  virtual Data& Scatter(const std::string& x, const std::string& y, const std::string& xErr, const std::string& yErr);  // as Scatter(x, y), with symmetric errors
  // as Scatter(x, y), with asymmetric errors
  virtual Data& Scatter(const std::string& x, const std::string& y, const std::string& xErrLow, const std::string& xErrHigh, const std::string& yErrLow, const std::string& yErrHigh);
  Data& Scatter(const std::string& x, const std::string& y, const std::string& z);  // points in 3d (a 2d graph), e.g. drawn as points_colz or triangles

  // mean of the column profile in bins of one or two others; weight: expression each row counts with
  virtual Data& Profile(const std::vector<data_dim_t>& dataDims, const std::string& profile, std::optional<std::string> weight = {});
  virtual Data& Profile1D(data_dim_t x, const std::string& profile, std::optional<std::string> weight = {});  // mean of the column profile in bins of x; weight: expression each row counts with
  // mean of the column profile in bins of x and y; weight: expression each row counts with
  virtual Data& Profile2D(data_dim_t x, data_dim_t y, const std::string& profile, std::optional<std::string> weight = {});
  // fraction of the rows in bins of x for which the expression passed is true, with binomial errors
  virtual Data& Efficiency1D(data_dim_t x, const std::string& passed, std::optional<std::string> weight = {});
  // fraction of the rows in bins of x and y for which the expression passed is true
  virtual Data& Efficiency2D(data_dim_t x, data_dim_t y, const std::string& passed, std::optional<std::string> weight = {});

  virtual Data& Define(const std::string& key, const std::string& value);  // new column key for use in expressions, value: its C++ expression
  virtual Data& Filter(const std::string& filter);                         // keeps only rows passing the C++ expression, e.g. "abs(eta) < 0.8"; several calls: all must pass
  // tree to join: "name" (from the data source of the data) or {"name", "dataSource"}
  struct join_tree_t {
    // template instead of plain const char* so a literal 0 will not crash at runtime
    // implicit, so a plain name can be passed: Join("scores")
    template <typename Str, typename = std::enable_if_t<std::is_same_v<Str, const char*> || std::is_same_v<Str, char*>>>
    join_tree_t(Str _name) : name(_name)  // NOLINT(runtime/explicit)
    {
    }
    join_tree_t(const std::string& _name) : name(_name) {}  // NOLINT(runtime/explicit)
    join_tree_t(const std::string& _name, const std::string& _dataSource) : name(_name), dataSource(_dataSource) {}
    std::string name;
    std::string dataSource;
  };
  // adds the columns of another tree, as "alias.column" (default alias: name of the tree) or "column"; without keys row by row, with keys (one or
  // two integer columns) by equal values, for a tree of the same data source within each input; rows without a match are skipped, or kept with
  // keepUnmatched: "alias.matched" tells them, their joined columns are NaN, 0 or empty
  virtual Data& Join(const join_tree_t& tree, const std::vector<std::string>& keys = {}, const std::string& alias = "", bool keepUnmatched = false);
  // as Join, for the row whose number indexColumn holds, counted within the joined tree of the same input, e.g. JoinByIndex("O2collision",
  // "fIndexCollisions") for AO2D files; indexColumn may be a column of a tree joined before
  virtual Data& JoinByIndex(const join_tree_t& tree, const std::string& indexColumn, const std::string& alias = "", bool keepUnmatched = false);
  virtual Data& Entries(uint32_t nEntries);                     // only the first rows
  virtual Data& Entries(uint32_t entryMin, uint32_t entryMax);  // only the rows from entryMin up to, not including, entryMax, counted from 0

 protected:
  friend class PlotManager;
  friend class PlotPainter;
  friend class Plot;
  friend class Pad;
  friend class Ratio;
  friend struct layout_t;  // names the data in the messages of the shared style setters

  virtual boost::property_tree::ptree GetPropertyTree() const;
  virtual bool IsRatio() const { return false; }

  const auto& GetName() const { return mName; }
  const auto& GetLegendLabel() const { return mLegend.label; }
  const auto& GetLegendID() const { return mLegend.id; }
  const auto& GetLegendEntryIfSet() const { return mLegend.entry; }
  void CheckLegendEntry();  // drops a label or data reference set on the legend entry, with a warning (the data decides those)
  const auto& GetDrawOption() const { return mDrawOption; }
  const auto& GetDrawOptionAlias() const { return mDrawOptionAlias; }
  const auto& GetTextFormat() const { return mTextFormat; }
  const auto& GetTextAngle() const { return mTextAngle; }
  const auto& GetShiftX() const { return mShiftX; }
  const auto& GetStatsFormat() const { return mStats.format; }
  const auto& GetStatsTitle() const { return mStats.title; }
  const auto& GetStatsBox() const { return mStats.box; }
  const auto& GetScaleBinWidthNorm() const { return mModify.scaleBinWidthNorm; }
  const auto& GetMinRangeX() const { return mRangeX.min; }
  const auto& GetMaxRangeX() const { return mRangeX.max; }
  const auto& GetMinRangeY() const { return mRangeY.min; }
  const auto& GetMaxRangeY() const { return mRangeY.max; }
  const bool& GetDefinesFrame() const { return mDefinesFrame; }
  bool GetKeepInputStyle() const { return mKeepInputStyle.value_or(false); }
  const auto& GetContours() const { return mContours; }
  const auto& GetNContours() const { return mNContours; }
  const auto& GetNpx() const { return mNpx; }
  const auto& GetNpy() const { return mNpy; }
  const auto& GetDataInfo() const { return mDataInfo; }
  const auto& GetProjInfo() const { return mProjInfo; }
  const auto& GetDivideBinWidth() const { return mModify.divideBinWidth; }
  const auto& GetCumulative() const { return mModify.cumulative; }

  struct modify_t {
    std::optional<bool> scaleBinWidthNorm;
    std::optional<bool> normMaximum;
    std::optional<double_t> normMin;  // range in x for Normalize
    std::optional<double_t> normMax;
    std::optional<double_t> normMaximumMin;  // range in x for NormalizeToMaximum
    std::optional<double_t> normMaximumMax;
    std::optional<bool> normColumns;  // true: NormalizeColumns, false: NormalizeRows
    std::optional<double_t> scaleFactor;
    std::optional<bool> divideBinWidth;
    std::optional<uint16_t> rebinGroupX;
    std::optional<uint16_t> rebinGroupY;
    std::optional<uint16_t> rebinGroupZ;
    std::optional<std::vector<double_t>> rebinEdgesX;  // a group or edges per axis, not both
    std::optional<std::vector<double_t>> rebinEdgesY;
    std::optional<std::vector<double_t>> rebinEdgesZ;
    std::optional<double_t> scaleAxisX;
    std::optional<double_t> scaleAxisY;
    std::optional<double_t> scaleAxisZ;
    std::optional<bool> cumulative;
    std::optional<uint16_t> nIterSmooth;
  };
  modify_t& Modify() { return mModify; }
  const modify_t& Modify() const { return mModify; }
  static void ReadModify(const boost::property_tree::ptree& tree, modify_t& modify, const std::string& prefix = "");
  static void PutModify(boost::property_tree::ptree& tree, const modify_t& modify, const std::string& prefix = "");
  static void UpdateModify(modify_t& modify, const modify_t& other);  // takes over what the other modifiers set

  // sets the projection, without ranges whose limits are not finite numbers (reported): the projection covers the whole axis there
  void SetProjInfo(const std::vector<uint8_t>& dims, const std::vector<std::tuple<uint8_t, double_t, double_t>>& ranges, std::optional<range_unit_t> unit, std::optional<bool> isProfile = {}, std::optional<uint8_t> averagedAxis = {});
  struct proj_info_t {
    std::vector<uint8_t> dims;                                    // dimensions to project on (can be one or two)
    std::vector<std::tuple<uint8_t, double_t, double_t>> ranges;  // range restrictions on other dimensions
    std::optional<bool> isUserCoord{};                            // whether ranges are specified in user coordinates or as bins
    std::optional<bool> isProfile{};                              // whether this should be a profile instead of a projection
    std::optional<uint8_t> averagedAxis{};                        // the axis a profile averages (none: the only axis besides dims)
    std::string GetNameSuffix() const;
  };

  struct data_info_t {
    std::vector<data_dim_t> dataDims{};
    std::optional<std::string> weight{};
    std::optional<bool> isProfileNoScatter{};
    std::optional<bool> isEfficiency{};  // a profile-like request whose last expression says which rows passed
    struct definitions_t {
      std::optional<std::vector<std::string>> keys{};
      std::optional<std::vector<std::string>> values{};
    };
    definitions_t definitions;
    std::optional<std::vector<std::string>> filters{};
    // further trees whose columns are added to the rows of the tree
    struct join_t {
      std::string tree;                 // name of the joined tree (with the same meaning of a path as in the name of the data)
      std::string dataSource;           // empty: the data source of the tree
      std::vector<std::string> keys{};  // columns with equal values in matching rows (empty: rows are matched by their number)
      std::string alias;                // empty: last part of the tree name
      std::string indexColumn{};        // column of the tree holding the row number in the joined tree (empty: by keys or row by row)
      bool keepUnmatched{};             // rows without a match are kept (alias.matched false, default values of the joined columns)
      std::string GetAlias() const;     // prefix of the columns of the joined tree
      std::string ToString() const;     // stored form: tree|dataSource|key1,key2|alias[|indexColumn[|keep]]
      static join_t FromString(const std::string& str);
      std::string GetDescription() const;
      bool operator==(const join_t& other) const { return ToString() == other.ToString(); }
    };
    std::optional<std::vector<join_t>> joins{};
    struct entry_range_t {
      std::optional<uint32_t> min{};
      std::optional<uint32_t> max{};
      void Set(std::optional<uint32_t> entryMin, uint32_t entryMax);  // the rules for Entries(), shared by data and ratio denominator
    };
    entry_range_t entries;
    void Set(const data_info_t& other);     // adopts the request (dims, weight, kind); throws when no dimensions are given
    void Update(const data_info_t& other);  // a request replaces this one, filters, definitions and joins are added
    bool IsScatter() const { return !isProfileNoScatter.value_or(true); }
    bool IsSingleProc() const
    {
      // disable multi processing in case scatter (order might be relevant) or range is requested
      return IsScatter() || entries.max.has_value();
    }
    std::string GetNameSuffix() const;
    std::string GetDescription() const;  // human readable version of the name suffix
  };
  static std::optional<std::vector<data_info_t::join_t>> ReadJoins(const boost::property_tree::ptree& tree, const std::string& label);
  static void PutJoins(boost::property_tree::ptree& tree, const std::optional<std::vector<data_info_t::join_t>>& joins, const std::string& label);
  static void AddJoin(data_info_t& dataInfo, const std::string& name, const join_tree_t& tree, const std::vector<std::string>& keys, const std::string& alias,
                      const std::string& indexColumn, bool keepUnmatched);
  static void ReadDataInfo(const boost::property_tree::ptree& tree, data_info_t& dataInfo, const std::string& prefix);
  static void PutDataInfo(boost::property_tree::ptree& tree, const data_info_t& dataInfo, const std::string& prefix);
  static void ReadRowSelection(const boost::property_tree::ptree& tree, data_info_t& dataInfo, const std::string& prefix);  // filters, definitions, joins, entries
  static void PutRowSelection(boost::property_tree::ptree& tree, const data_info_t& dataInfo, const std::string& prefix);
  static void ReadProjInfo(const boost::property_tree::ptree& tree, std::optional<proj_info_t>& projInfo, const std::string& prefix);
  static void PutProjInfo(boost::property_tree::ptree& tree, const std::optional<proj_info_t>& projInfo, const std::string& prefix);

 private:
  bool mDefinesFrame{};
  std::optional<bool> mKeepInputStyle;

  std::string mName;
  std::string mDataSource;

  std::optional<std::string> mDrawOption;
  std::optional<draw_option_t> mDrawOptionAlias;
  std::optional<std::string> mTextFormat;
  std::optional<float_t> mTextAngle;
  std::optional<double_t> mShiftX;

  struct stats_t {
    std::optional<std::string> format;
    std::optional<std::string> title;
    std::shared_ptr<const StatsBox> box;  // placement and appearance of the box (not changed once set, so copies of the data can share it)
  };
  stats_t mStats;

  struct legend_t {
    std::optional<std::string> label;
    std::optional<uint8_t> id;
    std::optional<LegendEntry> entry;  // appearance of the row of the data
  };

  struct data_range_t {
    std::optional<double_t> min;
    std::optional<double_t> max;
  };

  data_info_t mDataInfo;
  std::optional<proj_info_t> mProjInfo;

  legend_t mLegend;
  data_range_t mRangeX;
  data_range_t mRangeY;
  modify_t mModify;

  // the checks and settings the setters of each axis share
  void SetRange(data_range_t& range, char axis, double_t min, double_t max);
  void SetScale(std::optional<double_t>& factor, const std::string& setter, const std::string& what, double_t scaleFactor);
  static void SetRebin(std::optional<uint16_t>& group, std::optional<std::vector<double_t>>& edges, uint16_t nGroup);
  static void SetRebin(std::optional<uint16_t>& group, std::optional<std::vector<double_t>>& edges, const std::vector<double_t>& newEdges);
  void SetNormRange(std::optional<double_t>& normMin, std::optional<double_t>& normMax, double_t min, double_t max, const std::string& setter) const;  // drops limits that are not finite or an empty range

  std::optional<std::vector<double_t>> mContours;
  std::optional<int32_t> mNContours;
  std::optional<int32_t> mNpx;  // points at which a function is evaluated to draw it (along y for 2d functions: mNpy)
  std::optional<int32_t> mNpy;
};

//**************************************************************************************************
/**
 * The ratio of two data: what is read for the numerator and the denominator, how they are divided and how the ratio looks.
 */
//**************************************************************************************************
class Plot::Pad::Ratio : public Plot::Pad::Data
{
 public:
  Ratio(const Data& numerator, const Data& denominator);  // looks like the numerator; without a data source the denominator takes that of the numerator
  Ratio(const std::string& numeratorName, const std::string& numeratorDataSource, const std::string& denominatorName,
        const std::string& denominatorDataSource, const std::optional<std::string>& label = {});
  Ratio(data_ref_t numeratorRef, data_ref_t denominatorRef);  // data drawn in the plot the ratio is added to, given as {pad, data}
  Ratio(data_ref_t numeratorRef, const Data& denominator);
  Ratio(const Data& numerator, data_ref_t denominatorRef);
  explicit Ratio(const boost::property_tree::ptree& dataTree);

  virtual ~Ratio() = default;
  Ratio(const Ratio& other) = default;
  Ratio(Ratio&&) = default;
  Ratio& operator=(const Ratio& other) = default;
  Ratio& operator=(Ratio&& other) = default;
  std::shared_ptr<Data> Clone() const override;  // the copy's modifiers act on the ratio itself, as when it was added
  void Print() const { Plot::Print(GetPropertyTree(), "Ratio"); }

  Ratio& SetCorrelated(bool correlated = true);  // numerator is part of the denominator, e.g. after a cut: binomial errors
  Ratio& SetErrors(ratio_errors_t errors);       // whose errors the ratio shows: both_errors (default), numer_errors or denom_errors

#define FORWARD_TO_DATA(METHOD)                \
  template <typename... Args>                  \
  Ratio& METHOD(Args&&... args)                \
  {                                            \
    Data::METHOD(std::forward<Args>(args)...); \
    return *this;                              \
  }
  FORWARD_TO_DATA(SetDataSource)
  FORWARD_TO_DATA(ApplyStyle)
  FORWARD_TO_DATA(SetRangeX)
  FORWARD_TO_DATA(SetMaxRangeX)
  FORWARD_TO_DATA(SetMinRangeX)
  FORWARD_TO_DATA(SetRangeY)
  FORWARD_TO_DATA(SetMaxRangeY)
  FORWARD_TO_DATA(SetMinRangeY)
  FORWARD_TO_DATA(SetLegendLabel)
  FORWARD_TO_DATA(SetLegend)
  FORWARD_TO_DATA(SetLegendEntry)
  FORWARD_TO_DATA(SetDrawOption)
  FORWARD_TO_DATA(SetTextFormat)
  FORWARD_TO_DATA(SetTextAngle)
  FORWARD_TO_DATA(SetShiftX)
  FORWARD_TO_DATA(SetShowStats)
  FORWARD_TO_DATA(SetStatsBox)
  FORWARD_TO_DATA(SetColor)
  FORWARD_TO_DATA(SetAlpha)
  FORWARD_TO_DATA(SetMarker)
  FORWARD_TO_DATA(SetMarkerColor)
  FORWARD_TO_DATA(SetMarkerAlpha)
  FORWARD_TO_DATA(SetMarkerStyle)
  FORWARD_TO_DATA(SetMarkerSize)
  FORWARD_TO_DATA(SetLine)
  FORWARD_TO_DATA(SetLineColor)
  FORWARD_TO_DATA(SetLineAlpha)
  FORWARD_TO_DATA(SetLineStyle)
  FORWARD_TO_DATA(SetLineWidth)
  FORWARD_TO_DATA(SetFill)
  FORWARD_TO_DATA(SetFillColor)
  FORWARD_TO_DATA(SetFillAlpha)
  FORWARD_TO_DATA(SetFillStyle)
  FORWARD_TO_DATA(SetDefinesFrame)
  FORWARD_TO_DATA(SetKeepInputStyle)
  FORWARD_TO_DATA(SetContours)
  FORWARD_TO_DATA(SetNpx)
#undef FORWARD_TO_DATA
  // a template cannot take a braced list ({r, g, b}, {...}, {}): the setters with such parameters also exist with their types
  Ratio& SetLegendEntry(const LegendEntry& legendEntry) { return SetLegendEntry<const LegendEntry&>(legendEntry); }
  Ratio& SetShowStats(const std::string& format, const std::optional<std::string>& title) { return SetShowStats<const std::string&, const std::optional<std::string>&>(format, title); }
  Ratio& SetStatsBox(const StatsBox& statsBox) { return SetStatsBox<const StatsBox&>(statsBox); }
  Ratio& SetColor(color_t color) { return SetColor<color_t&>(color); }
  Ratio& SetMarker(int16_t style, float_t size, color_t color, float_t alpha = 1.f) { return SetMarker<int16_t&, float_t&, color_t&, float_t&>(style, size, color, alpha); }
  Ratio& SetMarkerColor(color_t color) { return SetMarkerColor<color_t&>(color); }
  Ratio& SetLine(int16_t style, float_t width, color_t color, float_t alpha = 1.f) { return SetLine<int16_t&, float_t&, color_t&, float_t&>(style, width, color, alpha); }
  Ratio& SetLineColor(color_t color) { return SetLineColor<color_t&>(color); }
  Ratio& SetFill(int16_t style, color_t color, float_t alpha = 1.f) { return SetFill<int16_t&, color_t&, float_t&>(style, color, alpha); }
  Ratio& SetFillColor(color_t color) { return SetFillColor<color_t&>(color); }
  Ratio& SetContours(const std::vector<double>& contours) { return SetContours<const std::vector<double>&>(contours); }
  Ratio& SetContours(std::initializer_list<double> contours) { return SetContours(std::vector<double>(contours)); }
  Ratio& SetNpx(int32_t nx, std::optional<int32_t> ny) { return SetNpx<int32_t&, std::optional<int32_t>&>(nx, ny); }

  // data modifiers: act on the ratio itself (default), or on numerator and/or denominator before the division
#define FORWARD_MODIFIER(METHOD)                                               \
  template <typename... Args>                                                  \
  Ratio& METHOD(Args... args)                                                  \
  {                                                                            \
    mIsSideUnused = false;                                                     \
    if (mModMode == modified_t::result) Data::METHOD(args...);                 \
    if (mModMode == modified_t::numer || mModMode == modified_t::both) {       \
      std::swap(Modify(), mNumerModify);                                       \
      Data::METHOD(args...);                                                   \
      std::swap(Modify(), mNumerModify);                                       \
    }                                                                          \
    if (mModMode == modified_t::denom || mModMode == modified_t::both) {       \
      SwapDenominator(false);                                                  \
      /* with Both() the arguments were checked for the numerator already */   \
      Quietly(mModMode == modified_t::both, [&]() { Data::METHOD(args...); }); \
      SwapDenominator(false);                                                  \
    }                                                                          \
    return *this;                                                              \
  }
  FORWARD_MODIFIER(Normalize)
  FORWARD_MODIFIER(NormalizeArea)
  FORWARD_MODIFIER(NormalizeToMaximum)
  FORWARD_MODIFIER(NormalizeColumns)
  FORWARD_MODIFIER(NormalizeRows)
  FORWARD_MODIFIER(Scale)
  FORWARD_MODIFIER(DivideBinWidth)
  FORWARD_MODIFIER(Density)
  FORWARD_MODIFIER(RebinX)
  FORWARD_MODIFIER(RebinY)
  FORWARD_MODIFIER(RebinZ)
  FORWARD_MODIFIER(RebinXY)
  FORWARD_MODIFIER(RebinXYZ)
  FORWARD_MODIFIER(ScaleX)
  FORWARD_MODIFIER(ScaleY)
  FORWARD_MODIFIER(ScaleZ)
  FORWARD_MODIFIER(Smooth)
  FORWARD_MODIFIER(Cumulative)
#undef FORWARD_MODIFIER
  // a braced list ({2}: groups of 2 bins as for Data, {0, 1, 5}: edges) is no argument the templates above can deduce
  Ratio& RebinX(uint16_t nGroup) { return RebinX<uint16_t>(nGroup); }
  Ratio& RebinY(uint16_t nGroup) { return RebinY<uint16_t>(nGroup); }
  Ratio& RebinZ(uint16_t nGroup) { return RebinZ<uint16_t>(nGroup); }
  Ratio& RebinX(const std::vector<double_t>& edges) { return RebinX<std::vector<double_t>>(edges); }
  Ratio& RebinY(const std::vector<double_t>& edges) { return RebinY<std::vector<double_t>>(edges); }
  Ratio& RebinZ(const std::vector<double_t>& edges) { return RebinZ<std::vector<double_t>>(edges); }

  // the side the following modifiers act on, the same for all variables holding this ratio: chain the calls of one side after the other

  Ratio& Numer();   // modifiers and selections called after it act on the numerator, before the division
  Ratio& Denom();   // modifiers and selections called after it act on the denominator, before the division
  Ratio& Both();    // modifiers and selections called after it act on numerator and denominator, before the division
  Ratio& Result();  // modifiers called after it act on the ratio itself (default)

  Ratio& Project(const std::vector<uint8_t>& dims, const std::vector<std::tuple<uint8_t, double_t, double_t>>& ranges = {}, std::optional<range_unit_t> unit = {}) override;
  Ratio& ProjectX() override;
  Ratio& ProjectX(double_t minY, double_t maxY, std::optional<range_unit_t> unit = {}) override;
  Ratio& ProjectY() override;
  Ratio& ProjectY(double_t minX, double_t maxX, std::optional<range_unit_t> unit = {}) override;

  Ratio& Profile(const std::vector<uint8_t>& dims, const std::vector<std::tuple<uint8_t, double_t, double_t>>& ranges = {}, std::optional<range_unit_t> unit = {}) override;
  Ratio& Profile(uint8_t averagedAxis, const std::vector<uint8_t>& dims, const std::vector<std::tuple<uint8_t, double_t, double_t>>& ranges = {}, std::optional<range_unit_t> unit = {}) override;
  Ratio& ProfileX() override;
  Ratio& ProfileX(double_t minY, double_t maxY, std::optional<range_unit_t> unit = {}) override;
  Ratio& ProfileY() override;
  Ratio& ProfileY(double_t minX, double_t maxX, std::optional<range_unit_t> unit = {}) override;
  Ratio& Project(std::initializer_list<uint8_t> dims, const std::vector<std::tuple<uint8_t, double_t, double_t>>& ranges = {}, std::optional<range_unit_t> unit = {});
  Ratio& Profile(std::initializer_list<uint8_t> dims, const std::vector<std::tuple<uint8_t, double_t, double_t>>& ranges = {}, std::optional<range_unit_t> unit = {});
  Ratio& Profile(uint8_t averagedAxis, std::initializer_list<uint8_t> dims, const std::vector<std::tuple<uint8_t, double_t, double_t>>& ranges = {}, std::optional<range_unit_t> unit = {});

  Ratio& Project(const std::vector<data_dim_t>& dataDims, std::optional<std::string> weight = {}) override;
  Ratio& Project(std::initializer_list<data_dim_t> dataDims, std::optional<std::string> weight = {});
  Ratio& Project1D(data_dim_t x, std::optional<std::string> weight = {}) override;
  Ratio& Project2D(data_dim_t x, data_dim_t y, std::optional<std::string> weight = {}) override;

  Ratio& Scatter(const std::string& x, const std::string& y) override;
  Ratio& Scatter(const std::string& x, const std::string& y, const std::string& xErr, const std::string& yErr) override;
  Ratio& Scatter(const std::string& x, const std::string& y, const std::string& xErrLow, const std::string& xErrHigh, const std::string& yErrLow, const std::string& yErrHigh) override;
  // no Scatter(x, y, z): 2d graphs cannot be divided

  Ratio& Profile(const std::vector<data_dim_t>& dataDims, const std::string& profile, std::optional<std::string> weight = {}) override;
  Ratio& Profile1D(data_dim_t x, const std::string& profile, std::optional<std::string> weight = {}) override;
  Ratio& Profile2D(data_dim_t x, data_dim_t y, const std::string& profile, std::optional<std::string> weight = {}) override;
  Ratio& Efficiency1D(data_dim_t x, const std::string& passed, std::optional<std::string> weight = {}) override;
  Ratio& Efficiency2D(data_dim_t x, data_dim_t y, const std::string& passed, std::optional<std::string> weight = {}) override;

  Ratio& Define(const std::string& key, const std::string& value) override;
  Ratio& Filter(const std::string& filter) override;
  Ratio& Join(const join_tree_t& tree, const std::vector<std::string>& keys = {}, const std::string& alias = "", bool keepUnmatched = false) override;
  Ratio& JoinByIndex(const join_tree_t& tree, const std::string& indexColumn, const std::string& alias = "", bool keepUnmatched = false) override;
  Ratio& Entries(uint32_t nEntries) override;
  Ratio& Entries(uint32_t entryMin, uint32_t entryMax) override;

 protected:
  friend class PlotManager;
  friend class PlotPainter;
  friend class Plot;
  friend class Pad;

  boost::property_tree::ptree GetPropertyTree() const override;
  bool IsRatio() const override { return true; }
  // puts the name and the selection (or the modifiers) of the denominator in place of those of the numerator, or back: the setters
  // of Data then act on the denominator and name it in their messages
  void SwapDenominator(bool selection);
  const auto& GetDenomDataSource() const { return mDenomDataSource; }
  const auto& GetDenomName() const { return mDenomName; }
  const bool& GetCorrelated() const { return mCorrelated; }
  const auto& GetErrors() const { return mErrors; }
  const auto& GetDenomDataInfo() const { return mDenomDataInfo; }
  const auto& GetDenomProjInfo() const { return mDenomProjInfo; }
  const auto& GetNumerModify() const { return mNumerModify; }
  const auto& GetDenomModify() const { return mDenomModify; }
  // the data of the plot it divides, until they are looked up
  const auto& GetNumerRef() const { return mNumerRef; }
  const auto& GetDenomRef() const { return mDenomRef; }
  bool RefersToData() const { return mNumerRef || mDenomRef; }
  const auto& GetLookOf() const { return mLookOf; }  // the data whose place in the default colours and styles it takes
  void SetNumerRef(data_ref_t reference);
  void SetDenomRef(data_ref_t reference);
  static std::string NameOf(data_ref_t reference);
  Ratio WithInputs(const Data* numerator, const Data* denominator) const;  // the ratio with these data in place of the references, what is set on it on top

 private:
  enum class modified_t { result,
                          numer,
                          denom,
                          both };
  modified_t mModMode = modified_t::result;
  bool mIsSideUnused{};  // no modifier or selection was called since Numer(), Denom() or Both()
  Ratio& SelectSide(modified_t side);
  template <typename Select>
  Ratio& SelectInput(const char* call, Select select);  // a selection of input data on numerator and/or denominator (Numer(), Denom(), Both())
  modify_t mNumerModify;
  modify_t mDenomModify;
  std::string mDenomName;
  std::string mDenomDataSource;
  bool mCorrelated{};
  std::optional<ratio_errors_t> mErrors;
  data_info_t mDenomDataInfo;
  std::optional<proj_info_t> mDenomProjInfo;
  std::optional<data_ref_t> mNumerRef;
  std::optional<data_ref_t> mDenomRef;
  std::optional<data_ref_t> mLookOf;
};

//**************************************************************************************************
/**
 * An axis of a pad: its range, title, labels and ticks.
 */
//**************************************************************************************************
class Plot::Pad::Axis
{
 public:
  Axis() = default;
  void Print() const { Plot::Print(GetPropertyTree(), "Axis"); }

  Axis& SetTitle(const std::string& title);       // written as in ROOT, e.g. "#it{p}_{T} (GeV/#it{c})"; without it the title stored with the data is shown
  Axis& SetRange(double_t min, double_t max);     // without a range the axis follows the data
  Axis& SetRange();                               // removes the range set before
  Axis& SetMaxRange(double_t max);                // upper end only, the lower one stays as it is
  Axis& SetMinRange(double_t min);                // lower end only, the upper one stays as it is
  Axis& SetRoomAboveMax(double_t frameFraction);  // free space above the data, fraction of the frame: 0.3 leaves the upper 30 % empty, e.g. for a legend (not used if the maximum is set)
  Axis& SetRoomBelowMin(double_t frameFraction);  // free space below the data, fraction of the frame (not used if the minimum is set)
  Axis& SetColor(color_t color);                  // line, ticks, labels and title
  Axis& SetAxisColor(color_t color);              // line and ticks only
  Axis& SetAxisAlpha(float_t alpha);              // line and ticks only, 0 (transparent) to 1 (opaque)
  Axis& SetNumDivisions(int32_t numDivisions);    // 510: about 10 intervals of 5 small ones each, at round values; -510: exactly 10 and 5 (ROOT: 510)
  Axis& SetMaxDigits(int32_t maxDigits);          // longer numbers are written with a common power of ten at the end of the axis (ROOT: 5, base plots: 3)
  Axis& SetTickLength(float_t tickLength);        // fraction of the frame, negative: ticks to the outside (ROOT: 0.03)
  Axis& SetTitleFont(int16_t font);               // ROOT's font number: 42 is Helvetica with sizes as fraction of the pad, 43 the same with sizes in pixels
  Axis& SetLabelFont(int16_t font);               // as SetTitleFont
  Axis& SetTitleSize(float_t size);               // fraction of the shorter side of the pad, e.g. 0.05, or pixels for fonts ending in 3, e.g. 43; 0: no title
  Axis& SetLabelSize(float_t size);               // as SetTitleSize, 0: no labels
  Axis& SetTitleColor(color_t color);
  Axis& SetLabelColor(color_t color);
  Axis& SetTitleAlpha(float_t alpha);                                                 // 0 (transparent) to 1 (opaque)
  Axis& SetLabelAlpha(float_t alpha);                                                 // 0 (transparent) to 1 (opaque)
  Axis& SetTitleOffset(float_t offset);                                               // distance from the axis in units of 1.6 title sizes (ROOT: 1); Y and Z: 0 places it next to the widest label
  Axis& SetLabelOffset(float_t offset);                                               // distance from the axis, fraction of the pad (ROOT: 0.005)
  Axis& SetLabelAngle(float_t angle);                                                 // degrees, counter-clockwise; only for text labels of the bins of an x axis
  Axis& SetTitleCenter(bool center = true);                                           // in the middle of the axis instead of at its end
  Axis& SetLabelCenter(bool center = true);                                           // between the ticks instead of at them
  Axis& SetLog(bool isLog = true);                                                    // shows only positive values
  Axis& SetGrid(bool isGrid = true);                                                  // lines across the frame at the main ticks; only X and Y
  Axis& SetOppositeTicks(bool isOppositeTicks = true);                                // ticks also on the opposite side of the frame; only X and Y (base plots: on)
  Axis& SetNoExponent(bool isNoExponent = true);                                      // numbers written out: 20000 instead of 20 with a common power of ten, log axis: 0.01 instead of 10^{-2} (base plots: on for X)
  Axis& SetMoreLogLabels(bool isMoreLogLabels = true);                                // log axis: labels also at 2 to 9 times the powers of ten, where they do not overlap
  Axis& SetMoreLogLabelsIfFew(bool isMoreLogLabelsIfFew = true);                      // as SetMoreLogLabels, only if the range holds fewer than three powers of ten; SetMoreLogLabels wins if set (base plots: on for X)
  Axis& SetHideClippedLabels(bool hide = true);                                       // leaves out labels that would reach beyond the pad, e.g. where two pads touch (base plots: on)
  Axis& SetColorScaleOffset(float_t offset);                                          // distance of the colour scale from the frame, fraction of the pad width; only Z, C for a 3d histogram (ROOT: 0.005)
  Axis& SetColorScaleWidth(float_t width);                                            // width of the colour scale, fraction of the pad width; only Z, C for a 3d histogram (ROOT: 0.045)
  Axis& SetTimeFormat(const std::string& timeFormat);                                 // shows values in seconds as time, e.g. "%H:%M"; they count from 1995, or from 1970 (unix time) with "%F1970-01-01 00:00:00" at the end
  Axis& SetLabels(const std::vector<std::pair<double_t, std::string>>& labels = {});  // ticks and labels only at these values, e.g. {{0., "0"}, {3.14159, "#pi"}}, empty text: only the tick, no argument: automatic again; only X and Y
  Axis& SetTickOrientation(const std::string& tickOrientation);                       // side of the ticks, "+-": both; X: "+" inside, "-" outside, Y: the other way round

 protected:
  friend class PlotManager;
  friend class PlotPainter;
  friend class Plot;

  explicit Axis(const char axisName);
  explicit Axis(const boost::property_tree::ptree& axisTree);

  boost::property_tree::ptree GetPropertyTree() const;
  void operator+=(const Axis& axis);

  const auto& GetMinRange() const { return mRange.min; }
  const auto& GetMaxRange() const { return mRange.max; }
  const auto& GetRoomAboveMax() const { return mRoom.aboveMax; }
  const auto& GetRoomBelowMin() const { return mRoom.belowMin; }
  const auto& GetTickLength() const { return mAxisFrame.scale; }
  const auto& GetNumDivisions() const { return mAxisFrame.numDivisions; }
  const auto& GetMaxDigits() const { return mAxisFrame.maxDigits; }
  const auto& GetAxisColor() const { return mAxisFrame.color; }
  const auto& GetAxisAlpha() const { return mAxisFrame.alpha; }
  const auto& GetTitle() const { return mAxisFrame.title; }
  const auto& GetTitleFont() const { return mTitleLayout.style; }
  const auto& GetLabelFont() const { return mLabelLayout.style; }
  const auto& GetTitleSize() const { return mTitleLayout.scale; }
  const auto& GetLabelSize() const { return mLabelLayout.scale; }
  const auto& GetTitleColor() const { return mTitleLayout.color; }
  const auto& GetLabelColor() const { return mLabelLayout.color; }
  const auto& GetTitleAlpha() const { return mTitleLayout.alpha; }
  const auto& GetLabelAlpha() const { return mLabelLayout.alpha; }
  const auto& GetTitleOffset() const { return mTitleLayout.offset; }
  const auto& GetLabelOffset() const { return mLabelLayout.offset; }
  const auto& GetLabelAngle() const { return mLabelLayout.angle; }
  const auto& GetTitleCenter() const { return mTitleLayout.center; }
  const auto& GetLabelCenter() const { return mLabelLayout.center; }
  const auto& GetLog() const { return mAxisFrame.isLog; }
  const auto& GetGrid() const { return mAxisFrame.isGrid; }
  const auto& GetOppositeTicks() const { return mAxisFrame.isOppositeTicks; }
  const auto& GetNoExponent() const { return mAxisFrame.isNoExponent; }
  const auto& GetMoreLogLabels() const { return mAxisFrame.isMoreLogLabels; }
  const auto& GetMoreLogLabelsIfFew() const { return mAxisFrame.isMoreLogLabelsIfFew; }
  const auto& GetHideClippedLabels() const { return mAxisFrame.hideClippedLabels; }
  const auto& GetColorScaleOffset() const { return mAxisFrame.colorScaleOffset; }
  const auto& GetColorScaleWidth() const { return mAxisFrame.colorScaleWidth; }
  const auto& GetTimeFormat() const { return mAxisFrame.timeFormat; }
  const auto& GetLabelValues() const { return mAxisFrame.labelValues; }
  const auto& GetLabelTexts() const { return mAxisFrame.labelTexts; }
  const auto& GetTickOrientation() const { return mAxisFrame.tickOrientation; }

 private:
  struct axis_layout_t : layout_t {
    std::optional<float_t> offset;
    std::optional<bool> center;
    std::optional<float_t> angle;
  };
  struct axis_range_t {
    std::optional<double_t> min;
    std::optional<double_t> max;
  };
  struct axis_room_t {
    std::optional<double_t> belowMin;
    std::optional<double_t> aboveMax;
  };
  struct axis_frame_t : layout_t {
    std::optional<std::string> title;
    std::optional<int32_t> numDivisions;  // ROOT's divisions (n1 + 100 n2 + 10000 n3) do not fit the style of a layout
    std::optional<int32_t> maxDigits;
    std::optional<bool> isLog;
    std::optional<bool> isGrid;
    std::optional<bool> isOppositeTicks;
    std::optional<bool> isNoExponent;
    std::optional<bool> isMoreLogLabels;
    std::optional<bool> isMoreLogLabelsIfFew;
    std::optional<bool> hideClippedLabels;
    std::optional<float_t> colorScaleOffset;
    std::optional<float_t> colorScaleWidth;
    std::optional<std::string> timeFormat;
    std::optional<std::string> tickOrientation;
    std::optional<std::vector<double_t>> labelValues;  // the values labelled instead of ROOT's divisions (empty: ROOT's), with their texts
    std::optional<std::vector<std::string>> labelTexts;
  };

  char mName{};
  axis_frame_t mAxisFrame;
  axis_layout_t mTitleLayout;
  axis_layout_t mLabelLayout;
  axis_range_t mRange;
  axis_room_t mRoom;

  bool CheckRoom(double_t frameFraction, const char* where) const;  // a fraction of the frame in [0, 1)
};

//**************************************************************************************************
/**
 * What texts, legends and statistics boxes have in common.
 */
//**************************************************************************************************
template <class BoxType>
class Plot::Pad::Box : public PositionSetters<BoxType>, public BorderSetters<BoxType>, public TextSetters<BoxType>, public FillSetters<BoxType>
{
 public:
  virtual ~Box() = default;
  Box(const Box& other) = default;
  Box(Box&&) = default;
  Box& operator=(const Box& other) = default;
  Box& operator=(Box&& other) = default;
  void Print() const { Plot::Print(GetPropertyTree(), "Box"); }

  BoxType& SetSize(double_t width, double_t height);  // width and height, fractions of the frame, with other coordinates of the pad (default: fits the text)
  BoxType& SetTransparent();                          // no background fill
  BoxType& SetNoBox();                                // no background fill and no border
  BoxType& SetMargin(float_t margin);                 // space between border and text, fraction of the pad (legends and texts: 0.01)
  BoxType& SetLineSpacing(float_t lineSpacing);       // space between lines, in text heights (default: 0.3)

 protected:
  boost::property_tree::ptree GetPropertyTree() const;

  auto& GetMargin() const { return mMargin; }
  auto& GetLineSpacing() const { return mLineSpacing; }

 private:
  // only the boxes made from it can construct a Box
  friend BoxType;
  Box() = default;
  Box(double_t xPos, double_t yPos);
  explicit Box(const boost::property_tree::ptree& boxTree);

  auto GetThis() { return static_cast<BoxType*>(this); }

  std::optional<float_t> mMargin;
  std::optional<float_t> mLineSpacing;
};

//**************************************************************************************************
/**
 * A text in a pad, of one or more lines.
 */
//**************************************************************************************************
class Plot::Pad::TextBox : public Plot::Pad::Box<TextBox>
{
 public:
  explicit TextBox(const std::string& text);
  explicit TextBox(const std::vector<std::string>& lines);
  TextBox(double_t xPos, double_t yPos, const std::string& text);
  TextBox(double_t xPos, double_t yPos, const std::vector<std::string>& lines);
  explicit TextBox(const boost::property_tree::ptree& textBoxTree);

  virtual ~TextBox() = default;
  TextBox(const TextBox& other) = default;
  TextBox(TextBox&&) = default;
  TextBox& operator=(const TextBox& other) = default;
  TextBox& operator=(TextBox&& other) = default;
  void Print() const { Plot::Print(GetPropertyTree(), "TextBox"); }

  using TextSetters<TextBox>::SetText;
  TextBox& SetText(const std::string& text);                // lines separated by "\n", may hold values of the data: "<mean:1[.2f]>" of data 1
  TextBox& SetText(const std::vector<std::string>& lines);  // one text per line
  TextBox& SetText(std::initializer_list<std::string> lines);
  // ROOT's alignment, tens: left, centre, right (1 to 3), units: bottom, middle, top (1 to 3); a single line at a set position is aligned at
  // that point, 21: centred above it (default: 12)
  TextBox& SetTextAlign(int16_t align);

 protected:
  friend class PlotManager;
  friend class PlotPainter;
  friend class Plot;

  boost::property_tree::ptree GetPropertyTree() const;
  const std::string& GetText() const { return mText; }
  std::vector<std::string> GetLines() const;
  const auto& GetTextAlign() const { return mTextAlign; }
  // placeholders naming the data of the pad (<mean:2>) or of another pad (<mean:1@4>)
  bool RefersToOtherPads() const;  // the text is made once all pads are drawn
  void ShiftDataIDs(uint16_t offset);
  void ShiftDataIDsOfPads(const std::map<uint8_t, uint16_t>& offsets);  // placeholders naming a pad: by the offset of that pad

 private:
  std::string mText;  // lines separated by newlines
  std::optional<int16_t> mTextAlign;
};

//**************************************************************************************************
/**
 * An image (e.g. a logo) drawn in a pad. Its position is the upper left corner (in frame coordinates by default,
 * or pad or user coordinates), as for texts; a size not given follows from the other one and the aspect ratio of the image.
 */
//**************************************************************************************************
class Plot::Pad::ImageBox : public PositionSetters<ImageBox>
{
 public:
  ImageBox(double_t xPos, double_t yPos, const std::string& path);
  explicit ImageBox(const std::string& path);
  explicit ImageBox(const boost::property_tree::ptree& imageBoxTree);
  void Print() const { Plot::Print(GetPropertyTree(), "ImageBox"); }

  ImageBox& SetWidth(double_t width);    // fraction of the frame, with other coordinates of the pad; the height follows from the image unless set
  ImageBox& SetHeight(double_t height);  // fraction of the frame, with other coordinates of the pad; the width follows from the image unless set

 protected:
  friend class PlotPainter;
  friend class Plot;

  boost::property_tree::ptree GetPropertyTree() const;
  const std::string& GetPath() const { return mPath; }

 private:
  std::string mPath;  // as given (environment variables are expanded when the plot is drawn), a relative path made absolute
};

//**************************************************************************************************
/**
 * Placement and appearance of the statistics box of a data item (Data::SetStatsBox), whose content is set with Data::SetShowStats.
 */
//**************************************************************************************************
class Plot::Pad::StatsBox : public Plot::Pad::Box<StatsBox>
{
 public:
  StatsBox();
  explicit StatsBox(const boost::property_tree::ptree& statsBoxTree);
  void Print() const { Plot::Print(GetPropertyTree(), "StatsBox"); }

 protected:
  friend class PlotPainter;
  friend class Data;

  boost::property_tree::ptree GetPropertyTree() const;
};

//**************************************************************************************************
/**
 * A shape drawn in a pad that is not data: a line, an arrow, a region, an ellipse or a polygon (Pad::AddLine, AddArrow, AddRegion, ...).
 * It never enters the axis ranges, is not numbered with the data, takes no default colours and has no legend row.
 */
//**************************************************************************************************
class Plot::Pad::Shape : public LineSetters<Shape>, public FillSetters<Shape>
{
 public:
  explicit Shape(const boost::property_tree::ptree& shapeTree);
  void Print() const { Plot::Print(GetPropertyTree(), "Shape"); }

  Shape& SetPadCoordinates();                       // positions and radii as fractions of the pad
  Shape& SetFrameCoordinates();                     // positions and radii as fractions of the frame, (0, 0) is its lower left and (1, 1) its upper right corner
  Shape& SetUserCoordinates();                      // positions and radii as axis values (default)
  Shape& SetBehindData();                           // drawn before the data instead of after them
  Shape& SetOnTop();                                // drawn after legends and texts, which then do not avoid it
  Shape& SetArrowHead(const std::string& style);    // option of TArrow, e.g. ">", "<|>", "-|>-" (default: "|>")
  Shape& SetArrowSize(float_t size);                // size of the head as in ROOT: its length is 0.7 times this fraction of the longer side of the plot (default: 0.03)
  Shape& SetArc(double_t phiMin, double_t phiMax);  // only this part of an ellipse, degrees (default: 0, 360)
  Shape& SetRotation(double_t theta);               // of an ellipse, degrees

 protected:
  friend class PlotPainter;
  friend class PlotManager;
  friend class Pad;

#define SHAPE_KINDS     \
  KIND(line)            \
  KIND(arrow)           \
  KIND(vertical_line)   \
  KIND(horizontal_line) \
  KIND(region)          \
  KIND(region_x)        \
  KIND(region_y)        \
  KIND(ellipse)         \
  KIND(polygon)
  enum class kind_t : uint8_t {
#define KIND(name) name,
    SHAPE_KINDS
#undef KIND
  };
#define SHAPE_LAYERS \
  LAYER(behind_data) \
  LAYER(after_data)  \
  LAYER(on_top)
  enum class layer_t : uint8_t {
#define LAYER(name) name,
    SHAPE_LAYERS
#undef LAYER
  };
  Shape(kind_t kind, const std::vector<double_t>& coordinates);
  boost::property_tree::ptree GetPropertyTree() const;
  static std::string KindLabel(kind_t kind);                                                      // for messages: "vertical line", "region X"
  void WarnUnless(kind_t kind, const char* setter, const char* shapes, const char* adder) const;  // for a setter of one kind of shapes
  // the drawn object of a shape carries it as TObject::SetUniqueID, so that a double-click in show mode names it like the user added it:
  // its kind, its number among the shapes of this kind in the pad (the nth AddArrow), and the coordinate system it was given in
  struct drawn_id_t {
    kind_t kind;
    uint16_t number;
    coordinates_t coordinates;
  };
  static uint32_t EncodeDrawnID(const drawn_id_t& id);
  static std::optional<drawn_id_t> DecodeDrawnID(uint32_t uniqueID);

  auto GetKind() const { return mKind; }
  const auto& GetCoordinates() const { return mCoordinates; }
  const auto& GetCoordinateSystem() const { return mCoordinateSystem; }  // none: the default of the pad
  layer_t GetLayer() const { return mLayer.value_or(layer_t::after_data); }
  const auto& GetArrowHead() const { return mArrowHead; }
  const auto& GetArrowSize() const { return mArrowSize; }
  const auto& GetArc() const { return mArc; }
  const auto& GetRotation() const { return mRotation; }

 private:
  kind_t mKind{kind_t::line};
  std::vector<double_t> mCoordinates;  // line, arrow, region: x1, y1, x2, y2; vertical or horizontal line: x or y; region in x or y: x1, x2 or y1, y2; ellipse: x, y, rx, ry; polygon: x1, y1, x2, y2, ...
  std::optional<coordinates_t> mCoordinateSystem;
  std::optional<layer_t> mLayer;
  std::optional<std::string> mArrowHead;
  std::optional<float_t> mArrowSize;
  std::optional<std::pair<double_t, double_t>> mArc;
  std::optional<double_t> mRotation;
};

//**************************************************************************************************
/**
 * A legend of a pad: a row for each data with a label, and rows added to it.
 */
//**************************************************************************************************
class Plot::Pad::LegendBox : public Plot::Pad::Box<LegendBox>
{
 public:
  explicit LegendBox(const std::optional<std::string>& title = {});
  LegendBox(double_t xPos, double_t yPos, const std::optional<std::string>& title = {});
  explicit LegendBox(const boost::property_tree::ptree& legendBoxTree);

  virtual ~LegendBox() = default;
  LegendBox(const LegendBox& other) = default;
  LegendBox(LegendBox&&) = default;
  LegendBox& operator=(const LegendBox& other) = default;
  LegendBox& operator=(LegendBox&& other) = default;
  void Print() const { Plot::Print(GetPropertyTree(), "LegendBox"); }

  LegendEntry& AddEntry(const std::string& label = "");       // row of its own; without label: an empty line
  LegendEntry& AddDataEntry(uint8_t padID, uint16_t dataID);  // row for data drawn in another pad, with its symbol, look and label
  LegendBox& SetTitle(const std::string& title);
  LegendBox& SetNumColumns(uint8_t numColumns);                            // default: 1
  LegendBox& SetColumnSpacing(float_t spacing);                            // space between columns, in text heights (default: 1)
  LegendBox& SetOrderTopDown(bool topDown = true);                         // fills the first column before the next one (default: row by row)
  LegendBox& SetDefaultSymbolElements(const std::string& symbolElements);  // for rows that set none, letters: L line, P marker, F fill, E error bar (default: as the data is drawn)
  LegendBox& SetDefaultColor(color_t color);                               // marker, line and fill of the symbols
  LegendBox& SetDefaultAlpha(float_t alpha);                               // marker, line and fill of the symbols, 0 (transparent) to 1 (opaque)
  LegendBox& SetDefaultLineColor(color_t color);
  LegendBox& SetDefaultLineAlpha(float_t alpha);  // 0 (transparent) to 1 (opaque)
  LegendBox& SetDefaultLineStyle(int16_t style);  // as SetLineStyle
  LegendBox& SetDefaultLineWidth(float_t width);  // pixels, whole numbers
  LegendBox& SetDefaultMarkerColor(color_t color);
  LegendBox& SetDefaultMarkerAlpha(float_t alpha);  // 0 (transparent) to 1 (opaque)
  LegendBox& SetDefaultMarkerStyle(int16_t style);  // as SetMarkerStyle
  LegendBox& SetDefaultMarkerSize(float_t size);    // 1 is 8 pixels
  LegendBox& SetDefaultFillColor(color_t color);
  LegendBox& SetDefaultFillAlpha(float_t alpha);  // 0 (transparent) to 1 (opaque)
  LegendBox& SetDefaultFillStyle(int16_t style);  // as SetFillStyle
  LegendBox& SetSymbolColScale(float_t scale);    // factor for the width of the symbols (default: 1)

 protected:
  friend class PlotManager;
  friend class PlotPainter;
  friend class Plot;

  boost::property_tree::ptree GetPropertyTree() const;
  const std::optional<uint8_t>& GetNumColumns() const { return mNumColumns; }
  const std::optional<float_t>& GetColumnSpacing() const { return mColumnSpacing; }
  const std::optional<bool>& GetOrderTopDown() const { return mOrderTopDown; }
  const std::optional<std::string>& GetTitle() const { return mTitle; }

  void AddDataRow(const std::string& label, uint16_t dataID, const std::optional<LegendEntry>& appearance);
  bool HasForeignRows() const;  // rows for data of other pads: the legend is made once all pads are drawn
  void ShiftDataIDs(uint16_t offset);
  void ShiftDataIDsOfPads(const std::map<uint8_t, uint16_t>& offsets);  // rows naming a pad: by the offset of that pad

  const auto& GetEntries() const { return mLegendEntries; }
  const auto& GetDefaultSymbolElements() const { return mSymbolElementsDefault; }
  const auto& GetDefaultMarkerColor() const { return mMarkerDefault.color; }
  const auto& GetDefaultMarkerAlpha() const { return mMarkerDefault.alpha; }
  const auto& GetDefaultMarkerStyle() const { return mMarkerDefault.style; }
  const auto& GetDefaultMarkerSize() const { return mMarkerDefault.scale; }
  const auto& GetDefaultLineColor() const { return mLineDefault.color; }
  const auto& GetDefaultLineAlpha() const { return mLineDefault.alpha; }
  const auto& GetDefaultLineStyle() const { return mLineDefault.style; }
  const auto& GetDefaultLineWidth() const { return mLineDefault.scale; }
  const auto& GetDefaultFillColor() const { return mFillDefault.color; }
  const auto& GetDefaultFillAlpha() const { return mFillDefault.alpha; }
  const auto& GetDefaultFillStyle() const { return mFillDefault.style; }
  const auto& GetSymbolColScale() const { return mSymbolColScale; }

 private:
  std::optional<std::string> mTitle;
  std::optional<uint8_t> mNumColumns;
  std::optional<float_t> mColumnSpacing;
  std::optional<bool> mOrderTopDown;
  std::vector<LegendEntry> mLegendEntries;     // the rows as drawn, generated when the plot is drawn
  std::deque<LegendEntry> mLegendEntriesUser;  // the rows added with AddEntry, in the order of the calls (a deque keeps references valid)

  layout_t mLineDefault;
  layout_t mMarkerDefault;
  layout_t mFillDefault;
  std::optional<std::string> mSymbolElementsDefault;
  std::optional<float_t> mSymbolColScale;

  void MergeLegendEntries(uint16_t nData);
};

template <>
struct enum_names<Plot::Pad::Shape::kind_t> {
  static constexpr const char* what = "shape kind";
  static constexpr const char* names[] = {
#define KIND(name) #name,
    SHAPE_KINDS
#undef KIND
  };
};
template <>
struct enum_names<Plot::Pad::Shape::layer_t> {
  static constexpr const char* what = "shape layer";
  static constexpr const char* names[] = {
#define LAYER(name) #name,
    SHAPE_LAYERS
#undef LAYER
  };
};
template <>
struct enum_names<Plot::Pad::LegendEntry::position_t> {
  static constexpr const char* what = "legend row position";
  static constexpr const char* names[] = {
#define POSITION(name) #name,
    LEGEND_ROW_POSITIONS
#undef POSITION
  };
};
#undef SHAPE_KINDS
#undef SHAPE_LAYERS
#undef LEGEND_ROW_POSITIONS

// the data source of the functions given in the plot definition (AddFunction, SetRefFunc) and of the graphs given by their points
// (AddPoints): with it a formula is addressed like stored data, e.g. in a ratio: AddRatio({"h", "src"}, {"2*exp(-x)", kUserFunctions})
inline const std::string kUserFunctions{"USER_FUNCTIONS"};
inline const std::string kUserGraphs{"USER_GRAPHS"};
// a function given by its formula (or C++ lambda as text) as data, e.g. as numerator or denominator of a ratio: AddRatio(Function("2*exp(-x)"), {"h", "src"})
inline Plot::Pad::Data Function(const std::string& formula, const std::optional<std::string>& label = {})
{
  return Plot::Pad::Data(formula, kUserFunctions, label);
}

}  // end namespace SciRooPlot
#endif  // INCLUDE_SCIROOPLOT_PLOT_H_

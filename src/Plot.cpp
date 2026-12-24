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

#include "SciRooPlot/Plot.h"

#include "SciRooPlot/Logger.h"
#include "SciRooPlot/PanelLayout.h"

#include <TAttText.h>
#include <TColor.h>
#include <TROOT.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <istream>
#include <limits>
#include <map>
#include <memory>
#include <ostream>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>

#include "HintIds.h"
#include "Validation.h"
#include "util/Optional.h"
#include "util/Paths.h"
#include "util/PropertyTree.h"
#include "util/ScopeGuard.h"
#include "util/Strings.h"

using boost::property_tree::ptree;
using std::nullopt;
using std::optional;
using std::pair;
using std::string;
using std::tuple;
using std::vector;

namespace SciRooPlot
{
using util::edit_distance;
using util::expand_path;
using util::get_from_tree;
using util::is_blank;
using util::is_identifier;
using util::join_strings;
using util::number_to_string;
using util::put_in_tree;
using util::put_value;
using util::read_from_tree;
using util::split_path;
using util::str_contains;
using util::str_starts_with;

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
// IMPLEMENTATION class color_t
//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------

//**************************************************************************************************
/**
 * Colour from "#rrggbb" (hexadecimal digits, upper or lower case).
 */
//**************************************************************************************************
color_t::color_t(const string& hex) : mIndex(nullopt)
{
  const bool valid = (hex.size() == 7 && hex[0] == '#' && std::all_of(hex.begin() + 1, hex.end(), [](unsigned char c) { return std::isxdigit(c); }));
  if (!valid) logger::throw_invalid_argument("Colour '{}' is not valid: give a ROOT colour (e.g. kRed + 1), \"#rrggbb\" or red, green and blue components from 0 to 1.", hex);
  for (size_t i = 0; i < 3; ++i) {
    mRGB[i] = static_cast<uint8_t>(std::stoi(hex.substr(1 + 2 * i, 2), nullptr, 16));
  }
}

//**************************************************************************************************
/**
 * Colour from its red, green and blue components (from 0 to 1), stored with the 8 bits per component that ROOT uses.
 */
//**************************************************************************************************
color_t::color_t(double_t red, double_t green, double_t blue) : mIndex(nullopt)
{
  const std::array<double_t, 3> components{red, green, blue};
  for (size_t i = 0; i < 3; ++i) {
    if (!(components[i] >= 0. && components[i] <= 1.)) {
      logger::throw_invalid_argument("Colour ({}, {}, {}) is not valid: the components go from 0 to 1.", red, green, blue);
    }
    mRGB[i] = static_cast<uint8_t>(std::lround(components[i] * 255.));
  }
}

//**************************************************************************************************
/**
 * The colour as stored in the plot definitions: the index as number, an rgb colour as "#rrggbb".
 */
//**************************************************************************************************
string color_t::ToString() const
{
  if (mIndex) return std::to_string(*mIndex);
  return fmt::format("#{:02x}{:02x}{:02x}", mRGB[0], mRGB[1], mRGB[2]);
}

//**************************************************************************************************
/**
 * Index of the colour for ROOT: an rgb colour gets the index of an existing ROOT colour with the same components or of a new one.
 */
//**************************************************************************************************
int16_t color_t::ToIndex() const
{
  if (mIndex) {
    // ROOT draws an index it does not know (also one made by the definition program, which does not exist here) in black, without a word
    static std::unordered_set<int16_t> reported;
    if (!logger::muted() && !gROOT->GetColor(*mIndex) && reported.insert(*mIndex).second) {
      logger::warning("Colour index {} is not defined in ROOT: drawn black. Give the colour as \"#rrggbb\" or (r, g, b).", *mIndex);
    }
    return *mIndex;
  }
  return static_cast<int16_t>(TColor::GetColor(static_cast<Int_t>(mRGB[0]), static_cast<Int_t>(mRGB[1]), static_cast<Int_t>(mRGB[2])));
}

//**************************************************************************************************
/**
 * Red, green and blue from 0 to 1; for an index those of the ROOT colour.
 */
//**************************************************************************************************
std::array<float_t, 3> color_t::ToFractions() const
{
  if (mIndex) {
    const TColor* color = gROOT->GetColor(*mIndex);
    if (!color) {  // as for a colour of data
      logger::warning("Colour index {} is not defined in ROOT: taken as black. Give the colour as \"#rrggbb\" or (r, g, b).", *mIndex);
      return {0.f, 0.f, 0.f};
    }
    return {color->GetRed(), color->GetGreen(), color->GetBlue()};
  }
  return {mRGB[0] / 255.f, mRGB[1] / 255.f, mRGB[2] / 255.f};
}

std::ostream& operator<<(std::ostream& stream, const color_t& color)
{
  return stream << color.ToString();
}

std::istream& operator>>(std::istream& stream, color_t& color)
{
  string token;
  if (!(stream >> token)) return stream;
  try {
    color = (token[0] == '#') ? color_t(token) : color_t(util::string_to_type<int16_t>(token));
  } catch (const std::exception&) {
    stream.setstate(std::ios::failbit);
  }
  return stream;
}

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
// IMPLEMENTATION class Plot
//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------

//**************************************************************************************************
/**
 * Rounds a line width to the integer ROOT stores, with a warning if that changes it.
 */
//**************************************************************************************************
float_t Plot::RoundWidth(float_t width, const char* what)
{
  const float_t rounded = std::round(width);
  if (rounded != width) {
    logger::warning("The {} ({}) is not an integer: ROOT stores line widths as integers, {} is used.", what, Shown(width), Shown(rounded));
  }
  return rounded;
}

//**************************************************************************************************
/**
 * Whether a value given to a setter can be used. Otherwise it is reported, named by what, and the setter ignores it.
 */
//**************************************************************************************************
bool Plot::CheckAlpha(float_t alpha, const string& what)
{
  if (alpha >= 0.f && alpha <= 1.f) return true;
  logger::warning("The {} ({}) is ignored: it is outside of 0 (transparent) to 1 (opaque).", what, alpha);
  return false;
}
string Plot::Shown(double value)
{
  // a float_t widened to double (1.2f becomes 1.2000000476837158) is written as the float that was given
  const auto given = static_cast<float_t>(value);
  return (static_cast<double>(given) == value) ? fmt::format("{}", given) : fmt::format("{}", value);
}
bool Plot::CheckFinite(double value, const string& what)
{
  if (std::isfinite(value)) return true;
  logger::warning("The {} ({}) is ignored: it is not a finite number.", what, Shown(value));
  return false;
}
string Plot::DataPath(const string& name, const string& dataSource)
{
  // a path inside a data source starts at its top: a leading '/' is dropped (the data would not be found under that name)
  if (name.empty() || name[0] != '/' || dataSource == kUserFunctions || dataSource == kUserGraphs) return name;
  const size_t start = name.find_first_not_of('/');
  const string path = (start == string::npos) ? string() : name.substr(start);
  logger::warning("The name {} of data{} starts with '/': it is read as {}.", name, (dataSource.empty()) ? "" : " in " + dataSource, path);
  return path;
}
bool Plot::CheckMarkerStyle(int16_t style, const string& what)
{
  // ROOT draws markers 1 to 49, from 50 on the same with thicker lines (width 2 for 50 to 67, 3 for 68 to 85 ...); absurd widths crash it
  constexpr int16_t maxStyle = 50 + 18 * 9 - 1;  // line width 10
  if (style >= 0 && style <= maxStyle) return true;
  logger::warning("The {} ({}) is ignored: ROOT has markers 1 to 49 and their thicker versions up to line width 10 (styles up to {}).", what, style, maxStyle);
  return false;
}
bool Plot::CheckNotNegative(double value, const string& what)
{
  if (!CheckFinite(value, what)) return false;
  if (value >= 0.) return true;
  logger::warning("The {} ({}) is ignored: it is negative.", what, Shown(value));
  return false;
}
bool Plot::CheckPositive(double value, const string& what)
{
  if (!CheckFinite(value, what)) return false;
  if (value > 0.) return true;
  logger::warning("The {} ({}) is ignored: it is not positive.", what, Shown(value));
  return false;
}
bool Plot::CheckFraction(double value, const string& what)
{
  if (value >= 0. && value <= 1.) return true;
  logger::warning("The {} ({}) is ignored: it is outside of 0 to 1.", what, Shown(value));
  return false;
}
bool Plot::CheckCount(int64_t count, const string& what)
{
  if (count >= 1) return true;
  logger::warning("The {} ({}) is ignored: it is not a positive number.", what, count);
  return false;
}
bool Plot::CheckEdges(const vector<double_t>& edges, const string& what)
{
  // whether they are bin edges of the input is known only when it is drawn
  const bool finite = std::all_of(edges.begin(), edges.end(), [](double_t edge) { return std::isfinite(edge); });
  const bool increasing = std::adjacent_find(edges.begin(), edges.end(), std::greater_equal<double_t>()) == edges.end();
  const char* reason = (edges.size() < 2) ? "at least two are needed" : (!finite)     ? "they are not all finite numbers"
                                                                      : (!increasing) ? "they are not in increasing order"
                                                                                      : nullptr;
  if (reason) logger::warning("The {} are ignored: {}.", what, reason);
  return !reason;
}
bool Plot::CheckPixels(int64_t size, const string& what)
{
  // X11 (and ROOT's bitmaps after it) cannot make a window or image side beyond 32767 pixels: painting such a canvas crashes
  if (!CheckCount(size, what)) return false;
  if (size <= 32767) return true;
  logger::warning("The {} ({}) is ignored: it is larger than 32767 pixels, the largest side of a canvas.", what, size);
  return false;
}
bool Plot::CheckFont(int16_t font, const string& what)
{
  if (font / 10 >= 1 && font / 10 <= 15 && font % 10 <= 3) return true;
  logger::warning("The {} ({}) is ignored: it is not a ROOT font (10 * font number from 1 to 15 + precision from 0 to 3).", what, font);
  return false;
}

//**************************************************************************************************
/**
 * Makes a call without its messages if quiet.
 */
//**************************************************************************************************
void Plot::Quietly(bool quiet, const std::function<void()>& call)
{
  if (!quiet) return call();
  logger::mute_scope muted;
  call();
}

//**************************************************************************************************
/**
 * Placeholders that name data by number: whether a text names data of other pads, and the shift of the numbers when a pad or plot is added
 * to one whose data come first.
 */
//**************************************************************************************************
bool Plot::NamesOtherPads(const string& text)
{
  static const std::regex otherPadRegex(placeholder_pattern("[a-z]+2?", "\\d+", "\\d+"));
  return text.find('@') != string::npos && std::regex_search(text, otherPadRegex);
}
void Plot::ShiftPlaceholders(string& text, uint16_t offset)
{
  // the data of the pad the text is added to come first: <mean:1> becomes <mean:(1 + offset)>, references to other pads are kept
  if (offset == 0 || text.find('<') == string::npos) return;
  ShiftDataNumbers(text, false, [offset](uint16_t) { return offset; });
}
void Plot::ShiftPlaceholdersOfPads(string& text, const std::map<uint8_t, uint16_t>& offsets)
{
  // <mean:1@2> names the first data of pad 2: when plots are added, the data of pad 2 move up by the data pad 2 had before
  if (text.find('@') == string::npos) return;
  ShiftDataNumbers(text, true, [&offsets](uint16_t padID) -> uint16_t {
    return (padID <= std::numeric_limits<uint8_t>::max() && offsets.count(static_cast<uint8_t>(padID))) ? offsets.at(static_cast<uint8_t>(padID)) : 0;
  });
}

//**************************************************************************************************
/**
 * Adds an offset to the data numbers of the placeholders in a text that name data of the pad (<mean:1>) or, with ofPads, data of a given
 * pad (<mean:1@2>). offsetOf gives the offset of a pad.
 */
//**************************************************************************************************
void Plot::ShiftDataNumbers(string& text, bool ofPads, const std::function<uint16_t(uint16_t)>& offsetOf)
{
  // the placeholders naming data of the pad (<mean:1>) or of a pad (<mean:1@2>): the number of the data gets the offset of the pad
  static const std::regex ofPadRegex(placeholder_pattern("[a-z]+2?", "\\d{1,5}", "\\d{1,3}"));
  static const std::regex inPadRegex(placeholder_pattern("[a-z]+2?", "\\d{1,5}", ""));
  string shifted;
  auto last = text.cbegin();
  for (auto match = std::sregex_iterator(text.begin(), text.end(), (ofPads) ? ofPadRegex : inPadRegex); match != std::sregex_iterator(); ++match) {
    const auto& dataID = (*match)[4];
    shifted.append(last, dataID.first);
    shifted += std::to_string(std::stoul(dataID.str()) + offsetOf((ofPads) ? static_cast<uint16_t>(std::stoul((*match)[5].str())) : 0));
    last = dataID.second;
  }
  shifted.append(last, text.cend());
  text = std::move(shifted);
}
optional<float_t> Plot::RoundWidth(const optional<float_t>& width, const char* what)
{
  if (!width) return nullopt;
  return RoundWidth(*width, what);
}
template <typename T, typename Value>
void Plot::ReadValid(const ptree& tree, optional<T>& target, const string& key, bool (*check)(Value value, const string& what))
{
  read_from_tree(tree, target, key);
  if (target && !check(*target, key)) target.reset();
}
void Plot::ReadWidthFromTree(const ptree& tree, optional<float_t>& target, const char* key)
{
  ReadValid(tree, target, key, CheckFinite);
  target = RoundWidth(target, key);
}

//**************************************************************************************************
/**
 * Reads and writes the keys of a layout (colour, transparency, style and size).
 */
//**************************************************************************************************
void Plot::ReadLayout(const ptree& tree, layout_t& layout, const string& prefix, const char* style, const char* scale)
{
  // (values the setters refuse, in a file changed by hand)
  const string alphaKey = prefix + "alpha", styleKey = prefix + style;
  read_from_tree(tree, layout.color, prefix + "color");
  ReadValid(tree, layout.alpha, alphaKey, CheckAlpha);
  if (std::string_view(style) == "font") {
    ReadValid(tree, layout.style, styleKey, CheckFont);
  } else if (prefix.find("marker_") != string::npos) {
    ReadValid(tree, layout.style, styleKey, CheckMarkerStyle);
  } else {
    read_from_tree(tree, layout.style, styleKey);
  }
  if (!scale) return;
  const string scaleKey = prefix + scale;
  ReadValid(tree, layout.scale, scaleKey, (prefix == "line_") ? CheckFinite : CheckNotNegative);
  if (std::string_view(scale) == "width") layout.scale = RoundWidth(layout.scale, scaleKey.c_str());
}
void Plot::PutLayout(ptree& tree, const layout_t& layout, const string& prefix, const char* style, const char* scale)
{
  put_in_tree(tree, layout.color, prefix + "color");
  put_in_tree(tree, layout.alpha, prefix + "alpha");
  put_in_tree(tree, layout.style, prefix + style);
  if (scale) put_in_tree(tree, layout.scale, prefix + scale);
}

//**************************************************************************************************
/**
 * Takes over the values set in other.
 */
//**************************************************************************************************
void layout_t::Update(const layout_t& other)
{
  if (other.color) color = other.color;
  if (other.alpha) alpha = other.alpha;
  if (other.style) style = other.style;
  if (other.scale) scale = other.scale;
}

void layout_t::SetMarker(int16_t newStyle, float_t size, color_t newColor, float_t newAlpha, const string& what, const string& of)
{
  bool valid = Plot::CheckNotNegative(size, what + " size" + of);
  valid = Plot::CheckAlpha(newAlpha, what + " alpha" + of) && valid;
  valid = Plot::CheckMarkerStyle(newStyle, what + " style" + of) && valid;
  if (valid) *this = {newColor, newAlpha, newStyle, size};
}
void layout_t::SetLine(int16_t newStyle, float_t width, color_t newColor, float_t newAlpha, const string& what, const string& of)
{
  // (a negative width means something only for a line of data: the side of a graph's exclusion hatch)
  bool valid = (what == "line") ? Plot::CheckFinite(width, what + " width" + of) : Plot::CheckNotNegative(width, what + " width" + of);
  valid = Plot::CheckAlpha(newAlpha, what + " alpha" + of) && valid;
  if (valid) *this = {newColor, newAlpha, newStyle, Plot::RoundWidth(width, (what + " width" + of).data())};
}
void layout_t::SetFill(int16_t newStyle, color_t newColor, float_t newAlpha, const string& what, const string& of)
{
  if (Plot::CheckAlpha(newAlpha, what + " alpha" + of)) *this = {newColor, newAlpha, newStyle, {}};
}
void layout_t::SetText(int16_t font, float_t size, color_t newColor, float_t newAlpha, const string& what, const string& of)
{
  bool valid = Plot::CheckFont(font, what + " font" + of);
  valid = Plot::CheckNotNegative(size, what + " size" + of) && valid;
  valid = Plot::CheckAlpha(newAlpha, what + " alpha" + of) && valid;
  if (valid) *this = {newColor, newAlpha, font, size};
}
void layout_t::SetAlpha(float_t newAlpha, const string& what, const string& of)
{
  if (Plot::CheckAlpha(newAlpha, what + " alpha" + of)) alpha = newAlpha;
}
void layout_t::SetMarkerStyle(int16_t newStyle, const string& what, const string& of)
{
  if (Plot::CheckMarkerStyle(newStyle, what + " style" + of)) style = newStyle;
}
void layout_t::SetMarkerSize(float_t size, const string& what, const string& of)
{
  if (Plot::CheckNotNegative(size, what + " size" + of)) scale = size;
}
void layout_t::SetWidth(float_t width, const string& what, const string& of)
{
  if ((what == "line") ? Plot::CheckFinite(width, what + " width" + of) : Plot::CheckNotNegative(width, what + " width" + of)) scale = Plot::RoundWidth(width, (what + " width" + of).data());
}
void layout_t::SetFont(int16_t font, const string& what, const string& of)
{
  if (Plot::CheckFont(font, what + " font" + of)) style = font;
}
void layout_t::SetTextSize(float_t size, const string& what, const string& of)
{
  if (Plot::CheckNotNegative(size, what + " size" + of)) scale = size;
}
template <class Owner>
string layout_t::Of(const Owner& owner)
{
  if constexpr (std::is_base_of_v<Plot::Pad::Data, Owner>) {
    return " of " + owner.GetName();
  } else if constexpr (std::is_same_v<Plot, Owner>) {
    return " of plot " + Plot::Label(owner);
  } else {
    return {};
  }
}

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
// IMPLEMENTATION of the setter groups (marker, line, fill, text, border)
//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------

template <class Derived>
Derived& MarkerSetters<Derived>::SetMarker(int16_t style, float_t size, color_t color, float_t alpha)
{
  mMarker.SetMarker(style, size, color, alpha, "marker", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& MarkerSetters<Derived>::SetMarkerColor(color_t color)
{
  mMarker.color = color;
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& MarkerSetters<Derived>::SetMarkerAlpha(float_t alpha)
{
  mMarker.SetAlpha(alpha, "marker", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& MarkerSetters<Derived>::SetMarkerStyle(int16_t style)
{
  mMarker.SetMarkerStyle(style, "marker", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& MarkerSetters<Derived>::SetMarkerSize(float_t size)
{
  mMarker.SetMarkerSize(size, "marker", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
void MarkerSetters<Derived>::ReadMarker(const ptree& tree)
{
  Plot::ReadLayout(tree, mMarker, "marker_", "style", "size");
}
template <class Derived>
void MarkerSetters<Derived>::PutMarker(ptree& tree) const
{
  Plot::PutLayout(tree, mMarker, "marker_", "style", "size");
}

template <class Derived>
Derived& LineSetters<Derived>::SetLine(int16_t style, float_t width, color_t color, float_t alpha)
{
  mLine.SetLine(style, width, color, alpha, "line", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& LineSetters<Derived>::SetLineColor(color_t color)
{
  mLine.color = color;
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& LineSetters<Derived>::SetLineAlpha(float_t alpha)
{
  mLine.SetAlpha(alpha, "line", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& LineSetters<Derived>::SetLineStyle(int16_t style)
{
  mLine.style = style;
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& LineSetters<Derived>::SetLineWidth(float_t width)
{
  mLine.SetWidth(width, "line", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
void LineSetters<Derived>::ReadLine(const ptree& tree)
{
  Plot::ReadLayout(tree, mLine, "line_", "style", "width");
}
template <class Derived>
void LineSetters<Derived>::PutLine(ptree& tree) const
{
  Plot::PutLayout(tree, mLine, "line_", "style", "width");
}

template <class Derived>
Derived& FillSetters<Derived>::SetFill(int16_t style, color_t color, float_t alpha)
{
  mFill.SetFill(style, color, alpha, "fill", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& FillSetters<Derived>::SetFillColor(color_t color)
{
  mFill.color = color;
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& FillSetters<Derived>::SetFillStyle(int16_t style)
{
  mFill.style = style;
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& FillSetters<Derived>::SetFillAlpha(float_t alpha)
{
  mFill.SetAlpha(alpha, "fill", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
void FillSetters<Derived>::ReadFill(const ptree& tree)
{
  Plot::ReadLayout(tree, mFill, "fill_", "style");
}
template <class Derived>
void FillSetters<Derived>::PutFill(ptree& tree) const
{
  Plot::PutLayout(tree, mFill, "fill_", "style");
}

template <class Derived>
Derived& TextSetters<Derived>::SetText(int16_t font, float_t size, color_t color, float_t alpha)
{
  mText.SetText(font, size, color, alpha, "text", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& TextSetters<Derived>::SetTextColor(color_t color)
{
  mText.color = color;
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& TextSetters<Derived>::SetTextAlpha(float_t alpha)
{
  mText.SetAlpha(alpha, "text", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& TextSetters<Derived>::SetTextFont(int16_t font)
{
  mText.SetFont(font, "text", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& TextSetters<Derived>::SetTextSize(float_t size)
{
  mText.SetTextSize(size, "text", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
void TextSetters<Derived>::ReadText(const ptree& tree)
{
  Plot::ReadLayout(tree, mText, "text_", "font", "size");
}
template <class Derived>
void TextSetters<Derived>::PutText(ptree& tree) const
{
  Plot::PutLayout(tree, mText, "text_", "font", "size");
}

template <class Derived>
Derived& BorderSetters<Derived>::SetBorder(int16_t style, float_t width, color_t color, float_t alpha)
{
  mBorder.SetLine(style, width, color, alpha, "border", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& BorderSetters<Derived>::SetBorderColor(color_t color)
{
  mBorder.color = color;
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& BorderSetters<Derived>::SetBorderAlpha(float_t alpha)
{
  mBorder.SetAlpha(alpha, "border", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& BorderSetters<Derived>::SetBorderStyle(int16_t style)
{
  mBorder.style = style;
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& BorderSetters<Derived>::SetBorderWidth(float_t width)
{
  mBorder.SetWidth(width, "border", layout_t::Of(static_cast<const Derived&>(*this)));
  return static_cast<Derived&>(*this);
}
template <class Derived>
void BorderSetters<Derived>::ReadBorder(const ptree& tree)
{
  Plot::ReadLayout(tree, mBorder, "border_", "style", "width");
}
template <class Derived>
void BorderSetters<Derived>::PutBorder(ptree& tree) const
{
  Plot::PutLayout(tree, mBorder, "border_", "style", "width");
}

//**************************************************************************************************
/**
 * Why a plot name or group cannot be used (nullopt: it can).
 */
//**************************************************************************************************
optional<string> Plot::NameError(const string& name, bool isGroup)
{
  if (!isGroup && name.empty()) return "Plot name must not be empty.";
  if (auto illegal = find_illegal_name_char(name, isGroup)) {
    return fmt::format("{} '{}' contains illegal character '{}'.", (isGroup) ? "Group" : "Plot name", name, *illegal);
  }
  return nullopt;
}

//**************************************************************************************************
/**
 * Removes misplaced slashes from a group.
 */
//**************************************************************************************************
string Plot::NormalizeGroup(const string& group)
{
  string normalized;
  normalized.reserve(group.size());
  for (char c : group) {
    if (c == '/' && (normalized.empty() || normalized.back() == '/')) continue;
    normalized += c;
  }
  while (!normalized.empty() && normalized.back() == '/') {
    normalized.pop_back();
  }
  if (normalized != group) {
    logger::warning("Group '{}' was changed to '{}' (leading, trailing and repeated slashes are removed).", group, normalized);
  }
  return normalized;
}

//**************************************************************************************************
/**
 * Reads and writes an enum stored by name. An unknown name throws.
 */
//**************************************************************************************************
template <typename T>
void Plot::ReadNamed(const ptree& tree, optional<T>& value, const char* key)
{
  if (auto name = tree.get_optional<string>(key)) {
    value = enum_from_name<T>(*name);
    if (!value) logger::throw_invalid_argument("Bad value '{}' of {}: not a known {}", *name, key, enum_names<T>::what);
  }
}
template <typename T>
void Plot::PutNamed(ptree& tree, const optional<T>& value, const char* key)
{
  if (value) tree.put(key, enum_name(*value));
}

//**************************************************************************************************
/**
 * Constructor of a plot with name, group and optional base plot.
 */
//**************************************************************************************************
Plot::Plot(const string& name, const string& group, const optional<string>& basePlot) : Plot()
{
  if (auto error = NameError(name)) logger::throw_invalid_argument("{}", *error);
  if (auto error = NameError(group, true)) logger::throw_invalid_argument("{}", *error);
  mName = name;
  mGroup = NormalizeGroup(group);
  if (basePlot) SetBasePlot(*basePlot);
  UpdateUniqueName();
}

//**************************************************************************************************
/**
 * Constructor of a base plot from a layout.
 */
//**************************************************************************************************
Plot::Plot(const string& name, const PanelLayout& layout) : Plot(name)
{
  layout.ApplyTo(*this);
}

//**************************************************************************************************
/**
 * Constructor from an existing plot: a copy with another name and, if given, another group.
 */
//**************************************************************************************************
Plot::Plot(const Plot& other, const string& name, const optional<string>& group)
  : Plot(other)
{
  if (auto error = NameError(name)) logger::throw_invalid_argument("{}", *error);
  if (group) {
    if (auto error = NameError(*group, true)) logger::throw_invalid_argument("{}", *error);
    mGroup = NormalizeGroup(*group);
  }
  mName = name;
  UpdateUniqueName();
}

//**************************************************************************************************
/**
 * Constructor from property tree.
 */
//**************************************************************************************************
Plot::Plot(const ptree& plotTree)
{
  try {
    mName = plotTree.get<string>("name");
    mGroup = plotTree.get<string>("group");
  } catch (const std::exception& e) {
    logger::throw_invalid_argument("Could not construct plot from ptree: {}", e.what());
  }
  if (auto error = NameError(mName)) logger::throw_invalid_argument("{}", *error);
  if (auto error = NameError(mGroup, true)) logger::throw_invalid_argument("{}", *error);
  mGroup = NormalizeGroup(mGroup);
  read_from_tree(plotTree, mDescription, "description");
  read_from_tree(plotTree, mBasePlot, "base_plot");
  ReadValid(plotTree, mPlotDimensions.width, "width", CheckPixels);
  ReadValid(plotTree, mPlotDimensions.height, "height", CheckPixels);
  read_from_tree(plotTree, mPlotDimensions.fixAspectRatio, "fix_aspect_ratio");
  ReadFill(plotTree);

  // the pads and the axis of a shared axis or common title
  auto readPads = [](const ptree& tree) { return get_from_tree<vector<uint8_t>>(tree, "pads").value_or(vector<uint8_t>{}); };
  auto readAxis = [](const ptree& tree, const string& key) {
    const auto axis = get_from_tree<char>(tree, "axis");
    if (!axis) logger::throw_invalid_argument("{} has no axis", key);
    return *axis;
  };
  // all pads, shared axes and common titles in the property tree
  for (const auto& [key, child] : plotTree) {
    if (str_starts_with(key, "PAD_")) {
      int32_t padID{};
      try {
        padID = util::string_to_type<int32_t>(key.substr(4));
      } catch (const std::exception&) {
        logger::throw_invalid_argument("Bad key {}: a pad is PAD_<number>", key);
      }
      mPads[CheckedPadID(padID)] = Pad(child);
    } else if (str_starts_with(key, "SHARED_AXIS_")) {
      mSharedAxes.push_back({readAxis(child, key), readPads(child), get_from_tree<bool>(child, "layout").value_or(false)});
    } else if (str_starts_with(key, "COMMON_TITLE_")) {
      mCommonTitles.emplace_back(readAxis(child, key), readPads(child));
    }
  }
  UpdateUniqueName();
}

//**************************************************************************************************
/**
 * Updates the unique internal name of the plot based on the current name and group.
 */
//**************************************************************************************************
void Plot::UpdateUniqueName()
{
  mUniqueName = mName + ":" + mGroup;
}

//**************************************************************************************************
/**
 * A pad number read from a saved plot: a number above 255 would wrap around and replace another pad.
 */
//**************************************************************************************************
uint8_t Plot::CheckedPadID(int64_t padID)
{
  if (padID < 0 || padID > std::numeric_limits<uint8_t>::max()) logger::throw_invalid_argument("Pad number {} is out of range (0 to 255).", padID);
  return static_cast<uint8_t>(padID);
}

//**************************************************************************************************
/**
 * Converts the plot to a property tree.
 */
//**************************************************************************************************
ptree Plot::GetPropertyTree() const
{
  ptree plotTree;
  plotTree.put("name", mName);
  plotTree.put("group", mGroup);
  put_in_tree(plotTree, mDescription, "description");
  put_in_tree(plotTree, mBasePlot, "base_plot");
  put_in_tree(plotTree, mPlotDimensions.width, "width");
  put_in_tree(plotTree, mPlotDimensions.height, "height");
  put_in_tree(plotTree, mPlotDimensions.fixAspectRatio, "fix_aspect_ratio");
  PutFill(plotTree);

  for (const auto& [padID, pad] : mPads) {
    plotTree.put_child("PAD_" + std::to_string(padID), pad.GetPropertyTree());
  }
  for (size_t i = 0; i < mSharedAxes.size(); ++i) {
    ptree group;
    group.put("axis", mSharedAxes[i].axis);
    put_in_tree(group, optional(mSharedAxes[i].pads), "pads");
    if (mSharedAxes[i].fromLayout) group.put("layout", true);
    plotTree.put_child("SHARED_AXIS_" + std::to_string(i + 1), group);
  }
  for (size_t i = 0; i < mCommonTitles.size(); ++i) {
    ptree group;
    group.put("axis", mCommonTitles[i].first);
    put_in_tree(group, optional(mCommonTitles[i].second), "pads");
    plotTree.put_child("COMMON_TITLE_" + std::to_string(i + 1), group);
  }
  return plotTree;
}

//**************************************************************************************************
/**
 * Pads sharing the scale of an axis (see Plot.h).
 */
//**************************************************************************************************
auto Plot::ShareAxis(char axis, const vector<uint8_t>& pads) -> decltype(*this)
{
  if (axis != 'X' && axis != 'Y' && axis != 'Z') {
    logger::warning("Plot {}: ShareAxis needs the axis 'X', 'Y' or 'Z' (got '{}'{}).", Label(mName, mGroup), axis, (axis == 'C') ? "; the colour scale of a 3d histogram is shared with 'Z'" : "");
    return *this;
  }
  vector<uint8_t> group;
  for (uint8_t padID : pads) {
    if (padID == 0) {
      logger::warning("Plot {}: pad 0 cannot share the {} axis (it holds the defaults of all pads, the pads are counted from 1).", Label(mName, mGroup), axis);
    } else if (std::find(group.begin(), group.end(), padID) == group.end()) {
      group.push_back(padID);
    }
  }
  if (group.empty() && !pads.empty()) return *this;
  mSharedAxes.push_back({axis, group, false});
  return *this;
}

//**************************************************************************************************
/**
 * The groups of pads sharing an axis: the declarations in their order, a pad listed again leaves its earlier group
 * (a warning if both groups were declared with ShareAxis: the touching panels of the layout are meant to be regrouped;
 * none for a single pad, the way to take a pad out of its group).
 */
//**************************************************************************************************
std::map<char, vector<Plot::shared_group_t>> Plot::GetSharedAxes() const
{
  // its warnings are those of this plot, also where a program asks for the groups
  logger::plot_scope aboutPlot(Label(mName, mGroup));
  std::map<char, vector<pair<vector<uint8_t>, bool>>> declared;  // per axis: the groups, whether the layout declared them
  for (const auto& [axis, pads, fromLayout] : mSharedAxes) {
    auto& groups = declared[axis];
    if (pads.empty()) {
      groups.clear();
      continue;
    }
    // the same group given again (by the plot after its base plot) replaces the earlier one without a word
    for (auto& [members, layoutGroup] : groups) {
      if (std::is_permutation(members.begin(), members.end(), pads.begin(), pads.end())) members.clear();
    }
    for (uint8_t padID : pads) {
      for (auto& [members, layoutGroup] : groups) {
        auto member = std::find(members.begin(), members.end(), padID);
        if (member == members.end()) continue;
        if (!layoutGroup && !fromLayout && members.size() > 1 && pads.size() > 1) {
          logger::warning("Pad {} is listed in two groups sharing the {} axis, the later one is used.", padID, axis);
        }
        members.erase(member);
      }
    }
    groups.emplace_back(pads, fromLayout);
  }
  std::map<char, vector<shared_group_t>> result;
  for (const auto& [axis, groups] : declared) {
    for (const auto& [members, layoutGroup] : groups) {
      if (members.size() > 1) result[axis].push_back({members, layoutGroup});
    }
  }
  // the layout shows such an axis once (the labels between touching panels are hidden, one colour scale for all): a group taken
  // apart by ShareAxis leaves panels whose ranges can differ unnoticed
  for (const auto& [axis, pads, fromLayout] : mSharedAxes) {
    if (!fromLayout || pads.empty()) continue;
    auto groupOf = [&, axis = axis](uint8_t padID) -> const vector<uint8_t>* {
      for (const auto& group : result[axis]) {
        if (std::find(group.pads.begin(), group.pads.end(), padID) != group.pads.end()) return &group.pads;
      }
      return nullptr;
    };
    const auto* first = groupOf(pads.front());
    const bool together = first && std::all_of(pads.begin(), pads.end(), [&](uint8_t padID) { return groupOf(padID) == first; });
    if (together) continue;
    vector<string> padNames;
    for (uint8_t padID : pads)
      padNames.push_back(std::to_string(padID));
    logger::warning("The layout shows the {} axis of pads {} once, but ShareAxis no longer lets them share it: their ranges can differ unnoticed. Give them the same range, or use a layout with gaps.", axis,
                    join_strings(padNames, ", "));
  }
  return result;
}

//**************************************************************************************************
/**
 * The number of data in all pads of the plot.
 */
//**************************************************************************************************
uint16_t Plot::GetDataCount() const
{
  uint16_t count{};
  for (const auto& [padID, pad] : mPads) {
    count += pad.GetDataCount();
  }
  return count;
}

//**************************************************************************************************
/**
 * Prints the settings of a property tree as an indented list, headed by the name of what they belong to.
 */
//**************************************************************************************************
void Plot::Print(const boost::property_tree::ptree& pt, const string& name)
{
  string message;
  if (!name.empty()) message = fmt::format("Settings of {}:", name);
  auto print_pt = [&](auto&& self, const auto& node, int indent) -> void {
    for (const auto& child : node) {
      const string pad(indent * 2, ' ');
      if (!message.empty()) message += "\n         ";
      if (!child.second.data().empty()) {
        message += fmt::format("{}- {}: {}", pad, child.first, child.second.data());
      } else {
        message += fmt::format("{}- {}:", pad, child.first);
        self(self, child.second, indent + 1);
      }
    }
  };
  print_pt(print_pt, pt, 0);
  if (!message.empty()) logger::print("{}", message);
}

//**************************************************************************************************
/**
 * The plot in messages, after the word plot: its name and, if it has one, its group, both coloured.
 */
//**************************************************************************************************
string Plot::Label(const string& name, const string& group)
{
  const string coloured = fmt::format("{}{}{}", logger::begin_color(logger::Color::Green), name, logger::end_color());
  return (group.empty()) ? coloured : fmt::format("{} from group {}{}{}", coloured, logger::begin_color(logger::Color::Yellow), group, logger::end_color());
}

//**************************************************************************************************
/**
 * User accessors for the name, group, description, base plot and size. A value that cannot be used is reported and ignored.
 */
//**************************************************************************************************
auto Plot::SetName(const string& name) -> decltype(*this)
{
  if (auto error = NameError(name)) {
    logger::warning("{} SetName is ignored.", *error);
    return *this;
  }
  mName = name;
  UpdateUniqueName();
  return *this;
}

auto Plot::SetGroup(const string& group) -> decltype(*this)
{
  if (auto error = NameError(group, true)) {
    logger::warning("{} SetGroup is ignored.", *error);
    return *this;
  }
  const string normalized = NormalizeGroup(group);
  if (normalized.empty()) {
    logger::warning("SetGroup with an empty group is ignored.");
    return *this;
  }
  mGroup = normalized;
  UpdateUniqueName();
  return *this;
}

auto Plot::AppendGroup(const string& subgroup) -> decltype(*this)
{
  if (subgroup.empty()) {
    logger::warning("AppendGroup with an empty subgroup is ignored.");
    return *this;
  }
  if (auto error = NameError(subgroup, true)) {
    logger::warning("{} AppendGroup is ignored.", *error);
    return *this;
  }
  const string normalizedSubgroup = NormalizeGroup(subgroup);
  if (normalizedSubgroup.empty()) {
    logger::warning("AppendGroup with an empty subgroup is ignored.");
    return *this;
  }
  mGroup = mGroup.empty() ? normalizedSubgroup : mGroup + "/" + normalizedSubgroup;
  UpdateUniqueName();
  return *this;
}

auto Plot::SetDescription(const string& description) -> decltype(*this)
{
  mDescription = description;
  return *this;
}
auto Plot::SetBasePlot(const string& basePlot) -> decltype(*this)
{
  if (is_blank(basePlot)) {
    logger::warning("The empty name of the base plot of {} is ignored.", mName);
    return *this;
  }
  mBasePlot = basePlot;
  return *this;
}

auto Plot::SetDimensions(int32_t width, int32_t height, bool fixAspectRatio) -> decltype(*this)
{
  // nothing is set if one of the sizes is invalid, as for the other setters of several values
  bool valid = CheckPixels(width, "width of plot " + Label(*this));
  valid = CheckPixels(height, "height of plot " + Label(*this)) && valid;
  if (!valid) return *this;
  mPlotDimensions.width = width;
  mPlotDimensions.height = height;
  mPlotDimensions.fixAspectRatio = fixAspectRatio;
  return *this;
}

auto Plot::SetWidth(int32_t width) -> decltype(*this)
{
  if (CheckPixels(width, "width of plot " + Label(*this))) mPlotDimensions.width = width;
  return *this;
}

auto Plot::SetHeight(int32_t height) -> decltype(*this)
{
  if (CheckPixels(height, "height of plot " + Label(*this))) mPlotDimensions.height = height;
  return *this;
}

auto Plot::SetFixAspectRatio(bool fixAspectRatio) -> decltype(*this)
{
  mPlotDimensions.fixAspectRatio = fixAspectRatio;
  return *this;
}

//**************************************************************************************************
/**
 * Makes the plot transparent.
 */
//**************************************************************************************************
auto Plot::SetTransparent() -> decltype(*this)
{
  mFill.style = 0;
  return *this;
}

//**************************************************************************************************
/**
 * Applies all settings of a plot on top of this plot.
 */
//**************************************************************************************************
void Plot::operator+=(const Plot& plot)
{
  if (this == &plot) logger::throw_invalid_argument("Cannot add plot {} to itself.", GetUniqueName());
  // a plot without a name (Plot() in C++) holds settings only
  const bool isNamed = !plot.mName.empty();
  if (isNamed) mName = plot.mName;
  if (isNamed || !plot.mGroup.empty()) mGroup = plot.mGroup;
  if (isNamed || plot.mBasePlot) mBasePlot = plot.mBasePlot;
  if (isNamed || plot.mDescription) mDescription = plot.mDescription;

  if (plot.mPlotDimensions.width) mPlotDimensions.width = plot.mPlotDimensions.width;
  if (plot.mPlotDimensions.height) mPlotDimensions.height = plot.mPlotDimensions.height;
  if (plot.mPlotDimensions.fixAspectRatio) mPlotDimensions.fixAspectRatio = plot.mPlotDimensions.fixAspectRatio;

  mFill.Update(plot.mFill);

  // the data of an added pad come after the data the pad already has: references to the data of a named pad (<mean:1@2>,
  // a legend row for data of pad 2) move by the number of data that pad had before, whichever pad they are in
  std::map<uint8_t, uint16_t> dataOffsets;
  for (const auto& [padID, pad] : mPads) {
    if (!pad.mData.empty()) dataOffsets[padID] = static_cast<uint16_t>(pad.mData.size());
  }
  for (const auto& [padID, pad] : plot.mPads) {
    auto& thisPad = mPads[padID];  // initializes the pad in case it was not yet defined in this plot
    const size_t nLegendBoxes = thisPad.mLegendBoxes.size(), nTextBoxes = thisPad.mTextBoxes.size();
    thisPad += pad;
    if (dataOffsets.empty()) continue;
    for (size_t i = nLegendBoxes; i < thisPad.mLegendBoxes.size(); ++i)
      thisPad.mLegendBoxes[i]->ShiftDataIDsOfPads(dataOffsets);
    for (size_t i = nTextBoxes; i < thisPad.mTextBoxes.size(); ++i)
      thisPad.mTextBoxes[i]->ShiftDataIDsOfPads(dataOffsets);
    for (size_t i = thisPad.mData.size() - pad.mData.size(); i < thisPad.mData.size(); ++i) {
      auto* ratio = dynamic_cast<Pad::Ratio*>(thisPad.mData[i].get());
      if (!ratio) continue;
      auto shift = [&dataOffsets](Pad::data_ref_t& reference) {
        const auto offset = dataOffsets.find(static_cast<uint8_t>(reference.first));
        if (offset != dataOffsets.end()) reference.second += offset->second;
      };
      if (ratio->mLookOf) shift(*ratio->mLookOf);
      if (auto reference = ratio->mNumerRef) {
        shift(*reference);
        ratio->SetNumerRef(*reference);
      }
      if (auto reference = ratio->mDenomRef) {
        shift(*reference);
        ratio->SetDenomRef(*reference);
      }
    }
  }
  mSharedAxes.insert(mSharedAxes.end(), plot.mSharedAxes.begin(), plot.mSharedAxes.end());  // later declarations win
  mCommonTitles.insert(mCommonTitles.end(), plot.mCommonTitles.begin(), plot.mCommonTitles.end());
  UpdateUniqueName();
}
bool Plot::RefersToData() const
{
  return std::any_of(mPads.begin(), mPads.end(), [](const auto& entry) {
    const auto& data = entry.second.mData;
    return std::any_of(data.begin(), data.end(), [](const auto& item) {
      const auto* ratio = dynamic_cast<const Pad::Ratio*>(item.get());
      return ratio && ratio->RefersToData();
    });
  });
}

//**************************************************************************************************
/**
 * The ratios of data drawn in the plot, given by their numbers: made from these data as they are defined now.
 */
//**************************************************************************************************
Plot Plot::WithRatioInputs(vector<string>& problems) const
{
  Plot plot = *this;
  for (auto& [padID, pad] : plot.mPads) {
    auto& items = pad.mData;
    for (size_t i = 0; i < items.size(); ++i) {
      const auto* ratio = dynamic_cast<const Pad::Ratio*>(items[i].get());
      if (!ratio || !ratio->RefersToData()) continue;
      auto find = [&, padID = padID](const Pad::data_ref_t& reference) -> const Pad::Data* {
        const auto refPad = mPads.find(static_cast<uint8_t>(reference.first));
        const bool exists = refPad != mPads.end() && reference.second <= refPad->second.mData.size();
        const Pad::Data* data = (exists) ? refPad->second.mData[reference.second - 1].get() : nullptr;
        if (data && !data->IsRatio()) return data;
        problems.push_back(fmt::format("Ratio {} of pad {} refers to data {} of pad {}, {}.", i + 1, padID, reference.second, reference.first,
                                       (data) ? "which is a ratio itself" : "which the plot does not have"));
        return nullptr;
      };
      const Pad::Data* numerator = (ratio->GetNumerRef()) ? find(*ratio->GetNumerRef()) : nullptr;
      const Pad::Data* denominator = (ratio->GetDenomRef()) ? find(*ratio->GetDenomRef()) : nullptr;
      if ((numerator || !ratio->GetNumerRef()) && (denominator || !ratio->GetDenomRef())) {
        items[i] = std::make_shared<Pad::Ratio>(ratio->WithInputs(numerator, denominator));
      } else {
        items[i].reset();
      }
    }
    items.erase(std::remove(items.begin(), items.end(), nullptr), items.end());
  }
  return plot;
}

//**************************************************************************************************
/**
 * Applies the settings of a plot on top of a base plot.
 */
//**************************************************************************************************
Plot operator+(const Plot& basePlot, const Plot& plot)
{
  if (&basePlot == &plot) logger::throw_invalid_argument("Cannot add plot {} to itself.", plot.GetUniqueName());
  Plot combinedPlot = basePlot;
  combinedPlot += plot;
  return combinedPlot;
}

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
// IMPLEMENTATION class Pad
//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------

//**************************************************************************************************
/**
 * Sets whether the axes are drawn again on top of the data.
 */
//**************************************************************************************************
auto Plot::Pad::SetRedrawAxes(bool redraw) -> decltype(*this)
{
  mRedrawAxes = redraw;
  return *this;
}

//**************************************************************************************************
/**
 * Accepts a hint: what it points at is meant, it is not given again for this pad (for pad 0: for all pads of the plot). The id is the one
 * printed after the hint.
 */
//**************************************************************************************************
auto Plot::Pad::AcceptHint(const string& id) -> decltype(*this)
{
  if (std::find(kHintIds.begin(), kHintIds.end(), id) == kHintIds.end()) {
    logger::error("AcceptHint(\"{}\") is ignored: there is no hint with this id. The ids are printed after the hints: {}.", id, util::join_strings(vector<string>(kHintIds.begin(), kHintIds.end()), ", "));
    return *this;
  }
  if (!mAcceptedHints) mAcceptedHints.emplace();
  if (std::find(mAcceptedHints->begin(), mAcceptedHints->end(), id) == mAcceptedHints->end()) mAcceptedHints->push_back(id);
  return *this;
}

//**************************************************************************************************
/**
 * Sets the default text size of the pad.
 */
//**************************************************************************************************
auto Plot::Pad::SetDefaultTextSize(float_t size) -> decltype(*this)
{
  mText.SetTextSize(size, "default text");
  return *this;
}

//**************************************************************************************************
/**
 * Sets the default text colour and transparency of the pad.
 */
//**************************************************************************************************
auto Plot::Pad::SetDefaultTextColor(color_t color) -> decltype(*this)
{
  mText.color = color;
  return *this;
}
auto Plot::Pad::SetDefaultTextAlpha(float_t alpha) -> decltype(*this)
{
  mText.SetAlpha(alpha, "default text");
  return *this;
}

//**************************************************************************************************
/**
 * Sets the default text font of the pad.
 */
//**************************************************************************************************
auto Plot::Pad::SetDefaultTextFont(int16_t font) -> decltype(*this)
{
  mText.SetFont(font, "default text");
  return *this;
}

//**************************************************************************************************
/**
 * Sets the default marker size of the pad.
 */
//**************************************************************************************************
auto Plot::Pad::SetDefaultMarkerSize(float_t size) -> decltype(*this)
{
  if (CheckNotNegative(size, "default marker size")) mMarkerDefaults.scale = size;
  return *this;
}

//**************************************************************************************************
/**
 * Sets the default line width of the pad.
 */
//**************************************************************************************************
auto Plot::Pad::SetDefaultLineWidth(float_t width) -> decltype(*this)
{
  if (CheckFinite(width, "default line width")) mLineDefaults.scale = RoundWidth(width, "default line width");
  return *this;
}

//**************************************************************************************************
/**
 * Sets default fill alpha for this pad.
 */
//**************************************************************************************************
auto Plot::Pad::SetDefaultFillAlpha(float_t alpha) -> decltype(*this)
{
  return SetDefaultAlphaOf({&mFillDefaults}, alpha, "default fill alpha");
}
auto Plot::Pad::SetDefaultMarkerAlpha(float_t alpha) -> decltype(*this)
{
  return SetDefaultAlphaOf({&mMarkerDefaults}, alpha, "default marker alpha");
}
auto Plot::Pad::SetDefaultLineAlpha(float_t alpha) -> decltype(*this)
{
  return SetDefaultAlphaOf({&mLineDefaults}, alpha, "default line alpha");
}
auto Plot::Pad::SetDefaultAlpha(float_t alpha) -> decltype(*this)
{
  return SetDefaultAlphaOf({&mMarkerDefaults, &mLineDefaults, &mFillDefaults}, alpha, "default alpha");
}
auto Plot::Pad::SetDefaultAlphaOf(std::initializer_list<view_defaults_t*> defaults, float_t alpha, const char* what) -> decltype(*this)
{
  if (!Plot::CheckAlpha(alpha, what)) return *this;
  for (auto* viewDefaults : defaults)
    viewDefaults->alpha = alpha;
  return *this;
}

//**************************************************************************************************
/**
 * The (r, g, b, position) stops of a gradient given as (colour, position): an index is replaced by the components of its ROOT colour.
 */
//**************************************************************************************************
vector<tuple<float_t, float_t, float_t, float_t>> Plot::Pad::GradientEndpoints(const vector<pair<color_t, float_t>>& gradient)
{
  vector<tuple<float_t, float_t, float_t, float_t>> endpoints;
  endpoints.reserve(gradient.size());
  for (const auto& [color, position] : gradient) {
    const auto [red, green, blue] = color.ToFractions();
    endpoints.emplace_back(red, green, blue, position);
  }
  return endpoints;
}

//**************************************************************************************************
/**
 * Reports gradient stops that cannot give the intended colours: fewer than two stops or colours, positions outside [0, 1] or decreasing
 * (equal neighbours are a hard step), colour components outside [0, 1]. Run once when the gradient is set, which is then ignored (false).
 */
//**************************************************************************************************
bool Plot::Pad::CheckGradient(const vector<tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, optional<int32_t> nColors, const string& setter)
{
  bool valid = true;
  auto invalid = [&](auto&&... args) {
    logger::warning(args...);
    valid = false;
  };
  if (rgbEndpoints.size() < 2) invalid("The gradient of {} is ignored: it needs at least two stops, got {}.", setter, rgbEndpoints.size());
  if (nColors && *nColors < 1) invalid("The gradient of {} is ignored: the number of its colours must be positive, got {}.", setter, *nColors);
  auto inUnitRange = [](float_t value) { return value >= 0.f && value <= 1.f; };
  for (size_t i = 0; i < rgbEndpoints.size(); ++i) {
    const auto& [red, green, blue, position] = rgbEndpoints[i];
    if (!inUnitRange(position)) {
      invalid("The gradient of {} is ignored: stop {} is at position {}, outside of 0 to 1 (the colour scale only covers 0 to 1).", setter, i + 1, position);
    } else if (i > 0 && position < std::get<3>(rgbEndpoints[i - 1])) {
      invalid("The gradient of {} is ignored: stop {} is at position {}, before the previous one ({}), positions must not decrease.", setter, i + 1, position, std::get<3>(rgbEndpoints[i - 1]));
    }
    if (!inUnitRange(red) || !inUnitRange(green) || !inUnitRange(blue)) {
      invalid("The gradient of {} is ignored: stop {} has the colour ({}, {}, {}), components must be between 0 and 1.", setter, i + 1, red, green, blue);
    }
  }
  return valid;
}

//**************************************************************************************************
/**
 * Default colours of the pad: a colour list or a gradient, one replaces the other.
 */
//**************************************************************************************************
void Plot::Pad::view_defaults_t::SetColors(const vector<color_t>& colorList)
{
  colorGradient = {};
  colors = colorList;
}
void Plot::Pad::view_defaults_t::SetGradient(const gradient_color_t& gradient)
{
  colors = nullopt;
  alpha = nullopt;
  colorGradient = gradient;
}
void Plot::Pad::view_defaults_t::Update(const view_defaults_t& other)
{
  if (other.scale) scale = other.scale;
  if (other.alpha) alpha = other.alpha;
  if (other.styles) styles = other.styles;
  if (other.colors) SetColors(*other.colors);
  if (other.colorGradient.rgbEndpoints) {
    // a gradient comes with its own alpha and number of colours; an alpha set on the pad after its gradient is kept
    SetGradient(other.colorGradient);
    alpha = other.alpha;
  }
}
void Plot::Pad::view_defaults_t::ReadColors(const ptree& tree, const string& key)
{
  read_from_tree(tree, colors, key);
  colorGradient.Read(tree, key + "_gradient_");
}
void Plot::Pad::view_defaults_t::PutColors(ptree& tree, const string& key) const
{
  put_in_tree(tree, colors, key);
  colorGradient.Put(tree, key + "_gradient_");
}
void Plot::Pad::gradient_color_t::Read(const ptree& tree, const string& prefix)
{
  read_from_tree(tree, rgbEndpoints, prefix + "endpoints");
  read_from_tree(tree, alpha, prefix + "alpha");
  read_from_tree(tree, nColors, prefix + "num_colors");
}
void Plot::Pad::gradient_color_t::Put(ptree& tree, const string& prefix) const
{
  put_in_tree(tree, rgbEndpoints, prefix + "endpoints");
  put_in_tree(tree, alpha, prefix + "alpha");
  put_in_tree(tree, nColors, prefix + "num_colors");
}

//**************************************************************************************************
/**
 * Sets the default marker, line, fill or all colours of the pad.
 */
//**************************************************************************************************
auto Plot::Pad::SetDefaultMarkerColors(const vector<color_t>& colors) -> decltype(*this)
{
  mMarkerDefaults.SetColors(colors);
  return *this;
}
auto Plot::Pad::SetDefaultMarkerColors(const vector<tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, optional<float_t> alpha, optional<int32_t> nColors) -> decltype(*this)
{
  return SetDefaultGradientOf({&mMarkerDefaults}, {rgbEndpoints, alpha, nColors}, "SetDefaultMarkerColors");
}
auto Plot::Pad::SetDefaultMarkerColors(const vector<pair<color_t, float_t>>& gradient, optional<float_t> alpha, optional<int32_t> nColors) -> decltype(*this)
{
  return SetDefaultMarkerColors(GradientEndpoints(gradient), alpha, nColors);
}
auto Plot::Pad::SetDefaultLineColors(const vector<color_t>& colors) -> decltype(*this)
{
  mLineDefaults.SetColors(colors);
  return *this;
}
auto Plot::Pad::SetDefaultLineColors(const vector<tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, optional<float_t> alpha, optional<int32_t> nColors) -> decltype(*this)
{
  return SetDefaultGradientOf({&mLineDefaults}, {rgbEndpoints, alpha, nColors}, "SetDefaultLineColors");
}
auto Plot::Pad::SetDefaultLineColors(const vector<pair<color_t, float_t>>& gradient, optional<float_t> alpha, optional<int32_t> nColors) -> decltype(*this)
{
  return SetDefaultLineColors(GradientEndpoints(gradient), alpha, nColors);
}
auto Plot::Pad::SetDefaultFillColors(const vector<color_t>& colors) -> decltype(*this)
{
  mFillDefaults.SetColors(colors);
  return *this;
}
auto Plot::Pad::SetDefaultFillColors(const vector<tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, optional<float_t> alpha, optional<int32_t> nColors) -> decltype(*this)
{
  return SetDefaultGradientOf({&mFillDefaults}, {rgbEndpoints, alpha, nColors}, "SetDefaultFillColors");
}
auto Plot::Pad::SetDefaultFillColors(const vector<pair<color_t, float_t>>& gradient, optional<float_t> alpha, optional<int32_t> nColors) -> decltype(*this)
{
  return SetDefaultFillColors(GradientEndpoints(gradient), alpha, nColors);
}
auto Plot::Pad::SetDefaultColors(const vector<color_t>& colors) -> decltype(*this)
{
  for (auto* defaults : {&mMarkerDefaults, &mLineDefaults, &mFillDefaults})
    defaults->SetColors(colors);
  return *this;
}
auto Plot::Pad::SetDefaultColors(const vector<tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, optional<float_t> alpha, optional<int32_t> nColors) -> decltype(*this)
{
  return SetDefaultGradientOf({&mMarkerDefaults, &mLineDefaults, &mFillDefaults}, {rgbEndpoints, alpha, nColors}, "SetDefaultColors");
}
auto Plot::Pad::SetDefaultColors(const vector<pair<color_t, float_t>>& gradient, optional<float_t> alpha, optional<int32_t> nColors) -> decltype(*this)
{
  return SetDefaultColors(GradientEndpoints(gradient), alpha, nColors);
}
auto Plot::Pad::SetDefaultGradientOf(std::initializer_list<view_defaults_t*> defaults, const gradient_color_t& gradient, const string& setter) -> decltype(*this)
{
  if (gradient.alpha && !Plot::CheckAlpha(*gradient.alpha, "alpha of " + setter)) return *this;
  if (!CheckGradient(*gradient.rgbEndpoints, gradient.nColors, setter)) return *this;
  for (auto* viewDefaults : defaults)
    viewDefaults->SetGradient(gradient);
  return *this;
}

//**************************************************************************************************
/**
 * Sets the default marker styles of the pad.
 */
//**************************************************************************************************
auto Plot::Pad::SetDefaultMarkerStyles(const vector<int16_t>& styles) -> decltype(*this)
{
  bool valid = true;
  for (int16_t style : styles) {
    valid = CheckMarkerStyle(style, "default marker style") && valid;
  }
  if (!valid) return *this;
  mMarkerDefaults.styles = styles;
  return *this;
}

//**************************************************************************************************
/**
 * Sets the default line styles of the pad.
 */
//**************************************************************************************************
auto Plot::Pad::SetDefaultLineStyles(const vector<int16_t>& styles) -> decltype(*this)
{
  mLineDefaults.styles = styles;
  return *this;
}

//**************************************************************************************************
/**
 * Sets the default fill styles of the pad.
 */
//**************************************************************************************************
auto Plot::Pad::SetDefaultFillStyles(const vector<int16_t>& styles) -> decltype(*this)
{
  mFillDefaults.styles = styles;
  return *this;
}

//**************************************************************************************************
/**
 * Sets the default box range of candle plots.
 */
//**************************************************************************************************
auto Plot::Pad::SetDefaultCandleBoxRange(float_t range) -> decltype(*this)
{
  if (CheckFraction(range, "candle box range")) mCandleOptionDefaults.boxRange = range;
  return *this;
}

//**************************************************************************************************
/**
 * Sets the default whisker range of candle plots.
 */
//**************************************************************************************************
auto Plot::Pad::SetDefaultCandleWhiskerRange(float_t range) -> decltype(*this)
{
  if (CheckFraction(range, "candle whisker range")) mCandleOptionDefaults.whiskerRange = range;
  return *this;
}

//**************************************************************************************************
/**
 * Coordinate system of the legends, texts, statistics boxes and images that set none (default: frame_coordinates).
 */
//**************************************************************************************************
auto Plot::Pad::SetDefaultBoxCoordinates(coordinates_t coordinates) -> decltype(*this)
{
  mBoxCoordinates = coordinates;
  return *this;
}

//**************************************************************************************************
/**
 * Coordinate system of the shapes that set none (default: user_coordinates).
 */
//**************************************************************************************************
auto Plot::Pad::SetDefaultShapeCoordinates(coordinates_t coordinates) -> decltype(*this)
{
  mShapeCoordinates = coordinates;
  return *this;
}

//**************************************************************************************************
/**
 * Makes the pad transparent.
 */
//**************************************************************************************************
auto Plot::Pad::SetTransparent() -> decltype(*this)
{
  mFill.style = 0;
  return *this;
}

//**************************************************************************************************
/**
 * Sets the fill of the frame.
 */
//**************************************************************************************************
auto Plot::Pad::SetFrameFill(int16_t style, color_t color, float_t alpha) -> decltype(*this)
{
  mFrameFill.SetFill(style, color, alpha, "frame fill");
  return *this;
}

auto Plot::Pad::SetFrameFillColor(color_t color) -> decltype(*this)
{
  mFrameFill.color = color;
  return *this;
}

auto Plot::Pad::SetFrameFillStyle(int16_t style) -> decltype(*this)
{
  mFrameFill.style = style;
  return *this;
}

auto Plot::Pad::SetFrameFillAlpha(float_t alpha) -> decltype(*this)
{
  mFrameFill.SetAlpha(alpha, "frame fill");
  return *this;
}

//**************************************************************************************************
/**
 * Sets the border of the frame.
 */
//**************************************************************************************************
auto Plot::Pad::SetFrameBorder(int16_t style, float_t width, color_t color, float_t alpha) -> decltype(*this)
{
  mFrameBorder.SetLine(style, width, color, alpha, "frame border");
  return *this;
}

auto Plot::Pad::SetFrameBorderColor(color_t color) -> decltype(*this)
{
  mFrameBorder.color = color;
  return *this;
}

auto Plot::Pad::SetFrameBorderAlpha(float_t alpha) -> decltype(*this)
{
  mFrameBorder.SetAlpha(alpha, "frame border");
  return *this;
}

auto Plot::Pad::SetFrameBorderStyle(int16_t style) -> decltype(*this)
{
  mFrameBorder.style = style;
  return *this;
}

auto Plot::Pad::SetFrameBorderWidth(float_t width) -> decltype(*this)
{
  mFrameBorder.SetWidth(width, "frame border");
  return *this;
}

//**************************************************************************************************
/**
 * Makes the frame transparent.
 */
//**************************************************************************************************
auto Plot::Pad::SetFrameTransparent() -> decltype(*this)
{
  mFrameFill.style = 0;
  mFrameFill.color = 0;
  return *this;
}

//**************************************************************************************************
/**
 * Sets colour palette for 2d plots.
 * This is a selection of available palettes:
 * - Standard: kBird, 1 (ROOT5 default), kDarkRainBow, kTemperatureMap, kLightTemperature, kRainBow
 * - Gray: kGreyScale, kGreyYellow, kPearl, kPigeon
 * - Green: kAvocado, kBlueGreenYellow, kAlpine, kGistEarth, kViridis
 * - RedBlue: kThermometer, kCandy, kBlackBody, kCherry, kRedBlue
 * - RedGreen: kRose, kWaterMelon
 * - Blue: kLake, kAtlantic
 * - BlueYellow: kBlueYellow, kStarryNight
 * - Brown: kCoffee, kFall, kSandyTerrain, kCopper
 * - Purple: kFuchsia
 * - Intense: kGreenPink, kOcean, kDarkBodyRadiator, kInvertedDarkBodyRadiator, kSunset,
 * kVisibleSpectrum
 */
//**************************************************************************************************
auto Plot::Pad::SetPalette(int32_t palette, optional<float_t> alpha) -> decltype(*this)
{
  if (alpha && !Plot::CheckAlpha(*alpha, "alpha of SetPalette")) return *this;
  if (palette > kCividis) {  // up to 0: ROOT's default palette, 1 to 50: of so many colours
    logger::warning("The palette ({}) is ignored: it is not a ROOT palette (the last one is kCividis, {}).", palette, static_cast<int>(kCividis));
    return *this;
  }
  mPalette.index = palette;
  mPalette.colorGradient = {{}, alpha, {}};  // a ROOT palette keeps only the alpha of the gradient settings
  return *this;
}
auto Plot::Pad::SetPalette(const vector<tuple<float_t, float_t, float_t, float_t>>& rgbEndpoints, optional<float_t> alpha, optional<int32_t> nColors) -> decltype(*this)
{
  if (alpha && !Plot::CheckAlpha(*alpha, "alpha of SetPalette")) return *this;
  if (!CheckGradient(rgbEndpoints, nColors, "SetPalette")) return *this;
  mPalette.index = {};
  mPalette.colorGradient = {rgbEndpoints, alpha, nColors};
  return *this;
}
auto Plot::Pad::SetPalette(const vector<pair<color_t, float_t>>& gradient, optional<float_t> alpha, optional<int32_t> nColors) -> decltype(*this)
{
  return SetPalette(GradientEndpoints(gradient), alpha, nColors);
}

//**************************************************************************************************
/**
 * Sets position of pad within plot. The variables are given in fractions of plot width resp. height (between 0 and 1).
 * The lower left corner is defined by (xlow, ylow) and the upper right corner by (xup, yup).
 */
//**************************************************************************************************
auto Plot::Pad::SetPosition(double_t xlow, double_t ylow, double_t xup, double_t yup) -> decltype(*this)
{
  bool valid = CheckFraction(xlow, "pad position xlow");
  valid = CheckFraction(ylow, "pad position ylow") && valid;
  valid = CheckFraction(xup, "pad position xup") && valid;
  valid = CheckFraction(yup, "pad position yup") && valid;
  if (valid && (xlow >= xup || ylow >= yup)) {
    logger::warning("The pad position ({}, {}) to ({}, {}) is ignored: the lower left corner must be below and left of the upper right one.", xlow, ylow, xup, yup);
    valid = false;
  }
  if (!valid) return *this;
  mPosition.xlow = xlow;
  mPosition.ylow = ylow;
  mPosition.xup = xup;
  mPosition.yup = yup;
  return *this;
}

//**************************************************************************************************
/**
 * Sets the margins of the pad.
 */
//**************************************************************************************************
auto Plot::Pad::SetMargins(float_t top, float_t bottom, float_t left, float_t right) -> decltype(*this)
{
  bool valid = CheckFraction(top, "top margin");
  valid = CheckFraction(bottom, "bottom margin") && valid;
  valid = CheckFraction(left, "left margin") && valid;
  valid = CheckFraction(right, "right margin") && valid;
  if (!valid) return *this;
  if (top + bottom >= 1.f || left + right >= 1.f) {
    logger::warning("The margins (top {}, bottom {}, left {}, right {}) are ignored: they leave no room for the frame.", top, bottom, left, right);
    return *this;
  }
  mMargins.top = top;
  mMargins.bottom = bottom;
  mMargins.left = left;
  mMargins.right = right;
  return *this;
}
auto Plot::Pad::SetTopMargin(float_t top) -> decltype(*this)
{
  if (CheckFraction(top, "top margin")) mMargins.top = top;
  return *this;
}
auto Plot::Pad::SetBottomMargin(float_t bottom) -> decltype(*this)
{
  if (CheckFraction(bottom, "bottom margin")) mMargins.bottom = bottom;
  return *this;
}
auto Plot::Pad::SetLeftMargin(float_t left) -> decltype(*this)
{
  if (CheckFraction(left, "left margin")) mMargins.left = left;
  return *this;
}
auto Plot::Pad::SetRightMargin(float_t right) -> decltype(*this)
{
  if (CheckFraction(right, "right margin")) mMargins.right = right;
  return *this;
}

//**************************************************************************************************
/**
 * Sets the viewing angles of 3d drawings.
 */
//**************************************************************************************************
auto Plot::Pad::SetView(double_t theta, double_t phi) -> decltype(*this)
{
  bool valid = CheckFinite(theta, "view angle theta");
  valid = CheckFinite(phi, "view angle phi") && valid;
  if (!valid) return *this;
  mView.theta = theta;
  mView.phi = phi;
  return *this;
}

//**************************************************************************************************
/**
 * Constructor from property tree.
 */
//**************************************************************************************************
Plot::Pad::Pad(const ptree& padTree)
{
  read_from_tree(padTree, mPosition.xlow, "position_xlow");
  read_from_tree(padTree, mPosition.ylow, "position_ylow");
  read_from_tree(padTree, mPosition.xup, "position_xup");
  read_from_tree(padTree, mPosition.yup, "position_yup");
  ReadValid(padTree, mMargins.top, "margins_top", CheckFraction);
  ReadValid(padTree, mMargins.bottom, "margins_bottom", CheckFraction);
  ReadValid(padTree, mMargins.left, "margins_left", CheckFraction);
  ReadValid(padTree, mMargins.right, "margins_right", CheckFraction);
  ReadValid(padTree, mView.theta, "view_theta", CheckFinite);
  ReadValid(padTree, mView.phi, "view_phi", CheckFinite);
  read_from_tree(padTree, mPalette.index, "palette_index");
  mPalette.colorGradient.Read(padTree, "palette_colors_gradient_");
  ReadFill(padTree);
  ReadLayout(padTree, mFrameFill, "frame_fill_", "style");
  ReadLayout(padTree, mFrameBorder, "frame_border_", "style", "width");
  ReadLayout(padTree, mText, "text_", "font", "size");
  ReadValid(padTree, mMarkerDefaults.alpha, "default_marker_alpha", CheckAlpha);
  ReadValid(padTree, mMarkerDefaults.scale, "default_marker_size", CheckNotNegative);
  read_from_tree(padTree, mMarkerDefaults.styles, "default_marker_styles");
  if (auto& styles = mMarkerDefaults.styles) {
    const bool valid = std::all_of(styles->begin(), styles->end(), [](int16_t style) { return CheckMarkerStyle(style, "default_marker_styles"); });
    if (!valid) styles.reset();
  }
  mMarkerDefaults.ReadColors(padTree, "default_marker_colors");
  ReadValid(padTree, mLineDefaults.alpha, "default_line_alpha", CheckAlpha);
  ReadWidthFromTree(padTree, mLineDefaults.scale, "default_line_width");
  read_from_tree(padTree, mLineDefaults.styles, "default_line_styles");
  mLineDefaults.ReadColors(padTree, "default_line_colors");
  ReadValid(padTree, mFillDefaults.alpha, "default_fill_alpha", CheckAlpha);
  read_from_tree(padTree, mFillDefaults.styles, "default_fill_styles");
  mFillDefaults.ReadColors(padTree, "default_fill_colors");
  read_from_tree(padTree, mCandleOptionDefaults.boxRange, "default_candle_option_box_range");
  read_from_tree(padTree, mCandleOptionDefaults.whiskerRange, "default_candle_option_whisker_range");
  ReadNamed(padTree, mBoxCoordinates, "default_box_coordinates");
  ReadNamed(padTree, mShapeCoordinates, "default_shape_coordinates");
  read_from_tree(padTree, mRedrawAxes, "redraw_axes");
  read_from_tree(padTree, mAcceptedHints, "accepted_hints");
  mIsEmptyCell = get_from_tree<bool>(padTree, "empty_cell").value_or(false);
  read_from_tree(padTree, mColorScaleOf, "color_scale_of");
  if (auto hiddenTree = padTree.get_child_optional("hidden_next_to")) {
    for (const auto& [key, pads] : *hiddenTree) {
      if (key != "x" && key != "y") logger::throw_invalid_argument("Bad key hidden_next_to.{}: x or y", key);
      mHiddenNextTo[static_cast<char>(std::toupper(key[0]))] = get_from_tree<vector<uint8_t>>(*hiddenTree, key).value_or(vector<uint8_t>{});
    }
  }
  mLayoutValues.Read(padTree);

  for (const auto& content : padTree) {
    // add data
    if (str_starts_with(content.first, "DATA_")) {
      const string type = content.second.get<string>("type", "");
      if (type == "data") {
        mData.push_back(std::make_shared<Data>(content.second));
      } else if (type == "ratio") {
        mData.push_back(std::make_shared<Ratio>(content.second));
      } else {
        logger::throw_invalid_argument("Bad value '{}' of {}.type: data or ratio", type, content.first);
      }
    }
    if (content.first == "REF_FUNC" || content.first == "FRAME") {
      if (const string type = content.second.get<string>("type", ""); type != "data") {
        logger::throw_invalid_argument("Bad value '{}' of {}.type: data", type, content.first);
      }
      (content.first == "FRAME" ? mFrame : mRefFunc) = std::make_shared<Data>(content.second);
    }

    // add boxes
    if (str_starts_with(content.first, "LEGEND_")) {
      mLegendBoxes.push_back(std::make_shared<LegendBox>(content.second));
    }
    if (str_starts_with(content.first, "TEXT_")) {
      mTextBoxes.push_back(std::make_shared<TextBox>(content.second));
    }
    if (str_starts_with(content.first, "SHAPE_")) {
      if (const string kind = content.second.get<string>("kind", ""); enum_from_name<Shape::kind_t>(kind)) {
        mShapes.push_back(std::make_shared<Shape>(content.second));
      } else {
        logger::throw_invalid_argument("Bad value '{}' of {}.kind: not a known shape kind", kind, content.first);
      }
    }
    if (str_starts_with(content.first, "IMAGE_")) {
      mImageBoxes.push_back(std::make_shared<ImageBox>(content.second));
    }
    // add axes
    if (str_starts_with(content.first, "AXIS_")) {
      const auto axis = get_from_tree<char>(content.second, "name");
      if (!axis) logger::throw_invalid_argument("{} has no name", content.first);
      mAxes[*axis] = Axis(content.second);
    }
  }
}

//**************************************************************************************************
/**
 * The values a PanelLayout sets for a pad, with their keys in plot files (another key under layout_values is not read: the loading names it).
 */
//**************************************************************************************************
const std::array<pair<const char*, Plot::Pad::layout_values_t::value_t>, 6>& Plot::Pad::layout_values_t::Keys()
{
  static const std::array<pair<const char*, value_t>, 6> keys{{{"title_size", &layout_values_t::titleSize},
                                                               {"title_offset_x", &layout_values_t::titleOffsetX},
                                                               {"title_offset_y", &layout_values_t::titleOffsetY},
                                                               {"title_offset_z", &layout_values_t::titleOffsetZ},
                                                               {"color_scale_offset", &layout_values_t::colorScaleOffset},
                                                               {"color_scale_width", &layout_values_t::colorScaleWidth}}};
  return keys;
}
Plot::Pad::layout_values_t::value_t Plot::Pad::layout_values_t::TitleOffset(char axis)
{
  if (axis == 'X') return &layout_values_t::titleOffsetX;
  if (axis == 'Y') return &layout_values_t::titleOffsetY;
  if (axis == 'Z') return &layout_values_t::titleOffsetZ;
  return nullptr;
}
void Plot::Pad::layout_values_t::Update(const layout_values_t& other)
{
  for (const auto& [key, value] : Keys()) {
    if (other.*value) this->*value = other.*value;
  }
}
void Plot::Pad::layout_values_t::Read(const ptree& padTree)
{
  for (const auto& [key, value] : Keys()) {
    read_from_tree(padTree, this->*value, string("layout_values.") + key);
  }
}
void Plot::Pad::layout_values_t::Put(ptree& padTree) const
{
  for (const auto& [key, value] : Keys()) {
    put_in_tree(padTree, this->*value, string("layout_values.") + key);
  }
}

//**************************************************************************************************
/**
 * Converts the pad to a property tree.
 */
//**************************************************************************************************
ptree Plot::Pad::GetPropertyTree() const
{
  // convert properties of plot to ptree
  ptree padTree;
  put_in_tree(padTree, mPosition.xlow, "position_xlow");
  put_in_tree(padTree, mPosition.ylow, "position_ylow");
  put_in_tree(padTree, mPosition.xup, "position_xup");
  put_in_tree(padTree, mPosition.yup, "position_yup");
  put_in_tree(padTree, mMargins.top, "margins_top");
  put_in_tree(padTree, mMargins.bottom, "margins_bottom");
  put_in_tree(padTree, mMargins.left, "margins_left");
  put_in_tree(padTree, mMargins.right, "margins_right");
  put_in_tree(padTree, mView.theta, "view_theta");
  put_in_tree(padTree, mView.phi, "view_phi");
  put_in_tree(padTree, mPalette.index, "palette_index");
  mPalette.colorGradient.Put(padTree, "palette_colors_gradient_");
  PutFill(padTree);
  PutLayout(padTree, mFrameFill, "frame_fill_", "style");
  PutLayout(padTree, mFrameBorder, "frame_border_", "style", "width");
  PutLayout(padTree, mText, "text_", "font", "size");
  put_in_tree(padTree, mMarkerDefaults.alpha, "default_marker_alpha");
  put_in_tree(padTree, mMarkerDefaults.scale, "default_marker_size");
  put_in_tree(padTree, mMarkerDefaults.styles, "default_marker_styles");
  mMarkerDefaults.PutColors(padTree, "default_marker_colors");
  put_in_tree(padTree, mLineDefaults.alpha, "default_line_alpha");
  put_in_tree(padTree, mLineDefaults.scale, "default_line_width");
  put_in_tree(padTree, mLineDefaults.styles, "default_line_styles");
  mLineDefaults.PutColors(padTree, "default_line_colors");
  put_in_tree(padTree, mFillDefaults.alpha, "default_fill_alpha");
  put_in_tree(padTree, mFillDefaults.styles, "default_fill_styles");
  mFillDefaults.PutColors(padTree, "default_fill_colors");
  put_in_tree(padTree, mCandleOptionDefaults.boxRange, "default_candle_option_box_range");
  put_in_tree(padTree, mCandleOptionDefaults.whiskerRange, "default_candle_option_whisker_range");
  PutNamed(padTree, mBoxCoordinates, "default_box_coordinates");
  PutNamed(padTree, mShapeCoordinates, "default_shape_coordinates");
  put_in_tree(padTree, mRedrawAxes, "redraw_axes");
  put_in_tree(padTree, mAcceptedHints, "accepted_hints");
  if (mIsEmptyCell) padTree.put("empty_cell", true);
  put_in_tree(padTree, mColorScaleOf, "color_scale_of");
  for (const auto& [axisLabel, pads] : mHiddenNextTo) {
    put_in_tree(padTree, optional(pads), string("hidden_next_to.") + static_cast<char>(std::tolower(axisLabel)));
  }
  mLayoutValues.Put(padTree);

  // the children of a kind under their numbers, from 1
  auto putNumbered = [&padTree](const string& prefix, const auto& children) {
    int32_t childID = 1;
    for (const auto& child : children) {
      padTree.put_child(prefix + std::to_string(childID), child->GetPropertyTree());
      ++childID;
    }
  };
  putNumbered("DATA_", mData);
  if (mRefFunc) {
    padTree.put_child("REF_FUNC", mRefFunc->GetPropertyTree());
  }
  if (mFrame) {
    padTree.put_child("FRAME", mFrame->GetPropertyTree());
  }

  putNumbered("LEGEND_", mLegendBoxes);
  putNumbered("TEXT_", mTextBoxes);
  putNumbered("SHAPE_", mShapes);
  putNumbered("IMAGE_", mImageBoxes);

  for (const auto& axis : {'X', 'Y', 'Z', 'C'}) {
    if (mAxes.find(axis) != mAxes.end()) {
      auto axisTree = mAxes.at(axis).GetPropertyTree();
      axisTree.put("name", axis);  // that of its place: an axis assigned from another one (pad['Y'] = pad['X']) holds the name of that one
      padTree.put_child(string("AXIS_") + axis, axisTree);
    }
  }

  return padTree;
}

// the reference function and the frame are handed out by reference (also to Python): a reference kept stays valid
void Plot::Pad::ReplaceData(std::shared_ptr<Data>& slot, const Data& data)
{
  if (slot) {
    *slot = data;
  } else {
    slot = std::make_shared<Data>(data);
  }
}

//**************************************************************************************************
/**
 * Applies all settings of a pad on top of this pad.
 */
//**************************************************************************************************
void Plot::Pad::operator+=(const Pad& pad)
{
  if (this == &pad) logger::throw_invalid_argument("Cannot add a pad to itself.");
  // the position is one setting (SetPosition sets all four): a pad placed by the added plot is placed entirely by it, never with
  // corners from both (a plots file with only some of them would otherwise mix them); margins are merged one by one, since a plot
  // may change a single margin of its base plot (SetLeftMargin)
  if (pad.mPosition.xlow || pad.mPosition.ylow || pad.mPosition.xup || pad.mPosition.yup) mPosition = pad.mPosition;
  if (pad.mMargins.top) mMargins.top = pad.mMargins.top;
  if (pad.mMargins.bottom) mMargins.bottom = pad.mMargins.bottom;
  if (pad.mMargins.left) mMargins.left = pad.mMargins.left;
  if (pad.mMargins.right) mMargins.right = pad.mMargins.right;
  if (pad.mView.theta) mView.theta = pad.mView.theta;
  if (pad.mView.phi) mView.phi = pad.mView.phi;
  mFill.Update(pad.mFill);
  mFrameFill.Update(pad.mFrameFill);
  mFrameBorder.Update(pad.mFrameBorder);
  mText.Update(pad.mText);
  mMarkerDefaults.Update(pad.mMarkerDefaults);
  mLineDefaults.Update(pad.mLineDefaults);
  mFillDefaults.Update(pad.mFillDefaults);
  if (pad.mCandleOptionDefaults.boxRange) mCandleOptionDefaults.boxRange = pad.mCandleOptionDefaults.boxRange;
  if (pad.mCandleOptionDefaults.whiskerRange) mCandleOptionDefaults.whiskerRange = pad.mCandleOptionDefaults.whiskerRange;
  if (pad.mBoxCoordinates) mBoxCoordinates = pad.mBoxCoordinates;
  if (pad.mShapeCoordinates) mShapeCoordinates = pad.mShapeCoordinates;

  if (pad.mPalette.colorGradient.rgbEndpoints) {
    mPalette.colorGradient = pad.mPalette.colorGradient;  // a gradient comes with its own alpha and number of colours
    mPalette.index = nullopt;
  }
  if (pad.mPalette.index) {
    mPalette.index = pad.mPalette.index;
    mPalette.colorGradient = {{}, pad.mPalette.colorGradient.alpha, {}};
  }
  if (pad.mRedrawAxes) mRedrawAxes = pad.mRedrawAxes;
  for (const string& id : pad.mAcceptedHints.value_or(vector<string>{})) {  // a base plot's accepted hints stay accepted
    AcceptHint(id);
  }
  if (pad.mIsEmptyCell) mIsEmptyCell = true;
  if (pad.mColorScaleOf) mColorScaleOf = pad.mColorScaleOf;
  for (const auto& [axisLabel, pads] : pad.mHiddenNextTo) {
    mHiddenNextTo[axisLabel] = pads;
  }
  mLayoutValues.Update(pad.mLayoutValues);
  if (pad.mRefFunc) ReplaceData(mRefFunc, *pad.mRefFunc);
  if (pad.mFrame) ReplaceData(mFrame, *pad.mFrame);
  for (auto& [axisLabel, axis] : pad.mAxes) {
    mAxes[axisLabel] += axis;  // default initialized in case this axis was not yet defined
  }
  size_t legendOffset = mLegendBoxes.size();
  const auto dataOffset = static_cast<uint16_t>(mData.size());  // the data of this pad come first: the added pad's rows refer to its own data
  for (const auto& legendBox : pad.mLegendBoxes) {
    mLegendBoxes.push_back(std::make_shared<LegendBox>(*legendBox));
    mLegendBoxes.back()->ShiftDataIDs(dataOffset);
  }
  for (const auto& textBox : pad.mTextBoxes) {
    mTextBoxes.push_back(std::make_shared<TextBox>(*textBox));
    mTextBoxes.back()->ShiftDataIDs(dataOffset);
  }
  for (const auto& shape : pad.mShapes) {
    mShapes.push_back(std::make_shared<Shape>(*shape));
  }
  for (const auto& imageBox : pad.mImageBoxes) {
    mImageBoxes.push_back(std::make_shared<ImageBox>(*imageBox));
  }
  for (const auto& data : pad.mData) {
    auto clonedData = data->Clone();
    // the legend of the data refers to the boxes of the added pad, also the implicit legend 1; without boxes there it is the first one of this pad
    if (clonedData && (clonedData->GetLegendID() || !pad.mLegendBoxes.empty())) {
      size_t shiftedLegendID = clonedData->GetLegendID().value_or(1u) + legendOffset;
      if (shiftedLegendID > std::numeric_limits<uint8_t>::max()) {
        logger::throw_out_of_range("Too many legend boxes to merge into a single pad (legend ID {} would exceed the maximum of {}).", shiftedLegendID, std::numeric_limits<uint8_t>::max());
      }
      clonedData->SetLegend(static_cast<uint8_t>(shiftedLegendID));
    }
    if (clonedData && clonedData->mLegend.entry) {
      clonedData->mLegend.entry->ShiftPosition(dataOffset);
      clonedData->mLegend.entry->ShiftSymbolOf(dataOffset);
    }
    mData.push_back(clonedData);
  }
}

//**************************************************************************************************
/**
 * The axis of the pad with this name.
 */
//**************************************************************************************************
Plot::Pad::Axis& Plot::Pad::operator[](const char axis)
{
  return GetAxis(axis);
}
//**************************************************************************************************
/**
 * The data of the pad with this number.
 */
//**************************************************************************************************
Plot::Pad::Data& Plot::Pad::operator()(uint16_t dataID)
{
  return GetData(dataID);
}
//**************************************************************************************************
/**
 * The axis of the pad with this name.
 */
//**************************************************************************************************
Plot::Pad::Axis& Plot::Pad::GetAxis(const char axis)
{
  const vector<char> allowedAxes = {'X', 'Y', 'Z', 'C'};
  if (std::find(allowedAxes.begin(), allowedAxes.end(), axis) == allowedAxes.end()) {
    logger::throw_invalid_argument("Axis '{}' does not exist: use 'X', 'Y', 'Z' or 'C' (the content of a 3d histogram).", axis);
  }
  Axis& padAxis = mAxes[axis];
  padAxis.mName = axis;  // also of an axis assigned from another one
  return padAxis;
}

void Plot::Pad::CheckChildID(size_t childID, size_t nChildren, const char* kind, const char* kindPlural)
{
  if (childID < 1 || childID > nChildren) {
    logger::throw_out_of_range("{} with ID {} is not defined: only {} already added to the pad can be accessed.", kind, childID, kindPlural);
  }
}

//**************************************************************************************************
/**
 * The data of the pad with this number.
 */
//**************************************************************************************************
Plot::Pad::Data& Plot::Pad::GetData(uint16_t dataID)
{
  CheckChildID(dataID, mData.size(), "Data", "data");
  // modifiers of a ratio reached again act on the ratio itself, as when it was added (C++ reaches it as Data, whose modifiers are not virtual)
  if (auto* ratio = dynamic_cast<Ratio*>(mData[dataID - 1].get())) ratio->mModMode = Ratio::modified_t::result;
  return *mData[dataID - 1];
}

//**************************************************************************************************
/**
 * The legend of the pad with this number.
 */
//**************************************************************************************************
Plot::Pad::LegendBox& Plot::Pad::GetLegend(uint8_t legendID)
{
  CheckChildID(legendID, mLegendBoxes.size(), "Legend", "legends");
  return *mLegendBoxes[legendID - 1];
}

//**************************************************************************************************
/**
 * The text box or shape of the pad with this number.
 */
//**************************************************************************************************
Plot::Pad::TextBox& Plot::Pad::GetText(uint8_t textID)
{
  CheckChildID(textID, mTextBoxes.size(), "Text", "texts");
  return *mTextBoxes[textID - 1];
}
Plot::Pad::Shape& Plot::Pad::GetShape(uint8_t shapeID)
{
  CheckChildID(shapeID, mShapes.size(), "Shape", "shapes");
  return *mShapes[shapeID - 1];
}

//**************************************************************************************************
/**
 * The image of the pad with this number.
 */
//**************************************************************************************************
Plot::Pad::ImageBox& Plot::Pad::GetImage(uint8_t imageID)
{
  CheckChildID(imageID, mImageBoxes.size(), "Image", "images");
  return *mImageBoxes[imageID - 1];
}

//**************************************************************************************************
/**
 * Adds data to the pad.
 */
//**************************************************************************************************
Plot::Pad::Data& Plot::Pad::AddData(const string& name, const string& dataSource, const optional<string>& label)
{
  return AddData(Data(name, dataSource, nullopt), label);
}

Plot::Pad::Data& Plot::Pad::AddData(const Data& data, const optional<string>& label)
{
  if (data.IsRatio()) {
    logger::throw_invalid_argument("Cannot add ratio {} via AddData, use AddRatio instead.", data.mName);
  }
  if (data.mName.empty() || data.mDataSource.empty()) {
    logger::throw_invalid_argument("Data needs a name and a data source to be added (name: '{}', data source: '{}').", data.mName, data.mDataSource);
  }
  mData.push_back(std::make_shared<Data>(data));
  auto& added = *mData.back();
  if (label) added.mLegend.label = label;
  return added;
}

//**************************************************************************************************
/**
 * Adds a function given by its formula to the pad.
 */
//**************************************************************************************************
Plot::Pad::Data& Plot::Pad::AddFunction(const string& function, const optional<string>& label)
{
  if (is_blank(function)) logger::throw_invalid_argument("Empty function expression.");
  mData.push_back(std::make_shared<Data>(function, kUserFunctions, label));
  return *mData.back();
}

//**************************************************************************************************
/**
 * Adds points given by their coordinates to the pad.
 */
//**************************************************************************************************
Plot::Pad::Data& Plot::Pad::AddPoints(const vector<double_t>& x, const vector<double_t>& y, const optional<string>& label)
{
  size_t nPoints = x.size();
  if (!nPoints || x.size() != y.size()) {
    logger::throw_invalid_argument("AddPoints needs as many y values as x values, at least one (got {} and {}).", x.size(), y.size());
  }
  string xStr;
  string yStr;
  for (size_t i = 0; i < nPoints; ++i) {
    xStr += number_to_string(x[i]) + ((i == nPoints - 1) ? "" : ",");
    yStr += number_to_string(y[i]) + ((i == nPoints - 1) ? "" : ",");
  }
  mData.push_back(std::make_shared<Data>(xStr + ";" + yStr, kUserGraphs, label));
  return *mData.back();
}
Plot::Pad::Data& Plot::Pad::AddPoints(const vector<pair<double_t, double_t>>& positions, const optional<string>& label)
{
  vector<double_t> x;
  vector<double_t> y;
  for (auto [xi, yi] : positions) {
    x.push_back(xi);
    y.push_back(yi);
  }
  return AddPoints(x, y, label);
}

//**************************************************************************************************
/**
 * Adds shapes (not data) to the pad.
 */
//**************************************************************************************************
Plot::Pad::Shape& Plot::Pad::AddShape(const Shape& shape)
{
  mShapes.push_back(std::make_shared<Shape>(shape));
  return *mShapes.back();
}
Plot::Pad::Shape& Plot::Pad::AddLine(pair<double_t, double_t> pos1, pair<double_t, double_t> pos2)
{
  return AddShape(Shape(Shape::kind_t::line, {pos1.first, pos1.second, pos2.first, pos2.second}));
}
Plot::Pad::Shape& Plot::Pad::AddArrow(pair<double_t, double_t> pos1, pair<double_t, double_t> pos2)
{
  return AddShape(Shape(Shape::kind_t::arrow, {pos1.first, pos1.second, pos2.first, pos2.second}));
}
Plot::Pad::Shape& Plot::Pad::AddVerticalLine(double_t x)
{
  return AddShape(Shape(Shape::kind_t::vertical_line, {x}));
}
Plot::Pad::Shape& Plot::Pad::AddHorizontalLine(double_t y)
{
  return AddShape(Shape(Shape::kind_t::horizontal_line, {y}));
}
Plot::Pad::Shape& Plot::Pad::AddRegion(pair<double_t, double_t> pos1, pair<double_t, double_t> pos2)
{
  return AddShape(Shape(Shape::kind_t::region, {pos1.first, pos1.second, pos2.first, pos2.second}));
}
Plot::Pad::Shape& Plot::Pad::AddRegionX(double_t x1, double_t x2)
{
  return AddShape(Shape(Shape::kind_t::region_x, {x1, x2}));
}
Plot::Pad::Shape& Plot::Pad::AddRegionY(double_t y1, double_t y2)
{
  return AddShape(Shape(Shape::kind_t::region_y, {y1, y2}));
}
Plot::Pad::Shape& Plot::Pad::AddPolygon(const vector<pair<double_t, double_t>>& points)
{
  if (points.size() < 3) logger::warning("Polygon with {} points: it needs at least three, it will not be drawn.", points.size());
  vector<double_t> coordinates;
  for (const auto& [x, y] : points) {
    coordinates.push_back(x);
    coordinates.push_back(y);
  }
  return AddShape(Shape(Shape::kind_t::polygon, coordinates));
}
Plot::Pad::Shape& Plot::Pad::AddEllipse(pair<double_t, double_t> center, double_t radiusX, double_t radiusY)
{
  if (radiusX <= 0. || radiusY <= 0.) logger::warning("Ellipse with radii {} and {}: radii must be positive, it will not be drawn.", radiusX, radiusY);
  return AddShape(Shape(Shape::kind_t::ellipse, {center.first, center.second, radiusX, radiusY}));
}

//**************************************************************************************************
/**
 * Adds a ratio to the pad.
 */
//**************************************************************************************************
Plot::Pad::Ratio& Plot::Pad::AddRatio(const string& numeratorName, const string& numeratorDataSource, const string& denominatorName, const string& denominatorDataSource, const optional<string>& label)
{
  return AddRatio(Ratio(numeratorName, numeratorDataSource, denominatorName, denominatorDataSource, nullopt), label);
}

Plot::Pad::Ratio& Plot::Pad::AddRatio(const Data& numerator, const Data& denominator, const optional<string>& label)
{
  return AddRatio(Ratio(numerator, denominator), label);
}

Plot::Pad::Ratio& Plot::Pad::AddRatio(data_ref_t numeratorRef, data_ref_t denominatorRef, const optional<string>& label)
{
  return AddRatio(Ratio(numeratorRef, denominatorRef), label);
}

Plot::Pad::Ratio& Plot::Pad::AddRatio(data_ref_t numeratorRef, const Data& denominator, const optional<string>& label)
{
  return AddRatio(Ratio(numeratorRef, denominator), label);
}

Plot::Pad::Ratio& Plot::Pad::AddRatio(const Data& numerator, data_ref_t denominatorRef, const optional<string>& label)
{
  return AddRatio(Ratio(numerator, denominatorRef), label);
}

Plot::Pad::Ratio& Plot::Pad::AddRatio(const Ratio& ratio, const optional<string>& label)
{
  // a denominator without data source beside a reference takes that of the data the reference finds
  const bool numeratorGiven = ratio.mNumerRef || (!ratio.mName.empty() && !ratio.mDataSource.empty());
  const bool denominatorGiven = ratio.mDenomRef || (!ratio.mDenomName.empty() && (ratio.mNumerRef || !ratio.mDenomDataSource.empty()));
  if (!numeratorGiven || !denominatorGiven) {
    logger::throw_invalid_argument("A ratio needs names and data sources for numerator and denominator (numerator: '{}' from '{}', denominator: '{}' from '{}').",
                                   ratio.mName, ratio.mDataSource, ratio.mDenomName, ratio.mDenomDataSource);
  }
  mData.push_back(std::make_shared<Ratio>(ratio));
  auto& added = *std::dynamic_pointer_cast<Ratio>(mData.back());
  if (label) added.mLegend.label = label;
  added.mModMode = Ratio::modified_t::result;  // further modifiers act on the ratio, independent of the selection the ratio object ended with
  return added;
}

//**************************************************************************************************
/**
 * Sets the reference function. An empty one means none: it hides the reference function of the base plot or of pad 0.
 */
//**************************************************************************************************
Plot::Pad::Data& Plot::Pad::SetRefFunc(const string& refFunc)
{
  if (!refFunc.empty() && is_blank(refFunc)) logger::throw_invalid_argument("Empty function expression (SetRefFunc(\"\") means none).");
  ReplaceData(mRefFunc, Data(refFunc, kUserFunctions, nullopt));
  return *mRefFunc;
}

//**************************************************************************************************
/**
 * Sets the input that defines the axis frame of this pad without being drawn (e.g. for labelled bins or a given binning).
 */
//**************************************************************************************************
Plot::Pad::Data& Plot::Pad::SetFrame(const string& name, const string& dataSource)
{
  return SetFrame(Data(name, dataSource, nullopt));
}

Plot::Pad::Data& Plot::Pad::SetFrame(const Data& data)
{
  if (data.IsRatio()) {
    logger::throw_invalid_argument("A ratio ({}) cannot be the frame of a pad.", data.mName);
  }
  if (data.mName.empty() || data.mDataSource.empty()) {
    logger::throw_invalid_argument("The frame needs a name and a data source (name: '{}', data source: '{}').", data.mName, data.mDataSource);
  }
  ReplaceData(mFrame, data);
  mFrame->mLegend.label = nullopt;
  return *mFrame;
}

//**************************************************************************************************
/**
 * Adds a text box to the pad.
 */
//**************************************************************************************************
Plot::Pad::TextBox& Plot::Pad::AddText(double_t xPos, double_t yPos, const string& text)
{
  mTextBoxes.push_back(std::make_shared<TextBox>(xPos, yPos, text));
  return *mTextBoxes.back();
}
Plot::Pad::TextBox& Plot::Pad::AddText(double_t xPos, double_t yPos, const vector<string>& lines)
{
  mTextBoxes.push_back(std::make_shared<TextBox>(xPos, yPos, lines));
  return *mTextBoxes.back();
}
Plot::Pad::TextBox& Plot::Pad::AddText(double_t xPos, double_t yPos, std::initializer_list<string> lines)
{
  return AddText(xPos, yPos, vector<string>(lines));
}

//**************************************************************************************************
/**
 * Adds a text box to the pad, automatically placed.
 */
//**************************************************************************************************
Plot::Pad::TextBox& Plot::Pad::AddText(const string& text)
{
  mTextBoxes.push_back(std::make_shared<TextBox>(text));
  return *mTextBoxes.back();
}
Plot::Pad::TextBox& Plot::Pad::AddText(const vector<string>& lines)
{
  mTextBoxes.push_back(std::make_shared<TextBox>(lines));
  return *mTextBoxes.back();
}
Plot::Pad::TextBox& Plot::Pad::AddText(std::initializer_list<string> lines)
{
  return AddText(vector<string>(lines));
}

//**************************************************************************************************
/**
 * Adds text box to this pad and automatically finds a position for it (close to the given corner of the frame or the one where it fits best).
 */
//**************************************************************************************************
Plot::Pad::TextBox& Plot::Pad::AddText(box_placement_t placement, const string& text)
{
  return AddText(text).SetAutoPlacement(placement);
}
Plot::Pad::TextBox& Plot::Pad::AddText(box_placement_t placement, const vector<string>& lines)
{
  return AddText(lines).SetAutoPlacement(placement);
}
Plot::Pad::TextBox& Plot::Pad::AddText(box_placement_t placement, std::initializer_list<string> lines)
{
  return AddText(placement, vector<string>(lines));
}

//**************************************************************************************************
/**
 * Adds an image (e.g. a logo) to this pad, at the given upper left corner or automatically placed (close to the given corner of the frame).
 */
//**************************************************************************************************
Plot::Pad::ImageBox& Plot::Pad::AddImage(double_t xPos, double_t yPos, const string& path)
{
  mImageBoxes.push_back(std::make_shared<ImageBox>(xPos, yPos, path));
  return *mImageBoxes.back();
}
Plot::Pad::ImageBox& Plot::Pad::AddImage(const string& path)
{
  mImageBoxes.push_back(std::make_shared<ImageBox>(path));
  return *mImageBoxes.back();
}
Plot::Pad::ImageBox& Plot::Pad::AddImage(box_placement_t placement, const string& path)
{
  return AddImage(path).SetAutoPlacement(placement);
}

//**************************************************************************************************
/**
 * Adds a legend to the pad.
 */
//**************************************************************************************************
Plot::Pad::LegendBox& Plot::Pad::AddLegend(double_t xPos, double_t yPos, const optional<string>& title)
{
  mLegendBoxes.push_back(std::make_shared<LegendBox>(xPos, yPos, title));
  return *mLegendBoxes.back();
}

//**************************************************************************************************
/**
 * Adds a legend to the pad, automatically placed.
 */
//**************************************************************************************************
Plot::Pad::LegendBox& Plot::Pad::AddLegend(const optional<string>& title)
{
  if (title && enum_from_name<box_placement_t>(*title)) {
    logger::warning("The legend title '{}' is the name of a placement: write AddLegend({}), without quotes, for a legend placed there.", *title, *title);
  }
  mLegendBoxes.push_back(std::make_shared<LegendBox>(title));
  return *mLegendBoxes.back();
}

//**************************************************************************************************
/**
 * Adds legend box to this pad and automatically finds a position for it (close to the given corner of the frame or the one where it fits best).
 */
//**************************************************************************************************
Plot::Pad::LegendBox& Plot::Pad::AddLegend(box_placement_t placement, const optional<string>& title)
{
  return AddLegend(title).SetAutoPlacement(placement);
}

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
// IMPLEMENTATION class Data
//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------

//**************************************************************************************************
/**
 * Constructor of data by name, data source and legend label.
 */
//**************************************************************************************************
Plot::Pad::Data::Data(const string& name, const string& dataSource, const optional<string>& legendLabel)
  : Data()
{
  mLegend.label = legendLabel;
  mName = DataPath(name, dataSource);
  mDataSource = dataSource;  // can be restricted to a folder (dataSource:some/folder), which stays part of the data source
}

//**************************************************************************************************
/**
 * Uses the data as template: a copy with the given name and, if given, another data source.
 */
//**************************************************************************************************
auto Plot::Pad::Data::operator()(const string& name, const optional<string>& dataSource) const -> Data
{
  Data data = *this;
  // of a ratio: its numerator in full (selection and modifiers) with the ratio's look, not
  // what the ratio's own modifiers do to the result
  if (const auto* ratio = dynamic_cast<const Ratio*>(this)) {
    data.mModify = ratio->GetNumerModify();
  }
  if (dataSource) data.mDataSource = *dataSource;
  data.mName = DataPath(name, data.mDataSource);
  return data;
}

//**************************************************************************************************
/**
 * Constructor from property tree.
 */
//**************************************************************************************************
Plot::Pad::Data::Data(const ptree& dataTree) : Data()
{
  try {
    mName = dataTree.get<string>("name");
    mDataSource = dataTree.get<string>("data_source");
  } catch (const std::exception& e) {
    logger::throw_invalid_argument("Could not construct data from ptree: {}", e.what());
  }

  if (auto var = get_from_tree<bool>(dataTree, "defines_frame")) mDefinesFrame = *var;
  if (auto var = get_from_tree<bool>(dataTree, "keep_input_style")) mKeepInputStyle = *var;
  read_from_tree(dataTree, mLegend.label, "legend_label");
  read_from_tree(dataTree, mLegend.id, "legend_id");
  if (const auto entryTree = dataTree.get_child_optional("legend_entry")) {
    mLegend.entry = LegendEntry(*entryTree);
    CheckLegendEntry();
  }
  read_from_tree(dataTree, mDrawOption, "draw_option");
  ReadNamed(dataTree, mDrawOptionAlias, "draw_option_alias");
  read_from_tree(dataTree, mTextFormat, "text_format");
  read_from_tree(dataTree, mTextAngle, "text_angle");
  read_from_tree(dataTree, mShiftX, "shift_x");
  read_from_tree(dataTree, mStats.format, "stats_format");
  read_from_tree(dataTree, mStats.title, "stats_title");
  if (const auto statsBoxTree = dataTree.get_child_optional("stats_box")) mStats.box = std::make_shared<const StatsBox>(*statsBoxTree);
  ReadMarker(dataTree);
  ReadLine(dataTree);
  ReadFill(dataTree);
  ReadModify(dataTree, mModify);
  read_from_tree(dataTree, mRangeX.min, "range_x_min");
  read_from_tree(dataTree, mRangeX.max, "range_x_max");
  read_from_tree(dataTree, mRangeY.min, "range_y_min");
  read_from_tree(dataTree, mRangeY.max, "range_y_max");
  read_from_tree(dataTree, mContours, "contours");
  read_from_tree(dataTree, mNContours, "num_contours");
  read_from_tree(dataTree, mNpx, "npx");
  read_from_tree(dataTree, mNpy, "npy");

  ReadDataInfo(dataTree, mDataInfo, "data_");
  ReadProjInfo(dataTree, mProjInfo, "proj_");
}

//**************************************************************************************************
/**
 * Reads / writes the selection of tree or table data and the projection of histograms (key prefixes: data_ and proj_, for the denominator
 * of a ratio denom_data_ and denom_proj_).
 */
//**************************************************************************************************
void Plot::Pad::Data::ReadRowSelection(const ptree& tree, data_info_t& dataInfo, const string& prefix)
{
  read_from_tree(tree, dataInfo.filters, prefix + "filters");
  dataInfo.joins = ReadJoins(tree, prefix + "joins");
  if (const auto entryMax = get_from_tree<uint32_t>(tree, prefix + "entry_max")) {
    dataInfo.entries.Set(get_from_tree<uint32_t>(tree, prefix + "entry_min"), *entryMax);
  }
  read_from_tree(tree, dataInfo.definitions.keys, prefix + "definitions_keys");
  read_from_tree(tree, dataInfo.definitions.values, prefix + "definitions_values");
}
void Plot::Pad::Data::PutRowSelection(ptree& tree, const data_info_t& dataInfo, const string& prefix)
{
  put_in_tree(tree, dataInfo.filters, prefix + "filters");
  PutJoins(tree, dataInfo.joins, prefix + "joins");
  put_in_tree(tree, dataInfo.entries.min, prefix + "entry_min");
  put_in_tree(tree, dataInfo.entries.max, prefix + "entry_max");
  put_in_tree(tree, dataInfo.definitions.keys, prefix + "definitions_keys");
  put_in_tree(tree, dataInfo.definitions.values, prefix + "definitions_values");
}
void Plot::Pad::Data::ReadDataInfo(const ptree& tree, data_info_t& dataInfo, const string& prefix)
{
  optional<vector<string>> vars;
  read_from_tree(tree, vars, prefix + "vars");
  if (!vars) return;
  dataInfo = data_info_t();
  optional<vector<double_t>> binning;
  optional<vector<int32_t>> sizes;
  read_from_tree(tree, binning, prefix + "binning");
  read_from_tree(tree, sizes, prefix + "binning_sizes");
  if (binning && sizes) {
    if (sizes->size() != vars->size()) {
      logger::throw_invalid_argument("{}binning_sizes has {} entries, expected {} (one per {}vars entry).", prefix, sizes->size(), vars->size(), prefix);
    }
    auto lastPos = binning->begin();
    for (size_t i = 0; i < vars->size(); ++i) {
      if ((*sizes)[i] < 1) {
        logger::throw_invalid_argument("{}binning_sizes entry {} must be at least 1.", prefix, i);
      }
      if (std::distance(lastPos, binning->end()) < static_cast<std::ptrdiff_t>((*sizes)[i])) {
        logger::throw_invalid_argument("{}binning does not contain enough entries for {}binning_sizes.", prefix, prefix);
      }
      auto nextPos = lastPos + (*sizes)[i];
      vector<double_t> edges(lastPos, nextPos);
      lastPos = nextPos;
      int32_t nBins = static_cast<int32_t>(edges.back());
      edges.pop_back();
      dataInfo.dataDims.push_back({vars->at(i), nBins, edges});
    }
  }
  ReadRowSelection(tree, dataInfo, prefix);
  read_from_tree(tree, dataInfo.weight, prefix + "weight");
  read_from_tree(tree, dataInfo.isProfileNoScatter, prefix + "is_profile_no_scatter");
  read_from_tree(tree, dataInfo.isEfficiency, prefix + "is_efficiency");
}
void Plot::Pad::Data::PutDataInfo(ptree& tree, const data_info_t& dataInfo, const string& prefix)
{
  if (dataInfo.dataDims.empty()) return;
  vector<string> vars;
  vector<double_t> binning;
  vector<int32_t> sizes;
  for (const auto& dataDim : dataInfo.dataDims) {
    vars.push_back(dataDim.var);
    binning.insert(binning.end(), dataDim.edges.begin(), dataDim.edges.end());
    binning.push_back(static_cast<double_t>(dataDim.nBins));
    sizes.push_back(static_cast<int32_t>(dataDim.edges.size()) + 1);
  }
  put_in_tree(tree, optional<vector<string>>{vars}, prefix + "vars");
  put_in_tree(tree, optional<vector<double_t>>{binning}, prefix + "binning");
  put_in_tree(tree, optional<vector<int32_t>>{sizes}, prefix + "binning_sizes");
  PutRowSelection(tree, dataInfo, prefix);
  put_in_tree(tree, dataInfo.weight, prefix + "weight");
  put_in_tree(tree, dataInfo.isProfileNoScatter, prefix + "is_profile_no_scatter");
  put_in_tree(tree, dataInfo.isEfficiency, prefix + "is_efficiency");
}
void Plot::Pad::Data::ReadProjInfo(const ptree& tree, optional<proj_info_t>& projInfo, const string& prefix)
{
  optional<vector<uint8_t>> dims;
  optional<vector<tuple<uint8_t, double_t, double_t>>> ranges;
  optional<bool> isUserCoord;
  optional<bool> isProfile;
  optional<uint8_t> averagedAxis;
  read_from_tree(tree, dims, prefix + "dims");
  read_from_tree(tree, ranges, prefix + "ranges");
  read_from_tree(tree, isUserCoord, prefix + "is_user_coordinates");
  read_from_tree(tree, isProfile, prefix + "is_profile");
  read_from_tree(tree, averagedAxis, prefix + "averaged_axis");
  if (!dims) return;
  if (!ranges) {
    logger::throw_invalid_argument("{}dims is set but {}ranges is missing.", prefix, prefix);
  }
  projInfo = {*dims, *ranges, isUserCoord, isProfile, averagedAxis};
}
void Plot::Pad::Data::PutProjInfo(ptree& tree, const optional<proj_info_t>& projInfo, const string& prefix)
{
  if (!projInfo) return;
  put_in_tree(tree, optional<vector<uint8_t>>{projInfo->dims}, prefix + "dims");
  put_in_tree(tree, optional<vector<tuple<uint8_t, double_t, double_t>>>{projInfo->ranges}, prefix + "ranges");
  put_in_tree(tree, projInfo->isUserCoord, prefix + "is_user_coordinates");
  put_in_tree(tree, projInfo->isProfile, prefix + "is_profile");
  put_in_tree(tree, projInfo->averagedAxis, prefix + "averaged_axis");
}

//**************************************************************************************************
/**
 * Reads and writes the data modifiers (with a key prefix for the numerator and denominator of a ratio).
 */
//**************************************************************************************************
void Plot::Pad::Data::ReadModify(const ptree& tree, modify_t& modify, const string& prefix)
{
  read_from_tree(tree, modify.scaleFactor, prefix + "scale_factor");
  read_from_tree(tree, modify.scaleBinWidthNorm, prefix + "scale_bin_width_norm");
  read_from_tree(tree, modify.normMaximum, prefix + "norm_to_maximum");
  read_from_tree(tree, modify.normMin, prefix + "norm_min");
  read_from_tree(tree, modify.normMax, prefix + "norm_max");
  read_from_tree(tree, modify.normMaximumMin, prefix + "norm_to_maximum_min");
  read_from_tree(tree, modify.normMaximumMax, prefix + "norm_to_maximum_max");
  read_from_tree(tree, modify.normColumns, prefix + "norm_columns");
  read_from_tree(tree, modify.divideBinWidth, prefix + "divide_bin_width");
  read_from_tree(tree, modify.rebinGroupX, prefix + "rebin_x");
  read_from_tree(tree, modify.rebinGroupY, prefix + "rebin_y");
  read_from_tree(tree, modify.rebinGroupZ, prefix + "rebin_z");
  read_from_tree(tree, modify.rebinEdgesX, prefix + "rebin_edges_x");
  read_from_tree(tree, modify.rebinEdgesY, prefix + "rebin_edges_y");
  read_from_tree(tree, modify.rebinEdgesZ, prefix + "rebin_edges_z");
  read_from_tree(tree, modify.scaleAxisX, prefix + "scale_axis_x");
  read_from_tree(tree, modify.scaleAxisY, prefix + "scale_axis_y");
  read_from_tree(tree, modify.scaleAxisZ, prefix + "scale_axis_z");
  read_from_tree(tree, modify.cumulative, prefix + "cumulative");
  read_from_tree(tree, modify.nIterSmooth, prefix + "num_smooth_iterations");
}
void Plot::Pad::Data::UpdateModify(modify_t& modify, const modify_t& other)
{
  // values set by one call belong together: a range goes with its normalisation, a group or edges with the axis rebinned
  if (other.scaleBinWidthNorm) std::tie(modify.scaleBinWidthNorm, modify.normMin, modify.normMax) = std::tie(other.scaleBinWidthNorm, other.normMin, other.normMax);
  if (other.normMaximum) std::tie(modify.normMaximum, modify.normMaximumMin, modify.normMaximumMax) = std::tie(other.normMaximum, other.normMaximumMin, other.normMaximumMax);
  if (other.rebinGroupX || other.rebinEdgesX) std::tie(modify.rebinGroupX, modify.rebinEdgesX) = std::tie(other.rebinGroupX, other.rebinEdgesX);
  if (other.rebinGroupY || other.rebinEdgesY) std::tie(modify.rebinGroupY, modify.rebinEdgesY) = std::tie(other.rebinGroupY, other.rebinEdgesY);
  if (other.rebinGroupZ || other.rebinEdgesZ) std::tie(modify.rebinGroupZ, modify.rebinEdgesZ) = std::tie(other.rebinGroupZ, other.rebinEdgesZ);
  auto update = [](auto& value, const auto& otherValue) {
    if (otherValue) value = otherValue;
  };
  update(modify.normColumns, other.normColumns);
  update(modify.scaleFactor, other.scaleFactor);
  update(modify.divideBinWidth, other.divideBinWidth);
  update(modify.scaleAxisX, other.scaleAxisX);
  update(modify.scaleAxisY, other.scaleAxisY);
  update(modify.scaleAxisZ, other.scaleAxisZ);
  update(modify.cumulative, other.cumulative);
  update(modify.nIterSmooth, other.nIterSmooth);
}
void Plot::Pad::Data::PutModify(ptree& tree, const modify_t& modify, const string& prefix)
{
  put_in_tree(tree, modify.scaleFactor, prefix + "scale_factor");
  put_in_tree(tree, modify.scaleBinWidthNorm, prefix + "scale_bin_width_norm");
  put_in_tree(tree, modify.normMaximum, prefix + "norm_to_maximum");
  put_in_tree(tree, modify.normMin, prefix + "norm_min");
  put_in_tree(tree, modify.normMax, prefix + "norm_max");
  put_in_tree(tree, modify.normMaximumMin, prefix + "norm_to_maximum_min");
  put_in_tree(tree, modify.normMaximumMax, prefix + "norm_to_maximum_max");
  put_in_tree(tree, modify.normColumns, prefix + "norm_columns");
  put_in_tree(tree, modify.divideBinWidth, prefix + "divide_bin_width");
  put_in_tree(tree, modify.rebinGroupX, prefix + "rebin_x");
  put_in_tree(tree, modify.rebinGroupY, prefix + "rebin_y");
  put_in_tree(tree, modify.rebinGroupZ, prefix + "rebin_z");
  put_in_tree(tree, modify.rebinEdgesX, prefix + "rebin_edges_x");
  put_in_tree(tree, modify.rebinEdgesY, prefix + "rebin_edges_y");
  put_in_tree(tree, modify.rebinEdgesZ, prefix + "rebin_edges_z");
  put_in_tree(tree, modify.scaleAxisX, prefix + "scale_axis_x");
  put_in_tree(tree, modify.scaleAxisY, prefix + "scale_axis_y");
  put_in_tree(tree, modify.scaleAxisZ, prefix + "scale_axis_z");
  put_in_tree(tree, modify.cumulative, prefix + "cumulative");
  put_in_tree(tree, modify.nIterSmooth, prefix + "num_smooth_iterations");
}

//**************************************************************************************************
/**
 * Converts the data to a property tree.
 */
//**************************************************************************************************
ptree Plot::Pad::Data::GetPropertyTree() const
{
  ptree dataTree;
  dataTree.put("type", (IsRatio()) ? "ratio" : "data");
  dataTree.put("name", mName);
  dataTree.put("data_source", mDataSource);
  if (mDefinesFrame) dataTree.put("defines_frame", mDefinesFrame);
  if (mKeepInputStyle) dataTree.put("keep_input_style", *mKeepInputStyle);
  put_in_tree(dataTree, mLegend.label, "legend_label");
  put_in_tree(dataTree, mLegend.id, "legend_id");
  if (mLegend.entry) dataTree.put_child("legend_entry", mLegend.entry->GetPropertyTree());
  put_in_tree(dataTree, mDrawOption, "draw_option");
  PutNamed(dataTree, mDrawOptionAlias, "draw_option_alias");
  put_in_tree(dataTree, mTextFormat, "text_format");
  put_in_tree(dataTree, mTextAngle, "text_angle");
  put_in_tree(dataTree, mShiftX, "shift_x");
  put_in_tree(dataTree, mStats.format, "stats_format");
  put_in_tree(dataTree, mStats.title, "stats_title");
  if (mStats.box) dataTree.put_child("stats_box", mStats.box->GetPropertyTree());
  PutMarker(dataTree);
  PutLine(dataTree);
  PutFill(dataTree);
  PutModify(dataTree, mModify);
  put_in_tree(dataTree, mRangeX.min, "range_x_min");
  put_in_tree(dataTree, mRangeX.max, "range_x_max");
  put_in_tree(dataTree, mRangeY.min, "range_y_min");
  put_in_tree(dataTree, mRangeY.max, "range_y_max");
  put_in_tree(dataTree, mContours, "contours");
  put_in_tree(dataTree, mNContours, "num_contours");
  put_in_tree(dataTree, mNpx, "npx");
  put_in_tree(dataTree, mNpy, "npy");

  PutDataInfo(dataTree, mDataInfo, "data_");
  PutProjInfo(dataTree, mProjInfo, "proj_");
  return dataTree;
}

//**************************************************************************************************
/**
 * The data as the ratio it is. Throws if it is none.
 */
//**************************************************************************************************
Plot::Pad::Ratio& Plot::Pad::Data::AsRatio()
{
  auto* ptr = dynamic_cast<Plot::Pad::Ratio*>(this);
  if (!ptr) {
    logger::throw_logic_error("Data {} is no ratio.", mName);
  }
  return *ptr;
}

//**************************************************************************************************
/**
 * User accessors for the style, data source and legend row of the data.
 */
//**************************************************************************************************
auto Plot::Pad::Data::ApplyStyle(const Data& style) -> decltype(*this)
{
  // apply only the properties of the style which are set
  if (style.mDrawOption || style.mDrawOptionAlias) {  // string and alias are one setting: the style's replaces both
    mDrawOption = style.mDrawOption;
    mDrawOptionAlias = style.mDrawOptionAlias;
  }
  if (style.mKeepInputStyle) mKeepInputStyle = style.mKeepInputStyle;
  if (style.mTextFormat) mTextFormat = style.mTextFormat;
  if (style.mTextAngle) mTextAngle = style.mTextAngle;
  if (style.mLegend.entry) {  // merged like the styles: what the data's own entry sets and the style does not is kept
    if (mLegend.entry) {
      *mLegend.entry += *style.mLegend.entry;
    } else {
      mLegend.entry = style.mLegend.entry;
    }
  }
  if (style.mRangeX.min) mRangeX.min = style.mRangeX.min;
  if (style.mRangeX.max) mRangeX.max = style.mRangeX.max;
  if (style.mRangeY.min) mRangeY.min = style.mRangeY.min;
  if (style.mRangeY.max) mRangeY.max = style.mRangeY.max;
  mMarker.Update(style.mMarker);
  mLine.Update(style.mLine);
  mFill.Update(style.mFill);
  if (style.mContours || style.mNContours) {  // levels and their number are one setting: the style's replaces both
    mContours = style.mContours;
    mNContours = style.mNContours;
  }
  if (style.mNpx) mNpx = style.mNpx;
  if (style.mNpy) mNpy = style.mNpy;
  return *this;
}
auto Plot::Pad::Data::SetDataSource(const string& dataSource) -> decltype(*this)
{
  if (dataSource.empty()) {
    logger::warning("SetDataSource(\"\"){} is ignored: a data source needs a name.", (mName.empty()) ? "" : " of " + mName);
    return *this;
  }
  mDataSource = dataSource;
  return *this;
}
auto Plot::Pad::Data::SetLegendLabel(const string& legendLabel) -> decltype(*this)
{
  mLegend.label = legendLabel;
  return *this;
}
auto Plot::Pad::Data::SetLegend(uint8_t legendID) -> decltype(*this)
{
  if (legendID == 0) {
    logger::warning("SetLegend(0) is ignored: legends are numbered from 1.");
    return *this;
  }
  mLegend.id = legendID;
  return *this;
}
auto Plot::Pad::Data::SetLegendEntry(const LegendEntry& legendEntry) -> decltype(*this)
{
  mLegend.entry = legendEntry;
  CheckLegendEntry();
  return *this;
}

//**************************************************************************************************
/**
 * Drops a label or data reference set on the legend entry: the data decides whether it has a row and what it says, the entry how the row
 * looks. Called where an entry is set, when the plot is added (for an entry set through GetLegendEntry) and when it is read.
 */
//**************************************************************************************************
void Plot::Pad::Data::CheckLegendEntry()
{
  if (!mLegend.entry) return;
  LegendEntry& entry = *mLegend.entry;
  if (entry.mLabel || entry.mRefDataID || entry.mRefPadID) {  // e.g. a copy of an entry of LegendBox::AddDataEntry
    logger::warning("The legend entry of {} cannot set its label (use SetLegendLabel) or refer to other data: they are ignored.", mName);
    entry.mLabel.reset();
    entry.mRefDataID.reset();
    entry.mRefPadID.reset();
  }
}

//**************************************************************************************************
/**
 * User accessors for the legend entry, drawing option, texts and statistics box of the data.
 */
//**************************************************************************************************
auto Plot::Pad::Data::GetLegendEntry() -> LegendEntry&
{
  if (!mLegend.entry) mLegend.entry.emplace();
  return *mLegend.entry;
}
auto Plot::Pad::Data::SetDrawOption(const string& drawOption) -> decltype(*this)
{
  // the name of an alias given as raw option (SetDrawOption("col_clamped") for SetDrawOption(col_clamped)) goes to ROOT as it is: said,
  // unless the name is also an option ROOT knows (hist, colz, lego, ...)
  static const std::set<string> rootOptions{"box", "candle", "col", "colz", "cont", "hist", "iso", "lego", "surf", "text", "violin"};
  const size_t first = drawOption.find_first_not_of(" \t");
  const string name = (first == string::npos) ? "" : drawOption.substr(first, drawOption.find_last_not_of(" \t") - first + 1);
  if (enum_from_name<draw_option_t>(name) && !rootOptions.count(name)) {
    logger::warning("Drawing option '{}' of {} is the name of an alias, but is passed to ROOT as it is: write SetDrawOption({}) for the alias.", name, mName, name);
  } else if (name.size() >= 5 && name.find_first_not_of("abcdefghijklmnopqrstuvwxyz_") == string::npos && !rootOptions.count(name)) {
    // a misspelt alias (ponts), which ROOT takes apart into letters; not beside the short aliases and candlex, violiny, which ROOT knows (contz)
    const bool isCandle = str_starts_with(name, "candle") || str_starts_with(name, "violin");
    for (const string alias : enum_names<draw_option_t>::names) {
      if (isCandle || alias.size() < 5 || edit_distance(name, alias) != 1) continue;
      logger::warning("Drawing option '{}' of {} is no alias and is passed to ROOT as it is: write SetDrawOption({}), without quotes, if that alias is meant.", name, mName, alias);
      break;
    }
  }
  mDrawOption = drawOption;
  mDrawOptionAlias = {};
  return *this;
}
auto Plot::Pad::Data::SetDrawOption(draw_option_t optionAlias) -> decltype(*this)
{
  mDrawOptionAlias = optionAlias;
  mDrawOption = {};
  return *this;
}
auto Plot::Pad::Data::SetDrawOption() -> decltype(*this)
{
  mDrawOptionAlias = {};
  mDrawOption = {};
  return *this;
}
auto Plot::Pad::Data::SetTextFormat(const string& textFormat) -> decltype(*this)
{
  // printed with a % in front (as ROOT's text option does): a conversion of a floating point number, text may follow
  static const std::regex valid(R"(^[-+ #0]*\d*(\.\d*)?[eEfFgGaA]([^%]|%%)*$)");
  if (!std::regex_match(textFormat, valid)) {
    logger::warning("The text format '{}' of {} is ignored: it is not a conversion of a number without % (e.g. 4.2f or .3g).", textFormat, mName);
    return *this;
  }
  mTextFormat = textFormat;
  return *this;
}
auto Plot::Pad::Data::SetTextAngle(float_t angle) -> decltype(*this)
{
  if (CheckFinite(angle, "text angle of " + GetName())) mTextAngle = angle;
  return *this;
}
auto Plot::Pad::Data::SetShiftX(double_t shift) -> decltype(*this)
{
  if (!(std::abs(shift) <= 0.5)) {
    logger::warning("The shift {} of {} in x is ignored: it is a fraction of the bin width from -0.5 to 0.5.", shift, GetName());
    return *this;
  }
  mShiftX = shift;
  return *this;
}
auto Plot::Pad::Data::SetShowStats(const string& format, const optional<string>& title) -> decltype(*this)
{
  // the first line of the box ('n', which would be the name of the histogram) is shown exactly when there is a title
  if (format.find_first_not_of("nemMrRuoiIsSkK") != string::npos) {
    logger::warning("The statistics box format '{}' of {} is ignored: it may only hold letters of TStyle::SetOptStat (nemMrRuoiIsSkK).", format, mName);
    return *this;
  }
  mStats.format = format;
  mStats.format->erase(std::remove(mStats.format->begin(), mStats.format->end(), 'n'), mStats.format->end());
  mStats.title = title;
  return *this;
}
auto Plot::Pad::Data::SetStatsBox(const StatsBox& statsBox) -> decltype(*this)
{
  mStats.box = std::make_shared<const StatsBox>(statsBox);
  return *this;
}

//**************************************************************************************************
/**
 * User accessors for the ranges of the data. The data outside of them is not drawn.
 */
//**************************************************************************************************
auto Plot::Pad::Data::SetRangeX(double_t min, double_t max) -> decltype(*this)
{
  SetRange(mRangeX, 'x', min, max);
  return *this;
}
void Plot::Pad::Data::SetRange(data_range_t& range, char axis, double_t min, double_t max)
{
  bool valid = CheckFinite(min, "range minimum of " + GetName());
  valid = CheckFinite(max, "range maximum of " + GetName()) && valid;
  if (!valid) return;
  if (min >= max) {
    logger::warning("The {} range [{}, {}] of {} is ignored: its minimum is not below its maximum.", axis, min, max, mName);
    return;
  }
  range.min = min;
  range.max = max;
}
auto Plot::Pad::Data::SetMinRangeX(double_t min) -> decltype(*this)
{
  if (CheckFinite(min, "range minimum of " + GetName())) mRangeX.min = min;
  return *this;
}
auto Plot::Pad::Data::SetMaxRangeX(double_t max) -> decltype(*this)
{
  if (CheckFinite(max, "range maximum of " + GetName())) mRangeX.max = max;
  return *this;
}
auto Plot::Pad::Data::SetRangeX() -> decltype(*this)
{
  mRangeX.min = {};
  mRangeX.max = {};
  return *this;
}
auto Plot::Pad::Data::SetRangeY(double_t min, double_t max) -> decltype(*this)
{
  SetRange(mRangeY, 'y', min, max);
  return *this;
}
auto Plot::Pad::Data::SetMinRangeY(double_t min) -> decltype(*this)
{
  if (CheckFinite(min, "range minimum of " + GetName())) mRangeY.min = min;
  return *this;
}
auto Plot::Pad::Data::SetMaxRangeY(double_t max) -> decltype(*this)
{
  if (CheckFinite(max, "range maximum of " + GetName())) mRangeY.max = max;
  return *this;
}
auto Plot::Pad::Data::SetRangeY() -> decltype(*this)
{
  mRangeY.min = {};
  mRangeY.max = {};
  return *this;
}

//**************************************************************************************************
/**
 * User accessors for the colours, the role in the pad and the contour levels of the data.
 */
//**************************************************************************************************
auto Plot::Pad::Data::SetColor(color_t color) -> decltype(*this)
{
  mMarker.color = color;
  mLine.color = color;
  mFill.color = color;
  return *this;
}
auto Plot::Pad::Data::SetAlpha(float_t alpha) -> decltype(*this)
{
  if (!Plot::CheckAlpha(alpha, fmt::format("alpha of {}", mName))) return *this;
  mMarker.alpha = alpha;
  mLine.alpha = alpha;
  mFill.alpha = alpha;
  return *this;
}
auto Plot::Pad::Data::SetDefinesFrame(bool define) -> decltype(*this)
{
  mDefinesFrame = define;
  return *this;
}
auto Plot::Pad::Data::SetKeepInputStyle(bool keep) -> decltype(*this)
{
  mKeepInputStyle = keep;
  return *this;
}
auto Plot::Pad::Data::SetContours(const vector<double>& contours) -> decltype(*this)
{
  const bool finite = std::all_of(contours.begin(), contours.end(), [](double level) { return std::isfinite(level); });
  if (!finite) {
    logger::warning("The contour levels of {} are ignored: they are not all finite numbers.", mName);
    return *this;
  }
  if (std::adjacent_find(contours.begin(), contours.end(), std::greater_equal<double>()) != contours.end()) {
    logger::warning("The contour levels of {} are ignored: ROOT expects them in increasing order.", mName);
    return *this;
  }
  mContours = contours;
  mNContours.reset();  // levels and their number are one setting
  return *this;
}
auto Plot::Pad::Data::SetContours(int32_t nContours) -> decltype(*this)
{
  if (!CheckCount(nContours, "number of contour levels of " + GetName())) return *this;
  mNContours = nContours;
  mContours.reset();  // levels and their number are one setting
  return *this;
}
auto Plot::Pad::Data::SetNpx(int32_t nx, optional<int32_t> ny) -> decltype(*this)
{
  bool valid = CheckCount(nx, "number of x samples of " + GetName());
  valid = (!ny || CheckCount(*ny, "number of y samples of " + GetName())) && valid;
  if (!valid) return *this;
  mNpx = nx;
  mNpy = ny;
  return *this;
}

//**************************************************************************************************
/**
 * Sets the range a normalisation is restricted to. Limits that are not numbers and empty ranges are reported and dropped: the whole axis
 * then counts.
 */
//**************************************************************************************************
void Plot::Pad::Data::SetNormRange(optional<double_t>& normMin, optional<double_t>& normMax, double_t min, double_t max, const string& setter) const
{
  if (min >= max) {
    logger::warning("The range [{}, {}] of {} of {} is ignored: it is empty.", min, max, setter, GetName());
    return;
  }
  // an infinite limit leaves its side open
  constexpr double_t inf = std::numeric_limits<double_t>::infinity();
  if (min != -inf && CheckFinite(min, setter + " range minimum of " + GetName())) normMin = min;
  if (max != inf && CheckFinite(max, setter + " range maximum of " + GetName())) normMax = max;
}

//**************************************************************************************************
/**
 * User accessors for the modifiers of the data. Those of a kind that exclude each other replace the one set before.
 */
//**************************************************************************************************
auto Plot::Pad::Data::Normalize() -> decltype(*this)
{
  mModify.scaleBinWidthNorm = false;
  mModify.normMin.reset();
  mModify.normMax.reset();
  return *this;
}
auto Plot::Pad::Data::Normalize(double_t min, double_t max) -> decltype(*this)
{
  Normalize();
  SetNormRange(mModify.normMin, mModify.normMax, min, max, "Normalize");
  return *this;
}
auto Plot::Pad::Data::NormalizeArea() -> decltype(*this)
{
  mModify.scaleBinWidthNorm = true;
  mModify.normMin.reset();
  mModify.normMax.reset();
  return *this;
}
auto Plot::Pad::Data::NormalizeArea(double_t min, double_t max) -> decltype(*this)
{
  NormalizeArea();
  SetNormRange(mModify.normMin, mModify.normMax, min, max, "NormalizeArea");
  return *this;
}
auto Plot::Pad::Data::NormalizeToMaximum() -> decltype(*this)
{
  mModify.normMaximum = true;
  mModify.normMaximumMin.reset();
  mModify.normMaximumMax.reset();
  return *this;
}
auto Plot::Pad::Data::NormalizeToMaximum(double_t min, double_t max) -> decltype(*this)
{
  NormalizeToMaximum();
  SetNormRange(mModify.normMaximumMin, mModify.normMaximumMax, min, max, "NormalizeToMaximum");
  return *this;
}
auto Plot::Pad::Data::NormalizeColumns() -> decltype(*this)
{
  mModify.normColumns = true;
  return *this;
}
auto Plot::Pad::Data::NormalizeRows() -> decltype(*this)
{
  mModify.normColumns = false;
  return *this;
}
auto Plot::Pad::Data::Scale(double_t scaleFactor) -> decltype(*this)
{
  SetScale(mModify.scaleFactor, "Scale", "scale factor", scaleFactor);
  return *this;
}
void Plot::Pad::Data::SetScale(optional<double_t>& factor, const string& setter, const string& what, double_t scaleFactor)
{
  if (!CheckFinite(scaleFactor, what + " of " + GetName())) return;
  if (scaleFactor <= 0.) {
    logger::warning("{}({:g}) of {} is ignored: the factor must be positive.", setter, scaleFactor, mName);
    return;
  }
  factor = scaleFactor;
}
auto Plot::Pad::Data::Smooth(uint16_t nIterSmooth) -> decltype(*this)
{
  if (nIterSmooth == 0) {
    logger::warning("Smooth(0) of {} is ignored: it does not smooth, give the number of iterations.", mName);
    return *this;
  }
  mModify.nIterSmooth = nIterSmooth;
  return *this;
}
auto Plot::Pad::Data::Cumulative(bool forward) -> decltype(*this)
{
  mModify.cumulative = forward;
  return *this;
}
auto Plot::Pad::Data::DivideBinWidth(bool divideBinWidth) -> decltype(*this)
{
  mModify.divideBinWidth = divideBinWidth;
  return *this;
}
auto Plot::Pad::Data::Density() -> decltype(*this)
{
  // divided by the bin widths, the data is a density: Normalize() then uses the bin-width-weighted integral
  mModify.divideBinWidth = true;
  mModify.scaleBinWidthNorm = false;
  mModify.normMin.reset();
  mModify.normMax.reset();
  return *this;
}
void Plot::Pad::Data::SetRebin(optional<uint16_t>& group, optional<vector<double_t>>& edges, uint16_t nGroup)
{
  group = nGroup;
  edges.reset();  // a group or edges per axis
}
void Plot::Pad::Data::SetRebin(optional<uint16_t>& group, optional<vector<double_t>>& edges, const vector<double_t>& newEdges)
{
  edges = newEdges;
  group.reset();
}
auto Plot::Pad::Data::RebinX(uint16_t nGroup) -> decltype(*this)
{
  if (CheckCount(nGroup, "number of bins to merge for " + GetName())) SetRebin(mModify.rebinGroupX, mModify.rebinEdgesX, nGroup);
  return *this;
}
auto Plot::Pad::Data::RebinY(uint16_t nGroup) -> decltype(*this)
{
  if (CheckCount(nGroup, "number of bins to merge for " + GetName())) SetRebin(mModify.rebinGroupY, mModify.rebinEdgesY, nGroup);
  return *this;
}
auto Plot::Pad::Data::RebinZ(uint16_t nGroup) -> decltype(*this)
{
  if (CheckCount(nGroup, "number of bins to merge for " + GetName())) SetRebin(mModify.rebinGroupZ, mModify.rebinEdgesZ, nGroup);
  return *this;
}
auto Plot::Pad::Data::RebinXY(uint16_t nGroupX, uint16_t nGroupY) -> decltype(*this)
{
  bool valid = CheckCount(nGroupX, "number of x bins to merge for " + GetName());
  valid = CheckCount(nGroupY, "number of y bins to merge for " + GetName()) && valid;
  if (!valid) return *this;
  SetRebin(mModify.rebinGroupX, mModify.rebinEdgesX, nGroupX);
  SetRebin(mModify.rebinGroupY, mModify.rebinEdgesY, nGroupY);
  return *this;
}
auto Plot::Pad::Data::RebinXYZ(uint16_t nGroupX, uint16_t nGroupY, uint16_t nGroupZ) -> decltype(*this)
{
  bool valid = CheckCount(nGroupX, "number of x bins to merge for " + GetName());
  valid = CheckCount(nGroupY, "number of y bins to merge for " + GetName()) && valid;
  valid = CheckCount(nGroupZ, "number of z bins to merge for " + GetName()) && valid;
  if (!valid) return *this;
  SetRebin(mModify.rebinGroupX, mModify.rebinEdgesX, nGroupX);
  SetRebin(mModify.rebinGroupY, mModify.rebinEdgesY, nGroupY);
  SetRebin(mModify.rebinGroupZ, mModify.rebinEdgesZ, nGroupZ);
  return *this;
}
auto Plot::Pad::Data::RebinX(const vector<double_t>& edges) -> decltype(*this)
{
  if (CheckEdges(edges, "x bin edges for rebinning " + GetName())) SetRebin(mModify.rebinGroupX, mModify.rebinEdgesX, edges);
  return *this;
}
auto Plot::Pad::Data::RebinY(const vector<double_t>& edges) -> decltype(*this)
{
  if (CheckEdges(edges, "y bin edges for rebinning " + GetName())) SetRebin(mModify.rebinGroupY, mModify.rebinEdgesY, edges);
  return *this;
}
auto Plot::Pad::Data::RebinZ(const vector<double_t>& edges) -> decltype(*this)
{
  if (CheckEdges(edges, "z bin edges for rebinning " + GetName())) SetRebin(mModify.rebinGroupZ, mModify.rebinEdgesZ, edges);
  return *this;
}
auto Plot::Pad::Data::ScaleX(double_t scaleFactor) -> decltype(*this)
{
  SetScale(mModify.scaleAxisX, "ScaleX", "x scale factor", scaleFactor);
  return *this;
}
auto Plot::Pad::Data::ScaleY(double_t scaleFactor) -> decltype(*this)
{
  SetScale(mModify.scaleAxisY, "ScaleY", "y scale factor", scaleFactor);
  return *this;
}
auto Plot::Pad::Data::ScaleZ(double_t scaleFactor) -> decltype(*this)
{
  SetScale(mModify.scaleAxisZ, "ScaleZ", "z scale factor", scaleFactor);
  return *this;
}

//**************************************************************************************************
/**
 * User accessors for projections and profiles of histograms.
 */
//**************************************************************************************************
auto Plot::Pad::Data::Project(const vector<uint8_t>& dims, const vector<tuple<uint8_t, double_t, double_t>>& ranges, optional<range_unit_t> unit) -> decltype(*this)
{
  if (dims.empty()) logger::throw_invalid_argument("Project needs at least one axis to project onto.");
  SetProjInfo(dims, ranges, unit);
  return *this;
}
auto Plot::Pad::Data::ProjectX() -> decltype(*this)
{
  SetProjInfo({0}, {{1, 0, -1}}, {});
  return *this;
}
auto Plot::Pad::Data::ProjectX(double_t minY, double_t maxY, optional<range_unit_t> unit) -> decltype(*this)
{
  SetProjInfo({0}, {{1, minY, maxY}}, unit);
  return *this;
}
auto Plot::Pad::Data::ProjectY() -> decltype(*this)
{
  SetProjInfo({1}, {{0, 0, -1}}, {});
  return *this;
}
auto Plot::Pad::Data::ProjectY(double_t minX, double_t maxX, optional<range_unit_t> unit) -> decltype(*this)
{
  SetProjInfo({1}, {{0, minX, maxX}}, unit);
  return *this;
}
auto Plot::Pad::Data::Profile(const vector<uint8_t>& dims, const vector<tuple<uint8_t, double_t, double_t>>& ranges, optional<range_unit_t> unit) -> decltype(*this)
{
  if (dims.empty()) logger::throw_invalid_argument("Profile needs at least one axis to profile along.");
  SetProjInfo(dims, ranges, unit, true);
  return *this;
}
auto Plot::Pad::Data::Profile(uint8_t averagedAxis, const vector<uint8_t>& dims, const vector<tuple<uint8_t, double_t, double_t>>& ranges, optional<range_unit_t> unit) -> decltype(*this)
{
  if (dims.empty()) logger::throw_invalid_argument("Profile needs at least one axis to profile along.");
  if (std::find(dims.begin(), dims.end(), averagedAxis) != dims.end()) logger::throw_invalid_argument("Profile cannot average axis {}, which it profiles along.", static_cast<int>(averagedAxis));
  SetProjInfo(dims, ranges, unit, true, averagedAxis);
  return *this;
}

//**************************************************************************************************
/**
 * Stores the projection or profile of a histogram. A range that means the whole axis is left out, one with a limit that is not a number is
 * reported and left out. Bin numbers with a fraction get a warning.
 */
//**************************************************************************************************
void Plot::Pad::Data::SetProjInfo(const vector<uint8_t>& dims, const vector<tuple<uint8_t, double_t, double_t>>& ranges, optional<range_unit_t> unit, optional<bool> isProfile, optional<uint8_t> averagedAxis)
{
  // 0, -1 without bin_numbers (ProjectX() etc. without arguments) is the whole axis
  const bool isBins = unit == bin_numbers;
  auto isWholeAxis = [isBins](const auto& range) { return !isBins && std::get<1>(range) == 0. && std::get<2>(range) == -1.; };
  const bool hasValues = !std::all_of(ranges.begin(), ranges.end(), isWholeAxis);
  optional<bool> isUserCoord;  // none: whole axes only
  if (isBins || hasValues) isUserCoord = !isBins;
  vector<tuple<uint8_t, double_t, double_t>> valid;
  for (const auto& range : ranges) {
    const auto& [axis, min, max] = range;
    if (hasValues && isWholeAxis(range)) continue;
    // an infinite limit leaves this side of a range of axis values open
    const bool isOpenEnd = !isBins && min < max && (std::isfinite(min) || min < 0.) && (std::isfinite(max) || max > 0.);
    if ((std::isfinite(min) && std::isfinite(max)) || isOpenEnd) {
      valid.push_back(range);
      // bin numbers are whole: ROOT cuts the fraction off (bins 0 to 0 are the whole axis)
      if (isBins && (min != std::trunc(min) || max != std::trunc(max))) {
        logger::warning("The projection range [{}, {}] of axis {} is given in bin numbers, which are whole: leave bin_numbers out for axis values.", min, max, static_cast<int>(axis));
      }
    } else {
      logger::warning("The projection range [{}, {}] of axis {} is ignored: a limit is not a number (or infinite, which only axis values can be).", min, max, static_cast<int>(axis));
    }
  }
  mProjInfo = {dims, valid, isUserCoord, isProfile, averagedAxis};
}

//**************************************************************************************************
/**
 * User accessors for profiles of 2d histograms, and the versions for braced lists of axes.
 */
//**************************************************************************************************
auto Plot::Pad::Data::ProfileX() -> decltype(*this)
{
  SetProjInfo({0}, {{1, 0, -1}}, {}, true);
  return *this;
}
auto Plot::Pad::Data::ProfileX(double_t minY, double_t maxY, optional<range_unit_t> unit) -> decltype(*this)
{
  SetProjInfo({0}, {{1, minY, maxY}}, unit, true);
  return *this;
}
auto Plot::Pad::Data::ProfileY() -> decltype(*this)
{
  SetProjInfo({1}, {{0, 0, -1}}, {}, true);
  return *this;
}
auto Plot::Pad::Data::ProfileY(double_t minX, double_t maxX, optional<range_unit_t> unit) -> decltype(*this)
{
  SetProjInfo({1}, {{0, minX, maxX}}, unit, true);
  return *this;
}
auto Plot::Pad::Data::Project(std::initializer_list<uint8_t> dims, const vector<tuple<uint8_t, double_t, double_t>>& ranges, optional<range_unit_t> unit) -> decltype(*this)
{
  return Project(vector<uint8_t>(dims), ranges, unit);
}
auto Plot::Pad::Data::Profile(std::initializer_list<uint8_t> dims, const vector<tuple<uint8_t, double_t, double_t>>& ranges, optional<range_unit_t> unit) -> decltype(*this)
{
  return Profile(vector<uint8_t>(dims), ranges, unit);
}
auto Plot::Pad::Data::Profile(uint8_t averagedAxis, std::initializer_list<uint8_t> dims, const vector<tuple<uint8_t, double_t, double_t>>& ranges, optional<range_unit_t> unit) -> decltype(*this)
{
  return Profile(averagedAxis, vector<uint8_t>(dims), ranges, unit);
}
void Plot::Pad::Data::data_info_t::Update(const data_info_t& other)
{
  if (!other.dataDims.empty()) Set(other);
  auto append = [](auto& values, const auto& added) {
    if (!added) return;
    if (!values) values.emplace();
    values->insert(values->end(), added->begin(), added->end());
  };
  append(filters, other.filters);
  append(definitions.keys, other.definitions.keys);
  append(definitions.values, other.definitions.values);
  append(joins, other.joins);
  if (other.entries.max) entries = other.entries;
}

//**************************************************************************************************
/**
 * Takes over the axes, weight and kind of a request to a tree or table (projection, profile, efficiency or scatter). Throws if they are
 * incomplete, or if bins or edges of a binned axis are not valid.
 */
//**************************************************************************************************
void Plot::Pad::Data::data_info_t::Set(const data_info_t& other)
{
  const bool isProfile = other.isProfileNoScatter.value_or(false);
  if (other.dataDims.size() < (isProfile ? 2u : 1u)) {  // a profile: a binned axis and the profiled variable
    if (other.isEfficiency.value_or(false)) {
      logger::throw_invalid_argument("Efficiency needs a binned axis besides the expression that says which rows passed.");
    } else if (isProfile) {
      logger::throw_invalid_argument("Profile needs at least one binned axis besides the profiled variable.");
    } else {
      logger::throw_invalid_argument("Project needs at least one dimension.");
    }
  }
  for (const auto& dim : other.dataDims) {
    if (is_blank(dim.var)) logger::throw_invalid_argument("Empty expression for an axis of a projection, profile, efficiency or scatter.");
  }
  if (other.weight && is_blank(*other.weight)) logger::throw_invalid_argument("Empty weight expression (leave the weight out instead).");
  // binned axes (all of a projection, all but the profiled one of a profile) need a positive number of bins or explicit edges
  const size_t nBinned = other.isProfileNoScatter.value_or(true) ? other.dataDims.size() - other.isProfileNoScatter.value_or(false) : 0;
  for (size_t i = 0; i < nBinned; ++i) {
    const auto& dim = other.dataDims[i];
    if (dim.nBins < 0 || (dim.nBins == 0 && dim.edges.size() <= 2)) {
      logger::throw_invalid_argument("Number of bins for {} must be positive (or give at least two different bin edges).", dim.var);
    }
    if (dim.nBins > 0 && dim.edges.size() != 2) {
      logger::throw_invalid_argument("A number of bins for {} takes a range of two values (got {}).", dim.var, dim.edges.size());
    }
    const bool finite = std::all_of(dim.edges.begin(), dim.edges.end(), [](double_t edge) { return std::isfinite(edge); });
    if (!finite) {
      logger::throw_invalid_argument("The bin {} of {} must be finite numbers.", dim.nBins ? "range" : "edges", dim.var);
    }
    if (dim.nBins > 0 && dim.edges[0] > dim.edges[1]) {
      logger::throw_invalid_argument("The range of {} is inverted ([{}, {}]).", dim.var, dim.edges[0], dim.edges[1]);
    }
    if (const auto edge = std::adjacent_find(dim.edges.begin(), dim.edges.end(), std::greater_equal<>()); !dim.nBins && edge != dim.edges.end()) {
      logger::throw_invalid_argument("The bin edges of {} must increase ({} is followed by {}).", dim.var, *edge, *(edge + 1));
    }
  }
  dataDims = other.dataDims;
  weight = other.weight;
  isProfileNoScatter = other.isProfileNoScatter;
  isEfficiency = other.isEfficiency;
}

//**************************************************************************************************
/**
 * User accessors for the selection of the data of a tree or table.
 */
//**************************************************************************************************
auto Plot::Pad::Data::Project(std::initializer_list<data_dim_t> dataDims, optional<string> weight) -> decltype(*this)
{
  return Project(vector<data_dim_t>(dataDims), weight);
}
auto Plot::Pad::Data::Project(const vector<data_dim_t>& dataDims, optional<string> weight) -> decltype(*this)
{
  mDataInfo.Set({dataDims, weight});
  return *this;
}
auto Plot::Pad::Data::Project1D(data_dim_t x, optional<string> weight) -> decltype(*this)
{
  mDataInfo.Set({{x}, weight});
  return *this;
}
auto Plot::Pad::Data::Project2D(data_dim_t x, data_dim_t y, optional<string> weight) -> decltype(*this)
{
  mDataInfo.Set({{x, y}, weight});
  return *this;
}
auto Plot::Pad::Data::Scatter(const string& x, const string& y) -> decltype(*this)
{
  mDataInfo.Set({{{x}, {y}}, {}, false});
  return *this;
}
auto Plot::Pad::Data::Scatter(const string& x, const string& y, const string& xErr, const string& yErr) -> decltype(*this)
{
  mDataInfo.Set({{{x}, {y}, {xErr}, {yErr}}, {}, false});
  return *this;
}
auto Plot::Pad::Data::Scatter(const string& x, const string& y, const string& xErrLow, const string& xErrHigh, const string& yErrLow, const string& yErrHigh) -> decltype(*this)
{
  mDataInfo.Set({{{x}, {y}, {xErrLow}, {xErrHigh}, {yErrLow}, {yErrHigh}}, {}, false});
  return *this;
}
auto Plot::Pad::Data::Scatter(const string& x, const string& y, const string& z) -> decltype(*this)
{
  mDataInfo.Set({{{x}, {y}, {z}}, {}, false});
  return *this;
}
auto Plot::Pad::Data::Profile(const vector<data_dim_t>& dataDims, const string& profile, optional<string> weight) -> decltype(*this)
{
  vector<data_dim_t> dims = dataDims;  // checked with the profiled variable last, as the other forms
  dims.push_back({profile, {}});
  mDataInfo.Set({dims, weight, true});
  return *this;
}
auto Plot::Pad::Data::Profile1D(data_dim_t x, const string& profile, optional<string> weight) -> decltype(*this)
{
  mDataInfo.Set({{x, {profile, {}}}, weight, true});
  return *this;
}
auto Plot::Pad::Data::Profile2D(data_dim_t x, data_dim_t y, const string& profile, optional<string> weight) -> decltype(*this)
{
  mDataInfo.Set({{x, y, {profile, {}}}, weight, true});
  return *this;
}
auto Plot::Pad::Data::Efficiency1D(data_dim_t x, const string& passed, optional<string> weight) -> decltype(*this)
{
  mDataInfo.Set({{x, {passed, {}}}, weight, true, true});
  return *this;
}
auto Plot::Pad::Data::Efficiency2D(data_dim_t x, data_dim_t y, const string& passed, optional<string> weight) -> decltype(*this)
{
  mDataInfo.Set({{x, y, {passed, {}}}, weight, true, true});
  return *this;
}
auto Plot::Pad::Data::Define(const string& key, const string& value) -> decltype(*this)
{
  if (is_blank(key) || is_blank(value)) logger::throw_invalid_argument("Define needs a column name and an expression.");
  // the name is used in expressions, as those of joined columns
  if (!is_identifier(key)) {
    logger::throw_invalid_argument("Define cannot add the column '{}': a column name has letters, digits and _ and does not start with a digit.", key);
  }
  if (mDataInfo.definitions.keys && mDataInfo.definitions.values) {
    mDataInfo.definitions.keys->push_back(key);
    mDataInfo.definitions.values->push_back(value);
  } else {
    mDataInfo.definitions.keys = {key};
    mDataInfo.definitions.values = {value};
  }
  return *this;
}
auto Plot::Pad::Data::Filter(const string& filter) -> decltype(*this)
{
  if (is_blank(filter)) logger::throw_invalid_argument("Empty filter expression.");
  if (mDataInfo.filters) {
    mDataInfo.filters->push_back(filter);
  } else {
    mDataInfo.filters = {filter};
  }
  return *this;
}

//**************************************************************************************************
/**
 * Reads and writes the joined trees of a selection, each stored in its string form (see join_t::ToString).
 */
//**************************************************************************************************
auto Plot::Pad::Data::ReadJoins(const ptree& tree, const string& label) -> optional<vector<data_info_t::join_t>>
{
  const auto strs = get_from_tree<vector<string>>(tree, label);
  if (!strs) return nullopt;
  vector<data_info_t::join_t> joins;
  for (const auto& str : *strs) {
    if (const auto nBars = std::count(str.begin(), str.end(), '|'); nBars < 3 || nBars > 5) {
      logger::throw_invalid_argument("Bad value '{}' of {}: tree|data source|keys|alias[|index column[|keep]]", str, label);
    }
    if (std::count(str.begin(), str.end(), '|') == 5 && !util::str_ends_with(str, "|keep")) {
      logger::throw_invalid_argument("Bad value '{}' of {}: the last part can only be keep (rows without a match are kept)", str, label);
    }
    joins.push_back(data_info_t::join_t::FromString(str));
  }
  return joins;
}
void Plot::Pad::Data::PutJoins(ptree& tree, const optional<vector<data_info_t::join_t>>& joins, const string& label)
{
  if (!joins) return;
  vector<string> strs;
  for (const auto& join : *joins) {
    strs.push_back(join.ToString());
  }
  put_in_tree(tree, optional<vector<string>>{strs}, label);
}

//**************************************************************************************************
/**
 * User accessors for the trees joined to the tree.
 */
//**************************************************************************************************
auto Plot::Pad::Data::Join(const join_tree_t& tree, const vector<string>& keys, const string& alias, bool keepUnmatched) -> decltype(*this)
{
  AddJoin(mDataInfo, mName, tree, keys, alias, "", keepUnmatched);
  return *this;
}
auto Plot::Pad::Data::JoinByIndex(const join_tree_t& tree, const string& indexColumn, const string& alias, bool keepUnmatched) -> decltype(*this)
{
  AddJoin(mDataInfo, mName, tree, {}, alias, indexColumn, keepUnmatched);
  return *this;
}

//**************************************************************************************************
/**
 * Adds a joined tree to a selection. Throws if a name, key, index column or alias cannot be used, or if the columns could not be told from
 * those of another joined tree. A repeated join is reported and ignored.
 */
//**************************************************************************************************
void Plot::Pad::Data::AddJoin(data_info_t& dataInfo, const string& name, const join_tree_t& tree, const vector<string>& keys, const string& alias,
                              const string& indexColumn, bool keepUnmatched)
{
  // names of columns and aliases are used in expressions
  if (tree.name.empty() || tree.name.front() == '/' || tree.name.back() == '/' || str_contains(tree.name, "//")) {
    logger::throw_invalid_argument("Cannot join tree '{}' to {}: invalid tree name.", tree.name, name);
  }
  if (auto illegal = find_illegal_name_char(tree.name, true)) {
    logger::throw_invalid_argument("Cannot join tree '{}' to {}: the name contains illegal character '{}'.", tree.name, name, *illegal);
  }
  if (auto illegal = find_illegal_name_char(tree.dataSource.substr(0, tree.dataSource.find(':')))) {  // may be restricted to a folder: dataSource:some/folder
    logger::throw_invalid_argument("Cannot join tree {} to {}: data source '{}' contains illegal character '{}'.", tree.name, name, tree.dataSource, *illegal);
  }
  if (tree.dataSource.find('|') != string::npos) {  // the separator of the joins in a plots file
    logger::throw_invalid_argument("Cannot join tree {} to {}: data source '{}' contains illegal character '|'.", tree.name, name, tree.dataSource);
  }
  if (keys.size() > 2) {
    logger::throw_invalid_argument("Cannot join tree {} to {}: at most two key columns are possible.", tree.name, name);
  }
  for (const auto& key : keys) {
    if (!is_identifier(key)) logger::throw_invalid_argument("Cannot join tree {} to {}: '{}' is not a column name.", tree.name, name, key);
  }
  if (!indexColumn.empty() && !tree.dataSource.empty()) {
    logger::throw_invalid_argument("Cannot join tree {} from {} to {}: by an index column only a tree of the same data source can be joined.", tree.name, tree.dataSource, name);
  }
  // the index column may belong to a tree joined before: column (searched in the tree, then in the joined trees) or alias.column
  if (!indexColumn.empty()) {
    const auto dot = indexColumn.find('.');
    const bool isColumn = (dot == string::npos) ? is_identifier(indexColumn) : is_identifier(indexColumn.substr(0, dot)) && is_identifier(indexColumn.substr(dot + 1));
    if (!isColumn) logger::throw_invalid_argument("Cannot join tree {} to {}: '{}' is neither a column name nor alias.column.", tree.name, name, indexColumn);
  }
  if (keys.size() == 2 && keys[0] == keys[1]) {
    logger::throw_invalid_argument("Cannot join tree {} to {}: key column {} is given twice.", tree.name, name, keys[0]);
  }
  if (!alias.empty() && !is_identifier(alias)) {
    logger::throw_invalid_argument("Cannot join tree {} to {}: alias '{}' must consist of letters, digits and underscores only and must not start with a digit.", tree.name, name, alias);
  }
  // joined row by row, every row has its match
  if (keepUnmatched && keys.empty() && indexColumn.empty()) {
    logger::throw_invalid_argument("Cannot join tree {} to {} row by row with keepUnmatched: every row has its match (rows without one exist only for keys or an index column).", tree.name, name);
  }
  data_info_t::join_t join{tree.name, tree.dataSource, keys, alias, indexColumn, keepUnmatched};
  if (!is_identifier(join.GetAlias())) {
    logger::throw_invalid_argument("Cannot join tree {} to {}: its columns cannot be named {}.column, please specify an alias.", tree.name, name, join.GetAlias());
  }
  // the columns of each tree must be distinguishable by their prefix (for the tree itself this is checked when joining, since its name can still change)
  auto suggestAlias = [&]() {
    if (!indexColumn.empty()) return fmt::format("JoinByIndex(\"{}\", \"{}\", \"{}\"{})", join.tree, indexColumn, "myAlias", (keepUnmatched) ? ", true" : "");
    return fmt::format("Join({}, {{{}}}, \"{}\"{})", (join.dataSource.empty()) ? "\"" + join.tree + "\"" : fmt::format("{{\"{}\", \"{}\"}}", join.tree, join.dataSource),
                       (keys.empty()) ? "" : "\"" + join_strings(keys, "\", \"") + "\"", "myAlias", (keepUnmatched) ? ", true" : "");
  };
  if (!dataInfo.joins) dataInfo.joins.emplace();
  for (const auto& other : *dataInfo.joins) {
    if (other == join) {
      logger::warning("The repeated Join of tree {} to {} is ignored: it is joined already.", other.GetDescription(), name);
      return;
    }
    if (other.GetAlias() == join.GetAlias()) {
      logger::throw_invalid_argument("Cannot join tree {} to {}: its columns would be called {}.column like those of the joined tree {}, please specify an alias, e.g. {}.", tree.name, name, join.GetAlias(), other.GetDescription(), suggestAlias());
    }
  }
  dataInfo.joins->push_back(join);
}

//**************************************************************************************************
/**
 * Sets the range of rows to read, from entryMin (if given) up to but not including entryMax. An empty range is reported and ignored.
 */
//**************************************************************************************************
void Plot::Pad::Data::data_info_t::entry_range_t::Set(optional<uint32_t> entryMin, uint32_t entryMax)
{
  if (entryMin) {
    if (entryMax <= *entryMin) {
      logger::warning("The entry range [{}, {}) is ignored: it is empty.", *entryMin, entryMax);
      return;
    }
  } else if (!entryMax) {
    logger::warning("Entries(0) is ignored: it would select no entries at all.");
    return;
  }
  min = entryMin;
  max = entryMax;
}

//**************************************************************************************************
/**
 * User accessors for the range of rows to read.
 */
//**************************************************************************************************
auto Plot::Pad::Data::Entries(uint32_t nEntries) -> decltype(*this)
{
  mDataInfo.entries.Set(nullopt, nEntries);
  return *this;
}
auto Plot::Pad::Data::Entries(uint32_t entryMin, uint32_t entryMax) -> decltype(*this)
{
  mDataInfo.entries.Set(entryMin, entryMax);
  return *this;
}

//**************************************************************************************************
/**
 * The suffix of the data name that stands for the projection of a histogram.
 */
//**************************************************************************************************
string Plot::Pad::Data::proj_info_t::GetNameSuffix() const
{
  string nameSuffix = (isProfile.value_or(false)) ? "_Prof{" : "_Proj{";
  for (auto dim : dims) {
    nameSuffix += number_to_string(dim);
  }
  nameSuffix += "}";
  if (averagedAxis) nameSuffix += "_Mean{" + number_to_string(*averagedAxis) + "}";
  if (!ranges.empty()) {
    nameSuffix += "_Range";
    for (const auto& range : ranges) {
      nameSuffix += "{";
      nameSuffix += number_to_string(std::get<0>(range)) + ":";
      if (isUserCoord.value_or(false)) {
        nameSuffix += number_to_string(std::get<1>(range)) + "," + number_to_string(std::get<2>(range));
      } else {
        nameSuffix += number_to_string(static_cast<int>(std::get<1>(range))) + "," + number_to_string(static_cast<int>(std::get<2>(range)));
      }
      nameSuffix += "}";
    }
  }
  if (isUserCoord.value_or(false)) {
    nameSuffix += "_User";
  }
  return nameSuffix;
}

//**************************************************************************************************
/**
 * A joined tree: the prefix of its columns, its stored form and its description in messages.
 */
//**************************************************************************************************
string Plot::Pad::Data::data_info_t::join_t::GetAlias() const
{
  return (alias.empty()) ? split_path(tree).second : alias;
}
string Plot::Pad::Data::data_info_t::join_t::ToString() const
{
  return tree + "|" + dataSource + "|" + join_strings(keys, ",") + "|" + alias + ((indexColumn.empty() && !keepUnmatched) ? "" : "|" + indexColumn) + ((keepUnmatched) ? "|keep" : "");
}
auto Plot::Pad::Data::data_info_t::join_t::FromString(const string& str) -> join_t
{
  vector<string> fields = util::split_string(str, '|');
  fields.resize(6);
  join_t join{fields[0], fields[1], {}, fields[3], fields[4], fields[5] == "keep"};
  if (!fields[2].empty()) join.keys = util::split_string(fields[2], ',');
  return join;
}
string Plot::Pad::Data::data_info_t::join_t::GetDescription() const
{
  string description = tree;
  if (!dataSource.empty()) description += " from " + dataSource;
  if (!alias.empty()) description += " as " + alias;
  if (!indexColumn.empty()) {
    description += " (row given by " + indexColumn + ")";
  } else {
    description += (keys.empty()) ? " (row by row)" : " (by " + join_strings(keys, ", ") + ")";
  }
  if (keepUnmatched) description += " keeping rows without a match";
  return description;
}

//**************************************************************************************************
/**
 * The suffix of the data name that stands for the selection of a tree or table.
 */
//**************************************************************************************************
string Plot::Pad::Data::data_info_t::GetNameSuffix() const
{
  if (dataDims.empty()) return "";
  // every request must get its own name: fields are tagged and separated by '@' (never part of C++ code outside of literals),
  // the parts of a dimension by ',' (these characters are escaped in the expressions); ';' is avoided since ROOT reads it as
  // the cycle of a key (Data.root), ':' and '/' since names are split there in data mode
  auto escape = [](const string& str, const string& separators) {
    string escaped;
    for (char c : str) {
      if (c == '\\' || separators.find(c) != string::npos) escaped += '\\';
      escaped += c;
    }
    return escaped;
  };
  // C++ code without whitespace that does not separate tokens ("eta > 0" -> "eta>0", but "x and y", "a - -b" stay):
  // expressions with the same tokens compute the same and get the same name; string and character literals are kept as they are
  // (';' between statements becomes '`', which C++ code has nowhere outside of literals, since ROOT cuts key names at ';')
  auto compact = [](const string& code) {
    auto isWord = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
    auto isOperator = [](char c) { return std::string_view("+-*/%<>=!&|^~?:.#").find(c) != std::string_view::npos; };
    string compacted;
    char quote{};  // inside a string or character literal
    bool hadSpace{};
    for (size_t i = 0; i < code.size(); ++i) {
      const char c = code[i];
      if (quote) {
        compacted += c;
        if (c == '\\' && i + 1 < code.size()) {
          compacted += code[++i];
        } else if (c == quote) {
          quote = 0;
        }
        continue;
      }
      if (std::isspace(static_cast<unsigned char>(c))) {
        hadSpace = !compacted.empty();
        continue;
      }
      if (hadSpace) {
        const char previous = compacted.back();
        if ((isWord(previous) && isWord(c)) || (isOperator(previous) && isOperator(c))) compacted += ' ';
        hadSpace = false;
      }
      // a quote after a digit separates digits (1'000'000)
      if (c == '"' || (c == '\'' && (compacted.empty() || !std::isdigit(static_cast<unsigned char>(compacted.back()))))) quote = c;
      compacted += (c == ';') ? '`' : c;
    }
    return compacted;
  };
  vector<string> fields;
  for (const auto& dataDim : dataDims) {
    string field = "dim=" + escape(compact(dataDim.var), ",@") + "," + number_to_string(dataDim.nBins);
    for (const auto& edge : dataDim.edges) {
      field += "," + number_to_string(edge);
    }
    fields.push_back(field);
  }
  if (filters) {
    for (const auto& filter : *filters) {
      fields.push_back("filter=" + escape(compact(filter), "@"));
    }
  }
  if (definitions.keys && definitions.values) {
    for (size_t i = 0; i < definitions.keys->size() && i < definitions.values->size(); ++i) {
      fields.push_back("define=" + escape(compact(definitions.keys->at(i)), "=@") + "=" + escape(compact(definitions.values->at(i)), "@"));
    }
  }
  if (joins) {
    for (const auto& join : *joins) {
      fields.push_back("join=" + escape(join.ToString(), "@"));
    }
  }
  if (weight) fields.push_back("weight=" + escape(compact(*weight), "@"));
  if (entries.max) fields.push_back((entries.min) ? "entries=" + number_to_string(*entries.min) + "-" + number_to_string(*entries.max) : "first=" + number_to_string(*entries.max));
  if (isProfileNoScatter) fields.push_back(isEfficiency.value_or(false) ? "efficiency" : (*isProfileNoScatter ? "profile" : "scatter"));
  return "{" + join_strings(fields, "@") + "}";
}

//**************************************************************************************************
/**
 * The selection of a tree or table in messages.
 */
//**************************************************************************************************
string Plot::Pad::Data::data_info_t::GetDescription() const
{
  string description = !isProfileNoScatter ? "projection" : (isEfficiency.value_or(false) ? "efficiency" : (*isProfileNoScatter ? "profile" : "scatter"));
  for (size_t i = 0; i < dataDims.size(); ++i) {
    description += ((i == 0) ? " of " : ", ") + dataDims[i].var;
  }
  if (definitions.keys && definitions.values) {
    for (size_t i = 0; i < definitions.keys->size() && i < definitions.values->size(); ++i) {
      description += "; Define " + definitions.keys->at(i) + " = " + definitions.values->at(i);
    }
  }
  if (filters) {
    for (const auto& filter : *filters) {
      description += "; Filter " + filter;
    }
  }
  if (joins) {
    for (const auto& join : *joins) {
      description += "; Join " + join.GetDescription();
    }
  }
  if (weight) description += "; weight " + *weight;
  if (entries.max) {
    description += (entries.min) ? "; entries " + std::to_string(*entries.min) + "-" + std::to_string(*entries.max) : "; first " + std::to_string(*entries.max) + " entries";
  }
  return description;
}

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
// IMPLEMENTATION class Ratio
//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------

//**************************************************************************************************
/**
 * Constructor from numerator and denominator data: their input selections and modifiers (applied before the division)
 * are taken over, the ratio takes the appearance of the numerator.
 */
//**************************************************************************************************
Plot::Pad::Ratio::Ratio(const Data& numerator, const Data& denominator)
  : Ratio(numerator.mName, numerator.mDataSource, denominator.mName, denominator.mDataSource, {})
{
  for (const auto& [part, data] : {pair{"numerator", &numerator}, pair{"denominator", &denominator}}) {
    if (data->IsRatio()) {
      logger::throw_invalid_argument("The {} of a ratio cannot be a ratio ({}).", part, data->mName);
    }
    if (data->mName.empty()) {
      logger::throw_invalid_argument("The {} of a ratio needs a name (data source: '{}').", part, data->mDataSource);
    }
  }
  if (numerator.mDataSource.empty()) {
    logger::throw_invalid_argument("The numerator of a ratio needs a data source ({}).", numerator.mName);
  }
  Data::operator=(Data(numerator));  // the part of this ratio that is data
  mNumerModify = numerator.mModify;
  mModify = {};
  mDenomDataInfo = denominator.mDataInfo;
  mDenomProjInfo = denominator.mProjInfo;
  mDenomModify = denominator.mModify;
}

//**************************************************************************************************
/**
 * Constructor from names and data sources of numerator and denominator.
 */
//**************************************************************************************************
Plot::Pad::Ratio::Ratio(const string& name, const string& dataSource, const string& denomName,
                        const string& denomDataSource, const optional<string>& label)
  : Data(name, dataSource, label), mDenomDataSource(denomDataSource.empty() ? dataSource : denomDataSource)
{
  mDenomName = DataPath(denomName, mDenomDataSource);
}

//**************************************************************************************************
/**
 * Constructor from property tree.
 */
//**************************************************************************************************
Plot::Pad::Ratio::Ratio(const ptree& dataTree) : Data(dataTree)
{
  try {
    mDenomName = dataTree.get<string>("denom_name");
    mDenomDataSource = dataTree.get<string>("denom_data_source");
    if (const auto padID = get_from_tree<uint32_t>(dataTree, "ref_pad_id")) {
      SetNumerRef({*padID, get_from_tree<uint32_t>(dataTree, "ref_data_id").value_or(0)});
      ReadRowSelection(dataTree, mDataInfo, "data_");
    }
    if (const auto padID = get_from_tree<uint32_t>(dataTree, "denom_ref_pad_id")) {
      SetDenomRef({*padID, get_from_tree<uint32_t>(dataTree, "denom_ref_data_id").value_or(0)});
      ReadRowSelection(dataTree, mDenomDataInfo, "denom_data_");
    }
    mCorrelated = get_from_tree<bool>(dataTree, "is_correlated").value_or(false);
    Plot::ReadNamed(dataTree, mErrors, "ratio_errors");
  } catch (const std::exception& e) {
    logger::throw_invalid_argument("Could not construct ratio from ptree: {}", e.what());
  }

  ReadModify(dataTree, mNumerModify, "numer_");
  ReadModify(dataTree, mDenomModify, "denom_");

  ReadDataInfo(dataTree, mDenomDataInfo, "denom_data_");
  ReadProjInfo(dataTree, mDenomProjInfo, "denom_proj_");
}

//**************************************************************************************************
/**
 * Ratio of data drawn in the plot, given by the numbers of their pad and in it (numerator, denominator or both). They are looked up when
 * the plot is made (Plot::WithRatioInputs); until then their side of the ratio holds only what is set on the ratio.
 */
//**************************************************************************************************
Plot::Pad::Ratio::Ratio(data_ref_t numeratorRef, data_ref_t denominatorRef)
{
  SetNumerRef(numeratorRef);
  SetDenomRef(denominatorRef);
}
Plot::Pad::Ratio::Ratio(data_ref_t numeratorRef, const Data& denominator)
{
  if (denominator.IsRatio()) logger::throw_invalid_argument("The denominator of a ratio cannot be a ratio ({}).", denominator.mName);
  if (denominator.mName.empty()) logger::throw_invalid_argument("The denominator of a ratio needs a name (data source: '{}').", denominator.mDataSource);
  SetNumerRef(numeratorRef);
  mDenomName = denominator.mName;
  mDenomDataSource = denominator.mDataSource;
  mDenomDataInfo = denominator.mDataInfo;
  mDenomProjInfo = denominator.mProjInfo;
  mDenomModify = denominator.mModify;
}
Plot::Pad::Ratio::Ratio(const Data& numerator, data_ref_t denominatorRef)
  : Ratio(numerator, numerator)
{
  mDenomDataSource.clear();
  mDenomDataInfo = {};
  mDenomProjInfo = nullopt;
  mDenomModify = {};
  SetDenomRef(denominatorRef);
}
void Plot::Pad::Ratio::SetNumerRef(data_ref_t reference)
{
  mName = NameOf(reference);
  mNumerRef = reference;
}
void Plot::Pad::Ratio::SetDenomRef(data_ref_t reference)
{
  mDenomName = NameOf(reference);
  mDenomRef = reference;
}
string Plot::Pad::Ratio::NameOf(data_ref_t reference)
{
  const auto& [padID, dataID] = reference;
  if (padID < 1 || padID > std::numeric_limits<uint8_t>::max() || dataID < 1 || dataID > std::numeric_limits<uint16_t>::max()) {
    logger::throw_invalid_argument("A ratio cannot refer to data {} of pad {}: pads and data are numbered from 1.", dataID, padID);
  }
  return fmt::format("data {} of pad {}", dataID, padID);  // names it in messages
}

//**************************************************************************************************
/**
 * The ratio with the data its references found: with their inputs, selections and modifiers, and the look of the numerator. What is set
 * on this ratio goes on top.
 */
//**************************************************************************************************
Plot::Pad::Ratio Plot::Pad::Ratio::WithInputs(const Data* numerator, const Data* denominator) const
{
  Ratio ratio = *this;
  ratio.mNumerRef = nullopt;
  ratio.mDenomRef = nullopt;
  if (numerator) {
    ratio.Data::operator=(Data(*numerator));  // the part of the ratio that is data
    ratio.Data::ApplyStyle(*this);
    if (!mDataSource.empty()) ratio.mDataSource = mDataSource;
    if (mDefinesFrame) ratio.mDefinesFrame = true;
    if (mLegend.label) ratio.mLegend.label = mLegend.label;
    if (mLegend.id) ratio.mLegend.id = mLegend.id;
    if (mStats.format) {  // set together
      ratio.mStats.format = mStats.format;
      ratio.mStats.title = mStats.title;
    }
    if (mStats.box) ratio.mStats.box = mStats.box;
    if (mShiftX) ratio.mShiftX = mShiftX;
    ratio.Modify() = Modify();
    ratio.mNumerModify = numerator->mModify;
    UpdateModify(ratio.mNumerModify, mNumerModify);
    ratio.mDataInfo.Update(mDataInfo);
    if (mProjInfo) ratio.mProjInfo = mProjInfo;
    ratio.mLookOf = mNumerRef;
  }
  if (denominator) {
    ratio.mDenomName = denominator->mName;
    ratio.mDenomDataSource = denominator->mDataSource;
    ratio.mDenomModify = denominator->mModify;
    UpdateModify(ratio.mDenomModify, mDenomModify);
    ratio.mDenomDataInfo = denominator->mDataInfo;
    ratio.mDenomDataInfo.Update(mDenomDataInfo);
    ratio.mDenomProjInfo = (mDenomProjInfo) ? mDenomProjInfo : denominator->mProjInfo;
  } else if (ratio.mDenomDataSource.empty()) {
    ratio.mDenomDataSource = ratio.mDataSource;
  }
  return ratio;
}

//**************************************************************************************************
/**
 * Converts the ratio to a property tree.
 */
//**************************************************************************************************
ptree Plot::Pad::Ratio::GetPropertyTree() const
{
  ptree dataTree = Data::GetPropertyTree();
  dataTree.put("denom_name", mDenomName);
  dataTree.put("denom_data_source", mDenomDataSource);
  dataTree.put("is_correlated", mCorrelated);
  Plot::PutNamed(dataTree, mErrors, "ratio_errors");
  PutModify(dataTree, mNumerModify, "numer_");
  PutModify(dataTree, mDenomModify, "denom_");

  PutDataInfo(dataTree, mDenomDataInfo, "denom_data_");
  PutProjInfo(dataTree, mDenomProjInfo, "denom_proj_");
  // rows of a tree can be selected here for a request made by the data referred to
  if (mNumerRef) {
    dataTree.put("ref_pad_id", mNumerRef->first);
    dataTree.put("ref_data_id", mNumerRef->second);
    if (mDataInfo.dataDims.empty()) PutRowSelection(dataTree, mDataInfo, "data_");
  }
  if (mDenomRef) {
    dataTree.put("denom_ref_pad_id", mDenomRef->first);
    dataTree.put("denom_ref_data_id", mDenomRef->second);
    if (mDenomDataInfo.dataDims.empty()) PutRowSelection(dataTree, mDenomDataInfo, "denom_data_");
  }
  return dataTree;
}

//**************************************************************************************************
/**
 * Sets whether the numerator is a subset of the denominator, which gives binomial errors.
 */
//**************************************************************************************************
auto Plot::Pad::Ratio::SetCorrelated(bool correlated) -> decltype(*this)
{
  mCorrelated = correlated;
  return *this;
}
//**************************************************************************************************
/**
 * Whose errors the ratio carries: both (propagated, the default), only those of the numerator or of the denominator (the other side
 * divides as exact values).
 */
//**************************************************************************************************
auto Plot::Pad::Ratio::SetErrors(ratio_errors_t errors) -> decltype(*this)
{
  mErrors = errors;
  return *this;
}
//**************************************************************************************************
/**
 * Selects what the following modifiers act on: the numerator, the denominator, both or the ratio itself.
 */
//**************************************************************************************************
auto Plot::Pad::Ratio::Numer() -> decltype(*this)
{
  return SelectSide(modified_t::numer);
}
auto Plot::Pad::Ratio::Denom() -> decltype(*this)
{
  return SelectSide(modified_t::denom);
}
auto Plot::Pad::Ratio::Both() -> decltype(*this)
{
  return SelectSide(modified_t::both);
}
auto Plot::Pad::Ratio::Result() -> decltype(*this)
{
  mModMode = modified_t::result;
  return *this;
}
//**************************************************************************************************
/**
 * Selects the inputs the following modifiers act on. One side selected right after another is reported: num = ratio.Numer() and
 * den = ratio.Denom() are the same ratio, so what is called on num then acts on the denominator.
 */
//**************************************************************************************************
auto Plot::Pad::Ratio::SelectSide(modified_t side) -> decltype(*this)
{
  if (mIsSideUnused && mModMode != modified_t::result && mModMode != side) {
    auto name = [](modified_t mode) { return (mode == modified_t::numer) ? "Numer" : (mode == modified_t::denom) ? "Denom"
                                                                                                                 : "Both"; };
    logger::warning("Ratio {}: {}() is followed by {}() without a modifier in between. All variables of a ratio share the side selected last, so further modifiers act on {}, also through a variable set to {}(). Write one side after the other: Numer().RebinX(2).Denom().RebinX(2).",
                    GetName(), name(mModMode), name(side), (side == modified_t::numer) ? "the numerator" : (side == modified_t::denom) ? "the denominator"
                                                                                                                                       : "both",
                    name(mModMode));
  }
  mModMode = side;
  mIsSideUnused = true;
  return *this;
}
//**************************************************************************************************
/**
 * Data selection (projections, profiles, scatter, define, filter, entries) always acts on the inputs.
 * In Result mode it is interpreted as Numer() with a warning, and the mode is switched accordingly.
 */
//**************************************************************************************************
template <typename Select>
auto Plot::Pad::Ratio::SelectInput(const char* call, Select select) -> decltype(*this)
{
  if (mModMode == modified_t::result) {
    logger::warning("Ratio {}: {}() selects input data, it cannot act on the ratio itself; interpreted as Numer().{}(). Write Numer(), Denom() or Both() explicitly.",
                    GetName(), call, call);
    mModMode = modified_t::numer;
  }
  mIsSideUnused = false;
  if (mModMode != modified_t::denom) select();
  if (mModMode == modified_t::denom || mModMode == modified_t::both) {
    // the selection of the denominator is made by Data on the swapped in denominator, as the modifiers (FORWARD_MODIFIER)
    SwapDenominator(true);
    auto swapBack = util::make_scope_guard([this]() { SwapDenominator(true); });
    Quietly(mModMode == modified_t::both, select);  // with Both() the arguments were checked for the numerator already
  }
  return *this;
}
void Plot::Pad::Ratio::SwapDenominator(bool selection)
{
  std::swap(mName, mDenomName);
  if (selection) {
    std::swap(mDataInfo, mDenomDataInfo);
    std::swap(mProjInfo, mDenomProjInfo);
  } else {
    std::swap(Modify(), mDenomModify);
  }
}
//**************************************************************************************************
/**
 * Assignment by references to Data, which may be ratios (plot[1](2) = plot[2](1)): never only the numerator of one of them.
 */
//**************************************************************************************************
Plot::Pad::Data& Plot::Pad::Data::operator=(const Data& other)
{
  if (this == &other) return *this;
  if (IsRatio() != other.IsRatio()) {
    logger::throw_invalid_argument("Cannot replace {} {} by {} {}: a ratio and other data are different kinds of data (add it with {}).", (IsRatio()) ? "the ratio" : "the data", mName,
                                   (other.IsRatio()) ? "the ratio" : "the data", other.mName, (other.IsRatio()) ? "AddRatio" : "AddData");
  }
  if (IsRatio()) {
    static_cast<Ratio&>(*this) = std::move(static_cast<Ratio&>(*other.Clone()));
  } else {
    *this = Data(other);
  }
  return *this;
}
std::shared_ptr<Plot::Pad::Data> Plot::Pad::Ratio::Clone() const
{
  auto clone = std::make_shared<Ratio>(*this);
  clone->mModMode = modified_t::result;
  return clone;
}
auto Plot::Pad::Ratio::Project(const vector<uint8_t>& dims, const vector<tuple<uint8_t, double_t, double_t>>& ranges, optional<range_unit_t> unit) -> decltype(*this)
{
  return SelectInput("Project", [&]() { Data::Project(dims, ranges, unit); });
}
auto Plot::Pad::Ratio::ProjectX() -> decltype(*this)
{
  return SelectInput("ProjectX", [&]() { Data::ProjectX(); });
}
auto Plot::Pad::Ratio::ProjectX(double_t minY, double_t maxY, optional<range_unit_t> unit) -> decltype(*this)
{
  return SelectInput("ProjectX", [&]() { Data::ProjectX(minY, maxY, unit); });
}
auto Plot::Pad::Ratio::ProjectY() -> decltype(*this)
{
  return SelectInput("ProjectY", [&]() { Data::ProjectY(); });
}
auto Plot::Pad::Ratio::ProjectY(double_t minX, double_t maxX, optional<range_unit_t> unit) -> decltype(*this)
{
  return SelectInput("ProjectY", [&]() { Data::ProjectY(minX, maxX, unit); });
}
auto Plot::Pad::Ratio::Profile(const vector<uint8_t>& dims, const vector<tuple<uint8_t, double_t, double_t>>& ranges, optional<range_unit_t> unit) -> decltype(*this)
{
  return SelectInput("Profile", [&]() { Data::Profile(dims, ranges, unit); });
}
auto Plot::Pad::Ratio::Profile(uint8_t averagedAxis, const vector<uint8_t>& dims, const vector<tuple<uint8_t, double_t, double_t>>& ranges, optional<range_unit_t> unit) -> decltype(*this)
{
  return SelectInput("Profile", [&]() { Data::Profile(averagedAxis, dims, ranges, unit); });
}
auto Plot::Pad::Ratio::ProfileX() -> decltype(*this)
{
  return SelectInput("ProfileX", [&]() { Data::ProfileX(); });
}
auto Plot::Pad::Ratio::ProfileX(double_t minY, double_t maxY, optional<range_unit_t> unit) -> decltype(*this)
{
  return SelectInput("ProfileX", [&]() { Data::ProfileX(minY, maxY, unit); });
}
auto Plot::Pad::Ratio::ProfileY() -> decltype(*this)
{
  return SelectInput("ProfileY", [&]() { Data::ProfileY(); });
}
auto Plot::Pad::Ratio::ProfileY(double_t minX, double_t maxX, optional<range_unit_t> unit) -> decltype(*this)
{
  return SelectInput("ProfileY", [&]() { Data::ProfileY(minX, maxX, unit); });
}
auto Plot::Pad::Ratio::Project(std::initializer_list<uint8_t> dims, const vector<tuple<uint8_t, double_t, double_t>>& ranges, optional<range_unit_t> unit) -> decltype(*this)
{
  return Project(vector<uint8_t>(dims), ranges, unit);
}
auto Plot::Pad::Ratio::Profile(std::initializer_list<uint8_t> dims, const vector<tuple<uint8_t, double_t, double_t>>& ranges, optional<range_unit_t> unit) -> decltype(*this)
{
  return Profile(vector<uint8_t>(dims), ranges, unit);
}
auto Plot::Pad::Ratio::Profile(uint8_t averagedAxis, std::initializer_list<uint8_t> dims, const vector<tuple<uint8_t, double_t, double_t>>& ranges, optional<range_unit_t> unit) -> decltype(*this)
{
  return Profile(averagedAxis, vector<uint8_t>(dims), ranges, unit);
}
auto Plot::Pad::Ratio::Project(std::initializer_list<data_dim_t> dataDims, optional<string> weight) -> decltype(*this)
{
  return Project(vector<data_dim_t>(dataDims), weight);
}
auto Plot::Pad::Ratio::Project(const vector<data_dim_t>& dataDims, optional<string> weight) -> decltype(*this)
{
  return SelectInput("Project", [&]() { Data::Project(dataDims, weight); });
}
auto Plot::Pad::Ratio::Project1D(data_dim_t x, optional<string> weight) -> decltype(*this)
{
  return SelectInput("Project1D", [&]() { Data::Project1D(x, weight); });
}
auto Plot::Pad::Ratio::Project2D(data_dim_t x, data_dim_t y, optional<string> weight) -> decltype(*this)
{
  return SelectInput("Project2D", [&]() { Data::Project2D(x, y, weight); });
}
auto Plot::Pad::Ratio::Scatter(const string& x, const string& y) -> decltype(*this)
{
  return SelectInput("Scatter", [&]() { Data::Scatter(x, y); });
}
auto Plot::Pad::Ratio::Scatter(const string& x, const string& y, const string& xErr, const string& yErr) -> decltype(*this)
{
  return SelectInput("Scatter", [&]() { Data::Scatter(x, y, xErr, yErr); });
}
auto Plot::Pad::Ratio::Scatter(const string& x, const string& y, const string& xErrLow, const string& xErrHigh, const string& yErrLow, const string& yErrHigh) -> decltype(*this)
{
  return SelectInput("Scatter", [&]() { Data::Scatter(x, y, xErrLow, xErrHigh, yErrLow, yErrHigh); });
}
auto Plot::Pad::Ratio::Profile(const vector<data_dim_t>& dataDims, const string& profile, optional<string> weight) -> decltype(*this)
{
  return SelectInput("Profile", [&]() { Data::Profile(dataDims, profile, weight); });
}
auto Plot::Pad::Ratio::Profile1D(data_dim_t x, const string& profile, optional<string> weight) -> decltype(*this)
{
  return SelectInput("Profile1D", [&]() { Data::Profile1D(x, profile, weight); });
}
auto Plot::Pad::Ratio::Profile2D(data_dim_t x, data_dim_t y, const string& profile, optional<string> weight) -> decltype(*this)
{
  return SelectInput("Profile2D", [&]() { Data::Profile2D(x, y, profile, weight); });
}
auto Plot::Pad::Ratio::Efficiency1D(data_dim_t x, const string& passed, optional<string> weight) -> decltype(*this)
{
  return SelectInput("Efficiency1D", [&]() { Data::Efficiency1D(x, passed, weight); });
}
auto Plot::Pad::Ratio::Efficiency2D(data_dim_t x, data_dim_t y, const string& passed, optional<string> weight) -> decltype(*this)
{
  return SelectInput("Efficiency2D", [&]() { Data::Efficiency2D(x, y, passed, weight); });
}
auto Plot::Pad::Ratio::Define(const string& key, const string& value) -> decltype(*this)
{
  return SelectInput("Define", [&]() { Data::Define(key, value); });
}
auto Plot::Pad::Ratio::Filter(const string& filter) -> decltype(*this)
{
  return SelectInput("Filter", [&]() { Data::Filter(filter); });
}
auto Plot::Pad::Ratio::Join(const join_tree_t& tree, const vector<string>& keys, const string& alias, bool keepUnmatched) -> decltype(*this)
{
  return SelectInput("Join", [&]() { Data::Join(tree, keys, alias, keepUnmatched); });
}
auto Plot::Pad::Ratio::JoinByIndex(const join_tree_t& tree, const string& indexColumn, const string& alias, bool keepUnmatched) -> decltype(*this)
{
  return SelectInput("JoinByIndex", [&]() { Data::JoinByIndex(tree, indexColumn, alias, keepUnmatched); });
}
auto Plot::Pad::Ratio::Entries(uint32_t nEntries) -> decltype(*this)
{
  return SelectInput("Entries", [&]() { Data::Entries(nEntries); });
}
auto Plot::Pad::Ratio::Entries(uint32_t entryMin, uint32_t entryMax) -> decltype(*this)
{
  return SelectInput("Entries", [&]() { Data::Entries(entryMin, entryMax); });
}

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
// IMPLEMENTATION class Axis
//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------

//**************************************************************************************************
/**
 * Constructor from the name of the axis (X, Y, Z, C).
 */
//**************************************************************************************************
Plot::Pad::Axis::Axis(const char axisName) : Axis()
{
  mName = axisName;
}

//**************************************************************************************************
/**
 * Constructor from property tree.
 */
//**************************************************************************************************
Plot::Pad::Axis::Axis(const ptree& axisTree) : Axis()
{
  try {
    const auto name = get_from_tree<char>(axisTree, "name");
    if (!name) logger::throw_invalid_argument("the axis has no name");
    mName = *name;
  } catch (const std::exception& e) {
    logger::throw_invalid_argument("Could not construct axis from ptree: {}", e.what());
  }

  read_from_tree(axisTree, mAxisFrame.title, "title");
  read_from_tree(axisTree, mRange.min, "range_min");
  read_from_tree(axisTree, mRange.max, "range_max");
  read_from_tree(axisTree, mRoom.belowMin, "room_below_min");
  read_from_tree(axisTree, mRoom.aboveMax, "room_above_max");
  read_from_tree(axisTree, mAxisFrame.numDivisions, "num_divisions");
  read_from_tree(axisTree, mAxisFrame.maxDigits, "max_digits");
  read_from_tree(axisTree, mAxisFrame.scale, "tick_length");
  read_from_tree(axisTree, mAxisFrame.color, "axis_color");
  ReadValid(axisTree, mAxisFrame.alpha, "axis_alpha", CheckAlpha);
  ReadLayout(axisTree, mTitleLayout, "title_", "font", "size");
  read_from_tree(axisTree, mTitleLayout.offset, "title_offset");
  read_from_tree(axisTree, mTitleLayout.center, "title_center");
  ReadLayout(axisTree, mLabelLayout, "label_", "font", "size");
  read_from_tree(axisTree, mLabelLayout.offset, "label_offset");
  read_from_tree(axisTree, mLabelLayout.center, "label_center");
  read_from_tree(axisTree, mLabelLayout.angle, "label_angle");
  read_from_tree(axisTree, mAxisFrame.isLog, "is_log");
  read_from_tree(axisTree, mAxisFrame.isGrid, "is_grid");
  read_from_tree(axisTree, mAxisFrame.isOppositeTicks, "is_opposite_ticks");
  read_from_tree(axisTree, mAxisFrame.isNoExponent, "is_no_exponent");
  read_from_tree(axisTree, mAxisFrame.isMoreLogLabels, "is_more_log_labels");
  read_from_tree(axisTree, mAxisFrame.isMoreLogLabelsIfFew, "is_more_log_labels_if_few");
  read_from_tree(axisTree, mAxisFrame.hideClippedLabels, "hide_clipped_labels");
  read_from_tree(axisTree, mAxisFrame.colorScaleOffset, "color_scale_offset");
  read_from_tree(axisTree, mAxisFrame.colorScaleWidth, "color_scale_width");
  read_from_tree(axisTree, mAxisFrame.tickOrientation, "tick_orientation");
  read_from_tree(axisTree, mAxisFrame.labelValues, "label_values");
  read_from_tree(axisTree, mAxisFrame.labelTexts, "label_texts");
  read_from_tree(axisTree, mAxisFrame.timeFormat, "time_format");
}

//**************************************************************************************************
/**
 * Converts the axis to a property tree.
 */
//**************************************************************************************************
ptree Plot::Pad::Axis::GetPropertyTree() const
{
  ptree axisTree;
  axisTree.put("name", mName);
  put_in_tree(axisTree, mAxisFrame.title, "title");
  put_in_tree(axisTree, mRange.min, "range_min");
  put_in_tree(axisTree, mRange.max, "range_max");
  put_in_tree(axisTree, mRoom.belowMin, "room_below_min");
  put_in_tree(axisTree, mRoom.aboveMax, "room_above_max");
  put_in_tree(axisTree, mAxisFrame.numDivisions, "num_divisions");
  put_in_tree(axisTree, mAxisFrame.maxDigits, "max_digits");
  put_in_tree(axisTree, mAxisFrame.scale, "tick_length");
  put_in_tree(axisTree, mAxisFrame.color, "axis_color");
  put_in_tree(axisTree, mAxisFrame.alpha, "axis_alpha");
  PutLayout(axisTree, mTitleLayout, "title_", "font", "size");
  put_in_tree(axisTree, mTitleLayout.offset, "title_offset");
  put_in_tree(axisTree, mTitleLayout.center, "title_center");
  PutLayout(axisTree, mLabelLayout, "label_", "font", "size");
  put_in_tree(axisTree, mLabelLayout.offset, "label_offset");
  put_in_tree(axisTree, mLabelLayout.center, "label_center");
  put_in_tree(axisTree, mLabelLayout.angle, "label_angle");
  put_in_tree(axisTree, mAxisFrame.isLog, "is_log");
  put_in_tree(axisTree, mAxisFrame.isGrid, "is_grid");
  put_in_tree(axisTree, mAxisFrame.isOppositeTicks, "is_opposite_ticks");
  put_in_tree(axisTree, mAxisFrame.isNoExponent, "is_no_exponent");
  put_in_tree(axisTree, mAxisFrame.isMoreLogLabels, "is_more_log_labels");
  put_in_tree(axisTree, mAxisFrame.isMoreLogLabelsIfFew, "is_more_log_labels_if_few");
  put_in_tree(axisTree, mAxisFrame.hideClippedLabels, "hide_clipped_labels");
  put_in_tree(axisTree, mAxisFrame.colorScaleOffset, "color_scale_offset");
  put_in_tree(axisTree, mAxisFrame.colorScaleWidth, "color_scale_width");
  put_in_tree(axisTree, mAxisFrame.tickOrientation, "tick_orientation");
  put_in_tree(axisTree, mAxisFrame.labelValues, "label_values");
  put_in_tree(axisTree, mAxisFrame.labelTexts, "label_texts");
  put_in_tree(axisTree, mAxisFrame.timeFormat, "time_format");

  return axisTree;
}

//**************************************************************************************************
/**
 * Applies all settings of an axis on top of this axis.
 */
//**************************************************************************************************
void Plot::Pad::Axis::operator+=(const Axis& axis)
{
  mName = axis.mName;
  if (axis.mRange.min) mRange.min = axis.mRange.min;
  if (axis.mRange.max) mRange.max = axis.mRange.max;
  if (axis.mRoom.belowMin) mRoom.belowMin = axis.mRoom.belowMin;
  if (axis.mRoom.aboveMax) mRoom.aboveMax = axis.mRoom.aboveMax;
  if (axis.mAxisFrame.title) mAxisFrame.title = axis.mAxisFrame.title;
  if (axis.mAxisFrame.numDivisions) mAxisFrame.numDivisions = axis.mAxisFrame.numDivisions;
  if (axis.mAxisFrame.maxDigits) mAxisFrame.maxDigits = axis.mAxisFrame.maxDigits;
  if (axis.mAxisFrame.scale) mAxisFrame.scale = axis.mAxisFrame.scale;
  if (axis.mAxisFrame.color) mAxisFrame.color = axis.mAxisFrame.color;
  if (axis.mAxisFrame.alpha) mAxisFrame.alpha = axis.mAxisFrame.alpha;
  if (axis.mAxisFrame.isLog) mAxisFrame.isLog = axis.mAxisFrame.isLog;
  if (axis.mAxisFrame.isGrid) mAxisFrame.isGrid = axis.mAxisFrame.isGrid;
  if (axis.mAxisFrame.isOppositeTicks) mAxisFrame.isOppositeTicks = axis.mAxisFrame.isOppositeTicks;
  if (axis.mAxisFrame.isNoExponent) mAxisFrame.isNoExponent = axis.mAxisFrame.isNoExponent;
  if (axis.mAxisFrame.isMoreLogLabels) mAxisFrame.isMoreLogLabels = axis.mAxisFrame.isMoreLogLabels;
  if (axis.mAxisFrame.isMoreLogLabelsIfFew) mAxisFrame.isMoreLogLabelsIfFew = axis.mAxisFrame.isMoreLogLabelsIfFew;
  if (axis.mAxisFrame.hideClippedLabels) mAxisFrame.hideClippedLabels = axis.mAxisFrame.hideClippedLabels;
  if (axis.mAxisFrame.colorScaleOffset) mAxisFrame.colorScaleOffset = axis.mAxisFrame.colorScaleOffset;
  if (axis.mAxisFrame.colorScaleWidth) mAxisFrame.colorScaleWidth = axis.mAxisFrame.colorScaleWidth;
  mTitleLayout.Update(axis.mTitleLayout);
  if (axis.mTitleLayout.offset) mTitleLayout.offset = axis.mTitleLayout.offset;
  if (axis.mTitleLayout.center) mTitleLayout.center = axis.mTitleLayout.center;
  mLabelLayout.Update(axis.mLabelLayout);
  if (axis.mLabelLayout.offset) mLabelLayout.offset = axis.mLabelLayout.offset;
  if (axis.mLabelLayout.center) mLabelLayout.center = axis.mLabelLayout.center;
  if (axis.mLabelLayout.angle) mLabelLayout.angle = axis.mLabelLayout.angle;
  if (axis.mAxisFrame.timeFormat) mAxisFrame.timeFormat = axis.mAxisFrame.timeFormat;
  if (axis.mAxisFrame.tickOrientation) mAxisFrame.tickOrientation = axis.mAxisFrame.tickOrientation;
  if (axis.mAxisFrame.labelValues && axis.mAxisFrame.labelTexts) {
    mAxisFrame.labelValues = axis.mAxisFrame.labelValues;
    mAxisFrame.labelTexts = axis.mAxisFrame.labelTexts;
  }
}

//**************************************************************************************************
/**
 * User accessors for the axis. A value that cannot be used is reported and ignored.
 */
//**************************************************************************************************
auto Plot::Pad::Axis::SetTitle(const string& title) -> decltype(*this)
{
  mAxisFrame.title = title;
  return *this;
}
auto Plot::Pad::Axis::SetRange(double_t min, double_t max) -> decltype(*this)
{
  bool valid = CheckFinite(min, fmt::format("range minimum of axis {}", mName));
  valid = CheckFinite(max, fmt::format("range maximum of axis {}", mName)) && valid;
  if (!valid) return *this;
  if (min >= max) {
    logger::warning("The range [{}, {}] of axis {} is ignored: its minimum is not below its maximum.", min, max, mName);
    return *this;
  }
  mRange = {min, max};
  return *this;
}
auto Plot::Pad::Axis::SetRange() -> decltype(*this)
{
  mRange = {};
  return *this;
}
auto Plot::Pad::Axis::SetMaxRange(double_t max) -> decltype(*this)
{
  if (CheckFinite(max, fmt::format("range maximum of axis {}", mName))) mRange.max = max;
  return *this;
}
auto Plot::Pad::Axis::SetMinRange(double_t min) -> decltype(*this)
{
  if (CheckFinite(min, fmt::format("range minimum of axis {}", mName))) mRange.min = min;
  return *this;
}
bool Plot::Pad::Axis::CheckRoom(double_t frameFraction, const char* where) const
{
  if (frameFraction >= 0. && frameFraction < 1.) return true;
  logger::warning("The room {} of axis {} ({}) is ignored: it is not a fraction of the frame in [0, 1).", where, mName, frameFraction);
  return false;
}
auto Plot::Pad::Axis::SetRoomAboveMax(double_t frameFraction) -> decltype(*this)
{
  if (CheckRoom(frameFraction, "above the maximum")) mRoom.aboveMax = frameFraction;
  return *this;
}
auto Plot::Pad::Axis::SetRoomBelowMin(double_t frameFraction) -> decltype(*this)
{
  if (CheckRoom(frameFraction, "below the minimum")) mRoom.belowMin = frameFraction;
  return *this;
}
auto Plot::Pad::Axis::SetColor(color_t color) -> decltype(*this)
{
  mAxisFrame.color = color;
  mLabelLayout.color = color;
  mTitleLayout.color = color;
  return *this;
}
auto Plot::Pad::Axis::SetAxisColor(color_t color) -> decltype(*this)
{
  mAxisFrame.color = color;
  return *this;
}
auto Plot::Pad::Axis::SetAxisAlpha(float_t alpha) -> decltype(*this)
{
  if (!Plot::CheckAlpha(alpha, fmt::format("axis alpha of axis {}", mName))) return *this;
  mAxisFrame.alpha = alpha;
  return *this;
}
auto Plot::Pad::Axis::SetNumDivisions(int32_t numDivisions) -> decltype(*this)
{
  mAxisFrame.numDivisions = numDivisions;
  return *this;
}
auto Plot::Pad::Axis::SetMaxDigits(int32_t maxDigits) -> decltype(*this)
{
  // ROOT keeps them as the millions of the divisions (an Int_t); 0 is its default
  if (maxDigits < 0 || maxDigits > 2147) {
    logger::warning("The max digits of axis {} ({}) are ignored: they are outside of 0 (ROOT's default) to 2147.", mName, maxDigits);
    return *this;
  }
  mAxisFrame.maxDigits = maxDigits;
  return *this;
}
auto Plot::Pad::Axis::SetTickLength(float_t tickLength) -> decltype(*this)
{
  if (CheckFinite(tickLength, fmt::format("tick length of axis {}", mName))) mAxisFrame.scale = tickLength;
  return *this;
}
auto Plot::Pad::Axis::SetTitleFont(int16_t font) -> decltype(*this)
{
  if (CheckFont(font, fmt::format("title font of axis {}", mName))) mTitleLayout.style = font;
  return *this;
}
auto Plot::Pad::Axis::SetLabelFont(int16_t font) -> decltype(*this)
{
  if (CheckFont(font, fmt::format("label font of axis {}", mName))) mLabelLayout.style = font;
  return *this;
}
auto Plot::Pad::Axis::SetTitleSize(float_t size) -> decltype(*this)
{
  if (CheckNotNegative(size, fmt::format("title size of axis {}", mName))) mTitleLayout.scale = size;
  return *this;
}
auto Plot::Pad::Axis::SetLabelSize(float_t size) -> decltype(*this)
{
  if (CheckNotNegative(size, fmt::format("label size of axis {}", mName))) mLabelLayout.scale = size;
  return *this;
}
auto Plot::Pad::Axis::SetTitleColor(color_t color) -> decltype(*this)
{
  mTitleLayout.color = color;
  return *this;
}
auto Plot::Pad::Axis::SetLabelColor(color_t color) -> decltype(*this)
{
  mLabelLayout.color = color;
  return *this;
}
auto Plot::Pad::Axis::SetTitleAlpha(float_t alpha) -> decltype(*this)
{
  if (!Plot::CheckAlpha(alpha, fmt::format("title alpha of axis {}", mName))) return *this;
  mTitleLayout.alpha = alpha;
  return *this;
}
auto Plot::Pad::Axis::SetLabelAlpha(float_t alpha) -> decltype(*this)
{
  if (!Plot::CheckAlpha(alpha, fmt::format("label alpha of axis {}", mName))) return *this;
  mLabelLayout.alpha = alpha;
  return *this;
}
auto Plot::Pad::Axis::SetTitleOffset(float_t offset) -> decltype(*this)
{
  if (CheckFinite(offset, fmt::format("title offset of axis {}", mName))) mTitleLayout.offset = offset;
  return *this;
}
auto Plot::Pad::Axis::SetLabelOffset(float_t offset) -> decltype(*this)
{
  if (CheckFinite(offset, fmt::format("label offset of axis {}", mName))) mLabelLayout.offset = offset;
  return *this;
}
auto Plot::Pad::Axis::SetLabelAngle(float_t angle) -> decltype(*this)
{
  if (CheckFinite(angle, fmt::format("label angle of axis {}", mName))) mLabelLayout.angle = angle;
  return *this;
}
auto Plot::Pad::Axis::SetTitleCenter(bool center) -> decltype(*this)
{
  mTitleLayout.center = center;
  return *this;
}
auto Plot::Pad::Axis::SetLabelCenter(bool center) -> decltype(*this)
{
  mLabelLayout.center = center;
  return *this;
}
auto Plot::Pad::Axis::SetLog(bool isLog) -> decltype(*this)
{
  mAxisFrame.isLog = isLog;
  return *this;
}
auto Plot::Pad::Axis::SetGrid(bool isGrid) -> decltype(*this)
{
  mAxisFrame.isGrid = isGrid;
  return *this;
}
auto Plot::Pad::Axis::SetOppositeTicks(bool isOppositeTicks) -> decltype(*this)
{
  mAxisFrame.isOppositeTicks = isOppositeTicks;
  return *this;
}
auto Plot::Pad::Axis::SetNoExponent(bool isNoExponent) -> decltype(*this)
{
  mAxisFrame.isNoExponent = isNoExponent;
  return *this;
}
auto Plot::Pad::Axis::SetMoreLogLabels(bool isMoreLogLabels) -> decltype(*this)
{
  mAxisFrame.isMoreLogLabels = isMoreLogLabels;
  return *this;
}
auto Plot::Pad::Axis::SetMoreLogLabelsIfFew(bool isMoreLogLabelsIfFew) -> decltype(*this)
{
  mAxisFrame.isMoreLogLabelsIfFew = isMoreLogLabelsIfFew;
  return *this;
}
auto Plot::Pad::Axis::SetHideClippedLabels(bool hide) -> decltype(*this)
{
  mAxisFrame.hideClippedLabels = hide;
  return *this;
}
auto Plot::Pad::Axis::SetColorScaleOffset(float_t offset) -> decltype(*this)
{
  if (CheckFinite(offset, fmt::format("colour scale offset of axis {}", mName))) mAxisFrame.colorScaleOffset = offset;
  return *this;
}
auto Plot::Pad::Axis::SetColorScaleWidth(float_t width) -> decltype(*this)
{
  if (CheckNotNegative(width, fmt::format("colour scale width of axis {}", mName))) mAxisFrame.colorScaleWidth = width;
  return *this;
}
auto Plot::Pad::Axis::SetTimeFormat(const string& timeFormat) -> decltype(*this)
{
  mAxisFrame.timeFormat = timeFormat;
  return *this;
}
auto Plot::Pad::Axis::SetLabels(const vector<pair<double_t, string>>& labels) -> decltype(*this)
{
  if (mName && mName != 'X' && mName != 'Y') {  // no name: an axis not of a pad (yet)
    logger::warning("The labels set for axis {} are ignored: values of choice are labelled on the X and Y axis.", mName);
    return *this;
  }
  for (const auto& [value, text] : labels) {
    if (!std::isfinite(value)) {
      logger::warning("The labels set for axis {} are ignored: the value of '{}' is not a finite number.", mName, text);
      return *this;
    }
  }
  vector<double_t> values;
  vector<string> texts;
  for (const auto& [value, text] : labels) {
    values.push_back(value);
    texts.push_back(text);
  }
  mAxisFrame.labelValues = std::move(values);
  mAxisFrame.labelTexts = std::move(texts);
  return *this;
}
auto Plot::Pad::Axis::SetTickOrientation(const string& tickOrientation) -> decltype(*this)
{
  if (tickOrientation != "+" && tickOrientation != "-" && tickOrientation != "+-" && tickOrientation != "-+") {
    logger::warning("The tick orientation '{}' of axis {} is ignored: it is not + (positive side), - (negative side) or +- (both).", tickOrientation, mName);
    return *this;
  }
  mAxisFrame.tickOrientation = tickOrientation;
  return *this;
}

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
// IMPLEMENTATION class PositionSetters
//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------

template <class Derived>
Derived& PositionSetters<Derived>::SetPosition(double_t x, double_t y)
{
  constexpr const char* what = std::is_same_v<Derived, Plot::Pad::ImageBox> ? "image" : "box";
  bool valid = Plot::CheckFinite(x, fmt::format("{} position x", what));
  valid = Plot::CheckFinite(y, fmt::format("{} position y", what)) && valid;
  if (!valid) return static_cast<Derived&>(*this);
  mX = x;
  mY = y;
  mPlacement = nullopt;
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& PositionSetters<Derived>::SetPadCoordinates()
{
  mCoordinateSystem = pad_coordinates;
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& PositionSetters<Derived>::SetFrameCoordinates()
{
  mCoordinateSystem = frame_coordinates;
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& PositionSetters<Derived>::SetUserCoordinates()
{
  mCoordinateSystem = user_coordinates;
  return static_cast<Derived&>(*this);
}
template <class Derived>
Derived& PositionSetters<Derived>::SetAutoPlacement(box_placement_t placement)
{
  mX = nullopt;
  mY = nullopt;
  mPlacement = placement;
  return static_cast<Derived&>(*this);
}
template <class Derived>
void PositionSetters<Derived>::ReadPosition(const ptree& tree)
{
  read_from_tree(tree, mX, "x");
  read_from_tree(tree, mY, "y");
  read_from_tree(tree, mWidth, "w");
  read_from_tree(tree, mHeight, "h");
  Plot::ReadNamed(tree, mCoordinateSystem, "coordinate_system");
  Plot::ReadNamed(tree, mPlacement, "placement");
}
template <class Derived>
void PositionSetters<Derived>::PutPosition(ptree& tree) const
{
  put_in_tree(tree, mX, "x");
  put_in_tree(tree, mY, "y");
  put_in_tree(tree, mWidth, "w");
  put_in_tree(tree, mHeight, "h");
  Plot::PutNamed(tree, mCoordinateSystem, "coordinate_system");
  Plot::PutNamed(tree, mPlacement, "placement");
}

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
// IMPLEMENTATION class Box
//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------

//**************************************************************************************************
/**
 * Constructor from the position.
 */
//**************************************************************************************************
template <typename BoxType>
Plot::Pad::Box<BoxType>::Box(double_t xPos, double_t yPos) : Box()
{
  this->SetAutoPlacement();  // kept if the position is not valid
  this->SetPosition(xPos, yPos);
}

//**************************************************************************************************
/**
 * Constructor from property tree.
 */
//**************************************************************************************************
template <typename BoxType>
Plot::Pad::Box<BoxType>::Box(const ptree& boxTree) : Box()
{
  this->ReadPosition(boxTree);
  this->ReadBorder(boxTree);
  this->ReadFill(boxTree);
  this->ReadText(boxTree);
  read_from_tree(boxTree, mMargin, "margin");
  read_from_tree(boxTree, mLineSpacing, "line_spacing");
}

//**************************************************************************************************
/**
 * Converts the box to a property tree.
 */
//**************************************************************************************************
template <typename BoxType>
ptree Plot::Pad::Box<BoxType>::GetPropertyTree() const
{
  ptree boxTree;
  this->PutPosition(boxTree);
  this->PutBorder(boxTree);
  this->PutFill(boxTree);
  this->PutText(boxTree);
  put_in_tree(boxTree, mMargin, "margin");
  put_in_tree(boxTree, mLineSpacing, "line_spacing");

  return boxTree;
}

//**************************************************************************************************
/**
 * User accessors for the properties shared by all boxes.
 */
//**************************************************************************************************
template <typename BoxType>
BoxType& Plot::Pad::Box<BoxType>::SetSize(double_t width, double_t height)
{
  bool valid = CheckPositive(width, "box width");
  valid = CheckPositive(height, "box height") && valid;
  if (!valid) return *GetThis();
  this->mWidth = width;
  this->mHeight = height;
  return *GetThis();
}

template <typename BoxType>
BoxType& Plot::Pad::Box<BoxType>::SetTransparent()
{
  this->mFill.style = 0;
  return *GetThis();
}

template <typename BoxType>
BoxType& Plot::Pad::Box<BoxType>::SetNoBox()
{
  this->mFill.style = 0;
  this->mBorder.scale = 0.f;
  return *GetThis();
}

template <typename BoxType>
BoxType& Plot::Pad::Box<BoxType>::SetMargin(float_t margin)
{
  if (CheckNotNegative(margin, "box margin")) mMargin = margin;
  return *GetThis();
}

template <typename BoxType>
BoxType& Plot::Pad::Box<BoxType>::SetLineSpacing(float_t lineSpacing)
{
  if (CheckNotNegative(lineSpacing, "line spacing")) mLineSpacing = lineSpacing;
  return *GetThis();
}

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
// IMPLEMENTATION class ImageBox
//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------

//**************************************************************************************************
/**
 * ImageBox constructors. A relative path is taken relative to the current directory, so that it can be stored with the project;
 * a path with environment variables is kept as it is (they are expanded when the plot is drawn).
 */
//**************************************************************************************************
Plot::Pad::ImageBox::ImageBox(double_t xPos, double_t yPos, const string& path) : ImageBox(path)
{
  SetPosition(xPos, yPos);
}
Plot::Pad::ImageBox::ImageBox(const string& path) : mPath(path)
{
  if (path.empty()) logger::throw_invalid_argument("An image needs the path of its file: the path is empty.");
  mPlacement = best_corner;
  const auto expandedPath = expand_path(path);
  if (expandedPath && std::filesystem::path(*expandedPath).is_relative()) mPath = std::filesystem::absolute(*expandedPath).lexically_normal().string();
}
Plot::Pad::ImageBox::ImageBox(const ptree& imageBoxTree)
{
  try {
    mPath = imageBoxTree.get<string>("path");
  } catch (const std::exception& e) {
    logger::throw_invalid_argument("Could not construct image box from ptree: {}", e.what());
  }
  ReadPosition(imageBoxTree);
}

//**************************************************************************************************
/**
 * Converts the image to a property tree.
 */
//**************************************************************************************************
ptree Plot::Pad::ImageBox::GetPropertyTree() const
{
  ptree boxTree;
  boxTree.put("path", mPath);
  PutPosition(boxTree);
  return boxTree;
}

//**************************************************************************************************
/**
 * User accessors for the position and size of the image.
 */
//**************************************************************************************************
auto Plot::Pad::ImageBox::SetWidth(double_t width) -> decltype(*this)
{
  if (CheckPositive(width, "image width")) mWidth = width;
  return *this;
}
auto Plot::Pad::ImageBox::SetHeight(double_t height) -> decltype(*this)
{
  if (CheckPositive(height, "image height")) mHeight = height;
  return *this;
}
//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
// IMPLEMENTATION class TextBox
//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------

//**************************************************************************************************
/**
 * Constructor from the position and text.
 */
//**************************************************************************************************
Plot::Pad::TextBox::TextBox(double_t xPos, double_t yPos, const string& text)
  : Box(xPos, yPos)
{
  SetText(text);
}
Plot::Pad::TextBox::TextBox(double_t xPos, double_t yPos, const vector<string>& lines)
  : Box(xPos, yPos)
{
  SetText(lines);
}

//**************************************************************************************************
/**
 * Constructor of an automatically placed text.
 */
//**************************************************************************************************
Plot::Pad::TextBox::TextBox(const string& text) : Box()
{
  SetText(text);
  SetAutoPlacement();
}
Plot::Pad::TextBox::TextBox(const vector<string>& lines) : Box()
{
  SetText(lines);
  SetAutoPlacement();
}

//**************************************************************************************************
/**
 * Constructor from property tree.
 */
//**************************************************************************************************
Plot::Pad::TextBox::TextBox(const ptree& textBoxTree) : Box(textBoxTree)
{
  try {
    SetText(textBoxTree.get<string>("text"));
  } catch (const std::exception& e) {
    logger::throw_invalid_argument("Could not construct text box from ptree: {}", e.what());
  }
  read_from_tree(textBoxTree, mTextAlign, "text_align");
}

//**************************************************************************************************
/**
 * Converts the text box to a property tree.
 */
//**************************************************************************************************
ptree Plot::Pad::TextBox::GetPropertyTree() const
{
  ptree boxTree = Box::GetPropertyTree();
  boxTree.put("text", mText);
  put_in_tree(boxTree, mTextAlign, "text_align");
  return boxTree;
}

//**************************************************************************************************
/**
 * Sets the text, as one text or line by line.
 */
//**************************************************************************************************
auto Plot::Pad::TextBox::SetText(const string& text) -> decltype(*this)
{
  mText = text;
  return *this;
}
auto Plot::Pad::TextBox::SetText(const vector<string>& lines) -> decltype(*this)
{
  mText = join_strings(lines, "\n");
  return *this;
}
auto Plot::Pad::TextBox::SetText(std::initializer_list<string> lines) -> decltype(*this)
{
  return SetText(vector<string>(lines));
}

//**************************************************************************************************
/**
 * The lines of the text, and the data numbers in its placeholders.
 */
//**************************************************************************************************
vector<string> Plot::Pad::TextBox::GetLines() const
{
  // an empty text is one empty line
  return (mText.empty()) ? vector<string>{""} : util::split_string(mText, '\n');
}
bool Plot::Pad::TextBox::RefersToOtherPads() const
{
  return NamesOtherPads(mText);
}
void Plot::Pad::TextBox::ShiftDataIDs(uint16_t offset)
{
  ShiftPlaceholders(mText, offset);
}
void Plot::Pad::TextBox::ShiftDataIDsOfPads(const std::map<uint8_t, uint16_t>& offsets)
{
  ShiftPlaceholdersOfPads(mText, offsets);
}

//**************************************************************************************************
/**
 * Sets the text alignment as in ROOT: the tens for left, centre and right, the units for bottom, middle and top. A digit of 0 is the
 * default (left, middle).
 */
//**************************************************************************************************
auto Plot::Pad::TextBox::SetTextAlign(int16_t align) -> decltype(*this)
{
  if (align < 0 || align / 10 > 3 || align % 10 > 3) {
    logger::warning("The text alignment ({}) is ignored: its tens must be 1-3 (left, centre, right), its units 1-3 (bottom, middle, top), 0 for the default (left, middle).", align);
    return *this;
  }
  int16_t hAlign = (align / 10) * 10;
  int16_t vAlign = align % 10;
  if (!hAlign) hAlign = kHAlignLeft;
  if (!vAlign) vAlign = kVAlignCenter;
  mTextAlign = hAlign + vAlign;
  return *this;
}

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
// IMPLEMENTATION class StatsBox
//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------

//**************************************************************************************************
/**
 * Constructor of an automatically placed box, as without settings.
 */
//**************************************************************************************************
Plot::Pad::StatsBox::StatsBox() : Box()
{
  SetAutoPlacement();
}

//**************************************************************************************************
/**
 * Constructor from property tree.
 */
//**************************************************************************************************
Plot::Pad::StatsBox::StatsBox(const ptree& statsBoxTree) : Box(statsBoxTree)
{
}

//**************************************************************************************************
/**
 * Converts the statistics box to a property tree.
 */
//**************************************************************************************************
ptree Plot::Pad::StatsBox::GetPropertyTree() const
{
  return Box::GetPropertyTree();
}

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
// IMPLEMENTATION class LegendBox
//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------

//**************************************************************************************************
/**
 * Constructor from the position and title.
 */
//**************************************************************************************************
Plot::Pad::LegendBox::LegendBox(double_t xPos, double_t yPos, const optional<string>& title)
  : Box(xPos, yPos), mTitle{title}
{
}

//**************************************************************************************************
/**
 * Constructor of an automatically placed legend.
 */
//**************************************************************************************************
Plot::Pad::LegendBox::LegendBox(const optional<string>& title) : Box(), mTitle{title}
{
  SetAutoPlacement();
}

//**************************************************************************************************
/**
 * Constructor from property tree.
 */
//**************************************************************************************************
Plot::Pad::LegendBox::LegendBox(const ptree& legendBoxTree) : Box(legendBoxTree)
{
  read_from_tree(legendBoxTree, mTitle, "title");
  if (const auto numColumns = get_from_tree<uint8_t>(legendBoxTree, "num_columns")) {
    SetNumColumns(*numColumns);
  }
  read_from_tree(legendBoxTree, mColumnSpacing, "column_spacing");
  read_from_tree(legendBoxTree, mOrderTopDown, "order_top_down");
  read_from_tree(legendBoxTree, mSymbolElementsDefault, "default_symbol_elements");
  ReadLayout(legendBoxTree, mMarkerDefault, "default_marker_", "style", "size");
  ReadLayout(legendBoxTree, mLineDefault, "default_line_", "style", "width");
  ReadLayout(legendBoxTree, mFillDefault, "default_fill_", "style");
  read_from_tree(legendBoxTree, mSymbolColScale, "symbol_col_scale");

  for (const auto& content : legendBoxTree) {
    if (content.first == "ENTRY") mLegendEntriesUser.emplace_back(content.second);
  }
}

//**************************************************************************************************
/**
 * Converts the legend to a property tree.
 */
//**************************************************************************************************
ptree Plot::Pad::LegendBox::GetPropertyTree() const
{
  ptree legendBoxTree = Box::GetPropertyTree();
  put_in_tree(legendBoxTree, mTitle, "title");
  put_in_tree(legendBoxTree, mNumColumns, "num_columns");
  put_in_tree(legendBoxTree, mColumnSpacing, "column_spacing");
  put_in_tree(legendBoxTree, mOrderTopDown, "order_top_down");
  put_in_tree(legendBoxTree, mSymbolElementsDefault, "default_symbol_elements");
  PutLayout(legendBoxTree, mMarkerDefault, "default_marker_", "style", "size");
  PutLayout(legendBoxTree, mLineDefault, "default_line_", "style", "width");
  PutLayout(legendBoxTree, mFillDefault, "default_fill_", "style");
  put_in_tree(legendBoxTree, mSymbolColScale, "symbol_col_scale");

  for (const auto& legendEntry : mLegendEntriesUser) {
    legendBoxTree.add_child("ENTRY", legendEntry.GetPropertyTree());  // repeated key: the order of the rows is kept
  }

  return legendBoxTree;
}

//**************************************************************************************************
/**
 * User accessors for the rows and the look of the legend.
 */
//**************************************************************************************************
Plot::Pad::LegendEntry& Plot::Pad::LegendBox::AddEntry(const string& label)
{
  return mLegendEntriesUser.emplace_back(LegendEntry(label));
}

Plot::Pad::LegendEntry& Plot::Pad::LegendBox::AddDataEntry(uint8_t padID, uint16_t dataID)
{
  if (padID == 0 || dataID == 0) {
    logger::warning("AddDataEntry({}, {}) is ignored: pads and data are numbered from 1.", padID, dataID);
    static thread_local LegendEntry ignored;  // what is set on it goes nowhere
    ignored = LegendEntry();
    return ignored;
  }
  LegendEntry& entry = mLegendEntriesUser.emplace_back(LegendEntry(nullopt, dataID));
  entry.mRefPadID = padID;
  return entry;
}

bool Plot::Pad::LegendBox::HasForeignRows() const
{
  // also a title or a row without data whose text names data of another pad (<mean:1@2>), as a text does
  if (mTitle && NamesOtherPads(*mTitle)) return true;
  return std::any_of(mLegendEntriesUser.begin(), mLegendEntriesUser.end(), [](const LegendEntry& entry) { return entry.mRefPadID.has_value() || (!entry.mRefDataID && entry.mLabel && NamesOtherPads(*entry.mLabel)); });
}

auto Plot::Pad::LegendBox::SetTitle(const string& title) -> decltype(*this)
{
  mTitle = title;
  return *this;
}

auto Plot::Pad::LegendBox::SetNumColumns(uint8_t numColumns) -> decltype(*this)
{
  if (CheckCount(numColumns, "number of legend columns")) mNumColumns = numColumns;
  return *this;
}

auto Plot::Pad::LegendBox::SetColumnSpacing(float_t spacing) -> decltype(*this)
{
  if (CheckNotNegative(spacing, "legend column spacing")) mColumnSpacing = spacing;
  return *this;
}

auto Plot::Pad::LegendBox::SetOrderTopDown(bool topDown) -> decltype(*this)
{
  mOrderTopDown = topDown;
  return *this;
}

auto Plot::Pad::LegendBox::SetDefaultSymbolElements(const string& symbolElements) -> decltype(*this)
{
  if (LegendEntry::CheckSymbolElements(symbolElements)) mSymbolElementsDefault = symbolElements;
  return *this;
}

auto Plot::Pad::LegendBox::SetDefaultColor(color_t color) -> decltype(*this)
{
  mLineDefault.color = color;
  mMarkerDefault.color = color;
  mFillDefault.color = color;
  return *this;
}

auto Plot::Pad::LegendBox::SetDefaultAlpha(float_t alpha) -> decltype(*this)
{
  if (!Plot::CheckAlpha(alpha, "legend default alpha")) return *this;
  mLineDefault.alpha = alpha;
  mMarkerDefault.alpha = alpha;
  mFillDefault.alpha = alpha;
  return *this;
}

auto Plot::Pad::LegendBox::SetDefaultLineColor(color_t color) -> decltype(*this)
{
  mLineDefault.color = color;
  return *this;
}

auto Plot::Pad::LegendBox::SetDefaultLineAlpha(float_t alpha) -> decltype(*this)
{
  mLineDefault.SetAlpha(alpha, "legend default line");
  return *this;
}

auto Plot::Pad::LegendBox::SetDefaultLineStyle(int16_t style) -> decltype(*this)
{
  mLineDefault.style = style;
  return *this;
}

auto Plot::Pad::LegendBox::SetDefaultLineWidth(float_t width) -> decltype(*this)
{
  mLineDefault.SetWidth(width, "legend default line");
  return *this;
}

auto Plot::Pad::LegendBox::SetDefaultMarkerColor(color_t color) -> decltype(*this)
{
  mMarkerDefault.color = color;
  return *this;
}

auto Plot::Pad::LegendBox::SetDefaultMarkerAlpha(float_t alpha) -> decltype(*this)
{
  mMarkerDefault.SetAlpha(alpha, "legend default marker");
  return *this;
}

auto Plot::Pad::LegendBox::SetDefaultMarkerStyle(int16_t style) -> decltype(*this)
{
  mMarkerDefault.SetMarkerStyle(style, "legend default marker");
  return *this;
}

auto Plot::Pad::LegendBox::SetDefaultMarkerSize(float_t size) -> decltype(*this)
{
  mMarkerDefault.SetMarkerSize(size, "legend default marker");
  return *this;
}

auto Plot::Pad::LegendBox::SetDefaultFillColor(color_t color) -> decltype(*this)
{
  mFillDefault.color = color;
  return *this;
}

auto Plot::Pad::LegendBox::SetDefaultFillAlpha(float_t alpha) -> decltype(*this)
{
  mFillDefault.SetAlpha(alpha, "legend default fill");
  return *this;
}

auto Plot::Pad::LegendBox::SetDefaultFillStyle(int16_t style) -> decltype(*this)
{
  mFillDefault.style = style;
  return *this;
}

auto Plot::Pad::LegendBox::SetSymbolColScale(float_t scale) -> decltype(*this)
{
  if (CheckNotNegative(scale, "legend symbol column scale")) mSymbolColScale = scale;
  return *this;
}

//**************************************************************************************************
/**
 * Adds the row of a data item (dataID: its number in the pad), with the appearance the user set for it.
 */
//**************************************************************************************************
void Plot::Pad::LegendBox::AddDataRow(const string& label, uint16_t dataID, const optional<LegendEntry>& appearance)
{
  LegendEntry& entry = mLegendEntries.emplace_back(LegendEntry(label, dataID));
  if (appearance) entry += *appearance;  // with a place of its own among the rows (by default the place of the data)
}

//**************************************************************************************************
/**
 * Shifts the data the rows refer to, when the pad is added to a pad whose data come first.
 */
//**************************************************************************************************
void Plot::Pad::LegendBox::ShiftDataIDs(uint16_t offset)
{
  // the placeholders of the title and of rows without data name data as those of texts do
  if (mTitle) ShiftPlaceholders(*mTitle, offset);
  for (auto& entry : mLegendEntriesUser) {
    if (!entry.mRefDataID && entry.mLabel) ShiftPlaceholders(*entry.mLabel, offset);
    if (!entry.mRefPadID) {  // rows for the data of another pad keep their numbers
      if (entry.mRefDataID) *entry.mRefDataID += offset;
      entry.ShiftSymbolOf(offset);
    }
    entry.ShiftPosition(offset);
  }
}
void Plot::Pad::LegendBox::ShiftDataIDsOfPads(const std::map<uint8_t, uint16_t>& offsets)
{
  if (mTitle) ShiftPlaceholdersOfPads(*mTitle, offsets);
  for (auto& entry : mLegendEntriesUser) {
    if (!entry.mRefDataID && entry.mLabel) ShiftPlaceholdersOfPads(*entry.mLabel, offsets);
    if (!entry.mRefPadID) continue;
    const auto offset = offsets.find(*entry.mRefPadID);
    if (offset == offsets.end()) continue;
    if (entry.mRefDataID) *entry.mRefDataID += offset->second;
    entry.ShiftSymbolOf(offset->second);
  }
}

//**************************************************************************************************
/**
 * Puts the rows added with AddEntry between the rows of the data (nData: number of data in the pad).
 * The rows of the data are in the order of the data unless placed with their legend entry; a row is at the top, before or after the place
 * of a data item (whether or not it has a row in this legend), a row added by the user by default at the end. Rows at the same place:
 * the rows of the data first (in the order of the data), then the rows added by the user in the order in which they were added.
 */
//**************************************************************************************************
void Plot::Pad::LegendBox::MergeLegendEntries(uint16_t nData)
{
  constexpr int32_t atEnd = std::numeric_limits<int32_t>::max();
  vector<pair<pair<int32_t, int32_t>, LegendEntry>> rows;  // (data the row is at, before/at/after it), row
  auto placeOf = [nData](const LegendEntry& entry, pair<int32_t, int32_t> unplaced) -> pair<int32_t, int32_t> {
    if (!entry.mPosition) return unplaced;
    if (entry.mPosition == LegendEntry::position_t::top) return {0, 0};
    if (entry.mPositionDataID < 1 || entry.mPositionDataID > nData) {
      logger::warning("Legend entry '{}' is placed relative to data {}, but the pad has {} data.", entry.mLabel.value_or(""), entry.mPositionDataID, nData);
    }
    return {entry.mPositionDataID, (entry.mPosition == LegendEntry::position_t::before) ? 0 : 2};
  };
  for (const auto& entry : mLegendEntries) {
    rows.push_back({placeOf(entry, {*entry.mRefDataID, 1}), entry});
  }
  for (const auto& entry : mLegendEntriesUser) {
    rows.push_back({placeOf(entry, {atEnd, 0}), entry});
  }
  std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
  mLegendEntries.clear();
  for (auto& [place, entry] : rows) {
    mLegendEntries.push_back(std::move(entry));
  }
}

//**************************************************************************************************
/**
 * Constructor from the label, the data and the symbol of the row.
 */
//**************************************************************************************************
Plot::Pad::LegendEntry::LegendEntry(const optional<string>& label, const optional<uint16_t>& refDataID, const optional<string>& symbolElements)
{
  mLabel = label;
  mRefDataID = refDataID;
  mSymbolElements = symbolElements;
}

//**************************************************************************************************
/**
 * Constructor from property tree.
 */
//**************************************************************************************************
Plot::Pad::LegendEntry::LegendEntry(const ptree& legendEntryTree)
{
  read_from_tree(legendEntryTree, mLabel, "label");
  read_from_tree(legendEntryTree, mRefDataID, "ref_data_id");
  read_from_tree(legendEntryTree, mRefPadID, "ref_pad_id");
  read_from_tree(legendEntryTree, mSymbolElements, "symbol_elements");
  mSymbolOf = get_from_tree<vector<uint16_t>>(legendEntryTree, "symbol_of").value_or(vector<uint16_t>{});
  ReadNamed(legendEntryTree, mPosition, "position");
  if (mPosition && *mPosition != position_t::top) {
    // before or after the data numbered by position_data (from 1)
    const auto dataID = get_from_tree<uint16_t>(legendEntryTree, "position_data").value_or(0);
    if (dataID) {
      mPositionDataID = dataID;
    } else {
      mPosition = nullopt;
    }
  }
  ReadFill(legendEntryTree);
  ReadLine(legendEntryTree);
  ReadMarker(legendEntryTree);
  ReadText(legendEntryTree);
}

//**************************************************************************************************
/**
 * Converts the legend row to a property tree.
 */
//**************************************************************************************************
ptree Plot::Pad::LegendEntry::GetPropertyTree() const
{
  ptree legendEntryTree;
  put_in_tree(legendEntryTree, mLabel, "label");
  put_in_tree(legendEntryTree, mRefDataID, "ref_data_id");
  put_in_tree(legendEntryTree, mRefPadID, "ref_pad_id");
  put_in_tree(legendEntryTree, mSymbolElements, "symbol_elements");
  if (!mSymbolOf.empty()) put_in_tree(legendEntryTree, optional(mSymbolOf), "symbol_of");
  if (mPosition) {
    PutNamed(legendEntryTree, mPosition, "position");
    if (mPosition != position_t::top) put_value(legendEntryTree, "position_data", mPositionDataID);
  }
  PutFill(legendEntryTree);
  PutLine(legendEntryTree);
  PutMarker(legendEntryTree);
  PutText(legendEntryTree);
  return legendEntryTree;
}

//**************************************************************************************************
/**
 * Applies all settings of a legend row on top of this row.
 */
//**************************************************************************************************
void Plot::Pad::LegendEntry::operator+=(
  const Plot::Pad::LegendEntry& legendEntry)
{
  if (legendEntry.mSymbolElements) this->mSymbolElements = legendEntry.mSymbolElements;
  if (!legendEntry.mSymbolOf.empty()) this->mSymbolOf = legendEntry.mSymbolOf;
  if (legendEntry.mLabel) this->mLabel = legendEntry.mLabel;
  if (legendEntry.mRefDataID) this->mRefDataID = legendEntry.mRefDataID;
  if (legendEntry.mRefPadID) this->mRefPadID = legendEntry.mRefPadID;
  if (legendEntry.mPosition) {
    mPosition = legendEntry.mPosition;
    mPositionDataID = legendEntry.mPositionDataID;
  }
  mMarker.Update(legendEntry.mMarker);
  mLine.Update(legendEntry.mLine);
  mFill.Update(legendEntry.mFill);
  mText.Update(legendEntry.mText);
}

//**************************************************************************************************
/**
 * Shifts the data the position refers to.
 */
//**************************************************************************************************
void Plot::Pad::LegendEntry::ShiftPosition(uint16_t offset)
{
  if (mPosition && mPosition != position_t::top) mPositionDataID += offset;
}
// the data whose symbols are added are in the pad of the row's data
void Plot::Pad::LegendEntry::ShiftSymbolOf(uint16_t offset)
{
  for (auto& dataID : mSymbolOf)
    dataID += offset;
}

//**************************************************************************************************
/**
 * User accessors for the label, symbol, position and look of the row.
 */
//**************************************************************************************************
auto Plot::Pad::LegendEntry::SetLabel(const string& label) -> decltype(*this)
{
  mLabel = label;
  return *this;
}

bool Plot::Pad::LegendEntry::CheckDataID(uint16_t dataID, const char* setter)
{
  if (dataID == 0) logger::warning("{}(0) is ignored: data are numbered from 1.", setter);
  return dataID != 0;
}
auto Plot::Pad::LegendEntry::SetRefData(uint16_t refDataID) -> decltype(*this)
{
  if (CheckDataID(refDataID, "SetRefData")) mRefDataID = refDataID;
  return *this;
}
auto Plot::Pad::LegendEntry::AddSymbolOf(uint16_t dataID) -> decltype(*this)
{
  if (CheckDataID(dataID, "AddSymbolOf")) mSymbolOf.push_back(dataID);
  return *this;
}
auto Plot::Pad::LegendEntry::AddSymbolOf(const vector<uint16_t>& dataIDs) -> decltype(*this)
{
  for (uint16_t dataID : dataIDs)
    AddSymbolOf(dataID);
  return *this;
}

// the letters of the symbol of a legend row (TLegendEntry): L line, P marker, F fill, E error bars
bool Plot::Pad::LegendEntry::CheckSymbolElements(const string& symbolElements)
{
  if (symbolElements.find_first_not_of("LPFElpfe") != string::npos) {
    logger::warning("The legend symbol '{}' is ignored: it contains letters other than L (line), P (marker), F (fill) and E (error bars).", symbolElements);
    return false;
  }
  return true;
}
auto Plot::Pad::LegendEntry::SetSymbolElements(const string& symbolElements) -> decltype(*this)
{
  if (CheckSymbolElements(symbolElements)) mSymbolElements = symbolElements;
  return *this;
}

auto Plot::Pad::LegendEntry::AtTop() -> decltype(*this)
{
  mPosition = position_t::top;
  mPositionDataID = 0;
  return *this;
}

auto Plot::Pad::LegendEntry::BeforeData(uint16_t dataID) -> decltype(*this)
{
  if (CheckDataID(dataID, "BeforeData")) {
    mPosition = position_t::before;
    mPositionDataID = dataID;
  }
  return *this;
}

auto Plot::Pad::LegendEntry::AfterData(uint16_t dataID) -> decltype(*this)
{
  if (CheckDataID(dataID, "AfterData")) {
    mPosition = position_t::after;
    mPositionDataID = dataID;
  }
  return *this;
}

auto Plot::Pad::LegendEntry::SetColor(color_t color) -> decltype(*this)
{
  mMarker.color = color;
  mLine.color = color;
  mFill.color = color;
  return *this;
}

auto Plot::Pad::LegendEntry::SetAlpha(float_t alpha) -> decltype(*this)
{
  if (!Plot::CheckAlpha(alpha, "legend entry alpha")) return *this;
  mMarker.alpha = alpha;
  mLine.alpha = alpha;
  mFill.alpha = alpha;
  return *this;
}

//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------
// IMPLEMENTATION class Shape
//--------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------

//**************************************************************************************************
/**
 * Constructor from the kind of the shape and its coordinates.
 */
//**************************************************************************************************
Plot::Pad::Shape::Shape(kind_t kind, const vector<double_t>& coordinates) : mKind(kind), mCoordinates(coordinates)
{
  const bool finite = std::all_of(coordinates.begin(), coordinates.end(), [](double_t value) { return std::isfinite(value); });
  if (!finite) {
    logger::warning("This {} has a position that is not a finite number: it is not drawn.", KindLabel(kind));
  }
}

//**************************************************************************************************
/**
 * The name of a kind of shape in messages.
 */
//**************************************************************************************************
string Plot::Pad::Shape::KindLabel(kind_t kind)
{
  if (kind == kind_t::region_x) return "region X";
  if (kind == kind_t::region_y) return "region Y";
  string label = enum_name(kind);
  std::replace(label.begin(), label.end(), '_', ' ');
  return label;
}

//**************************************************************************************************
/**
 * The kind, coordinate system and number of a shape, packed into the unique id of the object drawn for it, and read back from there
 * (nullopt for objects that are no shapes).
 */
//**************************************************************************************************
uint32_t Plot::Pad::Shape::EncodeDrawnID(const drawn_id_t& id)
{
  // bit 24 marks a shape (other objects keep 0); kind in bits 16-23, coordinate system in bits 14-15, number in bits 0-13
  return (1u << 24) | (static_cast<uint32_t>(id.kind) << 16) | (static_cast<uint32_t>(id.coordinates) << 14) | (id.number & 0x3FFFu);
}

optional<Plot::Pad::Shape::drawn_id_t> Plot::Pad::Shape::DecodeDrawnID(uint32_t uniqueID)
{
  if ((uniqueID >> 24) != 1u || ((uniqueID >> 16) & 0xFFu) > static_cast<uint32_t>(kind_t::polygon) || ((uniqueID >> 14) & 3u) > static_cast<uint32_t>(user_coordinates)) return nullopt;
  return drawn_id_t{static_cast<kind_t>((uniqueID >> 16) & 0xFFu), static_cast<uint16_t>(uniqueID & 0x3FFFu), static_cast<coordinates_t>((uniqueID >> 14) & 3u)};
}

//**************************************************************************************************
/**
 * Constructor from property tree.
 */
//**************************************************************************************************
Plot::Pad::Shape::Shape(const ptree& shapeTree)
{
  if (auto kind = enum_from_name<kind_t>(shapeTree.get<string>("kind", ""))) mKind = *kind;
  optional<vector<double_t>> coordinates;
  read_from_tree(shapeTree, coordinates, "coordinates");
  if (coordinates) mCoordinates = *coordinates;
  ReadNamed(shapeTree, mCoordinateSystem, "coordinate_system");
  ReadNamed(shapeTree, mLayer, "layer");
  read_from_tree(shapeTree, mArrowHead, "arrow_head");
  ReadValid(shapeTree, mArrowSize, "arrow_size", CheckNotNegative);
  optional<double_t> phiMin;
  optional<double_t> phiMax;
  read_from_tree(shapeTree, phiMin, "arc_min");
  read_from_tree(shapeTree, phiMax, "arc_max");
  if (phiMin && phiMax) mArc = {*phiMin, *phiMax};
  ReadValid(shapeTree, mRotation, "rotation", CheckFinite);
  ReadLine(shapeTree);
  ReadFill(shapeTree);
}

//**************************************************************************************************
/**
 * Converts the shape to a property tree.
 */
//**************************************************************************************************
ptree Plot::Pad::Shape::GetPropertyTree() const
{
  ptree shapeTree;
  shapeTree.put("kind", enum_name(mKind));
  put_in_tree(shapeTree, optional<vector<double_t>>(mCoordinates), "coordinates");
  PutNamed(shapeTree, mCoordinateSystem, "coordinate_system");
  PutNamed(shapeTree, mLayer, "layer");
  put_in_tree(shapeTree, mArrowHead, "arrow_head");
  put_in_tree(shapeTree, mArrowSize, "arrow_size");
  if (mArc) {
    put_value(shapeTree, "arc_min", mArc->first);
    put_value(shapeTree, "arc_max", mArc->second);
  }
  put_in_tree(shapeTree, mRotation, "rotation");
  PutLine(shapeTree);
  PutFill(shapeTree);
  return shapeTree;
}

//**************************************************************************************************
/**
 * User accessors for the coordinate system, drawing order and form of the shape.
 */
//**************************************************************************************************
auto Plot::Pad::Shape::SetPadCoordinates() -> decltype(*this)
{
  mCoordinateSystem = pad_coordinates;
  return *this;
}
auto Plot::Pad::Shape::SetFrameCoordinates() -> decltype(*this)
{
  mCoordinateSystem = frame_coordinates;
  return *this;
}
auto Plot::Pad::Shape::SetUserCoordinates() -> decltype(*this)
{
  mCoordinateSystem = user_coordinates;
  return *this;
}
auto Plot::Pad::Shape::SetBehindData() -> decltype(*this)
{
  mLayer = layer_t::behind_data;
  return *this;
}
auto Plot::Pad::Shape::SetOnTop() -> decltype(*this)
{
  mLayer = layer_t::on_top;
  return *this;
}
void Plot::Pad::Shape::WarnUnless(kind_t kind, const char* setter, const char* shapes, const char* adder) const
{
  if (mKind != kind) logger::warning("{} has an effect only on {} ({}): ignored on this {}.", setter, shapes, adder, KindLabel(mKind));
}
auto Plot::Pad::Shape::SetArrowHead(const string& style) -> decltype(*this)
{
  WarnUnless(kind_t::arrow, "SetArrowHead", "arrows", "Pad::AddArrow");
  mArrowHead = style;
  return *this;
}
auto Plot::Pad::Shape::SetArrowSize(float_t size) -> decltype(*this)
{
  WarnUnless(kind_t::arrow, "SetArrowSize", "arrows", "Pad::AddArrow");
  if (CheckNotNegative(size, "arrow size")) mArrowSize = size;
  return *this;
}
auto Plot::Pad::Shape::SetArc(double_t phiMin, double_t phiMax) -> decltype(*this)
{
  WarnUnless(kind_t::ellipse, "SetArc", "ellipses", "Pad::AddEllipse");
  bool valid = CheckFinite(phiMin, "start angle of the arc");
  valid = CheckFinite(phiMax, "end angle of the arc") && valid;
  if (valid) mArc = {phiMin, phiMax};
  return *this;
}
auto Plot::Pad::Shape::SetRotation(double_t theta) -> decltype(*this)
{
  WarnUnless(kind_t::ellipse, "SetRotation", "ellipses", "Pad::AddEllipse");
  if (CheckFinite(theta, "rotation angle")) mRotation = theta;
  return *this;
}

//**************************************************************************************************
/**
 * Instantiates the templates of the boxes and setter groups.
 */
//**************************************************************************************************
template class Plot::Pad::Box<Plot::Pad::TextBox>;
template class Plot::Pad::Box<Plot::Pad::StatsBox>;
template class Plot::Pad::Box<Plot::Pad::LegendBox>;
template class PositionSetters<Plot::Pad::TextBox>;
template class PositionSetters<Plot::Pad::StatsBox>;
template class PositionSetters<Plot::Pad::LegendBox>;
template class PositionSetters<Plot::Pad::ImageBox>;
template class MarkerSetters<Plot::Pad::Data>;
template class MarkerSetters<Plot::Pad::LegendEntry>;
template class LineSetters<Plot::Pad::Data>;
template class LineSetters<Plot::Pad::LegendEntry>;
template class LineSetters<Plot::Pad::Shape>;
template class FillSetters<Plot>;
template class FillSetters<Plot::Pad>;
template class FillSetters<Plot::Pad::Data>;
template class FillSetters<Plot::Pad::LegendEntry>;
template class FillSetters<Plot::Pad::TextBox>;
template class FillSetters<Plot::Pad::StatsBox>;
template class FillSetters<Plot::Pad::LegendBox>;
template class FillSetters<Plot::Pad::Shape>;
template class TextSetters<Plot::Pad::LegendEntry>;
template class TextSetters<Plot::Pad::TextBox>;
template class TextSetters<Plot::Pad::StatsBox>;
template class TextSetters<Plot::Pad::LegendBox>;
template class BorderSetters<Plot::Pad::TextBox>;
template class BorderSetters<Plot::Pad::StatsBox>;
template class BorderSetters<Plot::Pad::LegendBox>;

}  // end namespace SciRooPlot

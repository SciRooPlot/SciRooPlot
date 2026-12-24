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

#include "SciRooPlot/Logger.h"
#include "SciRooPlot/PanelLayout.h"
#include "SciRooPlot/Plot.h"
#include "SciRooPlot/PlotManager.h"

#include <TDirectory.h>
#include <TEfficiency.h>
#include <TEnum.h>
#include <TEnumConstant.h>
#include <TF1.h>
#include <TF2.h>
#include <TGraph2D.h>
#include <TGraphErrors.h>
#include <TH1.h>
#include <TH2.h>
#include <TH3.h>
#include <TSystem.h>
#include <TTree.h>

#include <pybind11/functional.h>
#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <algorithm>
#include <any>
#include <array>
#include <cmath>
#include <cstring>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <numeric>
#include <optional>
#include <regex>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "MethodDescriptions.h"
#include "util/Binning.h"
#include "util/Strings.h"

namespace py = pybind11;
using namespace SciRooPlot;

using py::arg;
using py::overload_cast;
using std::array;
using std::nullopt;
using std::optional;
using std::pair;
using std::string;
using std::tuple;
using std::vector;
using Pad = Plot::Pad;
using data_ref_t = Plot::Pad::data_ref_t;
using Data = Pad::Data;
using Ratio = Pad::Ratio;
using Axis = Pad::Axis;
using TextBox = Pad::TextBox;
using ImageBox = Pad::ImageBox;
using StatsBox = Pad::StatsBox;
using LegendBox = Pad::LegendBox;
using LegendEntry = Pad::LegendEntry;
using Shape = Pad::Shape;
constexpr auto ref_int = py::return_value_policy::reference_internal;

void export_logging(py::module_& m);
void export_draw_options(py::module_& m);
void export_root_constants(py::module_& m);
void export_python_data_interfaces(py::module_& m);
void export_plot_manager(py::module_& m);
void export_panel_layout(py::module_& m);
void export_plot(py::module_& m);
void export_pad(py::module_& m);
void export_axis(py::module_& m);
void export_data(py::module_& m);
void export_ratio(py::module_& m);
void export_text_box(py::module_& m);
void export_image_box(py::module_& m);
void export_stats_box(py::module_& m);
void export_legend_box(py::module_& m);
void export_legend_entry(py::module_& m);
void export_shape(py::module_& m);

// a Python integer of any size, also a numpy one (anything with __index__ but bool), for the integer settings
struct setting_int_t {
  py::int_ value;
};
// a bool, also numpy's (not anything with __bool__, such as a numpy float), for the switch settings
struct setting_bool_t {
  bool value;
};
// a number but no bool, for a number where another overload takes a bool
struct setting_double_t {
  double_t value;
};

namespace pybind11::detail
{
// custom caster for setting_int_t
template <>
struct type_caster<setting_int_t> {
  PYBIND11_TYPE_CASTER(setting_int_t, const_name("int"));

  bool load(handle src, bool)
  {
    // without conversion, so that a numpy integer is not taken by the bool overload (it converts anything with __bool__)
    if (py::isinstance<py::bool_>(src) || !py::hasattr(src, "__index__")) return false;
    if (PyObject* index = PyNumber_Index(src.ptr())) {
      value.value = py::reinterpret_steal<py::int_>(index);
      return true;
    }
    PyErr_Clear();
    return false;
  }

  static handle cast(const setting_int_t& src, return_value_policy, handle) { return src.value.inc_ref(); }
};

// custom caster for setting_bool_t (pybind11 before 2.12 knows numpy's bool only by its name before numpy 2, numpy.bool_)
template <>
struct type_caster<setting_bool_t> {
  PYBIND11_TYPE_CASTER(setting_bool_t, const_name("bool"));

  bool load(handle src, bool)
  {
    const string typeName = Py_TYPE(src.ptr())->tp_name;
    if (!PyBool_Check(src.ptr()) && typeName != "numpy.bool" && typeName != "numpy.bool_") return false;
    value.value = PyObject_IsTrue(src.ptr()) == 1;
    return true;
  }

  static handle cast(const setting_bool_t& src, return_value_policy, handle) { return py::bool_(src.value).release(); }
};

// custom caster for setting_double_t
template <>
struct type_caster<setting_double_t> {
  PYBIND11_TYPE_CASTER(setting_double_t, const_name("float"));

  bool load(handle src, bool convert)
  {
    make_caster<double_t> number;
    if (make_caster<setting_bool_t>().load(src, false) || !number.load(src, convert)) return false;
    value.value = cast_op<double_t>(number);
    return true;
  }

  static handle cast(const setting_double_t& src, return_value_policy, handle) { return py::float_(src.value).release(); }
};

// custom caster for every list of values: a pandas Series is taken in its order (reading it by number, as a sequence is read, looks its
// index up: a sorted Series came in the order before sorting, a filtered one raised a KeyError)
template <typename Value>
struct type_caster<vector<Value, std::allocator<Value>>> : list_caster<vector<Value, std::allocator<Value>>, Value> {
  using base_t = list_caster<vector<Value, std::allocator<Value>>, Value>;
  bool load(handle src, bool convert)
  {
    if (!py::isinstance<py::sequence>(src) || !py::hasattr(src, "iloc")) return base_t::load(src, convert);
    PyObject* inOrder = PySequence_List(src.ptr());
    if (!inOrder) throw py::error_already_set();
    return base_t::load(py::reinterpret_steal<py::list>(inOrder), convert);
  }
};

// custom caster for Data::data_dim_t: accepts "var", (var, nBins), (var, edges), (var, nBins, range)
template <>
struct type_caster<Data::data_dim_t> {
  using T = Data::data_dim_t;
  PYBIND11_TYPE_CASTER(T, const_name("str | tuple"));

  bool load(handle src, bool)
  {
    try {
      if (py::isinstance<py::str>(src)) {
        value = T(src.cast<string>());
        return true;
      }
      if (!py::isinstance<py::sequence>(src)) return false;
      auto seq = py::reinterpret_borrow<py::sequence>(src);
      const auto size = seq.size();
      if (size < 1 || size > 3) return false;
      auto var = seq[0].cast<string>();
      if (size == 1) {
        value = T(var);
      } else if (size == 2) {
        try {
          value = T(var, seq[1].cast<int32_t>());
        } catch (const py::cast_error&) {
          value = T(var, seq[1].cast<vector<double_t>>());
        }
      } else {
        value = T(var, seq[1].cast<int32_t>(), seq[2].cast<vector<double_t>>());
      }
      return true;
    } catch (const py::cast_error&) {
      return false;
    } catch (const py::error_already_set&) {
      return false;
    }
  }

  static handle cast(const T& src, return_value_policy, handle)
  {
    return py::make_tuple(src.var, src.nBins, src.edges).release();
  }
};

// custom caster for color_t: a ROOT colour index (kRed + 1), "#rrggbb" or (r, g, b) with components from 0 to 1
template <>
struct type_caster<color_t> {
  PYBIND11_TYPE_CASTER(color_t, const_name("int | str | tuple[float, float, float]"));

  bool load(handle src, bool)
  {
    // an invalid hex string or out-of-range components throw (a ValueError with the reason) instead of failing the match
    if (py::isinstance<py::str>(src)) {
      value = color_t(src.cast<string>());
      return true;
    }
    try {
      // integers, also numpy ones (kRed + np.int64(1)), but not bool; an array has __index__ too, but is (r, g, b) below
      if (!py::isinstance<py::bool_>(src) && py::hasattr(src, "__index__")) {
        if (PyObject* index = PyNumber_Index(src.ptr())) {
          value = color_t(py::reinterpret_steal<py::int_>(index).cast<int16_t>());
          return true;
        }
        PyErr_Clear();
      }
      if (!py::isinstance<py::sequence>(src)) return false;
      auto seq = py::reinterpret_borrow<py::sequence>(src);
      if (seq.size() != 3) return false;
      const std::array<double_t, 3> rgb{seq[0].cast<double_t>(), seq[1].cast<double_t>(), seq[2].cast<double_t>()};
      value = color_t(rgb[0], rgb[1], rgb[2]);
      return true;
    } catch (const py::cast_error&) {
      return false;
    }
  }

  static handle cast(const color_t& src, return_value_policy, handle)
  {
    if (auto index = src.GetIndex()) return py::int_(*index).release();
    return py::str(src.ToString()).release();
  }
};
}  // end namespace pybind11::detail

//**************************************************************************************************
/**
 * The comment of the headers on a class, method or function with these arguments (as "min, max"), nullptr if it has none.
 */
//**************************************************************************************************
const char* description(const string& name, const string& arguments = "")
{
  const auto* found = std::find_if(std::begin(kDescriptions), std::end(kDescriptions), [&](const description_t& entry) { return name == entry.name && arguments == entry.arguments; });
  return (found != std::end(kDescriptions)) ? found->text : nullptr;
}

//**************************************************************************************************
/**
 * A class of the Python module whose methods show the comments of the headers in help() and in the stubs: py::class_ looking up the
 * comment of each method by the names of its arguments. A text given to def wins (methods only Python has).
 */
//**************************************************************************************************
template <class T, class... Options>
class described_class : public py::class_<T, Options...>
{
 public:
  using base_t = py::class_<T, Options...>;
  using base_t::base_t;
  described_class(py::handle scope, const char* name) : base_t(scope, name, description(name)) {}

  template <typename Function, typename... Extra>
  described_class& def(const char* name, Function&& function, const Extra&... extra)
  {
    base_t::def(name, std::forward<Function>(function), Describe(name, extra...), extra...);
    return *this;
  }
  template <typename Init, typename... Extra, typename = std::enable_if_t<!std::is_convertible_v<Init, const char*>>>
  described_class& def(Init&& init, const Extra&... extra)
  {
    base_t::def(std::forward<Init>(init), Describe("__init__", extra...), extra...);
    return *this;
  }
  template <typename Function, typename... Extra>
  described_class& def_static(const char* name, Function&& function, const Extra&... extra)
  {
    base_t::def_static(name, std::forward<Function>(function), Describe(name, extra...), extra...);
    return *this;
  }

 private:
  template <typename... Extra>
  const char* Describe(const char* method, const Extra&... extra) const
  {
    string arguments;
    [[maybe_unused]] auto addName = [&arguments](const auto& option) {
      if constexpr (std::is_base_of_v<py::arg, std::decay_t<decltype(option)>>) arguments += (arguments.empty() ? "" : ",") + string(option.name);
    };
    (addName(extra), ...);
    return description(this->attr("__name__").template cast<string>() + "." + method, arguments);
  }
};

//**************************************************************************************************
/**
 * copy.copy and copy.deepcopy of the classes of a plot definition: both are the copy C++ makes, independent of the original.
 */
//**************************************************************************************************
template <class... Classes>
void export_copies()
{
  auto exportCopy = [](auto cls) {
    using Class = typename decltype(cls)::type;
    cls.def("__copy__", [](const Class& self) { return Class(self); });
    cls.def("__deepcopy__", [](const Class& self, const py::dict&) { return Class(self); }, arg("memo"));
  };
  (exportCopy(py::class_<Classes>(py::type::of<Classes>())), ...);
}

//**************************************************************************************************
/**
 * The module SciRooPlot.
 */
//**************************************************************************************************
PYBIND11_MODULE(SciRooPlot, m)
{
  m.doc() = R"pbdoc(
    SciRooPlot - ROOT-based C++ and Python framework to define, organize and generate plots

    This module provides Python bindings for the SciRooPlot C++ library, allowing
    users to programmatically define and generate publication-ready plots from Python.

    Example usage:
        from SciRooPlot import *

        pm = PlotManager()
        pm.AddDataSource("dataSource", "/path/to/file.root")

        plot = Plot("name", "group")
        plot[1].AddData("histo", "dataSource", "my label")

        pm.AddPlot(plot)
        pm.SetOutputDirectory("/path/to/output")
        pm.GeneratePlots(mode="pdf")
  )pbdoc";

  // a module compiled against other headers than the library it loads (the library rebuilt, the module not) would crash at the first
  // member it reads
  if (SciRooPlot::detail::LibraryLayout() != SciRooPlot::detail::HeaderLayout()) {
    throw py::import_error(
      "The SciRooPlot module was compiled against other headers than the SciRooPlot library it loads: rebuild both "
      "(cmake --build <build folder>, then install again if installed).");
  }

  // add path to root lib to be independent of user environment
  py::module_ sys = py::module_::import("sys");
  py::list path = sys.attr("path");
  path.insert(0, SCIROOPLOT_ROOT_PYTHON_DIR);

  // a class is registered before the classes whose signatures use it, so they show its Python name
  export_logging(m);
  export_draw_options(m);
  export_root_constants(m);
  export_python_data_interfaces(m);
  export_legend_entry(m);
  export_legend_box(m);
  export_text_box(m);
  export_image_box(m);
  export_stats_box(m);
  export_shape(m);
  export_data(m);
  export_ratio(m);
  export_axis(m);
  export_pad(m);
  export_panel_layout(m);
  export_plot(m);
  export_copies<Plot, Pad, Data, Ratio, Axis, LegendEntry, LegendBox, TextBox, ImageBox, StatsBox, Shape, Panel, PanelLayout, BasePlotShape>();
  export_plot_manager(m);
}

//**************************************************************************************************
/**
 * The logger of C++ as the submodule SciRooPlot.logger.
 */
//**************************************************************************************************
void export_logging(py::module_& m)
{
  // the functions of the logger namespace of C++: SciRooPlot.logger.info("...")
  auto loggerModule = m.def_submodule("logger", "messages in the style of SciRooPlot, shown depending on the verbosity (print: always)");
  loggerModule.def("print", [](std::string_view s) { logger::print("{}", s); }, arg("message"));
  loggerModule.def("print_inline", [](std::string_view s) { logger::print_inline("{}", s); }, arg("message"));
  loggerModule.def("print_separator", []() { logger::print_separator(); });
  loggerModule.def("info", [](std::string_view s) { logger::info("{}", s); }, arg("message"));
  loggerModule.def("log", [](std::string_view s) { logger::log("{}", s); }, arg("message"));
  loggerModule.def("hint", [](std::string_view s) { logger::hint("{}", s); }, arg("message"));
  loggerModule.def("debug", [](std::string_view s) { logger::debug("{}", s); }, arg("message"));
  loggerModule.def("warning", [](std::string_view s) { logger::warning("{}", s); }, arg("message"));
  loggerModule.def("error", [](std::string_view s) { logger::error("{}", s); }, arg("message"));
}

//**************************************************************************************************
/**
 * The draw options, box placements, coordinate systems and ratio errors as Python enums.
 */
//**************************************************************************************************
void export_draw_options(py::module_& m)
{
  // An enum value is no number: pybind11 lets its enums convert to one (__int__, __index__), with which AddText(top_left, 0.5, "x") took
  // the placement as x position. Without the conversion such a call matches no signature; what pybind11 builds on it (comparison, hash,
  // repr, pickling) goes through the value here, and != follows ==.
  auto notANumber = [](py::object type) {
    for (auto name : {"__int__", "__index__", "__ne__"})
      py::delattr(type, name);
    type.attr("__eq__") = py::cpp_function([](const py::object& self, const py::object& other) { return py::type::of(self).is(py::type::of(other)) && self.attr("value").equal(other.attr("value")); }, py::name("__eq__"), py::is_method(type), arg("other"));
    type.attr("__hash__") = py::cpp_function([](const py::object& self) { return py::hash(self.attr("value")); }, py::name("__hash__"), py::is_method(type));
    type.attr("__getstate__") = py::cpp_function([](const py::object& self) { return py::int_(self.attr("value")); }, py::name("__getstate__"), py::is_method(type));
    type.attr("__repr__") = py::cpp_function([](const py::object& self) { return py::str("<{}: {}>").format(py::str(self), self.attr("value")); }, py::name("__repr__"), py::is_method(type));
  };
#define OPT(name, ...) .value(#name, draw_option_t::name)
  notANumber(py::enum_<draw_option_t>(m, "draw_option_t") DRAW_OPTIONS.export_values());
#undef OPT
#define PLACEMENT(name) .value(#name, box_placement_t::name)
  notANumber(py::enum_<box_placement_t>(m, "box_placement_t") BOX_PLACEMENTS.export_values());
#undef PLACEMENT
#define COORDINATES(name) .value(#name, coordinates_t::name)
  notANumber(py::enum_<coordinates_t>(m, "coordinates_t") COORDINATE_SYSTEMS.export_values());
#undef COORDINATES
  notANumber(py::enum_<range_unit_t>(m, "range_unit_t").value("bin_numbers", bin_numbers).export_values());
#define RATIO_ERROR(name) .value(#name, ratio_errors_t::name)
  notANumber(py::enum_<ratio_errors_t>(m, "ratio_errors_t") RATIO_ERRORS.export_values());
#undef RATIO_ERROR
}

//**************************************************************************************************
/**
 * ROOT's colours, line, marker and fill styles, palettes and text alignments as module constants.
 */
//**************************************************************************************************
void export_root_constants(py::module_& m)
{
  gSystem->Load("libGraf");
  for (auto enumName : {"EColor", "ELineStyle", "EMarkerStyle", "EFillStyle", "EColorPalette", "ETextAlign"}) {
    TEnum* e = TEnum::GetEnum(enumName);
    if (!e) continue;
    TIter next(e->GetConstants());
    while (auto* obj = next()) {
      auto* c = static_cast<TEnumConstant*>(obj);
      m.attr(c->GetName()) = py::int_(c->GetValue());
    }
  }
}

//**************************************************************************************************
/**
 * The plots shown by Show: in the output of a notebook cell, elsewhere in a window.
 */
//**************************************************************************************************
namespace SciRooPlot
{
struct PlotDisplay {
  static void ShowPlot(PlotManager& manager, const Plot& plot)
  {
    // only a kernel (Jupyter, JupyterLab, VS Code, SWAN) has an output for pictures; IPython is not imported for the check: in a kernel it is loaded
    const py::dict modules = py::module_::import("sys").attr("modules");
    const py::object shell = (modules.contains("IPython")) ? py::object(modules["IPython"].attr("get_ipython")()) : py::none();
    if (!py::hasattr(shell, "kernel")) {
      manager.ShowWindow(plot);  // the errors say why there is none
      return;
    }
    // twice the pixels, shown at the size of the plot: sharp on screens of high resolution too
    constexpr int32_t scale = 2;
    const string picture = manager.MakePicture(plot, scale);
    if (picture.empty()) return;  // the errors say why
    const py::object display = modules["IPython"].attr("display");
    display.attr("display")(display.attr("Image")(arg("data") = py::bytes(picture), arg("format") = "png", arg("retina") = true));
  }

  static void ShowData(PlotManager& manager, const py::args& data, const string& layout)
  {
    if (data.empty()) throw py::type_error("Show needs a plot, or the histograms, graphs or functions to draw.");
    const py::object ROOT = py::module_::import("ROOT");
    const py::object TObjectClass = ROOT.attr("TObject");
    vector<TObject*> objects;
    bool isAny2d{};
    for (auto item : data) {
      if (py::isinstance<Plot>(item)) throw py::type_error("Show takes one plot (its layout is the one of its definition), or the data to draw instead of a plot.");
      const string type = py::str(py::type::handle_of(item).attr("__name__"));
      if (py::isinstance<py::str>(item)) {
        throw py::type_error("Show cannot draw the text '" + item.cast<string>() + "': a layout is given by its name, Show(h1, h2, layout=\"1d_ratio\"); a file is opened first (ROOT.TFile.Open), or shown with srp plot in the terminal.");
      }
      if (!py::isinstance(item, TObjectClass)) {
        const bool holdsObjects = (py::isinstance<py::list>(item) || py::isinstance<py::tuple>(item)) && py::len(item) > 0 && py::isinstance(item[py::int_(0)], TObjectClass);
        if (holdsObjects) throw py::type_error("Show takes the data one after the other, Show(h1, h2), not in a " + type + " (for a list hists: Show(*hists)).");
        throw py::type_error("Show draws histograms, graphs and functions, not a " + type + ": arrays are made into them with histo(), histo2d() or graph() first, e.g. Show(histo(\"h\", values)).");
      }
      auto* object = reinterpret_cast<TObject*>(ROOT.attr("addressof")(item).cast<std::uintptr_t>());
      if (!object) throw py::value_error("Show: a ROOT object is null (a name not found by Get?).");
      const auto* efficiency = dynamic_cast<TEfficiency*>(object);
      const bool is2d = object->InheritsFrom(TH2::Class()) || object->InheritsFrom(TH3::Class()) || object->InheritsFrom(TF2::Class()) || object->InheritsFrom(TGraph2D::Class()) || (efficiency && efficiency->GetDimension() > 1);
      if (!is2d && !efficiency && !object->InheritsFrom(TH1::Class()) && !object->InheritsFrom(TGraph::Class()) && !object->InheritsFrom(TF1::Class())) {
        throw py::type_error("Show draws histograms, graphs and functions, not a " + type + ": add it to a data source and define a Plot of what it holds (trees with Project1D, ...).");
      }
      isAny2d = isAny2d || is2d;
      objects.push_back(object);
    }
    if (isAny2d && objects.size() > 1) throw py::value_error("Show draws 2d data alone: give each in a call of its own.");
    const string usedLayout = (!layout.empty()) ? layout : ((isAny2d) ? "2d" : "1d");
    static const std::regex grid(R"(_\d+x\d+)");
    if (std::regex_search(usedLayout, grid)) throw py::value_error("Show draws the data into one frame: layout " + usedLayout + " has several (define a Plot for them).");
    if (objects.size() == 1 && util::str_ends_with(usedLayout, "_ratio")) throw py::value_error("Show needs at least two data for the ratio of layout " + usedLayout + " (each is divided by the first).");
    PlotManager ownManager;  // the data and its plot are gone afterwards
    const Plot plot = manager.PlotOfData(ownManager, objects, usedLayout);
    if (!plot.GetName().empty()) ShowPlot(ownManager, plot);
  }
};
}  // end namespace SciRooPlot

//**************************************************************************************************
/**
 * Python interface of PlotManager.
 */
//**************************************************************************************************
void export_plot_manager(py::module_& m)
{
  described_class<PlotManager> plotManager(m, "PlotManager");
  described_class<PlotManager::DataSource>(plotManager, "DataSource")
    .def("MergeInputs", &PlotManager::DataSource::MergeInputs, arg("merge") = true, ref_int);
  plotManager
    .def(py::init<const string&>(), arg("projectName") = "")
    // one entry point for file names and ROOT objects: separate overloads let pybind11 try to convert a
    // ROOT object into a list of strings first, which fails with a TypeError for objects like TGraph
    .def("AddDataSource", [](PlotManager& self, const string& dataSource, py::object input, bool replace) -> PlotManager::DataSource {
      // looked up in every call: a static object would lock threads of python adding their first data sources at the same time (importing
      // releases the lock of the interpreter)
      const py::object ROOT = py::module_::import("ROOT");
      const py::object TObjectClass = ROOT.attr("TObject");
      auto toTObject = [&dataSource, &ROOT](py::handle obj) {
        py::object addressof = ROOT.attr("addressof");
        auto* object = reinterpret_cast<TObject*>(addressof(obj).cast<std::uintptr_t>());
        if (!object) throw py::value_error("Data source " + dataSource + ": a ROOT object is null (a name not found by Get?).");
        return object;
      };
      // arrays (numpy, pandas, lists of numbers, dicts of columns) are made into ROOT objects by the helpers of the module first
      auto notConvertible = [&dataSource, &TObjectClass](py::handle obj) {
        // a dict of ROOT objects: the objects are named already
        if (py::isinstance<py::dict>(obj)) {
          for (auto item : py::reinterpret_borrow<py::dict>(obj)) {
            if (py::isinstance(item.second, TObjectClass)) {
              throw py::type_error("Data source " + dataSource + ": ROOT objects are given as a list, not a dict (they are found by their own names), e.g. AddDataSource(\"" + dataSource + "\", list(objects.values())).");
            }
          }
        }
        const bool isNumber = py::isinstance<py::float_>(obj) || (py::isinstance<py::int_>(obj) && !py::isinstance<py::bool_>(obj));
        if (py::hasattr(obj, "__array__") || py::isinstance<py::dict>(obj) || isNumber) {
          throw py::type_error("Data source " + dataSource + ": arrays and DataFrames are made into ROOT objects with histo(), histo2d(), graph() or table() first, e.g. AddDataSource(\"" + dataSource + "\", [histo(\"h\", values)]).");
        }
      };
      if (py::isinstance<py::str>(input)) {
        return self.AddDataSource(dataSource, input.cast<string>(), replace);
      } else if (py::isinstance(input, TObjectClass)) {
        return self.AddDataSource(dataSource, toTObject(input), replace);
      } else if (py::isinstance<py::list>(input) || py::isinstance<py::tuple>(input)) {
        vector<string> files;
        vector<TObject*> objects;
        for (auto item : input) {
          if (py::isinstance<py::str>(item)) {
            files.push_back(item.cast<string>());
          } else if (py::isinstance(item, TObjectClass)) {
            objects.push_back(toTObject(item));
          } else {
            notConvertible(item);
            throw py::type_error("Inputs must be file names or ROOT TObjects (e.g. histograms, graphs, or trees).");
          }
        }
        if (!files.empty() && !objects.empty()) {
          throw py::type_error("A data source cannot mix file names and ROOT objects.");
        }
        if (!objects.empty()) return self.AddDataSource(dataSource, objects, replace);
        return self.AddDataSource(dataSource, files, replace);
      }
      notConvertible(input);
      throw py::type_error("Inputs must be a file name, a ROOT TObject, or a list of either."); }, arg("dataSource"), arg("inputs"), arg("replace") = false, py::keep_alive<0, 1>())
    .def("SaveDataSources", &PlotManager::SaveDataSources, arg("file") = py::none())
    .def("LoadDataSources", &PlotManager::LoadDataSources, arg("file") = py::none(), arg("replace") = false)
    .def("ExpandInputs", &PlotManager::ExpandInputs, arg("dataSource"))
    .def("AddPlot", &PlotManager::AddPlot, arg("plot"))
    .def("AddBasePlot", &PlotManager::AddBasePlot, arg("basePlot"))
    .def("AddColorOverview", overload_cast<const string&, const string&, const string&, uint8_t>(&PlotManager::AddColorOverview), arg("name"), arg("group"), arg("basePlot"), arg("padID") = 1)
    .def("AddColorOverview", overload_cast<const string&, const string&, const vector<color_t>&>(&PlotManager::AddColorOverview), arg("name"), arg("group"), arg("colors") = vector<color_t>{})
    .def("ListPlots", &PlotManager::ListPlots)
    .def("ClearDataBuffer", &PlotManager::ClearDataBuffer)
    .def("ClearCanvasRegistry", &PlotManager::ClearCanvasRegistry)
    .def("LoadPlots", &PlotManager::LoadPlots, arg("name") = ".+", arg("group") = ".+", arg("file") = py::none())
    .def("SavePlots", &PlotManager::SavePlots, arg("name") = ".+", arg("group") = ".+", arg("file") = py::none())
    .def("GeneratePlots", &PlotManager::GeneratePlots, arg("mode") = "show", arg("name") = ".+", arg("group") = ".+")
    .def("Show", &PlotDisplay::ShowPlot, arg("plot"), "shows the plot below the cell of a Jupyter notebook, elsewhere in a window; neither adds it to the manager nor writes a file")
    .def("Show", &PlotDisplay::ShowData, arg("layout") = "",
         "histograms, graphs and functions in one frame without a plot definition, e.g. Show(h1, h2), with a legend if there are several; "
         "2d data alone; layout: name of a base plot (default: 1d, or 2d for 2d data), one with ratio divides them by the first, e.g. \"1d_ratio\"")
    .def("SetOutputDirectory", &PlotManager::SetOutputDirectory, arg("path"))
    .def("SetDataRootFile", &PlotManager::SetDataRootFile, arg("fileName"))
    .def("SaveProject", &PlotManager::SaveProject)
    // bool first: a Python bool is also an int; only a bool (also numpy's), not anything with __bool__ (a numpy float)
    .def("Setting", [](PlotManager& pm, const string& name, const setting_bool_t& defaultValue, const string& description) { return pm.Setting(name, defaultValue.value, description); }, arg("name"), arg("defaultValue"), arg("description") = "")
    // any Python integer, also a numpy one: one beyond the C++ int would otherwise fall through to the bool overload
    .def("Setting", [](PlotManager& pm, const string& name, const setting_int_t& defaultValue, const string& description) -> py::int_ {
        int overflow{};
        const int64_t value = PyLong_AsLongLongAndOverflow(defaultValue.value.ptr(), &overflow);
        if (overflow || value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) {
          logger::error("The default {} of setting {} is not an integer from {} to {}: the setting is not declared (declare a number instead).", py::str(py::object(defaultValue.value)).cast<string>(), name, std::numeric_limits<int>::min(), std::numeric_limits<int>::max());
          return defaultValue.value;
        }
        return py::int_(pm.Setting(name, static_cast<int>(value), description)); }, arg("name"), arg("defaultValue"), arg("description") = "")
    .def("Setting", overload_cast<const string&, double, const string&>(&PlotManager::Setting), arg("name"), arg("defaultValue"), arg("description") = "")
    .def("Setting", overload_cast<const string&, const string&, const string&, const vector<string>&>(&PlotManager::Setting), arg("name"), arg("defaultValue"), arg("description") = "", arg("choices") = vector<string>{})
    .def_static("MakeBasePlot", &PlotManager::MakeBasePlot, arg("name") = "1d", py::arg_v("sizes", PanelLayout(), "PanelLayout()"), py::arg_v("shape", BasePlotShape(), "BasePlotShape()"));
}

//**************************************************************************************************
/**
 * Python interface of PanelLayout, its cells and BasePlotShape.
 */
//**************************************************************************************************
void export_panel_layout(py::module_& m)
{
  described_class<Panel>(m, "Panel")
    .def(py::init<double_t, double_t>(), arg("width") = 1., arg("height") = 1.)
    .def("ColorScale", &Panel::ColorScale, ref_int)
    .def("Span", &Panel::Span, arg("columns"), arg("rows") = 1, ref_int)
    .def("SpacingAbove", &Panel::SpacingAbove, arg("pixel"), ref_int)
    .def("SpacingLeft", &Panel::SpacingLeft, arg("pixel"), ref_int);
  m.def("Gap", &Gap, description("Gap"));
  m.def("Empty", overload_cast<>(&Empty), description("Empty"));
  m.def("Empty", overload_cast<double_t, double_t>(&Empty), arg("width"), arg("height"), description("Empty", "width,height"));
  m.def("Hole", overload_cast<>(&Hole), description("Hole"));
  m.def("Hole", overload_cast<double_t, double_t>(&Hole), arg("width"), arg("height"), description("Hole", "width,height"));
  m.def("ColorScale", overload_cast<>(&ColorScale), description("ColorScale"));
  m.def("ColorScale", overload_cast<uint8_t>(&ColorScale), arg("padID"), description("ColorScale", "padID"));
  described_class<PanelLayout>(m, "PanelLayout")
    .def(py::init<vector<vector<Panel>>>(), py::arg_v("rows", vector<vector<Panel>>{{Panel()}}, "[[Panel()]]"))
    .def(py::init<const PanelLayout&, vector<vector<Panel>>>(), arg("sizes"), arg("rows"))
    .def("SetPanelSize", &PanelLayout::SetPanelSize, arg("pixel"), ref_int)
    .def("SetMargins", &PanelLayout::SetMargins, arg("top"), arg("bottom"), arg("left"), arg("right"), ref_int)
    .def("SetColorScaleMargin", &PanelLayout::SetColorScaleMargin, arg("pixel"), ref_int)
    .def("SetColorScaleOffset", &PanelLayout::SetColorScaleOffset, arg("pixel"), ref_int)
    .def("SetColorScaleWidth", &PanelLayout::SetColorScaleWidth, arg("pixel"), ref_int)
    .def("SetPanelSpacing", &PanelLayout::SetPanelSpacing, arg("pixel"), ref_int)
    .def("SetTextSize", &PanelLayout::SetTextSize, arg("pixel"), ref_int)
    .def("SetTitleSize", &PanelLayout::SetTitleSize, arg("pixel"), ref_int)
    .def("SetTickLength", &PanelLayout::SetTickLength, arg("pixel"), ref_int)
    .def("SetLabelOffset", &PanelLayout::SetLabelOffset, arg("pixel"), ref_int)
    .def("SetXTitleOffset", &PanelLayout::SetXTitleOffset, arg("pixel"), ref_int)
    .def("SetYTitleOffset", &PanelLayout::SetYTitleOffset, arg("pixel"), ref_int)
    .def("SetZTitleOffset", &PanelLayout::SetZTitleOffset, arg("pixel"), ref_int)
    .def("SetLineWidth", &PanelLayout::SetLineWidth, arg("width"), ref_int)
    .def("SetMarkerSize", &PanelLayout::SetMarkerSize, arg("size"), ref_int)
    .def("SetCommonTitles", &PanelLayout::SetCommonTitles, arg("common") = true, ref_int);
  described_class<BasePlotShape>(m, "BasePlotShape")
    .def(py::init<>())
    .def("SetAspectRatio", &BasePlotShape::SetAspectRatio, arg("ratio"), ref_int)
    .def("SetRatioHeight", &BasePlotShape::SetRatioHeight, arg("height"), ref_int);
}

//**************************************************************************************************
/**
 * The marker setters of Plot.h for the classes that have them. Each setter group (MarkerSetters, LineSetters, ...) goes through
 * a lambda per setter, so that each class returns itself to Python (a Ratio its own type, not the Data the forwarded setters of
 * Data would give) and no member pointer of a base behind the vptr is called (GCC's vptr sanitizer wrongly reports that as an
 * invalid object).
 */
//**************************************************************************************************
template <class Self, class... Options>
void def_marker_setters(described_class<Self, Options...>& cls)
{
  cls
    .def("SetMarker", [](Self& self, int16_t style, float_t size, color_t color, float_t alpha) -> Self& { return self.SetMarker(style, size, color, alpha); }, arg("style"), arg("size"), arg("color"), arg("alpha") = 1.f, ref_int)
    .def("SetMarkerColor", [](Self& self, color_t color) -> Self& { return self.SetMarkerColor(color); }, arg("color"), ref_int)
    .def("SetMarkerAlpha", [](Self& self, float_t alpha) -> Self& { return self.SetMarkerAlpha(alpha); }, arg("alpha"), ref_int)
    .def("SetMarkerStyle", [](Self& self, int16_t style) -> Self& { return self.SetMarkerStyle(style); }, arg("style"), ref_int)
    .def("SetMarkerSize", [](Self& self, float_t size) -> Self& { return self.SetMarkerSize(size); }, arg("size"), ref_int);
}

//**************************************************************************************************
/**
 * The line setters of Plot.h for the classes that have them (as def_marker_setters).
 */
//**************************************************************************************************
template <class Self, class... Options>
void def_line_setters(described_class<Self, Options...>& cls)
{
  cls
    .def("SetLine", [](Self& self, int16_t style, float_t width, color_t color, float_t alpha) -> Self& { return self.SetLine(style, width, color, alpha); }, arg("style"), arg("width"), arg("color"), arg("alpha") = 1.f, ref_int)
    .def("SetLineColor", [](Self& self, color_t color) -> Self& { return self.SetLineColor(color); }, arg("color"), ref_int)
    .def("SetLineAlpha", [](Self& self, float_t alpha) -> Self& { return self.SetLineAlpha(alpha); }, arg("alpha"), ref_int)
    .def("SetLineStyle", [](Self& self, int16_t style) -> Self& { return self.SetLineStyle(style); }, arg("style"), ref_int)
    .def("SetLineWidth", [](Self& self, float_t width) -> Self& { return self.SetLineWidth(width); }, arg("width"), ref_int);
}

//**************************************************************************************************
/**
 * The fill setters of Plot.h for the classes that have them (as def_marker_setters).
 */
//**************************************************************************************************
template <class Self, class... Options>
void def_fill_setters(described_class<Self, Options...>& cls)
{
  cls
    .def("SetFill", [](Self& self, int16_t style, color_t color, float_t alpha) -> Self& { return self.SetFill(style, color, alpha); }, arg("style"), arg("color"), arg("alpha") = 1.f, ref_int)
    .def("SetFillColor", [](Self& self, color_t color) -> Self& { return self.SetFillColor(color); }, arg("color"), ref_int)
    .def("SetFillStyle", [](Self& self, int16_t style) -> Self& { return self.SetFillStyle(style); }, arg("style"), ref_int)
    .def("SetFillAlpha", [](Self& self, float_t alpha) -> Self& { return self.SetFillAlpha(alpha); }, arg("alpha"), ref_int);
}

//**************************************************************************************************
/**
 * The text setters of Plot.h for the classes that have them (as def_marker_setters).
 */
//**************************************************************************************************
template <class Self, class... Options>
void def_text_setters(described_class<Self, Options...>& cls)
{
  cls
    .def("SetText", [](Self& self, int16_t font, float_t size, color_t color, float_t alpha) -> Self& { return self.SetText(font, size, color, alpha); }, arg("font"), arg("size"), arg("color"), arg("alpha") = 1.f, ref_int)
    .def("SetTextColor", [](Self& self, color_t color) -> Self& { return self.SetTextColor(color); }, arg("color"), ref_int)
    .def("SetTextAlpha", [](Self& self, float_t alpha) -> Self& { return self.SetTextAlpha(alpha); }, arg("alpha"), ref_int)
    .def("SetTextFont", [](Self& self, int16_t font) -> Self& { return self.SetTextFont(font); }, arg("font"), ref_int)
    .def("SetTextSize", [](Self& self, float_t size) -> Self& { return self.SetTextSize(size); }, arg("size"), ref_int);
}

//**************************************************************************************************
/**
 * The border setters of Plot.h for the classes that have them (as def_marker_setters).
 */
//**************************************************************************************************
template <class Self, class... Options>
void def_border_setters(described_class<Self, Options...>& cls)
{
  cls
    .def("SetBorder", [](Self& self, int16_t style, float_t width, color_t color, float_t alpha) -> Self& { return self.SetBorder(style, width, color, alpha); }, arg("style"), arg("width"), arg("color"), arg("alpha") = 1.f, ref_int)
    .def("SetBorderColor", [](Self& self, color_t color) -> Self& { return self.SetBorderColor(color); }, arg("color"), ref_int)
    .def("SetBorderAlpha", [](Self& self, float_t alpha) -> Self& { return self.SetBorderAlpha(alpha); }, arg("alpha"), ref_int)
    .def("SetBorderStyle", [](Self& self, int16_t style) -> Self& { return self.SetBorderStyle(style); }, arg("style"), ref_int)
    .def("SetBorderWidth", [](Self& self, float_t width) -> Self& { return self.SetBorderWidth(width); }, arg("width"), ref_int);
}

//**************************************************************************************************
/**
 * The position setters of Plot.h for the boxes (as def_marker_setters).
 */
//**************************************************************************************************
template <class Self, class... Options>
void def_position_setters(described_class<Self, Options...>& cls)
{
  cls
    .def("SetPosition", [](Self& self, double_t x, double_t y) -> Self& { return self.SetPosition(x, y); }, arg("x"), arg("y"), ref_int)
    .def("SetPadCoordinates", [](Self& self) -> Self& { return self.SetPadCoordinates(); }, ref_int)
    .def("SetFrameCoordinates", [](Self& self) -> Self& { return self.SetFrameCoordinates(); }, ref_int)
    .def("SetUserCoordinates", [](Self& self) -> Self& { return self.SetUserCoordinates(); }, ref_int)
    .def("SetAutoPlacement", [](Self& self, box_placement_t placement) -> Self& { return self.SetAutoPlacement(placement); }, arg("placement") = best_corner, ref_int);
}

//**************************************************************************************************
/**
 * Python interface of Plot.
 */
//**************************************************************************************************
void export_plot(py::module_& m)
{
  // plot[padID] = pad: Python may still hold references into the old content of the pad (data, boxes, shapes, axes), so it is moved
  // out instead of overwritten and kept as long as the plot (such references stay valid, they no longer belong to the plot)
  auto assignPad = [](py::object selfObject, uint8_t padID, const Pad& pad) {
    Plot& self = selfObject.cast<Plot&>();
    if (&pad == &self[padID]) return;  // p[2] += p[1] assigns p[2] to itself: what Python holds of it stays part of the plot
    Pad replacement = pad;
    auto* old = new Pad(std::move(self[padID]));
    self[padID] = std::move(replacement);
    py::detail::keep_alive_impl(selfObject, py::capsule(old, [](void* kept) { delete static_cast<Pad*>(kept); }));
  };
  described_class<Plot> plot(m, "Plot");
  plot
    .def(py::init<const string&, const string&, const optional<string>&>(), arg("name"), arg("group") = "", arg("basePlot") = nullopt)
    .def(py::init<const string&, const PanelLayout&>(), arg("name"), arg("layout"))
    .def(py::init<const Plot&, const string&, const optional<string>&>(), arg("other"), arg("name"), arg("group") = nullopt)
    .def("Print", overload_cast<>(&Plot::Print, py::const_))
    .def("__getitem__", [](Plot& self, uint8_t padID) -> Pad& { return self[padID]; }, ref_int)
    // without it Python iterates by __getitem__ from 0 on, which makes every pad it asks for
    .def("__iter__", [](Plot&) { throw py::type_error("A Plot is not iterable: its pads are accessed by number (plot[1]; plot[0] holds the defaults of all pads)."); })
    .def("__setitem__", assignPad, arg("padID"), arg("pad"))
    .def("__iadd__", [](Plot& self, const Plot& other) -> Plot& { self += other; return self; }, py::is_operator())
    .def("__add__", [](const Plot& a, const Plot& b) -> Plot { return a + b; }, py::is_operator())
    .def("GetPad", &Plot::GetPad, arg("padID"), ref_int)
    .def("SetName", &Plot::SetName, arg("name"), ref_int)
    .def("SetGroup", &Plot::SetGroup, arg("group"), ref_int)
    .def("AppendGroup", &Plot::AppendGroup, arg("subgroup"), ref_int)
    .def("SetDescription", &Plot::SetDescription, arg("description"), ref_int)
    .def("SetBasePlot", &Plot::SetBasePlot, arg("basePlot"), ref_int)
    .def("SetDimensions", &Plot::SetDimensions, arg("width"), arg("height"), arg("fixAspectRatio") = false, ref_int)
    .def("SetWidth", &Plot::SetWidth, arg("width"), ref_int)
    .def("SetHeight", &Plot::SetHeight, arg("height"), ref_int)
    .def("SetFixAspectRatio", &Plot::SetFixAspectRatio, arg("fixAspectRatio") = true, ref_int)
    .def("ShareAxis", &Plot::ShareAxis, arg("axis"), arg("pads"), ref_int)
    .def("GetName", &Plot::GetName)
    .def("GetGroup", &Plot::GetGroup);
  def_fill_setters(plot);
  plot
    .def("SetTransparent", &Plot::SetTransparent, ref_int);
}

//**************************************************************************************************
/**
 * Python interface of Plot::Pad.
 */
//**************************************************************************************************
void export_pad(py::module_& m)
{
  described_class<Pad> pad(m, "Pad");
  pad
    .def("Print", &Pad::Print)
    .def("AddData", overload_cast<const string&, const string&, const optional<string>&>(&Pad::AddData), arg("name"), arg("dataSource"), arg("label") = nullopt, ref_int)
    .def("AddData", overload_cast<const Data&, const optional<string>&>(&Pad::AddData), arg("data"), arg("label") = nullopt, ref_int)
    .def("AddFunction", &Pad::AddFunction, arg("function"), arg("label") = nullopt, ref_int)
    .def("AddPoints", overload_cast<const vector<double_t>&, const vector<double_t>&, const optional<string>&>(&Pad::AddPoints), arg("x"), arg("y"), arg("label") = nullopt, ref_int)
    .def("AddPoints", overload_cast<const vector<pair<double_t, double_t>>&, const optional<string>&>(&Pad::AddPoints), arg("positions"), arg("label") = nullopt, ref_int)
    .def("SetPosition", &Pad::SetPosition, arg("xlow"), arg("ylow"), arg("xup"), arg("yup"), ref_int)
    .def("SetMargins", &Pad::SetMargins, arg("top"), arg("bottom"), arg("left"), arg("right"), ref_int)
    .def("SetLeftMargin", &Pad::SetLeftMargin, arg("left"), ref_int)
    .def("SetRightMargin", &Pad::SetRightMargin, arg("right"), ref_int)
    .def("SetTopMargin", &Pad::SetTopMargin, arg("top"), ref_int)
    .def("SetBottomMargin", &Pad::SetBottomMargin, arg("bottom"), ref_int)
    .def("SetView", &Pad::SetView, arg("theta"), arg("phi"), ref_int)
    .def("SetPalette", overload_cast<int32_t, optional<float_t>>(&Pad::SetPalette), arg("palette"), arg("alpha") = nullopt, ref_int)
    .def("SetPalette", overload_cast<const vector<tuple<float_t, float_t, float_t, float_t>>&, optional<float_t>, optional<int32_t>>(&Pad::SetPalette), arg("rgbEndpoints"), arg("alpha") = nullopt, arg("nColors") = nullopt, ref_int)
    .def("SetPalette", overload_cast<const vector<pair<color_t, float_t>>&, optional<float_t>, optional<int32_t>>(&Pad::SetPalette), arg("gradient"), arg("alpha") = nullopt, arg("nColors") = nullopt, ref_int)
    .def("SetDefaultTextSize", &Pad::SetDefaultTextSize, arg("size"), ref_int)
    .def("SetDefaultTextColor", &Pad::SetDefaultTextColor, arg("color"), ref_int)
    .def("SetDefaultTextAlpha", &Pad::SetDefaultTextAlpha, arg("alpha"), ref_int)
    .def("SetDefaultTextFont", &Pad::SetDefaultTextFont, arg("font"), ref_int)
    .def("SetDefaultAlpha", &Pad::SetDefaultAlpha, arg("alpha"), ref_int)
    .def("SetDefaultColors", overload_cast<const vector<color_t>&>(&Pad::SetDefaultColors), arg("colors"), ref_int)
    .def("SetDefaultColors", overload_cast<const vector<tuple<float_t, float_t, float_t, float_t>>&, optional<float_t>, optional<int32_t>>(&Pad::SetDefaultColors), arg("rgbEndpoints"), arg("alpha") = nullopt, arg("nColors") = nullopt, ref_int)
    .def("SetDefaultColors", overload_cast<const vector<pair<color_t, float_t>>&, optional<float_t>, optional<int32_t>>(&Pad::SetDefaultColors), arg("gradient"), arg("alpha") = nullopt, arg("nColors") = nullopt, ref_int)
    .def("SetDefaultMarkerAlpha", &Pad::SetDefaultMarkerAlpha, arg("alpha"), ref_int)
    .def("SetDefaultMarkerSize", &Pad::SetDefaultMarkerSize, arg("size"), ref_int)
    .def("SetDefaultMarkerColors", overload_cast<const vector<color_t>&>(&Pad::SetDefaultMarkerColors), arg("colors"), ref_int)
    .def("SetDefaultMarkerColors", overload_cast<const vector<tuple<float_t, float_t, float_t, float_t>>&, optional<float_t>, optional<int32_t>>(&Pad::SetDefaultMarkerColors), arg("rgbEndpoints"), arg("alpha") = nullopt, arg("nColors") = nullopt, ref_int)
    .def("SetDefaultMarkerColors", overload_cast<const vector<pair<color_t, float_t>>&, optional<float_t>, optional<int32_t>>(&Pad::SetDefaultMarkerColors), arg("gradient"), arg("alpha") = nullopt, arg("nColors") = nullopt, ref_int)
    .def("SetDefaultMarkerStyles", &Pad::SetDefaultMarkerStyles, arg("styles"), ref_int)
    .def("SetDefaultLineAlpha", &Pad::SetDefaultLineAlpha, arg("alpha"), ref_int)
    .def("SetDefaultLineWidth", &Pad::SetDefaultLineWidth, arg("width"), ref_int)
    .def("SetDefaultLineColors", overload_cast<const vector<color_t>&>(&Pad::SetDefaultLineColors), arg("colors"), ref_int)
    .def("SetDefaultLineColors", overload_cast<const vector<tuple<float_t, float_t, float_t, float_t>>&, optional<float_t>, optional<int32_t>>(&Pad::SetDefaultLineColors), arg("rgbEndpoints"), arg("alpha") = nullopt, arg("nColors") = nullopt, ref_int)
    .def("SetDefaultLineColors", overload_cast<const vector<pair<color_t, float_t>>&, optional<float_t>, optional<int32_t>>(&Pad::SetDefaultLineColors), arg("gradient"), arg("alpha") = nullopt, arg("nColors") = nullopt, ref_int)
    .def("SetDefaultLineStyles", &Pad::SetDefaultLineStyles, arg("styles"), ref_int)
    .def("SetDefaultFillAlpha", &Pad::SetDefaultFillAlpha, arg("alpha"), ref_int)
    .def("SetDefaultFillColors", overload_cast<const vector<color_t>&>(&Pad::SetDefaultFillColors), arg("colors"), ref_int)
    .def("SetDefaultFillColors", overload_cast<const vector<tuple<float_t, float_t, float_t, float_t>>&, optional<float_t>, optional<int32_t>>(&Pad::SetDefaultFillColors), arg("rgbEndpoints"), arg("alpha") = nullopt, arg("nColors") = nullopt, ref_int)
    .def("SetDefaultFillColors", overload_cast<const vector<pair<color_t, float_t>>&, optional<float_t>, optional<int32_t>>(&Pad::SetDefaultFillColors), arg("gradient"), arg("alpha") = nullopt, arg("nColors") = nullopt, ref_int)
    .def("SetDefaultFillStyles", &Pad::SetDefaultFillStyles, arg("styles"), ref_int)
    .def("SetDefaultCandleBoxRange", &Pad::SetDefaultCandleBoxRange, arg("range"), ref_int)
    .def("SetDefaultCandleWhiskerRange", &Pad::SetDefaultCandleWhiskerRange, arg("range"), ref_int)
    .def("SetDefaultBoxCoordinates", &Pad::SetDefaultBoxCoordinates, arg("coordinates"), ref_int)
    .def("SetDefaultShapeCoordinates", &Pad::SetDefaultShapeCoordinates, arg("coordinates"), ref_int);
  def_fill_setters(pad);
  pad
    .def("SetTransparent", &Pad::SetTransparent, ref_int)
    .def("AcceptHint", &Pad::AcceptHint, arg("id"), ref_int)
    .def("SetFrameFill", &Pad::SetFrameFill, arg("style"), arg("color"), arg("alpha") = 1.f, ref_int)
    .def("SetFrameFillColor", &Pad::SetFrameFillColor, arg("color"), ref_int)
    .def("SetFrameFillStyle", &Pad::SetFrameFillStyle, arg("style"), ref_int)
    .def("SetFrameFillAlpha", &Pad::SetFrameFillAlpha, arg("alpha"), ref_int)
    .def("SetFrameBorder", &Pad::SetFrameBorder, arg("style"), arg("width"), arg("color"), arg("alpha") = 1.f, ref_int)
    .def("SetFrameBorderColor", &Pad::SetFrameBorderColor, arg("color"), ref_int)
    .def("SetFrameBorderAlpha", &Pad::SetFrameBorderAlpha, arg("alpha"), ref_int)
    .def("SetFrameBorderStyle", &Pad::SetFrameBorderStyle, arg("style"), ref_int)
    .def("SetFrameBorderWidth", &Pad::SetFrameBorderWidth, arg("width"), ref_int)
    .def("SetFrameTransparent", &Pad::SetFrameTransparent, ref_int)
    .def("SetRedrawAxes", &Pad::SetRedrawAxes, arg("redraw") = true, ref_int)
    .def("__getitem__", [](Pad& self, const char axis) -> Axis& { return self[axis]; }, ref_int)
    .def("__iadd__", [](Pad& self, const Pad& other) -> Pad& { self += other; return self; }, py::is_operator())
    .def("GetAxis", &Pad::GetAxis, arg("axis"), ref_int)
    .def("AddRatio", overload_cast<const string&, const string&, const string&, const string&, const optional<string>&>(&Pad::AddRatio), arg("numeratorName"), arg("numeratorDataSource"), arg("denominatorName"), arg("denominatorDataSource"), arg("label") = nullopt, ref_int)
    .def("AddRatio", overload_cast<const Data&, const Data&, const optional<string>&>(&Pad::AddRatio), arg("numerator"), arg("denominator"), arg("label") = nullopt, ref_int)
    .def("AddRatio", overload_cast<data_ref_t, data_ref_t, const optional<string>&>(&Pad::AddRatio), arg("numeratorRef"), arg("denominatorRef"), arg("label") = nullopt, ref_int)
    .def("AddRatio", overload_cast<data_ref_t, const Data&, const optional<string>&>(&Pad::AddRatio), arg("numeratorRef"), arg("denominator"), arg("label") = nullopt, ref_int)
    .def("AddRatio", overload_cast<const Data&, data_ref_t, const optional<string>&>(&Pad::AddRatio), arg("numerator"), arg("denominatorRef"), arg("label") = nullopt, ref_int)
    .def("AddRatio", overload_cast<const Ratio&, const optional<string>&>(&Pad::AddRatio), arg("ratio"), arg("label") = nullopt, ref_int)
    .def("AddText", overload_cast<double_t, double_t, const string&>(&Pad::AddText), arg("xPos"), arg("yPos"), arg("text"), ref_int)
    .def("AddText", overload_cast<double_t, double_t, const vector<string>&>(&Pad::AddText), arg("xPos"), arg("yPos"), arg("lines"), ref_int)
    .def("AddText", overload_cast<const string&>(&Pad::AddText), arg("text"), ref_int)
    .def("AddText", overload_cast<const vector<string>&>(&Pad::AddText), arg("lines"), ref_int)
    .def("AddText", overload_cast<box_placement_t, const string&>(&Pad::AddText), arg("placement"), arg("text"), ref_int)
    .def("AddText", overload_cast<box_placement_t, const vector<string>&>(&Pad::AddText), arg("placement"), arg("lines"), ref_int)
    .def("AddLegend", overload_cast<double_t, double_t, const optional<string>&>(&Pad::AddLegend), arg("xPos"), arg("yPos"), arg("title") = nullopt, ref_int)
    .def("AddLegend", overload_cast<box_placement_t, const optional<string>&>(&Pad::AddLegend), arg("placement"), arg("title") = nullopt, ref_int)
    .def("AddLegend", overload_cast<const optional<string>&>(&Pad::AddLegend), arg("title") = nullopt, ref_int)
    .def("AddImage", overload_cast<double_t, double_t, const string&>(&Pad::AddImage), arg("xPos"), arg("yPos"), arg("path"), ref_int)
    .def("AddImage", overload_cast<box_placement_t, const string&>(&Pad::AddImage), arg("placement"), arg("path"), ref_int)
    .def("AddImage", overload_cast<const string&>(&Pad::AddImage), arg("path"), ref_int)
    .def("GetText", &Pad::GetText, arg("textID"), ref_int)
    .def("GetShape", &Pad::GetShape, arg("shapeID"), ref_int)
    .def("AddLine", &Pad::AddLine, arg("pos1"), arg("pos2"), ref_int)
    .def("AddArrow", &Pad::AddArrow, arg("pos1"), arg("pos2"), ref_int)
    .def("AddVerticalLine", &Pad::AddVerticalLine, arg("x"), ref_int)
    .def("AddHorizontalLine", &Pad::AddHorizontalLine, arg("y"), ref_int)
    .def("AddRegion", &Pad::AddRegion, arg("pos1"), arg("pos2"), ref_int)
    .def("AddRegionX", &Pad::AddRegionX, arg("x1"), arg("x2"), ref_int)
    .def("AddRegionY", &Pad::AddRegionY, arg("y1"), arg("y2"), ref_int)
    .def("AddEllipse", &Pad::AddEllipse, arg("center"), arg("radiusX"), arg("radiusY"), ref_int)
    .def("AddPolygon", &Pad::AddPolygon, arg("points"), ref_int)
    .def("GetImage", &Pad::GetImage, arg("imageID"), ref_int)
    .def("GetLegend", &Pad::GetLegend, arg("legendID"), ref_int)
    .def("SetRefFunc", &Pad::SetRefFunc, arg("refFunc"), ref_int)
    .def("SetFrame", overload_cast<const string&, const string&>(&Pad::SetFrame), arg("name"), arg("dataSource"), ref_int)
    .def("SetFrame", overload_cast<const Data&>(&Pad::SetFrame), arg("data"), ref_int)
    .def("__call__", [](Pad& self, uint16_t dataID) -> Data& { return self(dataID); }, ref_int)
    .def("GetData", overload_cast<uint16_t>(&Pad::GetData), arg("dataID"), ref_int);
}

//**************************************************************************************************
/**
 * The setters of Data, shared by Data and Ratio so that each returns its own type (as def_marker_setters): a setter Ratio does not forward
 * would return the Data part and does not compile. The modifiers of a Ratio act on numerator, denominator or result.
 */
//**************************************************************************************************
template <class Self, class... Options>
void def_data_setters(described_class<Self, Options...>& cls)
{
  using data_dims_t = vector<Data::data_dim_t>;
  using ranges_t = vector<tuple<uint8_t, double_t, double_t>>;
  cls
    .def("SetDataSource", [](Self& self, const string& dataSource) -> Self& { return self.SetDataSource(dataSource); }, arg("dataSource"), ref_int)
    .def("ApplyStyle", [](Self& self, const Data& style) -> Self& { return self.ApplyStyle(style); }, arg("style"), ref_int)
    .def("SetRangeX", [](Self& self, double_t min, double_t max) -> Self& { return self.SetRangeX(min, max); }, arg("min"), arg("max"), ref_int)
    .def("SetRangeX", [](Self& self) -> Self& { return self.SetRangeX(); }, ref_int)
    .def("SetMinRangeX", [](Self& self, double_t min) -> Self& { return self.SetMinRangeX(min); }, arg("min"), ref_int)
    .def("SetMaxRangeX", [](Self& self, double_t max) -> Self& { return self.SetMaxRangeX(max); }, arg("max"), ref_int)
    .def("SetRangeY", [](Self& self, double_t min, double_t max) -> Self& { return self.SetRangeY(min, max); }, arg("min"), arg("max"), ref_int)
    .def("SetRangeY", [](Self& self) -> Self& { return self.SetRangeY(); }, ref_int)
    .def("SetMinRangeY", [](Self& self, double_t min) -> Self& { return self.SetMinRangeY(min); }, arg("min"), ref_int)
    .def("SetMaxRangeY", [](Self& self, double_t max) -> Self& { return self.SetMaxRangeY(max); }, arg("max"), ref_int)
    .def("SetLegendLabel", [](Self& self, const string& legendLabel) -> Self& { return self.SetLegendLabel(legendLabel); }, arg("legendLabel"), ref_int)
    .def("SetLegend", [](Self& self, uint8_t legendID) -> Self& { return self.SetLegend(legendID); }, arg("legendID"), ref_int)
    .def("SetLegendEntry", [](Self& self, const LegendEntry& legendEntry) -> Self& { return self.SetLegendEntry(legendEntry); }, arg("legendEntry"), ref_int)
    .def("GetLegendEntry", [](Self& self) -> LegendEntry& { return self.GetLegendEntry(); }, ref_int)
    .def("SetDrawOption", [](Self& self, const string& drawOption) -> Self& { return self.SetDrawOption(drawOption); }, arg("drawOption"), ref_int)
    .def("SetDrawOption", [](Self& self, draw_option_t optionAlias) -> Self& { return self.SetDrawOption(optionAlias); }, arg("optionAlias"), ref_int)
    .def("SetDrawOption", [](Self& self) -> Self& { return self.SetDrawOption(); }, ref_int)
    .def("SetTextFormat", [](Self& self, const string& textFormat) -> Self& { return self.SetTextFormat(textFormat); }, arg("textFormat"), ref_int)
    .def("SetShiftX", [](Self& self, double_t shift) -> Self& { return self.SetShiftX(shift); }, arg("shift"), ref_int)
    .def("SetTextAngle", [](Self& self, float_t angle) -> Self& { return self.SetTextAngle(angle); }, arg("angle"), ref_int)
    .def("SetShowStats", [](Self& self, const string& format, const optional<string>& title) -> Self& { return self.SetShowStats(format, title); }, arg("format") = "emr", arg("title") = nullopt, ref_int)
    .def("SetStatsBox", [](Self& self, const StatsBox& statsBox) -> Self& { return self.SetStatsBox(statsBox); }, arg("statsBox"), ref_int)
    .def("SetColor", [](Self& self, color_t color) -> Self& { return self.SetColor(color); }, arg("color"), ref_int)
    .def("SetAlpha", [](Self& self, float_t alpha) -> Self& { return self.SetAlpha(alpha); }, arg("alpha"), ref_int);
  def_marker_setters(cls);
  def_line_setters(cls);
  def_fill_setters(cls);
  cls
    .def("SetDefinesFrame", [](Self& self, bool define) -> Self& { return self.SetDefinesFrame(define); }, arg("define") = true, ref_int)
    .def("SetKeepInputStyle", [](Self& self, bool keep) -> Self& { return self.SetKeepInputStyle(keep); }, arg("keep") = true, ref_int)
    .def("SetContours", [](Self& self, const vector<double>& contours) -> Self& { return self.SetContours(contours); }, arg("contours"), ref_int)
    .def("SetContours", [](Self& self, int32_t nContours) -> Self& { return self.SetContours(nContours); }, arg("nContours"), ref_int)
    .def("SetNpx", [](Self& self, int32_t nx, optional<int32_t> ny) -> Self& { return self.SetNpx(nx, ny); }, arg("nx"), arg("ny") = nullopt, ref_int)
    // a bool is no limit of the range
    .def("Normalize", [](Self& self) -> Self& { return self.Normalize(); }, ref_int)
    .def("Normalize", [](Self& self, setting_double_t min, setting_double_t max) -> Self& { return self.Normalize(min.value, max.value); }, arg("min"), arg("max"), ref_int)
    .def("NormalizeArea", [](Self& self) -> Self& { return self.NormalizeArea(); }, ref_int)
    .def("NormalizeArea", [](Self& self, setting_double_t min, setting_double_t max) -> Self& { return self.NormalizeArea(min.value, max.value); }, arg("min"), arg("max"), ref_int)
    .def("NormalizeToMaximum", [](Self& self) -> Self& { return self.NormalizeToMaximum(); }, ref_int)
    .def("NormalizeToMaximum", [](Self& self, setting_double_t min, setting_double_t max) -> Self& { return self.NormalizeToMaximum(min.value, max.value); }, arg("min"), arg("max"), ref_int)
    .def("NormalizeColumns", [](Self& self) -> Self& { return self.NormalizeColumns(); }, ref_int)
    .def("NormalizeRows", [](Self& self) -> Self& { return self.NormalizeRows(); }, ref_int)
    .def("Scale", [](Self& self, double_t scaleFactor) -> Self& { return self.Scale(scaleFactor); }, arg("scaleFactor"), ref_int)
    .def("DivideBinWidth", [](Self& self, bool divideBinWidth) -> Self& { return self.DivideBinWidth(divideBinWidth); }, arg("divideBinWidth") = true, ref_int)
    .def("Density", [](Self& self) -> Self& { return self.Density(); }, ref_int)
    .def("RebinX", [](Self& self, uint16_t nGroup) -> Self& { return self.RebinX(nGroup); }, arg("nGroup"), ref_int)
    .def("RebinY", [](Self& self, uint16_t nGroup) -> Self& { return self.RebinY(nGroup); }, arg("nGroup"), ref_int)
    .def("RebinZ", [](Self& self, uint16_t nGroup) -> Self& { return self.RebinZ(nGroup); }, arg("nGroup"), ref_int)
    .def("RebinX", [](Self& self, const vector<double_t>& edges) -> Self& { return self.RebinX(edges); }, arg("edges"), ref_int)
    .def("RebinY", [](Self& self, const vector<double_t>& edges) -> Self& { return self.RebinY(edges); }, arg("edges"), ref_int)
    .def("RebinZ", [](Self& self, const vector<double_t>& edges) -> Self& { return self.RebinZ(edges); }, arg("edges"), ref_int)
    .def("RebinXY", [](Self& self, uint16_t nGroupX, uint16_t nGroupY) -> Self& { return self.RebinXY(nGroupX, nGroupY); }, arg("nGroupX"), arg("nGroupY"), ref_int)
    .def("RebinXYZ", [](Self& self, uint16_t nGroupX, uint16_t nGroupY, uint16_t nGroupZ) -> Self& { return self.RebinXYZ(nGroupX, nGroupY, nGroupZ); }, arg("nGroupX"), arg("nGroupY"), arg("nGroupZ"), ref_int)
    .def("ScaleX", [](Self& self, double_t scaleFactor) -> Self& { return self.ScaleX(scaleFactor); }, arg("scaleFactor"), ref_int)
    .def("ScaleY", [](Self& self, double_t scaleFactor) -> Self& { return self.ScaleY(scaleFactor); }, arg("scaleFactor"), ref_int)
    .def("ScaleZ", [](Self& self, double_t scaleFactor) -> Self& { return self.ScaleZ(scaleFactor); }, arg("scaleFactor"), ref_int)
    .def("Smooth", [](Self& self, uint16_t nIterSmooth) -> Self& { return self.Smooth(nIterSmooth); }, arg("nIterSmooth") = 1, ref_int)
    .def("Cumulative", [](Self& self, bool forward) -> Self& { return self.Cumulative(forward); }, arg("forward") = true, ref_int)
    .def("Project", overload_cast<const vector<uint8_t>&, const ranges_t&, optional<range_unit_t>>(&Self::Project), arg("dims"), arg("ranges") = ranges_t{}, arg("unit") = nullopt, ref_int)
    .def("ProjectX", overload_cast<>(&Self::ProjectX), ref_int)
    .def("ProjectX", overload_cast<double_t, double_t, optional<range_unit_t>>(&Self::ProjectX), arg("minY"), arg("maxY"), arg("unit") = nullopt, ref_int)
    .def("ProjectY", overload_cast<>(&Self::ProjectY), ref_int)
    .def("ProjectY", overload_cast<double_t, double_t, optional<range_unit_t>>(&Self::ProjectY), arg("minX"), arg("maxX"), arg("unit") = nullopt, ref_int)
    .def("Profile", overload_cast<const vector<uint8_t>&, const ranges_t&, optional<range_unit_t>>(&Self::Profile), arg("dims"), arg("ranges") = ranges_t{}, arg("unit") = nullopt, ref_int)
    .def("Profile", overload_cast<uint8_t, const vector<uint8_t>&, const ranges_t&, optional<range_unit_t>>(&Self::Profile), arg("averagedAxis"), arg("dims"), arg("ranges") = ranges_t{}, arg("unit") = nullopt, ref_int)
    .def("ProfileX", overload_cast<>(&Self::ProfileX), ref_int)
    .def("ProfileX", overload_cast<double_t, double_t, optional<range_unit_t>>(&Self::ProfileX), arg("minY"), arg("maxY"), arg("unit") = nullopt, ref_int)
    .def("ProfileY", overload_cast<>(&Self::ProfileY), ref_int)
    .def("ProfileY", overload_cast<double_t, double_t, optional<range_unit_t>>(&Self::ProfileY), arg("minX"), arg("maxX"), arg("unit") = nullopt, ref_int)
    .def("Project", overload_cast<const data_dims_t&, optional<string>>(&Self::Project), arg("dataDims"), arg("weight") = nullopt, ref_int)
    .def("Project1D", &Self::Project1D, arg("x"), arg("weight") = nullopt, ref_int)
    .def("Project2D", &Self::Project2D, arg("x"), arg("y"), arg("weight") = nullopt, ref_int)
    .def("Profile", overload_cast<const data_dims_t&, const string&, optional<string>>(&Self::Profile), arg("dataDims"), arg("profile"), arg("weight") = nullopt, ref_int)
    .def("Profile1D", &Self::Profile1D, arg("x"), arg("profile"), arg("weight") = nullopt, ref_int)
    .def("Profile2D", &Self::Profile2D, arg("x"), arg("y"), arg("profile"), arg("weight") = nullopt, ref_int)
    .def("Efficiency1D", &Self::Efficiency1D, arg("x"), arg("passed"), arg("weight") = nullopt, ref_int)
    .def("Efficiency2D", &Self::Efficiency2D, arg("x"), arg("y"), arg("passed"), arg("weight") = nullopt, ref_int)
    .def("Scatter", overload_cast<const string&, const string&>(&Self::Scatter), arg("x"), arg("y"), ref_int)
    .def("Scatter", overload_cast<const string&, const string&, const string&, const string&>(&Self::Scatter), arg("x"), arg("y"), arg("xErr"), arg("yErr"), ref_int)
    .def("Scatter", [](Self& self, const string& x, const string& y, const string& yErr) -> Self& { return self.Scatter(x, y, "0", yErr); }, arg("x"), arg("y"), py::kw_only(), arg("yErr"), ref_int)
    .def("Scatter", overload_cast<const string&, const string&, const string&, const string&, const string&, const string&>(&Self::Scatter), arg("x"), arg("y"), arg("xErrLow"), arg("xErrHigh"), arg("yErrLow"), arg("yErrHigh"), ref_int)
    .def("Define", &Self::Define, arg("key"), arg("value"), ref_int)
    .def("Filter", &Self::Filter, arg("filter"), ref_int)
    .def("Join", [](Self& self, const string& tree, const vector<string>& keys, const string& alias, bool keepUnmatched) -> Self& { return self.Join(tree, keys, alias, keepUnmatched); }, arg("tree"), arg("keys") = vector<string>{}, arg("alias") = "", arg("keepUnmatched") = false, ref_int)
    .def("Join", [](Self& self, const array<string, 2>& tree, const vector<string>& keys, const string& alias, bool keepUnmatched) -> Self& { return self.Join({tree[0], tree[1]}, keys, alias, keepUnmatched); }, arg("tree"), arg("keys") = vector<string>{}, arg("alias") = "", arg("keepUnmatched") = false, ref_int)
    .def("JoinByIndex", [](Self& self, const string& tree, const string& indexColumn, const string& alias, bool keepUnmatched) -> Self& { return self.JoinByIndex(tree, indexColumn, alias, keepUnmatched); }, arg("tree"), arg("indexColumn"), arg("alias") = "", arg("keepUnmatched") = false, ref_int)
    .def("JoinByIndex", [](Self& self, const array<string, 2>& tree, const string& indexColumn, const string& alias, bool keepUnmatched) -> Self& { return self.JoinByIndex({tree[0], tree[1]}, indexColumn, alias, keepUnmatched); }, arg("tree"), arg("indexColumn"), arg("alias") = "", arg("keepUnmatched") = false, ref_int)
    .def("Entries", overload_cast<uint32_t>(&Self::Entries), arg("nEntries"), ref_int)
    .def("Entries", overload_cast<uint32_t, uint32_t>(&Self::Entries), arg("entryMin"), arg("entryMax"), ref_int);
}

//**************************************************************************************************
/**
 * Data from [name, dataSource] or (name, dataSource), [name] alone: denominator of a ratio, which takes the data source of
 * the numerator.
 */
//**************************************************************************************************
Data data_from_sequence(const py::sequence& nameAndSource)
{
  const bool allStrings = std::all_of(nameAndSource.begin(), nameAndSource.end(), [](const py::handle& item) { return py::isinstance<py::str>(item); });
  if (nameAndSource.size() == 0 || nameAndSource.size() > 2 || !allStrings) {
    throw py::type_error("Data can only be created from [name, dataSource] or (name, dataSource) (or [name] for the denominator of a ratio).");
  }
  return Data(nameAndSource[0].cast<string>(), nameAndSource.size() == 2 ? nameAndSource[1].cast<string>() : string{});
}

//**************************************************************************************************
/**
 * Python interface of Plot::Pad::Data.
 */
//**************************************************************************************************
void export_data(py::module_& m)
{
  described_class<Data> data(m, "Data");
  data
    .def(py::init<>())
    .def(py::init<const string&, const string&, const optional<string>&>(), arg("name"), arg("dataSource") = "", arg("label") = nullopt)
    .def(py::init<const Data&>(), arg("other"))  // a copy, as in C++
    .def(py::init([](const py::list& nameAndSource) { return data_from_sequence(nameAndSource); }), arg("nameAndSource"))
    .def(py::init([](const py::tuple& nameAndSource) { return data_from_sequence(nameAndSource); }), arg("nameAndSource"))
    .def("__call__", [](const Data& self, const string& name, const optional<string>& dataSource) { return self(name, dataSource); }, arg("name"), arg("dataSource") = nullopt)
    .def("Print", &Data::Print)
    .def("GetDataSource", &Data::GetDataSource);
  def_data_setters(data);
  data.def("Scatter", overload_cast<const string&, const string&, const string&>(&Data::Scatter), arg("x"), arg("y"), arg("z"), ref_int);  // a 2d graph (cannot be divided)
  // [name, dataSource] lists and (name, dataSource) tuples can be passed wherever data is expected, e.g. AddRatio(("h", "data"), ("h", "mc"))
  py::implicitly_convertible<py::list, Data>();
  py::implicitly_convertible<py::tuple, Data>();
}

//**************************************************************************************************
/**
 * Python interface of Plot::Pad::Ratio.
 */
//**************************************************************************************************
void export_ratio(py::module_& m)
{
  described_class<Ratio, Data> ratio(m, "Ratio");
  ratio
    .def(py::init<const Data&, const Data&>(), arg("numerator"), arg("denominator"))
    .def(py::init<data_ref_t, data_ref_t>(), arg("numeratorRef"), arg("denominatorRef"))
    .def(py::init<data_ref_t, const Data&>(), arg("numeratorRef"), arg("denominator"))
    .def(py::init<const Data&, data_ref_t>(), arg("numerator"), arg("denominatorRef"))
    .def(py::init<const Ratio&>(), arg("other"))  // a copy, as in C++
    .def(py::init<const string&, const string&, const string&, const string&, const optional<string>&>(), arg("numeratorName"), arg("numeratorDataSource"), arg("denominatorName"), arg("denominatorDataSource"), arg("label") = nullopt)
    .def("Print", &Ratio::Print)
    .def("SetCorrelated", &Ratio::SetCorrelated, arg("correlated") = true, ref_int)
    .def("SetErrors", &Ratio::SetErrors, arg("errors"), ref_int)
    .def("Numer", &Ratio::Numer, ref_int)
    .def("Denom", &Ratio::Denom, ref_int)
    .def("Both", &Ratio::Both, ref_int)
    .def("Result", &Ratio::Result, ref_int);
  def_data_setters(ratio);
  // only here, after Ratio is registered
  described_class<Data>(m.attr("Data")).def("AsRatio", &Data::AsRatio, ref_int);
  // functions and points (AddPoints) given in the plot definition as data, e.g. in a ratio
  m.attr("kUserFunctions") = kUserFunctions;
  m.attr("kUserGraphs") = kUserGraphs;
  m.def("Function", &Function, arg("formula"), arg("label") = nullopt, "A function given by its formula as data, e.g. as numerator or denominator of a ratio.");
}

//**************************************************************************************************
/**
 * Python interface of Plot::Pad::Axis.
 */
//**************************************************************************************************
void export_axis(py::module_& m)
{
  described_class<Axis>(m, "Axis")
    .def("Print", &Axis::Print)
    .def("SetTitle", &Axis::SetTitle, arg("title"), ref_int)
    .def("SetRange", overload_cast<double_t, double_t>(&Axis::SetRange), arg("min"), arg("max"), ref_int)
    .def("SetRange", overload_cast<>(&Axis::SetRange), ref_int)
    .def("SetMaxRange", &Axis::SetMaxRange, arg("max"), ref_int)
    .def("SetMinRange", &Axis::SetMinRange, arg("min"), ref_int)
    .def("SetRoomAboveMax", &Axis::SetRoomAboveMax, arg("frameFraction"), ref_int)
    .def("SetRoomBelowMin", &Axis::SetRoomBelowMin, arg("frameFraction"), ref_int)
    .def("SetColor", &Axis::SetColor, arg("color"), ref_int)
    .def("SetAxisColor", &Axis::SetAxisColor, arg("color"), ref_int)
    .def("SetAxisAlpha", &Axis::SetAxisAlpha, arg("alpha"), ref_int)
    .def("SetNumDivisions", &Axis::SetNumDivisions, arg("numDivisions"), ref_int)
    .def("SetMaxDigits", &Axis::SetMaxDigits, arg("maxDigits"), ref_int)
    .def("SetTickLength", &Axis::SetTickLength, arg("tickLength"), ref_int)
    .def("SetTitleFont", &Axis::SetTitleFont, arg("font"), ref_int)
    .def("SetLabelFont", &Axis::SetLabelFont, arg("font"), ref_int)
    .def("SetTitleSize", &Axis::SetTitleSize, arg("size"), ref_int)
    .def("SetLabelSize", &Axis::SetLabelSize, arg("size"), ref_int)
    .def("SetTitleColor", &Axis::SetTitleColor, arg("color"), ref_int)
    .def("SetLabelColor", &Axis::SetLabelColor, arg("color"), ref_int)
    .def("SetTitleAlpha", &Axis::SetTitleAlpha, arg("alpha"), ref_int)
    .def("SetLabelAlpha", &Axis::SetLabelAlpha, arg("alpha"), ref_int)
    .def("SetTitleOffset", &Axis::SetTitleOffset, arg("offset"), ref_int)
    .def("SetLabelOffset", &Axis::SetLabelOffset, arg("offset"), ref_int)
    .def("SetLabelAngle", &Axis::SetLabelAngle, arg("angle"), ref_int)
    .def("SetTitleCenter", &Axis::SetTitleCenter, arg("center") = true, ref_int)
    .def("SetLabelCenter", &Axis::SetLabelCenter, arg("center") = true, ref_int)
    .def("SetLog", &Axis::SetLog, arg("isLog") = true, ref_int)
    .def("SetGrid", &Axis::SetGrid, arg("isGrid") = true, ref_int)
    .def("SetOppositeTicks", &Axis::SetOppositeTicks, arg("isOppositeTicks") = true, ref_int)
    .def("SetNoExponent", &Axis::SetNoExponent, arg("isNoExponent") = true, ref_int)
    .def("SetMoreLogLabels", &Axis::SetMoreLogLabels, arg("isMoreLogLabels") = true, ref_int)
    .def("SetMoreLogLabelsIfFew", &Axis::SetMoreLogLabelsIfFew, arg("isMoreLogLabelsIfFew") = true, ref_int)
    .def("SetHideClippedLabels", &Axis::SetHideClippedLabels, arg("hide") = true, ref_int)
    .def("SetLabels", &Axis::SetLabels, arg("labels") = vector<pair<double_t, string>>{}, ref_int)
    .def("SetColorScaleOffset", &Axis::SetColorScaleOffset, arg("offset"), ref_int)
    .def("SetColorScaleWidth", &Axis::SetColorScaleWidth, arg("width"), ref_int)
    .def("SetTimeFormat", &Axis::SetTimeFormat, arg("timeFormat"), ref_int)
    .def("SetTickOrientation", &Axis::SetTickOrientation, arg("tickOrientation"), ref_int);
}

//**************************************************************************************************
/**
 * Python interface of Plot::Pad::ImageBox.
 */
//**************************************************************************************************
void export_image_box(py::module_& m)
{
  described_class<ImageBox> imageBox(m, "ImageBox");
  imageBox
    .def("Print", &ImageBox::Print)
    .def("SetWidth", &ImageBox::SetWidth, arg("width"), ref_int)
    .def("SetHeight", &ImageBox::SetHeight, arg("height"), ref_int);
  def_position_setters(imageBox);
}

//**************************************************************************************************
/**
 * Python interface of Plot::Pad::TextBox.
 */
//**************************************************************************************************
void export_text_box(py::module_& m)
{
  described_class<TextBox> textBox(m, "TextBox");
  textBox
    .def("Print", &TextBox::Print)
    .def("SetText", overload_cast<const string&>(&TextBox::SetText), arg("text"), ref_int)
    .def("SetText", overload_cast<const vector<string>&>(&TextBox::SetText), arg("lines"), ref_int)
    .def("SetTextAlign", &TextBox::SetTextAlign, arg("align"), ref_int)
    .def("SetSize", &TextBox::SetSize, arg("width"), arg("height"), ref_int);
  def_position_setters(textBox);
  def_border_setters(textBox);
  def_text_setters(textBox);
  def_fill_setters(textBox);
  textBox
    .def("SetTransparent", &TextBox::SetTransparent, ref_int)
    .def("SetNoBox", &TextBox::SetNoBox, ref_int)
    .def("SetMargin", &TextBox::SetMargin, arg("margin"), ref_int)
    .def("SetLineSpacing", &TextBox::SetLineSpacing, arg("lineSpacing"), ref_int);
}

//**************************************************************************************************
/**
 * Python interface of Plot::Pad::StatsBox.
 */
//**************************************************************************************************
void export_stats_box(py::module_& m)
{
  described_class<StatsBox> statsBox(m, "StatsBox");
  statsBox
    .def(py::init<>())
    .def("Print", &StatsBox::Print)
    .def("SetSize", &StatsBox::SetSize, arg("width"), arg("height"), ref_int);
  def_position_setters(statsBox);
  def_border_setters(statsBox);
  def_text_setters(statsBox);
  def_fill_setters(statsBox);
  statsBox
    .def("SetTransparent", &StatsBox::SetTransparent, ref_int)
    .def("SetNoBox", &StatsBox::SetNoBox, ref_int)
    .def("SetMargin", &StatsBox::SetMargin, arg("margin"), ref_int)
    .def("SetLineSpacing", &StatsBox::SetLineSpacing, arg("lineSpacing"), ref_int);
}

//**************************************************************************************************
/**
 * Python interface of Plot::Pad::LegendBox.
 */
//**************************************************************************************************
void export_legend_box(py::module_& m)
{
  described_class<LegendBox> legendBox(m, "LegendBox");
  legendBox
    .def("Print", &LegendBox::Print)
    .def("AddEntry", &LegendBox::AddEntry, arg("label") = "", ref_int)
    .def("AddDataEntry", &LegendBox::AddDataEntry, arg("padID"), arg("dataID"), ref_int)
    .def("SetTitle", &LegendBox::SetTitle, arg("title"), ref_int)
    .def("SetNumColumns", &LegendBox::SetNumColumns, arg("numColumns"), ref_int)
    .def("SetColumnSpacing", &LegendBox::SetColumnSpacing, arg("spacing"), ref_int)
    .def("SetOrderTopDown", &LegendBox::SetOrderTopDown, arg("topDown") = true, ref_int)
    .def("SetDefaultSymbolElements", &LegendBox::SetDefaultSymbolElements, arg("symbolElements"), ref_int)
    .def("SetDefaultColor", &LegendBox::SetDefaultColor, arg("color"), ref_int)
    .def("SetDefaultAlpha", &LegendBox::SetDefaultAlpha, arg("alpha"), ref_int)
    .def("SetDefaultLineColor", &LegendBox::SetDefaultLineColor, arg("color"), ref_int)
    .def("SetDefaultLineAlpha", &LegendBox::SetDefaultLineAlpha, arg("alpha"), ref_int)
    .def("SetDefaultLineStyle", &LegendBox::SetDefaultLineStyle, arg("style"), ref_int)
    .def("SetDefaultLineWidth", &LegendBox::SetDefaultLineWidth, arg("width"), ref_int)
    .def("SetDefaultMarkerColor", &LegendBox::SetDefaultMarkerColor, arg("color"), ref_int)
    .def("SetDefaultMarkerAlpha", &LegendBox::SetDefaultMarkerAlpha, arg("alpha"), ref_int)
    .def("SetDefaultMarkerStyle", &LegendBox::SetDefaultMarkerStyle, arg("style"), ref_int)
    .def("SetDefaultMarkerSize", &LegendBox::SetDefaultMarkerSize, arg("size"), ref_int)
    .def("SetDefaultFillColor", &LegendBox::SetDefaultFillColor, arg("color"), ref_int)
    .def("SetDefaultFillAlpha", &LegendBox::SetDefaultFillAlpha, arg("alpha"), ref_int)
    .def("SetDefaultFillStyle", &LegendBox::SetDefaultFillStyle, arg("style"), ref_int)
    .def("SetSymbolColScale", &LegendBox::SetSymbolColScale, arg("scale"), ref_int)
    .def("SetSize", &LegendBox::SetSize, arg("width"), arg("height"), ref_int);
  def_position_setters(legendBox);
  def_border_setters(legendBox);
  def_text_setters(legendBox);
  def_fill_setters(legendBox);
  legendBox
    .def("SetTransparent", &LegendBox::SetTransparent, ref_int)
    .def("SetNoBox", &LegendBox::SetNoBox, ref_int)
    .def("SetMargin", &LegendBox::SetMargin, arg("margin"), ref_int)
    .def("SetLineSpacing", &LegendBox::SetLineSpacing, arg("lineSpacing"), ref_int);
}

//**************************************************************************************************
/**
 * Python interface of Plot::Pad::LegendEntry.
 */
//**************************************************************************************************
void export_legend_entry(py::module_& m)
{
  described_class<LegendEntry> legendEntry(m, "LegendEntry");
  legendEntry
    .def(py::init<>())
    .def("Print", &LegendEntry::Print)
    .def("SetLabel", &LegendEntry::SetLabel, arg("label"), ref_int)
    .def("SetRefData", &LegendEntry::SetRefData, arg("refDataID"), ref_int)
    .def("SetSymbolElements", &LegendEntry::SetSymbolElements, arg("symbolElements"), ref_int)
    .def("AddSymbolOf", overload_cast<uint16_t>(&LegendEntry::AddSymbolOf), arg("dataID"), ref_int)
    .def("AddSymbolOf", overload_cast<const vector<uint16_t>&>(&LegendEntry::AddSymbolOf), arg("dataIDs"), ref_int)
    .def("AtTop", &LegendEntry::AtTop, ref_int)
    .def("BeforeData", &LegendEntry::BeforeData, arg("dataID"), ref_int)
    .def("AfterData", &LegendEntry::AfterData, arg("dataID"), ref_int)
    .def("SetColor", &LegendEntry::SetColor, arg("color"), ref_int)
    .def("SetAlpha", &LegendEntry::SetAlpha, arg("alpha"), ref_int);
  def_marker_setters(legendEntry);
  def_line_setters(legendEntry);
  def_fill_setters(legendEntry);
  def_text_setters(legendEntry);
}

//**************************************************************************************************
/**
 * Python interface of Plot::Pad::Shape.
 */
//**************************************************************************************************
void export_shape(py::module_& m)
{
  described_class<Shape> shape(m, "Shape");
  shape
    .def("Print", &Shape::Print)
    .def("SetPadCoordinates", &Shape::SetPadCoordinates, ref_int)
    .def("SetFrameCoordinates", &Shape::SetFrameCoordinates, ref_int)
    .def("SetUserCoordinates", &Shape::SetUserCoordinates, ref_int)
    .def("SetBehindData", &Shape::SetBehindData, ref_int)
    .def("SetOnTop", &Shape::SetOnTop, ref_int)
    .def("SetArrowHead", &Shape::SetArrowHead, arg("style"), ref_int)
    .def("SetArrowSize", &Shape::SetArrowSize, arg("size"), ref_int)
    .def("SetArc", &Shape::SetArc, arg("phiMin"), arg("phiMax"), ref_int)
    .def("SetRotation", &Shape::SetRotation, arg("theta"), ref_int);
  def_line_setters(shape);
  def_fill_setters(shape);
}

//**************************************************************************************************
/**
 * The data of the Python world as ROOT objects: graph(), histo(), histo2d() and table().
 */
//**************************************************************************************************
namespace python_data
{
auto bind_owned(std::uintptr_t addr, const char* className)
{
  py::module_ ROOT = py::module_::import("ROOT");
  py::object BindObject = ROOT.attr("BindObject");
  py::object SetOwnership = ROOT.attr("SetOwnership");
  py::object result = BindObject(addr, ROOT.attr(className));
  SetOwnership(result, true);
  return result;
}

// the numbers of an argument: a numpy array is read in place (any numeric type), any other sequence is converted;
// numpy is only used when the program has loaded it, so plain lists work without numpy installed
struct values_t {
  py::array_t<double, py::array::c_style | py::array::forcecast> array;
  vector<double> list;
  const double* data() const { return array ? array.data() : list.data(); }
  size_t size() const { return array ? static_cast<size_t>(array.size()) : list.size(); }
};

// the masked entries of a numpy masked array as missing values (converting it gives the numbers below the mask): NaN for numbers,
// None for others; anything else is returned as it is
auto without_mask(py::handle input) -> py::object
{
  auto array = py::reinterpret_borrow<py::object>(input);
  py::module_ ma = py::module_::import("numpy").attr("ma");
  if (!py::isinstance(input, ma.attr("MaskedArray")) || !ma.attr("is_masked")(array).cast<bool>()) return array;
  const string kind = array.attr("dtype").attr("kind").cast<string>();
  if (kind == "f") return array.attr("filled")(std::nan(""));
  if (kind == "i" || kind == "u" || kind == "b") return array.attr("astype")("f8").attr("filled")(std::nan(""));
  return array.attr("tolist")();
}

auto values(py::handle input, const string& what)
{
  values_t v;
  if (py::module_::import("sys").attr("modules").contains("numpy")) {
    py::object array = without_mask(input);
    try {
      array = py::module_::import("numpy").attr("asarray")(array);
    } catch (const py::error_already_set&) {
      throw py::type_error("The " + what + " must be a one-dimensional sequence of numbers.");
    }
    // numpy would give the number of days, seconds or nanoseconds they are stored in, and a missing date as a huge negative number
    const string kind = array.attr("dtype").attr("kind").cast<string>();
    if (kind == "M") throw py::type_error("The " + what + " are dates, not numbers: convert them, e.g. to seconds with (values - numpy.datetime64(\"1970-01-01\")) / numpy.timedelta64(1, \"s\"), for a time axis with SetTimeFormat(\"%d.%m.%Y%F1970-01-01 00:00:00 GMT\").");
    if (kind == "m") throw py::type_error("The " + what + " are time differences, not numbers: convert them, e.g. to seconds with values / numpy.timedelta64(1, \"s\").");
    v.array = py::array_t<double, py::array::c_style | py::array::forcecast>::ensure(array);
    if (!v.array || v.array.ndim() != 1) {
      throw py::type_error("The " + what + " must be a one-dimensional sequence of numbers.");
    }
  } else {
    try {
      v.list = input.cast<vector<double>>();
    } catch (const py::cast_error&) {
      throw py::type_error("The " + what + " must be a sequence of numbers.");
    }
  }
  return v;
}

auto weights_for(py::handle weights, size_t n) -> optional<values_t>
{
  if (weights.is_none()) return nullopt;
  values_t w = values(weights, "weights");
  if (w.size() != n) {
    throw py::value_error("The weights must have as many entries as the values.");
  }
  return w;
}

// whether bins are given one by one: no string and, as numpy, no 0-d array (np.array(4) is a number)
auto is_sequence(py::handle bins) -> bool
{
  const bool isScalarArray = py::hasattr(bins, "ndim") && bins.attr("ndim").cast<int>() == 0;
  return py::isinstance<py::sequence>(bins) && !py::isinstance<py::str>(bins) && !isScalarArray;
}

// bins as for numpy.histogram: a number of bins or the bin edges
auto binning(py::handle bins, const string& what) -> std::variant<int32_t, vector<double>>
{
  // True is no number of bins (pybind11 would take it as 1)
  if (py::isinstance<py::bool_>(bins)) throw py::type_error("The " + what + " must be a number of bins or a sequence of bin edges.");
  if (is_sequence(bins)) {
    const values_t v = values(bins, what);
    vector<double> edges(v.data(), v.data() + v.size());
    if (edges.size() < 2 || std::adjacent_find(edges.begin(), edges.end(), std::greater_equal<>()) != edges.end() ||
        !std::all_of(edges.begin(), edges.end(), [](double edge) { return std::isfinite(edge); })) {
      throw py::value_error("The " + what + " must be at least two increasing, finite bin edges.");
    }
    return edges;
  }
  int32_t n = 0;
  try {
    n = bins.cast<int32_t>();
  } catch (const py::cast_error&) {
    throw py::type_error("The " + what + " must be a number of bins or a sequence of bin edges.");
  }
  if (n < 1) {
    throw py::value_error("The " + what + " must be at least 1.");
  }
  return n;
}

// the range of a number of bins: as given, or from the values
auto range_for(const optional<pair<double, double>>& range, const values_t& v, const string& what)
{
  if (range) {
    if (!(range->first < range->second) || !std::isfinite(range->first) || !std::isfinite(range->second)) {
      throw py::value_error("The " + what + " range must be finite, with a lower end below the upper end.");
    }
    return *range;
  }
  if (v.size() == 0) return pair<double, double>{0., 1.};  // as numpy: empty values give empty bins on [0, 1]
  // as numpy: no range from NaN or infinite values
  const bool allFinite = std::all_of(v.data(), v.data() + v.size(), [](double value) { return std::isfinite(value); });
  if (!allFinite) throw py::value_error("The " + what + " values contain NaN or infinite values: give a range or bin edges.");
  auto [minIt, maxIt] = std::minmax_element(v.data(), v.data() + v.size());
  const auto automatic = util::auto_axis_range(*minIt, *maxIt);
  if (!automatic) throw py::value_error("The " + what + " values reach too far for an axis (near the largest double): give a range or bin edges.");
  return *automatic;
}

// as numpy.histogram, the last bin includes its upper edge (ROOT fills the overflow): such values are moved below it, as little
// as the bin lookup allows (with even bins one step can still round into the overflow), in a copy made only if there are any
auto fill_values(const double* v, size_t n, const TAxis* axis, vector<double>& moved) -> const double*
{
  const double upper = axis->GetXmax();
  if (std::find(v, v + n, upper) == v + n) return v;
  double inside = std::nextafter(upper, axis->GetXmin());
  while (axis->FindFixBin(inside) > axis->GetNbins())
    inside = std::nextafter(inside, axis->GetXmin());
  moved.assign(v, v + n);
  std::replace(moved.begin(), moved.end(), upper, inside);
  return moved.data();
}

// NaN belongs to no bin (ROOT's FillN would put it into the overflow and count it as an entry): such entries are left out with a
// warning, infinite values go into the flows as ROOT fills them; returns the entries kept (the columns of all of them in kept)
auto without_nan(const string& name, const vector<const double*>& columns, size_t n, vector<vector<double>>& kept) -> size_t
{
  vector<char> isNaN(n, 0);
  size_t nNaN{};
  for (const double* column : columns) {
    if (!column) continue;
    for (size_t i = 0; i < n; ++i) {
      if (std::isnan(column[i]) && !isNaN[i]) {
        isNaN[i] = 1;
        ++nNaN;
      }
    }
  }
  if (!nNaN) return n;
  kept.assign(columns.size(), {});
  for (size_t c = 0; c < columns.size(); ++c) {
    if (!columns[c]) continue;
    for (size_t i = 0; i < n; ++i) {
      if (!isNaN[i]) kept[c].push_back(columns[c][i]);
    }
  }
  logger::warning("Histogram {}: {} {} with NaN left out (NaN belongs to no bin).", name, nNaN, (nNaN == 1) ? "entry" : "entries");
  return n - nNaN;
}

auto graph(const string& name, py::object xValues, py::object yValues, py::object xErrors, py::object yErrors)
{
  const values_t x = values(xValues, "x values");
  const values_t y = values(yValues, "y values");
  const auto n = x.size();
  if (y.size() != n) {
    throw py::value_error("The x and y values must have the same length.");
  }
  auto errors = [&](py::handle e, const string& what) -> optional<values_t> {
    if (e.is_none()) return nullopt;
    values_t v = values(e, what);
    if (v.size() != n) {
      throw py::value_error("The " + what + " must have as many entries as the points.");
    }
    return v;
  };
  const auto xerr = errors(xErrors, "x errors (xerr)");
  const auto yerr = errors(yErrors, "y errors (yerr)");
  auto* g = new TGraphErrors(static_cast<int>(n), x.data(), y.data(), xerr ? xerr->data() : nullptr, yerr ? yerr->data() : nullptr);
  g->SetName(name.data());
  return bind_owned(reinterpret_cast<std::uintptr_t>(g), "TGraphErrors");
}

// bins counted elsewhere (numpy.histogram, a published table): the counts of the bins between the edges, with their errors if given
auto binned(const string& name, py::handle countValues, py::handle edgeValues, py::handle errorValues)
{
  if (edgeValues.is_none()) throw py::value_error("Counts need the bin edges: histo(name, counts=..., edges=...).");
  const values_t counts = values(countValues, "counts");
  const auto spec = binning(edgeValues, "edges");
  const auto* edges = std::get_if<vector<double>>(&spec);
  if (!edges) throw py::type_error("The edges must be a sequence of bin edges.");
  if (edges->size() != counts.size() + 1) {
    throw py::value_error("The edges must have one entry more than the counts (" + std::to_string(counts.size()) + " counts, " + std::to_string(edges->size()) + " edges).");
  }
  optional<values_t> errors;
  if (!errorValues.is_none()) {
    errors = values(errorValues, "errors");
    if (errors->size() != counts.size()) throw py::value_error("The errors must have as many entries as the counts.");
  }
  TDirectory::TContext noDirectory(nullptr);  // keeps a same-named object in the caller's open file
  auto* h = new TH1D(name.data(), "", static_cast<int>(counts.size()), edges->data());
  h->SetDirectory(nullptr);
  if (errors) h->Sumw2();
  double sum{};
  for (size_t i = 0; i < counts.size(); ++i) {
    const int bin = static_cast<int>(i) + 1;
    h->SetBinContent(bin, counts.data()[i]);
    if (errors) h->SetBinError(bin, errors->data()[i]);
    sum += counts.data()[i];
  }
  // without errors the counts are entries, as if filled (SetBinContent counts one entry per bin); with errors their number is not known
  if (!errors && std::isfinite(sum)) h->SetEntries(sum);
  return bind_owned(reinterpret_cast<std::uintptr_t>(h), "TH1D");
}

auto histo(const string& name, py::object xValues, py::object bins, py::object range, py::object weights, py::object counts, py::object edges, py::object errors)
{
  if (!counts.is_none()) {
    if (!xValues.is_none() || !range.is_none() || !weights.is_none()) {
      throw py::value_error("Counts are the bins themselves: give them with edges (and errors), without values, range or weights.");
    }
    return binned(name, counts, edges, errors);
  }
  if (!edges.is_none() || !errors.is_none()) throw py::value_error("Edges and errors belong to counts: histo(name, counts=..., edges=..., errors=...); values to fill take bins.");
  if (xValues.is_none()) throw py::value_error("Give the values to fill, or the counts of the bins with their edges.");
  const values_t x = values(xValues, "values");
  const auto w = weights_for(weights, x.size());
  const auto spec = binning(bins, "bins");
  optional<pair<double, double>> givenRange;
  if (!range.is_none()) {
    try {
      givenRange = range.cast<pair<double, double>>();
    } catch (const py::cast_error&) {
      throw py::value_error("The range must be (min, max).");
    }
  }
  TDirectory::TContext noDirectory(nullptr);  // keeps a same-named object in the caller's open file
  TH1D* h = nullptr;
  if (const auto* edges = std::get_if<vector<double>>(&spec)) {
    if (givenRange) logger::warning("Histogram {}: the range is not used, since bin edges are given.", name);
    h = new TH1D(name.data(), "", static_cast<int>(edges->size()) - 1, edges->data());
  } else {
    const auto [min, max] = range_for(givenRange, x, "x");
    h = new TH1D(name.data(), "", std::get<int32_t>(spec), min, max);
  }
  h->SetDirectory(nullptr);
  if (w) h->Sumw2();
  vector<vector<double>> kept;
  const size_t n = without_nan(name, {x.data(), w ? w->data() : nullptr}, x.size(), kept);
  const double* xs = kept.empty() ? x.data() : kept[0].data();
  const double* ws = !w ? nullptr : (kept.empty() ? w->data() : kept[1].data());
  vector<double> xMoved;
  if (n) h->FillN(static_cast<int>(n), fill_values(xs, n, h->GetXaxis(), xMoved), ws);
  return bind_owned(reinterpret_cast<std::uintptr_t>(h), "TH1D");
}

auto histo2d(const string& name, py::object xValues, py::object yValues, py::object bins, py::object range, py::object weights)
{
  const values_t x = values(xValues, "x values");
  const values_t y = values(yValues, "y values");
  if (x.size() != y.size()) {
    throw py::value_error("The x and y values must have the same length.");
  }
  const auto w = weights_for(weights, x.size());
  // bins: 50 x 50 by default, one number for both axes, or one entry per axis (a number of bins or the edges)
  py::object binsX = py::int_(50);
  py::object binsY = py::int_(50);
  if (!bins.is_none()) {
    if (is_sequence(bins)) {
      auto perAxis = py::reinterpret_borrow<py::sequence>(bins);
      if (perAxis.size() != 2) {
        throw py::value_error("The bins must be a number, (nx, ny) or (x edges, y edges).");
      }
      binsX = perAxis[0];
      binsY = perAxis[1];
    } else {
      binsX = binsY = bins;
    }
  }
  optional<pair<double, double>> rangeX, rangeY;
  if (!range.is_none()) {
    // as numpy: ((xmin, xmax), (ymin, ymax)), where an axis may be None (its range from the values)
    try {
      std::tie(rangeX, rangeY) = range.cast<pair<optional<pair<double, double>>, optional<pair<double, double>>>>();
    } catch (const py::cast_error&) {
      throw py::value_error("The range must be ((xmin, xmax), (ymin, ymax)), an axis may be None.");
    }
  }
  const auto specX = binning(binsX, "x bins");
  const auto specY = binning(binsY, "y bins");
  TDirectory::TContext noDirectory(nullptr);  // keeps a same-named object in the caller's open file
  TH2D* h = nullptr;
  if (std::holds_alternative<int32_t>(specX) && std::holds_alternative<int32_t>(specY)) {
    const auto [xMin, xMax] = range_for(rangeX, x, "x");
    const auto [yMin, yMax] = range_for(rangeY, y, "y");
    h = new TH2D(name.data(), "", std::get<int32_t>(specX), xMin, xMax, std::get<int32_t>(specY), yMin, yMax);
  } else {
    // an axis given by a number of bins gets evenly spaced edges
    auto edgesOf = [&](const std::variant<int32_t, vector<double>>& spec, const optional<pair<double, double>>& axisRange, const values_t& v, const string& axis) {
      if (const auto* edges = std::get_if<vector<double>>(&spec)) {
        if (axisRange) logger::warning("Histogram {}: the {} range is not used, since {} bin edges are given.", name, axis, axis);
        return *edges;
      }
      const auto [min, max] = range_for(axisRange, v, axis);
      const int32_t n = std::get<int32_t>(spec);
      vector<double> edges(n + 1);
      for (int32_t i = 0; i < n; ++i) {
        edges[i] = min + (max - min) * i / n;
      }
      edges[n] = max;  // exactly: the computed one can come out below it
      return edges;
    };
    const vector<double> edgesX = edgesOf(specX, rangeX, x, "x");
    const vector<double> edgesY = edgesOf(specY, rangeY, y, "y");
    h = new TH2D(name.data(), "", static_cast<int>(edgesX.size()) - 1, edgesX.data(), static_cast<int>(edgesY.size()) - 1, edgesY.data());
  }
  h->SetDirectory(nullptr);
  if (w) h->Sumw2();
  vector<vector<double>> kept;
  const size_t n = without_nan(name, {x.data(), y.data(), w ? w->data() : nullptr}, x.size(), kept);
  const double* xs = kept.empty() ? x.data() : kept[0].data();
  const double* ys = kept.empty() ? y.data() : kept[1].data();
  const double* ws = !w ? nullptr : (kept.empty() ? w->data() : kept[2].data());
  vector<double> xMoved, yMoved;
  if (n) h->FillN(static_cast<int>(n), fill_values(xs, n, h->GetXaxis(), xMoved), fill_values(ys, n, h->GetYaxis(), yMoved), ws);
  return bind_owned(reinterpret_cast<std::uintptr_t>(h), "TH2D");
}

// a table as a tree, from a dict of arrays, a numpy structured array or a pandas DataFrame (anything with columns and item access),
// or from a 2d array (rows x columns, as pandas reads it) with the names given in columns:
// numbers and bools keep their type, strings become string branches, other columns are skipped with a warning
auto table(const string& name, py::object data, py::object columnNames)
{
  py::module_ np;
  try {
    np = py::module_::import("numpy");
  } catch (const py::error_already_set&) {
    throw std::runtime_error("table() needs numpy.");
  }
  vector<pair<string, py::array>> columns;
  auto add = [&](py::handle key, py::handle column) {
    columns.emplace_back(py::str(key).cast<string>(), np.attr("asarray")(without_mask(column)).cast<py::array>());
  };
  const bool isDict = py::isinstance<py::dict>(data);
  const bool isStructured = py::hasattr(data, "dtype") && py::hasattr(data.attr("dtype"), "names") && !data.attr("dtype").attr("names").is_none();
  const bool isFrame = py::hasattr(data, "columns");
  if (!columnNames.is_none()) {
    if (isDict || isStructured || isFrame) {
      throw py::type_error("columns= names the columns of an array without names; a dict, DataFrame or structured array has its own.");
    }
    vector<string> names;
    try {
      names = columnNames.cast<vector<string>>();
    } catch (const py::cast_error&) {
      throw py::type_error("columns= must be a list of names.");
    }
    auto matrix = np.attr("asarray")(without_mask(data)).cast<py::array>();
    if (matrix.ndim() == 1 && names.size() == 1) {
      columns.emplace_back(names[0], matrix);
    } else if (matrix.ndim() != 2) {
      throw py::value_error("columns= needs a 2D array (rows x columns), or a 1D array and one name.");
    } else if (static_cast<size_t>(matrix.shape(1)) != names.size()) {
      throw py::value_error("The array has " + std::to_string(matrix.shape(1)) + " columns, but " + std::to_string(names.size()) + " names are given.");
    } else {
      py::object byColumn = matrix.attr("T");
      for (size_t i = 0; i < names.size(); ++i) {
        add(py::str(names[i]), byColumn[py::int_(i)]);
      }
    }
  } else if (isDict) {
    for (auto [key, column] : py::reinterpret_borrow<py::dict>(data))
      add(key, column);
  } else if (isStructured) {
    for (auto key : data.attr("dtype").attr("names"))
      add(key, data[key]);
  } else if (isFrame) {
    for (auto key : data.attr("columns"))
      add(key, data[key]);
  } else {
    throw py::type_error("A table must be a dict of arrays, a numpy structured array or a pandas DataFrame, or a 2D array with columns=[names].");
  }

  TDirectory::TContext noDirectory(nullptr);  // keeps a same-named object in the caller's open file
  auto tree = std::make_unique<TTree>(name.data(), "");
  tree->SetDirectory(nullptr);
  std::deque<std::any> buffers;  // what the branches read when filling (a deque keeps the addresses)
  vector<std::function<void(py::ssize_t)>> setters;
  std::set<string> names;
  py::ssize_t nRows = -1;
  auto skip = [&](const string& column, const string& reason) {
    logger::warning("Table {}: column '{}' is skipped ({}).", name, column, reason);
  };
  for (auto& entry : columns) {
    const auto& column = entry.first;  // plain references: lambdas cannot capture structured bindings in C++17
    const auto& array = entry.second;
    if (column.empty() || column.find_first_of("/[]:") != string::npos) {
      skip(column, "a branch name cannot be empty or contain / [ ] :");
      continue;
    }
    if (!names.insert(column).second) {
      skip(column, "a column of the same name comes first");
      continue;
    }
    if (array.ndim() != 1) {
      skip(column, "only one value per row is supported");
      continue;
    }
    if (nRows < 0) {
      nRows = array.shape(0);
    } else if (array.shape(0) != nRows) {
      throw py::value_error("All columns of a table must have the same length.");
    }
    auto numeric = [&](auto zero, const char* leafType) {
      using T = decltype(zero);
      auto typed = py::array_t<T, py::array::forcecast>::ensure(array);
      auto& buffer = std::any_cast<T&>(buffers.emplace_back(zero));
      tree->Branch(column.data(), &buffer, (column + "/" + leafType).data());
      // copied byte by byte: a column of a structured array, or of a buffer at an odd offset, is not aligned for T
      setters.emplace_back([typed, &buffer](py::ssize_t i) { std::memcpy(&buffer, reinterpret_cast<const char*>(typed.data()) + i * typed.strides(0), sizeof(T)); });
    };
    // kind and size read from Python: older pybind11 reads them from the descriptor struct, whose layout changed with numpy 2
    const char kind = array.dtype().attr("kind").cast<string>()[0];
    const auto bytes = array.dtype().attr("itemsize").cast<int32_t>();
    if (kind == 'f' && bytes == 8) {
      numeric(double_t{}, "D");
    } else if (kind == 'f' && bytes <= 4) {
      numeric(float_t{}, "F");
    } else if (kind == 'i' && bytes == 1) {
      numeric(int8_t{}, "B");
    } else if (kind == 'i' && bytes == 2) {
      numeric(int16_t{}, "S");
    } else if (kind == 'i' && bytes == 4) {
      numeric(int32_t{}, "I");
    } else if (kind == 'i' && bytes == 8) {
      numeric(int64_t{}, "L");
    } else if (kind == 'u' && bytes == 1) {
      numeric(uint8_t{}, "b");
    } else if (kind == 'u' && bytes == 2) {
      numeric(uint16_t{}, "s");
    } else if (kind == 'u' && bytes == 4) {
      numeric(uint32_t{}, "i");
    } else if (kind == 'u' && bytes == 8) {
      numeric(uint64_t{}, "l");
    } else if (kind == 'b') {
      numeric(bool{}, "O");
    } else if (kind == 'U' || kind == 'S' || kind == 'O') {
      py::list items = array.attr("tolist")();
      const bool strings = std::all_of(items.begin(), items.end(), [](py::handle item) { return py::isinstance<py::str>(item) || py::isinstance<py::bytes>(item); });
      if (!strings) {
        skip(column, "its values are neither numbers of one type nor all strings (missing values count as neither); convert it, e.g. with astype() or fillna()");
        continue;
      }
      auto& buffer = std::any_cast<string&>(buffers.emplace_back(string{}));
      tree->Branch(column.data(), &buffer);
      setters.emplace_back([items, &buffer](py::ssize_t i) { buffer = items[static_cast<size_t>(i)].cast<string>(); });
    } else {
      skip(column, "its type " + py::str(array.dtype()).cast<string>() + " is not supported");
    }
  }
  if (setters.empty()) {
    throw py::value_error("Table " + name + " has no column that can be stored.");
  }
  for (py::ssize_t i = 0; i < nRows; ++i) {
    for (auto& set : setters)
      set(i);
    tree->Fill();
  }
  tree->ResetBranchAddresses();  // the buffers end here
  return bind_owned(reinterpret_cast<std::uintptr_t>(tree.release()), "TTree");
}
}  // end namespace python_data

void export_python_data_interfaces(py::module_& m)
{
  m.def("graph", python_data::graph, "A TGraphErrors through the points (x, y), with optional symmetric errors (one per point), like matplotlib's errorbar.",
        arg("name"), arg("x"), arg("y"), arg("xerr") = py::none(), arg("yerr") = py::none());
  m.def("histo", python_data::histo,
        "A TH1D filled with the values, like numpy.histogram: bins is a number (with the range taken from the values if not given, widened by 1% on each side) or the bin edges; "
        "with weights the errors come from the sum of the squared weights. "
        "Bins counted elsewhere are given as counts with their edges (one more than the counts, e.g. both from numpy.histogram) and optionally their errors, instead of values.",
        arg("name"), arg("values") = py::none(), arg("bins") = 100, arg("range") = py::none(), arg("weights") = py::none(),
        py::kw_only(), arg("counts") = py::none(), arg("edges") = py::none(), arg("errors") = py::none());
  m.def("histo2d", python_data::histo2d,
        "A TH2D filled with the pairs (x, y), like numpy.histogram2d (but 50 x 50 bins by default, a range from the values widened by 1%): bins is one number for both axes, (nx, ny) or (x edges, y edges), "
        "where a number and edges can be mixed; range is ((x0, x1), (y0, y1)); optional weights.",
        arg("name"), arg("x"), arg("y"), arg("bins") = py::none(), arg("range") = py::none(), arg("weights") = py::none());
  m.def("table", python_data::table,
        "A tree with one branch per column of a dict of arrays, a numpy structured array or a pandas DataFrame, or of a 2D array (rows x columns) "
        "with the names in columns, to be used with Project1D, Filter, Define: "
        "numbers and bools keep their type, strings become std::string, other columns are skipped with a warning; missing numbers (masked or NA) are NaN.",
        arg("name"), arg("data"), arg("columns") = py::none());
}

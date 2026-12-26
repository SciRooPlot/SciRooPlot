"""C++ and Python have the same interface.

Every public method of the headers (as the API reference lists them, generated from the headers) has a Python binding of the same name
and parameter names, unless the reference marks it C++ only, and every binding is such a method. Operators are compared by their number
of parameters (Python cannot name them). The default values are the same (an empty optional, list or text {} of C++ is None, [] or '' of Python;
objects made by a constructor are not compared). The differences by design are listed below with their reason. The message functions of
the C++ logger (Logger.h) are those of Python's SciRooPlot.logger. The comments of the headers on the classes and methods are the texts
help() shows for them.
Covers: the differences by design between the C++ and the Python interface (listed below); the classes the stubs declare for the data of
a pad by its number.
"""

import importlib.util
import math
import os

import re

from srptest import S, SOURCE, check, cpp_interface, finish, python_interface

OPERATORS = {"__call__": "operator()", "__getitem__": "operator[]", "__iadd__": "operator+="}
# bindings without a method in the reference
PYTHON_ONLY = {
    ("*", "Scatter", ("x", "y", "*", "yErr")): "Scatter(x, y, \"0\", yErr) with the name of the argument",
    ("*", "Print", ()): "the reference leaves Print out",
    ("Data", "GetDataSource", ()): "the reference lists only the getters giving access to parts of the definition",
    ("Data", "__init__", ("nameAndSource",)): "a list [name, data source] wherever a Data is taken",
    ("PlotManager", "Show", ("plot",)): "a plot below the cell of a notebook, which only Python has",
    ("PlotManager", "Show", ("*args", "layout")): "data in memory shown without a definition, which only Python has",
    ("BasePlotShape", "__init__", ()): "the implicit constructor of C++",
    ("Data", "__init__", ("other",)): "the copy constructor of C++",
    ("Ratio", "__init__", ("other",)): "the copy constructor of C++",
    ("Plot", "operator[]", 1): "described in the remark of the class",
    ("Pad", "operator[]", 1): "described in the remark of the class",
    ("Plot", "operator+=", 1): "described in the remark of the class",
    ("Pad", "operator+=", 1): "described in the remark of the class",
}
# methods of the reference without a binding
CPP_ONLY = {
    ("PlotManager", "AddDataSource", ("dataSource", "inputs", "replace")): "one binding takes a path, a list of them, an object or a list of objects",
    ("PlotManager", "AddDataSource", ("dataSource", "input", "replace")): "one binding takes a path, a list of them, an object or a list of objects",
}


def key(cls, method, params):
    method = OPERATORS.get(method, method)
    return (cls, method, len(params) if method.startswith("operator") else tuple(params))


cppInterface, pyInterface = cpp_interface(), python_interface()
cpp = {key(cls, method, params) for cls, method, params, only, _ in cppInterface if not only}
py = {key(cls, method, [p[0] for p in params]) for cls, method, params in pyInterface}
for cls, method, params in sorted(cpp - py, key=str):
    reason = CPP_ONLY.get((cls, method, params))
    check(f"{cls}::{method}({params}) has a binding" + (f" (not needed: {reason})" if reason else ""), bool(reason), "no binding of these parameter names")
for cls, method, params in sorted(py - cpp, key=str):
    reason = PYTHON_ONLY.get((cls, method, params)) or PYTHON_ONLY.get(("*", method, params))
    check(f"Python {cls}.{method}({params}) is a method of the headers" + (f" (by design: {reason})" if reason else ""), bool(reason), "no method of these parameter names")
check("every method of the headers is compared", len(cpp & py) > 400, f"{len(cpp & py)} in both")
# every setter of Data is one of Ratio too: Ratio's bindings take it from the C++ Ratio, which compiles only if Ratio returns itself from it
NOT_RATIO = {
    ("__init__", ()): "the constructors of a Ratio take its two sides",
    ("__init__", ("name", "dataSource", "label")): "the constructors of a Ratio take its two sides",
    ("__init__", ("nameAndSource",)): "the constructors of a Ratio take its two sides",
    ("__call__", ("name", "dataSource")): "makes new data from the appearance",
    ("GetDataSource", ()): "a getter",
    ("AsRatio", ()): "the ratio a Data is",
    ("Scatter", ("x", "y", "z")): "a 2d graph cannot be divided",
}
dataMethods = {(method, tuple(p[0] for p in params)) for cls, method, params in pyInterface if cls == "Data"}
ratioMethods = {(method, tuple(p[0] for p in params)) for cls, method, params in pyInterface if cls == "Ratio"}
for method, params in sorted(dataMethods - ratioMethods - set(NOT_RATIO)):
    check(f"Data.{method}({', '.join(params)}) is a method of Ratio too", False, "a Ratio would return its Data part: add it to Ratio and to its bindings")
check("the setters of Data are compared with those of Ratio", len(dataMethods & ratioMethods) > 80 and set(NOT_RATIO) <= dataMethods - ratioMethods, f"{len(dataMethods & ratioMethods)} in both, not in Data or in Ratio: {sorted(set(NOT_RATIO) - (dataMethods - ratioMethods))}")


def default(text, lang):
    """a default value in a form comparable between the languages (None: not compared)"""
    text = text.strip()
    if lang == "py":
        text = re.sub(r"^<\w+\.(\w+): -?\d+>$", r"\1", text)  # an enumeration value
        if text.startswith(("'", '"')):
            return ("text", text[1:-1])
        return {"True": True, "False": False, "None": "empty", "[]": "empty"}.get(text, text)
    if text.startswith('"'):
        return ("text", text[1:-1])
    if text.endswith(")") or text.startswith("{{"):
        return None  # an object made by a constructor
    return {"true": True, "false": False, "{}": "empty"}.get(text, re.sub(r"(?<=\d)\.?f$|(?<=\d)\.$", "", text))


def same(a, b):
    if {a, b} <= {"empty", ("text", "")}:
        return True  # {} of C++ is also an empty text
    try:
        return math.isclose(float(a), float(b))
    except (TypeError, ValueError):
        return a == b


pyDefaults = {key(cls, method, [p[0] for p in params]): [p[2] for p in params] for cls, method, params in pyInterface}
for cls, method, params, only, defaults in cppInterface:
    k = key(cls, method, params)
    if only or k not in pyDefaults:
        continue
    for name, cppDefault, pyDefault in zip(params, defaults, pyDefaults[k]):
        a = default(cppDefault, "cpp") if cppDefault else None
        b = default(pyDefault, "py") if pyDefault else None
        if cppDefault and a is None:
            continue
        check(f"{cls}::{method}: default of {name} the same", same(a, b), f"C++ {cppDefault}, Python {pyDefault}")
# the data of a pad by its number: the stubs name both classes the bindings hand out, the Data and the Ratio
with open(os.path.join(os.path.dirname(S.__file__), "SciRooPlot-stubs", "__init__.pyi"), encoding="utf-8") as f:
    stubs = f.read()
pad = S.Plot("stubs", "g")[1]
pad.AddData("h", "in")
pad.AddRatio(("h", "in"), ("g", "in"))
for method, call in (("__call__", pad.__call__), ("GetData", pad.GetData)):
    declared = re.search(rf"(?ms)^class Pad:.*?^    def {method}\(self, \w+: int\) -> ([^\n]*):$", stubs)
    declared = set(declared.group(1).split(" | ")) if declared else set()
    handed = {type(call(dataID)).__name__ for dataID in (1, 2)}
    check(f"the stubs declare the classes Pad.{method} hands out for the data and the ratio of a pad", handed == {"Data", "Ratio"} and handed <= declared, f"handed out {sorted(handed)}, declared {sorted(declared)}")
# the comments of the headers, as the build takes them for the bindings: in the help of the class or method, unless Python does not have it
spec = importlib.util.spec_from_file_location("reference", os.path.join(SOURCE, "scripts", "generate-api-reference.py"))
reference = importlib.util.module_from_spec(spec)
spec.loader.exec_module(reference)
headers = {name: (reference.ROOT / "include/SciRooPlot" / name).read_text() for name in reference.HEADERS}
missing, described = [], 0
for name, arguments, text in reference.descriptions(headers):
    cls, _, method = name.partition(".")
    params = tuple(arguments.split(",")) if arguments else ()
    if method and key(cls, method, params) not in py:
        continue
    owner = getattr(S, cls, None) or getattr(S.PlotManager, cls, None)
    help_ = (getattr(owner, method) if method else owner).__doc__ if owner else ""
    described += 1
    if owner and text not in (help_ or ""):
        missing.append(f"{name}({arguments})")
check("the help of Python shows the comments of the headers", not missing and described > 150, f"{described} described, not shown: {missing}")
named = S.Plot("name", "group").AppendGroup("sub")
check("a plot tells its name and group", (named.GetName(), named.GetGroup()) == ("name", "group/sub"), f"{named.GetName()}, {named.GetGroup()}")
# the message functions of the C++ logger (those taking a format or none; a hint also its id; not those of the library, in logger::detail)
# and of SciRooPlot.logger
with open(os.path.join(SOURCE, "include", "SciRooPlot", "Logger.h"), encoding="utf-8") as f:
    public = re.sub(r"(?ms)^namespace detail\n\{.*?^\}  // end namespace detail\n", "", f.read())
    cppLogger = set(re.findall(r"^inline void (\w+)\((?:(?:hint_id_t about, )?std::string_view fmt_str, Args&&\.\.\. args)?\)", public, re.M))
pyLogger = {name for name in dir(S.logger) if not name.startswith("_")}
check("the message functions of the C++ logger are those of Python's SciRooPlot.logger", cppLogger == pyLogger and len(cppLogger) > 5, f"C++ only {sorted(cppLogger - pyLogger)}, Python only {sorted(pyLogger - cppLogger)}")
finish()

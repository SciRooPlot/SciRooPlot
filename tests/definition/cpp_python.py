"""The plot definition is the same written in C++ and in Python.

The cases are those of round_trip.py (every overload on every object it can be called on, in every variant of its values), each written
in both languages, and the C++ forms that Python has no spelling for (braced lists that could be ambiguous between overloads, the
type each call returns): a C++ program saves them as Python does. Reference: the file Python saves.
- the program compiles (checked with g++ and clang++, where there, -Wall -Wextra without warnings) and runs;
- every plot is the same as Python's, value by value, and each call gives the same messages (a thrown exception the same text).
Cases written only in Python (a list for a Data) are left out. The invalid values of definition/setter_checks.py are reported alike in
both languages (but values Python's conversion of the argument refuses, which C++ converts itself).
Covers: braced lists of projections, of contour levels and of hex colours, a ratio reached again after selecting a side, invalid values
reported alike in both languages, an axis assigned from another one, plots saved by a program with a decimal-comma locale, choices of a
setting without its description.
"""

import os
import shutil

from srptest import S, SETTER_HOSTS, WORK, call, captured, check, cpp_program, finish, info_plots, left_out, literal, run, setter_cases, setter_invalid, skip, syntax_check

if not (shutil.which("cmake") and (shutil.which("c++") or shutil.which("g++") or shutil.which("clang++"))):
    skip("compiler")

cases, problems = setter_cases()
check("every overload of the interface has a case", not problems, "; ".join(problems))
cases = [case for case in cases if case["cpp"] is not None]
# C++ forms: braced lists for the projections of histograms and trees (Project/Profile share names; a single range also fits the weight
# or the profile string, two strings the iterator constructor of std::vector<uint8_t>), the Ratio returned by each call
BRACED = [
    ('Project([2], [(0, 10, 50)])', "Project({2}, {{0, 10, 50}})"),
    ('Profile([2], [(0, 10, 50)])', "Profile({2}, {{0, 10, 50}})"),
    ('Profile(3, [0, 1], [(2, 10, 50)])', "Profile(3, {0, 1}, {{2, 10, 50}})"),
    ('Profile(1, [0])', "Profile(1, {0})"),
    ('Project([2])', "Project({2})"),
    ('Project([2, 0], [(1, 20, 80), (3, 10, 40)])', "Project({2, 0}, {{1, 20, 80}, {3, 10, 40}})"),
    ('Project([0], [(2, 1., 5.)])', "Project({0}, {{2, 1., 5.}})"),
    ('Project([0], [(2, 1, 5)], bin_numbers)', "Project({0}, {{2, 1, 5}}, bin_numbers)"),
    ('ProfileX(1, 5, bin_numbers)', "ProfileX(1, 5, bin_numbers)"),
    ('Project(["x"])', 'Project({"x"})'),
    ('Project(["x", "y"])', 'Project({"x", "y"})'),
    ('Project([("x", 50), ("y", 20)], "w")', 'Project({{"x", 50}, {"y", 20}}, "w")'),
    ('Profile(["x"], "y")', 'Profile({"x"}, "y")'),
    ("SetContours([0.5, 2.0])", "SetContours({0.5, 2.})"),
    ("SetContours([0.5])", "SetContours({0.5})"),
    ("SetContours([5.0])", "SetContours({5})"),  # one level at 5, as the list in Python
    ("RebinX(2)", "RebinX({2})"),  # one number: groups of bins, for data and ratios alike
    ("RebinY([0., 1., 5.])", "RebinY({0., 1., 5.})"),
]
for i, (py, cpp) in enumerate(BRACED):
    for host, expr in (("data", 'p[1].AddData("h", "s")'), ("ratio", 'p[1].AddRatio("h", "s", "h2", "s2").Denom()')):
        tail = ".SetCorrelated()" if host == "ratio" else ".SetColor(633)"  # SetCorrelated: only a Ratio has it
        cases.append(
            {"cls": "C++", "method": cpp, "params": (), "host": host, "variant": "braced", "why": "braced lists of projections", "py": f'p = Plot("{{name}}", "g", "1d")\n{expr}.{py}{tail}\npm.AddPlot(p)', "cpp": f'{{\n  Plot p("{{name}}", "g", "1d");\n  {expr}.{cpp}{tail};\n  pm.AddPlot(p);\n}}'}
        )

# braced lists of colours given as hex strings of the same length (no pair of pointers taken as the range of a list); of pad defaults and
# of the colour overview
for setter in ("SetDefaultColors", "SetDefaultMarkerColors", "SetDefaultLineColors", "SetDefaultFillColors"):
    cases.append(
        {
            "cls": "C++",
            "method": f'{setter}({{"#ff0000", "#00ff00"}})',
            "params": (),
            "host": "pad",
            "variant": "braced",
            "why": "braced lists of hex colours",
            "py": f'p = Plot("{{name}}", "g", "1d")\np[1].{setter}(["#ff0000", "#00ff00"])\np[1].AddData("h", "s")\npm.AddPlot(p)',
            "cpp": f'{{\n  Plot p("{{name}}", "g", "1d");\n  p[1].{setter}({{"#ff0000", "#00ff00"}});\n  p[1].AddData("h", "s");\n  pm.AddPlot(p);\n}}',
        }
    )
cases.append(
    {
        "cls": "C++",
        "method": 'AddColorOverview(name, group, {"#ff0000", "#00ff00"})',
        "params": (),
        "host": "statement",
        "variant": "braced",
        "why": "braced lists of hex colours",
        "py": 'pm.AddColorOverview("{name}", "g", ["#ff0000", "#00ff00"])',
        "cpp": '{\n  pm.AddColorOverview("{name}", "g", {"#ff0000", "#00ff00"});\n}',
    }
)

# a ratio reached again as plot[n](i) after a selection of a side: its modifiers act on the ratio itself in both languages
for side in ("Numer()", "Denom()", "Both()"):
    cases.append(
        {
            "cls": "C++",
            "method": f"AddRatio(...).{side}.Normalize(); p[1](1).Scale(2.)",
            "params": (),
            "host": "ratio",
            "variant": "reached again",
            "why": "modifiers of a ratio reached again",
            "py": f'p = Plot("{{name}}", "g", "1d")\np[1].AddRatio("h", "s", "h2", "s2").{side}.Normalize()\np[1](1).Scale(2.0)\npm.AddPlot(p)',
            "cpp": f'{{\n  Plot p("{{name}}", "g", "1d");\n  p[1].AddRatio("h", "s", "h2", "s2").{side}.Normalize();\n  p[1](1).Scale(2.);\n  pm.AddPlot(p);\n}}',
        }
    )

# assignments by references to data and an added plot that holds only settings, in C++ (Python assigns whole pads, its plots have names)
for method, py, cpp in (
    (
        "p[1](1) = p[2](1) of ratios",
        'p[1].AddRatio("h2", "s2", "h", "s").SetCorrelated().Denom().Scale(3.0)\np[2].AddRatio("h2", "s2", "h", "s").SetCorrelated().Denom().Scale(3.0)',
        'p[1].AddRatio("a", "s", "b", "s").Numer().Scale(2.);\n  p[2].AddRatio("h2", "s2", "h", "s").SetCorrelated().Denom().Scale(3.);\n  p[1](1) = p[2](1);',
    ),
    ("p[1](1) = p[2](1) of data", 'p[1].AddData("h2", "s2").Scale(2.0)\np[2].AddData("h2", "s2").Scale(2.0)', 'p[1].AddData("h", "s");\n  p[2].AddData("h2", "s2").Scale(2.);\n  p[1](1) = p[2](1);'),
    (
        "p += Plot() with settings",
        'p.SetBasePlot("1d").SetDescription("what it shows")\np[1].AddData("h", "s")\np[1]["X"].SetLog()\np.SetWidth(500)',
        'p.SetDescription("what it shows");\n  p[1].AddData("h", "s");\n  Plot settings;\n  settings[1][\'X\'].SetLog();\n  settings.SetWidth(500);\n  p += settings;',
    ),
):
    cases.append(
        {
            "cls": "C++",
            "method": method,
            "params": (),
            "host": "plot",
            "variant": "assigned",
            "why": "data and plots put in place of others",
            "py": f'p = Plot("{{name}}", "g", "1d")\n{py}\npm.AddPlot(p)',
            "cpp": f'{{\n  Plot p("{{name}}", "g", "1d");\n  {cpp}\n  pm.AddPlot(p);\n}}',
        }
    )

# an axis assigned in C++ (Python has no assignment of axes) takes the settings of the other one and stays the axis of its place
for source, how in (("p[1]['X']", "from the X axis"), ("axis", "from an axis of no pad")):
    settings = '.SetTitle("title").SetRange(1., 2.).SetLabels({{1., "one"}})'
    cases.append(
        {
            "cls": "C++",
            "method": f"p[1]['Y'] = {source}",
            "params": (),
            "host": "pad",
            "variant": "assigned",
            "why": f"an axis assigned {how}",
            "py": 'p = Plot("{name}", "g", "1d")\n' + "".join(f'p[1]["{axis}"].SetTitle("title").SetRange(1.0, 2.0).SetLabels([(1.0, "one")])\n' for axis in ("XY" if source != "axis" else "Y")) + "pm.AddPlot(p)",
            "cpp": '{\n  Plot p("{name}", "g", "1d");\n  ' + ("Plot::Pad::Axis axis;\n  " if source == "axis" else "") + f"{source}{settings};\n  p[1]['Y'] = {source};\n  pm.AddPlot(p);\n}}",
        }
    )


# invalid values (those of definition/setter_checks.py) on every setter where they are meant: each is reported alike in both languages;
# values Python's conversion refuses (a number out of the range of an integer type, a wrong type) are left out: C++ converts them itself
SKIPPED = ("PlotManager", "PanelLayout", "Panel", "BasePlotShape")  # as in setter_checks.py
for case in list(cases):
    if case["cls"] == "C++" or case["variant"] != "plain" or not case["meant"] or case["unset"] or case["host"] in ("statement", "base", "base_pad", "c") or case["cls"] in SKIPPED:
        continue
    py, cpp = SETTER_HOSTS[case["cls"]][case["host"]]
    for i, param in enumerate(case["params"]):
        for bad in setter_invalid(case["cls"], case["method"], param):
            if isinstance(bad, list) and len(bad) == 1:
                continue  # {x} in C++ is the scalar overload (Python's [x] the list)
            given = list(case["values"])
            given[i] = bad
            invalid = {**case, "variant": f"invalid {param}={literal(bad, 'py')}", "py": py.replace("{call}", call(case["method"], given, "py")), "cpp": cpp.replace("{call}", call(case["method"], given, "cpp"))}
            cases.append(invalid)


def label(case):
    variant = f" {case['variant']}" if case["variant"] != "plain" else ""
    return f"{case['cls']}.{case['method']}({', '.join(case['params'])}) on {case['host']}{variant}" + (f" [{case['why']}]" if case.get("why") else "")


pm = S.PlotManager("python")
namespace = dict(vars(S), pm=pm)
for i, case in enumerate(cases):
    case["name"] = f"c{i}"
    result, printed = captured(lambda case=case: exec(case["py"].replace("{name}", case["name"]), namespace))  # noqa: S102  the cases
    # what the call reports (a thrown exception as its message), as C++ prints it
    case["messages"] = [line.strip() for line in printed.splitlines() if line.strip()] + ([f"thrown: {result}"] if isinstance(result, Exception) else [])
    case["converted"] = isinstance(result, TypeError)  # refused by Python's conversion of the argument
cases = [case for case in cases if not (case["converted"] and case["variant"].startswith("invalid"))]
pyFile, cppFile = os.path.join(WORK, "python.info"), os.path.join(WORK, "cpp.info")
pm.SavePlots(file=pyFile)

# the C++ program: the cases in functions of 100 (the compiler needs less memory for many small functions than for one large one)
chunks = [cases[i : i + 100] for i in range(0, len(cases), 100)]
functions = []
for n, chunk in enumerate(chunks):
    body = "\n".join(f'std::cout << "CASE {case["name"]}" << std::endl;\ntry\n{case["cpp"].replace("{name}", case["name"])}\ncatch (const std::exception& ex) {{\n  std::cout << "thrown: " << ex.what() << std::endl;\n}}' for case in chunk)
    functions.append(f"void define{n}(PlotManager& pm)\n{{\n{body}\n}}\n")
source = f"""#include "SciRooPlot/PlotManager.h"

#include <iostream>
#include <limits>
#include <locale>
#include <string>
#include <type_traits>

using namespace SciRooPlot;
using Data = Plot::Pad::Data;
using Ratio = Plot::Pad::Ratio;
using LegendEntry = Plot::Pad::LegendEntry;
using StatsBox = Plot::Pad::StatsBox;

{chr(10).join(functions)}
// two choices of a setting without its description do not compile (they would be taken as the begin and end of the description)
template <typename T>
auto twoChoices(T* pm) -> decltype(pm->Setting("system", "pp", {{"pp", "PbPb"}}), std::true_type{{}});
std::false_type twoChoices(...);
static_assert(!decltype(twoChoices(static_cast<PlotManager*>(nullptr)))::value);

// nor does a bool after a projection range, which says what its numbers are only by a name
template <typename T, typename Unit>
auto projects(T* data, Unit unit) -> decltype(data->ProjectX(1., 5., unit), data->Project({{0}}, {{{{1, 1., 5.}}}}, unit), std::true_type{{}});
std::false_type projects(...);
static_assert(decltype(projects(static_cast<Data*>(nullptr), bin_numbers))::value);
static_assert(!decltype(projects(static_cast<Data*>(nullptr), true))::value);
static_assert(!std::is_convertible_v<decltype(bin_numbers), double>);  // ProjectX(5, bin_numbers): no limit of the range

// nor does a single limit: a range has two or there is none
template <typename T>
auto projectsFrom(T* data) -> decltype(data->ProjectX(2.), std::true_type{{}});
std::false_type projectsFrom(...);
template <typename T>
auto normalizesFrom(T* data) -> decltype(data->Normalize(2.), std::true_type{{}});
std::false_type normalizesFrom(...);
static_assert(!decltype(projectsFrom(static_cast<Data*>(nullptr)))::value && !decltype(projectsFrom(static_cast<Ratio*>(nullptr)))::value);
static_assert(!decltype(normalizesFrom(static_cast<Data*>(nullptr)))::value);

// the numbers of a locale with a decimal comma and grouped thousands
struct comma_t : std::numpunct<char> {{
  char do_decimal_point() const override {{ return ','; }}
  char do_thousands_sep() const override {{ return '.'; }}
  std::string do_grouping() const override {{ return "\\3"; }}
}};

// a ratio and other data do not replace each other
bool refusesOtherKind()
{{
  Plot p("p", "g", "1d");
  p[1].AddRatio("h", "s", "h2", "s2");
  p[1].AddData("h", "s");
  int nRefused = 0;
  for (auto [to, from] : {{std::pair{{1, 2}}, std::pair{{2, 1}}}}) {{
    try {{
      p[1](to) = p[1](from);
    }} catch (const std::invalid_argument&) {{
      ++nRefused;
    }}
  }}
  return nRefused == 2;
}}

int main()
{{
  PlotManager pm("cpp");
  if (!refusesOtherKind()) return 1;
{chr(10).join(f"  define{n}(pm);" for n in range(len(chunks)))}
  std::locale::global(std::locale(std::locale::classic(), new comma_t));  // the file is the same in every locale
  pm.SavePlots(".+", ".+", "{cppFile}");
  return 0;
}}
"""
program, build, command = cpp_program(os.path.join(WORK, "cpp"), source)
check("the C++ program compiles", program is not None, build.tail(1500))
if program is None:
    finish()
if not shutil.which("clang++"):
    left_out("clang", "the C++ program compiled with clang++")
for compiler in ("g++", "clang++"):
    if shutil.which(compiler) and command[0]:
        out = syntax_check(compiler, command)
        check(f"the C++ program compiles with {compiler} -Wall -Wextra without warnings", out.rc == 0 and "warning" not in out.text, out.tail(1500))
out = run("bash", "-c", f'"{program}" 2>&1')  # messages in the order they are written
check("the C++ program runs", out.rc == 0, out.tail())
cppMessages = {}
current = []  # lines before the first case belong to no call (a warning of the system's fontconfig at the first text)
for line in out.text.splitlines():
    if line.startswith("CASE "):
        current = cppMessages.setdefault(line[5:].strip(), [])
    elif line.strip():
        current.append(line.strip())

py = {key.split(":")[0]: values for key, values in info_plots(pyFile).items()}
cpp = {key.split(":")[0]: values for key, values in info_plots(cppFile).items()} if os.path.exists(cppFile) else {}
for case in cases:
    names = [n for n in py if n == case["name"] or n.startswith(case["name"] + "_")]
    diff = {}
    for name in names:
        a, b = py[name], cpp.get(name, {})
        diff.update({f"{name}/{k}": (a.get(k), b.get(k)) for k in set(a) | set(b) if a.get(k) != b.get(k)})
    thrown = any(m.startswith("thrown: ") for m in case["messages"])
    check(f"{label(case)}: C++ as Python", (bool(names) or thrown) and not diff, str(diff)[:400] if names or thrown else "no plot")
    messages = cppMessages.get(case["name"], [])
    check(f"{label(case)}: the same messages", messages == case["messages"], f"C++ {messages}, Python {case['messages']}"[:400])
check("C++ saves no plot Python does not", not set(cpp) - set(py), str(sorted(set(cpp) - set(py)))[:300])
finish()

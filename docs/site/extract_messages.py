"""Collects the errors, warnings and hints SciRooPlot prints, from its sources, for the messages topic of the site.
Usage: extract_messages.py <repository> > messages.json"""
import glob
import json
import re
import sys

ROOT = sys.argv[1]
AREA = {"Config.cpp": "Projects and settings", "Paths.cpp": "Projects and settings", "PanelLayout.cpp": "Layouts",
        "Plot.cpp": "Plot definitions", "PythonBindings.cpp": "Plot definitions", "PlotManager.cpp": "Data, files and plotting",
        "DataFrameRequest.h": "Data, files and plotting", "HepData.cpp": "Data, files and plotting", "Tables.cpp": "Data, files and plotting",
        "Grid.cpp": "Data, files and plotting", "PropertyTree.h": "Projects and settings", "Strings.h": "Plot definitions",
        "PlotPainter.cpp": "Drawing", "SciRooPlotApp.cpp": "Command line", "PlotApp.cpp": "Command line"}
KIND = {"error": "error", "warning": "warning", "hint": "hint (srp verbosity hint)", "throw_invalid_argument": "error, stops the program"}
CALL = re.compile(r'logger::(error|warning|hint|throw_invalid_argument)\s*\(\s*((?:"(?:[^"\\]|\\.)*"\s*)+)')
# warnings about one data item of a pad go through the painter's Warn(state, ...) (said once, not for the frame copy)
WARN = re.compile(r'(?<![\w:])Warn\((?:at, )?state,\s*((?:"(?:[^"\\]|\\.)*"\s*)+)')
LITERAL = re.compile(r'"((?:[^"\\]|\\.)*)"')
# settings the painter ignores: ReportIgnored(<setting>, <reason>), in the modifiers ignored(<modifier>, <reason>) ("<modifier> of <data>")
IGNORED = re.compile(r"(?<![\w:])(ReportIgnored|ignored)\(")


def shown(text):
    """a format string as shown on the site: the arguments as … (adjacent ones, e.g. colour codes around a name, as one)"""
    text = text.replace('\\"', '"').replace("\\n", " ").replace("{{", "\x01").replace("}}", "\x02")
    return re.sub(r"(\{[^{}]*\})+", "…", text).replace("\x01", "{").replace("\x02", "}").strip()


def arguments(source, start):
    """the text of a call from its opening parenthesis to the closing one"""
    depth, i = 0, start
    while i < len(source):
        if source[i] == '"':
            i = LITERAL.match(source, i).end()
            continue
        depth += {"(": 1, ")": -1}.get(source[i], 0)
        if depth == 0:
            return source[start : i + 1]
        i += 1
    return ""


messages, seen = [], set()


def add(kind, path, text):
    if text in ("…", "") or text in seen:
        return
    seen.add(text)
    messages.append({"k": kind, "a": AREA.get(path.split("/")[-1], "Other"), "t": text})


for path in sorted(glob.glob(f"{ROOT}/src/**/*.cpp", recursive=True) + glob.glob(f"{ROOT}/src/**/*.h", recursive=True) + glob.glob(f"{ROOT}/python/*.cpp") + glob.glob(f"{ROOT}/apps/*.cpp")):
    source = open(path).read()
    for m in CALL.finditer(source):
        add(KIND[m.group(1)], path, shown("".join(LITERAL.findall(m.group(2)))))
    for m in WARN.finditer(source):
        add("warning", path, shown("".join(LITERAL.findall(m.group(1)))))
    for m in IGNORED.finditer(source):
        call = arguments(source, m.end() - 1)
        literals = LITERAL.findall(call)
        if len(literals) >= 2:  # (not the definitions, which pass on what they get)
            verb = " are ignored: " if call.rstrip(")").rstrip().endswith("true") else " is ignored: "
            add("warning", path, shown(literals[0] + (" of {}" if m.group(1) == "ignored" else "") + verb + literals[-1] + "."))
# the report of a plot that could not be made is assembled from pieces
messages.append({"k": "error", "a": "Data, files and plotting", "t": "Plot … from group … could not be created. - missing …"})
json.dump(messages, sys.stdout, ensure_ascii=False, separators=(",", ":"))

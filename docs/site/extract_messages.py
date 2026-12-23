"""Collects the errors, warnings and hints SciRooPlot prints (the library, the Python module, srp and the shell functions), from its
sources, for the messages topic of the site.
Usage: extract_messages.py <repository> > messages.json"""
import glob
import json
import re
import sys

ROOT = sys.argv[1]
AREA = {"Config.cpp": "Projects and settings", "Paths.cpp": "Projects and settings", "PanelLayout.cpp": "Layouts",
        "Plot.cpp": "Plot definitions", "PythonBindings.cpp": "Plot definitions", "PlotManager.cpp": "Data, files and plotting", "OutputWriter.cpp": "Data, files and plotting", "WindowBrowser.cpp": "Data, files and plotting", "DataReader.cpp": "Data, files and plotting",
        "DataFrameRequest.h": "Data, files and plotting", "HepData.cpp": "Data, files and plotting", "Tables.cpp": "Data, files and plotting",
        "Grid.cpp": "Data, files and plotting", "PropertyTree.h": "Projects and settings", "Strings.h": "Plot definitions",
        "PlotPainter.cpp": "Drawing", "DataTransforms.cpp": "Drawing", "BoxPlacer.h": "Drawing", "BoxPlacer.cpp": "Drawing", "PlotHints.cpp": "Drawing", "Placeholders.cpp": "Drawing", "SciRooPlotApp.cpp": "Command line", "PlotApp.cpp": "Command line", "env.sh.in": "Command line"}
KIND = {"error": "error", "warning": "warning", "hint": "hint (srp verbosity hint)", "throw_invalid_argument": "error, stops the program"}
CALL = re.compile(r'logger::(error|warning|hint|throw_invalid_argument)\s*\(\s*(?:\{\s*(?:"([\w-]+)")?[^{}]*\},\s*)?((?:"(?:[^"\\]|\\.)*"\s*)+)')  # a hint: its id first
# warnings about one data item of a pad go through the painter's Warn(state, ...) (said once, not for the frame copy)
WARN = re.compile(r'(?<![\w:])Warn\((?:at, )?state,\s*((?:"(?:[^"\\]|\\.)*"\s*)+)')
LITERAL = re.compile(r'"((?:[^"\\]|\\.)*)"')
# settings the painter ignores: ReportIgnored(<setting>, <reason>), in the modifiers ignored(<modifier>, <reason>) ("<modifier> of <data>")
IGNORED = re.compile(r"(?<![\w:])(ReportIgnored|ignored)\(")
# the exceptions of the Python module: a text put together from literals and values
RAISED = re.compile(r"throw py::\w+_error\(")
# the messages of the shell functions (plot, srp init-*, srp update, ...): a text with variables of the shell
SHELL = re.compile(r'_scirooplot_message (error|warning) "((?:[^"\\]|\\.)*)"')


def shown(text):
    """a format string as shown on the site: the arguments as … (adjacent ones, e.g. colour codes around a name, as one)"""
    text = text.replace('\\"', '"').replace("\\n", " ").replace("{{", "\x01").replace("}}", "\x02")
    return re.sub(r"(\{[^{}]*\})+", "…", text).replace("\x01", "{").replace("\x02", "}").strip()


def joined(call):
    """the literals of a call that puts its text together with +, a value between or after them as …"""
    text, end = "", None
    for literal in LITERAL.finditer(call):
        if end is not None and call[end : literal.start()].strip():
            text += "…"
        text += literal.group(1)
        end = literal.end()
    if end is not None and call[end:].strip(" \n)"):
        text += "…"
    return re.sub("…+", "…", text.replace('\\"', '"')).strip()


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


def add(kind, path, text, hintId=None):
    if text in ("…", "") or text in seen:
        return
    seen.add(text)
    messages.append({"k": kind, "a": AREA.get(path.split("/")[-1], "Other"), "t": text, **({"i": hintId} if hintId else {})})


for path in sorted(glob.glob(f"{ROOT}/src/**/*.cpp", recursive=True) + glob.glob(f"{ROOT}/src/**/*.h", recursive=True) + glob.glob(f"{ROOT}/python/*.cpp") + glob.glob(f"{ROOT}/apps/*.cpp")):
    source = open(path).read()
    for m in CALL.finditer(source):
        add(KIND[m.group(1)], path, shown("".join(LITERAL.findall(m.group(3)))), m.group(2))  # a hint with its id (for AcceptHint)
    for m in WARN.finditer(source):
        add("warning", path, shown("".join(LITERAL.findall(m.group(1)))))
    for m in IGNORED.finditer(source):
        call = arguments(source, m.end() - 1)
        literals = LITERAL.findall(call)
        if len(literals) >= 2:  # (not the definitions, which pass on what they get)
            verb = " are ignored: " if call.rstrip(")").rstrip().endswith("true") else " is ignored: "
            add("warning", path, shown(literals[0] + (" of {}" if m.group(1) == "ignored" else "") + verb + literals[-1] + "."))
bindings = open(f"{ROOT}/python/PythonBindings.cpp").read()
for m in RAISED.finditer(bindings):
    add("error, stops the program", "PythonBindings.cpp", joined(arguments(bindings, m.end() - 1)))
for m in SHELL.finditer(open(f"{ROOT}/packaging/env.sh.in").read()):
    add(m.group(1), "env.sh.in", re.sub("…+", "…", re.sub(r"\$\{[^}]*\}|\$\([^)]*\)", "…", m.group(2).replace('\\"', '"'))).strip())
# the report of a plot that could not be made is assembled from pieces
messages.append({"k": "error", "a": "Data, files and plotting", "t": "Plot … from group … could not be created. - missing …"})
json.dump(messages, sys.stdout, ensure_ascii=False, separators=(",", ":"))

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
        "Grid.cpp": "Data, files and plotting", "Validation.h": "Data, files and plotting", "PropertyTree.h": "Projects and settings", "Strings.h": "Plot definitions",
        "PlotPainter.cpp": "Drawing", "DataTransforms.cpp": "Drawing", "BoxPlacer.h": "Drawing", "BoxPlacer.cpp": "Drawing", "PlotHints.cpp": "Drawing", "Placeholders.cpp": "Drawing", "SciRooPlotApp.cpp": "Command line", "PlotApp.cpp": "Command line", "env.sh.in": "Command line"}
KIND = {"error": "error", "warning": "warning", "hint": "hint (srp verbosity hint)", "throw_invalid_argument": "error, stops the program",
        "throw_out_of_range": "error, stops the program", "throw_logic_error": "error, stops the program"}
CALL = re.compile(r"logger::(error|warning|hint|throw_invalid_argument|throw_out_of_range|throw_logic_error)\(")
# messages going through a function of the painter (Warn, Hint: said once, not for the frame copy; NotDrawn) or a lambda (invalid)
PASSED = re.compile(r"(?<![\w:])(Warn|Hint|NotDrawn|invalid)\(")
# functions giving the text of an error said elsewhere as "{}"
TEXTS = re.compile(r"\b(?:Plot::NameError|invalid_plot_mode_message)\([^()]*\)\n\{(.*?)\n\}", re.S)
CERR = re.compile(r"std::cerr <<(.*?)<< std::endl;", re.S)  # said before the settings are read
LITERAL = re.compile(r'"((?:[^"\\]|\\.)*)"')
# settings the painter ignores: ReportIgnored(<setting>, <reason>), NoteIgnored(<pad>, <setting>, <reason>) as a hint, in the modifiers ignored(<modifier>, <reason>) ("<modifier> of <data>")
IGNORED = re.compile(r"(?<![\w:])(ReportIgnored|NoteIgnored|ignored)\(")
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


def split(call):
    """the arguments of a call (as arguments gives it)"""
    parts, depth, start, i = [], 0, 1, 1
    while i < len(call) - 1:
        if call[i] == '"':
            i = LITERAL.match(call, i).end()
            continue
        depth += {"(": 1, "{": 1, ")": -1, "}": -1}.get(call[i], 0)
        if call[i] == "," and depth == 0:
            parts.append(call[start:i].strip())
            start = i + 1
        i += 1
    return parts + [call[start:-1].strip()]


def texts(call):
    """the id of a hint and the formats of a call: its first argument of literals only, or both sides of a choice between two"""
    hintId = None
    for part in split(call):
        if m := re.match(r'\{\s*"([\w-]+)"', part):
            hintId = m.group(1)
        elif part.startswith('"') and not LITERAL.sub("", part).strip():
            return hintId, ["".join(LITERAL.findall(part))]
        elif sides := re.search(r'\?\s*((?:"(?:[^"\\]|\\.)*"\s*)+):\s*((?:"(?:[^"\\]|\\.)*"\s*)+)$', part):
            return hintId, ["".join(LITERAL.findall(side)) for side in sides.groups()]
        elif not re.match(r"[\w.>-]+$|\{", part):  # another expression (state, a pad number and the place of a hint come first)
            break
    return hintId, []


messages, seen = [], set()


def add(kind, path, text, hintId=None):
    if text in ("…", "") or text in seen:
        return
    seen.add(text)
    messages.append({"k": kind, "a": AREA.get(path.split("/")[-1], "Other"), "t": text, **({"i": hintId} if hintId else {})})


for path in sorted(glob.glob(f"{ROOT}/src/**/*.cpp", recursive=True) + glob.glob(f"{ROOT}/src/**/*.h", recursive=True) + glob.glob(f"{ROOT}/python/*.cpp") + glob.glob(f"{ROOT}/apps/*.cpp")):
    source = open(path).read()
    for m in list(CALL.finditer(source)) + list(PASSED.finditer(source)):
        hintId, formats = texts(arguments(source, m.end() - 1))
        for text in formats:
            add(KIND.get(m.group(1), KIND["hint" if m.group(1) == "Hint" else "warning"]), path, shown(text), hintId)  # a hint with its id (for AcceptHint)
    for m in TEXTS.finditer(source):
        for text in re.findall(r"return (.*?);\n", m.group(1), re.S):
            add("error", path, shown(LITERAL.search(text).group(1)) if "fmt::format" in text else joined(text))
    for m in CERR.finditer(source):
        text = joined(m.group(1).replace("<<", " "))
        add("warning" if text.startswith("Ignoring") else "error", path, text)
    for m in IGNORED.finditer(source):
        call = arguments(source, m.end() - 1)
        literals = LITERAL.findall(call)
        if len(literals) >= 2:  # (not the definitions, which pass on what they get)
            verb = " are ignored: " if call.rstrip(")").rstrip().endswith("true") else " is ignored: "
            text = shown(literals[0] + (" of {}" if m.group(1) == "ignored" else "") + verb + literals[-1] + ".")
            add(*((KIND["hint"], path, text, "ignored-setting") if m.group(1) == "NoteIgnored" else ("warning", path, text)))
bindings = open(f"{ROOT}/python/PythonBindings.cpp").read()
for m in RAISED.finditer(bindings):
    add("error, stops the program", "PythonBindings.cpp", joined(arguments(bindings, m.end() - 1)))
for m in SHELL.finditer(open(f"{ROOT}/packaging/env.sh.in").read()):
    add(m.group(1), "env.sh.in", re.sub("…+", "…", re.sub(r"\$\{[^}]*\}|\$\([^)]*\)", "…", m.group(2).replace('\\"', '"'))).strip())
# the report of a plot that could not be made is assembled from pieces
messages.append({"k": "error", "a": "Data, files and plotting", "t": "Plot … from group … could not be created. - missing …"})
json.dump(messages, sys.stdout, ensure_ascii=False, separators=(",", ":"))

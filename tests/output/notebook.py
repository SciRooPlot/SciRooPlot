"""PlotManager.Show displays a plot below the cell of a notebook: the picture is the png of GeneratePlots at twice the resolution, handed to IPython with
the size of the plot, whatever output directory, scale of bitmaps or report the user set. The manager stays as it was: the plot is not added, its plots
are made as before, no file is left (neither in the output directory nor in the folder for temporary files). A plot that cannot be made gives its errors
and no picture. Outside a notebook (a program, or IPython in a terminal) the plot opens in a window; without a display the error says so.
Given data instead of a plot, the picture is that of the definition a user would write: histograms, graphs and functions in one frame with
a legend, 2d data as a map, with a ratio layout each divided by the first. The manager's own base plot is used, but its data sources, plots
and base plots stay as they were. What cannot be shown is refused with an error saying what to call instead.
IPython is replaced by a stand-in taking what is displayed, so the test needs none.
Covers: 1d, ratio and 2d layouts, data without name or with equal names and titles, a plot shown again after a change of the plot and of its data, a missing data item, a plot without group."""

import json
import os
import pty
import select
import sys
import time

from srptest import WORK, S, check, config_folder, display, finish, left_out, python

PROGRAM = """
import hashlib, json, os, sys, tempfile, types
import ROOT
from SciRooPlot import *

shown = []
class Shell: pass
shell = Shell()
module = types.ModuleType("IPython")
module.get_ipython = lambda: shell
module.display = types.SimpleNamespace(Image=lambda **given: given, display=shown.append)
result = {}

def refused(*data, **layout):
    try:
        pm.Show(*data, **layout)
    except (TypeError, ValueError) as e:
        return type(e).__name__ + " " + str(e)
    return ""

pm = PlotManager()
for name in ("1d", "1d_ratio", "2d"):
    pm.AddBasePlot(pm.MakeBasePlot(name))
pm.SetOutputDirectory(SET)
flat, peak = ROOT.TH1D("h", "", 10, 0, 1), ROOT.TH1D("k", "", 10, 0, 1)
for i in range(10):
    flat.SetBinContent(i + 1, 5)
    peak.SetBinContent(i + 1, i + 1)
table = ROOT.TH2D("m", "", 4, 0, 1, 4, 0, 1)
table.Fill(0.3, 0.3)
pm.AddDataSource("src", [flat, peak, table])

plot = Plot("line", "g", "1d")
plot[1].AddData("k", "src", "k")
plot[1].AddLegend()
pm.Show(plot)  # no display: an error
sys.modules["IPython"] = module
pm.Show(plot)
shell.kernel = True

ratio = Plot("ratio", "g/sub", "1d_ratio")
ratio[1].AddData("k", "src")
ratio[2].AddRatio("k", "src", "h", "src")
colours = Plot("map", "g", "2d")
colours[1].AddData("m", "src")
other = Plot("other", "g", "1d")
other[1].AddData("h", "src")
pm.AddPlot(other)

def picture(p):
    del shown[:]
    pm.Show(p)
    return shown[0]["data"] if len(shown) == 1 else b""

pictures = {p: picture(q) for p, q in (("line", plot), ("ratio", ratio), ("map", colours))}
result["given"] = {k: v for k, v in shown[0].items() if k != "data"}
result["pictures"] = {name: hashlib.md5(data).hexdigest() for name, data in pictures.items()}
result["again"] = picture(plot) == pictures["line"]
plot[1]["X"].SetRange(0, 0.5)
result["range"] = picture(plot) not in (b"", pictures["line"])
plot[1]["X"].SetRange(0, 1)
pm.AddDataSource("src", [ROOT.TH1D("k", "", 10, 0, 1), flat, table], replace=True)
result["data"] = picture(plot) not in (b"", pictures["line"])
pm.AddDataSource("src", [flat, peak, table], replace=True)
result["files"] = sorted(os.listdir(OUT)) if os.path.isdir(OUT) else []
result["temporary"] = [f for f in os.listdir(tempfile.gettempdir()) if f.startswith("scirooplot-picture")]
missing = Plot("missing", "g", "1d")
missing[1].AddData("nothing", "src")
result["missing"] = len(picture(missing))
result["nogroup"] = len(picture(Plot("nogroup")))

# data instead of a plot, and the definition it stands for
def data_picture(*data, **layout):
    del shown[:]
    pm.Show(*data, **layout)
    return shown[0]["data"] if len(shown) == 1 else b""

def definition(layout, data, labels=(), curves=False, ratioTitle=None):
    reference = PlotManager()
    reference.AddBasePlot(pm.MakeBasePlot(layout))
    p = Plot("definition", "g", layout)
    for i, item in enumerate(data):
        reference.AddDataSource(f"in{i}", item)
        drawn = p[1].AddData(item.GetName(), f"in{i}", labels[i] if labels else None)
        if len(data) > 8:
            drawn.SetMarkerStyle(kFullCircle if i < 8 else kOpenCircle)
        if i > 0 and "ratio" in layout:
            p[2].AddRatio(item.GetName(), f"in{i}", data[0].GetName(), "in0").SetColor([kP10Blue, kP10Red][i - 1])
    if labels:
        p[1].AddLegend().SetNumColumns(1 if len(data) <= 12 else 2)
        p[1]["Y"].SetRoomAboveMax(0.05)
    if curves:
        p[1]["Y"].SetRoomBelowMin(0.05)
        p[1]["X"].SetRoomBelowMin(0.05).SetRoomAboveMax(0.05)
    if ratioTitle:
        p[2]["Y"].SetTitle(ratioTitle)
    del shown[:]
    reference.Show(p)
    return shown[0]["data"]

low, high = graph("low", [0, 1, 2], [0, 1, 4]), graph("high", [-1, 1, 3], [-3, 2, 9])
low.SetTitle("low;x;y"), high.SetTitle("high;x;y")
func = ROOT.TF1("f", "[0]*x", 0, 1)
func.SetParameter(0, 12)
titled, clone = peak.Clone(), peak.Clone()
titled.SetTitle("a title")
nameless = ROOT.TGraph(2)
nameless.SetPoint(1, 1, 1)
nameless.SetName("")
named = nameless.Clone("data1")
many = [histo(f"n{i}", counts=[i + 1, 2 * i + 1], edges=[0, 1, 2]) for i in range(14)]
cases = {
    "one histogram": (((peak,), {}), ("1d", [peak])),
    "a higher second histogram": (((flat, peak), {}), ("1d", [flat, peak], ["h", "k"])),
    "two ratios to the first": (((flat, peak, titled), {"layout": "1d_ratio"}), ("1d_ratio", [flat, peak, titled], ["h", "k", "a title"], False, "ratio to h")),
    "a layout by its name": (((flat, peak), {"layout": "1d_wide"}), ("1d_wide", [flat, peak], ["h", "k"])),
    "a histogram and a function": (((peak, func), {}), ("1d", [peak, func], ["k", "f"])),
    "graphs reaching beyond the first": (((low, high), {}), ("1d", [low, high], ["low", "high"], True)),
    "the same name and title twice": (((peak, clone), {}), ("1d", [peak, clone], ["k (1)", "k (2)"])),
    "more histograms than default colours": (((*many,), {}), ("1d", many, [h.GetName() for h in many])),
    "2d data": (((table,), {}), ("2d", [table])),
    "a graph without name": (((nameless,), {}), ("1d", [named])),
}
result["cases"] = {why: data_picture(*given[0], **given[1]) == definition(*wanted) != b"" for why, (given, wanted) in cases.items()}
own = PlotManager()
base = own.MakeBasePlot("1d")
base[1]["X"].SetTitle("my title")
own.AddBasePlot(base)
del shown[:]
own.Show(peak)
result["own"] = shown[0]["data"] not in (b"", data_picture(peak))
result["sources"] = [pm.ExpandInputs(f"show{i}") for i in (1, 2, 3)]
result["refused"] = {
    "nothing": refused(),
    "array": refused([1.0, 2.0]),
    "list": refused([flat, peak]),
    "text": refused(flat, peak, "1d_ratio"),
    "tree": refused(ROOT.TTree("t", "")),
    "plots": refused(plot, ratio),
    "null": refused(ROOT.MakeNullPointer(ROOT.TH1D)),
    "2d": refused(flat, table),
    "grid": refused(flat, peak, layout="1d_2x1"),
    "ratio": refused(flat, layout="1d_ratio"),
}
result["unknown"] = len(data_picture(flat, layout="bogus"))

# the plots of the manager afterwards: only the one added; the same definitions as files at the doubled resolution (srp bitmapscale 2)
pm.GeneratePlots("png")
result["after"] = sorted(os.path.relpath(os.path.join(d, f), OUT) for d, _, files in os.walk(OUT) for f in files)
for p in (plot, ratio, colours):
    pm.AddPlot(p)
pm.GeneratePlots("png")
result["same"] = {name: open(f"{OUT}/{path}.png", "rb").read() == pictures[name] for name, path in (("line", "g/line"), ("ratio", "g/sub/ratio"), ("map", "g/map"))}
print("RESULT" + json.dumps(result))
"""

temporary = os.path.join(WORK, "tmp")
os.makedirs(temporary)


def shown(name, scale, env=None):
    """the results of the program with srp bitmapscale scale, and what it printed"""
    config = config_folder(f"config_{name}")
    with open(os.path.join(config, "settings.info"), "w") as f:
        f.write(f"bitmapscale {scale}\n")
    out = os.path.join(WORK, f"output_{name}")
    ran = python(f"SET, OUT = {out!r}, {(env or {}).get('SCIROOPLOT_OUTDIR', out)!r}\n" + PROGRAM, config=config, env={"DISPLAY": None, "WAYLAND_DISPLAY": None, "TMPDIR": temporary, **(env or {})})
    results = [line[len("RESULT") :] for line in ran.stdout.splitlines() if line.startswith("RESULT")]
    check(f"{name}: the program ran", ran.rc == 0 and len(results) == 1, ran.tail())
    return (json.loads(results[0]) if results else {}), ran


result, ran = shown("doubled", 2)
if sys.platform.startswith("linux"):  # X11: without DISPLAY there is no display
    check("outside a notebook (a program, a terminal) without a display: an error says so", sum("graphical display" in line for line in ran.errors()) == 2, ran.tail())
check("displayed as png at half its size in pixels", result.get("given") == {"format": "png", "retina": True}, result.get("given"))
for name in ("line", "ratio", "map"):
    check(f"{name}: the picture is the png of GeneratePlots at twice the resolution", result.get("same", {}).get(name))
check("shown again: the same picture", result.get("again"))
check("shown again after a change of the plot: another picture", result.get("range"))
check("shown again after a change of the data: another picture", result.get("data"))
check("nothing written to the output directory", result.get("files") == [], result.get("files"))
check("nothing left in the folder for temporary files", result.get("temporary") == [], result.get("temporary"))
check("the plots shown are not added to the manager", result.get("after") == ["g/other.png"], result.get("after"))
check("missing data: no picture, and the error names it", result.get("missing") == 0 and any("src:nothing" in line for line in ran.lines()), ran.tail())
check("a plot without group: no picture, and the error says so", result.get("nogroup") == 0 and any("nogroup" in line for line in ran.errors()), ran.tail())
for why, same in result.get("cases", {"the program did not run": False}).items():
    check(f"data given to Show, {why}: the picture of its definition", same)
check("data given to Show takes the base plot of the manager", result.get("own"))
check("data given to Show adds no data source", result.get("sources") == [[], [], []], result.get("sources"))
answers = {
    "nothing": "needs a plot, or the histograms",
    "array": "with histo()",
    "list": "one after the other, Show(h1, h2)",
    "text": 'layout="1d_ratio"',
    "tree": "Project1D",
    "plots": "takes one plot",
    "null": "is null",
    "2d": "2d data alone",
    "grid": "into one frame",
    "ratio": "at least two",
}
for what, answer in answers.items():
    check(f"data given to Show, {what}: refused, saying what to do", answer in result.get("refused", {}).get(what, ""), result.get("refused", {}).get(what))
check("data given to Show with an unknown layout: no picture, and the error names the known ones", result.get("unknown") == 0 and any("bogus" in line and "1d_ratio" in line for line in ran.errors()), ran.tail())
check("no other plot fails", not any(name in line for line in ran.errors() if "bogus" not in line for name in ("line", "ratio", "map", "other")), " | ".join(ran.errors()))

elsewhere = os.path.join(WORK, "elsewhere")
report = os.path.join(WORK, "report.json")
other, _ = shown("tripled", 3, env={"SCIROOPLOT_OUTDIR": elsewhere, "SCIROOPLOT_REPORT": report})
check("the picture depends neither on srp bitmapscale nor on SCIROOPLOT_OUTDIR", result.get("pictures") and other.get("pictures") == result["pictures"], other.get("pictures"))


if not display():
    left_out("display", "the window outside a notebook")
    finish()

# outside a notebook: a window each for a plot and for data, closed with x typed in the terminal
WINDOWS = """
import ROOT
from SciRooPlot import *
h = ROOT.TH1D("h", "", 10, 0, 1)
h.Fill(0.5)
pm = PlotManager()
pm.Show(h)
print("FIRST CLOSED", flush=True)
pm.AddBasePlot(pm.MakeBasePlot("1d"))
pm.AddDataSource("src", h)
plot = Plot("line", "g", "1d")
plot[1].AddData("h", "src")
pm.Show(plot)
pm.Show(plot)
print("ALL CLOSED", flush=True)
pm.ListPlots()
"""
environment = dict(os.environ, SCIROOPLOT_VERBOSITY="debug", SCIROOPLOT_CONFIG_PATH=config_folder("config_windows"), PYTHONPATH=os.path.dirname(S.__file__) + os.pathsep + os.environ.get("PYTHONPATH", ""))
pid, terminal = pty.fork()
if pid == 0:
    os.execvpe(sys.executable, [sys.executable, "-u", "-W", "ignore", "-c", WINDOWS], environment)
output, windows, end = b"", 0, time.time() + 90
while time.time() < end:
    if select.select([terminal], [], [], 0.1)[0]:
        try:
            output += os.read(terminal, 65536)
        except OSError:
            break  # the program ended
    if output.count(b"Created plot") > windows:
        windows += 1
        os.write(terminal, b"x")
os.close(terminal)
status = os.waitpid(pid, os.WNOHANG)
if status[0] == 0:
    os.kill(pid, 9)
    os.waitpid(pid, 0)
text = output.decode(errors="replace")
check("outside a notebook: a window for data and for each call with a plot, and the program goes on when they are closed", windows == 3 and "FIRST CLOSED" in text and "ALL CLOSED" in text, text[-800:])
check("outside a notebook: the plot shown is not added to the manager", "line" not in text.partition("ALL CLOSED")[2], text.partition("ALL CLOSED")[2])

finish()

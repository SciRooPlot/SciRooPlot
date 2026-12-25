"""PlotManager.Show displays a plot below the cell of a notebook: the picture is the png of GeneratePlots at twice the resolution, handed to IPython with
the size of the plot, whatever output directory, scale of bitmaps or report the user set. The manager stays as it was: the plot is not added, its plots
are made as before, no file is left (neither in the output directory nor in the folder for temporary files). A plot that cannot be made gives its errors
and no picture. Outside a notebook (a program, or IPython in a terminal) the error names what to call instead.
IPython is replaced by a stand-in taking what is displayed, so the test needs none.
Covers: 1d, ratio and 2d layouts, a plot shown again after a change of the plot and of its data, a missing data item, a plot without group."""

import json
import os

from srptest import WORK, check, config_folder, finish, python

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

def refused():
    try:
        pm.Show(plot)
    except RuntimeError as e:
        return str(e)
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
result["program"] = refused()
sys.modules["IPython"] = module
result["terminal"] = refused()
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
    ran = python(f"SET, OUT = {out!r}, {(env or {}).get('SCIROOPLOT_OUTDIR', out)!r}\n" + PROGRAM, config=config, env={"TMPDIR": temporary, **(env or {})})
    results = [line[len("RESULT") :] for line in ran.stdout.splitlines() if line.startswith("RESULT")]
    check(f"{name}: the program ran", ran.rc == 0 and len(results) == 1, ran.tail())
    return (json.loads(results[0]) if results else {}), ran


result, ran = shown("doubled", 2)
for where in ("program", "terminal"):
    check(f"outside a notebook ({where}): the error names GeneratePlots", "Jupyter notebook" in result.get(where, "") and "GeneratePlots" in result.get(where, ""), result.get(where))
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
check("no other plot fails", not any(name in line for line in ran.errors() for name in ("line", "ratio", "map", "other")), " | ".join(ran.errors()))

elsewhere = os.path.join(WORK, "elsewhere")
report = os.path.join(WORK, "report.json")
other, _ = shown("tripled", 3, env={"SCIROOPLOT_OUTDIR": elsewhere, "SCIROOPLOT_REPORT": report})
check("the picture depends neither on srp bitmapscale nor on SCIROOPLOT_OUTDIR", result.get("pictures") and other.get("pictures") == result["pictures"], other.get("pictures"))

finish()

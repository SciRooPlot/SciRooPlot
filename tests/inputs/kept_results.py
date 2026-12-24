"""With srp cache results the results of tree requests are kept in the cache folder: a later run draws the same picture without reading the
tree (its loop over the rows is not in the reading summary), for every kind of request. A changed request, a rewritten input and an input
added to the data source are read; the other requests of the tree are taken as kept. A request with a message about its values (values that
are not finite, no row selected) is read every time, so that its message comes every time, and so are requests that call a function the
program declares, whose code may change, and those of a tree with friends, whose files are not inputs. With srp cache off nothing is kept or used.
"""

import os
import re
import time

import numpy as np
from srptest import PLOT, ROOT, SRP, WORK, bitmap, check, config_folder, finish, python, run, write_tree

rng = np.random.default_rng(5)
N = 3000
COLUMNS = {"x": rng.normal(size=N), "y": rng.uniform(0, 5, N), "w": rng.uniform(0.5, 1.5, N), "n": rng.integers(0, 6, N), "bad": np.where(np.arange(N) == 7, np.inf, rng.normal(size=N))}
REQUESTS = {
    "fixed": 'Project1D(("x", 40, (-3.0, 3.0)))',
    "auto": 'Project1D("x")',
    "integers": 'Project1D("n")',
    "weighted": 'Project1D(("x", 40, (-3.0, 3.0)), "w")',
    "filtered": 'Filter("y > 2").Project1D(("x", 40, (-3.0, 3.0)))',
    "defined": 'Define("r", "x * y").Project1D(("r", 40, (-3.0, 3.0)))',
    "entries": 'Entries(100, 900).Project1D(("x", 40, (-3.0, 3.0)))',
    "map": 'Project2D(("x", 20), ("y", 20))',
    "profile": 'Profile1D(("x", 20), "y")',
    "profile2d": 'Profile2D(("x", 20), ("y", 20), "w")',
    "efficiency": 'Efficiency1D(("x", 20, (-3.0, 3.0)), "y > 2")',
    "scatter": 'Entries(60).Scatter("x", "y")',
    "scatter3d": 'Entries(60).Scatter("x", "y", "w")',
}
WARNED = {"infinite": ('Project1D("bad")', "not finite"), "none": ('Filter("y > 9").Project1D(("x", 40, (-3.0, 3.0)))', "No entries selected")}


def define(config, requests, inputs):
    plots = "\n".join(f'p = Plot("{name}", "g", "1d")\np[1].AddData(Data("t", "src").{code})\npm.AddPlot(p)' for name, code in requests.items())
    code = f'from SciRooPlot import *\npm = PlotManager("kept")\npm.SetOutputDirectory("{WORK}/out")\npm.AddBasePlot(PlotManager.MakeBasePlot("1d"))\npm.AddDataSource("src", {inputs!r}).MergeInputs()\n{plots}\npm.SaveProject()\n'
    program = os.path.join(config, "DefinePlots.py")
    with open(program, "w") as f:
        f.write(code)
    out = python(code, config=config)
    check("the plots are defined", out.rc == 0 and not out.errors(), out.tail())
    run(SRP, "add", "kept", program, os.path.join(WORK, "out"), config=config)


def plot(config, folder):
    out = run(PLOT, "g", ".+", "png", config=config, env={"SCIROOPLOT_OUTDIR": os.path.join(WORK, folder), "SCIROOPLOT_VERBOSITY": "log", "SCIROOPLOT_PROJECT": "kept"})
    kept = sum(int(n) for n in re.findall(r"(\d+) data items? kept from an earlier run", out.text))
    read = sum(int(n) for n in re.findall(r"(\d+) data items?, \d+ loops? over the rows", out.text))
    return out, kept, read


def same(a, b, name):
    return np.array_equal(bitmap(os.path.join(WORK, a, "g", name + ".png")), bitmap(os.path.join(WORK, b, "g", name + ".png")))


config = config_folder("config")
files = [os.path.join(WORK, name) for name in ("a.root", "b.root")]
for file in files:
    write_tree(file, COLUMNS)
everything = {**REQUESTS, **{name: code for name, (code, _) in WARNED.items()}}
define(config, everything, files[:1])
out, kept, read = plot(config, "off")
check("srp cache off: all requests read, none kept", kept == 0 and read >= len(REQUESTS) and not os.path.exists(os.path.join(config, "cache")), out.tail())
run(SRP, "cache", "results", config=config)
out, kept, read = plot(config, "first")
check("the first run with srp cache results reads all requests", kept == 0 and read >= len(REQUESTS), out.tail())
out, kept, read = plot(config, "second")
check("the second run takes every result but those with a message", kept == len(REQUESTS) and read == len(WARNED), f"{kept} kept, {read} read: {out.tail()}")
for name in REQUESTS:
    check(f"kept result of {name}: the picture of a run that reads the tree", same("off", "second", name))
for name, (_, message) in WARNED.items():
    check(f"the message of {name} comes again", len(out.lines(message)) == 1, out.tail())

define(config, {**everything, "filtered": REQUESTS["filtered"].replace("> 2", "> 3")}, files[:1])
out, kept, read = plot(config, "changed")
check("a changed filter: only that request is read", kept == len(REQUESTS) - 1 and read == len(WARNED) + 1 and not same("off", "changed", "filtered"), f"{kept} kept, {read} read: {out.tail()}")
define(config, REQUESTS, files)
out, kept, read = plot(config, "added")
check("an input added to the data source: all requests are read", kept == 0 and read == len(REQUESTS), f"{kept} kept, {read} read: {out.tail()}")
define(config, REQUESTS, files[:1])
time.sleep(0.01)
write_tree(files[0], {**COLUMNS, "x": COLUMNS["x"] + 0.5})
out, kept, read = plot(config, "rewritten")
check("a rewritten input: all requests are read", kept == 0 and read == len(REQUESTS) and not same("off", "rewritten", "fixed"), f"{kept} kept, {read} read: {out.tail()}")

code = """
import ROOT
from SciRooPlot import *
ROOT.gInterpreter.Declare("double own(double x) { return %s * x; }")
pm = PlotManager("own")
pm.SetOutputDirectory("%s/%s")
pm.AddBasePlot(PlotManager.MakeBasePlot("1d"))
pm.AddDataSource("src", "%s")
p = Plot("own", "g", "1d")
p[1].AddData(Data("t", "src").Define("z", "own(x)").Project1D(("z", 40, (-3.0, 3.0))))
pm.AddPlot(p)
p = Plot("friend", "g", "1d")
p[1].AddData(Data("t", "befriended").Project1D(("f.x", 40, (-3.0, 3.0))))
pm.AddPlot(p)
pm.AddDataSource("befriended", "%s")
pm.GeneratePlots("png")
"""
befriended, other = os.path.join(WORK, "befriended.root"), os.path.join(WORK, "friend.root")
write_tree(befriended, COLUMNS)
write_tree(other, COLUMNS)
file = ROOT.TFile.Open(befriended, "UPDATE")
tree = file.Get("t")
tree.AddFriend("f = t", other)
tree.Write("", ROOT.TObject.kOverwrite)
file.Close()
for folder, factor, offset in (("own1", 1.0, 0.0), ("own2", 0.5, 1.0)):
    write_tree(other, {**COLUMNS, "x": COLUMNS["x"] + offset})
    out = python(code % (factor, WORK, folder, files[0], befriended), config=config)
    check(f"{folder}: a function of the program and a tree with a friend are drawn", out.rc == 0 and not out.errors(), out.tail())
check("a function of the program with other code: read again", not same("own1", "own2", "own"))
check("a friend rewritten: read again", not same("own1", "own2", "friend"))

run(SRP, "cache", "off", config=config)
out, kept, read = plot(config, "off_again")
check("srp cache off again: all requests are read", kept == 0 and read == len(REQUESTS), out.tail())
finish()

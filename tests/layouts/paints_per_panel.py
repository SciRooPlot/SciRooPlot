"""Making a plot paints each panel a fixed number of times, however many panels the plot has: a grid with twice the rows and columns
paints its histograms four times as often, not sixteen times (the time of large grids). Counted with a histogram painter that counts
its paints, for the shipped grids of 1d panels (also with a statistics box in every panel) and of 2d panels with their colour scale.
Covers: the paints of a 3x3 and a 6x6 grid per panel.
"""

from srptest import WORK, check, finish, python

CASES = {"1d": "1d panels", "stats": "1d panels with statistics boxes", "2d": "2d panels with a colour scale"}
SIZES = (3, 6)

out = python(
    f"""
import os
import ROOT
ROOT.gROOT.SetBatch(True)
ROOT.TH1.AddDirectory(False)
import SciRooPlot as S
ROOT.gInterpreter.Declare('''
#include "THistPainter.h"
struct CountingPainter : THistPainter {{
  static inline int paints = 0;
  void Paint(Option_t* option) override {{ ++paints; THistPainter::Paint(option); }}
}};
''')
ROOT.TVirtualHistPainter.SetPainter("CountingPainter")
flat, cells = ROOT.TH1D("flat", "", 10, 0.0, 1.0), ROOT.TH2D("cells", "", 5, 0.0, 1.0, 5, 0.0, 1.0)
flat.Fill(0.5)
cells.Fill(0.5, 0.5)
pm = S.PlotManager()
pm.SetOutputDirectory(os.getcwd())
pm.AddDataSource("inputs", [flat, cells])
for case in {list(CASES)!r}:
    dim = "2d" if case == "2d" else "1d"
    for size in {SIZES!r}:
        base = f"{{dim}}_{{size}}x{{size}}"
        if case != "stats":
            pm.AddBasePlot(S.PlotManager.MakeBasePlot(base))
        name = f"{{case}}_{{size}}"
        plot = S.Plot(name, "grids", base)
        # the pad after the first row of a 2d grid is the cell of its colour scale
        for pad in [p for p in range(1, size * size + 1 + (dim == "2d")) if dim == "1d" or p != size + 1]:
            data = plot[pad].AddData("cells" if dim == "2d" else "flat", "inputs")
            if case == "stats":
                data.SetShowStats("e")
        pm.AddPlot(plot)
        before = ROOT.CountingPainter.paints
        pm.GeneratePlots("root+", name, "grids")
        print("PAINTS", case, size, ROOT.CountingPainter.paints - before)
""",
    cwd=WORK,
)
paints = {(case, int(size)): int(n) for case, size, n in (line.split()[1:] for line in out.stdout.splitlines() if line.startswith("PAINTS "))}
problems = [line for line in out.text.splitlines() if line.startswith(("[ WARN", "[ ERR", "Error")) or "Traceback" in line]
check("the grids are plotted without warnings", len(paints) == len(CASES) * len(SIZES) and not problems, " | ".join(problems[:3]) or out.text[-300:])
small, large = SIZES
for case, what in CASES.items():
    if (case, small) not in paints or (case, large) not in paints:
        continue
    perSmall, perLarge = paints[case, small] / small**2, paints[case, large] / large**2
    check(f"{what}: histograms are painted", paints[case, small] >= small**2, f"{paints[case, small]} paints")
    check(
        f"{what}: a panel of the {large}x{large} grid is painted as often as one of the {small}x{small} grid",
        perLarge <= 1.2 * perSmall,
        f"{perLarge:.1f} paints per panel against {perSmall:.1f}",
    )
finish()

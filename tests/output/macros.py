"""Mode macro writes for every plot a ROOT macro that runs in ROOT and makes its canvas again: the macro compiles and runs without errors,
and the canvas it makes has the primitives of the canvas of mode root+, with the same drawing options, in every sub-pad, and
the same legend rows (label and symbol, with the graph giving its error bar end caps or arrows) in as many columns, and the setup of every pad (palette, text format, kept axis ranges) runs before the pad is
painted, and every histogram (frames included) has the line colour and the divisions of its axes (with their max digits, which
scale the divisions by the pad width) of mode root+, and the canvas has its size; for every data kind of srptest in every variant (every value at least once in the fast run, the normal variant of every kind
always), for multi-panel plots of every kind (srptest's LAYOUTS: a grid with a colour-scale cell, ratio panels, a gap, a legend strip
with the rows of other pads, a flat panel beside a 3d view) and for a plot with an image. The macro is <output directory>/<group>/<name>.C,
named after the plot as a C++ identifier (ROOT names the macro's function after the file): other characters replaced by _, a leading
digit and names C++ or ROOT's interpreter know (keywords, types, C functions, main) prefixed or followed by _; names that give the same
file get a number, with a warning. Mode macro needs a display: without one it is refused with an error and writes nothing.
The macro is written by ROOT (TCanvas::SaveAs): what ROOT's SavePrimitive gets wrong is not SciRooPlot's to guarantee, and these data are
left out (ROOT_CANNOT): a TGraphMultiErrors with an error of 0 (an ambiguous
SetPointEY call), every TProfile3D (its palette refers to a variable ROOT renamed), a TGraph2D of one point (pad ranges written with 6
digits give an illegal range), an empty polar graph (the grid drawn alone is not written) and a TF1 of compiled code NaN in part of its
range (its stored values are written with bare nan, which does not compile; drawn only where it is a number). SciRooPlot completes what ROOT leaves out
of every macro: the max digits of axes (ROOT drops them from SetNdivisions) and line colour 1 of histograms (ROOT takes it as default, a
histogram made by the macro takes the colour of the style) and the polar grid of a pad, drawn so that ROOT uses it (its divisions, labels
and range are those of mode root+), the values of 3d functions without a formula of their own (compiled or scaled; ROOT writes their title as
formula) and the colour and width of their lines, and the errors of histograms that are Poisson errors or all 0. Other attributes are not compared (colour scales in the frame's contour
levels).
Covers: multi-panel plots (legend strip, grid, 3d views), 3d histograms with bins of varying width on some of their axes, the setup of a colour-scale cell before it, max digits of axes and
black lines of histograms, legend rows of data drawn with end caps or arrows (the macro draws the graph of each such row in the pad
of its legend, under its own name: these are not among the primitives of mode root+), polar graphs in a grid with a range, divisions and a font of its own."""

import concurrent.futures
import os
import re
import subprocess

from srptest import DATA_KINDS, LAYOUT_BASES, LAYOUTS, VARIANTS, WORK, Project, ROOT, S, add_data, base_of, canvas_tree, cases, check, describe, display, finish, has_layout, has_variant, layout_plot, skip, source_of

if not display():
    skip("display")
if not subprocess.run(["root", "-b", "-q", "-l", "-e", "0"], capture_output=True, check=False).returncode == 0:
    skip("root-executable")

# (kind, variant or None for every variant): macros ROOT cannot write
ROOT_CANNOT = {("graph_multi", "zeros"), ("profile3d", None), ("graph2d", "single"), ("graph_polar", "empty"), ("tf1_cpp", "undefined")}


def root_can(kind, variant):
    return (kind, None) not in ROOT_CANNOT and (kind, variant) not in ROOT_CANNOT


p = Project("macros", bases=("1d", "2d", *LAYOUT_BASES))
p.inputs(VARIANTS)
todo = cases(
    {"kind": tuple(DATA_KINDS), "variant": VARIANTS},
    valid=lambda c: has_variant(c["kind"], c["variant"]) and root_can(c["kind"], c["variant"]),
    always=lambda c: c["variant"] == "normal",
)
for i, case in enumerate(todo):
    plot = S.Plot(f"m{i}", "macros", base_of(case["kind"]))
    add_data(plot[1], case["kind"], source_of(case["variant"]), case["variant"])
    p.pm.AddPlot(plot)
# multi-panel plots; named: the plots of the first test of the macros of layouts (legend strip, 1d grid, 3d views; maps below)
multi = cases(
    {"kind": tuple(DATA_KINDS), "layout": LAYOUTS},
    valid=lambda c: has_layout(c["kind"], c["layout"]) and root_can(c["kind"], "normal"),
    named=[
        *({"kind": kind, "layout": layout, "why": "multi-panel plots: legend strip, grid, 3d views"} for kind, layout in (("hist", "strip"), ("hist", "grid"), ("hist2d", "view"))),
        {"kind": "hist2d", "layout": "grid", "why": "the setup of a colour-scale cell runs before it in macros"},
        {"kind": "hist", "layout": "ratio", "why": "max digits of axes and black lines of histograms in macros"},
    ],
)
for i, case in enumerate(multi):
    p.pm.AddPlot(layout_plot(f"l{i}", "macros", case["kind"], case["layout"]))
logo = p.path("logo.png")
c = ROOT.TCanvas("logo", "", 300, 100)
c.SetFillColor(ROOT.kAzure + 2)
c.SaveAs(logo)
# legend rows with end caps and arrows on their error bars, also for data of another pad
plot = S.Plot("ends", "macros", "1d_2x1_gap")
add_data(plot[1], "hist").SetDrawOption(S.points_endcaps).SetLegendLabel("histogram with end caps")
add_data(plot[1], "graph_errors").SetDrawOption(S.points_xerr_endcaps).SetLegendLabel("graph with end caps")
add_data(plot[1], "graph_asymm").SetDrawOption(S.points_arrows).SetLegendLabel("graph with arrows")
add_data(plot[1], "hist").SetDrawOption(S.hist).SetLegendLabel("steps")
plot[1].AddLegend()
add_data(plot[2], "graph_errors").SetDrawOption(S.points_endcaps).SetLegendLabel("of this pad")
plot[2].AddLegend().AddDataEntry(1, 3)
p.pm.AddPlot(plot)
# colours of the plot definition, which are no colours of a fresh ROOT session
plot = S.Plot("colours", "macros", "1d")
add_data(plot[1], "hist").SetDrawOption(S.hist).SetLine(1, 5.0, "#3a78c2")
add_data(plot[1], "hist_counts").SetDrawOption(S.hist).SetLine(1, 5.0, "#d6403a")
p.pm.AddPlot(plot)
# functions with a title of their own (ROOT writes the title as formula)
titled = ROOT.TF1("titled", "[0]*exp(-x/[1])", 0.0, 10.0)
titled.SetParameters(3.0, 2.0)
titled.SetTitle("fit to data;p_{T};counts")
p.source("titled", {"titled": titled})
plot = S.Plot("titled", "macros", "1d")
plot[1].AddData("titled", "titled")
p.pm.AddPlot(plot)
# a colour scale beside a map with log axes
plot = S.Plot("logscale", "macros", "2d")
add_data(plot[1], "hist2d").SetDrawOption(S.colz)
plot[1]["X"].SetLog()
plot[1]["Y"].SetLog()
p.pm.AddPlot(plot)
# a legend with columns
plot = S.Plot("columns", "macros", "1d")
for kind, label in (("hist", "first"), ("hist_counts", "second"), ("graph_errors", "third"), ("graph", "fourth")):
    add_data(plot[1], kind).SetLegendLabel(label)
plot[1].AddLegend().SetNumColumns(2)
p.pm.AddPlot(plot)
# a map projection, drawn into its frame without SAME
globe = ROOT.TH2D("globe", "", 18, -180.0, 180.0, 9, -90.0, 90.0)
for i in range(1, 19):
    for j in range(1, 10):
        globe.SetBinContent(i, j, i + j)
p.source("globe", {"globe": globe})
plot = S.Plot("projection", "macros", "2d")
plot[1].AddData("globe", "globe").SetDrawOption("MOLLWEIDE Z")
p.pm.AddPlot(plot)
# rebinned axes
plot = S.Plot("rebinned", "macros", "2d")
plot[1].AddData("globe", "globe").RebinX(3).RebinY(3)
p.pm.AddPlot(plot)
# 3d functions that are not what their formula says: scaled, compiled; black lines, as wide as ROOT's default
for name, kind in (("scaled3d", "tf3"), ("compiled3d", "tf3_cpp")):
    plot = S.Plot(name, "macros", "2d")
    add_data(plot[1], kind).ScaleZ(2.5).SetLine(1, 4.0, ROOT.kBlack)
    p.pm.AddPlot(plot)
# a 3d histogram whose bins vary along one axis only
plot = S.Plot("bins3d", "macros", "2d")
add_data(plot[1], "hist3d").RebinX([1.0, 2.0, 4.0, 10.0])
p.pm.AddPlot(plot)
# a polar grid with a range, divisions and a font of its own
plot = S.Plot("polargrid", "macros", "1d")
add_data(plot[1], "graph_polar")
plot[1]["Y"].SetRange(0.0, 7.0).SetNumDivisions(504).SetLabelFont(132)
p.pm.AddPlot(plot)
plot = S.Plot("image", "macros", "1d")
add_data(plot[1], "hist")
plot[1].AddImage(0.3, 0.8, logo)
p.pm.AddPlot(plot)
# plot name -> macro file (without .C); the later of two plots giving the same file gets a number
NAMES = {
    "auto": "auto_",
    "int": "int_",
    "new": "new_",
    "autos": "autos",
    "1st": "_1st",
    "TH1": "TH1_",
    "vector": "vector_",
    "rand": "rand_",
    "main": "main_",
    "eff-pi": "eff_pi",
    "eff_pi": "eff_pi_2",
    "x-1": "x_1",
}
for name in NAMES:
    plot = S.Plot(name, "names/a-b", "1d")
    add_data(plot[1], "hist")
    p.pm.AddPlot(plot)

reference = p.plot()
run = p.plot("names/a-b", "auto", "macro", env={"DISPLAY": None})
check("mode macro without a display: an error, nothing written", not os.path.exists(p.path("out", "names")) and any("needs a graphical display" in line for line in run.lines("ERR")), run.lines("ERR")[:1])

DRIVER = os.path.join(WORK, "replay.C")
with open(DRIVER, "w") as f:
    f.write("""
void tree(TPad* pad, int depth) {
  for (auto link = pad->GetListOfPrimitives()->FirstLink(); link; link = link->Next()) {
    TObject* obj = link->GetObject();
    printf("TREE|%d|%s|%s|%s\\n", depth, obj->ClassName(), obj->GetName(), link->GetOption());
    if (obj->InheritsFrom(TH1::Class())) {
      auto* hist = static_cast<TH1*>(obj);
      TColor* colour = gROOT->GetColor(hist->GetLineColor());
      printf("LOOK|%d|%s|%s|%d|%d|%d\\n", depth, hist->GetName(), colour ? colour->AsHexString() : "none", hist->GetXaxis()->GetNdivisions(), hist->GetYaxis()->GetNdivisions(), hist->GetZaxis()->GetNdivisions());
    }
    if (auto* hist = dynamic_cast<TH1*>(obj); hist && hist->GetDimension() == 1) printf("ERROR|%d|%s|%.3g|%.3g\\n", depth, hist->GetName(), hist->GetBinErrorLow(hist->GetMaximumBin()), hist->GetBinErrorUp(hist->GetMaximumBin()));
    if (auto* func = dynamic_cast<TF3*>(obj)) {
      TColor* colour = gROOT->GetColor(func->GetLineColor());
      printf("FUNC|%d|%s|%s|%d", depth, func->GetName(), colour ? colour->AsHexString() : "none", func->GetLineWidth());
      for (double part : {0.2, 0.4, 0.8}) printf("|%.3g", func->Eval(func->GetXmin() + part * (func->GetXmax() - func->GetXmin()), func->GetYmin() + part * (func->GetYmax() - func->GetYmin()), func->GetZmin() + part * (func->GetZmax() - func->GetZmin())) + 0.);  // (+ 0.: no -0)
      printf("\\n");
    }
    if (obj->InheritsFrom(TPad::Class())) tree(static_cast<TPad*>(obj), depth + 1);
    if (obj->InheritsFrom(TLegend::Class())) {
      printf("ROW|%s|columns|%d|%.3f %.3f\\n", obj->GetName(), static_cast<TLegend*>(obj)->GetNColumns(), static_cast<TLegend*>(obj)->GetMargin(), static_cast<TLegend*>(obj)->GetColumnSeparation());
      for (auto* entry : *static_cast<TLegend*>(obj)->GetListOfPrimitives())
        printf("ROW|%s|%s|%s|%s\\n", obj->GetName(), static_cast<TLegendEntry*>(entry)->GetObject() ? static_cast<TLegendEntry*>(entry)->GetObject()->ClassName() : "", static_cast<TLegendEntry*>(entry)->GetLabel(), static_cast<TLegendEntry*>(entry)->GetOption());
    }
  }
}
void grids(TPad* pad, int depth) {
  for (auto* obj : *pad->GetListOfPrimitives()) {
    if (obj->InheritsFrom(TPad::Class())) grids(static_cast<TPad*>(obj), depth + 1);
    if (auto* grid = dynamic_cast<TGraphPolargram*>(obj)) printf("GRID|%d|%d|%d|%d|%.3f|%.4g|%.4g\\n", depth, grid->GetNdivPolar(), grid->GetNdivRadial(), grid->GetPolarLabelFont(), grid->GetRadialLabelSize(), grid->GetRMin(), grid->GetRMax());
  }
}
void replay(const char* macro) {
  gROOT->Macro(macro);
  auto* canvas = static_cast<TCanvas*>(gROOT->GetListOfCanvases()->Last());
  if (!canvas) { printf("NO CANVAS\\n"); return; }
  // on screen a window manager may change the size by a few pixels
  printf("SIZE|%d|%d\\n", canvas->GetWw(), canvas->GetWh());
  tree(canvas, 0);
  // the colour scale of the first pad, where it is painted
  auto* pad = dynamic_cast<TPad*>(canvas->GetPrimitive("Pad_1"));
  canvas->Update();
  if (pad) for (auto* obj : *pad->GetListOfPrimitives()) {
    auto* hist = dynamic_cast<TH1*>(obj);
    auto* scale = hist ? dynamic_cast<TPave*>(hist->GetListOfFunctions()->FindObject("palette")) : nullptr;
    if (scale) printf("SCALE|%.2f|%.2f|%.2f|%.2f\\n", scale->GetX1NDC(), scale->GetY1NDC(), scale->GetX2NDC(), scale->GetY2NDC());
  }
  grids(canvas, 0);
}
""")


scales = {}  # macro: the places (NDC) of the colour scales of its first pad
polarGrids = {}  # macro: the polar grids its canvas shows once painted


def replay(path):
    """runs a macro in ROOT on the display, as users do: (the primitives of its canvas as by canvas_tree, its legend rows, its histograms, its size, the lines with errors)"""
    proc = subprocess.run(["root", "-l", "-q", f'{DRIVER}("{path}")'], capture_output=True, text=True, timeout=300, check=False)
    lines = (proc.stdout + proc.stderr).splitlines()
    tree = [(int(depth), cls, obj, opt) for depth, cls, obj, opt in (line[5:].split("|", 3) for line in lines if line.startswith("TREE|"))]
    rows = sorted(tuple(line[4:].split("|", 3)) for line in lines if line.startswith("ROW|"))
    hists = sorted(tuple(line.split("|")) for line in lines if line.startswith(("LOOK|", "ERROR|", "FUNC|")))
    scales[path] = [line[6:].split("|") for line in lines if line.startswith("SCALE|")]
    polarGrids[path] = sorted(tuple(line[5:].split("|")) for line in lines if line.startswith("GRID|"))
    size = next(([int(v) for v in line[5:].split("|")] for line in lines if line.startswith("SIZE|")), None)
    errors = [line for line in lines if re.search(r"error:|Error in <|Fatal|\*\*\* Break", line)]
    if proc.returncode:
        errors.append(f"exit status {proc.returncode}")
    return tree, rows, hists, size, errors


def legend_rows(pad):
    """the rows of every legend of a canvas or pad and its sub-pads: (legend, class of the object giving the ends of its error bars, label, option)"""
    found = []
    for obj in pad.GetListOfPrimitives():
        if obj.InheritsFrom("TPad"):
            found += legend_rows(obj)
        elif obj.InheritsFrom("TLegend"):
            found.append((obj.GetName(), "columns", str(obj.GetNColumns()), f"{obj.GetMargin():.3f} {obj.GetColumnSeparation():.3f}"))
            found += [(obj.GetName(), entry.GetObject().ClassName() if entry.GetObject() else "", str(entry.GetLabel()), str(entry.GetOption())) for entry in obj.GetListOfPrimitives()]
    return found


def looks(pad, depth=0):
    """the line colour (rgb) and the divisions of the axes of every histogram of a canvas or pad and its sub-pads, the errors of the highest bin of 1d
    ones, and the line and some values of 3d functions, as replay prints them"""
    found = []
    for obj in pad.GetListOfPrimitives():
        if obj.InheritsFrom("TPad"):
            found += looks(obj, depth + 1)
        elif obj.InheritsFrom("TH1"):
            colour = ROOT.gROOT.GetColor(obj.GetLineColor())
            divisions = (str(axis.GetNdivisions()) for axis in (obj.GetXaxis(), obj.GetYaxis(), obj.GetZaxis()))
            found.append(("LOOK", str(depth), obj.GetName(), str(colour.AsHexString()) if colour else "none", *divisions))
            if obj.GetDimension() == 1:
                highest = obj.GetMaximumBin()
                found.append(("ERROR", str(depth), obj.GetName(), f"{obj.GetBinErrorLow(highest):.3g}", f"{obj.GetBinErrorUp(highest):.3g}"))
        elif obj.InheritsFrom("TF3"):
            colour = ROOT.gROOT.GetColor(obj.GetLineColor())
            limits = [(getattr(obj, f"Get{axis}min")(), getattr(obj, f"Get{axis}max")()) for axis in "XYZ"]
            values = (f"{obj.Eval(*(low + part * (high - low) for low, high in limits)) + 0.0:.3g}" for part in (0.2, 0.4, 0.8))
            found.append(("FUNC", str(depth), obj.GetName(), str(colour.AsHexString()) if colour else "none", str(obj.GetLineWidth()), *values))
    return found


def grids(pad, depth=0):
    """the polar grids of a canvas or pad and its sub-pads (divisions, label font and size, radial range), as replay prints them"""
    found = []
    for obj in pad.GetListOfPrimitives():
        if obj.InheritsFrom("TPad"):
            found += grids(obj, depth + 1)
        elif obj.InheritsFrom("TGraphPolargram"):
            found.append((str(depth), str(obj.GetNdivPolar()), str(obj.GetNdivRadial()), str(obj.GetPolarLabelFont()), f"{obj.GetRadialLabelSize():.3f}", f"{obj.GetRMin():.4g}", f"{obj.GetRMax():.4g}"))
    return found


def drawn(tree):
    """what a canvas draws, in any order (ROOT makes the grid of a polar graph again when it draws the graph): its primitives without the
    TExecs (see setups) and the graphs of legend rows (a macro draws them in the pad), images without name and option (a macro makes
    them under a name of its own)"""
    return sorted((depth, cls, "", "") if cls == "TASImage" else (depth, cls, name, opt) for depth, cls, name, opt in tree if cls != "TExec" and not name.startswith("legend_symbol_"))


def pad_setups(tree):
    """the pads holding a setup (a TExec setup_pad_<n> among their own primitives, wherever it stands)"""
    found, pads = set(), []  # pads: the pads enclosing the current primitive, as (depth, name)
    for depth, cls, name, _ in tree:
        while pads and pads[-1][0] >= depth:
            pads.pop()
        if cls == "TExec" and name.startswith("setup_pad_") and pads and pads[-1][0] == depth - 1:
            found.add((pads[-1][1], name))
        if cls == "TPad":
            pads.append((depth, name))
    return found


def setups(tree):
    """the pads whose setup (the TExec setup_pad_<n> run before the pad is painted: palette, text format, kept axis ranges ...) runs before
    their first other primitive: in the pad itself, or in the pad holding it right before it"""
    found, previous = set(), None
    for i, (depth, cls, name, _) in enumerate(tree):
        if cls == "TPad" and previous and previous[1] == "TExec" and previous[2].startswith("setup_pad_") and previous[0] == depth:
            found.add((name, previous[2]))
        if cls == "TPad" and i + 1 < len(tree) and tree[i + 1][1] == "TExec" and tree[i + 1][2].startswith("setup_pad_") and tree[i + 1][0] == depth + 1:
            found.add((name, tree[i + 1][2]))
        previous = (depth, cls, name)
    return found


run = p.plot("macros|names/a-b", ".+", "macro")
check("mode macro: no errors", not run.errors(), " | ".join(run.errors()[:3]))
jobs = [(f"macro runs in ROOT and makes the canvas: {describe(case)}", p.path("out", "macros", f"m{i}.C"), f"m{i}", "macros") for i, case in enumerate(todo)]
jobs += [(f"macro runs in ROOT and makes the canvas: {describe(case)}", p.path("out", "macros", f"l{i}.C"), f"l{i}", "macros") for i, case in enumerate(multi)]
jobs.append(("macro runs in ROOT and makes the canvas: plot with an image", p.path("out", "macros", "image.C"), "image", "macros"))
jobs.append(("macro runs in ROOT and makes the canvas: colours given as hex codes", p.path("out", "macros", "colours.C"), "colours", "macros"))
jobs.append(("macro runs in ROOT and makes the canvas: a function with a title of its own", p.path("out", "macros", "titled.C"), "titled", "macros"))
jobs.append(("macro runs in ROOT and makes the canvas: a colour scale beside log axes", p.path("out", "macros", "logscale.C"), "logscale", "macros"))
jobs.append(("macro runs in ROOT and makes the canvas: a legend with columns", p.path("out", "macros", "columns.C"), "columns", "macros"))
for name, what in (("scaled3d", "a scaled 3d function"), ("compiled3d", "a scaled 3d function of compiled code"), ("bins3d", "a 3d histogram with bins of different widths along x")):
    jobs.append((f"macro runs in ROOT and makes the canvas: {what}", p.path("out", "macros", f"{name}.C"), name, "macros"))
jobs.append(("macro runs in ROOT and makes the canvas: a polar grid", p.path("out", "macros", "polargrid.C"), "polargrid", "macros"))
jobs.append(("macro runs in ROOT and makes the canvas: a map projection", p.path("out", "macros", "projection.C"), "projection", "macros"))
jobs.append(("macro runs in ROOT and makes the canvas: legend rows with end caps and arrows", p.path("out", "macros", "ends.C"), "ends", "macros"))
for name, file in NAMES.items():
    jobs.append((f"plot {name!r}: macro {file}.C runs in ROOT and makes the canvas", p.path("out", "names", "a-b", f"{file}.C"), name, "names/a-b"))
wanted = {}  # the canvas of mode root+: what it draws, the setups of its pads
for _, path, name, group in jobs:
    canvas = reference.canvas(name, group)
    if canvas:
        tree = canvas_tree(canvas)
        wanted[path] = (drawn(tree), pad_setups(tree), sorted(legend_rows(canvas)), sorted(looks(canvas)), (canvas.GetWw(), canvas.GetWh()), sorted(grids(canvas)))
    del canvas
# the macros run in ROOT processes of their own, side by side
with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as pool:
    replayed = dict(zip((job[1] for job in jobs), pool.map(lambda job: replay(job[1]) if os.path.isfile(job[1]) else None, jobs)))
for title, path, _, _ in jobs:
    want, result = wanted.get(path), replayed[path]
    if result is None or want is None:
        check(title, False, "no macro written" if result is None else "no canvas in mode root+")
        continue
    tree, rows, hists, size, errors = result
    got = drawn(tree)
    missing, extra = [e for e in want[0] if e not in got], [e for e in got if e not in want[0]]
    diff = f"missing {missing[:2]}, not in mode root+ {extra[:2]}" if missing or extra else ""
    lost = sorted(want[1] - setups(tree))
    if not diff and lost:
        diff = f"the setup runs after the pad is painted: {lost[:2]}"
    if not diff and rows != want[2]:
        diff = f"legend rows {rows[:3]}, in mode root+ {want[2][:3]}"
    if not diff and hists != want[3]:
        diff = f"histograms {[h for h in hists if h not in want[3]][:2]}, in mode root+ {[h for h in want[3] if h not in hists][:2]}"
    if not diff and (not size or any(abs(a - b) > 10 for a, b in zip(size, want[4]))):
        diff = f"a canvas of {size} pixels, in mode root+ {want[4]}"
    if not diff and polarGrids[path] != want[5]:
        diff = f"polar grids {polarGrids[path][:2]}, in mode root+ {want[5][:2]}"
    check(title, not errors and not diff, " | ".join(errors[:2]) or diff)
canvas = reference.canvas("logscale", "macros")
canvas.Draw()
canvas.Update()
wantedScales = []
for obj in canvas.GetPrimitive("Pad_1").GetListOfPrimitives():
    scale = obj.GetListOfFunctions().FindObject("palette") if obj.InheritsFrom("TH1") else None
    if scale:
        wantedScales.append([f"{v:.2f}" for v in (scale.GetX1NDC(), scale.GetY1NDC(), scale.GetX2NDC(), scale.GetY2NDC())])
del canvas
found = scales.get(p.path("out", "macros", "logscale.C"))
check("a macro draws the colour scale beside log axes where the plot has it", wantedScales and found == wantedScales, f"{found}, in mode root+ {wantedScales}")
with open(p.path("out", "macros", "rebinned.C")) as f:
    ends = set(re.findall(r"Get([XY])axis\(\)->SetRange\((\d+), (\d+)\)", f.read()))
check("the axes of a rebinned map keep their range in a macro", ends <= {("X", "1", "6"), ("Y", "1", "3")}, f"ranges set {sorted(ends)}, 6 x 3 bins")
written = sorted(f[:-2] for f in os.listdir(p.path("out", "names", "a-b")) if f.endswith(".C")) if os.path.isdir(p.path("out", "names", "a-b")) else []
check("macros named after the plots as C++ identifiers", written == sorted(NAMES.values()), f"{written}")
collision = [line for line in run.warnings() if "eff_pi" in line and "eff_pi_2.C" in line]
check("a plot whose macro would replace another's: a number and a warning", len(collision) == 1, run.warnings()[:3])
finish()

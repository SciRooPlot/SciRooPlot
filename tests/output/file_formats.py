"""Every file mode writes one file per plot, <output directory>/<group>/<plot>.<mode>, in its format and holding the plot: for every data
kind of srptest in every variant (every value at least once in the fast run; the normal variant of every kind in every mode always).
Checked by the structure of each format: pdf (one page, shown in the canvas' aspect: ROOT turns the page of a wide canvas), eps (bounding
box of the canvas' aspect), ps (one page), svg (an svg document of the canvas' aspect), png and jpg (the canvas' pixels at bitmapscale 1), gif
(one image of the canvas' size, not looping),
html (a page holding the canvas), and root, xml and json, whose canvas must be the one of mode root+: the same primitives with
the same drawing options, in every sub-pad. The json canvas has no colour reservation (a TExec only a canvas read back by ROOT needs) and
keeps a histogram drawn twice as one object; ROOT writes infinite values into json as 2e308 (JSROOT reads them as infinity) and NaN as
null, which its own reader refuses: they are read back as the largest double and as 0.
Images (Pad::AddImage) are in every format: svg embeds a png, eps and ps a cell array, the bitmaps show the image's pixels, root, xml and
json hold it in its sub-pad; pdf only from ROOT 6.42 on, before which one warning per run says so (instead of ROOT's line per image).
The same for multi-panel plots (srptest's LAYOUTS: a grid, ratio panels, a gap with an explicit group, a legend strip with the rows of
other pads, a flat panel beside a 3d view): as pdf of every data kind, in every mode of a 1d and a 2d histogram (normal variant; the
variants of the data are the single-pad plots' part).
The canvas of mode root+ holds the code for ROOT's web canvas as a text of the command it runs at every paint, compiled only in a web
canvas.
No mode gives errors, or warnings mode root+ does not give for the same data. Texts with characters beyond ASCII, which ROOT's png, jpg and
gif output draws wrongly, are warned about there, once per text and run, not in the vector formats.
Mode html needs ROOT 6.42 (before, ROOT writes PostScript under that name): with an older ROOT it is refused with an error and writes
nothing.
A json file holds one palette, with which JSROOT colours every map: that of the first pad drawing a map (its own or that of pad 0, a ROOT
palette or a gradient); maps of other pads with another palette are named in one warning per plot.
Several of these modes given at once, separated by commas (pdf,png), write the files of each mode alone (png and gif byte for byte; the vector formats
hold the time they were written), and report everything once (also plots that cannot be made); a list naming a mode twice or one that writes no file per plot is refused with an
error before anything is written.
A file cut short (here by a limit of the file size, as by a full disk or quota, which ROOT does not report) is an error, not a created plot, in every
mode writing pictures, web files or ROOT files, in pdf+ and gif+ too, and the run fails.
The json canvas is adapted to JSROOT, which draws it: its maps have their colour scale and range, 2d graphs drawn as maps are histograms.
A colour scale lies within its axis, also with colour levels above the range, and shows the steps the boxes of a 3d histogram are coloured with.
A 3d histogram of zeros has a colour scale from 0 to 1 and no undefined positions.
Dashed and transparent lines are painted in png and gif as in the other formats: the dashes run along the whole curve, and no part of a
transparent line is painted twice.
Covers: multi-panel plots (maps, legend strip, grid, 3d views), texts beyond ASCII in bitmaps, mode html with an older ROOT."""

import collections
import json
import os
import re
import shutil
import xml.etree.ElementTree as ElementTree
import zlib

from srptest import BITMAP_MODES, DATA_KINDS, FILE_MODES, LAYOUT_BASES, LAYOUTS, VARIANTS, Project, ROOT, S, add_data, base_of, bitmap, canvas_tree, cases, check, describe, finish, gif_info, has_layout, has_variant, layout_plot, np, python, read_canvas, rgb, source_of, write_tree

ROOT_642 = ROOT.gROOT.GetVersionInt() >= 64200
MODES = tuple(mode for mode in FILE_MODES if ROOT_642 or mode != "html")
p = Project("file_formats", bases=("1d", "2d", *LAYOUT_BASES))
p.inputs(VARIANTS)
todo = cases({"mode": MODES, "kind": tuple(DATA_KINDS), "variant": VARIANTS}, valid=lambda c: has_variant(c["kind"], c["variant"]), always=lambda c: c["variant"] == "normal")
plots = {}  # plot name: its case
for i, case in enumerate(todo):
    plots[f"{case['mode']}_{i}"] = case
    plot = S.Plot(f"{case['mode']}_{i}", "formats/sub", base_of(case["kind"]))
    add_data(plot[1], case["kind"], source_of(case["variant"]), case["variant"])
    p.pm.AddPlot(plot)
# multi-panel plots; named: the plots of the first test of the output of layouts (maps, legend strip, 1d grid, 3d views)
multi = cases(
    {"mode": MODES, "kind": tuple(DATA_KINDS), "layout": LAYOUTS},
    valid=lambda c: has_layout(c["kind"], c["layout"]) and (c["mode"] == "pdf" or c["kind"] in ("hist", "hist2d")),
    named=[{"mode": "pdf", "kind": kind, "layout": layout, "why": "multi-panel plots: maps, legend strip, grid, 3d views"} for kind, layout in (("hist2d", "grid"), ("hist", "strip"), ("hist", "grid"), ("hist2d", "view"))],
)
for i, case in enumerate(multi):
    plots[f"{case['mode']}_L{i}"] = case
    p.pm.AddPlot(layout_plot(f"{case['mode']}_L{i}", "formats/sub", case["kind"], case["layout"]))

logo = p.path("logo.png")  # 300 x 100 pixels of one colour
LOGO_COLOUR = ROOT.kAzure + 2
c = ROOT.TCanvas("logo", "", 300, 100)
c.SetFillColor(LOGO_COLOUR)
c.SaveAs(logo)
for name in ("image1", "image2"):  # two plots with images: the pdf warning is given once per run
    plot = S.Plot(name, "images", "1d")
    add_data(plot[1], "hist")
    plot[1].AddImage(0.3, 0.8, logo).SetWidth(0.3)
    p.pm.AddPlot(plot)

reference = p.plot()  # mode root+: the canvases of mode root+, and the warnings about the data (its NaN and infinite values)
check("mode root+: no errors", not reference.errors(), " | ".join(reference.errors()[:3]))
# what the canvas runs at every paint for ROOT's web canvas: one short command holding the code as a text, which is compiled only
# in a web canvas (the interpreter keeps the memory of all it compiles); the text is code that compiles
webCommand = reference.canvas("image1", "images").GetListOfPrimitives().FindObject("web_canvas").GetTitle()
webText = re.fullmatch(r'if \(gPad->GetCanvas\(\)->IsWeb\(\)\) \{ gROOT->ProcessLine\((".*")\); \}', webCommand, re.S)
check("the code for the web canvas is a text of the command run at every paint", webText is not None, webCommand[:200])
compiles = webText is not None and ROOT.gInterpreter.Declare(f"const char* srpWebCode = {webText.group(1)};") and ROOT.gInterpreter.Declare(f"void srpWebCanvas() {ROOT.srpWebCode}")
check("the code for the web canvas compiles", bool(compiles), webCommand[:200])


def aspect(width, height):
    return height / width if width else 0.0


def contents(path):
    with open(path, "rb") as f:
        return f.read()


def json_tree(canvas):
    """the primitives of a canvas as json keeps them: names without the number of a copy (axis_hist_pad_1_1), no colour reservation, and
    without what the canvas is adapted to for JSROOT (2d graphs drawn as maps are histograms, the range of the colours in the options, …)"""

    def plain(option):
        option = re.sub(r";(HMIN|HMAX):[^;]*|;force_saved", "", option).upper()
        option = re.sub(r"\bX0\b", "", option.replace("SAME0", "SAME").replace("EX0", "E").replace("COLZ01", "COLZ").replace("COL01", "COL"))
        return " ".join((option.replace("Z", "") if "AXI" in option else option).split())

    return [(depth, re.sub("^TGraph2D.*", "TH2D", cls), re.sub(r"(axis_hist_pad_\d+)_\d+$", r"\1", name).replace("web_canvas_adapted", "web_canvas"), plain(opt)) for depth, cls, name, opt in canvas_tree(canvas, reservation=False)]


def format_problem(mode, path, canvas):
    """what is wrong with the file of a plot ("" if nothing); canvas: the one of mode root+"""
    data = contents(path)
    width, height = canvas.GetWw(), canvas.GetWh()
    if mode == "pdf":
        pages = len(re.findall(rb"/Type\s*/Page\b(?!s)", data))
        if not data.startswith(b"%PDF-") or not data.rstrip().endswith(b"%%EOF") or pages != 1:
            return f"no pdf of one page ({pages} pages)"
        box, turn = re.search(rb"/CropBox\s*\[\s*(-?[\d.]+)\s+(-?[\d.]+)\s+(-?[\d.]+)\s+(-?[\d.]+)\s*\]", data), re.search(rb"/Rotate\s+(\d+)", data)
        if not box:
            return "no crop box"
        x1, y1, x2, y2 = (float(v) for v in box.groups())
        w, h = (y2 - y1, x2 - x1) if turn and int(turn.group(1)) % 180 else (x2 - x1, y2 - y1)  # ROOT turns the page of a wide canvas
        return "" if abs(aspect(w, h) - aspect(width, height)) < 0.01 else f"page shown {w:.0f} x {h:.0f}, canvas {width} x {height}"
    if mode == "eps":
        box = re.search(rb"%%BoundingBox:\s*(-?\d+)\s+(-?\d+)\s+(-?\d+)\s+(-?\d+)", data)
        if not data.startswith(b"%!PS-Adobe-") or b"EPSF" not in data.split(b"\n", 1)[0] or not box:
            return "no eps document with a bounding box"
        x1, y1, x2, y2 = (int(v) for v in box.groups())
        return "" if abs(aspect(x2 - x1, y2 - y1) - aspect(width, height)) < 0.01 else f"bounding box {x2 - x1} x {y2 - y1}, canvas {width} x {height}"
    if mode == "ps":
        return "" if data.startswith(b"%!PS-Adobe-") and data.rstrip().endswith(b"%%EOF") and re.search(rb"%%Pages:\s*1\b", data) else "no PostScript document of one page"
    if mode == "svg":
        try:
            svg = ElementTree.fromstring(data)
        except ElementTree.ParseError as e:
            return f"no xml: {e}"
        if not svg.tag.endswith("svg"):
            return f"root element {svg.tag}"
        w, h = float(svg.get("width", 0)), float(svg.get("height", 0))
        return "" if abs(aspect(w, h) - aspect(width, height)) < 0.01 else f"svg {w} x {h}, canvas {width} x {height}"
    if mode in ("png", "jpg"):
        pixels = bitmap(path)
        if pixels is None:
            return f"no {mode} image"
        return "" if pixels.shape == (height, width) else f"{pixels.shape[1]} x {pixels.shape[0]} pixels, canvas {width} x {height}"
    if mode == "gif":  # a picture of the plot, no animation
        info = gif_info(path)
        if not info:
            return "no gif image"
        if info["frames"] != [(width, height)] or info["loops"] is not None:
            return f"frames {info['frames']}, loops {info['loops']}, canvas {width} x {height}"
        return ""
    if mode == "html":
        text = data.decode(errors="replace")
        return "" if re.match(r"\s*<!DOCTYPE html>", text, re.I) and '"TCanvas"' in text else f"no html page with the canvas (starts {text[:30]!r})"
    stored = read_canvas(path)
    if not stored:
        return "no canvas in the file"
    want, got = (json_tree(canvas), json_tree(stored)) if mode == "json" else (canvas_tree(canvas), canvas_tree(stored))
    if got != want:
        diff = next((f"{g} instead of {w}" for w, g in zip(want, got) if w != g), f"{len(got)} primitives, expected {len(want)}")
        return f"canvas differs from mode root+: {diff}"
    return ""


# ---------------------------------------------------------------------------------------------
# every mode, every kind and variant
# ---------------------------------------------------------------------------------------------
for mode in MODES:
    mine = [(name, case) for name, case in plots.items() if case["mode"] == mode]
    run = p.plot("formats/sub", f"{mode}_.*", mode)
    own = [line for line in run.warnings() if line not in reference.warnings()]
    check(f"mode {mode}: no errors, no warnings of its own", not run.errors() and not own, " | ".join((run.errors() + own)[:3]))
    folder = p.path("out", "formats", "sub")
    written = sorted(os.listdir(folder)) if os.path.isdir(folder) else []
    expected = sorted(f"{name}.{mode}" for name, _ in mine)
    check(f"mode {mode}: one file per plot in <output>/<group>", written == expected, f"{len(written)} files, expected {len(expected)}: {sorted(set(expected) ^ set(written))[:4]}")
    for name, case in mine:
        path = os.path.join(folder, f"{name}.{mode}")
        canvas = reference.canvas(name, "formats/sub")
        if not os.path.isfile(path) or not canvas:
            continue  # reported above
        problem = format_problem(mode, path, canvas)
        check(f"{mode} file holds the plot: {describe(case)}", not problem, problem)
if not ROOT_642:
    run = p.plot("images", ".+", "html")
    refused = [line for line in run.lines("ERR") if "Mode html needs ROOT 6.42" in line]
    check("mode html with ROOT before 6.42: refused with an error, nothing written", len(refused) == 1 and not os.path.exists(p.path("out")), f"{run.lines('ERR')[:2]}")

# ---------------------------------------------------------------------------------------------
# images
# ---------------------------------------------------------------------------------------------
logoPixels = 0  # pixels of the image in a bitmap of the plot: the area of its sub-pad
canvas = reference.canvas("image1", "images")
box = canvas.GetPrimitive("Pad_1").GetPrimitive("ImageBox_1") if canvas else None
if box:
    logoPixels = box.GetAbsWNDC() * canvas.GetWw() * box.GetAbsHNDC() * canvas.GetWh()
check("the image is drawn in its sub-pad ImageBox_1 (mode root+)", logoPixels > 1000)


def image_problem(mode, path):
    """whether the image is in the file of a plot ("" if so)"""
    data = contents(path)
    if mode == "pdf":
        return "" if not ROOT_642 or re.search(rb"/Subtype\s*/Image", data) else "no image object"
    if mode in ("eps", "ps"):
        cells = re.search(rb"/NX\s*(\d+) def /NY\s*(\d+) def /DrawCell", data)
        return "" if cells and int(cells.group(1)) * int(cells.group(2)) > 0 else "no cell array"
    if mode == "svg":
        return "" if re.search(rb'<image[^>]*href="data:image/png;base64,', data) else "no embedded png"
    if mode in ("png", "jpg", "gif"):
        pixels = bitmap(path)
        colour = rgb(LOGO_COLOUR)
        if pixels is None:
            return "unreadable"
        diff = [abs(((pixels >> s) & 0xFF).astype(int) - ((colour >> s) & 0xFF)) for s in (16, 8, 0)]
        n = int(((diff[0] < 24) & (diff[1] < 24) & (diff[2] < 24)).sum())
        return "" if n > 0.8 * logoPixels else f"{n} pixels of the image's colour, its box has {logoPixels:.0f}"
    if mode == "html":
        return "" if b"TASImage" in data else "no image"
    if mode == "json":  # ROOT cannot read a TASImage back from json (its streamer is custom): its png is looked for in the text

        def pads(obj):
            if isinstance(obj, dict):
                if obj.get("_typename") == "TPad":
                    yield obj
                for value in obj.values():
                    yield from pads(value)
            elif isinstance(obj, list):
                for value in obj:
                    yield from pads(value)

        boxes = [pad for pad in pads(json.loads(data)) if pad.get("fName") == "ImageBox_1"]
        images = [prim for box in boxes for prim in box.get("fPrimitives", {}).get("arr", []) if prim.get("_typename") == "TASImage"]

        def is_png(blob):  # [<image kept>, <size>, [<bytes as signed chars>]]
            return isinstance(blob, list) and len(blob) == 3 and [b % 256 for b in blob[2][:4]] == [137, 80, 78, 71]

        return "" if any(is_png(image.get("_blob")) for image in images) else "no TASImage with a png in ImageBox_1"
    stored = read_canvas(path)
    tree = canvas_tree(stored) if stored else []
    return "" if any(cls == "TPad" and name == "ImageBox_1" for _, cls, name, _ in tree) and any(cls == "TASImage" for _, cls, _, _ in tree) else "no TASImage in ImageBox_1"


for mode in MODES:
    run = p.plot("images", ".+", mode)
    files = {name: p.path("out", "images", f"{name}.{mode}") for name in ("image1", "image2")}
    missing = [path for path in files.values() if not os.path.isfile(path)]
    noPdfImages = [line for line in run.warnings() if "Images are missing in the pdf files" in line]
    others = [line for line in run.warnings() if line not in noPdfImages]
    if mode == "pdf" and not ROOT_642:
        check("pdf with images: one warning per run that ROOT before 6.42 cannot write them", len(noPdfImages) == 1, f"{len(noPdfImages)} warnings")
        check("pdf with images: ROOT's own warning per image silenced", "PDF not implemented" not in run.log)
    else:
        check(f"{mode} with images: no warning that they are missing", not noPdfImages, noPdfImages[:1])
    check(f"{mode} with images: written, no errors or other warnings", not missing and not run.errors() and not others, " | ".join(missing + run.errors()[:2] + others[:2]))
    for name, path in files.items():
        if os.path.isfile(path):
            problem = image_problem(mode, path)
            check(f"{mode} file holds the image: {name}", not problem, problem)
    shutil.rmtree(p.path("out"), ignore_errors=True)
# a mode after the first of several says what only it can say
run = p.plot("images", ".+", "png,pdf")
noPdfImages = run.warnings("Images are missing in the pdf files")
check("png,pdf with images: one warning that ROOT before 6.42 cannot write them into the pdf files", len(noPdfImages) == (0 if ROOT_642 else 1), str(noPdfImages))


# ---------------------------------------------------------------------------------------------
# the palette of a json file
# ---------------------------------------------------------------------------------------------
def json_palette(path):
    """first, middle and last colour (rgb, 0-255) of the palette a json canvas holds ($ref n: the n-th object of the file), None without one"""
    with open(path) as f:
        canvas = json.load(f)
    objects = []

    def walk(obj):
        if isinstance(obj, dict):
            if "_typename" in obj:
                objects.append(obj)
            for value in obj.values():
                walk(value)
        elif isinstance(obj, list):
            for value in obj:
                walk(value)

    walk(canvas)
    palette = next((a["arr"] for a in canvas["fPrimitives"]["arr"] if isinstance(a, dict) and a.get("name") == "CurrentColorPalette"), None)
    if not palette:
        return None
    colours = [objects[c["$ref"]] if "$ref" in c else c for c in (palette[0], palette[len(palette) // 2], palette[-1])]
    return [tuple(round(255 * c[k]) for k in ("fRed", "fGreen", "fBlue")) for c in colours]


def root_palette(palette):
    """first, middle and last colour of a ROOT palette (rgb, 0-255)"""
    ROOT.gStyle.SetPalette(palette)
    n = ROOT.TColor.GetNumberOfColors()
    colours = [ROOT.gROOT.GetColor(ROOT.TColor.GetColorPalette(i)) for i in (0, n // 2, n - 1)]
    ROOT.gStyle.SetPalette(ROOT.kBird)
    return [tuple(round(255 * v) for v in (c.GetRed(), c.GetGreen(), c.GetBlue())) for c in colours]


m = Project("json_palettes", bases=("1d", "2d", "2d_2x1_gap"))
mapHist = ROOT.TH2D("map", "", 10, 0.0, 1.0, 10, 0.0, 1.0)
for i in range(1, 11):
    for j in range(1, 11):
        mapHist.SetBinContent(i, j, i + j)
curve = ROOT.TH1D("curve", "", 10, 0.0, 1.0)
curve.Fill(0.5)
m.source("maps", {"map": mapHist, "curve": curve})
GRADIENT = ((255, 0, 0), (0, 0, 255))  # red to blue
JSON_PLOTS = {  # plot: base, how its pads are set, palette expected in the json (first, middle, last colour), pads named in the warning
    "own": ("2d", lambda pl: pl[1].SetPalette(ROOT.kViridis), root_palette(ROOT.kViridis), None),
    "pad0": ("2d", lambda pl: pl[0].SetPalette(ROOT.kCherry), root_palette(ROOT.kCherry), None),
    "gradient": ("2d", lambda pl: pl[1].SetPalette([("#ff0000", 0.0), ("#0000ff", 1.0)]), [GRADIENT[0], None, GRADIENT[1]], None),
    "different": ("2d_2x1_gap", lambda pl: (pl[1].SetPalette(ROOT.kViridis), pl[2].SetPalette(ROOT.kCherry)), root_palette(ROOT.kViridis), "pad 2"),
    "same": ("2d_2x1_gap", lambda pl: (pl[1].SetPalette(ROOT.kViridis), pl[2].SetPalette(ROOT.kViridis)), root_palette(ROOT.kViridis), None),
    "no_map": ("1d", lambda pl: pl[1].SetPalette(ROOT.kViridis), root_palette(ROOT.kBird), None),
}
for name, (base, setup, _, _) in JSON_PLOTS.items():
    plot = S.Plot(name, "palettes", base)
    for padID in (1, 2) if base == "2d_2x1_gap" else (1,):
        plot[padID].AddData("curve" if base == "1d" else "map", "maps")
    setup(plot)
    m.pm.AddPlot(plot)
points = ROOT.TGraph2D(4, np.array([0.0, 0.0, 1.0, 1.0]), np.array([0.0, 1.0, 0.0, 1.0]), np.array([1.0, 2.0, 3.0, 5.0]))
m.source("points", {"points": points})
for name, data in (("map", ("map", "maps")), ("graph", ("points", "points"))):
    plot = S.Plot(name, "browser", "2d")
    plot[1].AddData(*data)
    m.pm.AddPlot(plot)
run = m.plot("palettes", ".+", "json")
check("json palettes: no errors", not run.errors(), " | ".join(run.errors()[:2]))
for name, (base, _, expected, warned) in JSON_PLOTS.items():
    path = m.path("out", "palettes", f"{name}.json")
    got = json_palette(path) if os.path.isfile(path) else None
    matches = got is not None and all(want is None or want == have for want, have in zip(expected, got))
    check(f"json of plot {name}: the palette of the first pad drawing a map", matches, f"{got}, expected {expected}")
    warnings = [line for line in run.warnings() if "A json file holds one palette" in line and f"Plot {name} " in line]
    check(f"json of plot {name}: {'one warning naming ' + warned if warned else 'no warning'} about other palettes", len(warnings) == (1 if warned else 0) and (not warned or warned in warnings[0]), str(warnings))
# JSROOT draws the colour scale of a map only with its range in the options of the frame, and a 2d graph only as points or triangles
m.plot("browser", ".+", "json")
for name in ("map", "graph"):
    primitives = [item for item in json.loads(contents(m.path("out", "browser", f"{name}.json")))["fPrimitives"]["arr"] if item.get("_typename") == "TPad"][0]["fPrimitives"]
    drawn = [(item["_typename"], item.get("fName", ""), item.get("fMinimum"), item.get("fMaximum"), option) for item, option in zip(primitives["arr"], primitives["opt"]) if "_typename" in item]
    frame = next((item for item in drawn if item[1] == "axis_hist_pad_1"), None)
    ranges = [float(value) for value in re.findall(r"HM(?:IN|AX):([^;]+)", frame[4])] if frame else []
    check(f"json of a 2d {name}: the range of the colour scale in the options of the frame", ranges == list(frame[2:4]), str(frame))
    maps = [item[0] for item in drawn if item[1].startswith("1:")]
    check(f"json of a 2d {name}: the data is a histogram", maps == ["TH2D"], str(maps))
# a mode after the first of several says what only it can say
run = m.plot("palettes", "^different$", "png,json")
check("png,json: the warning about the other palettes of the json file", len(run.warnings("A json file holds one palette")) == 1, str(run.warnings()))

# texts beyond ASCII: ROOT's bitmaps draw them wrongly (one warning per text and run), vector formats draw them
q = Project("non_ascii", bases=("1d",))
counts = ROOT.TH1D("counts", ";Z\u00e4hlrate;#Delta#phi", 10, 0.0, 10.0)
counts.Fill(3.0)
q.source("texts", {"counts": counts})
for name in ("first", "second"):  # the same texts in two plots
    plot = S.Plot(name, "texts", "1d")
    plot[1].AddData("counts", "texts", "\u03c0\u2070 data")
    plot[1].AddLegend()
    q.pm.AddPlot(plot)
for mode in ("png", "jpg", "gif", "pdf", "svg"):
    run = q.plot("texts", ".+", mode)
    warned = sorted(re.findall(r'The text "(.*?)" has characters beyond ASCII', "\n".join(run.warnings())))
    expected = sorted(["Z\u00e4hlrate", "\u03c0\u2070 data"]) if mode in BITMAP_MODES else []
    check(f"{mode}: texts beyond ASCII warned about once each in bitmaps only", warned == expected, str(warned))


# ---------------------------------------------------------------------------------------------
# several modes at once
# ---------------------------------------------------------------------------------------------
def files(folder):
    return {name: open(os.path.join(folder, name), "rb").read() for name in sorted(os.listdir(folder))} if os.path.isdir(folder) else {}


alone = {}
for mode in ("png", "svg", "pdf", "gif"):
    q.plot("texts", ".+", mode)
    alone.update(files(q.path("out", "texts")))
run = q.plot("texts", ".+", "png,svg,pdf,gif")
together = files(q.path("out", "texts"))
check("png,svg,pdf,gif: the files of each mode", sorted(together) == sorted(alone) and len(together) == 8, f"{sorted(together)}")
same = [name for name in together if name.endswith((".png", ".gif")) and together[name] == alone.get(name)]
check("png,svg,pdf,gif: the png and gif files as written by the mode alone", len(same) == 4, f"{same}")
created = [line for line in run.lines("LOG") if "Created plot" in line]
warned = [line for line in run.warnings() if "characters beyond ASCII" in line]
check("png,svg,pdf,gif: plots and warnings reported once, no line on where the files went", len(created) == 2 and len(warned) == 2 and "Saved " not in run.log and not run.errors(), f"{len(created)} {len(warned)} {run.errors()[:2]}")
# what only a later mode of the list can say is said by it, also in the run report: the texts of the bitmaps after a vector format
report = q.path("report.json")
run = q.plot("texts", ".+", "svg,png", env={"SCIROOPLOT_REPORT": report})
warned = sorted(re.findall(r'The text "(.*?)" has characters beyond ASCII', "\n".join(run.warnings())))
check("svg,png: the texts beyond ASCII of the bitmaps warned about once each", warned == sorted(["Z\u00e4hlrate", "\u03c0\u2070 data"]), str(warned))
summary = json.load(open(report)) if os.path.isfile(report) else {}
kept = [message for plot in summary.get("plots", []) for message in plot["messages"] if "characters beyond ASCII" in message["text"]]
check("svg,png: the warnings of the bitmaps in the run report", len(kept) == 2 and summary.get("warnings") == 2, f"{len(kept)} kept, {summary.get('warnings')} counted")
# bytes that are no UTF-8 (a surrogate, an overlong form, beyond U+10FFFF: in a title from a file of another encoding) leave the run
# report readable: each is taken as the Latin-1 character it is, the characters of UTF-8 beside them stay
odd = ROOT.TH1D("odd", "", 10, 0.0, 10.0)
odd.Fill(3.0)
odd.GetXaxis().SetTitle(b"s\xed\xa0\x80 o\xe0\x80\x80 b\xf4\x90\x80\x80 \xc3\xa4")
q.source("odd", {"odd": odd})
plot = S.Plot("odd", "bytes", "1d")
plot[1].AddData("odd", "odd")
q.pm.AddPlot(plot)
q.pm.SaveProject()
run = q.plot("bytes", ".+", "png", env={"SCIROOPLOT_REPORT": report})
try:
    texts = [message["text"] for entry in json.load(open(report, encoding="utf-8"))["plots"] for message in entry["messages"]]
except (OSError, ValueError) as error:
    texts = [f"not read: {error}"]
check("png: a title of bytes that are no UTF-8 is in the run report as Latin-1 characters", any("s\u00ed\u00a0\u0080 o\u00e0\u0080\u0080 b\u00f4\u0090\u0080\u0080 \u00e4" in text for text in texts), str(texts)[:300])
# plots that cannot be made: said once, not again for every mode
f = Project("failing_modes", bases=("1d", "2d"))
present = ROOT.TH1D("present", "", 10, 0.0, 10.0)
present.Fill(3.0)
f.source("fs", {"present": present, "map": ROOT.TH2D("map", "", 2, 0.0, 2.0, 2, 0.0, 2.0)})
write_tree(f.path("ts.root"), {"x": np.linspace(0.5, 19.5, 20)}, name="tree")
f.pm.AddDataSource("ts", f.path("ts.root"))
for name, base, data in (("ok", "1d", "present"), ("missing", "1d", "absent"), ("nobase", "unknown", "present")):
    plot = S.Plot(name, "failing", base)
    plot[1].AddData(data, "fs")
    f.pm.AddPlot(plot)
# errors given while the data is read (a tree without a request, a column the tree does not have) and while a plot is painted
plot = S.Plot("rawtree", "failing", "1d")
plot[1].AddData("tree", "ts")
f.pm.AddPlot(plot)
plot = S.Plot("nocolumn", "failing", "1d")
plot[1].AddData(S.Data("tree", "ts").Project1D(("nope", 10, [0.0, 10.0])))
f.pm.AddPlot(plot)
plot = S.Plot("unpaintable", "failing", "2d")
plot[1].AddRatio(S.Data("map", "fs"), S.Data("present", "fs"))
f.pm.AddPlot(plot)
run = f.plot("failing", ".+", "png,svg,pdf")
written = sorted(files(f.path("out", "failing")))
check("png,svg,pdf with plots that cannot be made: the files of the others", written == ["ok.pdf", "ok.png", "ok.svg"], f"{written}")
for text in (
    "3 of 6 plots could not be created",
    "Plot missing from group failing could not be created",
    "Plot nobase from group failing could not be created",
    "Cannot plot tree",
    "Illegal expression nope",
    "Cannot divide",
    "Plot unpaintable from group failing could not be created",
):
    check(f"png,svg,pdf: said once: {text}", sum(text in line for line in run.errors()) == 1, " | ".join(run.errors()))
# the count of the plots that miss data closes the run, below the lines of those plots
last = [i for i, line in enumerate(run.errors()) if "could not be created" in line]
check("png,svg,pdf: the count of the plots that could not be created comes after their lines", last and "3 of 6 plots could not be created" in run.errors()[last[-1]], " | ".join(run.errors()))
# the line of a plot that could not be created names the plot itself: it stands alone, not as a line about the plot named above it
under = [line for line in run.errors("could not be created") if re.search(r"Plot \S+ from group \S+: Plot ", line)]
check("png,svg,pdf: 'could not be created' is no line below the header of a plot", not under, " | ".join(under))
for modes in ("pdf,pdf", "pdf,show", "pdf,root+", "png,", ",png", "pdf,gif+", "pdf,pdf+"):
    run = q.plot("texts", ".+", modes)
    refused = [line for line in run.errors() if f"Invalid plot modes '{modes}'" in line and "one file per plot" in line]
    check(f"modes {modes}: refused with an error, nothing written", len(refused) == 1 and not os.path.exists(q.path("out")), f"{run.errors()[:2]}")

# candles without a fill have their line width in pdf files too: the strokes of the page are those of the same candles filled white
c = Project("candles", bases=("2d",))
spread = ROOT.TH2D("spread", "", 6, 0.0, 6.0, 25, 0.0, 5.0)
for i in range(1, 7):
    for j in range(1, 26):
        spread.SetBinContent(i, j, max(0, 40 - abs(3 * j - 20 - 2 * i)))
c.source("s", {"spread": spread})
for name, fill in (("hollow", 0), ("filled", 1001)):
    plot = S.Plot(name, "candles", "2d")
    plot[1].AddData("spread", "s").SetDrawOption("CANDLEX2").SetLine(1, 5.0, ROOT.kBlack).SetFill(fill, ROOT.kWhite)
    c.pm.AddPlot(plot)
run = c.plot("candles", ".+", "pdf")


def strokes(path):
    """how often a page strokes a line with each line width"""
    content = b""
    for stream in re.findall(rb"stream\r?\n(.*?)endstream", open(path, "rb").read(), re.S):
        try:
            content += zlib.decompress(stream)
        except zlib.error:
            pass  # not compressed
    found, width = collections.Counter(), None
    for new, _ in re.findall(rb"([\d.]+) w\b|(\bS\b)", content):
        if new:
            width = float(new)
        else:
            found[width] += 1
    return found


hollow, filled = (strokes(c.path("out", "candles", f"{name}.pdf")) for name in ("hollow", "filled"))
check("pdf: candles without a fill are drawn with their line width, as filled ones", hollow == filled and len(filled) > 1, f"strokes by line width {dict(hollow)}, filled {dict(filled)}")
# files cut short at 2 kB
out = python(
    """
import os
import resource
import ROOT
import SciRooPlot as S
hist = ROOT.TH2D("hist", "", 20, 0.0, 1.0, 20, 0.0, 1.0)
hist.FillRandom("gaus", 1000)
pm = S.PlotManager()
pm.SetOutputDirectory(os.path.join(os.getcwd(), "cut"))
pm.AddBasePlot(S.PlotManager.MakeBasePlot("2d"))
pm.AddDataSource("inputs", [hist])
plot = S.Plot("cut", "g", "2d")
plot[1].AddData("hist", "inputs")
pm.AddPlot(plot)
resource.setrlimit(resource.RLIMIT_FSIZE, (2048, resource.RLIM_INFINITY))
for mode in ("png", "gif", "pdf", "eps", "ps", "svg", "json", "xml", "root", "pdf+", "gif+"):
    print("MODE", mode, flush=True)
    print("RESULT", pm.GeneratePlots(mode), flush=True)
""",
    cwd=p.dir,
)
for part in out.stdout.split("MODE ")[1:]:
    mode = part.split()[0]
    check(f"mode {mode}: a file cut short is not a plot created", "RESULT False" in part, part[-300:])
check("files cut short: an error for each", out.text.count("(is the disk or quota full?)") == 11, out.tail())

# markers at the end of an axis in a pad without margin: ROOT crashes painting some of them over the lower or left edge of a picture
STYLES = {**{style: "bottom" for style in (22, 23, 29, 33, 34, 39, 41, 43, 45, 47, 48, 49)}, 20: "", 55: "left", 97: "left"}
c = Project("corners", bases=("1d",))
for style in STYLES:
    plot = S.Plot(f"corner_{style}", "corners", "1d").SetWidth(300).SetHeight(300)
    plot[1].SetMargins(0.0, 0.0, 0.0, 0.0)
    plot[1].AddData("corner", "corner").SetDrawOption(S.points).SetMarkerStyle(style).SetMarkerSize(3)
    plot[1]["X"].SetRange(0.0, 1.0)
    plot[1]["Y"].SetRange(0.0, 1.0)
    c.pm.AddPlot(plot)
c.source("corner", {"corner": ROOT.TGraph(3, np.array([0.0, 0.5, 1.0]), np.array([0.5, 0.0, 1.0]))})
for style in (22, 100):
    plot = S.Plot(f"huge_{style}", "corners", "1d").SetWidth(300).SetHeight(300)
    plot[1].AddData("corner", "corner").SetDrawOption(S.points).SetMarkerStyle(style).SetMarkerSize(1e9)
    c.pm.AddPlot(plot)
run = c.plot("corners", mode="png")
check("markers larger than half of the picture are drawn at that size", len(run.warnings("larger than half of the picture, which ROOT cannot draw, are made that size")) == 2, run.log[-600:])
for style, margin in STYLES.items():
    said = [line for line in run.warnings("which ROOT cannot draw") if f"corner_{style} " in line]
    check(f"markers over the edge of a picture get room where ROOT needs it: style {style}", (len(said) == 1 and f"the {margin} margin is made" in said[0]) if margin else not said, " | ".join(said) or run.log[-300:])

# ---------------------------------------------------------------------------------------------
# lines, dashes, box outlines, fill patterns and transparent fills of the vector formats
# ---------------------------------------------------------------------------------------------
v = Project("vector_look", bases=("1d", "2d"))
steps = ROOT.TH1D("steps", "", 5, 0.0, 5.0)
grid = ROOT.TH2D("grid", "", 3, 0.0, 3.0, 3, 0.0, 3.0)
for i in range(1, 6):
    steps.SetBinContent(i, i)
for i in range(1, 4):
    for j in range(1, 4):
        grid.SetBinContent(i, j, i + j)
v.source("s", {"steps": steps, "grid": grid})
plot = S.Plot("outlines", "look", "1d").SetWidth(1400)  # a line of 9, outlines of 6 (dashed), 4 and 7 pixels, each in its colour
plot[1].AddData("steps", "s", "steps").SetDrawOption(S.hist).SetLine(ROOT.kDashed, 9, "#ff0000")
plot[1].AddText(0.2, 0.5, "text").SetBorder(ROOT.kDashed, 6, "#00ff00")
plot[1].AddLegend(0.2, 0.9).SetBorder(ROOT.kSolid, 4, "#0000ff")
plot[1].AddRegion((1.0, 4.0), (2.0, 5.0)).SetLine(ROOT.kSolid, 7, "#ff00ff")
v.pm.AddPlot(plot)
plot = S.Plot("boxes", "look", "2d")
plot[1].AddData("grid", "s").SetDrawOption("BOX").SetLine(ROOT.kDashed, 5, "#ff0000")
v.pm.AddPlot(plot)
PATTERNS = {3001: "#ff0000", 3004: "#00ff00", 3025: "#0000ff"}
plot = S.Plot("patterns", "look", "1d")
for i, (style, colour) in enumerate(PATTERNS.items()):
    plot[1].AddData("steps", "s", f"steps {i}").Scale(3 - i).SetDrawOption(S.hist).SetFill(style, colour)
plot[1].AddData("steps", "s", "again").Scale(0.5).SetDrawOption(S.hist).SetFill(3004, PATTERNS[3004])
plot[1].AddLegend()
v.pm.AddPlot(plot)
for name, base, draw in (
    ("fill", "1d", lambda pad: pad.AddData("steps", "s").SetDrawOption(S.hist).SetFill(1001, ROOT.kRed, 0.4)),
    ("map", "2d", lambda pad: (pad.SetPalette(ROOT.kViridis, 0.4), pad.AddData("grid", "s").SetDrawOption(S.colz))),
    ("opaque", "1d", lambda pad: pad.AddData("steps", "s").SetDrawOption(S.hist).SetFill(1001, ROOT.kRed)),
):
    plot = S.Plot(name, f"alpha_{name}", base)
    draw(plot[1])
    v.pm.AddPlot(plot)
plot = S.Plot("nested", "outer/inner", "1d")
plot[1].AddData("steps", "s")
v.pm.AddPlot(plot)
run = v.plot("look", ".+", "svg")
OUTLINES = {"outlines": {"red": (9.0, True), "lime": (6.0, True), "blue": (4.0, False), "magenta": (7.0, False)}, "boxes": {"red": (5.0, True)}}
NAMES = {"#ff0000": "red", "#00ff00": "lime", "#0000ff": "blue", "#ff00ff": "magenta"}
for name, expected in OUTLINES.items():
    svg = ElementTree.fromstring(contents(v.path("out", "look", f"{name}.svg")))
    found = collections.defaultdict(set)
    for element in svg.iter():
        colour = element.get("stroke")
        if NAMES.get(colour, colour) in expected:
            found[NAMES.get(colour, colour)].add((float(element.get("stroke-width", 1)), element.get("stroke-dasharray") is not None))
    check(f"svg of plot {name}: lines and outlines of boxes with their widths and dashes", found == {colour: {look} for colour, look in expected.items()}, str(dict(found)))
    if name == "outlines":
        width = float(svg.get("viewBox").split()[2])
        check("svg: its unit, in which it holds the widths, is a pixel of the canvas", abs(width - 1400) < 2, f"{width} units")
data = contents(v.path("out", "look", "patterns.svg")).decode()
filled = set(re.findall(r'<path d="[^"]*" fill="url\(#([^)]+)\)"', data))
defined = {identifier: colour for identifier, colour in re.findall(r'<pattern id="([^"]+)".*?stroke="([^"]+)"', data)}
check("svg: fill patterns are drawn as patterns in their colours", len(filled) == 3 and set(defined) == filled and sorted(defined.values()) == sorted(PATTERNS.values()), f"{filled} {defined}")
run = v.plot("look", ".+", "eps")
for name in OUTLINES:
    text = contents(v.path("out", "look", f"{name}.eps"))
    check(f"eps of plot {name}: no box outlined with the width and dashes of the line before it", re.search(rb"\d\s+bl\s", text.split(b"%%EndProlog", 1)[-1]) is None)
# PostScript has no transparency: said once per run
for name, expected in (("fill", 1), ("map", 1), ("opaque", 0)):
    for mode in ("eps", "ps", "png,eps"):
        run = v.plot(f"alpha_{name}", ".+", mode)
        warned = run.warnings("Transparent fills are opaque in the")
        check(f"mode {mode} of plot {name}: {'one warning' if expected else 'no warning'} that transparent fills are opaque", len(warned) == expected and not run.errors(), run.log[-300:])
    check(f"mode pdf of plot {name}: transparent fills are drawn, no warning", not v.plot(f"alpha_{name}", ".+", "pdf").warnings("opaque"))
run = v.plot("alpha_.+", ".+", "eps")
check("eps files of several plots with transparent fills: one warning per run", len(run.warnings("Transparent fills are opaque in the")) == 1, run.log[-600:])

# ---------------------------------------------------------------------------------------------
# folders with characters that mean something in a file format or to ROOT
# ---------------------------------------------------------------------------------------------
for folder in ("a (b", "a) b", "R&D <1>", 'say "x"', "it's 50%"):
    where = v.path("odd", folder)
    for modes in ("pdf,svg,eps,png", "json,xml,root"):
        run = v.plot("look", "^outlines$", modes, env={"SCIROOPLOT_OUTDIR": where})
        check(f"output folder {folder}: no errors in modes {modes}", not run.errors(), " | ".join(run.errors()[:2]))
        for mode in modes.split(","):
            path = os.path.join(where, "look", f"outlines.{mode}")
            written = os.path.isfile(path)
            check(f"output folder {folder}: {mode} file written", written)
            data = contents(path) if written else b""
            if mode == "svg":
                try:
                    title = next((e.text.strip() for e in ElementTree.fromstring(data).iter() if e.tag.endswith("title")), "")
                except ElementTree.ParseError as error:
                    title = f"no xml: {error}"
                check(f"output folder {folder}: svg file readable, its title is the file", title == path, title)
            elif mode == "pdf":
                title = re.search(rb"/Title (\(.*)", data)
                check(f"output folder {folder}: the title of the pdf file ends where it should", title is None or title.group(1).count(b"(") == title.group(1).count(b")") == 1, str(title and title.group(1)))
            elif mode in ("root", "xml", "json"):
                check(f"output folder {folder}: canvas readable from the {mode} file", bool(read_canvas(path)) if written else False)
# (ROOT takes what comes after a # or ? off the path and deletes the file that is left before it writes)
kept = v.path("odd", "run")
with open(kept, "w") as f:
    f.write("data")
for folder in ("run#1", "run?1"):
    for mode in ("root", "xml", "root+", "data"):
        run = v.plot("look", "^outlines$", mode, env={"SCIROOPLOT_OUTDIR": v.path("odd", folder)})
        refused = run.errors("ROOT cannot write its files to a path with # or ?")
        check(f"output folder {folder}: mode {mode} refused, the file named as the part before the {folder[3]} kept", len(refused) == 1 and os.path.isfile(kept) and run.rc != 0, " | ".join(run.errors()[:3]))
    run = v.plot("look", "^outlines$", "pdf,svg,json,png", env={"SCIROOPLOT_OUTDIR": v.path("odd", folder)})
    check(f"output folder {folder}: pdf, svg, json and png files written", not run.errors() and len(os.listdir(v.path("odd", folder, "look"))) == 4, " | ".join(run.errors()[:3]))
# the canvas in a ROOT file is found by the name of the plot, also in a nested group
v.plot("outer/inner", ".+", "root")
f = ROOT.TFile.Open(v.path("out", "outer", "inner", "nested.root"))
check("mode root: TFile::Get finds the canvas by the name of the plot", bool(f.Get("nested")), str([key.GetName() for key in f.GetListOfKeys()]))

# ---------------------------------------------------------------------------------------------
# colour scales as the axis beside them and the map show
# ---------------------------------------------------------------------------------------------
m = Project("scales", bases=("2d",))
flat = ROOT.TH2D("flat", "", 4, 0.0, 4.0, 4, 0.0, 4.0)
cube = ROOT.TH3D("cube", "", 3, 0.0, 3.0, 3, 0.0, 3.0, 3, 0.0, 3.0)
zeros = cube.Clone("zeros")
for i in range(16):
    flat.SetBinContent(i % 4 + 1, i // 4 + 1, i + 1)
for i in range(27):
    cube.SetBinContent(i % 3 + 1, i // 3 % 3 + 1, i // 9 + 1, i + 1)
zeros.SetEntries(1)
m.source("s", {"flat": flat, "cube": cube, "zeros": zeros})
for data, option, levels in (("flat", "COLZ", (0.0, 4.0, 8.0, 12.0, 30.0, 60.0)), ("cube", "BOX2Z", (0.0, 2.0, 4.0, 20.0, 27.0, 60.0)), ("zeros", "BOX2Z", ())):
    plot = S.Plot(data, "scales", "2d")
    plot[1].AddData(data, "s").SetDrawOption(option)
    if levels:
        plot[1].GetData(1).SetContours(levels)
    m.pm.AddPlot(plot)
run = m.plot("scales", ".+", "svg,pdf")
check("colour scales: no errors", not run.errors(), " | ".join(run.errors()[:2]))
for data in ("flat", "cube", "zeros"):
    svg = contents(m.path("out", "scales", f"{data}.svg")).decode()
    height = float(re.search(r'viewBox="0 0 \S+ (\S+)"', svg).group(1))
    boxes = [tuple(float(v) for v in box) for box in re.findall(r'<rect x="(\S+)" y="(\S+)" width="(\S+)" height="(\S+)"', svg)]
    scale = [box for box in boxes if box[0] == max(x for x, *_ in boxes) and box[3] > 0]  # its colours, the rightmost boxes
    check(f"{data}: the colours of the scale lie within the picture", len(scale) > 1 and all(0 <= y and y + h <= height for _, y, _, h in scale), str(scale))
    if data != "flat":
        check(f"{data}: the colour scale has equal steps, as the colours of the boxes", len(scale) > 1 and max(h for *_, h in scale) - min(h for *_, h in scale) <= 1.0, str([h for *_, h in scale]))
    check(f"{data}: no undefined positions in svg and pdf files", "nan" not in svg and b"nan" not in contents(m.path("out", "scales", f"{data}.pdf")))

# ---------------------------------------------------------------------------------------------
# dashed and transparent lines of the bitmaps
# ---------------------------------------------------------------------------------------------
b = Project("bitmap_lines", bases=("1d",))
wave = ROOT.TGraph(300)
for i in range(300):
    wave.SetPoint(i, i * 10.0 / 299, 5 + 3 * np.sin(i / 50))
bars = ROOT.TH1D("bars", "", 25, 0.0, 10.0)
for i in range(1, 26):
    bars.SetBinContent(i, 5 + 3 * np.sin(i / 4))
b.source("s", {"wave": wave, "bars": bars})
DRAWN = {  # what is drawn with a line of a style, a width and an alpha
    "curve": lambda pad, *look: pad.AddData("wave", "s").SetDrawOption(S.line).SetLine(*look),
    "function": lambda pad, *look: pad.AddData("2 + x / 2", S.kUserFunctions).SetLine(*look),
    "steps": lambda pad, *look: pad.AddData("bars", "s").SetDrawOption(S.hist).SetLine(*look),
    "slope": lambda pad, *look: pad.AddLine((1.0, 1.0), (9.0, 8.0)).SetLine(*look),
    "outline": lambda pad, *look: pad.AddText(0.3, 0.7, "      ").SetTextSize(0.2).SetBorder(*look),
}
LOOKS = {"solid": (1, 0.99, 1.0), "dashed": (2, 1.0, 0.5), "dotted": (3, 1.0, 1 / 3), "transparent": (1, 0.3, 0.3), "both": (2, 0.4, 0.2)}  # line style, alpha, share of the ink of the solid line
for what, draw in DRAWN.items():
    for look, (style, alpha, _) in LOOKS.items():
        plot = S.Plot(f"{what}_{look}", "lines", "1d")
        plot[1]["X"].SetRange(0.0, 10.0)
        plot[1]["Y"].SetRange(0.0, 10.0)
        draw(plot[1], style, 4.0, "#ff0000", alpha)
        b.pm.AddPlot(plot)


def ink(path):
    """how much of the picture is painted red: a pixel of pure red counts 1 (sum), and the strongest one"""
    pixels = bitmap(path)
    if pixels is None:
        return 0.0, 0.0
    red, green = ((pixels >> 16) & 0xFF).astype(int), ((pixels >> 8) & 0xFF).astype(int)
    amount = np.where((red - green > 15) & (red > 200), (255 - green) / 255.0, 0.0)
    return float(amount.sum()), float(amount.max())


for mode in ("png", "gif"):  # (jpg blurs the colours)
    run = b.plot("lines", ".+", mode)
    check(f"{mode}: plots with dashed and transparent lines, no errors", not run.errors(), " | ".join(run.errors()[:2]))
    for what in DRAWN:
        total = ink(b.path("out", "lines", f"{what}_solid.{mode}"))[0]
        for look, (_, alpha, share) in LOOKS.items():
            amount, strongest = ink(b.path("out", "lines", f"{what}_{look}.{mode}"))
            got = amount / total if total else 0.0
            check(f"{mode}: {what} with a {look} line: painted as much of it as its dashes and alpha give", total > 100 and abs(got - share) < 0.12 * share + 0.02, f"{got:.3f} of a solid line, expected {share:.3f}")
            check(f"{mode}: {what} with a {look} line: no part of it painted twice", strongest < alpha + 0.12, f"{strongest:.2f}, alpha {alpha}")
finish()

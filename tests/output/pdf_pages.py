"""Mode pdf+ makes one pdf of the selected plots that can be made, a page per plot in the order they were defined, each with a bookmark:
the name of the plot, with the groups below the one all pages share. Plots that cannot be made (missing data, a missing base plot,
failing while painted) are left out, also as the last one; if none can be made no pdf is reported as saved. The file is <group>.pdf next
to the folder of the deepest group all pages are in, <project>.pdf in the output directory if they have none. Every page is the plot as
mode pdf writes it, in the size and orientation of that file, also beside plots of other sizes. Mode pdf+ is no mode to give together with others.
Checked in the pdf file itself: the pages, their bookmarks and their drawing commands.
Covers: pages of different canvas sizes, a single page, plots of several groups, the name and place of the file."""

import os
import re

from srptest import DATA_KINDS, Project, S, add_data, base_of, check, data_name, finish

p = Project("pdf_pages")
p.inputs()
KINDS = tuple(kind for kind in DATA_KINDS if not kind.startswith("func"))[:12]


def add(name, group, kind="hist"):
    plot = S.Plot(name, group, base_of(kind))
    add_data(plot[1], kind)
    p.pm.AddPlot(plot)


for i, kind in enumerate(KINDS):  # the base plots 1d and 2d have canvases of different widths
    add(f"kind{i:02d}", "kinds", kind)
for i in range(3):
    add(f"page{i}", "book")
plot = S.Plot("lastMissing", "book", "1d")
plot[1].AddData("no_such_data", "inputs")
p.pm.AddPlot(plot)
plot = S.Plot("lastNoBase", "book", "no_such_base")
add_data(plot[1], "hist")
p.pm.AddPlot(plot)
for name, group in (("lastPaintFails", "book"), ("alone", "failing")):  # a 2d histogram divided by a 1d one fails while it is painted
    plot = S.Plot(name, group, "2d")
    plot[1].AddRatio(S.Data(data_name("hist2d"), "inputs"), S.Data(data_name("hist"), "inputs"))
    p.pm.AddPlot(plot)
SHAPES = ((1000, 500), (400, 1000), (700, 700), (300, 1200), (1200, 300), (2000, 1000))  # wide and tall canvases, the first one wide
for i, (width, height) in enumerate(SHAPES):
    plot = S.Plot(f"shape{i}", "shapes", "1d")
    plot.SetDimensions(width, height)
    add_data(plot[1], "hist")
    p.pm.AddPlot(plot)
# groups of the pages -> file and bookmarks
GROUPS = {
    "deep": (["docs/rot", "docs/rot", "docs/rot"], "docs/rot.pdf", ["deep0", "deep1", "deep2"]),
    "common": (["docs/a", "docs/b/c"], "docs.pdf", ["a/common0", "b/c/common1"]),
    "nested": (["docs/x", "docs/x/y"], "docs/x.pdf", ["nested0", "y/nested1"]),
    "none": (["first", "second"], "pdf_pages.pdf", ["first/none0", "second/none1"]),
    "single": (["solo"], "solo.pdf", ["single0"]),
}
for scenario, (groups, _, _) in GROUPS.items():
    for i, group in enumerate(groups):
        add(f"{scenario}{i}", group)


def pages_of(path):
    """the content streams of the pages of a pdf written by ROOT (their compressed bytes), in page order"""
    with open(path, "rb") as file:
        data = file.read()
    contents = [int(n) for n in re.findall(rb"/Type /Page\s.*?/Contents (\d+) 0 R", data, re.S)]
    return [re.search(rb"\n%d 0 obj.*?stream\r?\n(.*?)endstream" % n, data, re.S).group(1) for n in contents]


def boxes_of(path):
    """the parts of the pages shown and their rotation, in page order"""
    with open(path, "rb") as file:
        return re.findall(rb"/CropBox \[([^]]*)\]\s*/Rotate (\d+)", file.read())


def pdfs():
    """every pdf written, by path relative to the output directory: (the bookmarks of its pages, the pages)"""
    found = {}
    for folder, _, names in os.walk(p.path("out")):
        for name in names:
            if name.endswith(".pdf"):
                path = os.path.join(folder, name)
                with open(path, "rb") as file:
                    titles = [t.decode() for t in re.findall(rb"/Title \(([^)]*)\)", file.read())]
                found[os.path.relpath(path, p.path("out"))] = ([t for t in titles if t not in (path, "", "Contents")], pages_of(path))  # (without the title of the file and of the list of bookmarks)
    return found


# the single pdfs of the same plots, each page of the book next to it
run = p.plot("kinds", "kind.*", "pdf")
single = {name: pages_of(p.path("out", "kinds", f"{name}.pdf")) for name in (f"kind{i:02d}" for i in range(len(KINDS)))}
run = p.plot("kinds", "kind.*", "pdf+")
written = pdfs()
titles, pages = written.get("kinds.pdf", ([], []))
names = [f"kind{i:02d}" for i in range(len(KINDS))]
check("plots of every base plot: one pdf, a page per plot with its name as bookmark, in the order defined", list(written) == ["kinds.pdf"] and titles == names and len(pages) == len(names) and not run.errors(), f"{ {k: v[0] for k, v in written.items()} }, {run.errors()[:2]}")
differing = [name for name, page in zip(names, pages) if single[name] != [page]]
check("every page is the plot as mode pdf writes it", len(pages) == len(names) and not differing, f"{differing}")
check("the pdf is reported with its pages, the plots as created", f"Saved {len(names)} plots to kinds.pdf." in run.log and run.log.count("Created plot") == len(names), run.log[-300:])

run = p.plot("shapes", "shape.*", "pdf")
files = [p.path("out", "shapes", f"shape{i}.pdf") for i in range(len(SHAPES))]
alone = [(pages_of(path), boxes_of(path)) for path in files]
run = p.plot("shapes", "shape.*", "pdf+")
together = (pages_of(p.path("out", "shapes.pdf")), boxes_of(p.path("out", "shapes.pdf")))
for i, (width, height) in enumerate(SHAPES):
    page, box = alone[i]
    check(f"a plot of {width} x {height} pixels beside plots of other sizes: its page has the size and orientation of its own pdf file", together[1][i : i + 1] == box, f"{together[1][i : i + 1]}, {box}")
    check(f"a plot of {width} x {height} pixels beside plots of other sizes: its page is drawn as in its own pdf file", together[0][i : i + 1] == page)

for what, pattern in (("three plots", "page.*"), ("the last one misses its data", "(page.*|lastMissing)"), ("the last one misses its base plot", "(page.*|lastNoBase)"), ("the last one fails while painted", "(page.*|lastPaintFails)")):
    run = p.plot("book", pattern, "pdf+")
    titles, pages = pdfs().get("book.pdf", ([], []))
    check(f"pdf+, {what}: the three pages that can be made, the file closed", titles == ["page0", "page1", "page2"] and len(pages) == 3 and "Saved 3 plots to" in run.log, f"{titles}, {len(pages)} pages, {run.errors()[:2]}")
run = p.plot("failing", "alone", "pdf+")
check("a single plot that fails while painted: no pdf reported as saved", "Saved " not in run.log and all(not pages for _, pages in pdfs().values()), f"{sorted(pdfs())}")
for mode in ("pdf,pdf+", "pdf+,png", "pdf++", "pdf+2", "PDF+"):
    run = p.plot("book", "page.*", mode)
    check(f"{mode!r} refused: an error, no pdf", not pdfs() and any("Invalid plot mode" in line for line in run.lines("ERR")), f"{sorted(pdfs())}, {run.lines('ERR')[:1]}")

# the name and place of the pdf, the bookmarks below the common group
for scenario, (groups, path, bookmarks) in GROUPS.items():
    run = p.plot(".+", f"{scenario}[0-9]", "pdf+")
    written = pdfs()
    titles = written[path][0] if written.get(path) else []
    check(f"pages of groups {', '.join(groups)}: {path} with the bookmarks {', '.join(bookmarks)}", list(written) == [path] and titles == bookmarks and not run.errors(), f"{ {k: v[0] for k, v in written.items()} }, {run.errors()[:1]}")
finish()

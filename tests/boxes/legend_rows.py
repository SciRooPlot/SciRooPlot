"""A legend can hold the rows of data drawn in other pads (LegendBox::AddDataEntry(pad, data)): such a row is the row the data has in a
legend of its own pad (its label with the placeholders of that data replaced, its symbol as the data is drawn), or carries its own label;
a row of data or a pad that does not exist is warned about and left out, data of the legend's own pad that has its own row there as well
keeps both rows, with a warning. A legend in a cell without frame (an empty cell of a layout)
takes such rows as well. A histogram without entries drawn as a graph (nothing is painted) keeps its row, also with an error bar symbol
set for the legend where the alias ends the bars in caps or arrows.
A title that is the name of a placement is kept, with a warning naming the call meant.
Cases: every data kind in the panel of a two-panel layout, its row in a legend of the other panel and in an empty strip above both.
Reference: the legend of the data's own pad.
Covers: the legend rows for data of other pads of the multi-panel features, and the named cases.
"""

from srptest import DATA_KINDS, Project, S, add_data, captured, cases, check, data_name, describe, finish, source_of

todo = cases({"kind": [k for k, (dim, _, props) in DATA_KINDS.items() if dim < 3 and "polar" not in props], "host": ["panel", "strip"]}, always=lambda c: True)

p = Project("legend_rows", bases=("1d_2x1_gap", "2d_2x1_gap"))
p.inputs()
LABEL = "<name> row"
for i, case in enumerate(todo):
    kind = case["kind"]
    flat = "1d" if DATA_KINDS[kind][0] == 1 else "2d"
    if case["host"] == "strip":
        plot = S.Plot(f"r{i}", S.PanelLayout([[S.Empty(1, 0.3).Span(2)], [S.Panel(), S.Panel()]]))
        plot.SetGroup("rows")
        host, own, other = 1, 3, 2
    else:
        plot = S.Plot(f"r{i}", "rows", f"{flat}_2x1_gap")
        host, own, other = 1, 2, 2
    add_data(plot[own], kind).SetLegendLabel(LABEL)
    if host != own and case["host"] == "panel":
        add_data(plot[host], kind)
    if case["host"] == "strip":
        add_data(plot[other], kind)
    plot[own].AddLegend(0.1, 0.9).SetPadCoordinates()  # the reference: the row in a legend of the data's pad
    legend = plot[host].AddLegend(0.1, 0.9).SetPadCoordinates()
    legend.AddDataEntry(own, 1)
    legend.AddDataEntry(own, 1).SetLabel("own label")
    p.pm.AddPlot(plot)

plot = S.Plot("missing", "named", "1d_2x1_gap")
plot[1].AddData("hist", "inputs")
plot[2].AddData("hist", "inputs")
legend = plot[1].AddLegend()
legend.AddDataEntry(2, 5)
legend.AddDataEntry(9, 1)
p.pm.AddPlot(plot)
plot = S.Plot("own_row_twice", "named", "1d_2x1_gap")
plot[2].AddData("hist", "inputs")
plot[1].AddData("hist", "inputs", "one")
plot[1].AddData("hist", "inputs", "two")
plot[1].AddLegend().AddDataEntry(1, 2)
p.pm.AddPlot(plot)

run = p.plot()
check("the plots are made without errors", not run.errors(), " | ".join(run.errors()[:3]))


def rows(padObj):
    legend = next((o for o in padObj.GetListOfPrimitives() if o.InheritsFrom("TLegend")), None) if padObj else None
    found = []
    for e in legend.GetListOfPrimitives() if legend else []:
        found.append((e.GetLabel(), e.GetOption(), e.GetMarkerStyle(), e.GetMarkerColor(), e.GetLineColor(), e.GetLineStyle(), e.GetLineWidth(), e.GetFillColor(), e.GetFillStyle()))
    return found


for i, case in enumerate(todo):
    what = describe(case)
    own = 3 if case["host"] == "strip" else 2
    reference = rows(run.pad(f"r{i}", "rows", own))
    found = rows(run.pad(f"r{i}", "rows", 1))
    if len(reference) != 1:
        check(f"{what}: the data has a row in its own pad", False, f"{reference}")
        continue
    want = reference[0]
    check(f"{what}: the row is the one of the data's own pad", found[:1] == [want], f"{found[:1]} instead of {want}")
    check(f"{what}: a row with its own label, the symbol of the data", found[1:] == [("own label", *want[1:])], f"{found[1:]} instead of {('own label', *want[1:])}")
    check(f"{what}: the label's placeholders are those of the data", want[0] == f"{data_name(case['kind'])} row", f"{want[0]!r}")

legendRows = rows(run.pad("missing", "named", 1))
messages = run.messages("missing", "named")
check("rows of data or pads that do not exist are left out", not legendRows, f"{legendRows}")
check("rows of data or pads that do not exist are warned about", any("data 5" in m and "pad 2" in m for m in messages) and any("pad 9" in m for m in messages), " | ".join(messages))
labels = [row[0] for row in rows(run.pad("own_row_twice", "named", 1))]
messages = run.messages("own_row_twice", "named")
check("data of the legend's own pad added with AddDataEntry keeps both rows", labels == ["one", "two", "two"], f"{labels}")
check("data of the legend's own pad added with AddDataEntry is hinted at", sum("data 2 has two rows" in m for m in messages) == 1, " | ".join(messages))
# an empty legend or text: a hint naming the pad; a row of data that is not there: warned naming the pad, rows of both kinds alike
e = Project("empty_boxes", bases=("1d_2x1_gap",))
e.inputs()
plot = S.Plot("empty", "boxes", "1d_2x1_gap")
add_data(plot[1], "hist").SetLegendLabel("data")
add_data(plot[2], "hist")
plot[2].AddLegend()
plot[2].AddText(0.5, 0.5, "")
plot[1].AddLegend().AddEntry("row a").SetRefData(5)
plot[1](1).GetLegendEntry().AddSymbolOf(7)
e.pm.AddPlot(plot)
emptyRun = e.plot("boxes")
said = emptyRun.messages("empty", "boxes")
check("an empty legend: a hint naming the plot and the pad", any("Plot empty from group boxes: Legend 1 of pad 2 is empty: it is not drawn." in m for m in emptyRun.hints()), " | ".join(said))
check("an empty text: a hint naming the plot and the pad", any("Plot empty from group boxes: Text 1 of pad 2 is empty: it is not drawn." in m for m in emptyRun.hints()), " | ".join(said))
check("rows referring to data that is not there: both warned as legend rows of their plot", sum("Plot empty from group boxes: Legend row '" in m and "there is no data" in m for m in said) == 2, " | ".join(said))
# a histogram without entries drawn as a graph paints nothing but keeps its row: an error bar set as its symbol, plain (no caps or arrows)
u = Project("unpainted_rows", bases=("1d",))
u.inputs(("normal", "empty"))
UNPAINTED = ("bars", "points_arrows", "points_endcaps")
for alias in UNPAINTED:
    plot = S.Plot(f"empty_{alias}", "unpainted", "1d")
    add_data(plot[1], "hist").SetLegendLabel("filled")
    add_data(plot[1], "hist", source_of("empty"), "empty").SetLegendLabel("empty").SetDrawOption(getattr(S, alias))
    plot[1].AddLegend().SetDefaultSymbolElements("EP")
    u.pm.AddPlot(plot)
unpaintedRun = u.plot("unpainted")
check("legend rows of histograms without entries drawn as graphs: the plots are made without errors", not unpaintedRun.errors(), " | ".join(unpaintedRun.errors()[:3]))
for alias in UNPAINTED:
    found = [(row[0], row[1].lower()) for row in rows(unpaintedRun.pad(f"empty_{alias}", "unpainted", 1))]
    check(f"a histogram without entries drawn as {alias}: its row shows the symbol set for the legend", found == [("filled", "ep"), ("empty", "ep")], f"{found}")
# the line of a graph hatched on its other side (a negative line width) is drawn: its row shows it
h = Project("hatched_rows", bases=("1d",))
h.inputs()
plot = S.Plot("hatched", "rows", "1d")
for width in (803, -1204, 0):
    add_data(plot[1], "graph").SetLegendLabel(f"width {width}").SetDrawOption(S.line).SetLineWidth(width)
plot[1].AddLegend()
h.pm.AddPlot(plot)
found = [(row[0], row[1].lower()) for row in rows(h.plot("rows").pad("hatched", "rows", 1))]
check("the rows of graphs with a hatched side show their line, on either side", found == [("width 803", "l"), ("width -1204", "l"), ("width 0", "")], f"{found}")

# a line break in a legend label, a row of its own or the title: the lines on top of each other, in rows high enough for them
broken = Project("line_breaks", bases=("1d",))
broken.inputs(("normal",))
for name, label, row, title in (("plain", "first second", "third fourth", "head line"), ("broken", "first\nsecond", "third\nfourth\nfifth", "head\nline"), ("columns", "first\nsecond", "third", None)):
    plot = S.Plot(name, "breaks", "1d")
    add_data(plot[1], "hist").SetLegendLabel(label)
    legend = plot[1].AddLegend(S.top_left, title) if title else plot[1].AddLegend(S.top_left).SetNumColumns(2)
    legend.AddEntry(row)
    broken.pm.AddPlot(plot)
breaks = broken.plot("breaks")
found = {name: next((o for o in breaks.pad(name, "breaks").GetListOfPrimitives() if o.InheritsFrom("TLegend")), None) for name in ("plain", "broken", "columns")}
labels = {name: [str(entry.GetLabel()) for entry in legend.GetListOfPrimitives()] for name, legend in found.items()}
check("line breaks in a legend stack its lines", sorted(labels["broken"]) == sorted(["#splitline{first}{second}", "#splitline{third}{#splitline{fourth}{fifth}}", "#splitline{head}{line}"]), f"{labels['broken']}")
check("line breaks in a legend with columns stack its lines", sorted(labels["columns"]) == ["#splitline{first}{second}", "third"], f"{labels['columns']}")
sizes = {name: (legend.GetX2NDC() - legend.GetX1NDC(), legend.GetY2NDC() - legend.GetY1NDC()) for name, legend in found.items()}
check("a legend with line breaks is higher and narrower than one without", sizes["broken"][1] > 1.8 * sizes["plain"][1] and sizes["broken"][0] < sizes["plain"][0], f"width, height {sizes['broken']}, without {sizes['plain']}")
said = {title: captured(lambda title=title: S.Plot("titles", "named", "1d")[1].AddLegend(title))[1] for title in ("top_right", "best_corner", "top right", "header")}
warned = {title: f"write AddLegend({title}), without quotes" in text for title, text in said.items()}
check("a legend title that is the name of a placement: a warning naming the call", warned == {"top_right": True, "best_corner": True, "top right": False, "header": False}, said)
finish()

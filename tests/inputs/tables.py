"""Table files (.csv, .tsv, .dat, .txt, .tab; the data name is the file name without its ending) give the values written in them: the delimiter
is the one of , ; tab | space that splits every line into as many fields as the header (in quotes it does not count); quoted column names, values of any length,
a byte order mark (also on a comment line), comment lines starting with # anywhere (a # within a value is kept; with comment lines among the
rows, where ROOT would cut the value there, it is reported), blank lines, Windows line ends, spaces around the
line or beside the delimiters (1, 2.5) and a missing last line end are read as intended. A column is numeric when all its values are numbers: integers stay integers
(exact also beyond 32 bits, bins of whole-number width), a decimal point anywhere (also only in a late row), exponents, inf, nan and
integers beyond 64 bits make it floating point, an empty cell of a numeric column is nan (also the first and the last cell of a line, in
tab-separated tables too); a header starting or ending with a delimiter (a tab as well) names a column without name; a column with text is text (usable in filters). Column names that are no C++
identifiers can be requested as they are. A table that cannot be read is reported with the reason, and only its plots are lost: lines
with another number of fields, no data, a number beyond the range of floating point numbers; a cell of spaces in a tab-separated column of numbers and spaces beyond the tab that starts or ends a line with an empty cell (ROOT reads them as a value), decimal commas, a cell that is no number in a column of numbers (the column is text) and a comment after a number in the first row (the column is text, since # starts a comment only on a line of its own) are warned about. A program that set a locale with a decimal comma reads
tables and writes numbers into its plots as any other, and keeps its locale.
Covers: decimals after integer rows, inf and a BOM in CSV files, the type inference of CSV columns,
a cell ROOT would read up to its first character that belongs to no number, a number too large or too close to zero for a floating point number reported as such, a bad CSV value (only its plot lost), the ROOT error for a graph of points with x values that
are not finite. Columns aligned with several spaces or tabs are read as if one space was between the values; the names of the columns may
stand in a comment line right above rows of numbers.
"""

import math
import os

import numpy as np
from srptest import ROOT, Project, S, check, drawn_diff, finish, left_out, python

p = Project("tables")
NAN = float("nan")


def table(file_name, text, raw=b""):
    with open(p.path(file_name), "wb") as f:
        f.write(raw + text.encode())
    name = file_name.rsplit(".", 1)[0]
    p.pm.AddDataSource(name, p.path(file_name))
    return name


late = "".join(f"{i},{i}\n" for i in range(200))
manyComments = "a,b\n" + "".join(f"{i},{2 * i}\n" for i in range(150)) + "# a comment after the first lines\n150,300\n"
TABLES = {  # file: (content, raw prefix, {column: values})
    "comma.csv": ("a,b\n1,2.5\n2,3.5\n-3,+4.5\n", b"", {"a": [1, 2, -3], "b": [2.5, 3.5, 4.5]}),
    "semicolon.csv": ("a;b\n1;2.5\n2;3.5\n", b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    "tabs.tsv": ("a\tb\n1\t2.5\n2\t3.5\n", b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    "pipes.txt": ("a|b\n1|2.5\n2|3.5\n", b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    "spaces.dat": ("a b\n1 2.5\n2 3.5\n", b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    "tabbed.tab": ("a\tb\n1\t2.5\n2\t3.5\n", b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    "aligned_equally.txt": ("a  b\n1  2.5\n2  3.5\n", b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    # aligned with several spaces or tabs, the header too or not, from the first line on or only after many, with comments between
    "aligned.txt": ("a    b\n10   2\n3    4.5\n", b"", {"a": [10, 3], "b": [2, 4.5]}),
    "aligned_rows.txt": ("a b\n  10  2\n   3 4\n", b"", {"a": [10, 3], "b": [2, 4]}),
    "aligned_late.dat": ("a b\n" + "".join(f"{i} {i}\n" for i in range(150)) + "# later\n1.5   7\r\n", b"", {"a": [*range(150), 1.5], "b": [*range(150), 7]}),
    "aligned_tabs.txt": ("a\t\tb\n1000\t2.5\n3 \t 4\n", b"\xef\xbb\xbf", {"a": [1000, 3], "b": [2.5, 4]}),
    "aligned_comment.txt": ("#  a    b\n  10    2\n   3  4.5\n", b"", {"a": [10, 3], "b": [2, 4.5]}),
    "aligned_quoted.txt": ('a   b  c\n1  2.5 "x  y"\n20  3 z\n', b"", {"a": [1, 20], "b": [2.5, 3]}),
    "quoted.csv": ('"a","b"\n1,2.5\n2,3.5\n', b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    "quoted_numbers.csv": ('"a","b"\n"1","2"\n"2.5","3"\n', b"", {"a": [1, 2.5], "b": [2, 3]}),
    "quoted_delimiter.csv": ('a,b,c\n1,2.5,"x, y"\n2,3.5,z\n', b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    "long_value.csv": (f"a,b,c\n1,2.5,{'1' * 100000}x\n2,3.5,y\n", b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    "bom.csv": ("a,b\n1,2\n2,3.5\n", b"\xef\xbb\xbf", {"a": [1, 2], "b": [2.0, 3.5]}),
    "bom_comment.csv": ("# a comment\na,b\n1,2\n2,3.5\n", b"\xef\xbb\xbf", {"a": [1, 2], "b": [2.0, 3.5]}),
    "bom_quoted.csv": ('"a","b"\n1,2\n2,3\n', b"\xef\xbb\xbf", {"a": [1, 2], "b": [2, 3]}),
    "bom_semicolon.csv": ("a;b\n1;2\n2;3.5\n", b"\xef\xbb\xbf", {"a": [1, 2], "b": [2.0, 3.5]}),
    "comments.csv": ("# first\na,b\n# between\n1,2\n\n2,3\n# last\n", b"", {"a": [1, 2], "b": [2, 3]}),
    "late_comment.csv": (manyComments, b"", {"a": list(range(151)), "b": [2 * i for i in range(151)]}),
    "crlf.csv": ("a,b\r\n1,2.5\r\n2,3.5\r\n", b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    "trimmed.csv": ("  a,b  \n  1,2.5\n2,3.5  \n", b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    "no_last_newline.csv": ("a,b\n1,2.5\n2,3.5", b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    "late_decimal.csv": ("a,b\n" + late + "200.5,7\n", b"", {"a": [*range(200), 200.5], "b": [*range(200), 7]}),
    "exponent.csv": ("a,b\n1e-3,1\n2E-3,2\n5e+2,3\n", b"", {"a": [1e-3, 2e-3, 500.0], "b": [1, 2, 3]}),
    "not_finite.csv": ("a,b\ninf,1\n0.5,2\nnan,3\n-inf,4\n", b"", {"a": [math.inf, 0.5, NAN, -math.inf], "b": [1, 2, 3, 4]}),
    "empty_cell.csv": ("a,b\n1,2\n,3\n3,4\n", b"", {"a": [1.0, NAN, 3.0], "b": [2, 3, 4]}),
    "empty_first.csv": ("a,b\n,1\n0.5,2\n1.5,3\n", b"", {"a": [NAN, 0.5, 1.5], "b": [1, 2, 3]}),
    "graph_not_finite.csv": ("a,b\n1,2\ninf,3\n3,nan\n4,5\n", b"", {"a": [1, 4], "b": [2, 5]}),
    "large.csv": ("a,b\n4294967297,1\n-9007199254740991,2\n", b"", {"a": [4294967297, -9007199254740991], "b": [1, 2]}),
    # integers beyond 64 bits are floating point, wherever they come in the column
    "beyond_integer.csv": ("a,b\n12345678901234567890,1\n2,2\n", b"", {"a": [12345678901234567890.0, 2.0], "b": [1, 2]}),
    "beyond_integer_late.csv": ("a,b\n2,1\n-12345678901234567890,2\n", b"", {"a": [2.0, -12345678901234567890.0], "b": [1, 2]}),
    # tab-separated: a tab at the end of a line delimits an empty first or last cell where the rows have the fields of the header only
    # with it (also with Windows line ends); else it is a blank as before
    "tabs_empty_first.tsv": ("a\tb\n1\t2\n\t3\n3\t4\n", b"", {"a": [1.0, NAN, 3.0], "b": [2, 3, 4]}),
    "tabs_empty_last.tsv": ("b\ta\n1\t2\n3\t\n5\t6\n", b"", {"a": [2.0, NAN, 6.0], "b": [1, 3, 5]}),
    "tabs_empty_last_crlf.tsv": ("b\ta\r\n1\t2\r\n3\t\r\n5\t6\r\n", b"", {"a": [2.0, NAN, 6.0], "b": [1, 3, 5]}),
    "tabs_empty_ends.tsv": ("a\tb\tc\n\t1\t\n3\t2\t7\n\t3\t\n", b"", {"a": [NAN, 3.0, NAN], "b": [1, 2, 3]}),
    "tabs_after_rows.tsv": ("a\tb\n1\t2.5\t\n2\t3.5\t\n", b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    # a header starting or ending with a delimiter: a column without name beside the named ones
    "tabs_nameless_first.tsv": ("\ta\tb\n0\t1\t2.5\n1\t2\t3.5\n", b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    "tabs_nameless_last.tsv": ("a\tb\t\n1\t2.5\tx\n2\t3.5\ty\n", b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    "nameless_first.csv": (",a,b\n0,1,2.5\n1,2,3.5\n", b"", {"a": [1, 2], "b": [2.5, 3.5]}),
    # the names in a comment line right above rows of numbers only (the last one of several, with any gaps between the names)
    "comment_names_spaces.txt": ("# made by hand\n#  a   b\n1 2.5\n3 4\n", b"", {"a": [1, 3], "b": [2.5, 4]}),
    "comment_names_commas.csv": ("#a, b\n1,2\n0.5,4\n# done\n3,1e3\n", b"", {"a": [1, 0.5, 3], "b": [2, 4, 1000]}),
    "comment_names_tabs.tsv": ("\n# a b\n\n1\t2.5\n3\t4\n", b"\xef\xbb\xbf", {"a": [1, 3], "b": [2.5, 4]}),
    "comment_names_title.txt": ("# measured by hand\n# a b\n1 2.5\n3 4\n", b"", {"a": [1, 3], "b": [2.5, 4]}),
    "comment_above_header.csv": ("# x,y\na,b\n1,2\n", b"", {"a": [1], "b": [2]}),
    "names.csv": ("pT [GeV],y-value\n1.5,2\n2.5,3\n", b"", {"pT [GeV]": [1.5, 2.5], "y-value": [2, 3]}),
}
TABLES["comment_units.txt"] = ("# a b\n# GeV mb\n1 2.5\n3 4\n", b"", {"a": [1, 3], "b": [2.5, 4]})  # units below the names: warned about
# blanks beside the delimiters are no part of the names and values
for name, text in {
    "blank_after": "a, b\n1, 2.5\n3, 4\n",
    "blanks_around": "a , b\n1 , 2.5\n3 , 4\n",
    "blank_before": "a ;b\n1 ;2.5\n3 ;4\n",
    "blanks_aligned": "a   ,    b\n1   ,  2.5\n3   ,    4\n",
    "blanks_quoted": '"a", "b"\r\n1, 2.5\r\n3, 4\r\n',
    "blanks_comment": "# a, b\n1, 2.5\n3, 4\n",
}.items():
    TABLES[f"{name}.csv"] = (text, b"", {"a": [1, 3], "b": [2.5, 4]})
TABLES["blanks_tabs.tsv"] = ("a \t b\n1\t 2.5\n3 \t4\n", b"", {"a": [1, 3], "b": [2.5, 4]})
TABLES["blanks_tabs_empty.tsv"] = ("a\tb\tc\n1\t 2.5\t\n\t3\t7\n5\t4\t\n", b"", {"a": [1.0, NAN, 5.0], "b": [2.5, 3, 4]})
TABLES["blanks_late.csv"] = ("a,b\n" + "".join(f"{i},{i}\n" for i in range(200)) + "200, 2.5\n", b"", {"a": list(range(201)), "b": [*range(200), 2.5]})
TABLES["blank_cell_late.csv"] = ("b,a\n" + "".join(f"{i},{i}\n" for i in range(200)) + "1.5,\n2.5,  \n", b"", {"a": [*range(200), math.nan, math.nan], "b": [*range(200), 1.5, 2.5]})
for file_name, (text, raw, _) in TABLES.items():
    table(file_name, text, raw)
TEXT = {  # file: (content, filter on its text column, the values of column a it keeps)
    "text.csv": ("a,c\n1,ab\n2,cd\n3,ab\n", 'c == "ab"', [1, 3]),
    "text_exponent.csv": ("a,c\n1,1e-3\n2,abc\n3,1e-3\n", 'c == "1e-3"', [1, 3]),
    "quoted_text.csv": ('a,c\n1,"x, y"\n2,z\n', 'c == "x, y"', [1]),
    "blank_text.csv": ("a,c\n1,ab\n2,  \n3,ab\n", 'c == "ab"', [1, 3]),  # a cell of spaces in a column of text
    "blanks_text.csv": ('a, c\n1, New York\n2, "x, y"\n3, z\n', 'c == "New York"', [1]),
    "hash_text.csv": ("# runs\na,c\n1,run#3\n2,B\n3,run#3\n", 'c == "run#3"', [1, 3]),
    "text_beyond_integer.csv": ("a,c\n1,12345678901234567890\n2,abc\n3,abc\n", 'c == "abc"', [2, 3]),
}
for file_name, (text, _, _) in TEXT.items():
    table(file_name, text)
ints = "n\n" + "".join(f"{i % 7}\n" for i in range(50))
table("ints.csv", ints)
FAILING = {  # file: (content, the error, it is a warning)
    "ragged.csv": ("a,b\n1,2\n3,4,5\n", "the header has 2 fields separated by ',', but line 3 has 3", False),
    "ragged_late.csv": ("a,b\n" + "".join(f"{i},{i}\n" for i in range(150)) + "1,2,3\n", "the header has 2 fields separated by ',', but line 152 has 3", False),
    "aligned_ragged.txt": ("a    b\n10   2\n3    4   5\n", "the header has 2 fields separated by space, but line 3 has 3", False),
    "aligned_ragged_late.txt": ("a    b\n" + "1  2\n" * 150 + "3    4   5\n", "the header has 2 fields separated by space, but line 152 has 3", False),
    "comments_only.csv": ("# nothing\n\n", "does not contain any data", False),
    "hash_among_comments.csv": ("a,c\n1,x#1\n# between\n2,y\n", "line 2 contains a '#', which starts a comment in a table with comment lines among its rows (line 3)", False),
    "comment_after_value.csv": ("# runs\na,b\n1 # first,2\n2,3\n", "line 3 has a comment after a number ('1 # first'): column a is read as text", True),
    # a cell that is no number in a column of numbers: ROOT would read "99,5" as 99 and "2024-05-03" as 2024
    "bad_value.csv": ("a,b\n1,2\n2,3\nx,4\n", "'x' in column a (line 4) is not a number: the column is read as text", True),
    "late_decimal_comma.csv": ("a;b\n100;1\n99,5;2\n", "'99,5' in column a (line 3) is not a number: the column is read as text; use decimal points", True),
    "thousands.csv": ('a,b\n950,1\n"1,200",2\n', "'1,200' in column a (line 3) is not a number", True),
    "unit_in_cell.csv": ("a,b\n1.5,1\n900mV,2\n", "'900mV' in column a (line 3) is not a number", True),
    "date_late.csv": ("a,b\n2024,1\n2024-05-03,2\n", "'2024-05-03' in column a (line 3) is not a number", True),
    "two_points.csv": ("a,b\n1.5,1\n12.345.678,2\n", "'12.345.678' in column a (line 3) is not a number", True),
    "no_boolean.csv": ("a,b\ntrue,1\nmaybe,2\n", "'maybe' in column a (line 3) is not true or false", True),
    "huge_value.csv": ("a,b\n1,2.5\n2,1e400\n", "contains a number beyond the range of floating point numbers", False),
    "tiny_value.csv": ("a,b\n1,2.5\n2,1e-320\n", "contains a number beyond the range of floating point numbers", False),
    "tabs_space_first.tsv": ("a\tb\n1\t2\n \t3\n3\t4\n", "has spaces before the tab starting line 3, which are not read as an empty cell", True),
    "tabs_space_last.tsv": ("b\ta\n1\t2\n3\t \n5\t6\n", "has spaces after the tab ending line 3, which are not read as an empty cell", True),
    "tabs_space_cell.tsv": ("b\ta\tc\n1\t2\t3\n3\t \t4\n5\t6\t5\n", "has a cell of spaces in column a (line 3), which is not read as an empty cell", True),
    "no_header.txt": ("# measured by hand\n1 2.5\n3 4\n", "has no header: its first row (line 2) is taken for the names of the columns", True),
    "same_names.csv": ("b,a,c,a\n1,2,3,4\n5,6,7,8\n", "has more than one column named a: the first of them is read; give the others another name", True),
    "decimal_comma.csv": ("a;b\n1,5;2,5\n", "seems to use decimal commas (e.g. '1,5')", True),  # the values are text, the plot of them lost
}
for file_name, (text, _, _) in FAILING.items():
    table(file_name, text)

expected = {}  # plot: (what, points)
# values that are not finite are coded as finite ones (a graph does not draw points that are not finite)
CODE = "std::isnan({0}) ? -100. : std::isinf({0}) ? ({0} > 0 ? 100. : -200.) : {0}"


def coded(v):
    return -100.0 if math.isnan(v) else (100.0 if v > 0 else -200.0) if math.isinf(v) else v


for file_name, (_, _, columns) in TABLES.items():
    name = file_name.rsplit(".", 1)[0]
    a, b = list(columns)
    plot = S.Plot(name, "tables", "1d")
    data = plot[1].AddData(name, name)
    if not all(math.isfinite(v) for v in columns[a] + columns[b]) and name != "graph_not_finite":
        data.Define("coded", CODE.format(a)).Scatter("coded", b)
        columns = {a: [coded(v) for v in columns[a]], b: columns[b]}
    else:
        data.Scatter(a, b)
    p.pm.AddPlot(plot)
    expected[name] = (file_name, {"x": columns[a], "y": columns[b]})
for file_name, (_, flt, kept) in TEXT.items():
    name = file_name.rsplit(".", 1)[0]
    plot = S.Plot(name, "tables", "1d")
    plot[1].AddData(name, name).Filter(flt).Scatter("a", "a")
    p.pm.AddPlot(plot)
    expected[name] = (f"{file_name}: a text column in a filter", {"x": kept, "y": kept})
plot = S.Plot("ints", "tables", "1d")
plot[1].AddData("ints", "ints").Project1D("n").SetShowStats("uo")
p.pm.AddPlot(plot)
plot = S.Plot("names", "names", "1d")
plot[1].AddData("names", "names").Project1D(("pT [GeV]", 2, [1.0, 3.0]), "y-value")
p.pm.AddPlot(plot)
plot = S.Plot("quotes", "quotes", "1d")
plot[1].AddData("hash_text", "hash_text").Filter("c == 'run#3'").Scatter("a", "a")
p.pm.AddPlot(plot)
plot = S.Plot("characters", "quotes", "1d")
plot[1].AddData("hash_text", "hash_text").Filter("a == 'x' || a == 'y'").Scatter("a", "a")
p.pm.AddPlot(plot)
for file_name in FAILING:
    name = file_name.rsplit(".", 1)[0]
    plot = S.Plot(name, "failing", "1d")
    plot[1].AddData(name, name).Project1D(("a", 10, [0.0, 10.0]))
    if name == "bad_value":
        plot[1].AddData(name, name).Project1D(("b", 10, [0.0, 10.0]))
    p.pm.AddPlot(plot)
for i, expression in enumerate(("a/b", "double(a)/b", "1.*a/b")):
    plot = S.Plot(f"whole{i}", "whole", "1d")
    plot[1].AddData("comments", "comments").Scatter("a", expression)
    p.pm.AddPlot(plot)
plot = S.Plot("beside", "failing", "1d")
plot[1].AddData("comma", "comma").Scatter("a", "b")
p.pm.AddPlot(plot)

run = p.plot("tables|names")
for plotName, (what, points) in expected.items():
    obs = run.objects(plotName, "tables")
    got = {"x": [obs[0].GetPointX(i) for i in range(obs[0].GetN())], "y": [obs[0].GetPointY(i) for i in range(obs[0].GetN())]} if obs else None
    ok = got is not None and all(len(got[k]) == len(points[k]) and all(a == b or (math.isnan(a) and math.isnan(b)) for a, b in zip(got[k], points[k])) for k in "xy")
    check(f"{what}: the values written", ok, f"{got}, expected {points}" if got else "not drawn")
ref = ROOT.TH1D("ref", "", 7, -0.5, 6.5)
ref.Sumw2()
for i in range(50):
    ref.Fill(i % 7)
diff = drawn_diff([ref], run.objects("ints", "tables"))
check("an integer column: automatic bins of whole-number width centred on the integers", not diff, diff)
ref = ROOT.TH1D("ref", "", 2, 1.0, 3.0)
ref.Sumw2()
ref.Fill(1.5, 2.0)
ref.Fill(2.5, 3.0)
obs = run.objects("names", "names")
check("column names that are no C++ identifiers can be requested and weighted by", obs and all(obs[0].GetBinContent(i) == ref.GetBinContent(i) for i in (1, 2)), [obs[0].GetBinContent(i) for i in (1, 2)] if obs else "not drawn")
notDrawn = "graph_not_finite has 2 points with NaN or infinite values, which are not drawn."
check("points that are not finite: not drawn, with a warning", [w for w in run.warnings() if notDrawn in w], " | ".join(run.warnings()))
units = "comment_units.txt: 2 comment lines above its values could name the columns; line 1 is taken for their names (a b)."
check("two comment lines that could name the columns: the upper one does, with a warning", len([w for w in run.warnings() if units in w]) == 1, " | ".join(run.warnings()))
check("the tables give no other warnings, no errors", not [w for w in run.warnings() if notDrawn not in w and units not in w] and not run.errors(), " | ".join(run.warnings() + run.errors()))
nSources = len(expected) + 1  # and ints
reading = f"Reading {nSources} data items from {nSources} files of {nSources} data sources."  # a table is one data item, whatever is requested from it
check("the reading summary counts the table files read", reading in run.log, f"{[line for line in run.lines('INFO') if 'Reading' in line]}, expected '{reading}'")

whole = p.plot("whole").warnings()
check("the ratio of two columns of whole numbers is warned about, one computed with decimals not", len(whole) == 1 and "a/b is a division of whole numbers" in whole[0], " | ".join(whole))
quotes = p.plot("quotes").warnings()
check("a filter with text in single quotes selects nothing: the warning says which quotes it needs", any("Filter c == 'run#3'): text needs double quotes" in w for w in quotes), " | ".join(quotes))
check("a filter on single characters that selects nothing gets no advice on quotes", any("No entries selected" in w and w.endswith("Filter a == 'x' || a == 'y').") for w in quotes), " | ".join(quotes))
failed = p.plot("failing")
for file_name, (_, text, isWarning) in FAILING.items():
    name = file_name.rsplit(".", 1)[0]
    lines = [line for line in (failed.warnings() if isWarning else failed.errors()) if text in line and p.path(file_name) in line or (name in ("huge_value", "tiny_value") and text in line and f"{name}:" in line)]
    made = bool(failed.canvas(name, "failing"))
    if isWarning:
        # the values are read as text, the column names with their spaces or taken from the values: the plot of a lost as by the warning
        # (the first of two columns of the same name is drawn)
        check(f"{file_name}: warned about", made == (name == "same_names") and len(lines) == 1, f"plot {'made' if made else 'lost'}, {len(lines)} warnings: {failed.warnings()[:3]}")
    else:
        check(f"{file_name}: reported, the plot is lost", not made and len(lines) == 1, f"plot {'made' if made else 'lost'}, {len(lines)} errors: {failed.errors()[:3]}")
diff = drawn_diff([ROOT.TGraph(3, np.array([1.0, 2.0, -3.0]), np.array([2.5, 3.5, 4.5]))], failed.objects("beside", "failing"))
check("a table beside one that cannot be read is read as usual", not diff, diff)
# plotting in a program with a decimal-comma locale (Python's locale.setlocale): "2.5" is a number, the text of drawn values has points
localeFolder = os.path.join(p.dir, "locale")
os.makedirs(localeFolder)
open(os.path.join(localeFolder, "points.csv"), "w").write("x,y\n1,2.5\n2,3.5\n")
code = f"""import locale
try:
    locale.setlocale(locale.LC_ALL, "de_DE.UTF-8")
except locale.Error:
    print("NO_LOCALE")
    raise SystemExit
from SciRooPlot import *
pm = PlotManager("")
pm.AddBasePlot(PlotManager.MakeBasePlot("1d"))
pm.SetOutputDirectory({localeFolder!r})
pm.AddDataSource("t", {os.path.join(localeFolder, "points.csv")!r})
plot = Plot("p", "g", "1d")
plot[1].AddData("points", "t", "mean <mean[.2f]>").Project1D(("y", 4, [2.0, 4.0])).SetDrawOption(points_text).SetTextFormat(".2f")
plot[1].AddLegend()
pm.AddPlot(plot)
pm.GeneratePlots("root+")
print("DECIMAL", locale.localeconv()["decimal_point"])
"""
out = python(code)
if "NO_LOCALE" in out.text:
    left_out("locales", "a table read in a program with a decimal-comma locale")
else:
    f = ROOT.TFile(os.path.join(localeFolder, "g.root"))
    canvas = f.Get("g/p")
    hist = next((o for o in canvas.GetPrimitive("Pad_1").GetListOfPrimitives() if o.InheritsFrom("TH1") and ":" in o.GetName()), None) if canvas else None
    check("a decimal-comma locale: the table read as numbers", hist is not None and math.isclose(hist.GetMean(), 3.0) and not out.errors(), out.tail())
    legend = next((o for o in canvas.GetPrimitive("Pad_1").GetListOfPrimitives() if o.InheritsFrom("TLegend")), None) if canvas else None
    labels = [entry.GetLabel() for entry in legend.GetListOfPrimitives()] if legend else []
    check("a decimal-comma locale: a number written into the plot has a point", labels == ["mean 3.00"], str(labels))
    check("a decimal-comma locale: the program keeps its locale", "DECIMAL ," in out.text, out.tail())
finish()

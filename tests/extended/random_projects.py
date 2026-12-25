"""Any combination of the interface makes its plots, written in C++ as in Python: random plot definitions (every shipped base plot, data of
every kind and variant in its panels, ratios in ratio panels, tree requests, legends, texts and shapes, and the setters of every
object with their test values, chained at random: srptest.random_definition).
- the C++ program compiles and saves the same definitions as the Python program;
- in every output mode (root+, pdf+, gif+, data, pdf, png, gif, svg; macro with a display) every plot is made (the joined modes: their file
  is written and named; mode data: the data file is written), the
  plot program ends normally and reports no error of SciRooPlot or ROOT, no crash and nothing of a sanitizer (the weekly sanitizer job
  runs this with the sanitizer build).
Warnings are allowed: random combinations warn about what does not fit (a range of the wrong axis, a modifier for another kind of data).
"""

import os
import shutil

from srptest import FULL, JOINED_MODES, PLOT, SANITIZER_MARKS, SRP, WORK, check, cpp_program, display, finish, info_plots, left_out, python, random_definition, random_inputs, run, saved_file

seeds, nPlots = ((1, 2, 3, 4, 5, 6), 60) if FULL else ((1,), 40)
modes = [*JOINED_MODES, "data", "pdf", "png", "gif", "svg"] + (["macro"] if display() else [])
if "macro" not in modes:
    left_out("display", "mode macro")
compiler = shutil.which("cmake") and (shutil.which("c++") or shutil.which("g++") or shutil.which("clang++"))
if not compiler:
    left_out("compiler", "the C++ programs")

folder = os.path.join(WORK, "inputs")
os.makedirs(folder)
sources = random_inputs(folder)
for seed in seeds:
    project = f"random{seed}"
    py, cpp = random_definition(seed, nPlots, sources, project)
    work = os.path.join(WORK, project)
    os.makedirs(work)
    program = os.path.join(work, "DefinePlots.py")
    with open(program, "w") as f:
        f.write(py)
    out = python(py, cwd=work)
    check(f"seed {seed}: the Python program runs", out.rc == 0, out.tail(1500))
    info = os.path.join(WORK, "config", project, "plots.info")
    if compiler:
        built, build, _ = cpp_program(os.path.join(work, "cpp"), cpp.replace(f'PlotManager pm("{project}")', f'PlotManager pm("{project}_cpp")'))
        check(f"seed {seed}: the C++ program compiles", built is not None, build.tail(1500))
        if built:
            ran = run(built, cwd=work)
            check(f"seed {seed}: the C++ program runs", ran.rc == 0, ran.tail(1500))
            cppInfo = os.path.join(WORK, "config", f"{project}_cpp", "plots.info")
            a, b = (info_plots(path) if os.path.exists(path) else {} for path in (info, cppInfo))
            differ = []
            for plot in sorted(set(a) | set(b)):
                x, y = a.get(plot) or {}, b.get(plot) or {}
                differ += [f"{plot} {key}: {x.get(key)} (Python) | {y.get(key)} (C++)" for key in sorted(set(x) | set(y)) if x.get(key) != y.get(key)]
            check(f"seed {seed}: C++ saves the definitions Python saves", a and not differ, "; ".join(differ[:3])[:1500])
    run(SRP, "add", project, program, os.path.join(work, "out"))
    run(SRP, "select", project)
    for mode in modes:
        ran = run(PLOT, ".+", ".+", mode, timeout=3600)
        if mode == "data":  # paints nothing: the input data of every plot is written to one file
            check(f"seed {seed}, mode data: the data file is written", os.path.exists(os.path.join(work, "out", "Data.root")), " | ".join(ran.errors()[:3]))
        else:
            made = len([line for line in ran.text.splitlines() if "Created plot" in line])
            check(f"seed {seed}, mode {mode}: every plot made", made == nPlots, f"{made} of {nPlots}; {' | '.join(ran.errors()[:3])}")
        if mode in JOINED_MODES:  # one file of all plots, named in the last line
            joined = saved_file(ran.text, "." + mode.rstrip("+"))
            check(f"seed {seed}, mode {mode}: the joined file is written and named", joined is not None and os.path.isfile(os.path.join(work, "out", joined)), ran.tail(300))
        errors = [line for line in ran.text.splitlines() if line.startswith("[ ERR") or "Error in <" in line or "Fatal in <" in line or "*** Break" in line or any(mark in line for mark in SANITIZER_MARKS)]
        check(f"seed {seed}, mode {mode}: the plot program ends normally without errors", ran.rc == 0 and not errors, f"exit status {ran.rc}: {' | '.join(errors[:5])}"[:1500])
finish()

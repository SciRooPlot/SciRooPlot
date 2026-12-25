"""A project and its runs: the isolated project of a test file, its plot runs, the drawn objects read back and painted; the
command line: the programs srp and plot, the shell functions of env.sh."""

import contextlib
import glob
import os
import pickle
import pty
import re
import select
import shutil
import subprocess
import sys
import time
import traceback


from .framework import PREFIX, ROOT, S, WORK, bitmap, check, quiet, without_colours
from .data import DATA_KINDS, STORED_KINDS, data_objects, option, rgba, source_of, stored, write_objects


# ---------------------------------------------------------------------------------------------
# a project and its runs
# ---------------------------------------------------------------------------------------------
# how a sanitizer build reports what it found: the program ends with it, often after all its plots are made
SANITIZER_MARKS = ("ERROR: AddressSanitizer", "ERROR: LeakSanitizer", "runtime error:")
STOPPED = "*** stopped: the program did not end"


def saved_file(log, ending=".root"):
    """the file a run of a mode joining plots (root+, pdf+, gif+) names when it saved them, as it names it: by its path within the output
    directory (None if it saved none)"""
    named = re.findall(r"Saved \d+ plots? to (.+%s)\.\s*$" % re.escape(ending), without_colours(log), re.M)
    return named[-1] if named else None


_PLOT_HEADER = re.compile(r"^(\[ ?\w+ *\]|\s+\|) (\S+ from group \S+):$")


def attributed(text):
    """the output of a stream with each message below the header naming its plot ("<name> from group <group>:", printed when the
    messages turn to another plot; the messages about it marked with a dash, " - <message>") as "Plot <name> from group <group>:
    <message>", the header dropped"""
    lines, plot = [], None
    for line in text.splitlines():
        header = _PLOT_HEADER.match(line)
        if header:
            plot = header.group(2)
            continue
        tag = re.match(r"^(\[ ?\w+ *\] |\s+\| )", line)
        if tag and plot and line[tag.end() :].startswith(" - "):
            line = f"{tag.group(1)}Plot {plot}: {line[tag.end() + 3 :]}"
        elif tag:
            plot = None
        lines.append(line)
    return "\n".join(lines) + ("\n" if text.endswith("\n") else "")


def message_text(line):
    """a message without its level and the plot it is about (see attributed)"""
    return re.sub(r"^Plot \S+ from group \S+: ", "", line.split("]", 1)[-1].strip())


class Run:
    """the result of one run of the plot program; outdir: its output directory, for the ROOT file of mode root+ (named by the run;
    with the messages of the run switched off, the one ROOT file below it)"""

    def __init__(self, proc, outdir, snapshot):
        self.rc = proc.returncode
        self.log = attributed(without_colours(proc.stdout).replace("\r\n", "\n")) + attributed(without_colours(proc.stderr).replace("\r\n", "\n"))
        self._held, self._colours = None, True
        self.file = None
        written = [os.path.join(folder, name) for folder, _, names in os.walk(outdir) for name in names if name.endswith(".root")]
        self.saved = saved_file(self.log)
        plotsFile = os.path.join(outdir, self.saved) if self.saved else (written[0] if len(written) == 1 else None)
        if plotsFile and os.path.exists(plotsFile):
            shutil.copyfile(plotsFile, snapshot)  # the next run deletes the output folder
            self.file = ROOT.TFile.Open(snapshot)

    def lines(self, kind):
        """the lines of a kind: ERR, WARN, HINT, INFO"""
        return [line for line in self.log.splitlines() if f"[ {kind}" in line or f"[{kind}" in line]

    def errors(self, text=""):
        """the errors of the run containing text: SciRooPlot's and ROOT's (Error in <...>, Fatal in <...>), crashes and the reports of a sanitizer"""
        marks = ("[ ERR", "[ERR", "Error in <", "Fatal in <", "*** Break ***", STOPPED, *SANITIZER_MARKS)
        return [line for line in self.log.splitlines() if any(mark in line for mark in marks) and text in line]

    def canvas(self, name, group):
        groupDir = self.file.Get(group) if self.file else None
        if groupDir:
            for key in groupDir.GetListOfKeys():
                if key.GetName().split(":")[0] == name:
                    canvas = key.ReadObj()
                    if self._held is not None:
                        ROOT.SetOwnership(canvas, True)
                        self._held.append(canvas)
                    # the colours of the plot (rgb colours, gradients) are defined when it is painted: define them as the plot did
                    define = canvas.GetListOfPrimitives().FindObject("define_colors")
                    if define and self._colours:
                        define.Exec()
                    return canvas
        return None

    @contextlib.contextmanager
    def held(self, colours=True):
        """The canvases read inside the block (and everything read from them) are deleted at its end: a canvas read keeps about 25 kB, the
        run of its define_colors about 30 kB of interpreter memory, so that a loop over thousands of plots runs out of
        memory. colours=False leaves the colours of the plots undefined (for checks that do not read colours)."""
        self._held, self._colours = [], colours
        try:
            yield
        finally:
            self._held, self._colours = None, True

    def pad(self, name, group, pad=1):
        canvas = self.canvas(name, group)
        return canvas.GetPrimitive(f"Pad_{pad}") if canvas else None

    def objects(self, name, group, pad=1):
        """the drawn data of a pad in the order it was added"""
        padObj = self.pad(name, group, pad)
        found = []
        for prim in padObj.GetListOfPrimitives() if padObj else []:
            m = re.match(r"^(\d+):", prim.GetName())
            if m:
                found.append((int(m.group(1)), prim))
        return [obj for _, obj in sorted(found, key=lambda item: item[0])]

    def stats_lines(self, name, group, number=1, pad=1):
        """the lines of the statistics box of the data with this number in a pad (none without a box)"""
        padObj = self.pad(name, group, pad)
        box = padObj.FindObject(f"stats_{number}") if padObj else None
        return [line.GetTitle() for line in box.GetListOfLines()] if box else []

    def drawn(self, name, group, pad=1):
        """the drawn data of a pad in the order it was added, as (object, drawing option as by option())"""
        found = [(int(obj.GetName().split(":")[0]), obj, option(opt)) for obj, opt in self._links(name, group, pad) if re.match(r"^\d+:", obj.GetName())]
        return [(obj, opt) for _, obj, opt in sorted(found, key=lambda item: item[0])]

    def frame_option(self, name, group, pad=1):
        """the drawing option of the frame histogram of a pad (as by option()), None if it has none"""
        return next((option(opt) for obj, opt in self._links(name, group, pad) if obj.GetName() == f"axis_hist_pad_{pad}"), None)

    def links(self, name, group, pad=1):
        """every primitive of a pad as (object, drawing option as stored)"""
        return list(self._links(name, group, pad))

    def _links(self, name, group, pad):
        padObj = self.pad(name, group, pad)
        link = padObj.GetListOfPrimitives().FirstLink() if padObj else None
        while link:
            yield link.GetObject(), str(link.GetOption())
            link = link.Next()

    def palette(self, name, group, pad=1):
        """the palette a pad is painted with, as (r, g, b, alpha) per colour (see rgba): the pad's setup run as when it is painted; None if
        the pad has no setup (also a ColorScale() cell has one)"""
        padObj = self.pad(name, group, pad)
        setup = padObj.GetPrimitive(f"setup_pad_{pad}") if padObj else None
        if not setup:
            return None
        ROOT.gStyle.SetPalette(ROOT.kSunset)  # another palette before
        setup.Exec()
        return [rgba(ROOT.TColor.GetColorPalette(k)) for k in range(ROOT.TColor.GetNumberOfColors())]

    def frame(self, name, group, pad=1):
        """the frame of a pad in axis values: {"X": (min, max), "Y": (min, max)}, or None if the plot was not made"""
        padObj = self.pad(name, group, pad)
        if not padObj:
            return None
        x = (padObj.GetUxmin(), padObj.GetUxmax())
        y = (padObj.GetUymin(), padObj.GetUymax())
        return {"X": tuple(10**v for v in x) if padObj.GetLogx() else x, "Y": tuple(10**v for v in y) if padObj.GetLogy() else y}

    def frame_hist(self, name, group, pad=1):
        """the histogram drawn as the frame of a pad (axes, z range of 2d data)"""
        padObj = self.pad(name, group, pad)
        return padObj.GetPrimitive(f"axis_hist_pad_{pad}") if padObj else None

    def warnings(self, text=""):
        """the warnings of the run containing text"""
        return [line for line in self.lines("WARN") if text in line]

    def hints(self, text=""):
        """the hints of the run containing text (what a plot shows at a glance), not the line closing them ("3 hints in 2 plots.", "No hints.")"""
        return [line for line in self.lines("HINT") if text in line and not re.search(r"\] (\d+ hints?( in \d+ plots?)?|No hints)\.$", line)]

    def messages(self, name, group):
        """the messages logged while a plot was made: those naming it (see attributed), with the lines about no plot before them (reading
        its data, ROOT's messages); "Created plot ..." (from verbosity log on) ends them"""
        if not hasattr(self, "_messages"):
            self._messages, pending, named = {}, [], None

            def flush(plot):
                nonlocal pending
                self._messages.setdefault(plot, []).extend(pending)
                pending = []

            for line in self.log.splitlines():
                made = re.search(r"Created plot (\S+) from group (\S+)\.$", line)
                about = re.search(r"\] Plot (\S+) from group (\S+): ", line)
                if made:
                    flush(made.groups())
                    named = None
                    continue
                if named and (not about or about.groups() != named):  # the lines of the plot before end (one that failed has no "Created plot")
                    flush(named)
                    named = None
                if about:
                    named = about.groups()
                pending.append(line)
            if named:
                flush(named)
        return self._messages.get((name, group), [])


# ---------------------------------------------------------------------------------------------
# painting read-back canvases
# ---------------------------------------------------------------------------------------------
_PNG = os.path.join(WORK, "painted.png")


def is_data(obj):
    """whether a primitive of a pad shows data: the data (named <data number>:..., the fill of steps fill_<data number>:...), the polar grid
    of polar graphs and the shapes (lines, arrows, regions, polygons, ellipses), not the frame, axes, colour scale or boxes"""
    if re.match(r"(fill_)?\d+:", obj.GetName()) or obj.InheritsFrom("TGraphPolargram"):
        return True
    shape = any(obj.InheritsFrom(cls) for cls in ("TLine", "TBox", "TPolyLine", "TEllipse"))
    return shape and not obj.InheritsFrom("TFrame") and not obj.InheritsFrom("TPave")


def is_box(obj):
    """whether a primitive of a pad is a box: legend, text, statistics box or image"""
    return (obj.InheritsFrom("TPave") and not obj.InheritsFrom("TPaletteAxis")) or obj.GetName().startswith("ImageBox_")


def pixels(canvas, keep, pad=1):
    """Paints a canvas read from the file of mode root+ (Run.canvas gives a fresh copy, which is deleted here) with only the primitives of the pad
    keep(obj) is true for, and returns its pixels as an array of ARGB values (rows from the top) and a function giving the pixel
    (column, row) of a point of the pad in NDC. TExec is left out: ROOT compiles its command at every paint and keeps the code (memory
    runs out over thousands of paints); it only sets colours and styles, which no comparison of two paints depends on."""
    ROOT.SetOwnership(canvas, True)
    padObj = canvas.GetPrimitive(f"Pad_{pad}")
    primitives = padObj.GetListOfPrimitives()
    for obj in list(primitives):
        if not keep(obj) or obj.InheritsFrom("TExec"):
            primitives.Remove(obj)
    with quiet():
        canvas.Print(_PNG)
    argb = bitmap(_PNG)
    height, width = argb.shape
    x0, y0, w, h = padObj.GetAbsXlowNDC(), padObj.GetAbsYlowNDC(), padObj.GetAbsWNDC(), padObj.GetAbsHNDC()
    del canvas
    return argb, lambda x, y: ((x0 + x * w) * width, (1.0 - (y0 + y * h)) * height)


def in_chunks(todo, compare, size=500):
    """Calls compare(index, case) for every case and checks what it returns (a list of (title, passed, detail)), size cases at a time in a
    child process each: ROOT keeps memory at every paint (about 65 kB), which runs out over the thousands of paints of a full list."""
    for start in range(0, len(todo), size):
        chunk = range(start, min(start + size, len(todo)))
        reader, writer = os.pipe()
        if (pid := os.fork()) == 0:
            status = 1  # the child never returns into the script: a failing comparison ends it here (the parent reports the chunk)
            try:
                os.close(reader)
                with os.fdopen(writer, "wb") as out:
                    pickle.dump([result for i in chunk for result in compare(i, todo[i])], out)
                status = 0
            except BaseException:
                traceback.print_exc()
            finally:
                os._exit(status)
        os.close(writer)
        try:
            with os.fdopen(reader, "rb") as results:
                for title, passed, detail in pickle.load(results):
                    check(title, passed, detail)
        except EOFError:
            check(f"comparison of cases {chunk.start} to {chunk.stop - 1} ran", False, f"the process comparing them ended with status {os.waitpid(pid, 0)[1]}")
            continue
        os.waitpid(pid, 0)


def run_in_terminal(command, timeout, env=None):
    """Runs a command with its output and errors going to one terminal (a pseudo-terminal): a program writes line by line into a terminal,
    so the messages come in the order they were written (into a pipe, standard output is written in blocks, after the errors); env: its
    environment (None: this process's)."""
    master, slave = pty.openpty()
    proc = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=slave, stderr=slave, close_fds=True, env=env)
    os.close(slave)
    chunks, deadline = [], time.time() + timeout
    while True:
        ready, _, _ = select.select([master], [], [], max(deadline - time.time(), 0))
        if not ready:
            proc.kill()
            chunks.append(f"\n{STOPPED} after {timeout} s\n".encode())  # said in its output, so that no check takes it for a normal run
            break
        try:
            chunk = os.read(master, 65536)
        except OSError:  # the terminal is closed once the program ended
            break
        if not chunk:
            break
        chunks.append(chunk)
    os.close(master)
    proc.wait()
    return subprocess.CompletedProcess(command, proc.returncode, b"".join(chunks).decode(errors="replace"), "")


def missing(run):
    """the data reported missing by a run, as "<data source>:<name>" (the lines below "Plot ... could not be created"; a data source
    restricted to a folder as "<data source>:<folder>/<name>")"""
    return set(re.findall(r"^\s*- missing (.+?)(?: \[[^]]*\])?(?: \([^()]*\))?\s*$", run.log, re.M))  # without the description of a request [...] and the reason (...)


class Chunks:
    """The plots of a test spread over the groups <group>/0, <group>/1, ... of CHUNK plots each, every group painted by a plot run of its
    own: a run keeps the interpreter memory of every pad it paints (ROOT runs the pad setups through its interpreter, about 0.3 MB per pad
    of a layout), so that thousands of plots in one run exhaust the memory. Read back by plot name, as from a Run."""

    CHUNK = 300

    def __init__(self, group):
        self.group = group
        self.groupOf = {}  # plot name: its group
        self.runs = {}  # group: its Run

    def add(self, name):
        """the group of the plot of that name, the next one defined"""
        self.groupOf[name] = f"{self.group}/{len(self.groupOf) // self.CHUNK}"
        return self.groupOf[name]

    def plot(self, project, mode="root+", env=None):
        for group in dict.fromkeys(self.groupOf.values()):
            self.runs[group] = project.plot(f"^{group}$", mode=mode, env=env)
        return self

    def unwritten(self):
        """the runs that wrote no file, with their exit status and the end of their output"""
        return [f"{group}: exit status {run.rc}: {run.log[-300:]}" for group, run in self.runs.items() if not run.file]

    def errors(self, text=""):
        return [line for run in self.runs.values() for line in run.errors(text)]

    def lines(self, kind):
        return [line for run in self.runs.values() for line in run.lines(kind)]

    def warnings(self, text=""):
        return [line for run in self.runs.values() for line in run.warnings(text)]

    def hints(self, text=""):
        return [line for run in self.runs.values() for line in run.hints(text)]

    @contextlib.contextmanager
    def held(self, colours=True):
        """Run.held for the runs of all groups"""
        with contextlib.ExitStack() as stack:
            for run in self.runs.values():
                stack.enter_context(run.held(colours))
            yield

    def __getattr__(self, method):
        """the readers of a Run (canvas, pad, objects, frame, frame_hist, ...) by plot name, without the group: run.canvas(name)"""
        if method.startswith("_"):
            raise AttributeError(method)

        def read(name, *args, **kwargs):
            group = self.groupOf[name]
            return getattr(self.runs[group], method)(name, group, *args, **kwargs)

        return read


class Project:
    """one isolated project with its own configuration, inputs and output"""

    def __init__(self, name, bases=("1d", "2d")):
        self.name = name
        self.dir = os.path.join(WORK, name)
        os.makedirs(self.dir)
        self.pm = S.PlotManager(name)
        for base in bases:
            self.pm.AddBasePlot(S.PlotManager.MakeBasePlot(base))
        self.nRuns = 0
        self.saved = False

    def path(self, *parts):
        return os.path.join(self.dir, *parts)

    def srp(self, *args):
        return subprocess.run([os.path.join(PREFIX, "bin", "srp"), *args], capture_output=True, text=True, check=False)

    def source(self, name, objects):
        """a data source of that name: a file holding objects (a dict name: object)"""
        write_objects(self.path(f"{name}.root"), objects)
        self.pm.AddDataSource(name, self.path(f"{name}.root"))

    def inputs(self, variants=("normal",), storages=("double",)):
        """the data source "inputs" with one object of every data kind; other variants in the data sources "inputs_<variant>", the
        histograms in other storage types (STORED_KINDS only) in "inputs_<variant>_<storage>"."""
        for variant in variants:
            objects = data_objects(variant)
            stocked = {k: o for k, o in objects.items() if "given" not in DATA_KINDS[k][2]}  # points of the plot definition are no input
            for storage in storages:
                self.source(source_of(variant, storage), stocked if storage == "double" else {k: stored(o, storage) for k, o in stocked.items() if k in STORED_KINDS})

    def plot(self, group=".+", name=".+", mode="root+", timeout=1800, env=None):
        """runs plot; env: variables changed for it (None as value: removed)"""
        if not self.saved:
            self.pm.SaveProject()
            self.srp("add", self.name, self.path("DefinePlots.py"), self.path("out"))
            selected = self.srp("select", self.name)
            if selected.returncode != 0:
                sys.exit(f"cannot select project {self.name}: {selected.stdout}{selected.stderr}")
            self.saved = True
        shutil.rmtree(self.path("out"), ignore_errors=True)
        environ = {k: v for k, v in dict(os.environ, **(env or {})).items() if v is not None}
        proc = run_in_terminal([os.path.join(PREFIX, "bin", "plot"), group, name, mode], timeout, environ)
        if STOPPED in proc.stdout:  # all checks of its plots would fail without saying why: a run per group of Chunks keeps runs short
            check(f"the plot run of groups {group} ends within {timeout} s", False, "stopped; its plots are missing")
        self.nRuns += 1
        return Run(proc, self.path("out"), self.path(f"run{self.nRuns}_Plots.root"))


# ---------------------------------------------------------------------------------------------
# the command line: the programs srp and plot, the shell functions of env.sh
# ---------------------------------------------------------------------------------------------
SRP = os.path.join(PREFIX, "bin", "srp")
PLOT = os.path.join(PREFIX, "bin", "plot")
ENV_SCRIPT = os.path.join(PREFIX, "share", "scirooplot", "env.sh")
SHELLS = tuple(shell for shell in ("bash", "zsh") if shutil.which(shell))  # zsh is optional: its checks are left out without it
# how names given to plot are matched: the values of srp matchmode and srp matchcase
MATCH_SETTINGS = {"exact": ("exact", "sensitive"), "contains": ("contains", "sensitive"), "exact_icase": ("exact", "insensitive"), "contains_icase": ("contains", "insensitive")}


class Output:
    """the result of a command: exit status, stdout and stderr without colours and margins, text (both)"""

    def __init__(self, proc, seconds=0.0):
        self.rc = proc.returncode
        # without colours and without the margin of printed lines ("       | ")
        self.stdout = re.sub(r"(?m)^ {7}\| ", "", attributed(without_colours(proc.stdout)))
        self.stderr = re.sub(r"(?m)^ {7}\| ", "", attributed(without_colours(proc.stderr)))
        self.text = self.stdout + self.stderr
        self.seconds = seconds

    def lines(self, text=""):
        return [line for line in self.text.splitlines() if text in line]

    def errors(self):
        """SciRooPlot's errors, those of env.sh (Error: ...), ROOT's and the reports of a sanitizer"""
        return [line for line in self.text.splitlines() if line.startswith(("[ ERR", "Error", "Fatal")) or "Error in <" in line or any(mark in line for mark in SANITIZER_MARKS)]

    def warnings(self):
        return [line for line in self.text.splitlines() if line.startswith(("[ WARN", "Warning"))]

    def tail(self, n=400):
        return " | ".join(self.text.strip().splitlines())[-n:]


def run(program, *args, config=None, cwd=None, env=None, timeout=600):
    """runs a program (srp, plot) with a configuration folder (default: the one of the test); env: variables changed for it (None as
    value: removed)"""
    environ = {k: v for k, v in dict(os.environ, **(env or {})).items() if v is not None}
    if config:
        environ["SCIROOPLOT_CONFIG_PATH"] = config
    start = time.time()
    proc = subprocess.run([program, *args], capture_output=True, text=True, cwd=cwd, env=environ, stdin=subprocess.DEVNULL, timeout=timeout, check=False)
    return Output(proc, time.time() - start)


def shell(code, shell="bash", config=None, cwd=None, env=None, interactive=False, typed=False, timeout=600):
    """runs code in bash or zsh after sourcing env.sh, without the user's start-up files; interactive shells get the tab completion.
    typed: the lines are read from standard input by an interactive shell, as if typed at its prompt (aliases, PROMPT_COMMAND)"""
    home = os.path.join(WORK, f"home_{shell}")
    os.makedirs(home, exist_ok=True)
    environ = dict(os.environ, HOME=home, ZDOTDIR=home, **(env or {}))
    if config:
        environ["SCIROOPLOT_CONFIG_PATH"] = config
    options = ["--norc", "--noprofile"] if shell == "bash" else ["-f"]
    script = f'source "{ENV_SCRIPT}"\n{code}\n'
    start = time.time()
    if typed:
        proc = subprocess.run([shell, *options, "-i"], input=script + "exit\n", capture_output=True, text=True, cwd=cwd, env=environ, timeout=timeout, check=False)
    else:
        proc = subprocess.run([shell, *options, *(["-i"] if interactive else []), "-c", script], capture_output=True, text=True, cwd=cwd, env=environ, stdin=subprocess.DEVNULL, timeout=timeout, check=False)
    out = Output(proc, time.time() - start)
    # an interactive shell without a terminal complains about job control
    noise = ("job control", "terminal process group", "no job control", "can't change group", "cannot set terminal")
    out.stderr = "\n".join(line for line in out.stderr.splitlines() if not any(n in line for n in noise))
    out.text = out.stdout + out.stderr
    return out


def python(code, config=None, cwd=None, env=None, timeout=600):
    """runs Python code in a process of its own that imports SciRooPlot (definition-time messages, a configuration of its own)"""
    module = os.path.dirname(S.__file__)
    environ = {"PYTHONPATH": module + os.pathsep + os.environ.get("PYTHONPATH", ""), **(env or {})}
    return run(sys.executable, "-u", "-W", "ignore", "-c", code, config=config, cwd=cwd, env=environ, timeout=timeout)


def prefix_env(prefix, config):
    """the environment for the programs of another build or installation (the tools compare two): its Python module, a configuration"""
    paths = [path for path in [os.path.join(prefix, "lib"), *glob.glob(os.path.join(prefix, "lib", "python*", "site-packages"))] if glob.glob(os.path.join(path, "SciRooPlot*.so"))]
    return dict(os.environ, PYTHONPATH=os.pathsep.join(paths), SCIROOPLOT_CONFIG_PATH=config)


def config_folder(name):
    """a new, empty configuration folder"""
    path = os.path.join(WORK, name)
    os.makedirs(path)
    return path


def config_files(config):
    """the contents of every file of a configuration folder by relative path (without the lock file): to see that nothing changed"""
    files = {}
    for root, _, names in os.walk(config):
        for name in names:
            if name != ".lock":
                path = os.path.join(root, name)
                with open(path, "rb") as f:
                    files[os.path.relpath(path, config)] = f.read()
    return files


def listed(output):
    """the plots plot ... list prints, as (group, name)"""
    return {(group, name) for name, group in re.findall(r"^ - (.*) from group (.*)$", output.stdout, re.M)}

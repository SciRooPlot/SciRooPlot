"""Every srp command on a project does what it says, or fails with exit status 1 and one error naming the reason, leaving the
configuration folder exactly as it was: for an existing project, the selected one (@current), an unknown one, @current with none selected,
names that are no project names (.., a b, a/b) and an empty name; and for every command while projects.info cannot be read (the reason
is given once, the file is never written over); a folder is refused as program, and a ~
the shell did not expand in SCIROOPLOT_CONFIG_PATH is the home folder; with a relative or empty one a program stores and saves nothing
(an error naming the config path), not even into the current directory; without a project name and without a file, saving and loading
plots and data sources is refused with one error each, and a file that cannot be written makes the save return False (srp: exit
status 1) with one error naming what and the file, as does a command changing the projects in a read-only configuration folder. Removing, renaming and resetting change only what SciRooPlot wrote: program files stay, folders holding other files are
kept or refused; clean forgets the projects whose code is gone (the folder of the program, for a C++ project also the sources above its
build folder). Registering is safe against srp commands and programs running at the same time, and in-memory data moves with a renamed
project.
Removing and resetting say which projects they removed; writing plots of a project without an output folder names srp set; a projects.info
that is a symbolic link is written where it points, the link kept.
SCIROOPLOT_PROJECT makes a registered project the current one (@current, plot) of that process alone: the selection stays as it is, also
when the process adds a project; an unknown name makes no project current (an error naming the variable) instead of falling back to the
selected one.
Covers: unknown projects, confdir of an unknown project, unset program, confdir ..,
add with an unset variable: one message, nothing left, program before srp add, concurrent
srp add, SaveProject keeping changes made meanwhile, rename with in-memory data, srp set while a program saves, rename
with the configuration reached through a symlink, unreadable projects.info: exit 1, reported once, a project saved by its program but not
registered (SaveProject and every srp command on it name srp add), a project folder that is a symlink loop, the libraries loaded at the start."""

import os
import shutil
import subprocess
import sys

from srptest import PLOT, SRP, cases, check, config_files, config_folder, describe, finish, left_out, python, run

PROGRAMS = config_folder("programs")
counter = [0]


def program(name):
    path = os.path.join(PROGRAMS, name, "def.py")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "a").close()
    return path


# the settings.info a program declaring two text settings saves
SETTINGS = 'var\n{\n    type text\n    default ""\n}\nuser\n{\n    type text\n    default ""\n}\n'


def setup(state="normal"):
    """a configuration with projects A (selected, setting var=1) and B (var=1), each with a plots.info and the settings var and user
    declared in its folder"""
    counter[0] += 1
    config = config_folder(f"config{counter[0]}")
    for name in ("B", "A"):
        run(SRP, "add", name, program(name), os.path.join(PROGRAMS, name, "out"), config=config)
        os.makedirs(os.path.join(config, name), exist_ok=True)
        with open(os.path.join(config, name, "plots.info"), "w") as f:
            f.write("p\n{\n}\n")
        with open(os.path.join(config, name, "settings.info"), "w") as f:
            f.write(SETTINGS)
        run(SRP, "set", name, "var", "1", config=config)
    if state == "none":
        with open(os.path.join(config, "projects.info")) as f:
            text = f.read()
        with open(os.path.join(config, "projects.info"), "w") as f:
            f.write(text.replace("@current A", "@current \"\""))
    elif state == "unreadable":
        with open(os.path.join(config, "projects.info"), "a") as f:
            f.write("broken\n{\n")
    return config


def project_names(config):
    out = run(SRP, "projects", config=config)
    return sorted(line.split()[1] for line in out.stdout.splitlines() if line.startswith("Project "))


def get(config, project, prop):
    return run(SRP, "get", project, prop, config=config).stdout.strip()


# what each command does to project P (the one named, or A for @current); "fails" for a command that must fail on an existing project
COMMANDS = {
    "projects": (lambda P: ("projects", P), lambda c, P, out: f"Project {P}" in out.stdout and program(P) in out.stdout),
    "select": (lambda P: ("select", P), lambda c, P, out: f"@current {P}" in open(os.path.join(c, "projects.info")).read()),
    "remove": (lambda P: ("remove", P), lambda c, P, out: P not in project_names(c) and not os.path.exists(os.path.join(c, P)) and os.path.exists(program(P))),
    "rename": (lambda P: ("rename", P, "renamed"), lambda c, P, out: P not in project_names(c) and get(c, "renamed", "program") == program(P) and os.path.isfile(os.path.join(c, "renamed", "plots.info")) and not os.path.exists(os.path.join(c, P))),
    "get": (lambda P: ("get", P, "var"), lambda c, P, out: out.stdout.strip() == "1"),
    "set": (lambda P: ("set", P, "var", "2"), lambda c, P, out: get(c, P, "var") == "2"),
    "unset": (lambda P: ("unset", P, "var"), lambda c, P, out: get(c, P, "var") == "" and P in project_names(c)),
    "confdir": (lambda P: ("confdir", P), lambda c, P, out: out.stdout.strip() == os.path.join(c, P)),
    "add": (lambda P: ("add", P, program("C"), os.path.join(PROGRAMS, "C", "out")), "fails"),
    "unset_program": (lambda P: ("unset", P, "program"), "fails"),
}
TARGETS = {"existing": "B", "current": "@current", "unknown": "ghost", "none_selected": "@current", "dotdot": "..", "space": "a b", "slash": "a/b", "empty": ""}

todo = cases(
    {"command": list(COMMANDS), "target": list(TARGETS)},
    # projects and confdir without a project name are other commands (all projects, the configuration folder)
    valid=lambda c: not (c["target"] == "empty" and c["command"] in ("projects", "confdir")),
    always=lambda c: True,
    named=[
        {"command": "set", "target": "unknown", "why": "set on an unknown project creates none"},
        {"command": "get", "target": "unknown", "why": "get on an unknown project fails"},
        {"command": "select", "target": "unknown", "why": "select of an unknown project fails"},
        {"command": "remove", "target": "unknown", "why": "remove of an unknown project fails"},
        {"command": "confdir", "target": "unknown", "why": "confdir of an unknown project fails"},
        {"command": "confdir", "target": "dotdot", "why": "confdir of '..' fails"},
        {"command": "unset_program", "target": "existing", "why": "unset program is refused, plots.info kept"},
    ],
)
for case in todo:
    what = describe(case)
    config = setup("none" if case["target"] == "none_selected" else "normal")
    target = TARGETS[case["target"]]
    args, effect = COMMANDS[case["command"]]
    before = config_files(config)
    out = run(SRP, *args(target), config=config)
    succeeds = case["target"] in ("existing", "current") and effect != "fails"
    if case["command"] == "add" and case["target"] == "unknown":
        succeeds, effect = True, lambda c, P, out: get(c, P, "program") == program("C") and "@current ghost" in open(os.path.join(c, "projects.info")).read()
    if succeeds:
        P = "A" if target == "@current" else target
        check(f"does its job: {what}", out.rc == 0 and not out.errors() and effect(config, P, out), out.tail())
    else:
        nErrors = len(out.errors())
        check(
            f"fails with one error and changes nothing: {what}",
            out.rc == 1 and nErrors == 1 and config_files(config) == before,
            f"rc {out.rc}, {nErrors} errors, changed {sorted(k for k in set(before) | set(config_files(config)) if before.get(k) != config_files(config).get(k))}: {out.tail()}",
        )

# an unreadable projects.info: every command reading or changing projects fails, reports it once and never writes the file
for args in (("projects",), ("projects", "A"), ("select", "A"), ("add", "C", program("C")), ("remove", "A"), ("rename", "A", "X"), ("set", "A", "v", "1"), ("unset", "A", "var"), ("reset",), ("clean",)):
    config = setup("unreadable")
    before = config_files(config)
    out = run(SRP, *args, config=config)
    lines = out.text.splitlines()
    reasons = [line for line in lines if "Could not load projects file" in line and "unmatched" in line]
    check(
        f"unreadable projects.info: srp {' '.join(args)} fails, the reason given once, nothing written",
        out.rc == 1 and len(reasons) == 1 and len(set(lines)) == len(lines) and sum("could not be read" in line for line in lines) <= 1 and config_files(config) == before,
        f"rc {out.rc}: {out.tail()}",
    )

# projects.info saved by an editor in another encoding, or holding other text: with a byte order mark it is read, else it is not
# taken for an empty one, which the next command would write
for what, change in (("with a byte order mark", lambda text: b"\xef\xbb\xbf" + text), ("as UTF-16", lambda text: text.decode().encode("utf-16")), ("replaced by other text", lambda text: b"some notes of mine\n")):
    config = setup()
    path = os.path.join(config, "projects.info")
    with open(path, "rb") as f:
        text = f.read()
    with open(path, "wb") as f:
        f.write(change(text))
    out = run(SRP, "add", "C", program("C"), config=config)
    with open(path, "rb") as f:
        after = f.read()
    if what == "with a byte order mark":
        check(f"projects.info saved {what} is read: no project is lost", out.rc == 0 and all(name in after for name in (b"A\n", b"B\n", b"C\n")), out.tail())
    else:
        check(f"projects.info saved {what}: srp add fails and leaves the file alone", out.rc == 1 and after == change(text) and "Could not load projects file" in out.text, out.tail())
TEXT_FILE = os.path.join(PROGRAMS, "notes.txt")
CPP_SOURCE = os.path.join(PROGRAMS, "DefinePlots.cpp")
for path in (TEXT_FILE, CPP_SOURCE):
    open(path, "w").close()
# srp add: paths are checked before anything is stored (a program is no folder, no text and no C++ source), an unset variable gives one message
config = setup()
before = config_files(config)
for args, reason in (
    (("add", "C", program("C"), "${SRP_NO_SUCH_VAR}/out"), "SRP_NO_SUCH_VAR"),
    (("add", "C", "${SRP_NO_SUCH_VAR}/def.py"), "SRP_NO_SUCH_VAR"),
    (("add", "C", "relative/def.py"), "must not be relative"),
    (("add", "C", PROGRAMS), "is a folder"),
    (("add", "C", TEXT_FILE), "is no program"),
    (("set", "A", "program", TEXT_FILE), "is no program"),
    (("set", "A", "program", CPP_SOURCE), "srp init-cpp builds"),
    (("set", "A", "program", PROGRAMS), "is a folder"),
    (("add", "@current", program("C")), "@current"),
    (("add", "C"), "Not enough arguments for srp add: srp add <project> <program> [<outdir>]"),
):
    out = run(SRP, *args, config=config)
    usage = reason.startswith("Not enough")  # a command line srp cannot take: exit status 2
    check(f"srp {' '.join(args)}: one error naming {reason}, nothing stored", out.rc == (2 if usage else 1) and len(out.errors()) == 1 and reason in out.errors()[0] and config_files(config) == before, out.tail())
# a program that does not exist yet (written after adding the project): stored, with one warning now rather than at every plot;
# plot before it ever ran says that no plots are saved yet
for args in (("add", "N", "/nonexistent/def.py"), ("set", "N", "program", "/nonexistent/other.py")):
    out = run(SRP, *args, config=config)
    check(f"srp {' '.join(args)}: stored, one warning that the program does not exist", out.rc == 0 and not out.errors() and sum("does not exist (yet)" in w for w in out.warnings()) == 1 and get(config, "N", "program") == args[-1], out.tail())
out = run(PLOT, "g", "n", "png", config=config)
check("plot of a project that never saved plots: says so", any("No plots are saved for project N yet" in e for e in out.errors()), out.tail())
run(SRP, "remove", "N", config=config)
# a full disk (here: no file may grow): the error, and the projects and settings there are stay
full = config_folder("full")
run(SRP, "add", "K", program("K"), config=full)
run(SRP, "verbosity", "hint", config=full)
kept = config_files(full)
for args in (("add", "U", program("U")), ("verbosity", "debug")):
    out = run("sh", "-c", 'trap "" XFSZ; ulimit -f 0; exec "$@"', "sh", SRP, *args, config=full)
    check(f"srp {args[0]} on a full disk: one error, the configuration stays as it was", out.rc == 1 and len(out.errors()) == 1 and "disk or quota full" in out.text and config_files(full) == kept, out.tail())
before = config_files(config)
out = run(SRP, "add", "C", program("C"), "${HOME}/out", config=config)
check("srp add with a variable in the path stores it as written, expanded by get", out.rc == 0 and get(config, "C", "outdir") == os.path.join(os.environ["HOME"], "out") and "${HOME}/out" in open(os.path.join(config, "projects.info")).read(), out.tail())

out = run("sh", "-c", 'trap "" XFSZ; ulimit -f 0; exec "$@"', "sh", SRP, "add", "U", program("U"), config=config)
check("srp add that cannot be saved does not say that the project is selected", out.rc == 1 and any("Could not save" in e for e in out.errors()) and "Selecting" not in out.text, out.tail())
out = run(SRP, "add", "D", program("D"), config=config)
check("srp add says that the project is selected", out.rc == 0 and out.text.count("Selecting project D.") == 1, out.tail())
run(SRP, "remove", "D", config=config)

# srp add <folder>: the project of a folder as srp init-* makes it, with the name its program gives
CMAKE = "project(x CXX)\n# add_executable(old old.cpp)\nadd_plotting_executable(definePlots\n  SOURCES DefinePlots.cpp\n)\n"
FOLDERS = {
    "python": ({"DefinePlots.py": '# pm = PlotManager("old")\nfrom SciRooPlot import *\npm = PlotManager("thesis")\n', "style.py": "x = 1\n"}, ("thesis", "DefinePlots.py")),
    "cpp": ({"DefinePlots.cpp": '// PlotManager pm("old");\nint main() {\n  PlotManager pm("talk");\n}\n', "CMakeLists.txt": CMAKE}, ("talk", "build/definePlots")),
    "nothing": ({"notes.py": "print(1)\n"}, "No program in folder"),
    "two": ({"a.py": 'pm = PlotManager("a")\n', "b.py": "pm = S.PlotManager('b')\n"}, "Several programs in folder"),
}
for name, (files, want) in FOLDERS.items():
    folder = os.path.join(config_folder(f"folders_{name}"), name)
    os.makedirs(folder)
    for file, text in files.items():
        with open(os.path.join(folder, file), "w") as f:
            f.write(text)
    for i, given in enumerate((folder, folder + "/", name)):
        config = config_folder(f"folders_{name}{i}")
        out = run(SRP, "add", given, config=config, cwd=os.path.dirname(folder))
        if isinstance(want, str):
            check(f"srp add of a folder with {name}: one error, nothing stored", out.rc == 1 and len(out.errors()) == 1 and want in out.errors()[0] and project_names(config) == [], out.tail())
            continue
        project, file = want
        got = (project_names(config), get(config, project, "program"), get(config, project, "outdir"))
        check(f"srp add {given.replace(folder, '<folder>')} ({name}): name, program and output folder", out.rc == 0 and got == ([project], os.path.join(folder, file), os.path.join(folder, "output")), f"{got} {out.tail()}")

# a project folder that moved: srp set names the output folder left at the old place; not for a program in the same folder, nor an output
# folder elsewhere
for i, (output, newProgram, said) in enumerate((("old/output", "new/def.py", True), ("old/output", "old/def2.py", False), ("old/output/", "old/build/def", False), ("elsewhere/output", "new/def.py", False))):
    config = config_folder(f"moved{i}")
    base = config_folder(f"moved_projects{i}")
    run(SRP, "add", "M", os.path.join(base, "old", "def.py"), os.path.join(base, output), config=config)
    out = run(SRP, "set", "M", "program", os.path.join(base, newProgram), config=config)
    warned = [w for w in out.warnings() if "still written to" in w]
    check(f"srp set program {newProgram} with the output folder {output}: {'a' if said else 'no'} warning about it", out.rc == 0 and len(warned) == int(said) and (not said or "srp set M outdir" in warned[0]), out.tail())
config = setup()

# a configuration path with a ~ the shell did not expand (SCIROOPLOT_CONFIG_PATH='~/cfg'): the home folder, as in program and output paths
home = config_folder("home")
out = run(SRP, "add", "T", program("T"), env={"HOME": home, "SCIROOPLOT_CONFIG_PATH": "~/tilde_config"})
check("SCIROOPLOT_CONFIG_PATH='~/cfg' is a folder in the home folder", out.rc == 0 and os.path.isfile(os.path.join(home, "tilde_config", "projects.info")), out.tail())

# a configuration path that cannot be used: a program saves nothing, also not into its current directory
SAVING = """
import ROOT
from SciRooPlot import *
for project in ("R", ""):
    pm = PlotManager(project)
    h = ROOT.TH1D(f"h{project}", "", 4, 0.0, 4.0)
    pm.AddDataSource("mem", h)
    p = Plot("a", "g")
    p[1].AddData(f"h{project}", "mem")
    pm.AddPlot(p)
    if project:
        pm.SaveProject()
"""
for given in ("relative_config", ""):
    cwd = config_folder(f"cwd_{given or 'empty'}")
    out = python(SAVING, cwd=cwd, env={"SCIROOPLOT_CONFIG_PATH": given})
    what = f"SCIROOPLOT_CONFIG_PATH={given!r}"
    check(f"{what}: nothing written into the current directory", not os.listdir(cwd), str(os.listdir(cwd)))
    check(f"{what}: in-memory data and SaveProject refused naming the config path", sum("No valid config path; cannot store the objects of data source mem" in e for e in out.errors()) == 2 and any("No valid config path; cannot save project R" in e for e in out.errors()), out.tail())

# a PlotManager without project given no file: each file operation refused with one error of one wording; with a project but no
# usable config path: naming the config path
UNNAMED = """
from SciRooPlot import *
pm = PlotManager()
pm.SavePlots()
pm.LoadPlots()
pm.SaveDataSources()
pm.LoadDataSources()
pm.SaveProject()
named = PlotManager("U")
named.SavePlots()
named.LoadDataSources()
"""
cwd = config_folder("cwd_unnamed")
out = python(UNNAMED, cwd=cwd, env={"SCIROOPLOT_CONFIG_PATH": ""})
unnamed = [e for e in out.errors() if "No project and no file given; cannot " in e or "No project given; cannot " in e]
check("no project and no file: every file operation refused with one error saying so", len(unnamed) == 5 and len(out.errors()) == 7, out.tail())
check(
    "a project without config path: the file operations name the config path",
    any("No valid config path; cannot save the plots of project U" in e for e in out.errors()) and any("No valid config path; cannot load the data sources of project U" in e for e in out.errors()),
    out.tail(),
)
check("no project and no file: nothing written into the current directory", not os.listdir(cwd), str(os.listdir(cwd)))

# files that cannot be written (a folder in their place): each save returns False with one error naming what and the file, SaveProject
# saves what it can and leaves out its message that the plots were saved; srp ends with exit status 1
WRITING = """
from SciRooPlot import *
pm = PlotManager("W")
pm.Setting("s", 1)
pm.AddDataSource("d", "/nonexistent/d.root")
p = Plot("a", "g")
p[1].AddFunction("x")
pm.AddPlot(p)
print("RESULT", pm.SaveProject(), pm.SavePlots(file=FILE), pm.SaveDataSources(file=FILE))
"""
config = config_folder("config_writing")
run(SRP, "add", "W", program("W"), os.path.join(PROGRAMS, "W", "out"), config=config)
writable = os.path.join(config, "writable.info")
out = python(WRITING.replace("FILE", repr(writable)), config=config)
check("saves that worked return True, SaveProject says that the plots were saved", "RESULT True True True" in out.stdout and "Saved 1 plot" in out.stdout and not out.errors(), out.tail())
blocked = os.path.join(config, "blocked.info")
project = os.path.join(config, "W")
expected = [("the plots", blocked), ("the data sources", blocked)] + [(what, os.path.join(project, name)) for what, name in (("the plots", "plots.info"), ("the data sources", "dataSources.info"), ("the settings", "settings.info"))]
for _, path in expected:
    if os.path.isfile(path):
        os.remove(path)
    os.makedirs(path, exist_ok=True)
out = python(WRITING.replace("FILE", repr(blocked)), config=config)
named = all(sum(f"Could not save {what} to {path}:" in e for e in out.errors()) == 1 for what, path in expected)
check("saves that failed return False, one error each naming what and the file", "RESULT False False False" in out.stdout and named and len(out.errors()) == 5, out.tail())
check("SaveProject that failed leaves out its message that the plots were saved", "Saved 1 plot" not in out.stdout, out.tail())
settings = os.path.join(config, "settings.info")
if os.path.isfile(settings):
    os.remove(settings)
os.makedirs(settings)
out = run(SRP, "verbosity", "warning", config=config)
check("srp of a setting whose file cannot be written: exit 1, an error naming the settings and the file", out.rc == 1 and any(f"Could not save the settings to {settings}:" in e for e in out.errors()), out.tail())

# a configuration folder that cannot be written (read-only; root writes there all the same: the commands then run as nobody): the
# commands changing the projects fail with one error, the projects stay
config = setup()
before = config_files(config)
os.chmod(config, 0o555)
unprivileged = "import os, pwd, sys\nif os.geteuid() == 0:\n    user = pwd.getpwnam('nobody')\n    os.setgroups([])\n    os.setgid(user.pw_gid)\n    os.setuid(user.pw_uid)\nos.execv(sys.argv[1], sys.argv[1:])"
if run(sys.executable, "-c", unprivileged, SRP, "projects", config=config).rc != 0:
    left_out("unprivileged", "a read-only configuration folder")
else:
    for args in (("remove", "B"), ("rename", "B", "C"), ("select", "B")):
        out = run(sys.executable, "-c", unprivileged, SRP, *args, config=config)
        check(f"srp {args[0]} in a read-only configuration folder: exit 1, one error saying the projects cannot be saved, nothing changed", out.rc == 1 and len(out.errors()) == 1 and "Could not save the projects" in out.errors()[0] and config_files(config) == before, out.tail())
os.chmod(config, 0o755)

# removing, renaming, resetting: only SciRooPlot's files
config = setup()
with open(os.path.join(config, "B", "notes.txt"), "w") as f:
    f.write("mine")
out = run(SRP, "rename", "B", "X", config=config)
check("rename refuses a project folder holding other files", out.rc == 1 and "notes.txt" in " ".join(out.errors()) and "B" in project_names(config), out.tail())
out = run(SRP, "remove", "B", config=config)
check("remove keeps a project folder holding other files (and warns), removes the project", out.rc == 0 and project_names(config) == ["A"] and os.path.isfile(os.path.join(config, "B", "notes.txt")) and not os.path.exists(os.path.join(config, "B", "plots.info")) and out.warnings(), out.tail())
config = setup()
out = run(SRP, "reset", config=config)
check(
    "reset removes every project and its folder, programs stay, one line per project",
    out.rc == 0 and project_names(config) == [] and not os.path.exists(os.path.join(config, "A")) and os.path.exists(program("A")) and "- removed project A (its code is kept)" in out.stdout and "- removed project B (its code is kept)" in out.stdout,
    out.tail(),
)
config = setup()
out = run(SRP, "remove", "A", config=config)
check("remove says what it removed", out.rc == 0 and "Removed project A" in out.stdout, out.tail())
config = setup()
shutil.rmtree(os.path.join(PROGRAMS, "B"))
out = run(SRP, "clean", config=config)
check("clean removes the projects whose program folder is gone, and only those", out.rc == 0 and project_names(config) == ["A"], out.tail())
check("clean names the program that is gone and how to register the project again", "- removed project B: there is no " in out.stdout and "srp add registers it again" in out.stdout, out.tail())
program("B")
# a C++ project whose build folder was deleted: its sources (the CMakeLists.txt above the build folder) are still there
config = setup()
built = os.path.join(PROGRAMS, "cpp", "build", "definePlots")
os.makedirs(os.path.dirname(built))
open(os.path.join(PROGRAMS, "cpp", "CMakeLists.txt"), "w").close()
run(SRP, "add", "cpp", built, config=config)
shutil.rmtree(os.path.dirname(built))
out = run(SRP, "clean", config=config)
check("clean keeps a C++ project whose build folder is gone while its sources are there", out.rc == 0 and project_names(config) == ["A", "B", "cpp"], out.tail())
os.remove(os.path.join(PROGRAMS, "cpp", "CMakeLists.txt"))
out = run(SRP, "clean", config=config)
check("clean removes it once its CMakeLists.txt is gone too", out.rc == 0 and project_names(config) == ["A", "B"], out.tail())

# concurrent registration
config = config_folder("config_concurrent")
procs = [subprocess.Popen([SRP, "add", f"p{i}", program("A")], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=dict(os.environ, SCIROOPLOT_CONFIG_PATH=config)) for i in range(12)]
for proc in procs:
    proc.wait()
check("12 srp add at the same time: all registered", project_names(config) == sorted(f"p{i}" for i in range(12)), f"{project_names(config)}")
# a program saving its project while srp commands change projects, properties and settings
config = setup()
out = python(
    f"""
import subprocess
from SciRooPlot import *
pm = PlotManager("A")
pm.Setting("var", "")
pm.Setting("user", "")
for args in (["add", "D", {program("D")!r}], ["set", "A", "user", "x"], ["select", "D"], ["verbosity", "warning"]):
    subprocess.run([{SRP!r}, *args], capture_output=True)
pm.SetOutputDirectory({os.path.join(PROGRAMS, "A", "out2")!r})
pm.SaveProject()
""",
    config=config,
)
settings = open(os.path.join(config, "settings.info")).read()
ok = project_names(config) == ["A", "B", "D"] and get(config, "A", "user") == "x" and get(config, "A", "outdir") == os.path.join(PROGRAMS, "A", "out2")
check("SaveProject keeps the projects, properties, selection and settings changed meanwhile", ok and "verbosity warning" in settings and "@current D" in open(os.path.join(config, "projects.info")).read(), out.tail() + str(project_names(config)))

# a program run before srp add saves its definitions, but registers nothing; srp add then takes them
config = config_folder("config_early")
out = python(
    """
from SciRooPlot import *
pm = PlotManager("early")
pm.AddBasePlot(PlotManager.MakeBasePlot("1d"))
plot = Plot("p", "g", "1d")
plot[1].AddFunction("x")
pm.AddPlot(plot)
pm.SaveProject()
""",
    config=config,
)
confdir = run(SRP, "confdir", "early", config=config)
check("a program before srp add registers nothing, its folder is known", project_names(config) == [] and confdir.rc == 0 and os.path.isfile(os.path.join(confdir.stdout.strip(), "plots.info")), out.tail() + confdir.tail())
run(SRP, "add", "early", program("early"), config=config)
listing = run(os.path.join(os.path.dirname(SRP), "plot"), "g", "p", "list", config=config)
check("srp add afterwards uses the saved definitions", listing.rc == 0 and " - p from group g" in listing.stdout, listing.tail())

# rename moves the in-memory data with the project, also when the program reached the configuration through a symlink
config = config_folder("config_memory")
link = os.path.join(os.path.dirname(config), "config_memory_link")
os.symlink(config, link)
run(SRP, "add", "mem", program("mem"), os.path.join(PROGRAMS, "mem", "out"), config=config)
out = python(
    """
import ROOT
from SciRooPlot import *
pm = PlotManager("mem")
pm.AddBasePlot(PlotManager.MakeBasePlot("1d"))
h = ROOT.TH1D("h", "", 4, 0, 4)
h.Fill(1)
pm.AddDataSource("memory", h)
plot = Plot("p", "g", "1d")
plot[1].AddData("h", "memory")
pm.AddPlot(plot)
pm.SaveProject()
""",
    config=link,
)
out = run(SRP, "rename", "mem", "moved", config=config)
sources = open(os.path.join(config, "moved", "dataSources.info")).read()
made = run(os.path.join(os.path.dirname(SRP), "plot"), "g", "p", "root+", config=config)
check("rename says what to change in which program", 'PlotManager("moved")' in out.text and get(config, "moved", "program") in out.text, out.tail())
check("rename: the in-memory data moves with the project", out.rc == 0 and os.path.join(config, "moved", "UserData.root") in sources and made.rc == 0 and not made.errors(), sources + made.tail())
# the program changed and run before srp rename: the definitions it saved under the new name are no other project; a folder with files of
# someone else is left alone
config = config_folder("renamed_after_run")
for name in ("early", "late"):
    python(f"from SciRooPlot import *\npm = PlotManager('{name}')\npm.SaveProject()", config=config)
run(SRP, "add", "early", program("A"), config=config)
out = run(SRP, "rename", "early", "late", config=config)
check("rename to a name the program saved its definitions under before: done", out.rc == 0 and project_names(config) == ["late"] and os.path.isfile(os.path.join(config, "late", "plots.info")) and not os.path.exists(os.path.join(config, "early")), out.tail())
os.makedirs(os.path.join(config, "own"))
with open(os.path.join(config, "own", "notes.txt"), "w") as notes:
    notes.write("mine")
out = run(SRP, "rename", "late", "own", config=config)
check(
    "rename to a name whose folder holds other files: refused, nothing changed", out.rc == 1 and "already exists" in out.text and project_names(config) == ["late"] and os.path.isfile(os.path.join(config, "own", "notes.txt")) and os.path.isfile(os.path.join(config, "late", "plots.info")), out.tail()
)
unregistered = config_folder("unregistered")
saved = python("from SciRooPlot import *\npm = PlotManager('unreg')\npm.SaveProject()", config=unregistered)
selected = run(SRP, "select", "unreg", config=unregistered)
check("a project saved but not registered: SaveProject and srp select name srp add", "srp add unreg" in saved.text and selected.rc == 1 and len(selected.errors()) == 1 and "not registered" in selected.errors()[0] and "srp add unreg" in selected.errors()[0], saved.tail() + " || " + selected.tail())
for command in (("select", "unreg"), ("projects", "unreg"), ("get", "unreg", "outdir"), ("set", "unreg", "outdir", "/tmp"), ("confdir", "unreg"), ("rename", "unreg", "other")):
    out = run(SRP, *command, config=unregistered)
    if command[0] == "confdir":  # the folder of a saved project is known (env.sh reads its plots.info)
        check("srp confdir of a project saved but not registered gives its folder", out.rc == 0, out.tail())
        continue
    check(f"srp {command[0]} of a project saved but not registered names srp add", out.rc == 1 and len(out.errors()) == 1 and "srp add unreg" in out.errors()[0], out.tail())
# a project folder that is a symlink loop: the file system calls throw, srp ends with one error naming why
config = setup()
shutil.rmtree(os.path.join(config, "A"))
for a, b in (("L1", "L2"), ("L2", "L1"), ("L1", "A")):
    os.symlink(os.path.join(config, a), os.path.join(config, b))
out = run(SRP, "projects", "A", config=config)
check("srp projects of a project whose folder is a symlink loop: exit 1, one error naming the loop", out.rc == 1 and len(out.errors()) == 1 and "symbolic links" in out.errors()[0], out.tail())
# writing plots without an output folder: in a project the error names srp set, without one SetOutputDirectory
for project, wanted in (("withproj", "srp set withproj outdir <folder>"), ("", "SetOutputDirectory")):
    code = f"from SciRooPlot import *\npm = PlotManager({project!r})\npm.AddBasePlot(PlotManager.MakeBasePlot('1d'))\np = Plot('p', 'g', '1d')\np[1]['X'].SetRange(0, 1)\np[1]['Y'].SetRange(0, 1)\npm.AddPlot(p)\npm.GeneratePlots('png')"
    out = python(code, config=config_folder(f"no_outdir_{project or 'none'}"))
    check(f"no output folder {'in a project' if project else 'without a project'}: the error names {wanted}", len(out.errors()) == 1 and wanted in out.errors()[0], out.tail())
# SCIROOPLOT_PROJECT: the current project of one process, the selection untouched
config = setup()
os.remove(os.path.join(config, "B", "plots.info"))  # then plot names the project it uses
before = config_files(config)
override = {"SCIROOPLOT_PROJECT": "B"}
check("SCIROOPLOT_PROJECT: @current is that project", run(SRP, "get", "@current", "program", config=config, env=override).stdout.strip() == program("B") and get(config, "@current", "program") == program("A"))
out = run(PLOT, ".+", ".+", "list", config=config, env=override)
check("SCIROOPLOT_PROJECT: plot uses that project", "No plots are saved for project B" in out.text, out.tail())
check("SCIROOPLOT_PROJECT: the configuration is left as it was", config_files(config) == before)
out = run(SRP, "add", "C", program("C"), os.path.join(PROGRAMS, "C", "out"), config=config, env=override)
check("SCIROOPLOT_PROJECT: adding a project leaves the selection alone", out.rc == 0 and "C" in project_names(config) and get(config, "@current", "program") == program("A"), out.tail())
for command in ((SRP, "get", "@current", "program"), (PLOT, ".+", ".+", "list")):
    out = run(*command, config=config, env={"SCIROOPLOT_PROJECT": "nosuch"})
    check(f"SCIROOPLOT_PROJECT naming an unknown project: {os.path.basename(command[0])} fails, the variable named, no fallback to the selected project", out.rc == 1 and "SCIROOPLOT_PROJECT names project 'nosuch'" in out.text and program("A") not in out.stdout, out.tail())
# a projects.info that is a symbolic link: written where it points, the link kept
config = setup()
linkTarget = os.path.join(config_folder("projects_info_elsewhere"), "projects.info")
shutil.move(os.path.join(config, "projects.info"), linkTarget)
os.symlink(linkTarget, os.path.join(config, "projects.info"))
out = run(SRP, "add", "C", program("C"), os.path.join(PROGRAMS, "C", "out"), config=config)
check(
    "a projects.info that is a link: written where it points, the link kept",
    out.rc == 0 and os.path.islink(os.path.join(config, "projects.info")) and "C" in open(linkTarget).read().split() and not [f for f in os.listdir(os.path.dirname(linkTarget)) if f.endswith(".tmp")],
    out.tail(),
)

# ROOT's GUI library starts the interpreter and connects to the display when it is loaded, which takes longer than most commands
if os.path.isdir("/proc/self"):
    out = run(SRP, "get", env={"LD_DEBUG": "files"})
    libraries = {os.path.basename(line.split("file=")[1].split()[0]) for line in out.text.splitlines() if "file=" in line}
    check("srp starts without the libraries of ROOT's windows", any("libCore" in lib for lib in libraries) and not any("libGui" in lib for lib in libraries), out.text[-300:])
finish()

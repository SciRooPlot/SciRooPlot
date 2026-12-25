"""The shell functions of env.sh, in bash and zsh: the script must be sourced; sourced, plot and srp work also in scripts, also where
cd prints (a folder found through CDPATH, a chpwd hook of zsh); sourced again, it adds nothing to PYTHONPATH; another Python importing the module is told which one to use. At the prompt,
plot gets its patterns unexpanded (.* is not a list of dot files), also after && and inside braces after ||, keeps its exit status, and
file globbing works again afterwards, also after plot in a pipeline (in bash also with a PROMPT_COMMAND set later); a variable set in
front of plot (SCIROOPLOT_PROJECT=p plot ..., any other name) is used for that plot and its program only (also in a pipeline); with
an invalid SCIROOPLOT_VERBOSITY, plot says so once; with
SCIROOPLOT_REPORT, plot removes the report of an earlier run before the program of the project runs, and a relative path names the file
below the folder of the caller for that program too (plot runs it in its own folder), as a relative SCIROOPLOT_OUTDIR; a folder beside a Python program
that cannot be read gives no message. srp leaves no variables of its own in the shell (zsh: none of its pattern matches). srp makes relative program and output paths absolute (add, set),
keeps other values and paths starting with ~ or a variable as written; srp cd goes to the program folder; srp edit opens the sources of
the program (a C++ program: of its CMake source folder, also after its build folder was deleted, else of its own folder), and fails with a message without any; srp cd and srp out of an
unknown project, srp out without an output folder or before it exists fail with a message; srp update of a build configured for
another prefix fails naming srp reinstall, srp update and srp reinstall of an aliBuild installation naming aliBuild; plot shows why srp cannot give the program of the current project. The srp program alone refuses the
commands that need env.sh with exit status 1, unknown commands, a missing command and too many arguments with exit status 2 (as the shell
functions refuse words they cannot take). In zsh without a terminal, env.sh registers the
completion silently also with an insecure directory in fpath. srp info names the version, the installation of the env.sh sourced, the
configuration folder, the current project and the ROOT version. The messages of the shell functions take the colours of srp color, also
with a configuration folder given as ~/... (not expanded by the shell).
Covers: the bash plot alias in compound commands (braces rule), the read-only names of zsh in env.sh."""

import os
import re
import shutil

from srptest import ENV_SCRIPT, ROOT, SHELLS, SOURCE, SRP, check, config_folder, finish, left_out, run, shell

if "zsh" not in SHELLS:
    left_out("zsh", "the checks in zsh")

config = config_folder("config")
folder = config_folder("cwd")
for name in ("a.txt", "b.txt", ".hidden"):
    open(os.path.join(folder, name), "w").close()
program = os.path.join(folder, "prog", "def.py")
os.makedirs(os.path.dirname(program))
with open(program, "w") as f:
    f.write("""from SciRooPlot import *
pm = PlotManager("proj")
pm.AddBasePlot(PlotManager.MakeBasePlot("1d"))
for name in ("p", "q"):
    plot = Plot(name, "g", "1d")
    plot[1].AddFunction("x")
    pm.AddPlot(plot)
pm.SaveProject()
""")
run(SRP, "add", "proj", program, config=config)
other = os.path.join(folder, "other", "def.py")
os.makedirs(os.path.dirname(other))
with open(other, "w") as f:
    f.write("""from SciRooPlot import *
pm = PlotManager("other")
pm.AddBasePlot(PlotManager.MakeBasePlot("1d"))
plot = Plot("r", "h", "1d")
plot[1].AddFunction("x")
pm.AddPlot(plot)
pm.SaveProject()
""")
run(SRP, "add", "other", other, config=config)
seeing = os.path.join(folder, "seeing", "def.py")  # a program that says what it finds in a variable of its environment
os.makedirs(os.path.dirname(seeing))
with open(seeing, "w") as f:
    f.write("""import os
from SciRooPlot import *
print("SEES", os.environ.get("SRPTEST_DATA"))
pm = PlotManager("seeing")
pm.AddBasePlot(PlotManager.MakeBasePlot("1d"))
plot = Plot("s", "g", "1d")
plot[1].AddFunction("x")
pm.AddPlot(plot)
pm.SaveProject()
""")
run(SRP, "add", "seeing", seeing, config=config)
reporting = os.path.join(folder, "reporting", "def.py")  # a program that says which file it takes for the run report
os.makedirs(os.path.dirname(reporting))
with open(reporting, "w") as f:
    f.write("""import os
from SciRooPlot import *
print("REPORTS TO", os.path.abspath(os.environ.get("SCIROOPLOT_REPORT", "")))
print("WRITES TO", os.environ.get("SCIROOPLOT_OUTDIR"))
pm = PlotManager("reporting")
pm.AddBasePlot(PlotManager.MakeBasePlot("1d"))
plot = Plot("s", "g", "1d")
plot[1].AddFunction("x")
pm.AddPlot(plot)
pm.SaveProject()
""")
run(SRP, "add", "reporting", reporting, config=config)
failing = os.path.join(folder, "failing", "def.py")  # a program that fails before it defines a plot
os.makedirs(os.path.dirname(failing))
with open(failing, "w") as f:
    f.write("raise SystemExit(3)\n")
run(SRP, "add", "failing", failing, config=config)
run(SRP, "select", "proj", config=config)

for sh in SHELLS:
    out = run(sh, ENV_SCRIPT)
    check(f"{sh}: env.sh run instead of sourced fails with a message", out.rc != 0 and "must be sourced" in out.text, out.tail())
    out = shell("plot g '.+' list; echo status $?; srp help >/dev/null; echo status $?", sh, config=config)
    check(f"{sh}: sourced in a script, plot and srp work", out.stdout.count("status 0") == 2 and " - p from group g" in out.stdout, out.tail())
    out = shell(f'first="$PYTHONPATH"; source "{ENV_SCRIPT}"; [ "$PYTHONPATH" = "$first" ] && echo same; unset PYTHONPATH; source "{ENV_SCRIPT}"; echo "now $PYTHONPATH"; python3 -c "import SciRooPlot" && echo imported', sh, config=config)
    check(f"{sh}: env.sh sourced again leaves PYTHONPATH as it is, and sets it when it is gone", "same" in out.stdout and "now /" in out.stdout and "imported" in out.stdout, out.tail())
    # a Python of another version finds no compiled module for it: imitated by one that looks for source files only
    other = "import sys; from importlib.machinery import FileFinder, SourceFileLoader; sys.path_hooks[:] = [FileFinder.path_hook((SourceFileLoader, ['.py']))]; sys.path_importer_cache.clear(); import SciRooPlot"
    out = shell(f'python3 -c "{other}"', sh, config=config)
    check(f"{sh}: importing SciRooPlot with another Python names the one to use", out.rc != 0 and "SciRooPlot was built for Python" in out.text and "No module named" not in out.text, out.tail())
    # after another installation, one without its sources (a package) does not take those of the other for its own (srp info, srp update)
    package = config_folder(f"package_{sh}")
    os.makedirs(os.path.join(package, "bin"))
    os.makedirs(os.path.join(package, "share", "scirooplot"))
    for name in ("srp", "plot"):
        open(os.path.join(package, "bin", name), "w").close()
    with open(ENV_SCRIPT) as f:
        text = f.read()
    with open(os.path.join(package, "share", "scirooplot", "env.sh"), "w") as f:
        f.write(re.sub(r'(\[\[ -d )"[^"]*"( \]\]; then\n +export SCIROOPLOT_SOURCE_DIR)', r'\1"/none"\2', text))
    out = shell(f'source "{package}/share/scirooplot/env.sh"; echo "root=$SCIROOPLOT_ROOT source=${{SCIROOPLOT_SOURCE_DIR-none}}"', sh, config=config, env={"SCIROOPLOT_SOURCE_DIR": "/tmp"})
    check(f"{sh}: env.sh of a package sourced after that of a source installation: no source directory", f"root={package} source=none" in out.stdout, out.tail())
    # a cd that prints: bash and zsh name a folder found through CDPATH, zsh also runs the chpwd hook (e.g. one listing the new folder)
    envDir = os.path.dirname(ENV_SCRIPT)
    printing = f'CDPATH=.; source "{os.path.basename(envDir)}/env.sh"; echo "root=$SCIROOPLOT_ROOT cdpath=$CDPATH"; plot g p list'
    out = shell(printing, sh, config=config, cwd=os.path.dirname(envDir))
    root = os.path.dirname(os.path.dirname(envDir))
    check(f"{sh}: env.sh sourced by a relative path with CDPATH set finds its installation", f"root={root} cdpath=." in out.stdout and " - p from group g" in out.stdout and not out.errors(), out.tail())
    if sh == "zsh":
        out = shell(f'chpwd() {{ echo HOOK; }}; source "{ENV_SCRIPT}"; echo "root=$SCIROOPLOT_ROOT"; plot g p list', sh, config=config, cwd=folder)
        check("zsh: with a chpwd hook that prints, env.sh finds its installation and plot runs without the output of the hook", f"root={root}" in out.stdout and " - p from group g" in out.stdout and "HOOK" not in out.text and not out.errors(), out.tail())
    # the report of an earlier run is gone also when the program of the project fails, before any plot is made
    report = os.path.join(folder, f"report_{sh}.json")
    out = shell(f'echo "{{}}" > "{report}"; SCIROOPLOT_REPORT="{report}" SCIROOPLOT_PROJECT=failing plot g p list; echo status $?', sh, config=config, cwd=folder)
    check(f"{sh}: plot of a project whose program fails leaves no run report of an earlier run", "status 0" not in out.stdout and "status" in out.stdout and not os.path.exists(report), out.tail())
    # a file that is no report (a table, the program itself) is not replaced by one
    table = os.path.join(folder, f"table_{sh}.csv")
    with open(table, "w") as f:
        f.write("x,y\n1,2\n")
    out = shell(f'SCIROOPLOT_OUTDIR="{folder}/tables" SCIROOPLOT_REPORT="{table}" SCIROOPLOT_PROJECT=reporting plot g s png; echo status $?', sh, config=config, cwd=folder)
    check(f"{sh}: SCIROOPLOT_REPORT naming a file that is no report leaves it alone and says so", open(table).read() == "x,y\n1,2\n" and "status 0" in out.stdout and out.stderr.count("must end in .json") == 1, out.tail())
    # an invalid verbosity: said once by plot, not by each program it runs (srp for the project, its program, the plot program)
    out = shell('rm -f "$(srp confdir reporting)/plots.info"; export SCIROOPLOT_VERBOSITY=loud; SCIROOPLOT_PROJECT=reporting plot g s list; echo "kept $SCIROOPLOT_VERBOSITY"', sh, config=config, cwd=folder)
    said = out.text.count("Ignoring invalid SCIROOPLOT_VERBOSITY 'loud'")
    check(f"{sh}: plot reports an invalid SCIROOPLOT_VERBOSITY once and leaves the variable of the shell as it is", said == 1 and "REPORTS TO" in out.stdout and " - s from group g" in out.stdout and "kept loud" in out.stdout, f"{said} times: {out.tail()}")
    # a relative report file is the one below the folder plot is called from, also for the program plot runs in the folder of the program
    out = shell(f'rm -f "$(srp confdir reporting)/plots.info"; SCIROOPLOT_REPORT=report_{sh}_relative.json SCIROOPLOT_PROJECT=reporting plot g s list', sh, config=config, cwd=folder)
    check(f"{sh}: a relative SCIROOPLOT_REPORT names the file below the folder of the caller for the program of the project too", f"REPORTS TO {os.path.join(folder, f'report_{sh}_relative.json')}\n" in out.stdout + "\n", out.tail())
    # a relative output folder likewise; one starting with ~ or a variable stays as it is (the program expands it)
    for given, seen in (("out", os.path.join(folder, "out")), ("/tmp/out", "/tmp/out"), ("~/out", "~/out"), ("$HOME/out", "$HOME/out"), ("", "")):
        out = shell(f'rm -f "$(srp confdir reporting)/plots.info"; SCIROOPLOT_OUTDIR=\'{given}\' SCIROOPLOT_PROJECT=reporting plot g s list', sh, config=config, cwd=folder)
        check(f"{sh}: SCIROOPLOT_OUTDIR={given!r} is {seen!r} for the program of the project", f"WRITES TO {seen}\n" in out.stdout + "\n", out.tail())
    if sh == "zsh":
        # zsh fills match, mbegin and mend at a =~ that matches (srp add, here refused): they stay in the function (warn_create_global tells otherwise)
        out = shell(f'setopt warn_create_global; srp add proj "{program}"; echo "left ${{+match}}${{+mbegin}}${{+mend}}${{+MATCH}}"', sh, config=config, cwd=folder)
        check("zsh: srp leaves no variables of its pattern matches in the shell, no warning under warn_create_global", "left 0000" in out.stdout and "created globally" not in out.text, out.tail())
    # a folder beside the program that cannot be read (root reads it all the same)
    closed = os.path.join(folder, "prog", "closed")
    os.makedirs(closed)
    os.chmod(closed, 0)
    if os.access(closed, os.R_OK):
        left_out("unprivileged", f"{sh}: a folder that cannot be read beside the program")
    else:
        out = shell("plot g p list; echo status $?", sh, config=config)
        check(f"{sh}: plot of a Python project beside a folder that cannot be read: no message about the folder", "status 0" in out.stdout and " - p from group g" in out.stdout and "denied" not in out.text, out.tail())
    os.chmod(closed, 0o755)
    os.rmdir(closed)

    # typed at the prompt
    typed = """cd {folder}
plot .* .* list
echo glob *.txt
true && plot g .* list
false || {{ plot .* q list; }}
plot nosuch .* list; echo status $?
plot g p list | cat
echo glob *.txt
SCIROOPLOT_PROJECT=other plot .* .* list
plot g p list
SCIROOPLOT_PROJECT=other plot .* .* list | cat
\\plot g p list
""".format(folder=folder)
    out = shell(typed, sh, config=config, typed=True)
    lines = out.stdout.splitlines()
    plotted = [line for line in lines if line.startswith(" - ")]
    globs = [line for line in lines if line.startswith("glob ")]
    check(f"{sh}: plot .* .* at the prompt gets the patterns unexpanded", plotted[:2] == [" - p from group g", " - q from group g"], out.tail())
    check(f"{sh}: plot after && and in braces after || gets the patterns unexpanded", plotted[2:5] == [" - p from group g", " - q from group g", " - q from group g"], f"{plotted}")
    check(f"{sh}: plot keeps its exit status", "status 1" in lines, out.tail())
    check(f"{sh}: a variable set in front of plot is used for that plot only", plotted[6:8] == [" - r from group h", " - p from group g"], f"{plotted}")
    check(f"{sh}: a variable set in front of plot in a pipeline is not used by a later plot without the alias", plotted[8:] == [" - r from group h", " - p from group g"], f"{plotted}")
    check(f"{sh}: globbing works after plot, also after plot in a pipeline", globs == ["glob a.txt b.txt"] * 2, f"{globs}")
    check(f"{sh}: no errors at the prompt", not [line for line in out.stderr.splitlines() if "rror" in line or "not found" in line or "read-only" in line], out.stderr[-300:])

    # any variable set in front of plot reaches the program of the project (run again: it is newer than its plots), for that plot only
    typed = """cd {folder}
export SCIROOPLOT_PROJECT=seeing SRPTEST_KEPT=shell
touch {seeing}; SRPTEST_DATA=front SRPTEST_KEPT=changed plot g s list
echo left ${{SRPTEST_DATA-nothing}} $SRPTEST_KEPT
touch {seeing}; SRPTEST_DATA=piped plot g s list | cat
echo left ${{SRPTEST_DATA-nothing}} $SRPTEST_KEPT
touch {seeing}; plot g s list
echo glob *.txt
""".format(folder=folder, seeing=seeing)
    out = shell(typed, sh, config=config, typed=True)
    lines = out.stdout.splitlines()
    seen = [line for line in lines if line.startswith("SEES ")]
    check(f"{sh}: a variable of any name set in front of plot reaches the program, also in a pipeline", seen[:2] == ["SEES front", "SEES piped"], f"{seen} {out.tail()}")
    check(f"{sh}: a variable set in front of plot is gone after it, one of the shell has its value again", [line for line in lines if line.startswith("left ")] == ["left nothing shell"] * 2 and seen[2:] == ["SEES None"], f"{lines}")
    check(f"{sh}: globbing works after plots with variables in front", "glob a.txt b.txt" in lines, out.tail())
    if sh == "bash":
        # bash turns globbing on again at the prompt: also when PROMPT_COMMAND was set anew after env.sh was sourced
        out = shell(f"cd {folder}\nPROMPT_COMMAND='true'\nplot g p list | cat\necho glob *.txt\n", sh, config=config, typed=True)
        check("bash: globbing works after plot in a pipeline with a PROMPT_COMMAND set after env.sh was sourced", "glob a.txt b.txt" in out.stdout.splitlines(), out.tail())

    # relative paths of srp add and srp set
    cfg = config_folder(f"config_paths_{sh}")
    os.makedirs(os.path.join(cfg, "rel"))
    with open(os.path.join(cfg, "rel", "settings.info"), "w") as f:  # as saved by a program declaring two text settings
        f.write('var\n{\n    type text\n    default ""\n}\nnote\n{\n    type text\n    default ""\n}\n')
    out = shell(
        """srp add rel prog/def.py out >/dev/null
srp get rel program; srp get rel outdir
srp set rel program other/def.py; srp set rel outdir out2; srp set rel var some/thing; srp set rel note '~/x'
srp get rel program; srp get rel outdir; srp get rel var
grep note "$SCIROOPLOT_CONFIG_PATH/projects.info" """,
        sh,
        config=cfg,
        cwd=folder,
    )
    want = [f"{folder}/prog/def.py", f"{folder}/out", f"{folder}/other/def.py", f"{folder}/out2", "some/thing"]
    check(f"{sh}: srp add and set make relative program and output paths absolute, nothing else", out.stdout.splitlines()[:5] == want and "~/x" in out.stdout, out.tail())

    # srp cd and srp out
    out = shell("srp cd proj && pwd; srp cd nosuch; echo status $?; srp out proj; echo status $?", sh, config=config, cwd=folder)
    lines = out.stdout.splitlines()
    check(f"{sh}: srp cd goes to the program folder", lines[:1] == [os.path.dirname(program)], out.tail())
    said = [line for line in out.stderr.splitlines() if line.strip()]
    check(f"{sh}: srp cd of an unknown project fails with one message", "status 1" in lines[1:2] and len(said) == 2 and "Could not find project nosuch" in said[0], out.tail())
    check(f"{sh}: srp out without an output folder fails with a message", lines[2:3] == ["status 1"] and "has no output folder" in out.stderr, out.tail())
    out = shell("srp out nosuch; echo status $?; pwd", sh, config=config, cwd=folder)
    said = [line for line in out.stderr.splitlines() if line.strip()]
    check(f"{sh}: srp out of an unknown project fails with one message, the folder kept", out.stdout.splitlines() == ["status 1", os.path.realpath(folder)] and len(said) == 1 and "Could not find project nosuch" in said[0], out.tail())
    for command in ("cd", "edit", "out"):
        out = shell(f"srp {command} proj junk; echo status $?", sh, config=config, cwd=folder)
        check(f"{sh}: srp {command} with a word after the project is refused, exit status 2", "status 2" in out.stdout and f"Too many arguments for srp {command}" in out.stderr, out.tail())
    # the messages of env.sh follow the verbosity as those of the programs do: none at silent
    out = shell("srp cd proj junk; echo status $?", sh, config=config, cwd=folder, env={"SCIROOPLOT_VERBOSITY": "silent"})
    check(f"{sh}: a refusal of env.sh at verbosity silent: the status alone", "status 2" in out.stdout and not out.stderr.strip(), out.tail())
    out = shell("srp update junk; echo status $?; srp cd; echo status $?", sh, config=config_folder(f"no_project_{sh}"), cwd=folder)
    said = [line for line in out.stderr.splitlines() if line.strip()]
    check(f"{sh}: srp update with an unknown argument is refused (exit status 2), nothing run", out.stdout.splitlines()[:1] == ["status 2"] and "takes no arguments" in out.stderr and "install.sh" not in out.stderr, out.tail())
    check(f"{sh}: srp cd without a selected project: one message saying so", out.stdout.splitlines()[1:2] == ["status 1"] and len(said) == 2 and "No project selected" in said[1], out.tail())
    # the messages of the shell functions take the colours of srp color, also from a config folder given with a ~ the shell did not expand
    # (the output of the tests is read without colour codes: the message is read from a file)
    said = os.path.join(config_folder(f"colours_{sh}"), "said.txt")
    out = shell(f'srp color off; srp update junk > "{said}" 2>&1', sh, env={"SCIROOPLOT_CONFIG_PATH": f"~/tilde_{sh}"}, cwd=folder)
    with open(said) as f:
        written = f.read()
    check(f"{sh}: a message of the shell functions without colours after srp color off (config folder ~/...)", "[ ERR  ] The command srp update takes no arguments." in written and "\x1b" not in written, repr(written) + out.tail())
    # srp update of a source installation whose build directory is configured for another prefix: the installer's advice works from srp
    fake = config_folder(f"fake_source_{sh}")
    os.makedirs(os.path.join(fake, "scripts"))
    os.makedirs(os.path.join(fake, "build"))
    shutil.copy(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "scripts", "install.sh"), os.path.join(fake, "scripts", "install.sh"))
    with open(os.path.join(fake, "CMakeLists.txt"), "w") as f:
        f.write("project(SciRooPlot)\n")
    with open(os.path.join(fake, "build", "CMakeCache.txt"), "w") as f:
        f.write("CMAKE_INSTALL_PREFIX:PATH=/other/prefix\n")
    os.makedirs(os.path.join(fake, "prefix"))
    out = shell(f"SCIROOPLOT_SOURCE_DIR={fake}; SCIROOPLOT_ROOT={fake}/prefix; srp update; echo status $?", sh, config=config_folder(f"fake_update_{sh}"), cwd=folder)
    check(f"{sh}: srp update into another prefix than configured: fails, naming srp reinstall", "status 1" in out.stdout and "srp reinstall" in out.text, out.tail())
    # with a Homebrew that does not know SciRooPlot (its error is not shown), a source installation is updated by the installer, also from its own folder
    brew = config_folder(f"brew_{sh}")
    with open(os.path.join(brew, "brew"), "w") as f:
        f.write('#!/bin/sh\n[ $# = 1 ] && { echo /opt/nobrew; exit 0; }\necho "BREW $*" >&2\nexit 1\n')
    os.chmod(os.path.join(brew, "brew"), 0o755)
    out = shell(f"SCIROOPLOT_SOURCE_DIR={fake}; SCIROOPLOT_ROOT={fake}/prefix; cd {fake}/prefix; srp update; echo status $?", sh, config=config_folder(f"brew_update_{sh}"), env={"PATH": f"{brew}:{os.environ['PATH']}"})
    same = shell(f"SCIROOPLOT_SOURCE_DIR={fake}; SCIROOPLOT_ROOT=/opt/nobrew; cd {fake}/prefix; srp update; echo status $?", sh, config=config_folder(f"brew_same_{sh}"), env={"PATH": f"{brew}:{os.environ['PATH']}"})
    check(f"{sh}: srp update of a source installation in the prefix of a Homebrew without SciRooPlot runs the installer", "BREW" not in same.text and "configured for another install prefix" in same.text, same.tail())
    check(f"{sh}: srp update of a source installation beside a Homebrew without SciRooPlot runs the installer, no word of brew", "BREW" not in out.text and "configured for another install prefix" in out.text, out.tail())
    # an installation made by aliBuild (the module file of the alidist recipe in it) is left to aliBuild
    os.makedirs(os.path.join(fake, "alibuild", "etc", "modulefiles"))
    open(os.path.join(fake, "alibuild", "etc", "modulefiles", "SciRooPlot"), "w").close()
    for command in ("update", "reinstall"):
        out = shell(f"SCIROOPLOT_SOURCE_DIR={fake}; SCIROOPLOT_ROOT={fake}/alibuild; srp {command}; echo status $?", sh, config=config_folder(f"alibuild_{command}_{sh}"), cwd=folder)
        check(f"{sh}: srp {command} of an aliBuild installation: fails, naming aliBuild, the installer not run", "status 1" in out.stdout and "aliBuild build SciRooPlot" in out.text and "srp reinstall" not in out.text, out.tail())
    # plot of a project whose program path names a variable not set in this shell: srp's reason is shown, not only plot's
    cfg = config_folder(f"unset_variable_{sh}")
    open(os.path.join(folder, "var_def.py"), "w").close()
    out = shell(f"SRPVAR={folder}; export SRPVAR; srp add varproj '$SRPVAR/var_def.py' out >/dev/null; srp select varproj >/dev/null; unset SRPVAR; plot g p print", sh, config=cfg, cwd=folder)
    check(f"{sh}: plot of a program path with a variable not set: the reason is shown", "SRPVAR" in out.stderr and "is not set" in out.stderr, out.tail())
    run(SRP, "set", "proj", "outdir", os.path.join(folder, "notyet"), config=config)
    out = shell("srp out proj; echo status $?", sh, config=config)
    check(f"{sh}: srp out before the output folder exists fails with a message", out.stdout.strip() == "status 1" and "does not exist yet" in out.stderr, out.tail())
    run(SRP, "unset", "proj", "outdir", config=config)

# srp edit opens the sources of the program: the .py files of its folder, for a C++ program those of the source folder of its CMake
# build, else of its own folder (not those of neighbouring folders); without source files it says so
stub = config_folder("opener")
for opener in ("open", "xdg-open"):  # macOS opens with open, Linux with xdg-open: neither may reach the real one (it opens windows)
    with open(os.path.join(stub, opener), "w") as f:
        f.write('#!/bin/sh\necho "OPENED $*"\n')
    os.chmod(os.path.join(stub, opener), 0o755)
tree = config_folder("edit")
for path in ("py/def.py", "py/helper.py", "cpp/main.cpp", "cpp/build/prog", "loose/prog/prog", "loose/prog/main.cpp", "loose/other/a.cpp", "gone/main.cpp", "gone/CMakeLists.txt"):
    os.makedirs(os.path.join(tree, os.path.dirname(path)), exist_ok=True)
    open(os.path.join(tree, path), "w").close()
for path in ("cpp/build/prog", "loose/prog/prog"):
    os.chmod(os.path.join(tree, path), 0o755)
with open(os.path.join(tree, "cpp", "build", "CMakeCache.txt"), "w") as f:
    f.write(f"CMAKE_HOME_DIRECTORY:INTERNAL={os.path.join(tree, 'cpp')}\n")
edits = {"py/def.py": ("py/def.py", "py/helper.py"), "cpp/build/prog": ("cpp/main.cpp",), "loose/prog/prog": ("loose/prog/main.cpp",), "gone/build/prog": ("gone/main.cpp",)}  # gone/build: deleted
editConfig = config_folder("config_edit")
for k, program in enumerate(edits):
    run(SRP, "add", f"e{k}", os.path.join(tree, program), config=editConfig)
os.makedirs(os.path.join(tree, "bare"), exist_ok=True)
open(os.path.join(tree, "bare", "prog"), "w").close()
os.chmod(os.path.join(tree, "bare", "prog"), 0o755)
run(SRP, "add", f"e{len(edits)}", os.path.join(tree, "bare", "prog"), config=editConfig)
for sh in SHELLS:
    for k, (program, wanted) in enumerate(edits.items()):
        out = shell(f"srp edit e{k}", sh, config=editConfig, env={"PATH": f"{stub}:{os.environ['PATH']}"})
        # open gets all files in one call, xdg-open one call per file
        opened = sorted(os.path.relpath(os.path.normpath(path), tree) for line in out.stdout.splitlines() if line.startswith("OPENED ") for path in line.split()[1:])
        check(f"{sh}: srp edit of {program} opens the sources of the program", opened == sorted(wanted), f"{opened} {out.tail()}")
    # a program without source files next to it: an error saying so, nothing opened
    out = shell(f"srp edit e{len(edits)}; echo status $?", sh, config=editConfig, env={"PATH": f"{stub}:{os.environ['PATH']}"})
    check(f"{sh}: srp edit of a program without sources says so", "OPENED" not in out.stdout and "status 0" not in out.stdout and "No source files found" in out.stderr, out.tail())

# an insecure directory in fpath (group or world writable, as Homebrew's on macOS): compinit cannot ask without a terminal
if "zsh" in SHELLS:
    insecure = config_folder("fpath_insecure")
    os.chmod(insecure, 0o777)
    default = run("zsh", "-f", "-c", "print -r -- $FPATH").stdout.strip()
    out = shell("print -r -- $_comps[plot]", "zsh", config=config, interactive=True, env={"FPATH": f"{insecure}:{default}"})
    check("zsh: without a terminal and with an insecure directory in fpath, env.sh registers the completion silently", out.stdout.strip() == "_plot_completions_zsh" and not out.stderr.strip(), out.tail())

# srp info: the installation of the env.sh sourced, the configuration folder and project, the version and the ROOT found at build time
version = re.search(r"^\s*VERSION (\S+)", open(os.path.join(SOURCE, "CMakeLists.txt")).read(), re.MULTILINE).group(1)
infoConfig = config_folder("info_config")
for sh in SHELLS:
    out = shell("srp info; echo prefix=$SCIROOPLOT_ROOT", sh, config=infoConfig)
    text = out.stdout
    rows = {m.group(1): m.group(2).strip() for m in re.finditer(r"^\s*\|?\s+(prefix|folder|current project|ROOT)\s{2,}(.*)$", text, re.MULTILINE)}
    sourced = re.search(r"^prefix=(.*)$", text, re.MULTILINE)
    ok = out.rc == 0 and f"SciRooPlot {version}" in text and sourced and rows.get("prefix") == sourced.group(1) and rows.get("folder") == f"{infoConfig}  (SCIROOPLOT_CONFIG_PATH)"
    ok = ok and rows.get("current project") == "none" and rows.get("ROOT", "").split()[:1] == [ROOT.gROOT.GetVersion().replace("/", ".")]
    check(f"{sh}: srp info names the version, the installation sourced, the configuration folder, no current project and the ROOT version", ok, f"{rows} | {out.tail()}")

# the srp program alone
for args, message in (
    (("init-py", "x"), "Source environment script"),
    (("cd",), "Source environment script"),
    (("nosuch",), "Unknown command nosuch"),
    ((), "Not enough arguments"),
    (("set", "proj", "x", "two", "words"), "Too many arguments"),
    (("remove", "proj", "junk"), "Too many arguments for srp remove"),
    (("help", "junk"), "Too many arguments for srp help"),
    (("plotmode", "png", "junk"), "Too many arguments for srp plotmode"),
):
    out = run(SRP, *args, config=config)
    status = 1 if message.startswith("Source") else 2  # a command line srp cannot take: exit status 2
    check(f"srp {' '.join(args) or '(nothing)'} without env.sh: exit {status}, {message}", out.rc == status and len(out.errors()) == 1 and message in out.errors()[0], out.tail())
# a configuration folder that is a file: one error naming it, for every command
notFolder = os.path.join(config_folder("not_a_folder"), "file")
open(notFolder, "w").close()
out = run(SRP, "help", config=notFolder)
check("srp with a file as configuration folder: exit 1, one error naming it", out.rc == 1 and len(out.errors()) == 1 and f"The config folder {notFolder} cannot be used" in out.errors()[0], out.tail())
# in a folder that was deleted meanwhile (also one made again under its name) plot and srp say so, where ROOT aborts
for sh in SHELLS:
    gone = os.path.join(folder, f"gone_{sh}")
    for again in ("", f"mkdir {gone}; "):
        out = shell(f"mkdir -p {gone}; cd {gone}; rmdir {gone}; {again}srp projects; echo status $?; plot g p list; echo status $?; cd {folder}; plot g p list", sh, config=config)
        check(
            f"{sh}: srp and plot name the folder of the terminal that was deleted{' and made again' if again else ''}, and work after a cd",
            out.stdout.count("status 1") == 2 and out.stderr.count(f"The folder of this terminal ({gone}) was deleted") == 2 and "LLVM" not in out.text and " - p from group g" in out.stdout,
            out.tail(),
        )
finish()

"""plot (the shell function of env.sh) runs the program of the current project before plotting exactly when its stored definitions are
older than the program, than a Python file next to it or one folder below (a module it imports), or, for a C++ program in a CMake build
folder, than the program rebuilt from changed sources, when one of these files holds something else than at the last run (one put back from
an older backup, or saved while the program ran), or when srp set gave a setting the program declares another value or the project another program; never when
nothing changed, only other files did or a setting was set to the value it had. It then plots what the program
saved. A failing program stops plot with a non-zero exit status before anything is plotted; a program that saved another project's
definitions is named in a warning (once: the plot program run by plot does not warn again); a missing program is named in a warning
and the stored definitions are used (a C++ program whose build folder was deleted beside its sources: with the commands that build it
again, and srp cd goes to the sources); several plot commands called at once after a change of a C++ program all plot what it saves; a program run by hand (not by plot) says what it saved and how the plots are made (with
SCIROOPLOT_PROJECT naming another project: that variable, not srp select), and plot names the folder of the files it wrote. In bash
and zsh.
The program plot called directly (a script, xvfb-run) runs nothing and warns that the definitions may be outdated exactly when the
program is newer than them (a changed program or setting); never when nothing changed or only other files did.
A C++ program built with the headers of another version of SciRooPlot is built from scratch, whatever the dates of the headers.
Covers: a changed imported module, a changed setting, C++ program in a build folder other than build/, program of another
project, failing program, C++ program after an update of the package."""

import os
import shutil
import time

from srptest import PLOT, PREFIX, SHELLS, SRP, cases, check, config_folder, describe, finish, left_out, run, shell

if "zsh" not in SHELLS:
    left_out("zsh", "the checks in zsh")

PYTHON = """import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from SciRooPlot import *
from helper import LABEL
from sub.deeper import EXTRA
pm = PlotManager({project!r})
LEVEL = pm.Setting("level", "low", "", ["low", "high"])
pm.AddBasePlot(PlotManager.MakeBasePlot("1d"))
plot = Plot("p", "g", "1d")
plot[1].AddFunction("x", LABEL + EXTRA + LEVEL)
pm.AddPlot(plot)
pm.SaveProject()
"""
CHANGES = {
    "none": (None, False),
    "program": ("def.py", True),
    "module": ("helper.py", True),
    "module_below": ("sub/deeper.py", True),
    "data_file": ("notes.txt", False),
    "module_two_below": ("sub/subsub/unused.py", False),
    "setting": ("srp set level high", True),
    "setting_same_value": ("srp set level low", False),
    "program_set": ("srp set program other.py", True),  # another program, older than the stored definitions
}


def touch(folder, plotsInfo, changed=None):
    """dates every file of folder back, the stored definitions less far and a changed file least: mtimes are compared, not contents"""
    now = time.time()
    for root, _, names in os.walk(folder):
        for name in names:
            os.utime(os.path.join(root, name), (now - 30, now - 30))
    os.utime(plotsInfo, (now - 20, now - 20))
    if changed:
        os.utime(changed, (now - 10, now - 10))


def python_project(config, folder, project):
    os.makedirs(os.path.join(folder, "sub", "subsub"))
    files = {"def.py": PYTHON.format(project=project), "helper.py": 'LABEL = "first"\n', "sub/__init__.py": "", "sub/deeper.py": 'EXTRA = ""\n', "sub/subsub/unused.py": "", "notes.txt": "x\n"}
    files["other.py"] = files["def.py"].replace("LABEL + EXTRA", '"other" + EXTRA')
    for name, text in files.items():
        with open(os.path.join(folder, name), "w") as f:
            f.write(text)
    run(SRP, "add", project, os.path.join(folder, "def.py"), os.path.join(folder, "out"), config=config)


def plots_info(config, project):
    path = os.path.join(config, project, "plots.info")
    return (os.stat(path).st_mtime, open(path).read()) if os.path.exists(path) else (None, "")


todo = cases(
    {"shell": list(SHELLS), "change": list(CHANGES)},
    named=[
        {"shell": "bash", "change": "module", "why": "a changed module re-runs the program"},
        {"shell": "bash", "change": "setting", "why": "a setting set to another value re-runs the program"},
        {"shell": "bash", "change": "program_set", "why": "another program set for the project is run, also one older than the stored definitions"},
    ],
)
for i, case in enumerate(todo):
    what = describe(case)
    config = config_folder(f"config{i}")
    folder = os.path.normpath(os.path.join(config, "..", f"program{i}"))
    python_project(config, folder, "proj")
    first = shell("plot g p list", case["shell"], config=config)
    stamp, _ = plots_info(config, "proj")
    path, reruns = CHANGES[case["change"]]
    srpArgs = path.split()[1:] if path and path.startswith("srp ") else None
    if path and not srpArgs:
        with open(os.path.join(folder, path), "a") as f:
            f.write("LABEL = 'second'\n" if path == "helper.py" else "\n")
    touch(folder, os.path.join(config, "proj", "plots.info"), os.path.join(folder, path) if path and not srpArgs else None)
    if srpArgs:
        run(SRP, srpArgs[0], "proj", *(os.path.join(folder, arg) if arg.endswith(".py") else arg for arg in srpArgs[1:]), config=config)
    stamp = os.stat(os.path.join(config, "proj", "plots.info")).st_mtime
    direct = run(PLOT, "g", "p", "list", config=config)
    warns = case["change"] in ("program", "setting", "program_set")  # the program itself newer than the definitions (a setting dates them back)
    reason = "a setting or the program was set" if case["change"] in ("setting", "program_set") else "its program changed"  # the warning names what changed
    said = any(f"may be outdated: {reason} after they were saved" in w for w in direct.warnings())
    # (it compares the program file only: a changed module the program imports is not looked for)
    check(f"plot called directly warns of outdated definitions only when the program file is newer, runs nothing: {what}", said == warns and direct.rc == 0 and os.stat(os.path.join(config, "proj", "plots.info")).st_mtime == stamp, direct.tail())
    out = shell("plot g p list", case["shell"], config=config)
    stamp2, text = plots_info(config, "proj")
    check(f"first plot runs the program: {what}", first.rc == 0 and stamp is not None and " - p from group g" in first.stdout, first.tail())
    check(f"program run {'again' if reruns else 'not again'}: {what}", (stamp2 != stamp) == reruns and out.rc == 0 and " - p from group g" in out.stdout and not out.warnings(), out.tail())
    if case["change"] in ("module", "setting", "program_set"):
        check(f"plots what the re-run program saved: {what}", {"module": "second", "setting": "high", "program_set": "other"}[case["change"]] in text, text[-200:])

# a project whose program folder is given as a link to it: its modules are looked at too
for sh in SHELLS:
    config = config_folder(f"config_{sh}_link")
    folder = os.path.normpath(os.path.join(config, "..", f"linked_{sh}"))
    python_project(config, folder, "proj")
    os.symlink(folder, folder + "_link")
    run(SRP, "set", "proj", "program", os.path.join(folder + "_link", "def.py"), config=config)
    shell("plot g p list", sh, config=config)
    with open(os.path.join(folder, "helper.py"), "a") as f:
        f.write("LABEL = 'second'\n")
    touch(folder, os.path.join(config, "proj", "plots.info"), os.path.join(folder, "helper.py"))
    out = shell("plot g p list", sh, config=config)
    check(f"{sh}: a changed module of a program in a linked folder re-runs the program", out.rc == 0 and "second" in plots_info(config, "proj")[1], out.tail())

# a program or module put back from a backup, older than the stored definitions, and one saved while the program ran are run again, once
for sh in SHELLS:
    config = config_folder(f"config_{sh}_restored")
    folder = os.path.normpath(os.path.join(config, "..", f"restored_{sh}"))
    python_project(config, folder, "proj")
    infoFile = os.path.join(config, "proj", "plots.info")
    shell("plot .+ .+ list", sh, config=config)
    for name, old, new in (("def.py", '"g"', '"edited"'), ("helper.py", "first", "second")):
        path = os.path.join(folder, name)
        shutil.copy2(path, path + ".backup")
        before = shell("plot .+ .+ list", sh, config=config).stdout + plots_info(config, "proj")[1]
        with open(path, "w") as f:
            f.write(open(path + ".backup").read().replace(old, new))
        edited = shell("plot .+ .+ list", sh, config=config).stdout + plots_info(config, "proj")[1]
        os.replace(path + ".backup", path)
        out = shell("plot .+ .+ list", sh, config=config)
        stamp = os.stat(infoFile).st_mtime
        check(f"{sh}: {name} put back from an older backup is run", edited != before and out.rc == 0 and out.stdout + plots_info(config, "proj")[1] == before, out.tail())
        shell("plot .+ .+ list", sh, config=config)
        check(f"{sh}: {name} put back is run once", os.stat(infoFile).st_mtime == stamp)
    path = os.path.join(folder, "def.py")
    with open(path, "a") as f:
        f.write(f"text = open({path!r}).read()\nif '\"p\", \"g\"' in text: open({path!r}, 'w').write(text.replace('\"p\", \"g\"', '\"p\", \"changed_meanwhile\"', 1))\npm.SaveProject()\n")
    shell("plot .+ .+ list", sh, config=config)
    out = shell("plot .+ .+ list", sh, config=config)
    check(f"{sh}: a program saved while it ran is run again", "from group changed_meanwhile" in out.stdout, out.tail())

# a program run by hand says what it saved and how the plots are made; run by plot it does not
config = config_folder("config_by_hand")
folder = os.path.normpath(os.path.join(config, "..", "by_hand"))
python_project(config, folder, "proj")
byPlot = shell("plot g p list", config=config)
byHand = shell(f"cd {folder} && python3 def.py", config=config)
check("a program run by plot does not say what it saved", byPlot.rc == 0 and "Saved 1 plot" not in byPlot.stdout + byPlot.stderr, byPlot.tail())
pictures = shell("plot g p png", config=config)
check("plot in a mode writing a file per plot says nothing on where the files went (a folder per group, as always)", pictures.rc == 0 and "Saved " not in pictures.stdout and "The files are in" not in pictures.stdout and os.path.isfile(os.path.join(folder, "out", "g", "p.png")), pictures.tail())
check("a program run by hand says what it saved and how the plots are made", byHand.rc == 0 and "Saved 1 plot in 1 group of project proj: plot <group> <name>" in byHand.stdout + byHand.stderr, byHand.tail())
# with another project as the current one of the process (SCIROOPLOT_PROJECT), it names that variable instead of srp select
python_project(config, os.path.normpath(os.path.join(config, "..", "by_hand_other")), "other")
byHandOther = shell(f"cd {folder} && python3 def.py", config=config, env={"SCIROOPLOT_PROJECT": "other"})
said = byHandOther.stdout + byHandOther.stderr
check("a program run by hand while SCIROOPLOT_PROJECT names another project says to plot with the variable", byHandOther.rc == 0 and "project proj: SCIROOPLOT_PROJECT=proj plot <group> <name>" in said and "srp select" not in said, byHandOther.tail())

for sh in SHELLS:
    config = config_folder(f"config_{sh}_failing")
    folder = os.path.normpath(os.path.join(config, "..", f"failing_{sh}"))
    python_project(config, folder, "proj")
    shell("plot g p list", sh, config=config)
    with open(os.path.join(folder, "def.py"), "a") as f:
        f.write("raise SystemExit(3)\n")
    out = shell("plot g p list; echo status $?", sh, config=config)
    check(f"{sh}: a failing program stops plot, non-zero exit status", "status 0" not in out.stdout and " - p from group g" not in out.stdout and not out.warnings() and any("def.py stopped with an error, nothing is plotted" in e for e in out.errors()), out.tail())
    # a program that saves another project's definitions
    config = config_folder(f"config_{sh}_foreign")
    python_project(config, os.path.join(config, "..", f"own_{sh}"), "own")
    python_project(config, os.path.join(config, "..", f"other_{sh}"), "other")
    run(SRP, "select", "own", config=config)
    shell("plot g p list", sh, config=config)
    shutil.copy(os.path.join(config, "..", f"other_{sh}", "def.py"), os.path.join(config, "..", f"own_{sh}", "def.py"))
    touch(os.path.join(config, "..", f"own_{sh}"), os.path.join(config, "own", "plots.info"), os.path.join(config, "..", f"own_{sh}", "def.py"))
    others = plots_info(config, "other")
    out = shell("plot g p list", sh, config=config)
    check(f"{sh}: a program saving another project is named in a warning", out.rc == 0 and any("did not save the plot definitions of the current project" in w for w in out.warnings()), out.tail())
    check(f"{sh}: the definitions of the other project, which has a program of its own, are kept, an error says what to write", plots_info(config, "other") == others and any("Nothing is saved to project other" in e and 'PlotManager("own")' in e for e in out.errors()), out.tail())
    check(f"{sh}: then the plot binary run by plot does not warn a second time", not any("may be outdated: its program changed" in w for w in out.warnings()), out.tail())
    # a program that ends before it saves
    with open(os.path.join(config, "..", f"own_{sh}", "def.py"), "w") as f:
        f.write("from SciRooPlot import *\npm = PlotManager('own')\n")
    out = shell("plot g p list", sh, config=config)
    check(f"{sh}: a program that ends without saving is named in a warning that says what it lacks", any('it has to make PlotManager("own") and to reach SaveProject()' in w for w in out.warnings()), out.tail())
    # one dated in the future saves
    path = os.path.join(config, "..", f"other_{sh}", "def.py")
    os.utime(path, (time.time() + 5000, time.time() + 5000))
    out = shell("srp select other; plot g p list", sh, config=config)
    check(f"{sh}: a program dated in the future that saves gives no warning", out.rc == 0 and not out.warnings(), out.tail())
    run(SRP, "select", "own", config=config)
    # a missing program
    os.remove(os.path.join(config, "..", f"own_{sh}", "def.py"))
    out = shell("plot g p list", sh, config=config)
    check(f"{sh}: a missing program is named, the stored definitions are used", out.rc == 0 and " - p from group g" in out.stdout and any("does not exist" in w for w in out.warnings()), out.tail())

# C++: programs in a CMake build folder are rebuilt first, also in a folder not named build
if not (shutil.which("cmake") and (shutil.which("c++") or shutil.which("g++") or shutil.which("clang++"))):
    left_out("compiler", "the C++ programs rebuilt before a rerun")
else:
    config = config_folder("config_cpp")
    folder = os.path.normpath(os.path.join(config, "..", "cpp"))
    os.makedirs(folder)
    templates = os.path.join(PREFIX, "share", "scirooplot", "templates")
    with open(os.path.join(templates, "skeleton", "DefinePlots.cpp")) as f:
        source = f.read().replace("PROJECT_NAME", "cpp")
    os.makedirs(os.path.join(folder, "src"))
    with open(os.path.join(folder, "src", "DefinePlots.cpp"), "w") as f:
        f.write(source)
    with open(os.path.join(templates, "CMakeLists.txt")) as f:
        cmake = f.read().replace("PROJECT_NAME", "cpp").replace("DefinePlots.cpp", "src/DefinePlots.cpp")
    with open(os.path.join(folder, "CMakeLists.txt"), "w") as f:
        f.write(cmake)
    build = os.path.join(folder, "out-of-tree")
    made = shell(f"cmake -S {folder} -B {build} -Wno-dev >/dev/null && cmake --build {build}", config=config)
    run(SRP, "add", "cpp", os.path.join(build, "definePlots"), os.path.join(folder, "plots"), config=config)
    for sh in SHELLS:
        first = shell("plot '.+' '.+' list", sh, config=config)
        stamp, _ = plots_info(config, "cpp")
        check(f"{sh}: a C++ program in a build folder out-of-tree runs", made.rc == 0 and first.rc == 0 and stamp is not None and " - myFirstPlot" in first.stdout, made.tail() + first.tail())
        touch(folder, os.path.join(config, "cpp", "plots.info"))
        stamp = os.stat(os.path.join(config, "cpp", "plots.info")).st_mtime
        out = shell("plot '.+' '.+' list", sh, config=config)
        check(f"{sh}: an unchanged C++ program is not run again", out.rc == 0 and plots_info(config, "cpp")[0] == stamp and " - myFirstPlot" in out.stdout, out.tail())
        with open(os.path.join(folder, "src", "DefinePlots.cpp"), "a") as f:
            f.write(f"// edited for {sh}\n")
        touch(folder, os.path.join(config, "cpp", "plots.info"), os.path.join(folder, "src", "DefinePlots.cpp"))
        stamp = os.stat(os.path.join(config, "cpp", "plots.info")).st_mtime
        out = shell("plot '.+' '.+' list", sh, config=config)
        check(f"{sh}: a changed C++ source is rebuilt and run", out.rc == 0 and plots_info(config, "cpp")[0] != stamp and " - myFirstPlot" in out.stdout and not out.warnings(), out.tail())
    # several at once after a change (a group each, in the background): one builds, the others wait for it
    for sh in SHELLS:
        with open(os.path.join(folder, "src", "DefinePlots.cpp"), "a") as f:
            f.write(f"// edited for {sh}, several at once\n")
        touch(folder, os.path.join(config, "cpp", "plots.info"), os.path.join(folder, "src", "DefinePlots.cpp"))
        out = shell("for i in 1 2 3 4 5 6; do (sleep 0.$i; plot '.+' '.+' list; echo status $?) & done; wait", sh, config=config)
        check(f"{sh}: six plot commands at once after a change of a C++ program all plot", out.stdout.count("status 0") == 6 and out.stdout.count(" - myFirstPlot") == 6 and not out.warnings(), out.tail())

    path = os.path.join(folder, "src", "DefinePlots.cpp")
    with open(path) as f:
        text = f.read()
    with open(path, "w") as f:
        f.write(text.replace(";", "", 1))
    out = shell("plot '.+' '.+' list; echo status $?", config=config)
    check("after the messages of the compiler, plot says that the program was not built and nothing is plotted", "status 1" in out.stdout and " - myFirstPlot" not in out.stdout and "nothing is plotted: fix the first error above" in out.stderr.strip().splitlines()[-1], out.tail())
    with open(path, "w") as f:
        f.write(text)
    # a source put back from an older backup is compiled again
    path = os.path.join(folder, "src", "DefinePlots.cpp")
    for sh in SHELLS:
        shutil.copy2(path, path + ".backup")
        with open(path, "w") as f:
            f.write(open(path + ".backup").read().replace('"myFirstPlot"', '"editedPlot"'))
        edited = shell("plot '.+' '.+' list", sh, config=config)
        os.replace(path + ".backup", path)
        out = shell("plot '.+' '.+' list", sh, config=config)
        check(f"{sh}: a C++ source put back from an older backup is compiled and run", " - editedPlot" in edited.stdout and " - myFirstPlot" in out.stdout and " - editedPlot" not in out.stdout, edited.tail() + out.tail())
    # the project folder copied (the original stays as it is), and moved: its build folder is set up again
    for sh in SHELLS:
        for how in ("copied", "moved"):
            source_folder, target = (folder, f"{folder}_{sh}_copied") if how == "copied" else (f"{folder}_{sh}_copied", f"{folder}_{sh}_moved")
            (shutil.copytree if how == "copied" else os.rename)(source_folder, target)
            path = os.path.join(target, "src", "DefinePlots.cpp")
            with open(path) as f:
                text = f.read()
            with open(path, "w") as f:
                f.write(text.replace('PlotManager pm("cpp")', f'PlotManager pm("{how}_{sh}")').replace(f'PlotManager pm("copied_{sh}")', f'PlotManager pm("{how}_{sh}")').replace('"myFirstPlot"', f'"{how}Plot"').replace('"copiedPlot"', f'"{how}Plot"'))
            run(SRP, "add", f"{how}_{sh}", os.path.join(target, "out-of-tree", "definePlots"), os.path.join(target, "plots"), config=config)
            out = shell("plot '.+' '.+' list", sh, config=config)
            check(f"{sh}: the build folder of a C++ project {how} is set up again, its own sources are run", out.rc == 0 and f" - {how}Plot" in out.stdout and len(out.warnings()) == 1 and "is set up again" in out.warnings()[0], out.tail())
    run(SRP, "select", "cpp", config=config)
    # an updated package: its headers are others than those the program was built with, but older than it (the date of the release)
    noted = os.path.join(build, ".scirooplot-headers")
    for sh in SHELLS:
        objects = {path: os.stat(path).st_mtime for root, _, names in os.walk(build) for path in (os.path.join(root, n) for n in names) if path.endswith(".o")}
        with open(noted, "w") as f:
            f.write("the headers of another version\n")
        updated = shell("plot '.+' '.+' list", sh, config=config)
        rebuilt = {path: os.stat(path).st_mtime for path in objects}
        again = shell("plot '.+' '.+' list", sh, config=config)
        check(
            f"{sh}: a C++ program built with the headers of another version is built again, once",
            updated.rc == 0 and again.rc == 0 and len(objects) > 0 and all(rebuilt[path] > objects[path] and os.stat(path).st_mtime == rebuilt[path] for path in objects) and not updated.warnings(),
            f"{objects} {rebuilt} {updated.tail()}",
        )
    # the build folder deleted, the sources still there: the warning names the commands that build the program again (they do), the
    # stored definitions are used meanwhile; srp cd goes to the sources
    for sh in SHELLS:
        shutil.rmtree(build)
        out = shell("plot '.+' '.+' list", sh, config=config)
        named = [w.split("To build it again: ")[1] for w in out.warnings() if "does not exist" in w and "To build it again: " in w]
        check(f"{sh}: a C++ program whose build folder was deleted: the warning names how to build it again, the stored definitions are used", out.rc == 0 and " - myFirstPlot" in out.stdout and len(named) == 1 and "srp set" not in out.text, out.tail())
        out = shell("srp cd cpp && pwd", sh, config=config)
        check(f"{sh}: srp cd of a C++ project whose build folder was deleted goes to its sources", out.stdout.strip().splitlines()[-1:] == [folder], out.tail())
        rebuilt = shell(f"{named[0] if named else 'false'} >/dev/null && plot '.+' '.+' list", sh, config=config)
        check(f"{sh}: the commands the warning names build the program again", rebuilt.rc == 0 and os.path.isfile(os.path.join(build, "definePlots")) and " - myFirstPlot" in rebuilt.stdout and not rebuilt.warnings(), rebuilt.tail())
finish()

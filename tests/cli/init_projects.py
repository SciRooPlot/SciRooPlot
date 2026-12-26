"""srp init-py, init-cpp, example-py and example-cpp (env.sh) make a registered, selected project in a new folder whose program has
run, without warnings: plot makes its plots without warnings or errors. They refuse, with a message and without registering or creating anything, an
existing project name (whose program stays where it is), an existing folder (also given as new/.., whose files stay as they are), @current, a name that is no project name (before a C++ project is built), a missing name, a name longer than a folder name, words after the folder and a folder that cannot be made; a template that cannot be copied leaves no folder. A quoted ~ at the start of the folder is the home folder.
C++ projects need cmake and a compiler (left out without them); the examples run in the full test only (they plot every example), also
in every mode writing files, without warnings (but the one that pdf files lack images with ROOT before 6.42, and mode html refused there;
in json the one that the tracking maps' second palette is not in the file: JSROOT colours all maps of a file with one palette).
Covers: init over an existing project from another folder."""

import os
import re
import shutil

from srptest import FILE_MODES, FULL, ROOT, SHELLS, SRP, cases, check, config_files, config_folder, describe, finish, left_out, run, shell

if "zsh" not in SHELLS:
    left_out("zsh", "the checks in zsh")

ROOT_642 = ROOT.gROOT.GetVersionInt() >= 64200

hasCpp = bool(shutil.which("cmake") and (shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")))
if not hasCpp:
    left_out("compiler", "the C++ projects")
KINDS = ["init-py", "init-cpp", "example-py", "example-cpp"]
todo = cases({"shell": list(SHELLS), "kind": KINDS}, valid=lambda c: (hasCpp or "cpp" not in c["kind"]) and (FULL or "example" not in c["kind"]), named=[{"shell": "bash", "kind": "init-py", "why": "init over an existing project"}])
for i, case in enumerate(todo):
    what = describe(case)
    config = config_folder(f"config{i}")
    folder = config_folder(f"cwd{i}")
    out = shell(f"srp {case['kind']} proj", case["shell"], config=config, cwd=folder, timeout=1800)
    program = run(SRP, "get", "proj", "program", config=config).stdout.strip()
    where = os.path.join(folder, "proj")
    check(f"makes a selected project in a new folder: {what}", out.rc == 0 and program.startswith(where + "/") and "@current proj" in open(os.path.join(config, "projects.info")).read() and os.path.isfile(os.path.join(config, "proj", "plots.info")), out.tail())
    check(f"without warnings: {what}", not out.warnings(), out.tail())
    made = shell("plot '.+' '.+' root+", case["shell"], config=config, timeout=1800)
    check(f"plot makes its plots without warnings or errors: {what}", made.rc == 0 and not made.warnings() and not made.errors() and re.search(r"Saved \d+ plots? to ", made.text), made.tail())
    if case["kind"].startswith("example"):  # the example in every mode writing files (html needs ROOT 6.42, pdf images too: said once)
        for mode in FILE_MODES:
            made = shell(f"plot '.+' '.+' {mode}", case["shell"], config=config, timeout=1800)
            if mode == "html" and not ROOT_642:
                check(f"mode html refused with ROOT before 6.42: {what}", made.rc != 0 and len(made.errors()) == 1 and "needs ROOT 6.42" in made.errors()[0], made.tail())
                continue
            # said once each: images in pdf files before ROOT 6.42, the second palette of the tracking maps in json (JSROOT takes one), the transparent
            # fills in eps and ps files
            opaque = "Transparent fills are opaque"
            known = {"pdf": "Images are missing in the pdf files", "json": "A json file holds one palette", "eps": opaque, "ps": opaque}.get(mode) if mode != "pdf" or not ROOT_642 else None
            expected = 1 if known else 0
            said = [w for w in made.warnings() if not (known and known in w)]
            check(f"the example in mode {mode}: no warnings or errors{f' but the one saying {known!r}' if known else ''}: {what}", made.rc == 0 and not said and len(made.warnings()) == expected and not made.errors(), made.tail())

    # refusals: nothing registered, nothing created, the existing project unchanged
    other = config_folder(f"cwd{i}_other")
    os.makedirs(os.path.join(other, "taken"))
    open(os.path.join(other, "afile"), "w").close()
    open(os.path.join(other, "taken", "file"), "w").close()
    mine = ("DefinePlots.py", "DefinePlots.cpp", "CMakeLists.txt")  # files of the user under the names of the templates
    for name in mine:
        with open(os.path.join(other, name), "w") as f:
            f.write("mine")
    before = config_files(config)
    for args, reason in (
        (("proj",), "already exists"),
        (("taken",), "already exists"),
        (("@current",), "@current"),
        (("a/b",), "illegal character"),
        (("cache",), "is taken"),
        (("--help",), "begins with '-'"),
        ((), "No project name"),
        (("free", "folder", "junk"), "Too many arguments"),
        (("free", "afile/sub"), "Could not create folder"),
        (("free", "new/.."), "already exists"),  # the folder itself, though new/ is not there
        (("n" * 256, "elsewhere"), "is too long"),
    ):
        out = shell(f"srp {case['kind']} {' '.join(args)}; echo status $?", case["shell"], config=config, cwd=other)
        created = sorted(set(os.listdir(other)) - {"taken", "afile", *mine})
        kept = all(open(os.path.join(other, name)).read() == "mine" for name in mine)
        usage = reason in ("No project name", "Too many arguments")  # a command line srp cannot take: exit status 2
        check(
            f"refuses {' '.join(args)[:20] if args else 'no name'} ({reason}): {what}",
            ("status 2" in out.stdout) == usage and "status 0" not in out.stdout and reason in out.stderr and config_files(config) == before and not created and kept,
            f"created {created}, files there {'kept' if kept else 'written over'}: {out.tail()}",
        )
    # an installation without its templates: nothing is left of the new folder
    broken = config_folder(f"broken{i}")
    out = shell(f"SCIROOPLOT_DATA_DIR={broken}; srp {case['kind']} free deep/folder; echo status $?", case["shell"], config=config, cwd=other)
    check(f"leaves no folder when the template cannot be copied: {what}", "status 1" in out.stdout and "deep" not in os.listdir(other) and config_files(config) == before, out.tail())
    # an empty folder made for the project is taken, also the one the terminal is in; a project that cannot be stored leaves it empty
    if case["kind"] == "init-py":
        empty = config_folder(f"empty{i}")
        for locked in (True, False):
            own = config_folder(f"config{i}_{'locked' if locked else 'open'}")
            if locked:
                os.makedirs(os.path.join(own, "projects.info"))
            out = shell(f"srp {case['kind']} inside .; echo status $?; ls -A", case["shell"], config=own, cwd=empty)
            check(f"{'leaves an empty folder empty when the project cannot be stored' if locked else 'sets up a project in an empty folder'}: {what}", os.path.isdir(empty) and bool(os.listdir(empty)) != locked and ("status 0" in out.stdout) != locked, out.tail())
    if "cpp" in case["kind"]:  # a name that is no project name is refused before the project is built: cmake is not called
        # CMake ends the path at a semicolon and emptied the folder named by what stands before it
        os.makedirs(os.path.join(other, "thesis"))
        open(os.path.join(other, "thesis", "chapter"), "w").close()
        out = shell(f"srp {case['kind']} free 'thesis;old'; echo status $?", case["shell"], config=config, cwd=other)
        check(
            f"refuses a folder with a semicolon and leaves the folders beside it alone: {what}",
            "status 1" in out.stdout and "CMake cannot build in" in out.stderr and os.listdir(os.path.join(other, "thesis")) == ["chapter"] and not os.path.exists(os.path.join(other, "thesis;old")) and config_files(config) == before,
            out.tail(),
        )
        shutil.rmtree(os.path.join(other, "thesis"))
        stub = config_folder(f"stub{i}")
        with open(os.path.join(stub, "cmake"), "w") as f:
            f.write(f'#!/bin/sh\ntouch "{stub}/called"\nexit 1\n')
        os.chmod(os.path.join(stub, "cmake"), 0o755)
        out = shell(f"srp {case['kind']} a/b; echo status $?", case["shell"], config=config, cwd=other, env={"PATH": f"{stub}:{os.environ['PATH']}"})
        check(f"refuses a name that is no project name before building: {what}", "status 1" in out.stdout and "illegal character" in out.stderr and not os.path.exists(os.path.join(stub, "called")), out.tail())
    # a quoted ~ at the start of the folder is the home folder, as for srp add and srp set
    out = shell(f"HOME={other}; srp {case['kind']} free '~/taken'; echo status $?", case["shell"], config=config, cwd=other)
    created = sorted(set(os.listdir(other)) - {"taken", "afile", *mine})
    check(f"takes a quoted ~ in the folder as the home folder: {what}", "status 0" not in out.stdout and f"Folder {other}/taken already exists" in out.stderr and config_files(config) == before and not created, f"created {created}: {out.tail()}")
finish()

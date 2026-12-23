#!/usr/bin/env python3
"""Generates the type stubs of the Python module (python/SciRooPlot-stubs) with pybind11-stubgen.

The stubs give IDEs and type checkers the classes, methods, argument names and return types of the compiled module.
They are committed to the repository and installed next to the module, so users need no extra package;
the CI regenerates them and fails if they differ from the committed ones. ROOT's own constants (kRed, kFullCircle, …) are in the
stubs as the ROOT of the last generation has them, but not compared: a constant a newer ROOT adds does not make the stubs outdated.

usage: scripts/generate-python-stubs.py [--check]
Needs pybind11-stubgen (pip install pybind11-stubgen) and the built module importable (source env.sh of the build or install).
"""

import difflib
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUTPUT = ROOT / "python/SciRooPlot-stubs"
FIXED_SIZE = re.compile(r"typing\.Annotated\[(list\[[\w.]+\]), (?:pybind11_stubgen\.typing_ext\.FixedSize\(\d+\)|\"FixedSize\(\d+\)\")\]")
# pybind11 3 names the argument types by the protocols its casters take: written as pybind11 2 does, the stubs do not depend on its version
PYBIND11_3 = {"typing.SupportsInt": "int", "typing.SupportsFloat": "float", "collections.abc.Sequence[": "list[", "import collections.abc\n": ""}
DATA_ARGUMENT = re.compile(r"(\w+: )Data(?=[,)])")
SIGNATURE = re.compile(r"^(\s*def \w+\()(.*)(\) -> .*)$", re.MULTILINE)
LIST_PARAMETER = re.compile(r"\blist\[(?!str\])")
ADDED_DATA = re.compile(r"(def (?:__call__\(self, arg0|GetData\(self, dataID): int\) -> )Data:")
ROOT_CONSTANT = re.compile(r"^(k\w+): int = -?\d+\n", re.MULTILINE)  # the module constants read from ROOT's enums, the only ones that are numbers


def generate(target: Path) -> dict[str, str] | None:
    # --exit-code: a signature with a raw C++ type or an unprintable default value fails instead of ending up as '...' in the stubs
    command = [sys.executable, "-m", "pybind11_stubgen", "SciRooPlot", "--root-suffix=-stubs", "--enum-class-locations=.+:SciRooPlot", "--exit-code", "-o", str(target)]
    if subprocess.run(command).returncode != 0:
        return None
    stubs = {}
    for file in sorted((target / "SciRooPlot-stubs").rglob("*.pyi")):
        text = file.read_text()
        for spelling, plain in PYBIND11_3.items():
            text = text.replace(spelling, plain)
        # std::array arguments are annotated with a class of pybind11-stubgen itself: keep the plain list type, so the stubs import nothing extra
        text = FIXED_SIZE.sub(r"\1", text).replace("import pybind11_stubgen.typing_ext\n", "")
        # a Data argument also takes a [name, dataSource] list or (name, dataSource) tuple (py::implicitly_convertible), which the signatures do not show
        text = DATA_ARGUMENT.sub(r"\1Data | list[str] | tuple[str, ...]", text)
        # std::vector arguments take any sequence; list is invariant, so a list variable of e.g. (str, float) stops would not match
        # list[tuple[int | str | ..., float]]: annotate the parameters as Sequence (list[str] stays, a str is itself a sequence of str)
        text = SIGNATURE.sub(lambda m: m[1] + LIST_PARAMETER.sub("typing.Sequence[", m[2]) + m[3], text)
        # the data of a pad by its number is the Data or the Ratio added there (pybind11 hands out the class of the object), where the
        # signature names the Data the C++ method returns
        text = ADDED_DATA.sub(r"\1Data | Ratio:", text)
        # trailing whitespace from docstrings would be stripped by the pre-commit hooks
        lines = [line.rstrip() for line in text.splitlines()]
        stubs[str(file.relative_to(target / "SciRooPlot-stubs"))] = "\n".join(lines).strip("\n") + "\n"
    return stubs


def own_api(stubs: dict[str, str]) -> dict[str, str]:
    """the stubs without ROOT's constants (their lines, their names in __all__), which follow the ROOT version and not SciRooPlot"""
    own = {}
    for name, text in stubs.items():
        constants = set(ROOT_CONSTANT.findall(text))
        text = ROOT_CONSTANT.sub("", text)
        own[name] = re.sub(r"^__all__: list\[str\] = \[.*\]$", lambda m: re.sub(r"'(\w+)'(?:, )?", lambda n: "" if n[1] in constants else n[0], m[0]), text, flags=re.MULTILINE)
    return own


def main() -> int:
    check = "--check" in sys.argv[1:]
    with tempfile.TemporaryDirectory() as tmp:
        stubs = generate(Path(tmp))
    if stubs is None:
        print("pybind11-stubgen failed: fix the signatures it reports in python/PythonBindings.cpp")
        return 1
    committed = {str(f.relative_to(OUTPUT)): f.read_text() for f in sorted(OUTPUT.rglob("*.pyi"))} if OUTPUT.exists() else {}
    if check:
        stubs, committed = own_api(stubs), own_api(committed)
        if stubs == committed:
            return 0
        changed = sorted(name for name in stubs.keys() | committed.keys() if stubs.get(name) != committed.get(name))
        print(f"Python stubs are outdated ({', '.join(changed)}): run scripts/generate-python-stubs.py and commit the result")
        for name in changed:
            sys.stdout.writelines(difflib.unified_diff(committed.get(name, "").splitlines(keepends=True), stubs.get(name, "").splitlines(keepends=True), f"committed/{name}", f"generated/{name}"))
        return 1
    for name in committed.keys() - stubs.keys():
        (OUTPUT / name).unlink()
    for name, text in stubs.items():
        (OUTPUT / name).parent.mkdir(parents=True, exist_ok=True)
        (OUTPUT / name).write_text(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())

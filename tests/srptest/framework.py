"""The framework of the tests: the work folder and the modules under test, checks, case lists and the files written by the
output modes."""

import atexit
import contextlib
import glob
import itertools
import os
import random
import re
import shutil
import subprocess
import sys
import time
import warnings

import numpy as np

PREFIX = os.environ.get("SRP_PREFIX", "")
if not os.path.isfile(os.path.join(PREFIX, "bin", "plot")):
    sys.exit("SRP_PREFIX must name a build or install directory of SciRooPlot: run the tests with ctest")
# the scratch folder of the test (emptied here): CTest gives one per test, a test run on its own gets the same place under SRP_PREFIX
_script = os.path.abspath(sys.argv[0])
_ownWork = os.path.join(PREFIX, "tests", "work", f"{os.path.basename(os.path.dirname(_script))}.{os.path.splitext(os.path.basename(_script))[0]}")
WORK = os.path.abspath(os.environ.get("SRP_TESTS_WORK") or _ownWork)
FULL = os.environ.get("SRP_TESTS_FULL") == "1"
COMPLETE = os.environ.get("SRP_TESTS_COMPLETE") == "1"
# what a part of a test can need beyond the build, by the name that exempts the part in a complete run (SRP_TESTS_EXEMPT)
PARTS = {
    "superuser": "the rights of root",
    "unprivileged": "a user without the rights of root",
    "locales": "the locales en_US.UTF-8 and de_DE.UTF-8",
    "zsh": "zsh",
    "compiler": "cmake and a C++ compiler",
    "clang": "clang++",
    "display": "a display (DISPLAY, or Xvfb to start one)",
    "screenshot": "ImageMagick's import",
    "window-tools": "Xvfb, openbox, xdotool, wmctrl, xwininfo, xprop and xclip",
    "root-executable": "the root executable",
    "webgui": "ROOT built with its web canvas (webgui)",
    "xrootd": "an xrootd server and ROOT's XRootD plugin",
    "pandas": "pandas",
}
EXEMPT = set(os.environ.get("SRP_TESTS_EXEMPT", "").replace(",", " ").split())
if EXEMPT - set(PARTS):
    sys.exit(f"SRP_TESTS_EXEMPT names {', '.join(sorted(EXEMPT - set(PARTS)))}: the parts are {', '.join(PARTS)}")
SOURCE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))  # the source tree
if os.path.commonpath([WORK, os.getcwd()]) == WORK:
    sys.exit(f"SRP_TESTS_WORK must name a scratch folder, not {WORK}: it is emptied, and it holds the current directory")
shutil.rmtree(WORK, ignore_errors=True)
os.makedirs(WORK)
os.environ["SCIROOPLOT_CONFIG_PATH"] = os.path.join(WORK, "config")  # read once per process: set before SciRooPlot is used
os.environ["SCIROOPLOT_VERBOSITY"] = "hint"  # every message of the programs the tests run, also the hints (not shown by default)
# what the caller set for their own work must not reach the programs the tests run: a test sets what it checks itself
for _name in ("SCIROOPLOT_OUTDIR", "SCIROOPLOT_STRICT", "SCIROOPLOT_PROJECT", "SCIROOPLOT_REPORT", "SCIROOPLOT_HEPDATA_SERVER"):
    os.environ.pop(_name, None)

# the module is in lib/ of a build directory and in lib/pythonX.Y/site-packages of an installation
for path in [os.path.join(PREFIX, "lib"), *glob.glob(os.path.join(PREFIX, "lib", "python*", "site-packages"))]:
    if glob.glob(os.path.join(path, "SciRooPlot*.so")):
        sys.path.insert(0, path)
warnings.filterwarnings("ignore", message=r"\s*This distribution of ROOT is in alpha stage", category=UserWarning)  # the notice of ROOT's PyPI wheel
import ROOT  # noqa: E402

ROOT.gROOT.SetBatch(True)
ROOT.TH1.AddDirectory(False)
import SciRooPlot as S  # noqa: E402, F401  (for the other modules and the tests)

# ---------------------------------------------------------------------------------------------
# bookkeeping
# ---------------------------------------------------------------------------------------------
_failed = []
_passed = 0


def check(name, ok, detail=""):
    """one check; the name states the guarantee, the detail what was found instead"""
    global _passed
    if ok:
        _passed += 1
    else:
        _failed.append(f"{name}: {detail}" if detail else name)
    print(f"[{'PASS' if ok else 'FAIL'}] {name}" + (f": {detail}" if detail and not ok else ""))


def left_out(part, what):
    """a part of the test that cannot run here: what names its checks, part (a key of PARTS) what they need. Said in the output; a
    failed check in a complete run (SRP_TESTS_COMPLETE=1), unless SRP_TESTS_EXEMPT names the part"""
    if COMPLETE and part not in EXEMPT:
        check(f"complete run: {what}", False, f"left out, needs {PARTS[part]} (part {part})")
    else:
        print(f"[LEFT OUT] {what}: needs {PARTS[part]}")


def skip(part):
    """ends a test that cannot run here at all (part: a key of PARTS, what it needs): skipped, failed in a complete run as by left_out"""
    if COMPLETE and part not in EXEMPT:
        left_out(part, "the whole test")
        finish()
    print(f"SKIPPED: needs {PARTS[part]}")
    sys.exit(77)


def finish():
    print(f"\n==== {_passed} passed, {len(_failed)} failed ====")
    if not _passed and not _failed:
        print("  FAIL no check ran: a test without checks guarantees nothing")
        sys.exit(1)
    for line in _failed:
        print(f"  FAIL {line}")
    sys.exit(1 if _failed else 0)


_kept = []  # objects handed to ROOT containers, kept alive for the whole test


def own(obj):
    """obj, owned by the test until it ends (not deleted by Python while a ROOT container holds it)"""
    ROOT.SetOwnership(obj, False)
    _kept.append(obj)
    return obj


def close(a, b, rel=1e-9):
    return abs(a - b) <= rel * max(1.0, abs(a), abs(b))


# ---------------------------------------------------------------------------------------------
# case lists
# ---------------------------------------------------------------------------------------------
def cases(dims, valid=lambda case: True, named=(), always=lambda case: False):
    """The combinations of the values in dims (a dict of lists) as dicts, without those that are not valid.
    The fast run takes every value of every dimension at least once and as many different pairs of values as twice the number of values
    of the largest dimension of cases allow (each case chosen for the most values, then pairs, not yet taken), plus those always is true
    for; the full run all of them. Named cases (dicts with a "why": what they check) are always included."""
    keys, lists = list(dims), [list(values) for values in dims.values()]
    allCases, indices = [], []
    for index in itertools.product(*(range(len(values)) for values in lists)):
        case = {k: values[i] for k, values, i in zip(keys, lists, index)}
        if valid(case):
            allCases.append(case)
            indices.append(index)
    chosen = allCases
    if not FULL and allCases:
        offsets = np.cumsum([0] + [len(values) for values in lists])
        values = np.array(indices) + offsets[:-1]
        pairs = np.stack([values[:, i] * offsets[-1] + values[:, j] for i, j in itertools.combinations(range(len(keys)), 2)] or [values[:, 0] * 0], axis=1)
        valueTaken, pairTaken = np.zeros(offsets[-1], bool), np.zeros(offsets[-1] ** 2, bool)
        picked = np.array([always(case) for case in allCases])
        valueTaken[values[picked]] = True
        pairTaken[pairs[picked]] = True
        budget = picked.sum() + 2 * max(len(np.unique(values[:, i])) for i in range(len(keys)))
        while not picked.all():
            score = np.where(picked, -1, (~valueTaken[values]).sum(axis=1) * len(keys) ** 2 + (~pairTaken[pairs]).sum(axis=1))
            best = int(score.argmax())
            if score[best] <= 0 or (score[best] < len(keys) ** 2 and picked.sum() >= budget):
                break
            picked[best], valueTaken[values[best]], pairTaken[pairs[best]] = True, True, True
        chosen = [case for case, take in zip(allCases, picked) if take]
    for extra in named:
        match = next((case for case in chosen if all(case.get(k) == v for k, v in extra.items() if k != "why")), None)
        if match is None:
            chosen.append(dict(extra))
        else:
            match["why"] = extra.get("why", "")
    return chosen


def describe(case):
    return " ".join(f"{k}={v}" for k, v in case.items() if k != "why") + (f" [{case['why']}]" if case.get("why") else "")


# ---------------------------------------------------------------------------------------------
# files written by the output modes
# ---------------------------------------------------------------------------------------------
FILE_MODES = ("pdf", "eps", "ps", "svg", "png", "jpg", "gif", "html", "json", "xml", "root")  # one file per plot, named <plot>.<mode>
JOINED_MODES = ("pdf+", "gif+", "root+")  # the selected plots joined into one file, named by the rule of joined files
BITMAP_MODES = ("png", "jpg", "gif")  # sized by bitmapscale


def display(own=False, screen="3200x2400"):
    """a graphical display for the programs the test starts: the caller's (DISPLAY), else a virtual one (Xvfb) for the rest of the test;
    own: a virtual one in any case, of screen pixels (a screenshot needs a known screen); False if there is none (the checks that need
    one are left out)"""
    if os.environ.get("DISPLAY") and not own:
        return True
    if not shutil.which("Xvfb"):
        return False
    # a display number of its own, picked at random: with -displayfd two servers starting at the same moment can take the same number,
    # and the one that has to move on writes its number a second time and ends
    for _ in range(10):
        number = random.randrange(100, 30000)
        if os.path.exists(f"/tmp/.X{number}-lock") or os.path.exists(f"/tmp/.X11-unix/X{number}"):
            continue
        with open(os.path.join(WORK, "xvfb.log"), "a") as log:
            server = subprocess.Popen(["Xvfb", f":{number}", "-screen", "0", f"{screen}x24", "-nolisten", "tcp"], stdout=log, stderr=log)
        deadline = time.time() + 10
        while server.poll() is None and not os.path.exists(f"/tmp/.X11-unix/X{number}") and time.time() < deadline:
            time.sleep(0.1)
        if server.poll() is None and os.path.exists(f"/tmp/.X11-unix/X{number}"):
            os.environ["DISPLAY"] = f":{number}"
            atexit.register(server.terminate)
            return True
        server.terminate()
    return False


def without_colours(text):
    """a printed text without the escape sequences of colours"""
    return re.sub(r"\x1b\[[0-9;]*m", "", text)


@contextlib.contextmanager
def quiet(below=ROOT.kWarning):
    """without the messages of ROOT below a level: its infos (canvas printed, file written), with ROOT.kError also its warnings"""
    level, ROOT.gErrorIgnoreLevel = ROOT.gErrorIgnoreLevel, below
    try:
        yield
    finally:
        ROOT.gErrorIgnoreLevel = level


def bitmap(path):
    """the pixels of a png or jpg file (the first image of a gif) as an array of 0xAARRGGBB values, rows from the top; None if unreadable"""
    image = ROOT.TImage.Open(path)
    if not image or not image.IsValid():
        return None
    width, height = image.GetWidth(), image.GetHeight()
    argb = image.GetArgbArray()
    argb.reshape((width * height,))
    pixels = np.frombuffer(argb, dtype=np.uint32, count=width * height).reshape(height, width).copy()
    del image
    return pixels


def write_picture(path, colour, width=100, height=60):
    """writes a picture of one colour, to be placed in a plot"""
    canvas = ROOT.TCanvas("picture", "", width, height)
    canvas.SetFillColor(colour)
    with quiet():
        canvas.Print(path)


def rgb(colour):
    """a ROOT colour index as 0xRRGGBB"""
    c = ROOT.gROOT.GetColor(colour)
    return (round(255 * c.GetRed()) << 16) | (round(255 * c.GetGreen()) << 8) | round(255 * c.GetBlue())


def gif_info(path):
    """the structure of a gif file: {"size": (width, height) of the screen, "frames": [(width, height) of each image], "delays": [centiseconds
    of each frame], "loops": None (played once), 0 (endless) or the number of repeats}; None if it is no gif"""
    with open(path, "rb") as f:
        data = f.read()
    if data[:6] not in (b"GIF87a", b"GIF89a"):
        return None
    info = {"size": (int.from_bytes(data[6:8], "little"), int.from_bytes(data[8:10], "little")), "frames": [], "delays": [], "loops": None}
    pos = 13 + (3 << ((data[10] & 7) + 1) if data[10] & 0x80 else 0)  # after the global colour table

    def skip_blocks(pos):
        while data[pos]:
            pos += data[pos] + 1
        return pos + 1

    while pos < len(data) and data[pos] != 0x3B:
        if data[pos] == 0x21:  # extension: graphic control (the delay) or application (the loop count of NETSCAPE2.0)
            label, block = data[pos + 1], data[pos + 2 : pos + 3 + data[pos + 2]]
            if label == 0xF9:
                info["delays"].append(int.from_bytes(block[2:4], "little"))
            elif label == 0xFF and block[1:12] == b"NETSCAPE2.0":
                info["loops"] = int.from_bytes(data[pos + 16 : pos + 18], "little")
            pos = skip_blocks(pos + 2)
        elif data[pos] == 0x2C:  # an image: its descriptor, local colour table, LZW data
            info["frames"].append((int.from_bytes(data[pos + 5 : pos + 7], "little"), int.from_bytes(data[pos + 7 : pos + 9], "little")))
            flags = data[pos + 9]
            pos += 10 + (3 << ((flags & 7) + 1) if flags & 0x80 else 0)
            pos = skip_blocks(pos + 1)
        else:
            return None
    return info


def canvas_tree(pad, depth=0, reservation=True):
    """the primitives of a canvas or pad and of its sub-pads in drawing order: (depth, class, name, drawing option); reservation False
    leaves out a TExec define_colors that only reserves colour indices (added where ROOT reads the canvas back: modes root+, root, xml)"""
    found = []
    link = pad.GetListOfPrimitives().FirstLink()
    while link:
        obj = link.GetObject()
        onlyReservation = obj.ClassName() == "TExec" and obj.GetName() == "define_colors" and re.fullmatch(r"if \(!gROOT->GetColor\(\d+\)\) new TColor\(\d+, 1, 1, 1\);", obj.GetTitle())
        if reservation or not onlyReservation:
            found.append((depth, obj.ClassName(), obj.GetName(), str(link.GetOption())))
        if obj.InheritsFrom("TPad"):
            found += canvas_tree(obj, depth + 1, reservation)
        link = link.Next()
    return found


def read_canvas(path):
    """the canvas stored in a root, xml or json file (a key name may hold '/', which TFile::Get cannot read)"""
    if path.endswith(".json"):
        with open(path) as f:
            # ROOT writes an infinite value as 2e308 (JSROOT reads it as infinity), which its own reader refuses: read as the largest double
            text = re.sub(r"(?<![\w.])2e308\b", "1.7976931348623157e308", f.read())
            # and NaN as null (the stored samples of a compiled function NaN in part of its range), which it refuses too: read as 0 in arrays of numbers
            number = r"(?:-?[\d.]+(?:e[-+]?\d+)?|null)"
            text = re.sub(rf"\[\s*{number}(?:\s*,\s*{number})*\s*\]", lambda m: re.sub(r"\bnull\b", "0", m.group(0)) if re.search(r"\d", m.group(0)) else m.group(0), text)
        try:
            obj = ROOT.TBufferJSON.ConvertFromJSON(text)
        except Exception:  # ROOT throws for json it cannot read
            return None
        return ROOT.BindObject(obj, "TCanvas") if obj else None
    f = ROOT.TFile.Open(path)
    keys = [key for key in f.GetListOfKeys() if key.GetClassName() == "TCanvas"] if f else []
    _open_files.append(f)  # open while the canvas is used
    return keys[0].ReadObj() if len(keys) == 1 else None


_open_files = []

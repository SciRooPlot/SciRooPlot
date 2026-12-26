"""The windows of modes show and spread, driven like a user on a virtual display with a window manager (Xvfb and openbox, keys and
window actions by xdotool and wmctrl): browsing with s and a, d moving the shown plot into a window of its own (in front, the browsing
window going on with the next plot), q closing one window, x all, the window manager closing or minimizing windows, the keys typed
in the terminal, c copying the plot to the clipboard and l switching the log scale of the axis under the pointer (the plot copied is
compared with the pictures mode png writes of the plot with and without the log scale), p saving the plot shown as pdf or in the
modes of srp plotmode (with the log scale switched; the window keeps the dashes of its lines), a double-click on an axis or a colour
scale printing the range shown (also after l and after zooming by hand), both naming the axes of horizontal bars as the code sets them. Prints PASS/FAIL per step; screenshots of the screen after some steps are in the work folder (ImageMagick's import).
Timing-dependent: the pause after each action is SRP_WINDOWS_WAIT seconds (default 1; the weekly run takes 2) or --wait.
Needs: Xvfb, openbox, xdotool, wmctrl, xwininfo, xprop, xclip (apt-get install xvfb openbox xdotool wmctrl imagemagick x11-utils xclip); skipped without them.
Also: show after a plot that could not be made opens one window, for the plot made after it; a plot painted again (l) or shown again
(browsing back to it past a plot that cannot be made) gives its messages once, in the terminal and in the run report; a warning that
only the scale switched with l brings is given once and not counted; a double-click on an axis and l do not repeat the warnings about
the shared axes of the plot. The window of a plot with a fill colour but no fill style is white.

usage: SRP_PREFIX=<build or install> SRP_TESTS_WORK=<folder> PYTHONPATH=tests python3 tests/output/windows.py [--wait 1]
"""

import atexit
import json
import os
import pty
import re
import select
import shutil
import subprocess
import sys
import time

wait = float(sys.argv[sys.argv.index("--wait") + 1]) if "--wait" in sys.argv else float(os.environ.get("SRP_WINDOWS_WAIT", "1"))
import numpy as np  # noqa: E402
import srptest as S  # noqa: E402
from srptest import check, finish  # noqa: E402

missingTools = [tool for tool in ("Xvfb", "openbox", "xdotool", "wmctrl", "xwininfo", "xprop", "xclip") if not shutil.which(tool)]
if missingTools:
    S.skip("window-tools")
if not S.display(own=True, screen="1920x1080"):  # a display of its own, ended with the test
    S.skip("display")
if not shutil.which("import"):
    S.left_out("screenshot", "the screenshots kept beside the work files")
managerLog = os.path.join(S.WORK, "openbox.log")
with open(managerLog, "w") as log:
    manager = subprocess.Popen(["openbox", "--sm-disable"], stdout=log, stderr=subprocess.STDOUT)  # without --sm-disable it fails
atexit.register(manager.terminate)  # also when the test ends on an exception
# wmctrl answers only through a running window manager; without one no window would be found and no key would reach a window
for _ in range(20):
    if subprocess.run(["wmctrl", "-m"], capture_output=True, check=False).returncode == 0:
        break
    time.sleep(0.5)
else:
    with open(managerLog) as log:
        check("the window manager runs on the virtual display", False, f"openbox exit status {manager.poll()}: {log.read()[-500:]}")
    finish()

p = S.Project("windows", bases=("1d", "2d", "1d_2x1"))
p.inputs()
PLOTS = ("p1", "p2", "p3", "p4", "p5")
for name in PLOTS:
    plot = S.S.Plot(name, "g", "1d")
    plot[1].AddData("hist", "inputs", name)
    plot[1].AddLegend()
    p.pm.AddPlot(plot)
# a plot that cannot be made (its data is missing) before one that can: show opens one window, for the plot made
plot = S.S.Plot("broken", "fail", "1d")
plot[1].AddData("nosuch", "inputs")
p.pm.AddPlot(plot)
plot = S.S.Plot("after", "fail", "1d")
plot[1].AddData("hist", "inputs")
p.pm.AddPlot(plot)
# a plot with a warning and hints before one that cannot be made: browsing on from the first comes back to it
plot = S.S.Plot("seen", "again", "1d")
plot[1].AddData("hist", "inputs")
plot[1]["X"].SetMinRange(5.0).SetMaxRange(1.0)
p.pm.AddPlot(plot)
plot = S.S.Plot("gone", "again", "1d")
plot[1].AddData("nosuch", "inputs")
p.pm.AddPlot(plot)
# a plot with dashed lines: on screen ROOT draws them with line styles of its own, whose dashes gStyle holds while the window is open
plot = S.S.Plot("dashed", "dash", "1d")
plot[1].AddData("hist", "inputs", "p1").SetLineStyle(2).SetDrawOption("hist")
p.pm.AddPlot(plot)
# the first plot once more, as it is and with a log y axis: the pictures the plot copied from its window is compared with
for name, isLog in (("p1", False), ("p1_log", True)):
    plot = S.S.Plot(name, "ref", "1d")
    plot[1].AddData("hist", "inputs", "p1")
    plot[1].AddLegend()
    if isLog:
        plot[1]["Y"].SetLog()
    p.pm.AddPlot(plot)
# a map with a colour scale
plot = S.S.Plot("m", "map", "2d")
plot[1].AddData("hist2d", "inputs")
plot.SetFillColor(S.S.kRed)  # without a fill style: the canvas stays white
p.pm.AddPlot(plot)
# horizontal bars: ROOT draws the x axis of the histogram vertically, the code sets the vertical axis as Y
plot = S.S.Plot("hb", "bars", "1d")
plot[1].AddData("hist", "inputs", "p1").SetDrawOption(S.S.hbars)
p.pm.AddPlot(plot)
# a plot with a warning when it is made and one that only a log y axis brings (the lower end of its range is not positive)
plot = S.S.Plot("lower", "scale", "1d")
plot[1].AddData("hist", "inputs", "p1")
plot[1]["X"].SetMinRange(5.0).SetMaxRange(1.0)
plot[1]["Y"].SetMinRange(-1.0)
p.pm.AddPlot(plot)
# two touching panels whose y axis the layout shares, the first one taken out: a warning about its shared axes
plot = S.S.Plot("apart", "shared", "1d_2x1")
for pad in (1, 2):
    plot[pad].AddData("hist", "inputs", "p1")
plot.ShareAxis("Y", [1])
p.pm.AddPlot(plot)
first = p.plot()  # saves and selects the project
# the ranges a double-click on an axis reports: the frames of the plots, the ends of the colour scale; where the colour scale is in its
# window (in thousandths of the window, the middle of the bar)
FRAMES = {name: first.frame(name, "ref") for name in ("p1", "p1_log")}
BARS_FRAME = first.frame("hb", "bars")
mapFrame = first.frame_hist("m", "map")
SCALE_RANGE = (mapFrame.GetMinimum(), mapFrame.GetMaximum())
scale, mapPad = mapFrame.GetListOfFunctions().FindObject("palette"), first.pad("m", "map")
SCALE = (round(1000 * (mapPad.GetXlowNDC() + mapPad.GetWNDC() * (scale.GetX1NDC() + scale.GetX2NDC()) / 2)), round(1000 * (1 - mapPad.GetYlowNDC() - mapPad.GetHNDC() * (scale.GetY1NDC() + scale.GetY2NDC()) / 2)))
# where the labels of the y axis of the first of the two panels are in their window
apartPad = first.pad("apart", "shared")
APART_Y = (round(1000 * (apartPad.GetXlowNDC() + 0.6 * apartPad.GetLeftMargin() * apartPad.GetWNDC())), round(1000 * (1 - apartPad.GetYlowNDC() - 0.5 * apartPad.GetHNDC())))
p.plot("ref", ".+", "png")


def picture(file):
    """the pixels of a png file (None if it is no picture, as an empty or missing file)"""
    return S.bitmap(file) if os.path.isfile(file) and os.path.getsize(file) else None


REFERENCE = {name: picture(p.path("out", "ref", f"{name}.png")) for name in ("p1", "p1_log")}


def sh(command):
    return subprocess.run(["bash", "-c", command], capture_output=True, text=True, check=False).stdout


def clients():
    """the ids and titles of the windows the window manager manages (not by wmctrl -l: the one of Ubuntu 26.04 crashes on a window
    without WM_CLIENT_MACHINE, which ROOT's windows lack)"""
    lines = sh("for w in $(xprop -root _NET_CLIENT_LIST | grep -o '0x[0-9a-f]*'); do echo \"$w $(xdotool getwindowname $w)\"; done")
    return {int(line.split(None, 1)[0], 16): line.split(None, 1)[1] for line in lines.splitlines() if len(line.split(None, 1)) == 2}


def windows():
    """the titles of the windows on screen"""
    return set(clients().values())


def active():
    wid = sh("xdotool getactivewindow 2>/dev/null").strip()
    return clients().get(int(wid)) if wid else None


def window_id(title):
    return next((wid for wid, name in clients().items() if name == title), None)


NO_AXIS = "move the pointer onto an axis"  # what plot says after an l with the pointer on no axis
Y_AXIS = (118, 500)  # on the labels of the y axis of a 1d plot, in thousandths of the window
X_AXIS = (500, 858)  # on the labels of its x axis


def pointer(title, at):
    """activates a window and puts the pointer at a place in it (at: in thousandths of the window; moved there in two steps, ROOT finds
    what it is on when it moves inside the window); False if there is no such window"""
    wid = window_id(title)
    if wid is None:
        return False
    position = f"$((X + WIDTH * {at[0]} / 1000)) $((Y + HEIGHT * {at[1]} / 1000 - 2))"
    sh(f"xdotool windowactivate --sync {wid}; eval $(xdotool getwindowgeometry --shell {wid}); xdotool mousemove {position}; xdotool mousemove_relative 0 2")
    time.sleep(0.3 * wait)  # ROOT has to see the pointer move before a key or click (a slow build needs longer)
    return True


def appeared(title, seconds=30):
    """waits until a window is listed, and a pause more until it is drawn (a window opening later could cover the pointer)"""
    end = time.time() + seconds
    while time.time() < end and title not in windows():
        time.sleep(0.2)
    time.sleep(wait)


def key(title, keys, at=(500, 500)):
    """a key typed into a window: ROOT takes keys only with its window active and the pointer inside it"""
    if not pointer(title, at):
        return False
    sh(f"xdotool key {keys}")
    time.sleep(2 * wait)
    return True


def double_click(title, at, log, printed="SetRange("):
    """a double-click in a window: two presses within ROOT's 350 ms, in one xdotool call, the second held (plot sees a double-click
    as the last event of the canvas, which a release handled in the same go replaces; so xdotool's click --repeat is not seen).
    Synthetic double-clicks still get lost now and then: one after which the log of plot has no new line holding printed is repeated,
    up to three times"""
    for _ in range(3):
        before = open(log).read().count(printed)
        if not pointer(title, at):
            return False
        sh("xdotool mousedown 1 sleep 0.05 mouseup 1 sleep 0.1 mousedown 1 sleep 0.4 mouseup 1")
        time.sleep(2 * wait)
        if open(log).read().count(printed) > before:
            break
    return True


def switch_log(title, at, log):
    """l typed with the pointer on an axis: ROOT finds the axis when it sees the pointer move, which it can miss under load (above all in a
    window just opened); an l after which plot said that the pointer is on no axis switched nothing and is repeated, up to three times.
    Returns how often it was repeated"""
    missed = 0
    for _ in range(3):
        before = open(log).read().count(NO_AXIS)
        if not key(title, "l", at=at) or open(log).read().count(NO_AXIS) == before:
            break
        missed += 1
    return missed


def drag(title, start, end):
    """the pointer dragged with the left button held, e.g. along an axis to zoom it"""
    if not pointer(title, start):
        return False
    sh(f"xdotool mousedown 1; sleep 0.1; eval $(xdotool getactivewindow getwindowgeometry --shell); xdotool mousemove $((X + WIDTH * {end[0]} / 1000)) $((Y + HEIGHT * {end[1]} / 1000)); sleep 0.1; xdotool mouseup 1")
    time.sleep(2 * wait)
    return True


def screenshot(name):
    if shutil.which("import"):
        sh(f'import -window root "{p.path(name)}.png"')


def titles(*names):
    return {f"{name}:g" for name in names}


def start(mode, group="g", env=None):
    log = open(p.path(f"{mode}.log"), "w")
    # its lines written at once (into a file plot writes in blocks): the double-clicks read what they printed
    proc = subprocess.Popen(["stdbuf", "-oL", "-eL", S.PLOT, group, ".+", mode], stdout=log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, env=dict(os.environ, **(env or {})))
    time.sleep(8 * wait)
    return proc, log


def log_text(log):
    """what a run started with start printed, without colours"""
    log.close()
    with open(log.name) as f:
        return S.without_colours(f.read())


def ended(proc, seconds=10):
    try:
        return proc.wait(seconds)
    except subprocess.TimeoutExpired:
        proc.kill()
        return None


def step(what, expected, front=None):
    shown = windows()
    check(f"{what}: windows {sorted(expected)}", shown == expected, f"shown {sorted(shown)}")
    if front:
        check(f"{what}: {front} in front", active() == front, f"active {active()}")


# show: browsing, detaching, closing one by one
proc, log = start("show")
step("show starts with the first plot", titles("p1"))
if not windows():  # what the screen and the X server hold then, kept with the work folder of a failed run
    screenshot("show_start")
    with open(p.path("show_start.txt"), "w") as f:
        f.write(sh("wmctrl -m; xwininfo -root -tree 2>&1") + f"plot still running: {proc.poll() is None}\n")
    log.flush()
    print(f"no window after show started (DISPLAY {os.environ.get('DISPLAY')}, plot running: {proc.poll() is None}):")
    print(sh("xprop -root _NET_CLIENT_LIST _NET_ACTIVE_WINDOW 2>&1; locale 2>&1 | head -3; for w in $(xdotool search --name 'p[0-9]:g' 2>/dev/null); do xprop -id $w WM_NAME _NET_WM_NAME WM_CLIENT_MACHINE WM_STATE _NET_WM_STATE 2>&1; done"), flush=True)
    print(sh("wmctrl -m 2>&1; xwininfo -root -tree 2>&1 | grep -v 'has no name' | head -40; tail -20 " + p.path("show.log")), flush=True)
key("p1:g", "d")
step("d: the plot in a window of its own, the browsing window on the next", titles("p1", "p2"), front="p1:g")
key("p1:g", "s")
step("s in the window of its own: nothing changes (browsing keys only in the browsing window)", titles("p1", "p2"))
key("p2:g", "d")
step("d again: the second plot in a window of its own too", titles("p1", "p2", "p3"), front="p2:g")
key("p3:g", "s")
step("s in the browsing window: the next plot", titles("p1", "p2", "p4"))
key("p4:g", "a")
step("a: the plot before (plots in windows of their own are not browsed)", titles("p1", "p2", "p3"))
screenshot("show")
key("p1:g", "q")
step("q in a window of its own closes only it", titles("p2", "p3"))
key("p3:g", "q")
step("q in the browsing window ends browsing, the window of its own stays", titles("p2"))
key("p2:g", "q")
step("q in the last window", set())
check("show ends normally once every window is closed", ended(proc) == 0, f"exit status {proc.returncode}")
text = log_text(log)
check("show says how many plots there are and the keys to browse them, once", text.count("5 plots, one at a time: s next, a previous, q quit") == 1, text[:400])
check("show waits for the windows of their own after browsing ends, and says so once", text.count("Waiting until all windows are closed") == 1, text[-400:])

proc, log = start("show")
key("p1:g", "d")
key("p2:g", "x")
step("x closes every window", set())
check("show ends normally after x", ended(proc) == 0, f"exit status {proc.returncode}")
check("no waiting message when no window is left", "Waiting until all windows are closed" not in log_text(log))


# show: c copies the plot as shown to the clipboard
def clipboard():
    """the picture in the clipboard (None if there is none)"""
    file = p.path("clipboard.png")
    with open(file, "wb") as out:
        out.write(subprocess.run(["xclip", "-selection", "clipboard", "-t", "image/png", "-o"], capture_output=True, check=False).stdout)
    return picture(file)


def same_picture(what, image, expected, name):
    """checks that a picture is (nearly) pixel for pixel the expected one"""
    if image is None or expected is None or image.shape != expected.shape:
        check(what, False, "no picture" if image is None or expected is None else f"picture of {image.shape}, expected {expected.shape}")
        return
    differing = float(np.mean(image != expected))
    check(what, differing < 0.001, f"{differing:.2%} of the pixels differ from {name}")


def copied(what, reference):
    """checks that the clipboard holds the picture mode png writes of the reference plot"""
    same_picture(what, clipboard(), REFERENCE[reference], f"ref/{reference}.png")


proc, log = start("show")
key("p1:g", "c")
copied("c: the clipboard holds the plot as mode png writes it", "p1")
key("p1:g", "s")
key("p2:g", "c")
key("p2:g", "c")
key("p2:g", "a")
key("p1:g", "d")
key("p1:g", "c")
copied("c in a window of its own", "p1")
key("p2:g", "x")
check("show ends normally after c", ended(proc) == 0, f"exit status {proc.returncode}")
text = log_text(log)
copies = (text.count("Copied plot p1 from group g to the clipboard"), text.count("Copied plot p2 from group g to the clipboard"))
check("c says which plot was copied, each time the key is pressed", copies == (2, 2), f"p1 {copies[0]} times, p2 {copies[1]} times: {text[-600:]}")

# show: l switches the log scale of the axis under the pointer; what the window shows then is read from the clipboard
proc, log = start("show")
missed = switch_log("p1:g", Y_AXIS, log.name)
step("l with the pointer on the y axis: the plot stays in its window", titles("p1"))
key("p1:g", "c", at=Y_AXIS)
copied("l with the pointer on the y axis: the plot is painted as with SetLog on that axis", "p1_log")
missed += switch_log("p1:g", Y_AXIS, log.name)
key("p1:g", "c", at=Y_AXIS)
copied("l again: the axis is linear again", "p1")
key("p1:g", "l")
key("p1:g", "c")
copied("l with the pointer on no axis: nothing changes", "p1")
key("p1:g", "d")
appeared("p2:g")
missed += switch_log("p1:g", Y_AXIS, log.name)
step("l in a window of its own: the plot stays in its window", titles("p1", "p2"))
key("p1:g", "c")
copied("l in a window of its own: the plot is painted as with SetLog on that axis", "p1_log")
key("p2:g", "x")
check("show ends normally after l", ended(proc) == 0, f"exit status {proc.returncode}")
text = log_text(log)
setters = (text.count("Pad 1, y axis: plot[1]['Y'].SetLog()"), text.count("Pad 1, y axis: plot[1]['Y'].SetLog(False)"))
check("l prints the line setting the scale shown, to be copied into the code", setters == (2, 1), f"SetLog() {setters[0]} times, SetLog(False) {setters[1]} times: {text[-600:]}")
check("l with the pointer on no axis says what the key is for", text.count(NO_AXIS) == 1 + missed, text[-600:])

# show: p saves the plot shown as pdf, or in the modes of srp plotmode writing a file per plot, with the log scales switched by l
proc, log = start("show")
key("p1:g", "p")
step("p: the plot stays in its window", titles("p1"))
key("p1:g", "x")
check("show ends normally after p", ended(proc) == 0, f"exit status {proc.returncode}")
text = log_text(log)
pdf = p.path("out", "g", "p1.pdf")
check("p with srp plotmode show saves a pdf in the folder of the group", os.path.isfile(pdf), text[-600:])
check("p says where the plot went (its path in the output directory)", "Saved plot p1 from group g to g/p1.pdf." in text, text[-600:])
check("p repeats nothing the plot said when it was shown", text.count("Created plot p1 from group g") == 1, text[-600:])
p.srp("plotmode", "png,svg")
proc, log = start("show")
key("p1:g", "p")
png, svg = p.path("out", "g", "p1.png"), p.path("out", "g", "p1.svg")
same_picture("p with srp plotmode png,svg: the png as mode png writes the plot", picture(png) if os.path.isfile(png) else None, REFERENCE["p1"], "ref/p1.png")
check("p with srp plotmode png,svg: the svg too", os.path.isfile(svg))
switch_log("p1:g", Y_AXIS, log.name)
key("p1:g", "p")
same_picture("p after l: the file has the log scale switched in the window", picture(png), REFERENCE["p1_log"], "ref/p1_log.png")
os.remove(png)
key("p1:g", "d")
key("p1:g", "p")
same_picture("p in a window of its own", picture(png) if os.path.isfile(png) else None, REFERENCE["p1_log"], "ref/p1_log.png")
key("p2:g", "x")
check("show ends normally after p in the modes of srp plotmode", ended(proc) == 0, f"exit status {proc.returncode}")
p.srp("plotmode", "show")
text = log_text(log)
check("p names every file written", text.count("Saved plot p1 from group g to g/p1.png, g/p1.svg.") == 3, text[-600:])
# the window keeps the dashes of its lines while the plot is painted for the file
proc, log = start("show", "dash")
key("dashed:dash", "c")
before = clipboard()
key("dashed:dash", "p")
key("dashed:dash", "c")
same_picture("after p the window is painted as before (dashed lines)", clipboard(), before, "the copy before p")
key("dashed:dash", "x")
check("show ends normally after p on a plot with dashed lines", ended(proc) == 0, f"exit status {proc.returncode}")
log.close()


# show: a double-click on an axis or a colour scale prints the range shown (zooms made by hand included) as the call that sets it
def ranges(text, axis):
    """the ranges printed for an axis of pad 1, in order"""
    pattern = re.escape(f"Pad 1, {axis.lower()} axis: plot[1]['{axis}'].SetRange(") + r"([-+0-9.e]+), ([-+0-9.e]+)\)"
    return [(float(a), float(b)) for a, b in re.findall(pattern, text)]


def same_range(what, got, expected):
    """checks a printed range against the one expected (to the digits printed)"""
    width = expected[1] - expected[0]
    ok = got is not None and all(abs(g - e) <= 1e-3 * abs(e) + 1e-6 * width for g, e in zip(got, expected))
    check(what, ok, f"printed {got}, expected {expected}")


proc, log = start("show")
double_click("p1:g", Y_AXIS, log.name)
step("a double-click on an axis does not browse", titles("p1"))
double_click("p1:g", X_AXIS, log.name)
switch_log("p1:g", Y_AXIS, log.name)
double_click("p1:g", Y_AXIS, log.name)
drag("p1:g", (300, X_AXIS[1]), (600, X_AXIS[1]))
double_click("p1:g", X_AXIS, log.name)
key("p1:g", "x")
check("show ends normally after double-clicks on axes", ended(proc) == 0, f"exit status {proc.returncode}")
text = log_text(log)
yRanges, xRanges = ranges(text, "Y"), ranges(text, "X")
check("a double-click on an axis prints its range, once per double-click", len(yRanges) == 2 and len(xRanges) == 2, text[-800:])
same_range("double-click on the y axis: the range of the frame", yRanges[0] if yRanges else None, FRAMES["p1"]["Y"])
same_range("double-click on the x axis: the range of the frame", xRanges[0] if xRanges else None, FRAMES["p1"]["X"])
same_range("double-click on a log axis (after l): the range in axis values", yRanges[1] if len(yRanges) > 1 else None, FRAMES["p1_log"]["Y"])
full, zoomed = FRAMES["p1"]["X"], xRanges[1] if len(xRanges) > 1 else None
check("double-click after zooming the x axis by hand: the zoomed range", zoomed is not None and full[0] < zoomed[0] < zoomed[1] < full[1], f"printed {zoomed}, full range {full}")

proc, log = start("show", "map")
sh(f'import -window {window_id("m:map")} "{p.path("map.png")}"')
image = picture(p.path("map.png"))
corner = None if image is None else int(image[-10, -10]) & 0xFFFFFF
check("a fill colour without fill style leaves the window white, as the files", corner == 0xFFFFFF, f"{corner} in its corner")
double_click("m:map", SCALE, log.name)
key("m:map", "x")
check("show ends normally after a double-click on a colour scale", ended(proc) == 0, f"exit status {proc.returncode}")
zRanges = ranges(log_text(log), "Z")
same_range("double-click on a colour scale: its range", zRanges[0] if zRanges else None, SCALE_RANGE)

# horizontal bars: the vertical axis is Y and the horizontal one X, for the range printed and for the axis l switches
proc, log = start("show", "bars")
double_click("hb:bars", Y_AXIS, log.name)
double_click("hb:bars", X_AXIS, log.name)
switch_log("hb:bars", X_AXIS, log.name)
key("hb:bars", "x")
check("show ends normally after double-clicks and l on the axes of horizontal bars", ended(proc) == 0, f"exit status {proc.returncode}")
text = log_text(log)
yRanges, xRanges = ranges(text, "Y"), ranges(text, "X")
check("horizontal bars: the ranges of the frame differ (else the axes could not be told apart)", BARS_FRAME is not None and BARS_FRAME["X"] != BARS_FRAME["Y"], f"{BARS_FRAME}")
same_range("horizontal bars, double-click on the vertical axis: the range of Y", yRanges[0] if yRanges else None, BARS_FRAME["Y"] if BARS_FRAME else (0, 0))
# ROOT zooms the contents axis of horizontal bars at a click on it: the range printed is the one shown then, within the frame's
shown, full = xRanges[0] if xRanges else None, BARS_FRAME["X"] if BARS_FRAME else (0, 0)
check("horizontal bars, double-click on the horizontal axis: a range of X", shown is not None and full[0] <= shown[0] < shown[1] <= full[1] * (1 + 1e-3), f"printed {shown}, frame {full}")
check("horizontal bars, l with the pointer on the horizontal axis: the log scale of X", "Pad 1, x axis: plot[1]['X'].SetLog()" in text and "['Y'].SetLog(" not in text, text[-600:])

# spread: every plot in a window, closed by the window manager, by q, minimized, by x
proc, log = start("spread")
step("spread opens a window per plot", titles(*PLOTS))
screenshot("spread")
sh(f"xdotool windowminimize {window_id('p5:g')}")
sh(f"wmctrl -i -c {window_id('p1:g')}")
time.sleep(wait)
key("p2:g", "q")
step("closed by the window manager and by q (one minimized)", titles("p3", "p4", "p5"))
key("p3:g", "x")
step("x closes every window, also a minimized one", set())
check("spread ends normally", ended(proc) == 0, f"exit status {proc.returncode}")
log.close()

# keys typed in the terminal: plot in the foreground of a terminal
pid, fd = pty.fork()
if pid == 0:
    os.execvp("bash", ["bash", "-c", f'"{S.PLOT}" g ".+" show; echo "EXIT $?"; stty -a'])
output = b""


def pump(seconds):
    global output
    end = time.time() + seconds
    while time.time() < end:
        if select.select([fd], [], [], 0.1)[0]:
            try:
                output += os.read(fd, 4096)
            except OSError:
                return


pump(8 * wait)
for typed, expected, what in (("s", titles("p2"), "s in the terminal: the next plot"), ("a", titles("p1"), "a in the terminal: the plot before"), ("d", titles("p1", "p2"), "d in the terminal: the plot in a window of its own")):
    os.write(fd, typed.encode())
    pump(3 * wait)
    step(what, expected)
os.write(fd, b"x")
pump(4 * wait)
step("x in the terminal closes every window", set())
text = output.decode(errors="replace")
settings = set(text.replace(";", " ").split())  # stty -a: the settings apart by blanks or lines (one per line in uutils)
check("plot ends normally, the terminal set back (canonical mode, echo)", "EXIT 0" in text and {"icanon", "echo"} <= settings, text[-600:])
os.close(fd)

# show after a plot that could not be made, in the foreground of a terminal: one viewable window, the plot made after it
pid, fd = pty.fork()
if pid == 0:
    os.execvp("bash", ["bash", "-c", f'"{S.PLOT}" fail ".+" show; echo "EXIT $?"'])
output = b""
pump(8 * wait)
viewable = [line for line in sh("xwininfo -root -tree").splitlines() if '"after:fail"' in line]
mapped = [wid for wid in (line.split()[0] for line in viewable) if "IsViewable" in sh(f"xwininfo -id {wid}")]
check("show after a plot that could not be made: one viewable window, for the plot made after it", len(mapped) == 1 and windows() == {"after:fail"}, f"{len(mapped)} viewable of {len(viewable)} windows named after:fail, shown {sorted(windows())}")
os.write(fd, b"x")
pump(4 * wait)
step("x closes the window of the plot made after the failing one", set())

# a plot painted again in its window (l switching a log scale) or shown again (browsing back to it past a plot that cannot be made)
# gave its messages when it was made: they are neither printed nor counted again, and the run report holds the plot once
report = p.path("again.json")
proc, log = start("show", "again", env={"SCIROOPLOT_REPORT": report, "SCIROOPLOT_VERBOSITY": "hint"})
switch_log("seen:again", Y_AXIS, log.name)
key("seen:again", "s")
step("s past a plot that cannot be made: the plot made before is shown again", {"seen:again"})
key("seen:again", "x")
ended(proc)
text = log_text(log)
said = {what: text.count(mark) for what, mark in (("created", "Created plot seen from group again"), ("warnings", "is ignored: its minimum is not below its maximum"), ("hints", "[untitled-axis]"))}
check("show: a plot painted again after l and shown again after s is created once, its warning and hint said once", said == {"created": 1, "warnings": 1, "hints": 1}, str(said))
summary = json.load(open(report)) if os.path.isfile(report) else {}
entries = [entry for entry in summary.get("plots", []) if entry["name"] == "seen"]
check("show: the run report holds that plot once, its warning and hint counted once", len(entries) == 1 and summary.get("warnings") == 1 and summary.get("hints") == 1, f"{len(entries)} entries, {summary.get('warnings')} warnings, {summary.get('hints')} hints counted")

# a warning that only the scale switched with l brings is given, once however often the scale is switched, and is not counted: the
# run report is about the plots as they were made
report = p.path("scale.json")
proc, log = start("show", "scale", env={"SCIROOPLOT_REPORT": report})
for _ in range(3):
    switch_log("lower:scale", Y_AXIS, log.name)
key("lower:scale", "x")
ended(proc)
text = log_text(log)
said = {what: text.count(mark) for what, mark in (("when made", "is ignored: its minimum is not below its maximum"), ("on the log scale", "a log scale shows only positive values"), ("switched", "['Y'].SetLog("))}
check("show: a warning that only the log scale switched with l brings is given once, the warning of the plot as made not again", said == {"when made": 1, "on the log scale": 1, "switched": 3}, str(said))
summary = json.load(open(report)) if os.path.isfile(report) else {}
check("show: the run report counts the warning of the plot as made only", summary.get("warnings") == 1, f"{summary.get('warnings')} warnings counted")

# a plot gave the warnings about the axes it shares when it was made: a double-click on such an axis and l do not repeat them
proc, log = start("show", "shared")
for _ in range(2):
    double_click("apart:shared", APART_Y, log.name)
switch_log("apart:shared", APART_Y, log.name)
key("apart:shared", "x")
ended(proc)
text = log_text(log)
said = {"warnings": text.count("ShareAxis no longer lets them share it"), "ranges": len(ranges(text, "Y")), "switched": text.count("['Y'].SetLog(")}
check("show: the warning about the shared axes of a plot is given once, not again at each double-click on an axis or l", said == {"warnings": 1, "ranges": 2, "switched": 1}, f"{said}: {text[-600:]}")
finish()

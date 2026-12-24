"""The settings commands of srp (verbosity, color, plotmode, matchmode, matchcase, screenscale, bitmapscale, cache) store every value srp help
documents, shown by srp settings and kept in settings.info, and refuse anything else with exit status 1 and one error, changing nothing.
Without a value they print the current value, changing nothing. srp cache on keeps the copies in the cache folder of the config folder,
srp cache on <folder> in a folder SciRooPlot of its own inside <folder>; srp settings shows that folder.
Without a settings file the documented defaults hold (verbosity log). SCIROOPLOT_VERBOSITY sets the verbosity of one process: the stored
one stays as it is, an invalid value is reported once and ignored. A settings.info edited by hand with an unknown key or an invalid value is reported once
per entry and written again without it, keeping the valid entries."""

import os
import re

from srptest import SRP, WORK, cases, check, config_files, config_folder, describe, finish, left_out, python, run

MODES = ["show", "spread", "pdf", "pdf+", "eps", "ps", "svg", "png", "jpg", "gif", "gif+", "gif+20", "gif+20++", "gif+20++3", "root", "html", "json", "xml", "macro", "root+", "data", "print", "list"]
VALID = {
    "verbosity": ["debug", "hint", "log", "info", "warning", "error", "silent"],
    "color": ["bright", "dark", "off"],
    "plotmode": MODES,
    "matchmode": ["exact", "contains"],
    "matchcase": ["sensitive", "insensitive"],
    "screenscale": ["1", "1.5", "2", "0.25"],
    "bitmapscale": ["1", "1.5", "2", "0.25"],
    "cache": ["off", "on", "results"],
}
INVALID = {
    "verbosity": ["loud"],
    "color": ["red"],
    "plotmode": ["nosuchmode", "gif++", "gif+x", "pdf png", "pdf++", "pdf,pdf+"],
    "matchmode": ["regex"],
    "matchcase": ["maybe"],
    "screenscale": ["0", "-1", "abc", "nan", "inf", "1.5x", "21"],
    "bitmapscale": ["0", "-2", "abc", "nan", "inf", "2x", "300"],
    "cache": ["yes", "/tmp/srp-cache"],
}
DEFAULTS = {"verbosity": "info", "plotmode": "show", "matchmode": "exact", "matchcase": "sensitive", "screenscale": "1", "bitmapscale": "1", "cache": "off", "current project": "none"}
# the value srp settings shows for a stored value (the cache: on with the folder of the copies)
SHOWN = {("cache", "on"): lambda config: f"on ({os.path.join(config, 'cache')})", ("cache", "results"): lambda config: f"results ({os.path.join(config, 'cache')})"}


def read_text(path):
    with open(path) as f:
        return f.read()


def shown(config):
    """the settings srp settings shows, by name"""
    rows = run(SRP, "settings", config=config).stdout.splitlines()[1:]
    pairs = [re.split(r"\s{2,}", row.strip(), maxsplit=1) for row in rows if row.strip()]
    return {pair[0]: pair[-1] for pair in pairs}


config = config_folder("config_defaults")
got = shown(config)
check("defaults without a settings file", all(got.get(k) == v for k, v in DEFAULTS.items()), f"{got}")
# SCIROOPLOT_VERBOSITY (the tests run with hint) sets the verbosity of one process: srp shows and keeps the stored one
run(SRP, "verbosity", "warning", config=config)
out = run(SRP, "verbosity", config=config, env={"SCIROOPLOT_VERBOSITY": "debug"})
check("SCIROOPLOT_VERBOSITY leaves the stored verbosity as it is", out.stdout.split()[-1:] == ["warning"] and "verbosity warning" in read_text(os.path.join(config, "settings.info")), out.tail())
out = run(SRP, "verbosity", config=config, env={"SCIROOPLOT_VERBOSITY": "loud"})
check("an invalid SCIROOPLOT_VERBOSITY is reported once and ignored", out.rc == 0 and out.text.count("Ignoring invalid SCIROOPLOT_VERBOSITY 'loud'") == 1, out.tail())

todo = cases({"setting": list(VALID), "value": sorted({v for values in list(VALID.values()) + list(INVALID.values()) for v in values})}, valid=lambda c: c["value"] in VALID[c["setting"]] + INVALID[c["setting"]], always=lambda c: True)
for i, case in enumerate(todo):
    what = describe(case)
    config = config_folder(f"config{i}")
    run(SRP, "verbosity", "info", config=config)  # a settings file to compare
    before = config_files(config)
    out = run(SRP, case["setting"], case["value"], config=config)
    if case["value"] in VALID[case["setting"]]:
        stored = read_text(os.path.join(config, "settings.info")).splitlines()
        check(
            f"stored and shown: {what}",
            out.rc == 0 and not out.errors() and shown(config).get(case["setting"]) == SHOWN.get((case["setting"], case["value"]), lambda c, value=case["value"]: value)(config) and (f"{case['setting']} {case['value']}" in stored or f'{case["setting"]} "{case["value"]}"' in stored),
            f"rc {out.rc}, shown {shown(config).get(case['setting'])}: {out.tail()}",
        )
    else:
        check(f"refused with one error, nothing changed: {what}", out.rc == 1 and len(out.errors()) == 1 and config_files(config) == before, f"rc {out.rc}: {out.tail()}")

# without a value: the current value, nothing changed
for setting in VALID:
    config = config_folder(f"show_{setting}")
    run(SRP, "verbosity", "info", config=config)
    before = config_files(config)
    out = run(SRP, setting, config=config)
    current = shown(config).get(setting)
    check(f"srp {setting} without a value prints its value, changing nothing", out.rc == 0 and not out.errors() and out.stdout.strip() == current and config_files(config) == before, f"rc {out.rc}, printed {out.stdout.strip()!r}, shown {current!r}: {out.tail()}")

# srp cache on <folder>: the copies in <folder>/SciRooPlot; anything else after on or off is refused
home = os.path.expanduser("~")
for i, (folder, stored_folder) in enumerate((("/a b/c", "/a b/c"), ("~/srp-cache-test", os.path.join(home, "srp-cache-test")), ("/tmp//x/../y", "/tmp/y"))):
    config = config_folder(f"cache_folder{i}")
    out = run(SRP, "cache", "on", folder, config=config)
    stored = read_text(os.path.join(config, "settings.info")).splitlines() if out.rc == 0 else []
    want = f"on ({os.path.join(stored_folder, 'SciRooPlot')})"
    check(f"srp cache on {folder}: stored, shown with the folder of the copies", out.rc == 0 and not out.errors() and shown(config).get("cache") == want and f'cache "on {stored_folder}"' in stored, f"rc {out.rc}, shown {shown(config).get('cache')!r}, stored {stored}: {out.tail()}")
    off = run(SRP, "cache", "off", config=config)
    check(f"srp cache off after srp cache on {folder}", off.rc == 0 and shown(config).get("cache") == "off", f"rc {off.rc}, shown {shown(config).get('cache')!r}: {off.tail()}")
for args in (("off", "/tmp/x"), ("on", "/a", "/b")):
    config = config_folder(f"cache_bad{len(os.listdir(WORK))}")
    run(SRP, "verbosity", "info", config=config)
    before = config_files(config)
    out = run(SRP, "cache", *args, config=config)
    status = 2 if len(args) > 2 else 1  # too many words: a command line srp cannot take
    check(f"srp cache {' '.join(args)} refused with exit status {status} and one error, nothing changed", out.rc == status and len(out.errors()) == 1 and config_files(config) == before, f"rc {out.rc}: {out.tail()}")
# a settings file edited by hand
config = config_folder("config_edited")
with open(os.path.join(config, "settings.info"), "w") as f:
    f.write("verbosity loud\nfoo bar\nmatchmode contains\nbitmapscale -3\n")
out = run(SRP, "settings", config=config)
reports = [line for line in out.text.splitlines() if "settings.info" in line]
check("an unknown key and invalid values in settings.info are reported once each", len(reports) == 3 and all(any(w in line for line in reports) for w in ("foo", "loud", "-3")), out.tail())
check("the valid entries of an edited settings.info are kept", shown(config).get("matchmode") == "contains", f"{shown(config)}")
again = run(SRP, "settings", config=config)
text = read_text(os.path.join(config, "settings.info"))
check("an edited settings.info is written again without the bad entries", not [line for line in again.text.splitlines() if "settings.info" in line] and "foo" not in text and "loud" not in text and "-3" not in text and "matchmode contains" in text, again.tail() + text)
# lines that cannot be read (a stray bracket, a quote never closed): the others still count, also after the next change
for what, line in (("bracket", "{"), ("closing bracket", "}"), ("quote", 'matchmode "contains')):
    with open(os.path.join(config, "settings.info"), "w") as f:
        f.write(f"verbosity error\n{line}\nbitmapscale 3\n")
    out = run(SRP, "settings", config=config)
    reports = [text for text in out.text.splitlines() if "settings.info" in text]
    check(f"a stray {what} in settings.info: one message", len(reports) == 1 and "Only its lines that can be read are used" in reports[0], f"{reports}")
    before = shown(config)
    check(f"a stray {what} in settings.info: the other settings are kept", before.get("verbosity") == "error" and before.get("bitmapscale") == "3", f"{before}")
    run(SRP, "screenscale", "0.7", config=config)
    after = shown(config)
    check(f"a stray {what} in settings.info: kept by the next change", (after.get("verbosity"), after.get("bitmapscale"), after.get("screenscale")) == ("error", "3", "0.7"), f"{after}")
# a program setting a locale with a decimal comma (Python's locale.setlocale) reads and keeps the scales (std::stod read 1.5 as 1, and saved that)
comma = config_folder("comma")
run(SRP, "screenscale", "1.5", config=comma)
kept = python("import locale\ntry:\n    locale.setlocale(locale.LC_ALL, 'de_DE.UTF-8')\nexcept locale.Error:\n    print('NO_LOCALE')\nfrom SciRooPlot import *\npm = PlotManager('c')\npm.SaveProject()", config=comma)
if "NO_LOCALE" in kept.text:
    left_out("locales", "a program with a decimal-comma locale")
else:
    text = read_text(os.path.join(comma, "settings.info"))
    check("a program with a decimal-comma locale keeps the scale settings", "screenscale 1.5" in text, kept.tail() + text)
# a relative folder of srp cache on is taken from the working directory, as the paths of srp add and srp set
relative = config_folder("cache_relative")
out = run(SRP, "cache", "on", "copies/here", config=relative, cwd=WORK)
shown = run(SRP, "cache", config=relative)
check("srp cache on with a relative folder: stored as a path from the working directory", out.rc == 0 and os.path.join(WORK, "copies", "here") in shown.stdout, out.tail() + shown.tail())
finish()

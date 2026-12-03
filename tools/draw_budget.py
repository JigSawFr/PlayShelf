#!/usr/bin/env python3
"""Draw-call budget: nanovg's draw calls and triangles per tab of the
desktop build, against a reference kept in the repository.

    tools/draw_budget.py                 compare with tests/perf/draw_budget.json
    tools/draw_budget.py --update        measure again and rewrite the reference
    tools/draw_budget.py --only home     one screen

Needs the desktop build (`make desktop`) and what tools/perf_frames.sh needs
(xvfb-run, xdotool, ImageMagick, dbus). The counters are the ones of
tools/perf_frames.sh (PLAYSHELF_SIM_STATS): they depend on what the screen
draws, not on how fast the machine is, so a pull request that makes a screen
draw more fails here whatever the runner. Every frame is drawn
(PERF_REDRAW=false) and the figure of a screen is the median of its steady
state, the last 4 s.

A screen fails when a counter goes over its reference by more than the
tolerance (TOLERANCE of it, at least SLACK counts: a label that wraps one
more line must not need an update of the reference). A counter that went
down by as much is reported, not failed: run with --update and commit the file
so the new, lower figure is the one the next pull request is held to.

The reference carries `schema` (docs/contributing/formats.md): a reference
written by a newer version of this tool is not compared (an error that says
so), and one that lacks a screen asks for --update.
"""
import argparse
import json
import os
import statistics
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
REF = os.path.join(ROOT, "tests", "perf", "draw_budget.json")
SCHEMA = 1
TOLERANCE = 0.05   # 5 % over the reference
SLACK = {"draw_calls": 3, "triangles": 60}
COUNTERS = ("draw_calls", "triangles")

# name: the keys pressed before the measure (xdotool names, tools/perf_frames.sh).
# The focus starts on the rail, on Home: Down moves to the next tab, whose
# screen is then the one drawn.
SCREENS = {
    "home": "",
    "library": "Down",
    "catalogue": "Down Down",
    "downloads": "Down Down Down",
}


def measure(name, keys):
    """The median draw calls and triangles per frame of one screen."""
    out = os.path.join(ROOT, "build-desktop", "perf", f"budget-{name}")
    env = dict(os.environ, PERF_REDRAW="false", PERF_KEYS=keys)
    p = subprocess.run([os.path.join(ROOT, "tools", "perf_frames.sh"), f"budget-{name}"],
                       env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    rows = []
    try:
        with open(os.path.join(out, "stats.txt")) as f:
            rows = [list(map(int, l.split())) for l in f if len(l.split()) == 6]
    except OSError:
        pass
    if not rows:
        sys.exit(f"{name}: no frames recorded\n{p.stdout}")
    end = rows[-1][0]
    win = [r for r in rows if end - r[0] <= 4_000_000]
    return {
        "draw_calls": round(statistics.median(r[2] for r in win)),
        "triangles": round(statistics.median(r[3] + r[4] + r[5] for r in win)),
    }


def limit(ref, counter):
    return ref + max(SLACK[counter], int(ref * TOLERANCE))


def load():
    try:
        with open(REF) as f:
            doc = json.load(f)
    except OSError:
        sys.exit(f"no reference ({os.path.relpath(REF, ROOT)}): run tools/draw_budget.py --update")
    if not isinstance(doc, dict) or not isinstance(doc.get("screens"), dict):
        sys.exit(f"{os.path.relpath(REF, ROOT)}: no screens")
    if doc.get("schema", 0) > SCHEMA:
        sys.exit(f"{os.path.relpath(REF, ROOT)} is schema {doc['schema']}, newer than this tool's {SCHEMA}: nothing compared")
    return doc


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--update", action="store_true", help="rewrite the reference with what is measured")
    ap.add_argument("--only", action="append", choices=sorted(SCREENS), help="measure these screens only")
    args = ap.parse_args()
    names = args.only or list(SCREENS)

    got = {n: measure(n, SCREENS[n]) for n in names}
    for n in names:
        print(f"{n:8} {got[n]['draw_calls']:5} draw calls {got[n]['triangles']:7} triangles")

    if args.update:
        doc = {"schema": SCHEMA, "screens": {}}
        if os.path.exists(REF):
            with open(REF) as f:
                old = json.load(f)
            if old.get("schema", 0) > SCHEMA:
                sys.exit("the reference is of a newer schema: not rewritten")
            doc["screens"].update(old.get("screens", {}))
        doc["screens"].update(got)
        doc["screens"] = {k: doc["screens"][k] for k in SCREENS if k in doc["screens"]} | \
            {k: v for k, v in doc["screens"].items() if k not in SCREENS}
        os.makedirs(os.path.dirname(REF), exist_ok=True)
        with open(REF, "w") as f:
            json.dump(doc, f, indent=2)
            f.write("\n")
        print(f"wrote {os.path.relpath(REF, ROOT)}")
        return 0

    ref = load()["screens"]
    failed = False
    for n in names:
        if n not in ref:
            print(f"::error title=Draw budget ({n})::no reference for this screen: tools/draw_budget.py --update")
            failed = True
            continue
        for c in COUNTERS:
            r, g = ref[n][c], got[n][c]
            if g > limit(r, c):
                print(f"::error title=Draw budget ({n})::{c} {g} over the reference {r} "
                      f"(limit {limit(r, c)}): the screen draws more than before. Fix it, or if it is meant, "
                      f"run tools/draw_budget.py --update and commit tests/perf/draw_budget.json")
                failed = True
            elif g < r - max(SLACK[c], int(r * TOLERANCE)):
                print(f"::notice title=Draw budget ({n})::{c} {g} under the reference {r}: "
                      f"run tools/draw_budget.py --update to hold the next change to the lower figure")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

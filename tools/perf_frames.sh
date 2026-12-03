#!/bin/bash
# Per-frame cost of one screen of the desktop build, headlessly.
#
#   tools/perf_frames.sh <name> [VAR=value ...]
#
# Starts build-desktop/playshelf on an Xvfb display (software GL, the same
# conditions as the smoke test: fixed console time, still focus, no festive
# decor, no network), presses the keys of PERF_KEYS (none: the Home tab), lets
# the screen settle, takes a screenshot and quits. The app records one line per frame while it runs
# (PLAYSHELF_SIM_STATS, main.cpp): the frame time with the FPS limiter off
# and nanovg's own counters (draw calls, triangles). The summary covers the last
# 4 s, the steady state. Everything lands in build-desktop/perf/<name>/.
#
# PERF_REDRAW=false draws every frame (redraw_on_demand off, the app's
# default is on: the lines then count the frames drawn, not the frames run),
# PERF_THEME=light runs the light variant, PERF_KEYS the keys to press first
# (see below). Extra VAR=value pairs go to the app: PLAYSHELF_SIM_CADRAN_NOGLOW=1
# to leave out the look's background glow, any PLAYSHELF_SIM_* knob of the
# simulated console.
#
# Software GL rasterises on the CPU, so these figures weigh fills (pixels)
# far more than the console's GPU does; compare screens with each other,
# do not read them as console milliseconds. Needs xvfb-run, xdotool,
# ImageMagick and dbus (dbus-run-session: Aurore asks the session bus for
# a screensaver inhibitor and aborts without one).
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
APP="$ROOT/build-desktop/playshelf"
NAME="${1:?usage: tools/perf_frames.sh <name> [VAR=value ...]}"; shift
DIR="$ROOT/build-desktop/perf/$NAME"
[ -x "$APP" ] || { echo "no desktop build: make desktop first"; exit 1; }
rm -rf "$DIR"; mkdir -p "$DIR/run/playshelf_data"
# French, dark (PERF_THEME=light for the other variant).
echo "{\"language\":\"fr\",\"theme\":\"${PERF_THEME:-dark}\",\"redraw_on_demand\":${PERF_REDRAW:-true}}" > "$DIR/run/playshelf_data/config.json"
# The keys pressed before the screenshot, 0.6 s apart (xdotool names; Return
# is A, Escape B), the focus starting on the rail: PERF_KEYS="Down" is the
# Library, "Down Right" goes into it. None: the Home tab.
KEYS="${PERF_KEYS-}"

# The steps on the display, as a script: an exported function does not
# survive xvfb-run and dbus-run-session.
cat > "$DIR/inner.sh" <<INNER
cd "$DIR/run" || exit 1
export LIBGL_ALWAYS_SOFTWARE=1 TZ=UTC
export PLAYSHELF_SIM_NOW="\${PLAYSHELF_SIM_NOW:-1791475200}" PLAYSHELF_SIM_STILL_FOCUS="\${PLAYSHELF_SIM_STILL_FOCUS:-1}"
# What the smoke test fixes (tools/desktop_smoke.py): no Christmas decor, nothing
# fetched, the demo's server at once, one made-up version in the header.
export PLAYSHELF_SIM_NO_FESTIVE=1 PLAYSHELF_SIM_NO_ATLAS=1 PLAYSHELF_SIM_LATEST=offline PLAYSHELF_SIM_SPEED=0
export PLAYSHELF_SIM_VERSION="1.0.0:1a2b3c4"
export PLAYSHELF_SIM_STATS="$DIR/stats.txt"
"$APP" > app.log 2>&1 &
pid=\$!
sleep 8   # the demo's icons come in
for k in $KEYS; do xdotool keydown "\$k" sleep 0.05 keyup "\$k"; sleep 0.6; done
sleep 6
import -window root "$DIR/shot.png"
kill -TERM \$pid; sleep 1; kill -KILL \$pid 2>/dev/null; wait \$pid 2>/dev/null
KEYS="$KEYS"
INNER
BUS=""; command -v dbus-run-session > /dev/null && BUS="dbus-run-session --"
env "$@" xvfb-run -a -s "-screen 0 1280x720x24" $BUS bash "$DIR/inner.sh"

python3 - "$DIR/stats.txt" <<'PY'
import statistics, sys
rows = [list(map(int, l.split())) for l in open(sys.argv[1]) if len(l.split()) == 6]
if not rows:
    print("no frames recorded (see app.log)"); sys.exit(1)
end = rows[-1][0]
win = [r for r in rows if end - r[0] <= 4_000_000]
ft = sorted(r[1] for r in win)
p95 = ft[min(len(ft) - 1, int(0.95 * len(ft)))]
print(f"frames: {len(win)} in the last 4 s ({len(win) / 4:.0f} fps, limiter off)")
print(f"frame time: median {statistics.median(ft) / 1000:.2f} ms, p95 {p95 / 1000:.2f} ms, mean {statistics.mean(ft) / 1000:.2f} ms")
m = lambda i: statistics.mean(r[i] for r in win)
print(f"nanovg per frame: {m(2):.0f} draw calls, {m(3):.0f} fill tris, {m(4):.0f} stroke tris, {m(5):.0f} text tris")
PY

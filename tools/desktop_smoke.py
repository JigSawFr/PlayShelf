#!/usr/bin/env python3
"""Headless UI smoke test of the desktop build (simulated backend).

Starts build-desktop/playshelf on an X display (Xvfb), opens every tab, the
pickers of Preferences, the quick settings (−), About › Help & diagnostics
and, with the developer mode turned on by seven presses of Y on About's
header, About › Developer and the diagnostic report; it fails if the app
dies on the way (Aurore throws on unknown XML attributes, missing views,
…). Screenshots of each screen are written to the output folder.

The "loading" scenario stops the start-up on the loading screen
(PLAYSHELF_SIM_HOLD_LOADING), at its last step, for its screenshot. Every
other scenario waits for the first screen after it, at least 2 s later (the
intro).

The "atlas" scenario lets the demo's Atlas files come (the other scenarios turn them off, PLAYSHELF_SIM_NO_ATLAS) and
opens, in the Catalogue ordered by the best known, the game the demo's Atlas says most of: its sheet with the score, its
series row, its Details tab with the reviews' tiles.

The "nup" scenario places a game the demo serves as a NUP package: the Catalogue says it needs a launcher, Preferences
declares one, the download puts the file in Games (no .part left, placed.json written) and the game's page says so.

Usage: tools/desktop_smoke.py <out-dir> [loading|atlas|journal|nup]   (needs DISPLAY, xdotool, ImageMagick)
Environment knobs of the simulated backend (PLAYSHELF_SIM_*) are passed
through; the console time is fixed (PLAYSHELF_SIM_NOW, TZ), the focus glow
still (PLAYSHELF_SIM_STILL_FOCUS) and the header's version badge on one
development build (PLAYSHELF_SIM_VERSION) and the demo's server at once
(PLAYSHELF_SIM_SPEED) unless set. A build with the demo (`make desktop`)
starts with its server and games; PLAYSHELF_SIM_NO_DEMO=1 as a new console.
"""
import atexit
import ctypes
import ctypes.util
import glob
import hashlib
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = os.path.join(ROOT, "build-desktop", "playshelf")
OUT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "smoke")
SCENARIO = sys.argv[2] if len(sys.argv) > 2 else ""
LOADING = SCENARIO == "loading"
ATLAS = SCENARIO == "atlas"
JOURNAL = SCENARIO == "journal"
NUP = SCENARIO == "nup"
if SCENARIO not in ("", "loading", "atlas", "journal", "nup"):
    print("unknown scenario:", SCENARIO)
    sys.exit(2)
os.makedirs(OUT, exist_ok=True)
run_dir = os.path.join(OUT, "run")
shutil.rmtree(run_dir, ignore_errors=True)   # a first start: no settings, no logs
os.makedirs(run_dir, exist_ok=True)
# Another Boréale homebrew on the SD card, with something to say (for
# information, so the bell's number stays PlayShelf's own): a fictional one,
# its .nro, its registry entry and its bell.
other_sd = os.path.join(run_dir, "playshelf_data", "sd")
for rel, text in (
    ("switch/Lantern/Lantern.nro", "NRO0"),
    ("config/boreale/apps/lantern.conf", "schema=1\nname=Lantern\nversion=0.3.0\n"),
    # The update check made for all found a newer Lantern: the bell says so.
    ("config/boreale/updates.conf", "schema=1\nchecked=1\nlatest.lantern=0.4.0\n"),
    ("config/boreale/notices/lantern.json",
     '{"schema":1,"module":"lantern","nro":"switch/Lantern/Lantern.nro","notices":[{"id":"dl","level":"progress",'
     '"title":"Downloading Star Kart Racers","detail":"2 of 3 files","lang":"en-US","progress":40,"route":"downloads"}]}'),
):
    os.makedirs(os.path.dirname(os.path.join(other_sd, rel)), exist_ok=True)
    open(os.path.join(other_sd, rel), "w").write(text)

# The "journal" scenario starts in developer mode with the journal at Verbose,
# so Preferences › Logs offers every level and the Journal screen has lines.
if JOURNAL:
    open(os.path.join(run_dir, "playshelf_data", "config.json"), "w").write(
        '{"schema": 1, "dev_mode": true, "log_level": "verbose"}\n')

# The Boréale agent (Preferences › Boréale agent): an older one on the SD card,
# running, and a newer one carried in the romfs, so the screen offers the update.
agent_tid = "4200000000504741"
os.makedirs(os.path.join(other_sd, "atmosphere", "contents", agent_tid), exist_ok=True)
open(os.path.join(other_sd, "atmosphere", "contents", agent_tid, "exefs.nsp"), "w").write("OLD")
open(os.path.join(other_sd, "atmosphere", "contents", agent_tid, "version.txt"), "w").write("version=0.9.0\n")
bundled_dir = os.path.join(run_dir, "bundled")
os.makedirs(os.path.join(bundled_dir, "agent"), exist_ok=True)
open(os.path.join(bundled_dir, "agent", "exefs.nsp"), "w").write("NEW")
os.makedirs(os.path.join(other_sd, "config", "boreale"), exist_ok=True)
open(os.path.join(other_sd, "config", "boreale", "link.conf"), "w").write(
    "schema=1\nenabled=1\nhost=broker.example.org\nport=8883\ntls=1\nusername=console\npassword=secret\n")
open(os.path.join(bundled_dir, "agent", "version.txt"), "w").write(
    "version=1.0.0\ncommit=abcdef0\nsha256=" + hashlib.sha256(b"NEW").hexdigest() + "\n")

env = dict(os.environ, LIBGL_ALWAYS_SOFTWARE="1")
env["PLAYSHELF_SIM_BUNDLED"] = bundled_dir
env["PLAYSHELF_SIM_MODULES"] = "agent:running"
env["PLAYSHELF_SIM_AGENT_RELEASE"] = "1.2.0"   # boreale-link's latest release, newer than both copies
# ImageMagick 7 keeps the version 6 commands (import, convert, montage) as
# aliases of `magick` that warn on every call; version 6 has no `magick`.
IM = ["magick"] if shutil.which("magick") else []
# One console time and time zone for every run, so the screenshots can be
# compared with the reference ones (tools/visual_check.py): Thursday
# 8 October 2026, 16:00 UTC. Only the footer clock follows the host.
env.setdefault("PLAYSHELF_SIM_NOW", "1791475200")
env.setdefault("TZ", "UTC")
# The focus highlight without its moving glow (ui/cadran_frame.cpp).
env.setdefault("PLAYSHELF_SIM_STILL_FOCUS", "1")
# And no Christmas decor, whatever the date of the run.
env.setdefault("PLAYSHELF_SIM_NO_FESTIVE", "1")
env["PLAYSHELF_SIM_FOCUS_LOG"] = "1"     # each line focused, by its words (go_to())
# Aurore writes there, on every loop, its number and whether the screen has
# settled (AURORE_SETTLE_FILE, a build with AURORE_DEV_TOOLS): pause() waits
# for that instead of a fixed time.
SETTLE = os.path.join(OUT, "settle.txt")
env["AURORE_SETTLE_FILE"] = SETTLE
# One made-up development build, not this build's version and commit
# (app.cpp): the header's version badge stays the same from one build to the
# next.
env.setdefault("PLAYSHELF_SIM_VERSION", "1.0.0:1a2b3c4")
# No network: the update check answers at once.
env.setdefault("PLAYSHELF_SIM_LATEST", "offline")
# Atlas' files are not fetched either: Home shows the demo's, not the ones of the day (the "atlas" scenario has the demo's).
if ATLAS:
    env.setdefault("PLAYSHELF_SIM_NO_SHIPPED_ATLAS", "1")    # the demo's files are older than the shipped ones: they would be turned away
else:
    env.setdefault("PLAYSHELF_SIM_NO_ATLAS", "1")
# The demo's server at once (docs/contributing/simulator.md): every icon of
# the Catalogue there for its screenshot.
env.setdefault("PLAYSHELF_SIM_SPEED", "0")
if LOADING:
    env["PLAYSHELF_SIM_HOLD_LOADING"] = "1"

log = open(os.path.join(OUT, "app.log"), "w")


def have(tool):
    return shutil.which(tool) is not None


# Line-buffered output, so app.log is complete at any moment.
cmd = (["stdbuf", "-oL", "-eL"] if have("stdbuf") else []) + [APP]
if have("dbus-run-session"):
    cmd = ["dbus-run-session", "--"] + cmd
# In a group of its own: stopping only dbus-run-session would leave the app
# running, so the whole group gets the signal (stop_app()).
proc = subprocess.Popen(cmd, cwd=run_dir, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)


def stop_app(sig):
    """Sends `sig` to the app's whole process group (dbus-run-session, the
    app and whatever it started)."""
    try:
        os.killpg(proc.pid, sig)
    except ProcessLookupError:
        pass


atexit.register(lambda: stop_app(signal.SIGKILL))   # whatever way the script ends


def alive():
    return proc.poll() is None


# The pauses around a press (the longest: pause() ends them as soon as the
# screen has settled) and before a screenshot (all of it, shot()). Aurore's longest animation (a
# toast coming in) takes 300 ms, and a label starts scrolling after 1.5 s
# focused: a screenshot comes 0.9 s after the last press at most, every
# animation over, no label moving yet.
KEY_BEFORE = 0.35
KEY_AFTER = 0.1
SHOT_WAIT = 0.45


def _settle():
    """The app's loop number and whether its screen has settled, or None (no
    file yet, a build without AURORE_DEV_TOOLS)."""
    try:
        with open(SETTLE) as f:
            loop, ok = f.read().split()
        return int(loop), ok == "1"
    except (OSError, ValueError):
        return None


def pause(most):
    """Waits for the screen to settle: a loop of the app's, begun after this
    call, with no animation, no task, the input free and nothing to redraw
    (Aurore's Application::isSettled()), `most` seconds at most, the fixed
    pause this used to be. A screen that never settles (a label scrolling
    after 1.5 s focused) gets that pause, no more; one that settles at once
    no longer waits it out."""
    end = time.time() + most
    first = _settle()
    if first is None:
        time.sleep(most)
        return
    while time.time() < end:
        now = _settle()
        if now and now[0] > first[0] + 1 and now[1]:
            return
        time.sleep(0.01)


class _Keys:
    """Key presses through XTest (libXtst, which xdotool uses too): the press
    and its release go together, the release with XTest's delay, which the X
    server itself waits. Sent by xdotool with a sleep between them, a release
    could come late on a busy machine, and a key the app sees held 250 ms is
    repeated (Aurore's BUTTOM_REPEAT_TRIGGER)."""

    def __init__(self):
        self.x11 = ctypes.CDLL(ctypes.util.find_library("X11") or "libX11.so.6")
        self.xtst = ctypes.CDLL(ctypes.util.find_library("Xtst") or "libXtst.so.6")
        self.x11.XOpenDisplay.restype = ctypes.c_void_p
        self.x11.XOpenDisplay.argtypes = [ctypes.c_char_p]
        self.x11.XStringToKeysym.restype = ctypes.c_ulong
        self.x11.XStringToKeysym.argtypes = [ctypes.c_char_p]
        self.x11.XKeysymToKeycode.restype = ctypes.c_ubyte
        self.x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
        self.x11.XSync.argtypes = [ctypes.c_void_p, ctypes.c_int]
        self.x11.XCloseDisplay.argtypes = [ctypes.c_void_p]
        self.xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
        self.display = self.x11.XOpenDisplay(env["DISPLAY"].encode())
        if not self.display:
            fail("cannot open the display " + env["DISPLAY"])
        # Closed before the script ends: a client still connected kept
        # xvfb-run's Xvfb alive for seconds, its display taken from the next
        # run's.
        atexit.register(self.close)

    def close(self):
        if self.display:
            self.x11.XCloseDisplay(self.display)
            self.display = None

    def press(self, name, hold):
        code = self.x11.XKeysymToKeycode(self.display, self.x11.XStringToKeysym(name.encode()))
        if not code:
            fail(f"no key {name!r}")
        self.xtst.XTestFakeKeyEvent(self.display, code, 1, 0)
        self.xtst.XTestFakeKeyEvent(self.display, code, 0, round(hold * 1000))
        self.x11.XSync(self.display, 0)   # back once the server has released it


_keys = None


def key(name, n=1, hold=0.02):
    """Presses `name` n times, each exactly once: waits for the screen to
    settle (pause(), KEY_BEFORE at most: Aurore's animations last 300 ms at
    most), presses it and releases it `hold` seconds later, timed by the X
    server (_Keys) so a busy machine cannot hold it longer, then waits for
    the press to be taken in (pause(), KEY_AFTER at most)."""
    global _keys
    if _keys is None:
        _keys = _Keys()
    for _ in range(n):
        pause(KEY_BEFORE)
        _keys.press(name, hold)
        pause(KEY_AFTER)


def log_lines():
    log.flush()
    return open(os.path.join(OUT, "app.log"), errors="replace").read().splitlines()


def intro_ms():
    """The intro's length the app logged ("start-up: intro, N ms at least", from
    LoadingActivity::INTRO_US), in ms, or None when it logged none. The checks
    read it here, so the duration lives in one place."""
    for l in log_lines():
        m = re.search(r"start-up: intro, (\d+) ms at least", l)
        if m:
            return int(m.group(1))
    return None


def focused():
    """The words of the line that has the focus now (PLAYSHELF_SIM_FOCUS_LOG:
    Aurore's cadran/ui/focus_log.cpp), or None."""
    last = None
    for l in log_lines():
        at = l.find("focus: ")
        if at >= 0:
            last = l[at + len("focus: "):]
    return last.replace(" ", " ") if last is not None else None


def go_to(label, direction="Down", most=25):
    """Presses `direction` until the line `label` has the focus (its words, in
    English), `most` times at most."""
    pause(KEY_BEFORE)
    for _ in range(most):
        if focused() == label:
            return
        key(direction)
    if focused() != label:
        fail(f"no line {label!r} reached with {direction} (the focus on {focused()!r})")


def shot(name):
    # The old fixed pause before a screenshot, whatever pause() says: a view
    # drawing itself on the clock without asking for a frame (a fade in a
    # section's title) is out of Aurore's sight. The presses before it are
    # where the time is won.
    time.sleep(KEY_AFTER + SHOT_WAIT)
    subprocess.run(IM + ["import", "-window", "root", os.path.join(OUT, name + ".png")], env=env)
    if not alive():
        fail(f"app exited while showing {name}")


def logged(text):
    return any(text in l for l in log_lines())


def fail(msg):
    print("SMOKE FAILED:", msg)
    print("\n".join(log_lines()[-60:]))
    if alive():
        stop_app(signal.SIGKILL)
    sys.exit(1)


def contact_sheet():
    """Every screen of the run on one image, contact-sheet.png, each under its
    name: a whole scenario can be looked over at a glance (CI keeps it with
    the screenshots). Not a screen: tools/visual_check.py only reads the
    names of the references."""
    shots = sorted(p for p in glob.glob(os.path.join(OUT, "*.png")) if not p.endswith("contact-sheet.png"))
    if not shots:
        return
    subprocess.run(IM + ["montage", "-label", "%t", "-background", "#1f1f1f", "-fill", "white",
                         "-tile", "4x", "-geometry", "320x180+6+6"] + shots + [os.path.join(OUT, "contact-sheet.png")],
                   env=env, capture_output=True)


def finish():
    stop_app(signal.SIGTERM)
    try:
        proc.wait(5)
    except subprocess.TimeoutExpired:
        pass
    stop_app(signal.SIGKILL)   # whatever outlived the first signal
    contact_sheet()
    print("desktop smoke test passed:", OUT)
    sys.exit(0)


# The window, then its first frame drawn (not all black).
for _ in range(60):
    if subprocess.run(["xdotool", "search", "--name", "PlayShelf"], env=env, capture_output=True).returncode == 0:
        break
    if not alive():
        fail("app exited during start-up")
    time.sleep(0.5)
else:
    fail("no window after 30 s")
probe = os.path.join(OUT, "_first_frame.png")
for _ in range(40):
    subprocess.run(IM + ["import", "-window", "root", probe], env=env)
    mean = subprocess.run(IM + ["convert", probe, "-format", "%[fx:mean]", "info:"], capture_output=True, text=True).stdout
    if mean and float(mean) > 0.05:
        break
    if not alive():
        fail("app exited during start-up")
    time.sleep(0.5)
else:
    fail("the window stayed black for 20 s")
os.remove(probe)

# What is drawn first is the loading screen: wait for the screen after it
# (or, holding it, for its last step).
started = "start-up: held on the loading screen" if LOADING else "start-up: first screen ready"
for _ in range(60):
    if logged(started):
        break
    if not alive():
        fail("app exited during start-up")
    time.sleep(0.5)
else:
    fail("no first screen after the loading screen in 30 s")
time.sleep(2)
intro = intro_ms()
if intro is None:
    fail("no intro at start-up")

if LOADING:
    shot("01_loading")
    finish()

if JOURNAL:
    time.sleep(4)                # the demo's pictures come
    key("Down", 4)               # Preferences
    key("Right")                 # into Preferences: the language tile
    go_to("Level recorded", "Down", 60)
    shot("01_logs_section")
    key("Return")
    shot("02_level_picker")      # Debug and Verbose offered: developer mode is on
    key("Escape")
    go_to("Open the app's journal", "Up", 20)
    shot("03_logs_rotation")
    key("Return")
    if not logged("journal: "):
        time.sleep(2)
    if not logged("journal: ") or logged("journal: 0 of 0 lines"):
        fail("the journal screen shows no line")
    time.sleep(1)
    shot("04_journal_verbose")   # boreale-kit's screen: this start's lines, the newest at the bottom
    key("Right")                 # into the side panel
    go_to("Level shown", "Down", 15)
    key("Return")
    shot("05_journal_level_picker")
    key("Down", 2)
    key("Return")                # Info
    time.sleep(1)
    shot("06_journal_info")
    go_to("Module", "Down", 15)
    key("Return")
    shot("07_journal_module_picker")
    key("Escape")
    key("Escape")
    finish()

if NUP:
    time.sleep(5)                # the demo's pictures come
    key("Down", 2)               # the Catalogue
    key("Right", 2)              # into it: the pills
    key("Down")                  # the first game
    key("Right", 2)              # Frostline Tales: the demo's one game served as a NUP
    key("Return")
    time.sleep(3)
    shot("01_game_launcher_off")
    key("Return")                # its line: no launcher declared yet, so a notice says what to turn on
    time.sleep(1)
    shot("02_needs_launcher")
    key("Escape")                # back to the Catalogue
    key("Escape")                # the rail
    key("Down", 2)               # Preferences
    key("Right")
    go_to("I have a launcher for NUP packages", "Down", 60)
    shot("03_pref_launcher_row")
    key("Return")                # on
    time.sleep(1)
    shot("04_pref_launcher_on")
    key("Left", 3)               # back to the rail
    key("Up", 2)                 # the Catalogue
    key("Right", 2)
    key("Down")
    key("Right", 2)              # Frostline Tales again
    key("Return")
    time.sleep(3)
    shot("05_game_launcher_on")
    key("Return")                # "Base game": placed in Games
    time.sleep(1)
    key("Escape")                # back to the Catalogue
    key("Escape")                # the rail
    key("Down")                  # Downloads
    time.sleep(3)
    shot("06_downloads_running")
    games = os.path.join(run_dir, "playshelf_data", "sd", "Games")
    for _ in range(60):
        done = [f for f in os.listdir(games)] if os.path.isdir(games) else []
        if any(f.endswith(".nup") for f in done):
            break
        time.sleep(1)
    time.sleep(2)
    shot("07_downloads_done")
    placed = sorted(os.listdir(games)) if os.path.isdir(games) else []
    print("Games:", placed)
    if not any(f.startswith("Frostline Tales [") and f.endswith("][v0].nup") for f in placed):
        fail("the NUP was not placed in Games: " + repr(placed))
    if any(f.endswith(".part") for f in placed):
        fail("a .part file was left in Games: " + repr(placed))
    book = os.path.join(run_dir, "playshelf_data", "placed.json")
    if not os.path.exists(book) or "Frostline Tales" not in open(book).read():
        fail("placed.json does not list the placed game")
    key("Up")                    # Catalogue
    key("Right", 2)
    key("Down")
    key("Right", 2)
    key("Return")
    time.sleep(3)
    shot("08_game_placed")
    finish()

if ATLAS:
    time.sleep(6)                # the demo's Atlas files come (action/popular_flow.cpp), and the rows they change
    key("Down", 2)               # the Catalogue
    key("Right", 4)              # the Order pill
    key("Return")
    go_to("Best known", "Down")
    key("Return")
    time.sleep(2)
    key("Down")                  # the first game: the one the demo's Atlas gives the best score
    key("Return")
    time.sleep(3)
    shot("01_game_atlas")
    key("Down", 3)               # down the Overview, to its series row
    time.sleep(1)
    shot("02_game_series")
    key("Up", 3)
    key("r", 3)                  # R three times: Updates, Add-ons, Details
    time.sleep(1)
    key("Down", 4)
    time.sleep(1)
    shot("03_game_details")
    key("Down", 5)               # into its rows
    time.sleep(1)
    shot("04_game_details_more")
    key("Down", 14)
    time.sleep(1)
    shot("05_game_details_end")
    # The game players rate best (IGDB), with the reviews of Steam: its tiles of reviews, its size bar.
    key("Escape")                # back to the Catalogue
    key("Up")                    # the pills above the games: the Order pill, where the focus was left
    key("Return")
    go_to("Best rated by players", "Down")
    key("Return")
    time.sleep(2)
    key("Down")                  # the first game
    key("Return")
    time.sleep(3)
    shot("06_game_reviews")
    key("r", 2)                  # R twice: Add-ons, then Details
    time.sleep(1)
    key("Down", 5)
    time.sleep(1)
    shot("07_game_reviews_details")
    key("Down", 5)
    time.sleep(1)
    shot("08_game_reviews_more")
    finish()

ready = [l for l in log_lines() if "start-up: first screen ready after" in l]
m = re.search(r"after (\d+) ms", ready[0]) if ready else None
if not m or int(m.group(1)) < intro:
    fail("the first screen came before the end of the intro: " + (ready[0].strip() if ready else "no line"))

# The demo's pictures come one after the other (action/library_icons.cpp),
# Home's first: a moment for them, so the Library's icons are there for its
# screenshot.
time.sleep(4)

# The tabs, down the rail: Home, Library, Catalogue, Downloads | Preferences, About.
shot("00_home")
key("Down")
shot("01_library")
key("Right")                 # into the Library: the pill that switches games and homebrew
key("Return")
key("Down")                  # Homebrew
key("Return")
time.sleep(2)
shot("01_library_homebrew")
key("Escape")                # back to the rail
key("Down")
shot("12_catalogue")
key("Right")                 # into the Catalogue: the server pill
key("Right")                 # the pill that switches games and homebrew
key("Return")
key("Down")                  # Homebrew
key("Return")
time.sleep(2)
shot("12_catalogue_homebrew")
key("Escape")                # back to the rail
key("Down")
shot("11_downloads")
key("Down")
shot("02_preferences")
key("Right")                 # into Preferences: the language tile
key("Return")
shot("03_language_picker")
key("Escape")
go_to("Theme", "Right")
key("Return")
shot("04_theme_picker")
key("Up")                    # Light (the focus starts on the theme chosen, Dark)
key("Return")
shot("05_light_theme")
key("Return")                # the picker again, on Light: back to Dark
key("Down")
key("Return")
key("Left", 3)
key("Left")                  # back to the rail
# Preferences › Boréale agent: installed and running, a newer one carried.
key("Right")
go_to("Boréale agent", "Down")
key("Return")
time.sleep(1)
shot("15_agent")
# Check GitHub: the latest release (simulated) is newer than the carried copy and the card's.
go_to("Check for a newer agent", "Down")
key("Return")
time.sleep(1)
shot("15_agent_release")
key("Return")                # Cancel, which has the focus, on the offer
pause(1)
key("Escape")
# Preferences › Home Assistant link: the broker's settings (link.conf), a made-up broker.
go_to("Home Assistant link", "Down")
key("Return")
time.sleep(1)
shot("16_link_conf")
key("Escape")
# Preferences › Time server: the region, then the server (boreale-kit's picker); the agent's agent.conf follows.
go_to("Time server", "Up")
shot("16a_ntp_row")
key("Return")
time.sleep(1)
shot("16b_ntp_region")
key("Return")                # the region of the current server
time.sleep(1)
shot("16c_ntp_server")
key("Down")
key("Return")
time.sleep(2)
shot("16d_ntp_set")
agent_conf = os.path.join(run_dir, "playshelf_data", "sd", "config", "boreale", "agent.conf")
if "ntp_server=" not in (open(agent_conf).read() if os.path.exists(agent_conf) else ""):
    fail("picking a time server does not write the agent's copy")
key("Left")                  # back to the rail, on Preferences
key("Down")                  # About
shot("06_about")
# The quick settings (−): the language, the theme, the text size.
key("minus")
shot("07_quick_settings")
key("Escape")
# Seven presses of Y on About's header (boreale-kit's card, the first thing
# the focus reaches) turn the developer mode on.
key("Right")
key("y", 7)
if not logged("developer mode: on"):
    fail("seven presses of Y on the header did not turn the developer mode on")
shot("08_dev_enabled")
go_to("Help & diagnostics", "Down", 40)
key("Return")
# The seven presses' toasts gone (each on its own timer: one still fading
# out or not depended on a few milliseconds), the screen alone.
pause(6)
shot("09_help")
key("Escape")
go_to("Developer", "Down", 10)
key("Return")
time.sleep(1)
shot("09_developer")
go_to("Show the diagnostic report", "Down", 40)
key("Return")
time.sleep(1)
shot("10_dev_report")
if not logged("main screen opened"):
    fail("the main screen was never opened")
# The bell's list (Y on About), the other homebrew's section at its end.
key("Escape")
key("Escape")
key("Left")
key("y")
time.sleep(1)
if not logged("1 other homebrews"):
    fail("the bell's list does not read the other homebrew's notices")
key("Down", 20)
time.sleep(1)
shot("13_notices_others")
key("Escape")
# About › Boréale homebrews: PlayShelf, then the made-up Lantern.
key("Right")
go_to("Boréale homebrews")
key("Return")
time.sleep(1)
shot("14_boreale")
key("Escape")
# The Catalogue's first game's page (the Catalogue's tiles say nothing of their
# focus to the log, so by position: the rail's Catalogue, into its pills, back to
# the games, down to the first tile). Last, after every screen the references compare.
key("Left")                  # back to the rail, on About
key("Up", 3)                 # Preferences, Downloads, Catalogue
key("Right")                 # the server pill
key("Right")                 # the pill that switches games and homebrew: it was left on Homebrew
key("Return")
go_to("Games", "Up")
key("Return")
time.sleep(2)
key("Down")                  # the first game
key("Return")
time.sleep(2)
shot("15_game_sheet")
key("r", 2)                  # R twice: Updates, then Details
time.sleep(1)
shot("16_game_details")
key("Down", 14)              # into its rows, down the page
time.sleep(1)
shot("17_game_details_end")
# A on a fact browses the Catalogue by it: its page again, its publisher.
key("Escape")
time.sleep(1)
key("Return")
time.sleep(2)
key("r", 2)
time.sleep(1)
key("Down")
key("Return")
time.sleep(3)
shot("18_game_browse")
key("Escape")
# What the other Boréale homebrews read of PlayShelf: its registry entry and
# its bell (boreale-link), written once the main screen opened.
sd = os.path.join(run_dir, "playshelf_data", "sd", "config", "boreale")
app_conf = os.path.join(sd, "apps", "playshelf.conf")
bell_file = os.path.join(sd, "notices", "playshelf.json")
if not os.path.exists(app_conf) or "name=PlayShelf\n" not in open(app_conf).read():
    fail("PlayShelf is not in the Boréale homebrews' registry: " + app_conf)
try:
    bell = json.load(open(bell_file))
except (OSError, ValueError) as e:
    fail(f"PlayShelf's shared bell was not written: {e}")
if bell.get("schema") != 1 or bell.get("module") != "playshelf" or not isinstance(bell.get("notices"), list):
    fail(f"PlayShelf's shared bell: {bell}")
# The installed games' names and icons, kept for the other Boréale homebrews
# (boreale-link's bl_cache) once the Library read them: the demo's games
# (a build without the demo has none).
if os.path.isdir(os.path.join(run_dir, "playshelf_data", "sim_console", "control")):
    names_file = os.path.join(sd, "cache", "names.txt")
    names = open(names_file).read() if os.path.exists(names_file) else ""
    if not names.startswith("schema=1\n") or "=" not in names[len("schema=1\n"):]:
        fail("the installed games' names were not shared: " + names_file)
    if not os.listdir(os.path.join(sd, "cache", "icons")):
        fail("the installed games' icons were not shared")
finish()

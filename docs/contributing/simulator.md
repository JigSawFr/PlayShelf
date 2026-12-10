# The desktop simulator

Part of the [contributor's guide](../../CONTRIBUTING.md).

`make desktop` runs the real Aurore UI against `library/boreale-kit/source/sim/`, a simulated console. Environment knobs (a flag is on with any value but empty, `0`, `false`, `off` or `no`; a number out of range is brought within it):

| Variable | Simulates |
|---|---|
| `PLAYSHELF_SIM_APPLET=1` | Applet (album) mode |
| `PLAYSHELF_SIM_FROM_FORWARDER=1` | Started from a forwarder's HOME menu icon (the kit reads it; PlayShelf does not use it) |
| `PLAYSHELF_SIM_BACKGROUND=1` | PlayShelf out of focus |
| `PLAYSHELF_SIM_BATTERY=1` | The console in hand, off its dock (unset: the simulator draws the effects as on the dock, whatever `PLAYSHELF_SIM_DOCKED` says): *Visual effects › Automatic*, the default, leaves out the glow and every movement of the look (`ui/effects`, `ui/motion`) |
| `PLAYSHELF_SIM_BLANK=1` | Atmosphère blanking the serial number |
| `PLAYSHELF_SIM_BOOT_CHOICE=a` | The answer of the start-up screen that offers the previous build after a start that did not finish (`a`: A, else B) |
| `PLAYSHELF_SIM_CADRAN_NOGLOW=1` | Not the console: none of the glow the look draws behind its screens and its tiles (Aurore's Cadran, `library/aurore/library/lib/cadran/`), as with *Developer › Background glow* off, to weigh what it costs |
| `PLAYSHELF_SIM_CUT_TEXT=1` | Not the console: once a second, every label the screen on top cuts short ("…") goes to `cut_text.txt` in the working directory with the screen's name (`library › dialog`, `… › picker` for one opened over it), once each |
| `PLAYSHELF_SIM_DEV_BUILDS=<folder>` | What the GitHub API returns for *Install another build*: `releases.json` (the releases tab), `latest.json` (the latest release, for *Update in place*), `artifacts.json`, `pulls.json`; `runs.json`, and for *Find a build* `pull_<n>.json`, `commit.json`, `run_artifacts.json`; `https://<local path>` download URLs are copied from disk (`offline` for no network); `PLAYSHELF_SIM_DEV_BUILDS_DELAY=<ms>` slows each answer |
| `PLAYSHELF_SIM_DOCKED=1` | The console on its dock: *Text size › Automatic* draws the larger text |
| `PLAYSHELF_SIM_EMUMMC=1` | Running on emuMMC |
| `PLAYSHELF_SIM_FOCUS_LOG=1` | Not the console: each line or button that takes the focus logs its words (`focus: Preferences`), so `tools/desktop_smoke.py` reaches a line by its words (`go_to()`), not by counting presses |
| `PLAYSHELF_SIM_FW=20.5.0` | Another firmware (default 23.0.1) |
| `PLAYSHELF_SIM_FREE_MB=0` | The simulated console's free space for an install, in MiB (default 32768). Its installs go to `playshelf_data/sim_console/` (`source/sim/sim_install.cpp`), with the host tests' keys: it installs the packages `tests/install/packages.hpp` builds, not a console's |
| `PLAYSHELF_SIM_GITHUB_LOGIN=ok` | The GitHub device flow of *GitHub account*: `ok` approves at once, `denied` refuses, `offline` fails |
| `PLAYSHELF_SIM_HBLOADER=1` | A homebrew loader that can hand an update over to a store |
| `PLAYSHELF_SIM_HOLD_LOADING=1` | Not the console: the start-up stops on the loading screen, at its last step (the `loading` smoke scenario's screenshot) |
| `PLAYSHELF_SIM_LATEST=1.1.0:24.0.0` | The latest release and the newest firmware it supports, for the update check (`offline` for no network) |
| `PLAYSHELF_SIM_LATEST_OF=owner/name=1.2.0;…` | Not the console: the newest release of other Boréale homebrews, by their repository, for the update check made for all (`config/boreale/updates.conf`) |
| `PLAYSHELF_SIM_NOW=<POSIX seconds>` | A frozen console time (with `TZ=` for its time zone) |
| `PLAYSHELF_SIM_NO_CFW=1` | No Atmosphère |
| `PLAYSHELF_SIM_MODULES=agent:running` | Sysmodules running at start (`name:running`, comma-separated; `agent`, or a program id in hex): a module starts only when its `exefs.nsp` is on the simulated SD card (boreale-kit's `sim_sysmodule.c`) |
| `PLAYSHELF_SIM_AGENT_RELEASE=1.2.0` | boreale-link's latest agent release, as *Boréale agent › Check for a newer agent* sees it: a version number (a release of that version, with the exefs's SHA-256 in its manifest), `none` (no release published) or `offline` |
| `PLAYSHELF_SIM_BUNDLED=<folder>` | The folder holding the sysmodules PlayShelf carries (`agent/exefs.nsp` and `version.txt`), in place of the romfs's: the *Boréale agent* screen then offers an update; the desktop smoke makes one |
| `PLAYSHELF_SIM_NO_GAME=1` | No game open (applet mode with nothing behind it) |
| `PLAYSHELF_SIM_NO_SHIPPED_ATLAS=1` | The Atlas files shipped with PlayShelf (`popular.json`, `games.json`) are not read, so the demo's (older: made the demo's day) are the ones kept; the desktop smoke test's `atlas` scenario sets it |
| `PLAYSHELF_SIM_NO_ATLAS=1` | Nothing fetched from Atlas (`popular_flow`): Home shows the files at hand (the demo's, written by `tools/web_demo.cpp`), not the ones of the day; the desktop smoke test sets it |
| `PLAYSHELF_SIM_NO_DEMO=1` | A first start without the demo (below): no library server, no game on the console, a console as new (its services' answers stay the demo's) |
| `PLAYSHELF_SIM_NO_PLAY=1` | No play time on the console (`sim/sim_play.cpp`; unset, each game's play time, starts and last play are made up from its title id) |
| `PLAYSHELF_SIM_PASTE=https://gist.github.com/u/ab12` | What GitHub answers to *Send a report…* (`offline` for no network) |
| `PLAYSHELF_SIM_REGION=2` | The console region |
| `PLAYSHELF_SIM_SIGNED=1` | The packages signed with the host tests' key (the demo server's, `tools/web_demo.cpp`) taken as signed by Nintendo: installed without the question an unsigned content asks. Set by the demo unless set (`0`: each install asks) |
| `PLAYSHELF_SIM_SPEED=96` | How fast the demo library server answers, in KB/s (96 unless set; `0`: at once), so a download is seen going (`source/sim/sim_demo_http.cpp`) |
| `PLAYSHELF_SIM_STATS=<file>` | Not the console: one line per frame (frame time with the FPS limiter off, nanovg's draw calls and triangles). On the console (and the desktop), *About › Developer › Frame statistics* writes one line per second to `logs/frame_stats.txt` instead: the mode (docked, handheld), the UI thread's own time per frame and the late frames (`library/boreale-kit/source/action/frame_stats_flow.cpp`), with the frames drawn and skipped |
| `PLAYSHELF_SIM_STILL_FOCUS=1` | Not the console: the focus highlight without its moving glow, the loading screen's ring still, every movement of the look drawn at its end (`effects::motion()`: no entrance, no pulse, no slide), and the footer's hints never greyed while a screen or a dialog opens or closes (Aurore patch `0014`), for screenshots that compare |
| `PLAYSHELF_SIM_STORE=1.1.0` | The version of PlayShelf the Homebrew App Store's catalogue has (`none`: not listed, `offline` for no network): with its record on the simulated SD card (`playshelf_data/sd/switch/appstore/.get/packages/PlayShelf/manifest.install`), an update through a store first checks the catalogue has the new version |
| `PLAYSHELF_SIM_NO_FESTIVE=1` | Not the console: no Christmas decor (the kit draws a garland and firs from 1 to 28 December), so screenshots that compare do not change with the date |
| `PLAYSHELF_SIM_VERSION=1.0.0:1a2b3c4` | Not the console: the version and commit the header's badge shows (`1.0.0:` for a release), not the build's own, for screenshots that compare |
| `PLAYSHELF_SIM_RELEASE_PR=653` | Not the console: with `PLAYSHELF_SIM_VERSION`, a build of release pull request #653 (the header's `RC #653` and the "release candidate" part of Developer's build line) |

The simulated console's games each take 1 to 16 GB (made up from their title id, `sim/sim_games.cpp`) on an SD card of 128 GB with 9.6 GB free: under a tenth, so the notification bell says the card is nearly full.

## The demo

`make desktop` first makes the web simulator's demo ([web/README.md](../../web/README.md#the-demo-library-server)) in `build-desktop/demo/` (about a minute: the pictures are drawn in Chromium, so it needs Playwright for Python and Pillow; `CHROMIUM=…` (or `PLAYWRIGHT_CHROMIUM=…`) for another Chromium, which is also looked for in the system's `chromium`, `chromium-browser` or `google-chrome` when Playwright's own is not installed (`tools/chromium_path.py`); `ART_PYTHON=…` for another Python), and PlayShelf reads it from there at each start (`source/sim/sim_demo.hpp`): 28 made-up games, a library server of 24 of them at `https://demo.playshelf.example`, and the answers of the services that tell about games (Atlas, Nlib API, a title database) about them, given in place of the network's (`util/http`'s stand-in). Every other address goes to the network as before.

On a first start (no `servers.json` yet) PlayShelf adds the demo server, sys-patch on the simulated SD card, six of its games on the console, played, three on its wishlist, and fetches the title database: Home has every row, a game's page its pictures, the Catalogue the server's games, which install (`PLAYSHELF_SIM_SIGNED`). One game, *Frostline Tales* (`"nup": true` in `tools/web_demo_games.json`), is served as a NUP package: with *Preferences › Downloads › I have a launcher for NUP packages* on, the Catalogue downloads it to `/Games/` on the simulated SD card (`./playshelf_data/sd/Games/`) instead of installing it, as `tools/desktop_smoke.py <dir> nup` shows. `PLAYSHELF_SIM_NO_DEMO=1` starts as a new console instead; `make desktop DESKTOP_DEMO=` builds without the demo, the services then fetched from the network.

Run it on a desktop with a D-Bus session (`dbus-run-session -- build-desktop/playshelf`); its data folder is `playshelf_data/` in the working directory, the simulated SD card `playshelf_data/sd/`.

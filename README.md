<div align="center">

<img src=".github/readme/banner.png" alt="PlayShelf" width="100%">

### PlayShelf — Your game library, on the console

**Nintendo&nbsp;Switch · game&nbsp;library · backups · homebrew**

[![build](https://github.com/boreale-labs/PlayShelf/actions/workflows/build.yml/badge.svg)](https://github.com/boreale-labs/PlayShelf/actions/workflows/build.yml)
[![status: coming soon](https://img.shields.io/badge/status-coming%20soon-orange)](ROADMAP.md)
[![license: GPLv3](https://img.shields.io/badge/license-GPLv3-blue.svg)](LICENSE)

[**Try&nbsp;it&nbsp;in&nbsp;your&nbsp;browser**](https://shelf.boreale.dev/simulator/?utm_source=github&utm_medium=readme) ·
[**Documentation**](https://shelf.boreale.dev/?utm_source=github&utm_medium=readme) ·
[**Roadmap**](ROADMAP.md)

<img src="images/screenshots/catalogue.png" alt="The Catalogue" width="100%">

</div>

---

PlayShelf is a Nintendo Switch homebrew that browses a library server you run yourself, that speaks [Lantern](https://lantern.boreale.dev), and installs **your own backups and homebrew** from it, each package checked against the SHA-256 the server announced. It also installs the server's cheats, keeps copies of your saves on it and asks it for a game. A server of another kind (AeroFoil, Ownfoil, a JSON index) needs a [bridge](https://github.com/boreale-labs/lantern-bridge).

It is built on the same technical base and the same *Cadran* look as [PlayGuard](https://github.com/boreale-labs/PlayGuard).

> [!WARNING]
> **Coming soon.** Nothing is released yet: the catalogue, the downloads and the title database work in the [web simulator](https://shelf.boreale.dev/simulator/?utm_source=github&utm_medium=readme), and are still to be checked on a console. **Requires custom firmware (Atmosphère)**; **use at your own risk**.

> [!IMPORTANT]
> PlayShelf installs content you own. It does not support, and will not support, encrypted Tinfoil indexes, Tinfoil's authentication headers or any service that distributes games without the rights to do so.

## ✨ Features

- 📚 **Catalogue** — your server's games, with search, covers and every game's page; a server found on your network or added by hand, then paired once.
- ⬇️ **Downloads that keep going** — queued, paused and resumed, NSP, NSZ, XCI and XCZ, checked as they install.
- 🔒 **Secure by default** — HTTPS everywhere, a certificate trusted only after you compare its key, nothing stored in the clear, no identifier of the console sent.
- 🏠 **Home** — where the console and its games stand: updates and add-ons to get, what was played lately, suggestions, the room left on the SD card.
- 📦 **NUP packages** — for a Switch 2 launcher: downloaded to `/Games/` on the SD card (in parts on FAT32, checked, resumed where it stopped), never installed.
- 🧩 **More from a Lantern server** — cheats, copies of your saves, a request for a game.
- 🗂️ **Names and icons offline** — a title database on the SD card, each pack checked.
- 🔔 **Updates itself** — and tells you what is to do.
- 🌍 **Everywhere** — every console language, the Cadran look, light and dark themes.

→ Everything else: the [documentation](https://shelf.boreale.dev/?utm_source=github&utm_medium=readme).

<details>
<summary><b>📸 Screenshots</b></summary>
<br>

<p align="center">
  <img src="images/screenshots/catalogue.png" alt="Catalogue" width="49%">
  <img src="images/screenshots/downloads.png" alt="Downloads" width="49%">
  <br><sub><b>Catalogue</b> · <b>Downloads</b></sub>
</p>

<p align="center">
  <img src="images/screenshots/library.png" alt="Library" width="49%">
  <img src="images/screenshots/game_sheet.png" alt="A game's page" width="49%">
  <br><sub><b>Library</b> · <b>A game's page</b></sub>
</p>

<p align="center">
  <img src="images/screenshots/preferences.png" alt="Preferences" width="49%">
  <br><sub><b>Preferences</b></sub>
</p>

</details>

## 🎮 Try it first

The real app, against a simulated console and a demo server of made-up games, in your browser:

[Open the simulator](https://shelf.boreale.dev/simulator/?utm_source=github&utm_medium=readme)

## 📦 Install

**Coming soon.** There is nothing to install yet; the first release will come as `playshelf.zip` for the root of the SD card. Watch the repository's [releases](https://github.com/boreale-labs/PlayShelf/releases) to know when it is out. To build it yourself: [CONTRIBUTING.md](CONTRIBUTING.md).

## 📖 Documentation

**[shelf.boreale.dev](https://shelf.boreale.dev/?utm_source=github&utm_medium=readme)**, in the console's 15 languages:

- 🚀 [Getting started](https://shelf.boreale.dev/docs/getting-started/?utm_source=github&utm_medium=readme)
- 🖧 [Library servers](https://shelf.boreale.dev/docs/servers/?utm_source=github&utm_medium=readme)
- 🛠️ [Troubleshooting](https://shelf.boreale.dev/docs/troubleshooting/?utm_source=github&utm_medium=readme)

The Markdown sources live in [`docs/`](docs/), with the reference pages: [`config.json`](docs/config.md) · [themes](docs/themes.md) · [Home Assistant](docs/home-assistant.md).

## 🤝 Contributing

[CONTRIBUTING.md](CONTRIBUTING.md) · [Roadmap](ROADMAP.md) · [Changelog](CHANGELOG.md) · [Code of conduct](CODE_OF_CONDUCT.md) · [Security](SECURITY.md)

AI coding assistants help with development; every change is reviewed and unit-tested, and checked on a real console when it touches the console.

## 🧭 How it's made

[![Human-led, AI-assisted](https://raw.githubusercontent.com/boreale-labs/boreale/main/branding/badge-ai.svg)](https://boreale.dev/how/?utm_source=github&utm_medium=readme)

PlayShelf is built by [JigSawFr](https://github.com/JigSawFr), a full-stack
engineer who has shipped production software for years, with AI coding
assistants as part of the toolbox.

- **I decide**: architecture, scope, what ships and what doesn't.
- **AI helps write**: first drafts of code and tests, docs, and the translations.
- **I review everything**: every change is read, tested (on a real console when it touches
  the console) and signed before it reaches `main`.

Nothing in the app calls an AI service. More on [boreale.dev](https://boreale.dev/how/?utm_source=github&utm_medium=readme).

## 📜 License and credits

**GPLv3**, see [`LICENSE`](LICENSE). Maintained by [JigSawFr](https://github.com/JigSawFr), part of [Boréale](https://boreale.dev/?utm_source=github&utm_medium=readme) with [PlayGuard](https://github.com/boreale-labs/PlayGuard) and [Aurore](https://github.com/boreale-labs/Aurore).

<sub>PlayShelf is not affiliated with or endorsed by Nintendo. Nintendo Switch is a trademark of Nintendo.</sub>

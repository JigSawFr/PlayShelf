# Downloads

A game's page in the *Catalogue* adds its packages to the **Downloads**: its base game, its updates and its add-ons, each a package. They are installed one after the other. Each package is installed as it arrives, read from the server by signed ranges (the Lantern client's `Range` requests): nothing is written to the SD card first, so it takes no room beyond its install. A package fetched ahead (see below) is read from its file on the SD card, which the client checked against the server's size and SHA-256 as it was written, and which is deleted once the package is installed.

## The queue

Each game shows its packages, with their progress, their speed and the time left; the sidebar's **Downloads** shows how many are left and where they are, from any tab.

- Ⓐ on a game or a package: **Pause** or **Resume** it, **Try again**, or **Remove** it (what it installed so far is deleted).
- The queue's own actions: **Pause all**, **Resume all**, **Clear installed**.
- A package already on the console is not installed again.

The queue is kept on the SD card (`sd:/config/playshelf/queue.json`). A download cut short (PlayShelf closed, the console turned off) is paused at the next start, and its install goes on from where it stopped once resumed.

## When a download stops

A connection lost or a server that cannot answer for now: PlayShelf tries again by itself three times, from where it stopped, then the package says why it failed and what to do:

| Says | What to do |
|---|---|
| connection lost, server unavailable | **Try again** once the server is back. A server with two addresses: **Use the server's other address**. |
| access refused | The user name or the password: **Edit the server**. |
| no longer on the server | The package was renamed or moved: **Look for it in the catalogue** finds it again. |
| server key not trusted | The server shows another key: forget the old one in its profile, then trust it again. See [Certificates](servers.md#certificates). |
| not enough free space | Free some space on the SD card, then **Try again**. |
| damaged package | A content of the package is not what it should be: the file on the server may be damaged. |

A content that is not signed by Nintendo stops its package: it may have been changed or damaged. **Install anyway** goes on, at your own risk.

## NUP packages

A server can offer a game as a **NUP** package, the format the Switch 2 launchers read. PlayShelf never installs one: it **downloads it to the `/Games/` folder of the SD card**, and the launcher you installed (N Launcher, NX2 BreRun…) runs it.

- Turn on **I have a launcher for NUP packages** in *Preferences › Downloads*. Until then a NUP is listed in the Catalogue as *Needs a launcher* and nothing is downloaded. A game the server offers both as a NUP and as an installable package is listed once, as the installable one.
- The file is written as `/Games/<game> [<id>][v<version>].nup.part`, then renamed once its SHA-256 matched the server's: an interrupted download leaves nothing a launcher takes for a complete game, and goes on from where it stopped.
- A FAT32 card holds no file of 4 GiB or more: with **Split large NUP packages in parts** on (the default), a larger package is written in parts `….nup.001`, `….nup.002`… that the launchers read together. The console does not tell the card's file system: turn it off for an exFAT card to get one file.
- A newer version of the same game replaces the older files only once it is complete and checked. **Remove from Games** (on the game's page) deletes the files, never the launcher's saves.
- The list of what was placed is `sd:/config/playshelf/placed.json`. Nothing is installed: the game is not in the console's own list.

## Settings

Under the queue, and in [`config.json`](config.md):

- **Stay awake while downloading**: the console does not go to sleep by itself while downloads run (on by default).
- **Share homebrew with the network** (off by default): see [Servers › Homebrew](servers.md#homebrew).
- **Connections per download**, 1 to 8 (4 by default): how many requests *Install from a URL* (*About › Developer*) makes at once, each for a 4 MB piece of the package. A library server's packages are fetched by one connection, resumed where it stopped.
- **Fetch ahead**: while a package installs, the next one or two are fetched to the SD card, when it has room for them and their install; their install then starts from the file. Each takes its size twice on the SD card until it is installed (off by default).
- **I have a launcher for NUP packages** (off by default) and **Split large NUP packages in parts** (on by default): see *NUP packages* below.

## Before the first install

Games installed this way need sys-patch or sigpatches to start. When PlayShelf finds neither on the console, it says so before installing and asks whether to go on.

Back to the [README](../README.md).

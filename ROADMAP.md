# Roadmap

Where PlayShelf is going. Nothing here is a promise or a date: it is a list to
pick from. To propose something, open an
[issue](https://github.com/boreale-labs/PlayShelf/issues/new); to take something
on, say so in an issue first.

The goal: browse a library server you run yourself and install your own
backups and homebrew from it, on the console, with every package checked
against the SHA-256 the server announced. What a server offers is in
[docs/servers.md](docs/servers.md).

## Where it stands

PlayShelf is **coming soon**: there is no release to install yet. The same
three steps are on the [website](https://shelf.boreale.dev/?utm_source=github&utm_medium=readme)
(keep them in step with `ROADMAP` in `tools/build_site.py`).

- **Done**: the catalogue, the downloads and the title database, working in the
  [web simulator](https://shelf.boreale.dev/simulator/?utm_source=github&utm_medium=readme).
- **In progress**: checking them on a real console.
- **Next**: a first release you can install.

## Ongoing

- **Translations by native speakers** of the 15 catalogues (see
  [Translating PlayShelf](docs/contributing/translating.md)).
- **New firmware**: each new firmware needs a check on a console.

## Not planned

| | Why |
|---|---|
| Encrypted Tinfoil indexes, Tinfoil's authentication headers | PlayShelf installs content you own, from a server you run |
| Any service that distributes games without the rights to do so | Same reason |
| Turning TLS verification off | Nothing is read or changed on the way; a server with a certificate of its own is trusted once, after you compare its key |
| Sending a hardware identifier of the console to a server | PlayShelf sends none |
| Nintendo Switch 2 | There is no Atmosphère for it |

# Pull requests and releases

Part of the [contributor's guide](../../CONTRIBUTING.md).

Releases are automated with [release-please](https://github.com/googleapis/release-please), which reads [conventional commits](https://www.conventionalcommits.org/):

- Give each pull request a conventional title with a scope, the part of the app it changes (`feat(library): …`, `fix(install): …`, `docs(build): …`, `feat(remote)!: …` for a breaking change); CI checks it.
- **Squash-merge** pull requests, so each one lands as a single commit carrying that title.
- release-please keeps a `chore(main): release X.Y.Z` pull request open; merging it tags the release, and `release-please.yml` calls the build (`build.yml`, granted every permission its jobs ask for) on that tag: it checks the tag is the version of `CMakeLists.txt`, then attaches `playshelf.nro`, `playshelf.zip`, `compat.json`, `compat-1.json` (the same file under its schema, which the app fetches first: `compat.json` stays at schema 1 for the builds that read only it) and `SHA256SUMS.txt` to the release with a build provenance attestation (`gh attestation verify playshelf.nro -R boreale-labs/PlayShelf`). Before 1.0.0, a feature bumps the minor version.
- A release's short summary, `.github/release-notes/<version>.md`, is shown in the app next to the changelog.
- release-please runs with a token of a GitHub App (variable `RELEASE_APP_CLIENT_ID`, or `RELEASE_APP_ID`; secret `RELEASE_APP_PRIVATE_KEY`; permissions Contents, Pull requests and Issues: write), not `GITHUB_TOKEN`, so its pushes run the required checks and it can create the tag. Without the app, nothing is released.
- Once a release and its files are out, boreale.dev is told (secret `BOREALE_DISPATCH_TOKEN`, allowed to send `repository_dispatch` to boreale-labs/boreale), so its menus show the new version; without it, boreale.dev catches up at its daily build.

## Development builds

Nothing is published for them. The developer tools install the `playshelf-<version>-<ref>-<commit>-nro` artifact of a build run: main's last commits and the newest run of each open pull request from a branch of this repository (forks are left out, their code not reviewed yet). GitHub hands artifacts to signed-in users only, hence the GitHub sign-in (device flow; the GitHub App's client ID in `library/boreale-kit/source/util/github_auth.hpp`). Every build but a release one (`PLAYSHELF_RELEASE=1`) shows itself as a development build in the header: an amber tag with the version and the commit. The build of the release pull request itself (release-please's branch: `PLAYSHELF_RELEASE_PR=1`, `app::release_pr()` is its number) is not the release and says so: the badge's commit is preceded by `RC #<pull request>` (`app::badge_commit()`), and *About › Developer* ends its build line with "release candidate (pull request #N)".

## Reproducible zips

`make dist` gives every file in the zip the date `SOURCE_DATE_EPOCH` (default: the last commit's time) and adds the files in a fixed order without extra attributes, so the same commit and `.nro` give a byte-identical zip. The deko3d shaders are part of the build: Aurore compiles nanovg's GLSL with uam (devkitPro's `uam` package, in `switch-dev`) into `build/aurore/dksh/` and builds them into the library, so the `.nro` carries them and its RomFS has none; configure stops when uam is missing. uam gives the same bytes for the same GLSL from one run to the next, so two builds of the same commit with the same toolchain image give the same `.nro` and zip.

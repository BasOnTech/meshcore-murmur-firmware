# Versions, builds and publishing

`versions.properties` is the single source of the public version: `firmware` for all boards, a
`MAJOR.MINOR.PATCH` value: incompatible behaviour,
compatible features, then fixes. This does not change
the MeshCore wire protocol version.

Before a release, bump the affected component and run:

```sh
python tools/build/version.py --generate
python tools/build/version.py --check
```

The generated `src/core/Version.h` is committed and checked by PlatformIO. Firmware `status`
reports `version`, `build`, Git `revision` (with `-dirty` for local changes) and the image's `build_sha256`.

Murmur started its own numbering at 1.0.0; upstream MeshMesh ended at 0.33.0.

## Build numbers

The build number is the commit count (`git rev-list --count HEAD`, `version.py build()`): the same
locally and in CI, and it only goes up on `main`. `tools/build/pio_version.py` passes it as
`MESHMM_BUILD` to `App.cpp` (status) and `Ui.cpp` (the M9 boot screen and diagnostics);
other files and the host preview see 0. A shallow clone is refused, so CI checks out with
`fetch-depth: 0`. The site always publishes the latest build of `main`: `1.0.0 · build 274` is
1.0.0 plus five newer commits.

## Changelog

`tools/site/changelog.py` builds the changelog from the commit subjects: `feat`, `fix` and `perf`
(scopes `site`, `ci`, `tools`, `test`, `ui-preview` left out), from 1.0.0 on. A version holds the
commits up to the commit that set it in `versions.properties`; later commits are listed as newer
builds of the current version. So bump when a set of changes is done, and write commit summaries
for the people who install the firmware. `tools/site/changelog_edits.json` rewords or hides a
commit's line by short SHA without rewriting history. Run it without arguments for Markdown;
`pages.py` writes `changelog.json` for the site's "What's new" section and `firmware/changes.txt` for the same page on
the M9 ([update.md](update.md)).
A matching version never replaces a hash check. Package `manifest.json` includes the version and
revision; site generation rejects packages from different revisions.

## On every push

A push to `main` or manual `.github/workflows/pages.yml` run:

1. Checks versions, translations of the screens and the page (`tools/gen/web_i18n.cjs check`).
2. Builds and packages the three targets (`m9`, `heltec_v4`, `heltec_v4_r8`) and the ESP32 installer
   language markers.
3. Generates site screenshots in every language; failure now blocks publication.
4. Assembles the site, ZIP packages, installer manifests, `release.json`. Checks hashes,
   the complete board list and consistent revisions.
5. Deploys the complete artifact to GitHub Pages only after every required job succeeds and while
   the commit is still the head of `main`. Failure leaves the previously published site available.

A push that changes only the site skips steps 2 and 3: when every file changed since the revision of the last
successful run's packages is listed in `tools/site/site_only.py` (`site/`, `docs/`, Markdown files, the site
assembly and changelog tools), the site is assembled with those packages and screenshots, and `release.json`
keeps their revision. Any other file, a missing or expired artifact, or a manual run builds every board.

The site's `release.json` ties versions to the source revision and board image hashes. After
publishing, compare it with the pushed commit. Passing CI is
not hardware verification; record actual board results separately in `docs/verification.md`.

A push does not flash boards. Update through the site or USB; the M9 also offers and installs
a published version itself over Wi-Fi ([update.md](update.md)). It compares versions only: a push to `main` without a
bump in `versions.properties` is published on the site but not offered on the boards.
Documentation and `AGENTS.md` are edited before the commit. CI validates and publishes prepared
content; it does not invent hardware reports or update project instructions automatically.

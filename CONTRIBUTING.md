# Contributing

Every change goes to `main` through a pull request, which needs the `windows` (build)
and `conventional-title` checks to pass and is **squash-merged**: its title becomes the
commit on `main` and the changelog entry.

Titles follow [Conventional Commits](https://www.conventionalcommits.org/):
`<type>(<optional scope>): <summary in the imperative, lowercase, no period>`.

| Type | Use for | Release |
| --- | --- | --- |
| `feat` | something new for players | minor |
| `fix` | a bug fix | patch |
| `perf` | faster or lighter, same behaviour | patch |
| `revert` | reverting an earlier change | patch |
| `build` | CMake, the SDK version, packaging | patch |
| `docs`, `refactor`, `test`, `ci`, `chore` | everything else | none |

Before 1.0.0 a breaking change (`feat!:` with a `BREAKING CHANGE:` paragraph) bumps the
minor version.

Before it attests the zips, the release workflow stops, leaving the draft release
unpublished, when release-please released another commit than the one the run started
from (two pushes close together), and when `mei-windows-x64.zip`'s `plugin.toml` has
another `id`, `version` or `repository` than its folder, the tag and this repository:
Anvil's team's list could not list such a release. Releases are immutable (a repository
setting): once published, a release's assets and tag cannot change, so a broken release
is fixed by a new version. The Workshop item gets its content only from a release
([docs/workshop.md](docs/workshop.md)).

When you change `symbols.toml`, run the `-check` target with `EU4_EXE` set and commit
the new `symbols.lock` in the same pull request; CI fails on a stale lock.

**Game code and names.** This repository holds no code of eu4.exe and no names from its debug symbols.
`symbols.toml` verifies each address with `sha256` and `size`, not with the game's bytes; write `bytes` while you
work and run Anvil's `tools/symbols-to-digest.py` before you commit. Name the game's functions, classes and
fields by their address and what they do, unless eu4.exe itself shows the name (its RTTI or its own log and
assert texts). Our own symbol keys, addresses, offsets and signatures are fine. In Mei, `tools/gen-symbols.py`
writes the digests itself: change the generator, not `symbols.toml`.

## Symbols and the upstream pin

Regenerate the symbols after moving `upstream/` to another commit. The generator reads each
symbol's bytes from the game and writes only their digest (`sha256` and `size`), so the file
holds no code of eu4.exe:

```
python -I tools/gen-symbols.py "<EU4 Steam>/eu4.exe" upstream --build "<EU4 GOG 1.37.5.2>/eu4.exe" tools/gog-1.37.5.2.json --build "<EU4 GOG 1.37.5.0>/eu4.exe" tools/gog-1.37.5.0.json > symbols.toml
build/_deps/anvil_sdk-src/bin/anvil.exe check . --exe "<EU4 Steam>/eu4.exe"
build/_deps/anvil_sdk-src/bin/anvil.exe check . --exe "<EU4 GOG 1.37.5.2>/eu4.exe"
build/_deps/anvil_sdk-src/bin/anvil.exe check . --exe "<EU4 GOG 1.37.5.0>/eu4.exe"
```

For a new game build, `anvil port symbols.toml --from <old eu4.exe> --to <new eu4.exe> --build <id> --format json > tools/<id>.json`
gives the map. Add the symbols the report leaves by hand to its `symbols`, each with its address
or `null`, and add one more `--build "<new eu4.exe>" tools/<id>.json`, after the GOG one.
`check` needs an SDK whose Anvil knows the build.

`upstream/` is pinned to `d237415` (v0.1.16, 3.11.2026). It moves to the original's latest
release at each release of Mei, after a review of its changelog, not at each release of the
original.

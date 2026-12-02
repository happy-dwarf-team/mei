# Publishing to the Steam Workshop

For maintainers. The mod is the `workshop/` folder ([`workshop.toml`](../workshop.toml)):
`descriptor.mod`, `thumbnail.png`, `anvil/mei/` (the plugin folder of a release) and
`gfx/fonts/mei/` (the font atlases of a release, [fonts/README.md](../fonts/README.md)),
neither of the last two in Git. The descriptions are
[`workshop/description.md`](../workshop/description.md) (English),
`description.schinese.md` and `description.tchinese.md`, with the Chinese titles in
`workshop.toml`. The item is `remote_file_id` in `workshop/descriptor.mod`.

- Every pull request runs a dry run of
  [paradox-workshop-publish](https://github.com/happy-dwarf-team/paradox-workshop-publish)
  (`pdx-ws`) in `build.yml`. It needs no secrets.
- [`workshop-publish.yml`](../.github/workflows/workshop-publish.yml) runs when a
  release is published (the release workflow publishes it once its files are
  attached). After the maintainer approves the `steam-workshop` deployment, it
  downloads that release's `mei-windows-x64.zip` and `mei-fonts.zip`, checks their
  build attestations, unpacks them into `workshop/anvil/mei/` and
  `workshop/gfx/fonts/mei/` and publishes the mod through steamcmd, with the
  release notes as the change note.
- To update the English page between releases, run it by hand on `main` with the
  latest release: `gh workflow run workshop-publish.yml --ref main -f tag=vX.Y.Z`.
  The job does not run on another branch.
- Steam takes the Chinese titles and descriptions only from client mode
  (`pdx-ws publish --mode client` on a PC with Steam signed in as the item's
  owner); the workflow's steamcmd publish keeps them as they are. That is the one
  hand publish Mei needs (below).

## The item's content comes only from a release

Anvil's team's list approves a plugin folder only as it comes from an attested,
immutable release zip
([ADR 0016](https://github.com/happy-dwarf-team/anvil/blob/main/docs/adr/0016-team-reviewed-plugin-list.md)).
A Workshop item whose `anvil/mei/` differs from the release's has a hash on no
list, and every player who uses the list gets the prompt for it. So:

- The item's content (`anvil/mei/`, `gfx/fonts/mei/` and `descriptor.mod`)
  changes only through `workshop-publish.yml`: on a published release, or run by
  hand from `main`. Never publish content from a local build, not even for an
  urgent fix: that is a new patch release.
- A new item is created by `pdx-ws init` with placeholder content: the `workshop/`
  folder of Git, `descriptor.mod`, `thumbnail.png` and the descriptions, with no
  `anvil/` or `gfx/` folder. The first release puts the plugin and the fonts there
  through the workflow. Mei's item exists, so this is only for creating it again.
- Client mode is for texts only: the Chinese titles and descriptions.
- Releases are immutable: once published, a release's assets and tag cannot
  change, so the zips the workflow uploads are the ones the list approved. A
  release with a wrong asset is fixed by a new version, never by replacing it.

### Client mode for the Chinese texts

`workshop.toml` sets `client_content = false`, so `pdx-ws publish --mode client`
sends only the titles, descriptions, tags and preview, never the content, whatever
the local `workshop/` folder holds (a stale git-ignored `workshop/anvil/mei/` stays
on the PC). It needs pdx-ws 1.1.0 or newer; an older one refuses the key. From an
up-to-date `main`, on a PC with Steam signed in as the item's owner:

```powershell
git switch main
git pull --ff-only
pdx-ws plan
pdx-ws publish --mode client
```

Steam keeps the item's files, its *Updated* date and its change notes; only the
texts change.

## What publishing needs

- The repository variable `WORKSHOP_PUBLISH` set to `true`.
- The organization secrets `STEAM_USERNAME` and `STEAM_SESSION` with this
  repository selected (the
  [organization setup](https://github.com/happy-dwarf-team/paradox-workshop-publish/blob/main/docs/guide/setup.md#several-repositories-in-one-organization)).
- The `steam-workshop` environment with a required reviewer, allowing only the
  tags `v*` and the branch `main`.
- `RELEASE_PLEASE_TOKEN`, so the release workflow's publication starts the
  Workshop workflow; without it, a maintainer publishes the draft on GitHub.

# Mei 銘

**Chinese, Japanese and Korean text in Europa Universalis IV, without the old DLL patch.**
Mei does not translate the game. It lets the game show, wrap, search and type the text of a
translation mod.

Mei is an [Anvil](https://anvil.happydwarf.dev/) plugin, a port of
[EU4 Unicode Patch](https://github.com/YozoraTempest/EU4-Unicode-Patch) by VulonLok (MIT), so
that Chinese, Japanese and Korean players no longer choose between their text patch and Anvil
([anvil#104](https://github.com/happy-dwarf-team/anvil/issues/104)). Not affiliated with
Paradox Interactive.

## What you get

With the default settings:

- **Text shows.** A translation mod's text stays in UTF-8 instead of turning into `?`, and the
  escapes of EU4DLL translation packs are decoded.
- **Names show too.** Names in scripts and saves work the same way, so the rulers, capitals and
  provinces of a supplementary translation mod read as they should.
- **Dates and battles in your word order.** The top bar reads `1444年11月11日` or
  `1444년 11월 11일`, a month with a year reads `1447年4月`, and battles, sieges and occupations
  put the place first (`瓦尔纳战役`, `바르나 전투`), as with EU4DLL. The Korean Language Mod
  writes its battle titles in its own letters, so they keep the game's order.
- **Save names.** A save keeps the country's name and the name you type (`奥斯曼1444_11_11.eu4`,
  not `aaa1444_11_11.eu4`), and overwriting a chosen save keeps its name.
- **Lines wrap.** Chinese and Japanese paragraphs break where Unicode's rules allow.
- **Fonts.** A translation mod's fonts stay. Where the game would use its own, which have no
  such letters, Mei uses [its own fonts](fonts/README.md) from Source Han Sans (about 13,000
  characters).
- **Map labels.** Country names on the map read right, spaced by character.
- **Search.** The province finder and the diplomacy country list match Chinese characters,
  full pinyin, initials and mixed input, with one typo allowed in long pinyin.
- **Typing.** Finished text reaches text fields, as an IME commits it. Keys, the mouse,
  selection, undo, copy and paste work by character.
- **Steam status.** The Rich Presence text your Steam friends see reaches Steam in UTF-8, so a
  Chinese country name reads right (Steam only; GOG has no such text).

## Requirements

- EU4 1.37.5 on Steam, or the GOG build 1.37.5.2 or 1.37.5.0, Windows x64.
- [Anvil](https://anvil.happydwarf.dev/) 1.10 or newer in the game folder. The GOG build
  1.37.5.0 needs Anvil 1.15 or newer.
- A translation mod. Mei was tested in the game with the most used Simplified Chinese,
  Traditional Chinese and Korean translations from the Workshop
  ([the test](#in-game-test-with-translation-mods)).

## Install

1. **Remove the old patch.** EU4DLL, the original Unicode Patch and Anvil all use
   `version.dll`. Anvil Manager 1.16 or newer finds the old patch and offers **Replace EU4DLL**
   (or the Unicode Patch), which moves its files to `anvil-legacy-backup/` in the game folder.
   With an older Manager, delete `version.dll`, `d3d9.dll` and the `plugins` folder first.
2. Install Mei one of two ways:
   - **[Steam Workshop](https://steamcommunity.com/sharedfiles/filedetails/?id=3832685486):**
     subscribe to Mei and a translation mod, enable both in the playset, approve Mei in Anvil
     (Ctrl+Shift+F12, Mods) and restart. The item carries the plugin (`anvil/mei/`) and Mei's
     fonts (`gfx/fonts/mei/`).
   - **GitHub release** (the way for the GOG builds): `mei-windows-x64.zip` holds the plugin
     folder `mei/` for `anvil/plugins/`. `mei-fonts.zip` holds the fonts, which the game reads only from a mod's
     `gfx/fonts/mei/` (the Workshop item, or a
     [local mod](https://anvil.happydwarf.dev/plugins/mei/#install)). Without them the game's own
     fonts stay, and a translation mod's fonts still work.

## Settings

Nothing needs configuring for a translation mod. To change a setting, use Mei's panel in the
Anvil overlay or `anvil/data/mei/settings.toml`. Every setting applies at the next start.

| Setting | Default | What it does |
| --- | --- | --- |
| `search` | on | Chinese and pinyin search. Keep it on with `utf8_localization`: the game's own search misses accented names in UTF-8 |
| `utf8_localization` | on | The game keeps its localisation in UTF-8 and draws it. The text blocks, the font loader and the map labels come with it |
| `utf8_scripts` | on | Script files and saves may be in UTF-8, and EU4DLL escapes in them become UTF-8. Needs `utf8_localization`. Saves written with it keep those names in UTF-8 |
| `bundled_fonts` | on | Uses Mei's fonts where the game would use its own. Needs `utf8_localization` |
| `utf8_input` | on | Typed and IME-committed text reaches text fields as UTF-8 |
| `cjk_dates` | on | Dates and battle, siege and occupation titles in the word order of a Chinese, Japanese or Korean translation. Needs `utf8_localization` |
| `utf8_save_names` | on | Save files keep their names in UTF-8 instead of Latin letters. Needs `utf8_localization` |
| `typo_tolerance` | on | Full pinyin of 5 or more letters still matches with one letter wrong, missing, added or two neighbours swapped |
| `fuzzy_pinyin` | off | zh/z, ch/c, sh/s, n/l, en/eng and in/ing match each other |

A `pinyin.txt` in the plugin folder adds readings, as in the original.

With Anvil 1.20 or newer, the Anvil panel and Anvil Manager show these settings and Mei's
description in the player's language: French, German, Spanish, Simplified and Traditional
Chinese, Japanese, Korean or Polish, from [`translations/`](translations/). Native speakers have
not checked these drafts yet; a correction is welcome in an issue or a pull request.

## Limitations

- **Saves.** A save written with `utf8_scripts` holds these names in UTF-8, which a game without
  Mei shows as Latin-1 letters. Files are not touched, so the game's checksum stays.
- **Save names and EU4DLL.** With `utf8_save_names` a save's file name is UTF-8, as EU4DLL
  writes it, so EU4DLL's saves keep their names in Mei. Saves made with Mei show garbled names
  in a game with EU4DLL; the only way back is the old saves.
- **Multiplayer groups switch together.** Every player of a group needs Mei, or the others see
  the names garbled.
- **Multiplayer: not tested.** No multiplayer session was run. Every player needs the same mods
  anyway, and a player without Mei sees such names wrongly. Whether names can feed the game's
  checks for desynchronised games is not checked.
- **Ironman.** Mei stays on in ironman (`affects_gameplay = false`). In the tests, only the text
  of names changed between two games with the same seed.
- **Fonts.** A character that no font has shows as `?`. The original's atlases, drawn from the
  system's fonts while the game runs, are not ported.
- **IME.** The composition display is not ported, and typing with a real IME is not tested: the
  tests sent finished text to the window.
- **Not tested:** a Japanese translation mod (there is none for 1.37 on the Workshop, though the
  probe text in Japanese drew right), a text field of several rows, selecting with a mouse drag,
  and long play.
- **Not ported:** name order, which changes generated characters, would be a separate plugin.

## Help and bug reports

Questions go to the `#help-and-bugs` forum on the team's
[Discord server](https://discord.happydwarf.dev/) (Mei tag; the server is in English). Bugs go to
an [issue](https://github.com/happy-dwarf-team/mei/issues/new/choose) with `anvil/anvil.log` and
the translation mods of the playset; what the team confirms on Discord is tracked in an issue too.
Report security problems privately, as [SECURITY.md](SECURITY.md) says.

## In-game test with translation mods

On 2–3 November 2026 with Anvil 1.8.0, Tongs 0.25.1 and Mei's default settings, each start with
one translation mod from the Workshop and a local mod with Mei's fonts:

| Translation mod | What it is | Result |
| --- | --- | --- |
| [Chinese Language Mod for 1.37](https://steamcommunity.com/sharedfiles/filedetails/?id=2976470733) (Simplified Chinese, about 340,000 subscribers) | EU4DLL escapes, its own fonts (`zh-hans-*`, 21,563 glyphs) | 248,798 values decoded from escapes, none rejected; menu, lobby, map labels, the bookmark text, the 1444 introduction and messages in Chinese, wrapped; `falanxi` finds 法兰西 and 法兰西岛 |
| [Traditional Chinese for 1.37.5](https://steamcommunity.com/sharedfiles/filedetails/?id=2437805432) | EU4DLL escapes, its own fonts (`Trad-zh-*`, textures up to 32 MiB) | 248,804 values decoded; menu, lobby, map and bookmark text in Traditional Chinese, wrapped; `yinggelan` finds 英格蘭, 新英格蘭海山 and 北英格蘭 |
| [Korean Language Mod - stability](https://steamcommunity.com/sharedfiles/filedetails/?id=2714934430) | no DLL: Hangul drawn from pairs of Latin-1 glyphs of its own fonts | its fonts kept (45 font paths); menu and lobby in Korean as without the plugin, map labels in English as the mod intends |

The conditions of this test, the state of each feature and every other in-game test (scripts
and saves, search, the country list, dates, text drawing, fonts, typing, the text field, and
the cost of each) are in [docs/port.md](docs/port.md#in-game-tests).

## For plugin authors: `mei.text`

A plugin that hands the game text of its own (a tooltip, a map mode's legend) needs to know
how the game keeps its text. Mei registers the service `mei.text` version 1
([`include/mei/mei_text.h`](include/mei/mei_text.h), plain C11):

- `game_text_utf8()` answers nonzero when the game keeps and draws its localisation in UTF-8
  (`utf8_localization`, on by default): send the game UTF-8 and Mei draws it.
- Zero, or no service (no Mei, or a Mei from before it), means Windows-1252, with `?` for a
  character it lacks.
- The answer holds for the process. Read the service, never Mei's `settings.toml`.

```cpp
#include "mei/mei_text.h"  // copy the header; it is MIT

const auto* mei = host.service<MeiTextService>(MEI_TEXT_SERVICE, MEI_TEXT_SERVICE_VERSION);
const bool utf8 = mei != nullptr && MEI_TEXT_HAS(mei, game_text_utf8) && mei->game_text_utf8() != 0;
```

Mei registers it in its own load (phase `early`), so a plugin of phase `main` finds it in its
`anvil_plugin_load`; declare `mei` as an optional dependency. Within version 1 fields are only
appended (check `size`, `MEI_TEXT_HAS`).

## Build

```
git submodule update --init upstream
git -C upstream submodule update --init vendor/utfcpp
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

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

How the port works, symbol by symbol, why it is a plugin of its own, what could come next and
what was tested: [docs/port.md](docs/port.md).

## Steam Workshop

[`workshop.toml`](workshop.toml) publishes `workshop/` with
[paradox-workshop-publish](https://github.com/happy-dwarf-team/paradox-workshop-publish): the
descriptor, the thumbnail, and the plugin folder and fonts of a release. `workshop-publish.yml`
takes them from the published GitHub release after checking their attestation; the item's
content comes from nowhere else.

The descriptions are `workshop/description.md` (English), `description.schinese.md` and
`description.tchinese.md`, with the Chinese titles in `workshop.toml`. Steam takes the Chinese
titles and descriptions only from client mode (`pdx-ws publish --mode client` on a PC with Steam
signed in as the item's owner); CI's steamcmd publish keeps them as they are.
[docs/workshop.md](docs/workshop.md) says how to publish the Chinese texts without replacing the
content.

## Thanks

Mei is a port of [EU4 Unicode Patch](https://github.com/YozoraTempest/EU4-Unicode-Patch) by
VulonLok. Its text logic is the original's, built from the pinned `upstream/` submodule, and
the places Mei changes in the game come from the original's hook tables.

## Why "Mei"?

銘 (*mei* in Japanese) is the signature a swordsmith cuts into the tang of a blade. The same
character, 铭 (*míng*) in Chinese and 銘 (*myeong*) in Korean, means "inscription", one
character that all three languages share. The team's names come from the forge.

## Licence

MIT (`LICENSE`), the original's copyright notice and this port's. The original is MIT
© 2026 VulonLok, which allows this port with the notice kept. Its parts that the port
builds: utfcpp (BSL-1.0) and phrase-pinyin-data (MIT), both through `upstream/`.
MinHook, the MASM stubs and the proxy loader are not used.

# Mei 銘

**Chinese, Japanese and Korean text in Europa Universalis IV, without the old DLL patch.**
Mei does not translate the game. It lets the game show, wrap, search and type the text of a
translation mod, as an [Anvil](https://anvil.happydwarf.dev/) plugin. Not affiliated with
Paradox Interactive.

**Install guide, settings and details:
[anvil.happydwarf.dev/plugins/mei](https://anvil.happydwarf.dev/plugins/mei/).**

## What you get

- **Text and names show:** a translation mod's text, EU4DLL packs included, and the names a
  supplementary mod keeps in scripts and saves.
- **Your word order:** dates such as `1444年11月11日` or `1444년 11월 11일`, battles such as
  `瓦尔纳战役`, and save names such as `奥斯曼1444_11_11.eu4` instead of `aaa1444_11_11.eu4`.
- **Lines wrap** where Unicode's rules allow, and map labels read right.
- **Fonts:** a translation mod's fonts stay; where the game would use its own, Mei's fonts
  from Source Han Sans (about 13,000 characters) fill in.
- **Search and typing:** the province finder and the diplomacy list match characters, pinyin
  and initials, and finished IME text reaches text fields.
- **Steam status:** your Steam friends see the country's name in Chinese (Steam only).

## Translation mods

Tested in the game with Mei's default settings ([the test](docs/testing.md#in-game-test-with-translation-mods)):

| Translation mod | Language |
| --- | --- |
| [Chinese Language Mod for 1.37](https://steamcommunity.com/sharedfiles/filedetails/?id=2976470733) | Simplified Chinese |
| [Chinese Language Supplementary Mod for 1.37](https://steamcommunity.com/sharedfiles/filedetails/?id=1999055990), on top of the mod above | Simplified Chinese names |
| [Traditional Chinese for 1.37.5](https://steamcommunity.com/sharedfiles/filedetails/?id=2437805432) | Traditional Chinese |
| [Korean Language Mod - stability](https://steamcommunity.com/sharedfiles/filedetails/?id=2714934430) | Korean |

There is no Japanese translation for 1.37 on the Workshop; Mei's Japanese test text drew right.

## Requirements

- EU4 1.37.5 on Steam, or the GOG build 1.37.5.2 or 1.37.5.0, Windows x64.
- [Anvil](https://anvil.happydwarf.dev/) 1.10 or newer in the game folder. The GOG build
  1.37.5.0 needs Anvil 1.15 or newer.
- A translation mod.

## Install

1. **Remove EU4DLL or the original Unicode Patch.** Anvil Manager 1.16 or newer offers
   **Replace EU4DLL** (or the Unicode Patch) and moves its files to `anvil-legacy-backup/`.
   With an older Manager, delete `version.dll`, `d3d9.dll` and the `plugins` folder.
2. **Steam:** subscribe to [Mei on the Workshop](https://steamcommunity.com/sharedfiles/filedetails/?id=3832685486)
   and a translation mod, enable both, approve Mei in Anvil (Ctrl+Shift+F12, Mods) and restart.
3. **GOG:** from the [latest release](https://github.com/happy-dwarf-team/mei/releases/latest),
   put the `mei/` folder of `mei-windows-x64.zip` in `anvil/plugins/` and `mei-fonts.zip` in a
   [local mod](https://anvil.happydwarf.dev/plugins/mei/#install)'s `gfx/fonts/mei/` (the game
   reads fonts only from a mod). Without them, a translation mod's own fonts still work.

Nothing needs configuring. The settings are in Mei's panel in the Anvil overlay
([docs/settings.md](docs/settings.md)).

## Limitations

Details in [docs/limitations.md](docs/limitations.md).

- Saves made with Mei show garbled names in a game without Mei or with EU4DLL.
- A multiplayer group switches to Mei together; multiplayer was not tested.
- A character that no font has shows as `?`.
- The IME's composition display is not ported, and no real IME was tested.

## Help

Questions: `#help-and-bugs` on the team's [Discord server](https://discord.happydwarf.dev/)
(Mei tag; in English). Bugs: an [issue](https://github.com/happy-dwarf-team/mei/issues/new/choose)
with `anvil/anvil.log` and the playset's translation mods. Security problems:
[SECURITY.md](SECURITY.md).

## Building

```
git submodule update --init upstream
git -C upstream submodule update --init vendor/utfcpp
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

`upstream/` is pinned to `d237415` (v0.1.16, 3.11.2026). [CONTRIBUTING.md](CONTRIBUTING.md)
has the symbols and the pin, [docs/port.md](docs/port.md) how Mei works and the `mei.text`
service for plugin authors, [docs/testing.md](docs/testing.md) every test, and
[docs/workshop.md](docs/workshop.md) the Workshop publishing.

## Thanks

Mei uses the text, search and input code of
[EU4 Unicode Patch](https://github.com/YozoraTempest/EU4-Unicode-Patch) by VulonLok (MIT), with
our thanks. Its text, search, pinyin, input and editor, font and layout code is built from the
pinned `upstream/` submodule; Mei's own part is the Anvil plugin around it: the hooks, the
settings, the `mei.text` service and the GOG builds. Mei exists so that Chinese, Japanese and
Korean players no longer choose between their text patch and Anvil
([anvil#104](https://github.com/happy-dwarf-team/anvil/issues/104)). 銘 (*mei*) is the
signature a swordsmith cuts into a blade, and "inscription" in all three languages.

## Licence

MIT (`LICENSE`), the original's copyright notice and Mei's. The original is MIT
© 2026 VulonLok, which allows this use with the notice kept. Its parts that Mei
builds: utfcpp (BSL-1.0) and phrase-pinyin-data (MIT), both through `upstream/`.
MinHook, the MASM stubs and the proxy loader are not used.

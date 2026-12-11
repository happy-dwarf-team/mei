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
- **Arabic, Hebrew, Hindi and more:** joined letters, text from the right and the scripts of India
  and South-East Asia show as they should, also on the map.
- **Lines wrap** where Unicode's rules allow, and map labels read right.
- **Fonts:** a translation mod's fonts stay; where the game would use its own, Mei draws its
  fonts from the Windows fonts while the game runs, in the shapes of the translation's language
  (Simplified or Traditional Chinese, Japanese, Korean). A character no font has is drawn the
  same way. Without a translation into one of these languages or scripts the game keeps its own fonts, so
  English, French, German and Spanish look as without Mei.
- **Search and typing:** the province finder, the diplomacy list, the ledger's country filter
  and the message settings search match characters, pinyin and initials, and finished IME text
  reaches text fields.
- **Steam status:** your Steam friends see the country's name in Chinese (Steam only).
- **Achievements:** the achievements window shows the translation's names and descriptions,
  also while Steam is online, and a Chinese list is in pinyin order.

## Translation mods

Tested in the game with Mei's default settings ([the test](docs/testing.md#translation-mods)):

| Translation mod | Language |
| --- | --- |
| [Chinese Language Mod for 1.37](https://steamcommunity.com/sharedfiles/filedetails/?id=2976470733) | Simplified Chinese |
| [Chinese Language Supplementary Mod for 1.37](https://steamcommunity.com/sharedfiles/filedetails/?id=1999055990), on top of the mod above | Simplified Chinese names |
| [Traditional Chinese for 1.37.5](https://steamcommunity.com/sharedfiles/filedetails/?id=2437805432) | Traditional Chinese |
| [Korean Language Mod - stability](https://steamcommunity.com/sharedfiles/filedetails/?id=2714934430) | Korean |

There is no Japanese translation for 1.37 on the Workshop; Mei's Japanese test text drew right.

## Requirements

- EU4 1.37.5 on Steam, or the GOG build 1.37.5.2 or 1.37.5.0, Windows x64.
- [Anvil](https://anvil.happydwarf.dev/) 1.22 or newer in the game folder.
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
([settings](https://anvil.happydwarf.dev/plugins/mei/#settings)).

## Limitations

Details on the [plugin's page](https://anvil.happydwarf.dev/plugins/mei/#limitations).

- Saves made with Mei show garbled names in a game without Mei or with EU4DLL.
- A multiplayer group switches to Mei together; multiplayer was not tested.
- A character that no font has shows as `?`.
- An IME shows its own windows at the caret; the text you compose is not drawn inside the field.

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
has the symbols and the pin, [docs/how-it-works.md](docs/how-it-works.md) how Mei works and the `mei.text`
service for plugin authors, [docs/testing.md](docs/testing.md) every test, and
[docs/workshop.md](docs/workshop.md) the Workshop publishing.

## Thanks

- **VulonLok** for [EU4 Unicode Patch](https://github.com/YozoraTempest/EU4-Unicode-Patch) (MIT):
  Mei's text, search and input code comes from it ([how Mei works](docs/how-it-works.md)).

*銘* (*mei*) is the signature a swordsmith cuts into a blade.

## Licence

MIT, see [LICENSE](LICENSE), with VulonLok's notice for EU4 Unicode Patch and Kisin Wen's for EU4
Harmony. The build also
includes utfcpp (BSL-1.0) and phrase-pinyin-data (MIT) through `upstream/`.

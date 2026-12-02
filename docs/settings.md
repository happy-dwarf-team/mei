# Settings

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
Chinese, Japanese, Korean or Polish, from [`translations/`](../translations/). Native speakers have
not checked these drafts yet; a correction is welcome in an issue or a pull request.

The [plugin's page](https://anvil.happydwarf.dev/plugins/mei/#settings) has the same settings in short.

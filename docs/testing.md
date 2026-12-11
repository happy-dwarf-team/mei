# Test record

Every in-game test of Mei, for anyone checking a claim. What a player gets, the settings and the
limitations are on the [plugin's page](https://anvil.happydwarf.dev/plugins/mei/). How each
feature works is in [how-it-works.md](how-it-works.md).

## How the tests were run

- In the EU4 engine lab, on one development machine, in a junction copy of the game.
- A private game profile (`-userdir`), so the player's own profile stayed unchanged.
- Tongs drove the game and read the interface. Mei's default settings unless a row says otherwise.
- Mei's five fonts (`tools/mei-seed-fonts.py`) in a local mod (`gfx/fonts/mei/`) where the row names Mei's fonts.

Unit tests: `ctest` passes 16 of 16 (Release, MSVC 2022). They are the original's tests (UTF-8,
EU4DLL escapes, script signature, editor, search, pinyin, YAML, Rich Presence, colour stripping,
dates) and Mei's `tests/port_tests.cpp`, `tests/localisation_tests.cpp`,
`tests/text_drawing_tests.cpp`, `tests/cjk_format_tests.cpp` and `tests/name_order_tests.cpp`.
`anvil check --exe` passes on every symbol in `symbols.toml`.

## All tests

| Date (2026) | Game | Mei, Anvil, Tongs | Setup | What was checked | Result |
| --- | --- | --- | --- | --- | --- |
| 1–2 Nov | Steam 1.37.5 | `633ff58` and `587ab6e`; Anvil 1.6.0; Tongs 0.24.0 | Russia 1719 save, English | [province finder](#province-finder) | the search regression found on 1 Nov is fixed |
| 2 Nov | Steam 1.37.5 | Anvil 1.6.0; Tongs 0.24.0 | the same | [localisation import](#localisation-import) | 259,096 values kept in UTF-8, none rejected |
| 2 Nov | Steam 1.37.5 | Anvil 1.6.0; Tongs 0.24.0 | the same | [text drawing](#text-drawing) | accented localisation drawn right; no measurable cost per frame |
| 2 Nov | Steam 1.37.5 | Anvil 1.6.0; Tongs 0.24.0 | a test mod with CJK localisation and fonts | [CJK fonts from a mod](#cjk-fonts-from-a-mod) | Chinese, Japanese and Korean drawn right in the interface and on the map |
| 2 Nov | Steam 1.37.5 | the same | the same | [text input](#text-input) | typed Chinese, Japanese and accented text reaches the field whole and is found |
| 2–3 Nov | Steam 1.37.5 | Anvil 1.8.0; Tongs 0.25.1 | one translation mod at a time | [translation mods](#translation-mods) | Simplified and Traditional Chinese and Korean shown, wrapped and searched |
| 4 Nov | Steam 1.37.5, GOG 1.37.5.2 | Anvil 1.9.0; Tongs 0.26.0 | Chinese mod and its supplementary mod | [script and save lexer](#script-and-save-lexer) | supplementary names shown; game state unchanged but for names |
| 4 Nov | Steam 1.37.5, GOG 1.37.5.2 | Anvil 1.9.0; Tongs 0.26.0 | the same | [text field](#text-field) | selection, undo, redo, paste, cut and copy by character |
| 4 Nov | Steam 1.37.5 | Anvil 1.9.0; Tongs 0.26.0 | the same, and no mods | [cost of the lexer and the text field](#cost-of-the-lexer-and-the-text-field) | no difference beyond the spread between starts |
| 9 Nov | Steam 1.37.5 | Mei 0.5.0 | Chinese mods | save names ([#51](https://github.com/happy-dwarf-team/mei/issues/51)) | the load menu lists and loads a Chinese-named save; saving over it asks first and writes the UTF-8 name. Not tested: ironman, GOG |
| 9 Nov | Steam 1.37.5 | Mei 0.6.0 | Chinese mod | dates and titles ([#52](https://github.com/happy-dwarf-team/mei/issues/52)) | the top bar, two battle titles and a siege title in Chinese order |
| 15 Nov | Steam 1.37.5 | Mei 0.8.0; Anvil 1.23.0; Tongs 0.35.0 | Chinese mods, Mei's fonts | [diplomacy country list](#diplomacy-country-list) | full pinyin, initials, mixed input and one typo find the countries |
| 15 Nov | Steam 1.37.5, GOG 1.37.5.2 | Mei 0.8.0 and [mei#73](https://github.com/happy-dwarf-team/mei/pull/73); Anvil 1.23.0; Tongs 0.35.0 | Chinese mods or the Korean mod, Mei's fonts | [dates](#dates) | Chinese on Steam and GOG; Korean only with mei#73 |
| 9 Dec | Steam 1.37.5 | Mei 0.9.1 and [mei#123](https://github.com/happy-dwarf-team/mei/pull/123); Anvil 1.28.0; Tongs 0.38.0 | Chinese mods, Mei's fonts | [ledger and message settings](#ledger-and-message-settings) | full pinyin and initials find what the characters find, only with mei#123 |
| 9 Dec | Steam 1.37.5 | [mei#124](https://github.com/happy-dwarf-team/mei/pull/124); Anvil 1.28.0; Tongs 0.38.0 | the UTF-8 Chinese mod pair, Mei's fonts | [UTF-8 translation mods](#utf-8-translation-mods) | menus, map names, events, search and a save round trip work; `error.log` stays at the game's own lines |
| 9 Dec | Steam 1.37.5 | [mei#124](https://github.com/happy-dwarf-team/mei/pull/124) and Mei 0.9.1; Anvil 1.28.0; Tongs 0.38.0 | Chinese mods, Mei's fonts, an edited Russia 1719 save | [short names](#short-names) | idea labels and army names cut on whole characters; a mixed-encoding province name found by pinyin |
| 9 Dec | Steam 1.37.5 | [mei#119](https://github.com/happy-dwarf-team/mei/pull/119); Anvil 1.28.0; Tongs 0.38.0 | Chinese mods, Mei's fonts, new 1444 games | [family names](#family-names) | rulers, heirs, advisors, envoys, generals and mercenary leaders show the family name first |
| 10 Dec | Steam 1.37.5 | [mei#111](https://github.com/happy-dwarf-team/mei/pull/111) and Mei 0.9.1; Anvil 1.28.0; Tongs 0.38.0 | Chinese mods, Mei's fonts, the Russia 1719 save | [input methods](#input-methods) | Microsoft Pinyin and Microsoft's Japanese and Korean input methods compose at the caret and keep their keys |
| 10 Dec | Steam 1.37.5 | [mei#134](https://github.com/happy-dwarf-team/mei/pull/134) and Mei 0.9.1; Anvil 1.28.0; Tongs 0.38.0 | Chinese mods, an edited Russia 1719 save | [long names and the country history](#long-names-and-the-country-history) | an army's long name shows its beginning and scrolls with the caret; the history keeps a number whole |
| 10 Dec | Steam 1.37.5 | [mei#132](https://github.com/happy-dwarf-team/mei/pull/132) and the `main` before it; Anvil 1.28.0; Tongs 0.38.0 | Chinese mods, Mei's fonts, an edited Russia 1719 save | [damaged and mixed names](#damaged-and-mixed-names) | a mixed-encoding name is edited by character; a damaged army name keeps its readable part |
| 11 Dec | Steam 1.37.5 | [mei#138](https://github.com/happy-dwarf-team/mei/pull/138) and the `main` before it; Anvil 1.28.0; Tongs 0.38.0 | a test mod, an edited Russia 1719 save | [joined scripts](#joined-scripts) | Arabic, Hebrew, Devanagari and Thai drawn right in windows, buttons and map names; a field's caret follows the letters |

Never tested: an input method with Anvil's overlay open, a multiplayer session, a Japanese
translation mod (none for 1.37 on the Workshop), a text field of several rows, selecting with a
mouse drag, and long play.

## UTF-8 translation mods

The UTF-8 editions of the Simplified Chinese mod and its supplementary mod (Workshop
[3813976975](https://steamcommunity.com/sharedfiles/filedetails/?id=3813976975) and
[3813977176](https://steamcommunity.com/sharedfiles/filedetails/?id=3813977176)), and Mei's fonts
in a local mod. All 5,764 script files of the supplementary mod (`common`, `events`, `history` and
the rest) and 146 of the main mod's 157 text files start with a UTF-8 byte order mark. Mei from
[mei#124](https://github.com/happy-dwarf-team/mei/pull/124) with its defaults, Anvil 1.28.0, Tongs
0.38.0, Steam 1.37.5, a private profile, 9 Dec. The game ran hidden (a check run, not a timing):
the times below say only that nothing hung.

| Step | Result |
| --- | --- |
| Start to the main menu | about a minute; the menu, its buttons and the mod's logo in Chinese |
| `error.log` at the menu | 3 lines, the game's own (two areas with the same name) |
| A new 1444 game as Muscovy | map names, the top bar, the outliner and the start and event windows in Chinese |
| Province finder (`minimap_panel/button_goto`) | `mosike` finds 莫斯科 (and the capital entry `@MOS 莫斯科`); `kashan` finds 喀山 and 卡申 |
| Save from the menu with its default name | the field read `莫斯科1444_11_11`; the file `莫斯科1444_11_11.eu4` was written |
| Load it from the load menu | the menu listed it by its Chinese name and loaded it: Muscovy, 11 November 1444 |
| Run to 1 June 1445 at speed 5 | reached; `error.log` 11 lines: the 3 above, the news banner's 2 and 3 script errors of `economic_ideas` the game writes without mods |

- EU4 Harmony reports that before its fix these mods filled `error.log` with tens of thousands of
  lines and the start hung, the byte order marks read as script text. With Mei the log stayed at the
  game's own lines and the start did not hang, so nothing had to change in Mei for them.
- Not checked: the same mods without Mei, ironman, GOG, Nation Designer files (see
  [short names](#short-names)).

## Short names

The two texts the game cuts by bytes ([how short names are cut](how-it-works.md#how-short-names-are-cut))
and the mixed-text search, in Mei from [mei#124](https://github.com/happy-dwarf-team/mei/pull/124)
(build `cb1c864`, before its rebase onto `main`, which touched neither hook) against Mei 0.9.1. Both
with the Simplified Chinese mod, its supplementary mod and Mei's fonts, Anvil 1.28.0, Tongs 0.38.0,
Steam 1.37.5, a private profile each, hidden check runs, 9 Dec. The armies and the province come from
the Russia 1719 save, edited: all 48 Russian armies renamed 大明皇家禁卫第一军团 (with a number from
the second on), and Moskva renamed 匈雅提·亚诺什 with the `·` as the Windows-1252 byte `0xB7` in an
otherwise UTF-8 name.

| View | Mei 0.9.1 | mei#124 |
| --- | --- | --- |
| Nation Designer, the idea picker (45 bytes): 国家水手修正: +25.0%, 海军陆战队上限: +25.0% | drawn `国家水手修正: +25.0%, 海军陆...: +25.0%`; the cut fell inside 战, so the label holds a broken character (read through Tongs it is invalid UTF-8) | whole: 34 columns fit |
| The idea list (27 bytes): the same idea | `国家水手修正: +2...: +25.0%` | `国家水手修正: +25.0%, 海...: +25.0%`, clipped by the box |
| The idea list: 正统信仰省份中的思潮传播: +10.0% | `正统信仰省份中的...: +10.0%` | whole |
| The outliner's armies | every army `大明皇家禁卫...`: the game kept 18 bytes, 6 characters | names of up to 21 columns whole (`大明皇家禁卫第一军团5`), longer ones `大明皇家禁卫第一军...` |
| The province finder: `xiongyati` | no match: the name read as Windows-1252 letters as a whole | finds 匈雅提·亚诺什 and draws it right |

- Saving a custom nation under its default Chinese name (the capital's: 韦特卢加 with mei#124,
  基特凯哈基 with 0.9.1) fails in both with the game's "写入国家失败" and writes no file; an ASCII
  name saves. Not caused by the cut: [mei#127](https://github.com/happy-dwarf-team/mei/issues/127).
- Not checked: GOG, a navy's name, the tooltip (999 bytes, never cut).

## Family names

[How family names come first](how-it-works.md#how-family-names-come-first), in Mei from
[mei#119](https://github.com/happy-dwarf-team/mei/pull/119) against Mei without it (`main` at
`9d38c42` with the date order of mei#116, which touches no name). Steam 1.37.5, Anvil 1.28.0,
Tongs 0.38.0, the Simplified Chinese mod, its supplementary mod and Mei's fonts, a private profile
each, hidden check runs, 9 Dec. Every row but the generals comes from two new games as Ming on
11 November 1444 (Mei at `8dd679e`); the game draws the new people at random, so those differ
between the two.

| View | Without | With |
| --- | --- | --- |
| The nation's panel before the game, the court, the ruler's tooltip | 皇帝 祁镇 朱 | 皇帝 朱祁镇 |
| The heir, and the line on what follows the ruler's death | 祁钰 朱; 祁钰 朱继承王位 | 朱祁钰; 朱祁钰继承王位 |
| The new ruler's message after `kill` | 祁钰 朱; 前君主祁镇 朱 | 朱祁钰; 前君主朱祁镇 |
| Advisors to hire | 见深 谢, 振成 刘 | 司马模, 李宗仪 |
| Envoys in the outliner | 可喜 岳, 汝才 孙 | 丁尚烈, 于见深 |
| A Japanese mercenary company's leader | 家茂 有栖川 | 桂秀吉 |
| A new Ming general, 4 rolls each | 瞻垲 熊, 鼐 袁, 器墭 汤, 以赞 贾 | 董校, 郑见澍, 周植, 姜佐 |
| A new Jianzhou (Manchu) general, 3 rolls each | 陈泰 萨克达和乐, 道喇 于库礼, 杜雷 乌扎库 | 韦 图礼, 喀尔达舒 觉和托, 和尔哈舒 吉苏 |

- The generals come from an earlier pair of runs, with Mei at `e283d05`, before the rebase onto
  `main`.
- Other cultures, only with mei#119: France keeps 查理 VII 德 瓦卢瓦; Korea's heir is 李珦;
  Jianzhou 爱新觉罗 充善 with the space, also in the regency line; Oda 织田久广.
- A save made with mei#119 loads without Mei and runs a month. Without Mei the game cannot draw the
  Chinese names, so a general hired with mei#119 shows as a blank name. Its `error.log` names 32
  dynasties it does not know; Mei writes Chinese dynasty names without mei#119 too. Not compared
  with a save made without it.
- Not checked in the game: the `¿` mark (no mod at hand uses it; unit tests only), Hungarian and
  Vietnamese names, GOG (sites checked by disassembly), ironman, multiplayer.

## Translation mods

Anvil 1.8.0, Tongs 0.25.1, Mei's defaults, Mei's fonts in a local mod. The game at 3440×1440,
145–166 frames per second in every run. Each start went to the main menu and the single-player
lobby. The Simplified Chinese start went on into a game: the Ottomans, 1444–1446 at speed 5.

| Translation mod | What it brings | Result |
| --- | --- | --- |
| [Chinese Language Mod for 1.37](https://steamcommunity.com/sharedfiles/filedetails/?id=2976470733) (Simplified Chinese, about 340,000 subscribers) | EU4DLL escapes; its own fonts (`zh-hans-*`, 21,563 glyphs) | 248,798 values decoded from escapes, none rejected. Menu, lobby, map labels, the bookmark text, the 1444 introduction and messages in Chinese, wrapped. `falanxi` finds 法兰西 and 法兰西岛 |
| [Traditional Chinese for 1.37.5](https://steamcommunity.com/sharedfiles/filedetails/?id=2437805432) | EU4DLL escapes; its own fonts (`Trad-zh-*`, textures up to 32 MiB) | 248,804 values decoded. Menu, lobby, map and bookmark text in Traditional Chinese, wrapped. `yinggelan` finds 英格蘭, 新英格蘭海山 and 北英格蘭 |
| [Korean Language Mod - stability](https://steamcommunity.com/sharedfiles/filedetails/?id=2714934430) | no DLL: Hangul drawn from pairs of Latin-1 glyphs of its own fonts | its fonts kept (45 font paths). Menu and lobby in Korean, as without Mei. Map labels in English, as the mod intends |

Font paths Mei's fonts replaced (only the game's own fonts):

| Profile | Replaced |
| --- | --- |
| Simplified Chinese mod (it maps every game font to its own) | 0 |
| Traditional Chinese mod, Korean mod | 2 each |
| No translation mod, the original's probe localisation | all 47; menu, lobby and map labels drawn in Chinese, Japanese and Korean |

The crash without line breaks:

- Before the line break blocks, the Simplified Chinese mod crashed the game when the lobby opened,
  in 3 of 3 starts.
- The crash: an access violation in `EOSSDK-Win64-Shipping.dll` on the main thread, with the
  bookmark description's UTF-8 text in a register.
- It crashed the same way with the localisation import off (the register then held the mod's
  EU4DLL escapes) and with Mei disabled. So it is the game's own failure on a paragraph without
  spaces. The mod's page warns that it crashes without its DLL.
- With the line break blocks the lobby opened in every start.

## Script and save lexer

Anvil 1.9.0, Tongs 0.26.0, Mei's defaults, on Steam 1.37.5 and GOG 1.37.5.2. Mods: the Simplified
Chinese mod, its [supplementary mod](https://steamcommunity.com/sharedfiles/filedetails/?id=1999055990)
(EU4DLL escapes in 5,763 script files) and a probe mod with one UTF-8 script file with a signature
that renames two provinces. New games at 1444 with a fixed seed (`-seed`).

| Check | With `utf8_scripts` | Without |
| --- | --- | --- |
| Script tokens decoded (both builds) | 229,719, none rejected | — |
| Rulers, capitals, province names | in Chinese | the ruler's name in the lobby in Latin-1 letters |
| The probe's province 1 | 梅迪 | the game drops the first entry; the province keeps its name |
| Text save | names in UTF-8, no escape left | 152,536 escape bytes |

- A binary ironman save written without `utf8_scripts` (346,592 escape bytes) loads with it on:
  29,737 tokens decoded, none rejected. Mei stayed on in ironman; Anvil suspended Tongs, as it
  should.
- Game state: the saves of the two seeded games, with and without `utf8_scripts`, are 1.67 million
  lines. After decoding the escapes, 142 lines differ: names, capitals, the file's own hash and
  the probe's province. `multiplayer_random_count` is 163,153 in both.
- No multiplayer session was run.

## Province finder

The province finder (`minimap_panel/button_goto`, "Exact matches only" off) on 2 Nov, with the
display on (79–83 frames per second). The same queries without Mei, with the build before the fix
(`633ff58`) and with the fix (`587ab6e`). Screenshots, logs and conditions are in the EU4 engine
lab (`docs/anvil-unicode-patch-research.md`).

| Query | Without Mei | Before the fix | With the fix |
| --- | --- | --- | --- |
| `ostergotland` | Östergötland, Gotland, Easter Island, Shetland, Östra Götaland, Västerbotten, Ingermanland, Ostróda | Gotland, Easter Island, Shetland, Ingermanland, Vogtland, Sutherland, Teotitlan, Stargard | Östergötland, Östra Götaland, Gotland, Easter Island, Shetland, Østjylland, Västerbotten, Ingermanland |
| `MOSKV` | Moskva, Mosul, Moshi, Morea, York, Pskov, Minsk, Mokha | the same | the same |
| `götaland` | — | — | Östra Götaland, Västra Götaland, Gotland, Åland, Lolland, Vogtland, Holland, Holland |

- Cause: the original's search throws on text that is not valid UTF-8. The detours caught it and
  dropped the candidate. Every accented province went to the end of the finder, and every accented
  country left the diplomacy search: 2,816 and 1,704 warnings in the log before the fix, none with
  it.
- The first run, on 1 Nov, had the PC's display asleep. Its `MOSKV` result (no Moskva in the first
  8) did not repeat with the display on; the accented names did.
- With the fix, the distance-ranked part of the list differs from the game's in places (Östra
  Götaland 2nd instead of 5th, Østjylland in the first 8). Probably the original's Latin keys fold
  more letters than the game's accent stripping; not checked in the game's code.
- Not checked: a comparison with the original patch itself.

## Diplomacy country list

Mei 0.8.0, Anvil 1.23.0, Tongs 0.35.0, Mei's defaults, Steam 1.37.5. The Simplified Chinese mod,
its supplementary mod and Mei's fonts. A new 1444 game as the Ottomans. Queries typed into
`countrydiplomacyview/sort_search_edit`; the list read from `diploopinion_list`.

| Query | What it is | The list |
| --- | --- | --- |
| `bulaimei`, `blm`, `bulaim` | full pinyin, initials, mixed | 不来梅 |
| `bulaimai` | full pinyin with one letter wrong | 不来梅 |
| `yemen`, `ym` | full pinyin, initials | 也门 |
| `dongfulisilan`, `dfl` | full pinyin, initials | 东弗里斯兰 |
| `wu` | one syllable | 乌兹别克, 乌尔姆, 乌尔比诺, 乌得勒支, 鲁乌 |
| `dong` | one syllable | 东察合台, 东弗里斯兰, 栋古拉 |
| `san` | one syllable | 三发, 三同盟, 哈桑凯伊夫, 瓦尔桑盖利 |
| `bremen`, `xxxqqq` | the English name, nothing | empty |

- The list drew the matches in Chinese with their opinions. The top bar read `1444年11月11日`.
- `anvil.log` has no "search failed" warning.
- Not checked: Chinese characters typed into the field (the test sends Latin-1 text only), and the
  game's own search without Mei on the same profile.

## Ledger and message settings

Mei 0.9.1 (before) and the build of [mei#123](https://github.com/happy-dwarf-team/mei/pull/123)
(after), Anvil 1.28.0, Tongs 0.38.0, Mei's defaults, Steam 1.37.5. The Simplified Chinese mod, its
supplementary mod and Mei's fonts. A new 1444 game as the Ottomans in each build, hidden. Latin
queries typed with Tongs; Chinese ones pasted with Ctrl+V.

The ledger's country page (`ledger/ledger_text_filter`, rows from `default_listbox`). It always
lists the player's country, 奥斯曼, so the table leaves it out:

| Query | What it is | Before | After |
| --- | --- | --- | --- |
| `法兰西` | characters | 法兰西 | 法兰西 |
| `falanxi`, `flx` | full pinyin, initials | empty | 法兰西 |
| `bulaimei`, `blm` | full pinyin, initials | empty | 不来梅 |
| `xxxqqq` | nothing | empty | empty |

The message settings, tab "全部" (`menu_message_settings/search_edit`; this box searches on
Enter):

| Query | What it is | Before | After |
| --- | --- | --- | --- |
| `宣战理由` | characters | 当我们得到宣战理由时。, 当我们失去宣战理由时。 | the same two |
| `xuanzhanliyou` | full pinyin | empty | the same two |
| `xzly` | initials | empty | the same two, and 当教廷监护选择了一份金玺诏书。 (选择了一) |
| `xuan zhan` | two words, each must match | empty | five messages with 宣战 |
| `xxxqqq` | nothing | empty | empty |

- `anvil.log` of both starts has no warning from Mei, and both list `search: 2 hooks and 19 calls`.

## Dates

Anvil 1.23.0, Tongs 0.35.0, the profiles and steps of the country list test. The top bar's date
(`speed_controls/DateText`) of a new 1444 game, read by Tongs and seen in a screenshot.

| Game | Translation | Mei | Top bar |
| --- | --- | --- | --- |
| Steam 1.37.5 | Korean Language Mod (2714934430), Mei's fonts | 0.8.0 | `11 11월 1444`, the game's order |
| Steam 1.37.5 | the same | with mei#73 | `1444년 11월 11일` |
| GOG 1.37.5.2 | Simplified Chinese with its supplementary mod, Mei's fonts | 0.8.0 | `1444年11月11日` |

- The Korean mod has no Hangul in its files. It draws Hangul from Latin-1 letters of its own fonts,
  so its 월 is `±ÈÖ`, and Mei 0.8.0 did not see a Korean month. With mei#73 Mei also reads the
  mod's 년, 월 and 일 (`¥ÀÒ`, `±ÈÖ`, `±ÎÖ`) and writes the date with them.
- Not checked in the game: a month with a year (`1447년 4월`) and Korean battle titles. The Korean
  mod writes its battle prefix in its own letters too, so Mei keeps the game's order there.

## Localisation import

Three starts with the province finder's conditions (Anvil 1.6.0, Tongs 0.24.0, Russia 1719 save,
English; 74–80 frames per second): Mei's defaults, `utf8_localization` with `search`, and
`utf8_localization` alone.

- The import kept all 259,096 values of the English localisation in UTF-8: none rejected, none with
  EU4DLL escapes, every file already signed. With the defaults Mei changes nothing (`0 change(s)`
  in `anvil.log`).
- Without the text drawing blocks, UTF-8 text from the localisation is drawn wrong. The province
  view's area name "Östra Götaland" reads "Ã–stra GÃ¶taland" through Tongs, and the game draws
  "Ã– stra GÃ¶taland" and "VÃ¤stra GÃ¶taland". With the defaults it is drawn right.
- Province and capital names (Östergötland, Linköping) stay Windows-1252 and are drawn right. In a
  loaded game they come from the save and the culture name lists, which the game reads through its
  script lexer, not through the localisation.

The province finder, "Exact matches only" off:

| Query | Defaults | `utf8_localization` and `search` | `utf8_localization` alone |
| --- | --- | --- | --- |
| `ostergotland` | the game's list (Östergötland, Gotland, Easter Island, Shetland, Östra Götaland, Västerbotten, Ingermanland, Ostróda) | the list of the search fix (Östergötland, Östra Götaland, Gotland, …) | Östergötland, Gotland, Easter Island, Shetland, Västerbotten, Ingermanland, Ostróda, Vogtland: Östra Götaland is gone |
| `MOSKV` | — | the game's list | — |
| `götaland` | — | Östra Götaland, Västra Götaland, Gotland, Åland, Lolland, Vogtland, Holland, Holland | Gotland, Lolland, Vogtland, Holland, Holland, Norrland, Värmland, Jämtland: both Götalands are gone |

So the import needs Mei's search: the game's own lower-casing and accent stripping break UTF-8
names. That is why `search` is on with `utf8_localization`.

## Text drawing

Three starts with the conditions above (63–78 frames per second): two with `utf8_localization`
and `search` (`profile = true`, closed through the game's Exit Game so that Anvil wrote its call
counts), one with the defaults.

- The UTF-8 area name "Östra Götaland" is drawn right in the province view's header and tab, in the
  province finder ("Östra Götaland", "Västra Götaland") and in the tooltip "Östergötland is located
  in the Östra Götaland area", where a Windows-1252 province name and a UTF-8 area name share one
  string. The province finder gives the same lists as before.
- The English interface shows no difference on the screens checked: the top bar, the outliner
  ("Içel"), the province view, map tooltips ("Hälsingland"), map labels.
- The popup blocks ran 0 times: the tooltips seen went through the main text routine.

| Measure | Value |
| --- | --- |
| Block calls | 32.3 million in 11,250 frames and 18.9 million in 6,000: about 2,900 and 3,150 per frame, 85% in the main text routine |
| Main-thread CPU per frame, open province view, with the blocks (three 30 s samples) | 12.16, 12.28, 12.42 ms |
| The same without the blocks (two samples) | 12.08, 12.93 ms |
| Estimate from Anvil's budget of 25 ns per block call | about 0.1 ms per frame (about 1% of the main thread); not measured apart |

## CJK fonts from a mod

Five starts (Anvil 1.6.0, Tongs 0.24.0), each with a private profile that enables one test mod: the
original's probe localisation (`fixtures/localisation/eu4_unicode_probe_l_english.yml`: the main
menu's buttons, FRA, CAS, ENG, TUR and others in Chinese, Japanese and Korean) and fonts from
`fontpack` (339 characters, 22 UI fonts), laid out as `tools/make-font-mod.py` does.

- With `utf8_localization` the font loader kept 6,808 glyphs above U+00FF in 46 font tables.
- The main menu's buttons read 单人游戏 UTF8, 中文与 English, 日本語 한국어, 设置 UTF8 (yellow, from its
  colour code) and 退出游戏. In the single-player lobby the selected nation reads 奥斯曼, and the
  bookmark tooltip "奥斯曼 is an interesting choice during this period" mixes it with English. Both
  right.
- Without the map blocks the same country's map label showed Latin-1 letters. With them (and the
  map atlas for Mapfont) the 1444 map reads 奥 斯 曼 along the Ottoman curve, spaced by characters,
  and 英格兰, 卡斯蒂利亚 and 法兰西 for England, Castile and France. Other labels stay English.
- Without Mei's changes the menu is in English: the game leaves out the probe file, which has no
  UTF-8 signature (the localisation import gives it one).

| Measure (165 frames per second) | With | Without |
| --- | --- | --- |
| Main-thread CPU per frame, lobby map | 1.49 ms (map blocks) | 1.58 ms (the build before them) |
| Main-thread CPU per frame, main menu | 1.14 ms | 0.97 and about 1.04 ms |

- In the lobby-map run (about 12,000 frames) the map blocks ran about 2.6 million times and the
  lower-case block 46.2 million times. `0x15503F0` lowers strings byte by byte for more than the map
  (searches, string comparisons), so its block was the busiest in Mei.
- Lab #140 (10 Nov) replaced that function and its upper-case twin (`0x14BA7F0`) whole, one call per
  text. In a 1444 game with the Simplified Chinese mods the game lowered about 10,000 bytes a frame,
  95% of all Mei's block calls, and main-thread CPU per frame on the map fell from 4.40 to 4.26 ms.
- At the main menu the text blocks ran about 0.2 times a frame (the game keeps laid-out menu text)
  and the font loader blocks 15,812 times while the fonts loaded: too few calls to explain the
  difference in the table.
- Clicking the lobby's Back ended that game: it exited through `ExitProcess` (Anvil wrote its call
  counts), with no crash report. The build before the map blocks does the same in this profile.
  Why the game exits there is not known.
- Starting the private profile straight into the save (`continue=`) crashed twice in
  `pops_api.dll` (a null read, no plugin on the stack); starting in the menu did not. The first
  start ran with the display asleep (8 frames per second) and does not count.

## Text input

Three starts in the same private profile and test mod (165 frames per second), in the
single-player lobby's finder (Find, the same `goto_box` as the province finder). Text went to the
game window as `WM_CHAR` messages (`PostMessageW`, no change of focus), which SDL turns into the
same text event an IME commit ends in. Tongs typed Latin-1.

With `utf8_input`:

| Step | Result |
| --- | --- |
| 法兰 | reaches the field whole as UTF-8; the finder lists 法兰西 (France) by the Chinese search |
| 法xö日本 (Latin, accented and Japanese) | reaches the field whole as UTF-8 too |
| Backspace on 法兰西 | removes 西 whole |
| Left, then x | 法x兰 |
| Delete | removes 兰 whole |
| Tongs' bä, then Backspace | b |
| bohemia | finds Bohemia |

- Without `utf8_input` the same messages left only xö in the field, in Windows-1252: the game drops
  Chinese and Japanese.
- Before the key hooks, one Backspace removed one byte of 兰: the field showed 法 and a broken
  letter.

Composition itself is a test of its own, with real key presses: [input methods](#input-methods).

## Input methods

10 December, the Chinese mods, borderless at 3440×1440: real key presses (`SendInput`) with Microsoft
Pinyin as the game window's input language, screenshots of the screen (an input method's windows are
not in the game's own picture), the field's text through Tongs. Pinyin in the save dialog's name and
an army's name; Microsoft's Japanese and Korean input methods in the save dialog's name.

| Step | Mei 0.9.1 | With [mei#111](https://github.com/happy-dwarf-team/mei/pull/111) |
| --- | --- | --- |
| Composing | nothing shows | the composition starts at the caret, the candidates are below its line; both follow the caret |
| Space, a digit, the arrows | Space picks the first candidate, unseen | pick a candidate; the text arrives once |
| Enter in a composition | saves the game and closes the dialog | commits the letters; the dialog stays |
| Backspace in a composition | also deletes the field's text | edits the composition alone |
| Escape in a composition | | drops the composition; the dialog stays |
| Shift (Pinyin's Chinese and English) | | switches |
| The field loses the keyboard | | the composition and its windows go, and no text arrives |
| Space and Q on the map, Pinyin on | | pause and change the map mode; no window shows |
| Japanese: `nihon`, Space, Enter | | 日本 |
| Korean: `dkssud`, Space | | 안녕 and the space |

## Long names and the country history

10 December, the Chinese mods and the Russia 1719 save with the armies renamed, driven by Tongs. The game ran
hidden. The name field of the army 大明皇家禁卫第一军团3, whose name is wider than the field:

| Step | Mei 0.9.1 | With [mei#134](https://github.com/happy-dwarf-team/mei/pull/134) |
| --- | --- | --- |
| The army's panel opens | 军团3 | 大明皇家禁卫第一... |
| A click in the field | 大明皇家禁卫第一 | 大明皇家禁卫第一军 |
| End | 军团3, the caret before 军 | 皇家禁卫第一军团3, the caret after 3 |
| Home | 军团3, the caret before 军 | 大明皇家禁卫第一军, the caret before 大 |
| End, Left | 军团3, the caret before 3 | 皇家禁卫第一军团3, the caret before 3 |
| N typed there | the name becomes 大明皇家禁卫第3 | the name becomes 大明皇家禁卫第一军团N3 |
| Backspace | 大明皇家禁卫3 | 大明皇家禁卫第一军团3 |
| A click at the field's left end while it shows 皇家禁卫第一军团3, then A | | 大明A皇家禁卫第一军团3 |
| Ctrl+A and `Guard`, Ctrl+Z | Guard, Guar | Guard, Guar |
| `Regiment` typed six times, Enter | the name stops at GuarRegimentRe | the whole name is kept; the field shows GuarRegimentRe... |

In the country history, a row of the Uzbek battle's text ended inside a number (…乌兹别克军的3 and 4000兵马);
with mei#134 the number starts the next row (34000兵马). The other rows on the three pages compared end in the same places.

Not tested: a field of one row other than an army's name, a Latin name cut in two in the history (none showed
in this save), GOG.

## Text field

Anvil 1.9.0, Tongs 0.26.0, the Simplified Chinese mods, Steam and GOG, in the lobby's finder. Text
went to the window as `WM_CHAR`, keys through Tongs, and Ctrl and Shift as window messages with the
game thread's key state set (Tongs has no modifiers). The lab's clipboard was put back after each
run. Both builds gave:

| Step | The field |
| --- | --- |
| 法兰西, Ctrl+A, Backspace | empty |
| 法兰西abc, Ctrl+Z twice, Ctrl+Shift+Z | 法兰西ab, 法兰西a, 法兰西ab |
| 法兰西abc, Shift+Left four times, Ctrl+C | the clipboard holds 西abc |
| Backspace, Ctrl+Z | 法兰, then 法兰西abc |
| Ctrl+V with 日本語テスト, Ctrl+Z | 法兰西abc日本語テスト, then 法兰西abc |
| Left four times, x | 法兰x西abc |
| Ctrl+A, Ctrl+V with 한국어 | 한국어 |
| Ctrl+A, Ctrl+X | empty, and the clipboard holds 한국어 |
| e with a combining accent, x, Backspace twice | empty |
| 法兰西abc, a click near the field's left, y | 法兰y西abc |
| Ctrl+V with 240 Chinese characters | the 24 characters that fit the field, valid UTF-8 |

- Tongs' `bä`, Backspace (b), `falanxi` (the finder's list) and the tooltip of a lobby shield, which
  goes through a temporary editor, work as before.
- Before the window message hook, Ctrl+Shift+Z never reached the field: the log showed its Shift and
  Ctrl, and no Z.
- Not checked: a field of several rows (none found in the interface files that a player reaches
  easily), selecting with a mouse drag (window messages for it did not reach the game; the hooks for
  clicks and selections ran by other paths), and refused characters by hand (the original's tests
  cover them).

## Damaged and mixed names

Steam 1.37.5, Anvil 1.28.0, Tongs 0.38.0, both Chinese mods, hidden check runs, 10 Dec. The save is the
Russia 1719 save with Moskva named 匈雅提·亚诺什 (the `·` as the Windows-1252 byte `0xB7`) and one army
named by a whole EU4DLL escape (中), the word Guard and an escape cut short.

| Step | Before | [mei#132](https://github.com/happy-dwarf-team/mei/pull/132) |
| --- | --- | --- |
| Backspace at the end of the province's name | the last byte goes | 匈雅提·亚诺 |
| Left twice, Backspace | a byte inside 诺 goes | 匈雅提亚诺 |
| x, Ctrl+Z twice | x stays | 匈雅提亚诺, then 匈雅提·亚诺 |
| Another province opened | the broken bytes become the name | 匈雅提·亚诺 becomes the name |
| The save with the damaged army name loaded | loads; the army has no name | loads; 中 Guard and the damaged byte |

- Nothing else of the damaged army was lost before: its 50 regiments, leader and place, and Russia's
  61 units, were the same.
- Not checked in the game: a save's file name in both encodings, and a damaged escape in anything but
  an army's name.

## Joined scripts

Steam 1.37.5, Anvil 1.28.0, Tongs 0.38.0, hidden check runs at 3440 × 1440, 11 Dec. A test mod holds
five events and the names of countries in Arabic, Hebrew, Hindi and Thai, with colours, icons,
numbers and Latin names among them; a copy of the Russia 1719 save holds names of armies and
provinces in them.

| Place | Before | [mei#138](https://github.com/happy-dwarf-team/mei/pull/138) |
| --- | --- | --- |
| An event's text, Arabic | loose letters, left to right | joined, right to left, lines aligned on the right |
| The same, Hebrew | left to right | right to left, with the Latin name and the number left to right |
| The same, Hindi | loose vowel signs and a visible virama | joined letters, signs in their places |
| A button with an icon | loose letters, left to right | joined, with the icon among the words |
| A button too long for its box | not compared | ends in "..." on the left |
| A country's name on the map, Arabic | loose letters, left to right, `?` for a full page | joined, right to left, along the curve |
| An army's name in its field | not compared | the caret, arrows, Home, End, typing and Backspace follow the letters |

- A country's long name on the map is cut as before: the game keeps 45 bytes of it. The cut now falls
  between two characters.
- A selection over text of both directions is marked where its letters stand, in as many boxes as
  that takes ([mei#139](https://github.com/happy-dwarf-team/mei/pull/139)); before, only between the
  caret and the selection's start. Closing the field and opening it again leaves no box behind.
- Not checked in the game: Khmer, Tibetan, Myanmar and the other Indian scripts, GOG, and a whole
  translation into one of these scripts (none for 1.37 is known).

## Cost of the lexer and the text field

Steam 1.37.5, Anvil 1.9.0, Tongs 0.26.0, a new game's profile with the files in the disk cache,
3440×1440.

| Measure | Without | With |
| --- | --- | --- |
| Start to menu with both Chinese mods (`game ready at`, median of 3; `utf8_scripts` off and on) | 31.95 s (31.3–35.0) | 32.81 s (31.3–34.4) |
| Start to menu without mods, the same arms | 25.83 s (25.7–26.9) | 25.93 s (25.7–29.2) |
| Main-thread CPU per frame on the paused 1444 map; the 0.2.0 release against this build (6 samples of 30 s in 2 starts each) | 4.31 ms (4.06–4.56) | 4.28 ms (4.09–4.77) |

- The differences are smaller than the spread between starts of one arm. The lexer's hooks run while
  scripts and saves load, and the text field's when a field is used or a tooltip is built, so
  nothing was expected per frame.
- With Bellows 0.19.0 next to Mei (both Chinese mods), in one start: the game started in 14.7 s, 5
  plugins loaded, the same 229,719 tokens were decoded and the save holds the same names.

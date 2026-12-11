# Changelog

## [0.10.0](https://github.com/happy-dwarf-team/mei/compare/v0.9.1...v0.10.0) (2026-12-11)


### Features

* achievements from the localisation, Chinese in pinyin order ([#120](https://github.com/happy-dwarf-team/mei/issues/120)) ([8baa72f](https://github.com/happy-dwarf-team/mei/commit/8baa72fc42fed3e456f03b0901483c4b1c864418))
* chinese and pinyin search in the ledger and message settings ([#123](https://github.com/happy-dwarf-team/mei/issues/123)) ([14e5dee](https://github.com/happy-dwarf-team/mei/commit/14e5dee872fd3b911ac370b1309b8afe8723ba6b))
* draw a character no font has from a system font onto the font's page ([#122](https://github.com/happy-dwarf-team/mei/issues/122)) ([de1295e](https://github.com/happy-dwarf-team/mei/commit/de1295e4fda9d0e8257a156fa45111401673baf4))
* draw Mei's fonts from system fonts at run time ([#125](https://github.com/happy-dwarf-team/mei/issues/125)) ([4766b43](https://github.com/happy-dwarf-team/mei/commit/4766b434e098712db0042c5ffad8bc58aea39b9f))
* keep the game's own fonts without a CJK translation ([#112](https://github.com/happy-dwarf-team/mei/issues/112)) ([58f229a](https://github.com/happy-dwarf-team/mei/commit/58f229a10526494928c513eaa1c7f935b95de059))
* map name size setting ([#118](https://github.com/happy-dwarf-team/mei/issues/118)) ([9d38c42](https://github.com/happy-dwarf-team/mei/commit/9d38c42efc2881b6f79119fd3773e439fa112152))
* map names drawn from distance fields, sharp at any zoom ([#130](https://github.com/happy-dwarf-team/mei/issues/130)) ([20b2d6b](https://github.com/happy-dwarf-team/mei/commit/20b2d6bcfc5296f83e6637d5571e08769dd40bf9))
* mark a selection across Arabic and Latin text where its letters stand ([#139](https://github.com/happy-dwarf-team/mei/issues/139)) ([7173f2b](https://github.com/happy-dwarf-team/mei/commit/7173f2bbf4815f313da86188c65d052b4fdec515))
* **names:** family names first for East Asian, Manchu and Hungarian people ([#119](https://github.com/happy-dwarf-team/mei/issues/119)) ([29e2787](https://github.com/happy-dwarf-team/mei/commit/29e2787ff912a61a6d2f2ee93e779835ca11c4cc))
* put the input method's windows at the caret and keep its keys from the game ([#111](https://github.com/happy-dwarf-team/mei/issues/111)) ([a08ae08](https://github.com/happy-dwarf-team/mei/commit/a08ae08df696a9e0c43d79a53edfc6bb355278c6))
* sharp text above UI scale 1 for Mei's fonts ([#126](https://github.com/happy-dwarf-team/mei/issues/126)) ([f2c2a1a](https://github.com/happy-dwarf-team/mei/commit/f2c2a1aa852d625e89437656ccb3006cc84388be))
* show Arabic, Hebrew, Devanagari and other joined scripts ([#138](https://github.com/happy-dwarf-team/mei/issues/138)) ([7732fe9](https://github.com/happy-dwarf-team/mei/commit/7732fe92a530ecdb65c720e07c6f19e8ea5c83bf))
* stand one-character map names upright ([#117](https://github.com/happy-dwarf-team/mei/issues/117)) ([4e575be](https://github.com/happy-dwarf-team/mei/commit/4e575be1fc474a474dfd81ea48bd66713761c628))


### Bug Fixes

* cut unit names and idea labels on whole characters and read mixed text by character ([#124](https://github.com/happy-dwarf-team/mei/issues/124)) ([8b1d388](https://github.com/happy-dwarf-team/mei/commit/8b1d388f011ec1f579323bb9900285cf7627a719))
* do not crash on a button's text with an icon ([#136](https://github.com/happy-dwarf-team/mei/issues/136)) ([403a5c8](https://github.com/happy-dwarf-team/mei/commit/403a5c88aaef15e363af323a5f01c178361d4a2d))
* edit names in mixed encodings by character and keep damaged old names ([#132](https://github.com/happy-dwarf-team/mei/issues/132)) ([36262cc](https://github.com/happy-dwarf-team/mei/commit/36262cc67f7ce9390e9bdba1a8156b1171f2811c))
* **fonts:** keep a shared font page's lines out of error.log ([#129](https://github.com/happy-dwarf-team/mei/issues/129)) ([cd5fe23](https://github.com/happy-dwarf-team/mei/commit/cd5fe23c82b6e0e51862bb6b3aff916b865ec345))
* **fonts:** keep text with old font files or a missing font ([#131](https://github.com/happy-dwarf-team/mei/issues/131)) ([d2ff139](https://github.com/happy-dwarf-team/mei/commit/d2ff139f39034638e3c3d50ec3c91dcbfac99c0c))
* read the EU4DLL names of scripts saved in UTF-8 ([#137](https://github.com/happy-dwarf-team/mei/issues/137)) ([600d7c7](https://github.com/happy-dwarf-team/mei/commit/600d7c7ab190821d1ed6ea44a8b0281ad5bdd3a8))
* show long names in one-row fields and keep words whole in the country history ([#134](https://github.com/happy-dwarf-team/mei/issues/134)) ([c94ce79](https://github.com/happy-dwarf-team/mei/commit/c94ce79e7e3109d6aa8083f716f8d3bc5492678f))


### Performance

* one glyph set per font page instead of per font ([#115](https://github.com/happy-dwarf-team/mei/issues/115)) ([3ebc51b](https://github.com/happy-dwarf-team/mei/commit/3ebc51beb1d5a4ff45a969711ed68741f8849e2d))
* read a font file once for all the fonts that use it ([#135](https://github.com/happy-dwarf-team/mei/issues/135)) ([fcb8219](https://github.com/happy-dwarf-team/mei/commit/fcb82191eb44f28b1e7c2758878efed37adf4e72))

## [0.9.1](https://github.com/happy-dwarf-team/mei/compare/v0.9.0...v0.9.1) (2026-11-30)


### Bug Fixes

* Long events in Chinese, Japanese or Korean no longer leave the lower part of the window empty and push the options below the screen: the window is now as tall as the text it shows. Reported with the Anbennar Chinese translation. ([#97](https://github.com/happy-dwarf-team/mei/issues/97)) ([e253482](https://github.com/happy-dwarf-team/mei/commit/e253482e49249991be96f03affd1fa469411c2d0))
* On the GOG builds, `anvil.log` no longer warns about the Steam Rich Presence call, which those builds do not have; nothing changes in the game. ([#96](https://github.com/happy-dwarf-team/mei/issues/96)) ([cf65c7a](https://github.com/happy-dwarf-team/mei/commit/cf65c7a8c23ef16f317040b940ac3ac5972a1369))
* For modders: `symbols.toml` no longer lists a speed-key hook Mei does not use, which current `anvil check --exe` rejects; nothing changes in the game. ([384bc2a](https://github.com/happy-dwarf-team/mei/commit/384bc2abd14ef647da184ccd508a693ace1243f5))


### Build

* Mei now needs Anvil 1.10 or newer (was 1.9); nothing else changes for players. ([#91](https://github.com/happy-dwarf-team/mei/issues/91)) ([3399c29](https://github.com/happy-dwarf-team/mei/commit/3399c295e19ed98c30dac526dfb6541f6675530b))
* Built with the Anvil 1.27.0 SDK. ([#98](https://github.com/happy-dwarf-team/mei/issues/98)) ([6fb0bbe](https://github.com/happy-dwarf-team/mei/commit/6fb0bbea1a9fc65d7c1c108218a201b2fe5b70bd))

## [0.9.0](https://github.com/happy-dwarf-team/mei/compare/v0.8.1...v0.9.0) (2026-11-18)


### Features

* log settings that do nothing as set ([#82](https://github.com/happy-dwarf-team/mei/issues/82)) ([d7d804e](https://github.com/happy-dwarf-team/mei/commit/d7d804ee74eca9774bb8c761dd4100f8ff930e20))


### Bug Fixes

* count only localisation values in the import's rejected count ([#80](https://github.com/happy-dwarf-team/mei/issues/80)) ([79e5ef0](https://github.com/happy-dwarf-team/mei/commit/79e5ef00e120668815c375346772be20d493cd02))
* count unbound fonts in an atomic counter ([#81](https://github.com/happy-dwarf-team/mei/issues/81)) ([8ba6e48](https://github.com/happy-dwarf-team/mei/commit/8ba6e480dc763bc4a0e5d20c3bc995becd091e8e))
* draw the plain letter for Latin letters a font lacks ([#83](https://github.com/happy-dwarf-team/mei/issues/83)) ([a911b20](https://github.com/happy-dwarf-team/mei/commit/a911b2052c7865aef6c448b7feca72c42e9c863b))
* keep the game's line breaks for Windows-1252 letters from à to ÿ ([#78](https://github.com/happy-dwarf-team/mei/issues/78)) ([7a063cb](https://github.com/happy-dwarf-team/mei/commit/7a063cb77ec0285bd3c018a16a2e5b1be5a7a89c))
* let the Paradox launcher see the Workshop item as made for 1.37 ([#87](https://github.com/happy-dwarf-team/mei/issues/87)) ([f8e1adc](https://github.com/happy-dwarf-team/mei/commit/f8e1adc7bd8b3ed851722d49dc961ef5d29f6a3b))

## [0.8.1](https://github.com/happy-dwarf-team/mei/compare/v0.8.0...v0.8.1) (2026-11-15)


### Bug Fixes

* read the Korean Language Mod's own date words ([#73](https://github.com/happy-dwarf-team/mei/issues/73)) ([502a0d3](https://github.com/happy-dwarf-team/mei/commit/502a0d3bc379a38688bb48c3ff42c332b9ce1b9a))

## [0.8.0](https://github.com/happy-dwarf-team/mei/compare/v0.7.1...v0.8.0) (2026-11-12)

### Features

* With Anvil 1.20 or newer, Mei's settings and description show in eight languages, Chinese, Japanese and Korean among them; the texts are drafts that native speakers have not checked yet. ([#65](https://github.com/happy-dwarf-team/mei/issues/65)) ([7f94cbb](https://github.com/happy-dwarf-team/mei/commit/7f94cbbe97d615dfa36d3f178eb311fa68f61c56))

## [0.7.1](https://github.com/happy-dwarf-team/mei/compare/v0.7.0...v0.7.1) (2026-11-11)

### Performance

* Mei's fonts take half the space. Its interface font atlases are now stored compressed (BC3, the format the Chinese Language Mod uses for its own fonts) instead of uncompressed, so they take about 67 MB instead of 139 MB on disk and in the Workshop download. When the game draws Mei's interface fonts, it holds about 61 MB less memory in the main menu and 73 MB less on the map (7 starts each). The text looks the same: side by side at 2–3× zoom, Chinese, Japanese, Korean and Latin text matched, with under 0.1% of pixels off by more than 16 of 255. With the Chinese Language Mod, which brings its own fonts, Mei draws none of these atlases and nothing changes; with the Korean mod it draws two of them, and text and memory were the same with both formats. Tested on Steam 1.37.5. The start time was not measured closely enough to show a difference. ([#62](https://github.com/happy-dwarf-team/mei/issues/62)) ([cccadfe](https://github.com/happy-dwarf-team/mei/commit/cccadfe448287daf925b409baa132d2fd02f3d2d))

## [0.7.0](https://github.com/happy-dwarf-team/mei/compare/v0.6.0...v0.7.0) (2026-11-10)

### Features

* Plugins that write their own text into the game, such as map mode names from Anvil's `anvil-map` and the tooltip lines of `anvil-script` effects, now learn from Mei that the game shows text in UTF-8, so Chinese, Japanese and Korean names from those plugins come out right instead of garbled. Before, with no way to ask, they wrote Windows-1252 even with Mei on. For plugin authors this is the new service `mei.text` (version 1, header `mei_text.h`). Nothing changes for players without such plugins. Tested in the lab on Steam 1.37.5: Anvil lists the service at start. Not checked in the game yet: a plugin reading the answer and its Chinese text on screen. ([#53](https://github.com/happy-dwarf-team/mei/issues/53))

### Performance

* Mei changes the case of a text in one call instead of one call per letter. The game lowers and uppers short texts all the time, and Mei used to handle each letter on its own: about 10,000 letters a frame in a game with the Chinese translation mods. In the lab, on the same walk through the menu, a new 1444 game, an event, the province finder and the load dialog, Mei's calls for this went from 298 million to 23 million, and the texts looked the same. The main thread's time per frame on the paused map went from 4.40 to 4.26 ms, a small gain about the size of the spread between runs. Tested on Steam 1.37.5; on GOG only checked against the game's code, not in the game. ([#61](https://github.com/happy-dwarf-team/mei/issues/61))

## [0.6.0](https://github.com/happy-dwarf-team/mei/compare/v0.5.0...v0.6.0) (2026-11-09)

### Features

* Dates and the titles of battles, sieges and occupations follow the word order of a Chinese, Japanese or Korean translation, as EU4DLL shows them. The top bar shows `1719年3月17日` instead of `17 3月 1719`, month and year read `1447年4月`, and a battle is `Medine战役` instead of `战役 Medine`. Korean gets `1444년 11월 11일` and a space before the title word. The new setting `cjk_dates` (on) turns it off. Tested in the lab on Steam with the Chinese translation mod: the top bar, two battle titles and a siege title. Not tested yet: Korean in game, and GOG in game. ([#52](https://github.com/happy-dwarf-team/mei/issues/52))

## [0.5.0](https://github.com/happy-dwarf-team/mei/compare/v0.4.0...v0.5.0) (2026-11-09)

### Features

* Save names keep Chinese, Japanese and Korean characters. Before, the game turned each such character into one Latin letter, so the Ottomans' (奥斯曼) default save with a Chinese translation mod was `aaa1444_11_11.eu4`. Now the name stays as the game shows it, for example `俄罗斯1719_03_17.eu4` for Russia, and the save and load menus show and load such names. The new setting `utf8_save_names` (on) turns it off. Saves named this way show garbled names in a game that uses EU4DLL, and a multiplayer group should switch together. Tested in the lab on Steam with Chinese translation mods: the load menu lists and loads a Chinese-named save, and saving over it asks first and writes the UTF-8 name. Not tested: ironman, and GOG in game. ([#51](https://github.com/happy-dwarf-team/mei/issues/51))

## [0.4.0](https://github.com/happy-dwarf-team/mei/compare/v0.3.2...v0.4.0) (2026-11-09)

### Features

* Mei runs on the GOG build 1.37.5.0, the version GOG Galaxy installs when you roll EU4 back. On that build it loads with Anvil 1.15.0 or later, which knows the build. Tested in the lab on a copy of a GOG 1.37.5.0 install together with Bellows, Tongs and Hamweard. ([#46](https://github.com/happy-dwarf-team/mei/issues/46))

### Bug Fixes

* Steam friends see your country's name in your Steam status as you see it in the game. Before, a Chinese, Japanese or Korean name from a translation mod showed up as Latin letters such as `å¤§æ˜Ž`. Steam only; GOG has no Steam status. Checked in the lab that the game's call goes through Mei; the status itself was not looked at from a friend's account. ([#49](https://github.com/happy-dwarf-team/mei/issues/49))
* Text the game strips of colour, such as the name of a hired mercenary company and some tooltips, no longer loses half of a Chinese, Japanese or Korean character or keeps a stray byte after an English coloured name. This follows the fix in EU4 Unicode Patch 0.1.16, which Mei now builds on. ([#50](https://github.com/happy-dwarf-team/mei/issues/50))

## [0.3.2](https://github.com/happy-dwarf-team/mei/compare/v0.3.1...v0.3.2) (2026-11-09)


### Bug Fixes

* end a line after the glyph where the rules allow a break ([#47](https://github.com/happy-dwarf-team/mei/issues/47)) ([eed4052](https://github.com/happy-dwarf-team/mei/commit/eed40522ad4d225a6e275d18de274f6b0b288fc8))

## [0.3.1](https://github.com/happy-dwarf-team/mei/compare/v0.3.0...v0.3.1) (2026-11-08)


### Bug Fixes

* centre and wrap text with characters ending in a format byte ([#40](https://github.com/happy-dwarf-team/mei/issues/40)) ([8982797](https://github.com/happy-dwarf-team/mei/commit/8982797b1e58cf277befb836a2d0d8fe792f5d73)), closes [#38](https://github.com/happy-dwarf-team/mei/issues/38)

## [0.3.0](https://github.com/happy-dwarf-team/mei/compare/v0.2.0...v0.3.0) (2026-11-04)


### Features

* port the rest of the original's text editor ([#22](https://github.com/happy-dwarf-team/mei/issues/22)) ([59e4c79](https://github.com/happy-dwarf-team/mei/commit/59e4c792ca0ab2e54659d193c83bfacca2c6376c))
* read UTF-8 and EU4DLL names in scripts and saves ([#19](https://github.com/happy-dwarf-team/mei/issues/19)) ([cb4fbee](https://github.com/happy-dwarf-team/mei/commit/cb4fbee2f65e21620963353b446f7c6e8a09d865))


### Bug Fixes

* keep the text state per thread, as the original does ([#20](https://github.com/happy-dwarf-team/mei/issues/20)) ([48de8f7](https://github.com/happy-dwarf-team/mei/commit/48de8f751752205c919acc31c49ab93115795cdc))

## [0.2.0](https://github.com/happy-dwarf-team/mei/compare/v0.1.0...v0.2.0) (2026-11-03)


### Features

* run on the GOG build 1.37.5.2 ([#15](https://github.com/happy-dwarf-team/mei/issues/15)) ([a3dc709](https://github.com/happy-dwarf-team/mei/commit/a3dc709f7b6dd0513f0398fd6116200a01eac281))

## 0.1.0 (2026-11-02)


### Features

* decode UTF-8 in the map label blocks ([#4](https://github.com/happy-dwarf-team/mei/issues/4)) ([2ccc09f](https://github.com/happy-dwarf-team/mei/commit/2ccc09f63da68c681981991ee09d5fbf6e37e335))
* draw UTF-8 text with the game's fonts ([#2](https://github.com/happy-dwarf-team/mei/issues/2)) ([581a890](https://github.com/happy-dwarf-team/mei/commit/581a890d9a2be9cde7814f64b2ef0b4ba53ec33c))
* keep fonts' glyphs above U+00FF ([#3](https://github.com/happy-dwarf-team/mei/issues/3)) ([c03c822](https://github.com/happy-dwarf-team/mei/commit/c03c822876921dae87783cd485738e63895e56e9))
* port the original's localisation import, off by default ([#1](https://github.com/happy-dwarf-team/mei/issues/1)) ([54a9d3f](https://github.com/happy-dwarf-team/mei/commit/54a9d3f12067f16a4c2ce1bbc3c0cc6d88ae8e80))
* release as Mei, with a Steam Workshop mod ([#7](https://github.com/happy-dwarf-team/mei/issues/7)) ([0d3574c](https://github.com/happy-dwarf-team/mei/commit/0d3574ce7c0fc5351a25fd5a86f44066f18bf6d1))
* start the Anvil port of EU4 Unicode Patch with its search ([565ba4a](https://github.com/happy-dwarf-team/mei/commit/565ba4ae9e9c61495cf9fa0c0d6fc07f4faa7969))
* type UTF-8 text into text fields ([#5](https://github.com/happy-dwarf-team/mei/issues/5)) ([d45f7cc](https://github.com/happy-dwarf-team/mei/commit/d45f7ccbc597bf654cf84f749d77825e41799133))
* work with translation mods without configuration ([#6](https://github.com/happy-dwarf-team/mei/issues/6)) ([f883c3b](https://github.com/happy-dwarf-team/mei/commit/f883c3b58d411ce1617a9681545839845fed03b4))


### Bug Fixes

* convert the game's windows-1252 text before the original's search ([587ab6e](https://github.com/happy-dwarf-team/mei/commit/587ab6e88a58f02c9b2c44a51e7cccb2fcb7e1a6))


### Build

* compile the original's code as C++17 and fix the plugin's log call ([633ff58](https://github.com/happy-dwarf-team/mei/commit/633ff585d4e419912d317358a88b92c3265444c4))

# How the port works

For developers. What Mei gives a player is in the [README](../README.md). The state of
each feature and the in-game tests are at the end: [State](#state), [In-game tests](#in-game-tests).

## Where it lives and why

Not a standard plugin in the Anvil repository. Anvil's design §4 keeps in the core only
what must work before any plugin loads or needs a view across all plugins, and keeps
game knowledge that only some plugins need (GUI, text) in those plugins. Standard plugins
are the few that every plugin may build on (`anvil-game`, `anvil-overlay`) or that every
player benefits from (`anvil-log-throttle`). This port is none of those:

- it changes how every text of the game is laid out, drawn and typed, which only players
  who read or write CJK (or other non-Latin) text need;
- it follows an active upstream (several releases a month) and is large: 315 symbols and
  about 170 changes;
- its licence and credit belong to the original's author.

So it is a plugin of its own, in this repository, which builds the original's text logic
from the pinned `upstream/` submodule instead of copying it. Upstream's own repository
(an Anvil target next to its proxy) stays the preferred long-term home; that needs the
author's agreement.

## What it does so far

Ten features of the original.

### Search

**Chinese and pinyin search** in the diplomacy country list
and the province finder (characters, full pinyin, initials, mixed input, one typo in long
pinyin, optional fuzzy pinyin), as the original does it:

| Symbol | The game | The plugin |
| --- | --- | --- |
| `find_country_name` `0x17061A0` | substring search of a country list entry | for the three callers the original changes (`native_search.cpp`), the original's matching; every other caller gets the game's function |
| `find_province_distance` `0x171F880` | fuzzy distance in the province finder | the same for its two callers |
| 10 × `search_lower_call_*`, 9 × `search_unaccent_call_*` | lower-case and strip Latin-1 accents from search keys in place, which breaks UTF-8 | NOPs, as in the original; the original's matching is case- and accent-insensitive itself |

The original's search rejects text that is not UTF-8. Without the localisation import
the game's names are Windows-1252, and the typed query always is (the editor and IME are
not ported), so `src/game_text.cpp` decodes text that is not valid UTF-8 as Windows-1252
before it reaches the original's code; valid UTF-8, such as an imported name, passes
unchanged.

### Localisation import (`utf8_localization`)

The game reads its localisation files as UTF-8 and converts every value to Windows-1252
before it stores it; a character without a Windows-1252 form becomes `?`, which is why
Chinese, Japanese and Korean translations cannot load. The original replaces that
function (`src/localisation.cpp`):

| Symbol | The game | The plugin |
| --- | --- | --- |
| `import_legacy_localization` `0x16FD650` | converts key and value to Windows-1252 (`0x17059E0`), then registers them | valid UTF-8 is registered as it is, EU4DLL escapes of old translation packs are decoded to UTF-8, anything else is rejected and logged (the first 20, then only counted) |
| `parse_utf8_yaml` `0x16FC3D0` | parses a localisation file | a valid UTF-8 file without the signature gets one in a copy, as in the original |
| `register_imported_text` `0x16FA8D0` | the game's registration of one value | called by the plugin, not changed |

At the main menu the plugin logs how many values it kept, decoded and rejected.

### Script and save lexer (`utf8_scripts`)

The game reads scripts and saves byte by byte, so UTF-8 passes through its lexer as it is,
except for a signature, which it takes as the start of the first token. EU4DLL translation
packs keep their names in scripts as escapes, and old saves hold them too, so a
supplementary translation mod showed garbage in place of rulers, capitals and provinces
([the test](#in-game-test-of-the-script-and-save-lexer)). As in the original (`src/script_lexer.cpp`):

| Symbol | The game | The plugin |
| --- | --- | --- |
| `construct_script_file` `0x170CD10`, `construct_script_file_mode` `0x170CA20`, `construct_script_stream` `0x170D1D0` | opens a script | a UTF-8 signature at the start is skipped |
| `read_legacy_script_token` `0x170E700` | reads one token of a script or a text save | a text token with EU4DLL escapes becomes UTF-8 in the token's buffer of 512 bytes; other tokens, and Windows-1252 names, stay as they are |
| `read_legacy_binary_token` `0x170EBF0` | reads one token of a binary save | the same for strings |

A byte scan comes before the original's import, as the game reads millions of tokens and
few have an escape. As in the original, a token that cannot be decoded ends the file or
save for the game, and the log says which (none in the tests). At the main menu and at each
session the plugin logs how many tokens it decoded.

**Ironman, multiplayer and saves.** Only the text of names changes: two new games with the
same seed, with and without `utf8_scripts`, gave saves whose 1.6 million lines differ in
names alone ([the test](#in-game-test-of-the-script-and-save-lexer)), with the same count of random numbers. Files are not touched, so the
game's checksum stays. So `utf8_scripts` stays on in ironman with the rest of the plugin
(`affects_gameplay = false`). A save written with it holds these names in UTF-8, which a
game without Mei shows as Latin-1 letters. In multiplayer every player needs the same mods
anyway; a player without Mei sees such names wrongly. Whether names can ever feed the
game's checks for desynchronised games is not checked (no multiplayer session was run).

### Text drawing (with `utf8_localization`)

The game walks text byte by byte and takes each byte as the index into its font's 256
glyphs, so without these blocks UTF-8 accents show as two wrong letters ("Ã–stra
GÃ¶taland", [the test before them](#in-game-test-of-the-localisation-import)). 36 of the
original's per-glyph blocks (`text_hooks.asm`, `layout_hooks.asm`, `popup_hooks.asm`) are
Anvil block replacements in `src/text_blocks.cpp`, each doing what the original's stub
does with registers, flags and continuations:

| Game routine | Blocks |
| --- | --- |
| main text `0x15988E0` (labels, lists, tooltips) | copy, measure, format, draw, two icon ends, the 32000-byte input limit |
| button text `0x1596660` | copy, format, measure, advance, draw format, draw, two icon ends |
| width routines `0x159B470`, `0x159B7C0`, `0x159EC30`, `0x159F510` | format, measure, split, advance, icon end |
| popup text `0x159C600` | copy (3), format, measure, advance, draw format, draw, icon end |

They take one UTF-8 character and its glyph instead of one byte (`src/text_drawing.cpp`).
A character above U+00FF is drawn from the font's own glyph for it when the font has one
(below); otherwise from the font's glyph at its Windows-1252 byte (U+2013 at 0x96, where
the game's fonts hold it), or `?`, as the game itself shows it. The index the game's code
sees after a block (kerning) is always that byte, never above 0xFF, so the original's
blocks for its own glyphs (shaped paragraphs, atlas pages and kerning above U+00FF) are
not needed. Text that is not UTF-8, such as Windows-1252 names from scripts and saves,
stays one byte per glyph, so both encodings draw side by side. The decoder is the
plugin's own: the original's throws a C++ exception on every byte that is not UTF-8,
which here would be every accented name of a save in every frame.

The game ends a line only after a glyph whose height field is 0, a space, and moves the
glyphs after it to the next line, so a Chinese or Japanese paragraph has nowhere to break;
a long one (the 1444 bookmark's description in a Chinese translation) crashed the game in
the lobby, with or without this plugin
([the test](#in-game-test-with-translation-mods)). Three more blocks of the original
(`main_wrap_hook`, `button_wrap_hook`, `popup_wrap_hook`) let a line also end after any
glyph where Unicode's line breaking rules allow a break after it (UAX #14 through the
original's `formatted_text.cpp`, so not before a comma, a full stop or a closing bracket,
and not after an opening one). The original's main and button blocks ask the rules about
the break before a character above U+00FF, while the game puts the break after it, so a
line could start with ，or 」 and end with 「; Mei asks about the break after the glyph in
all three. Text without a character of three or more bytes keeps the game's breaks and
costs nothing.

The game's routine that strips colour markers (`construct_colorless_text` `0x17046A0`) works
byte by byte: it drops a 0xA7 byte and the byte after it. In UTF-8 that is the
last byte of a character such as 大 or 控 and the first byte of the next one, and of a
marker `§Y` it leaves the 0xC2, so a stripped name showed stray letters or broken text
(mercenary company names, institution tooltips, the game set-up's names, `/save`). As in
the original (v0.1.16, `native_color_strip.cpp`), the plugin replaces the function: whole
markers go, every other byte stays, single-byte markers of the game's own text too.

### CJK fonts

The game's font loader drops every glyph above U+00FF (`font_codepoint_limit`), and the Steam
1.37.5 fonts have none. As in the original, the limit becomes U+10FFFF together with the
loader's lookup, allocation and store blocks (`font_hooks.asm`) and the original's glyph
registry (`glyph_registry.cpp`), which keeps those glyphs apart from the font's table of
256 (alone, the limit would let the loader write past it); `destroy_font_table` releases
them. So a font that holds Chinese, Japanese or Korean glyphs on its one texture page
draws them with the game's own renderer. The texture file limit goes from 16 to 64 MiB,
as in the original (`texture_file_limit`): EU4DLL translation packs and Mei's own fonts
have larger textures.

Translation mods made for EU4DLL bring such fonts and keep them. Where the game would load
one of its own fonts instead, Mei's mod has an atlas of the same size from Source Han
Sans (about 13,000 characters; [`fonts/README.md`](../fonts/README.md)), and the hook on the
font loader's entry (`load_font_atlas`, `src/fonts.cpp`) puts its path in place, as the
original does with its own atlases. A font that a mod supplies is never replaced, also
without CJK glyphs: Korean packs that need no DLL draw Hangul from pairs of Latin-1 glyphs
of their own fonts (`bundled_fonts`, on by default).

The original instead draws the game's fonts at start-up from the system's fonts and adds
missing glyphs while the game runs (texture uploads and D3D9 hooks); that is not ported.
Its `fontpack` tool (built here) and `tools/make-font-mod.py` still make a test mod's
fonts from the system's fonts.

### Map labels (with `utf8_localization`)

Country names on the map come from the localisation and go through their own routines.
15 of the original's map blocks (`map_hooks.asm`) decode them as the text blocks do, and two hooks
replace the case change:

| Game routine | Blocks |
| --- | --- |
| province labels `0x159DA60` | copy, measure, draw |
| the label fit `0x159E510` | format, measure, icon end |
| country labels along their curve `0xFD3850`, `0xFD5B70` | draw, character count (the letter spacing divides by characters, not bytes), spacing, advance |
| letter spacing `0xFD7200` | copy, glyph, gap end, last character, vertex count |
| case change of label text `0x14BA7F0`, `0x15503F0` | upper and lower case of ASCII letters only, as in the original (the C runtime's byte-wise change would alter UTF-8 bytes); the original replaces the loop body with a block per byte, Mei hooks both functions whole (mei#61) |

As for the interface, the original's whole-label shaping, atlas page tags and kerning for
characters above U+00FF are not ported. Mei's map atlas (for Mapfont and tahoma_60) is
black, as the map shader takes the atlas colour.

### Text input (`utf8_input`)

SDL hands the game each typed or IME-committed text as UTF-8; the game keeps only what its
conversion allows, so Chinese, Japanese and Korean never reach a text field. As in the
original (`src/text_input.cpp`):

| Symbol | The game | The plugin |
| --- | --- | --- |
| `input_block` `0x1569F91` | per-byte handling of SDL's text event | the original's `dispatch_utf8`: the whole text as one tagged event on the game's queue; continues at `input_return` |
| `consume_editor_commit` `0x15354E0` | a text field takes one character | for the queue's caller only: the whole tagged text, through the field's refused characters and the game's seven-character restriction |
| `insert_editor_commit` `0x1536B80` | inserts the field's text | for that consumer's call only: inserts the whole text |
| `editor_key` `0x15366C0`, `editor_left` `0x15384D0`, `editor_right` `0x15385A0` | Backspace, Delete and the arrows step by byte | in a field whose text is UTF-8, they step by grapheme; Ctrl+A selects all, Ctrl+Z and Ctrl+Shift+Z undo and redo, up and down move between rows (the original's `editor_key` and `editor_arrow` without its shaped paragraphs and IME state; `native_editor_text.cpp`) |
| `editor_selection` `0x153B170` | keeps a selection in bytes | takes in every grapheme it touches, whichever way it runs |
| `editor_point` `0x15361F0` | a click lands on a byte | on the nearest grapheme boundary |
| `paste_editor_clipboard` `0x1539240` | pastes what Windows-1252 has | the clipboard's UTF-8 as one commit, through the field's refused characters |
| `filter_editor_text` `0xB19590` | takes refused Latin-1 bytes out of the text, also out of UTF-8 sequences | for the field's two calls, takes out whole characters |
| `editor_fit_block` `0x1536E51` | drops a text's last byte when it does not fit | drops its last grapheme |
| `editor_width_fit` `0x1537210`, `editor_word_break` `0x1539820`, `construct_editor_space_row` `0x1539620` | fit and wrap a row by bytes | in whole graphemes |
| `prefix_assign_block_*` (three calls of `std::string` assign) | cut a text at a byte limit | at the last whole grapheme. The original hooks the assign itself, which has 17,000 call sites; Mei replaces the three calls |
| `destroy_editor` `0x1533D90` | destroys a field | forgets its undo history |
| `focus_editor_ime_rect` `0x1535250`, `blur_editor_ime_rect` `0x15353F0`, `hide_editor` `0x15340A0`, `show_native_ime_candidates` `0x1764940` | focus, and SDL's window messages | the game's dispatch consumes Ctrl+Shift+Z before a field sees it, so Ctrl+Z with or without Shift is taken from the window's messages while a field has the keyboard (the original's path, without its IME state) |

`insert_editor_commit` also records the undo step and puts the caret on a grapheme boundary
after a commit, as in the original. Fields with text that is not UTF-8 (a Windows-1252 name)
keep the game's handling. The temporary editors of tooltips and the lobby's chat (two more
call sites) are left alone, as in the original. There is no word step on the keyboard to
port: the game's key handler has none, and word breaks are the soft wraps above.

As in the original, SDL's IME set-up skips the UI-less TSF manager (`sdl_ime_ui_less`),
which would ask the game to draw the candidates itself, so the IME's own candidate window
shows (not checked with a real IME).

Not ported yet: the composition display, how it works with Anvil's overlay, which takes
text input too, and the original's selection boxes, which only shaped paragraphs and fields
of several rows need.

### Dates and combat titles (`cjk_dates`, with `utf8_localization`)

The game builds dates and titles in English order ("11 November 1444", "Battle of Varna"),
and a translation mod changes only the words, so a Chinese one read "11 11月 1444" and
"战役 瓦尔纳". The long date of the localisation (`LONG_EU3_DATE_STRING`) is a translation's
own: the Chinese mod already writes `$YYYY$年$MONTH$$DD$日`. For the rest, `src/cjk_format.cpp`
puts the words in the translation's order, and takes the language from the words: a month
that ends with 月 is Chinese or Japanese (the original's `localized_format.cpp`), one that
ends with 월 Korean; a title's prefix in Han or kana is Chinese or Japanese, one in Hangul
Korean. Anything else keeps the game's text. The Korean Language Mod (2714934430) writes no
Hangul: its fonts draw Hangul from Latin-1 letters, so its 년, 월 and 일 are `¥ÀÒ`, `±ÈÖ` and
`±ÎÖ`. A month that ends with its `±ÈÖ` is Korean too, and the date takes the mod's year and
day words.

| Symbol | The game | The plugin |
| --- | --- | --- |
| `topbar_date_call_1432256` | the date's text with "d w mw w y" for the top bar | "1444年11月11日" or "1444년 11월 11일" (the original picks this call by its return address) |
| `end_of_month_date_call_6e5cef`, `month_year_date_call_6e61b9` | `operator+` of a month ("4月 ," or "4月 ") and a year in the date's end-of-month and long month-and-year texts (`0x6E5CEF`, `0x6E61B9`) | "1447年4月" or "1447년 4월" (the original's two calls) |
| `claim_strength_date_call_a52956`, `rebel_date_call_12ba0e6`, `game_setup_date_call_1133a58` | the same join in a claim's strength, the rebels' outliner entry and the game set-up | the same; EU4DLL changes these three too |
| `format_localized_battle_title` `0x23A900` | the combat's title: `BATTLE_OF`, `SIEGE_OF` or `OCCUPATION_OF`, a space and the place | place first: "瓦尔纳战役", "君士坦丁堡围攻", "北京占领", "바르나 전투" |

The original turns only the titles 之战 and 之围 round and leaves occupations; the current
Chinese translation (2976470733) writes 战役, 围攻 and 占领, and EU4DLL turns every title round,
so Mei does as EU4DLL for any Chinese or Japanese prefix and adds the Korean order with a space.
The place is read as the original reads it (the combat's location at +0x30, its template at +0x28
and the name there at +0x10).

### Save names (`utf8_save_names`)

The game turns a save's name into Latin letters before it builds the file name
(`transliterate_save_path` `0x1705180`): it replaces the
lead byte of each UTF-8 character by a letter and drops the rest, so the Ottomans of a
Chinese translation (奥斯曼) got `aaa1444_11_11.eu4`, and different countries could get the
same file name. As in the original:

| Symbol | The game | The plugin |
| --- | --- | --- |
| 7 × `save_transliterate_call_*` | transliterate the name in the in-game save and load menus, the ironman dialog and the front end's selection and confirmation | NOPs; the name is UTF-8 already. The three calls of v0.1.16 keep a chosen Chinese save's name when it is overwritten |
| `save_path_transliterate_call_5ca246` | the builder of a save's full path transliterates it | redirected: a path that starts with `save games/` and is valid UTF-8 stays, any other goes to the game's function (the original picks this call by its return address `0x5CA24B`) |

The game's other callers of the function (the save folder, settings, the multiplayer view,
the nation designer, the idler's name, the set-up's control sequences) keep it, and so does
the file system's own check of illegal characters. EU4DLL names save files in UTF-8 too.

### Steam Rich Presence (with `utf8_localization`)

The game converts the Rich Presence text it hands Steam (the country played, say) from
Windows-1252 to UTF-8, so a name that the localisation import keeps in UTF-8 reached Steam
friends converted twice, as Latin-1 letters. The original hooks the conversion and changes
only the call whose return address is the Steam one (`native_steam_presence.cpp`); Mei
redirects that call alone:

| Symbol | The game | The plugin |
| --- | --- | --- |
| `presence_conversion_call_a901fe` | calls `convert_steam_presence` `0x1706010` on the Rich Presence text | the original's `construct_steam_presence`: valid UTF-8 is assigned as it is (through `assign_editor_prefix`, the game's `std::string` assign), anything else goes through the game's conversion |

The game's other caller of the conversion keeps it. The GOG builds have no Steam Rich
Presence: the call and the function are declared absent there.

`symbols.toml` declares every address of the original (91 blocks with their 113
continuations, 57 functions, 29 byte patches), the call site of the Rich Presence text, the game functions the plugin calls
(`register_imported_text`, `repeat_text`, `append_text`), the copy buffer of the main
text routine and the game's operator new (values of their blocks' bytes), generated by `tools/gen-symbols.py` from the
original's hook tables, so that later features only add changes. `anvil check . --exe`
passes on the Steam `eu4.exe` (SHA-256 `9AD3EFE1…D771A`); `symbols.lock` is committed.

## Next steps

What is left, in the original's order from the lab's analysis; none of it is ported. The
first step of that order, the lower-case block's cost, is done: Mei hooks the case functions
whole (mei#61, "Map labels" above).

1. **The original's own font atlases** (in place of Mei's fixed ones): at start-up it
   draws its atlases with DirectWrite from the system's fonts (`font_atlas_assets.cpp`),
   adds glyphs that are missing while the game runs into the
   reserved part of the texture (`native_font_atlas.cpp`, the texture synchronisation and
   the D3D9 hooks: Reset, CreateTexture, CreateVertexBuffer, SetTexture, DrawPrimitive,
   DrawIndexedPrimitive, SetStreamSource, with Reset chained after Anvil's overlay), tags
   glyph vertices with their page (the page blocks) and splits draws by page. The
   original writes its atlases into the game folder; here they belong in the plugin's data
   folder, which the game reads only once it is mounted (`PHYSFS_mount`, exported by
   `eu4.exe`). Then every character has a glyph, in the shapes of the player's own
   script, and the text blocks can give a character above U+00FF its own index, as the
   original does, with its shaped-paragraph and kerning blocks.
2. **The IME**: the composition display and how it works with Anvil's overlay, which also
   takes text input; then a test with a real IME (Microsoft Pinyin, Microsoft IME for Japanese and Korean). After this the typed query
   is always UTF-8 and the Windows-1252 conversion of `src/game_text.cpp` can go.

The original's code is built as C++17, as in its own build (`u8""` literals are `char`
there); the plugin itself is C++20.

## State

| Step (plan in the EU4 engine lab, `docs/anvil-unicode-patch-research.md`) | State |
| --- | --- |
| Repository, licence, `plugin.toml`, `settings.toml`, CI workflow | written |
| `symbols.toml` with the original's 315 symbols but the 3 of its `=` speed-key alias, and 8 call sites | `anvil check --exe` OK |
| Search: 2 hooks, 19 byte patches | on (`search`) |
| Localisation import: 2 hooks, 1 call | on (`utf8_localization`) |
| Script and save lexer: 5 hooks | on with `utf8_localization` (`utf8_scripts`) |
| Dates and combat titles: 6 redirects, 1 hook | on with `utf8_localization` (`cjk_dates`) |
| Save names: 7 calls, 1 redirect | on with `utf8_localization` (`utf8_save_names`) |
| Text drawing: 36 blocks and 3 line break blocks | on with `utf8_localization` |
| Colour stripping by character: 1 hook | on with `utf8_localization` |
| Font loader: the U+10FFFF limit, the 64 MiB texture limit, 3 blocks, 1 hook, the glyph registry | on with `utf8_localization` |
| Mei's fonts: the font loader's entry, 5 atlases (`tools/meifonts.cpp`, `tools/build-fonts.ps1`) | on with `utf8_localization` (`bundled_fonts`) |
| Map labels: 15 blocks, and the game's two ASCII case functions replaced whole (2 hooks) | on with `utf8_localization` |
| Text input: 5 blocks, 17 hooks, the IME patch | on (`utf8_input`) |
| Steam Rich Presence: 1 call (Steam only) | on with `utf8_localization` |
| The original's unit tests (UTF-8, EU4DLL escapes, script signature, editor, search, pinyin, YAML, Rich Presence, colour stripping, dates), `tests/port_tests.cpp`, `tests/localisation_tests.cpp`, `tests/text_drawing_tests.cpp` and `tests/cjk_format_tests.cpp` | `ctest` 16/16 (Release, MSVC 2022) |
| In-game test with translation mods (3.11.2026, Anvil 1.8.0, Tongs 0.25.1) | Simplified and Traditional Chinese and Korean shown, wrapped and searched with the defaults; see below |
| In-game test of the script and save lexer (4.11.2026, Anvil 1.9.0, Tongs 0.26.0, Steam and GOG) | names of the supplementary Chinese mod shown; state unchanged but for names; see below |
| In-game test of the province finder (2.11.2026, Anvil 1.6.0, Tongs 0.24.0, Russia 1719 save, English) | the regression found on 1.11 is fixed; see below |
| In-game test of the localisation import (2.11.2026, the same conditions) | 259096 values kept in UTF-8, none rejected; see below |
| In-game test of the text drawing (2.11.2026, the same conditions) | accented localisation drawn right; no measurable cost per frame; see below |
| In-game test of CJK fonts from a mod (2.11.2026) | Chinese, Japanese and Korean drawn right in the UI and, with the map blocks, on the map; see below |
| In-game test of the text field (4.11.2026, Steam and GOG) | selection, undo, redo, paste, cut and copy by character; a field of several rows and a mouse drag not checked; see below |
| In-game test of the text input (2.11.2026) | typed Chinese, Japanese and accented text reaches the field whole and is found; IME composition not checked; see below |
| In-game test of the diplomacy country list (15.11.2026, Mei 0.8.0, Anvil 1.23.0, Tongs 0.35.0) | full pinyin, initials, mixed input and one typo find the countries in Simplified Chinese; see below |
| In-game test of the dates (15.11.2026, the same builds) | Chinese on Steam and GOG 1.37.5.2; Korean with the Korean mod only after this fix; see below |
| The rest of the original (its own font atlases, the IME composition display) | not started; see [Next steps](#next-steps) |
| Name order (a separate plugin with `affects_gameplay = true`) and the mod registry fix | not started; the mod registry fix decides which mods load and does not belong here |

## In-game tests

### In-game test with translation mods

On 2–3.11.2026 with Anvil 1.8.0, Tongs 0.25.1 and this plugin with its default settings,
in a junction copy of the game with a private game profile (`-userdir`) that enables one
translation mod from the Workshop and a local mod with Mei's five atlases
(`gfx/fonts/mei/`); the game at 3440×1440, 145–166 frames per second in every run. Each
start went to the main menu and the single-player lobby; the Simplified Chinese one on
into a game (the Ottomans, 1444–1446 at speed 5).

The result for each translation mod is in the [README](../README.md#in-game-test-with-translation-mods).

- Mei's fonts replaced only the game's own: 0 font paths with the Simplified Chinese mod
  (it maps every game font to its own), 2 with the Traditional Chinese and the Korean one.
  Without a translation mod, with the original's probe localisation, they replaced all 47
  and drew the menu, the lobby and the map labels in Chinese, Japanese and Korean.
- Before the line break blocks, the Simplified Chinese mod crashed the game when the lobby
  opened: an access violation in `EOSSDK-Win64-Shipping.dll` on the main thread, with UTF-8
  text of the bookmark's description in a register, in three of three starts. It crashed
  the same way with the localisation import off (the register then held the mod's EU4DLL
  escapes) and with this plugin disabled, so it is the game's own failure on a paragraph
  without spaces; the mod's page warns that it crashes without its DLL. With the line break
  blocks the lobby opened in every start.
- Not checked: Japanese (no Japanese translation for 1.37 on the Workshop; the probe
  localisation's Japanese drew right), an IME's candidate window, and long play.

### In-game test of the script and save lexer

On 4.11.2026 with Anvil 1.9.0, Tongs 0.26.0 and this plugin's default settings, in junction
copies of the Steam 1.37.5 and the GOG 1.37.5.2 game with a private game profile: the
Simplified Chinese mod, its [supplementary mod](https://steamcommunity.com/sharedfiles/filedetails/?id=1999055990)
(EU4DLL escapes in 5,763 script files) and a probe mod with one script file in UTF-8 with a
signature, which renames two provinces. New games at 1444 with a fixed seed (`-seed`).

- **Scripts:** 229,719 script tokens decoded, none rejected, the same on both builds. Rulers,
  capitals and province names show in Chinese; with `utf8_scripts` off the ruler's name in
  the lobby shows Latin-1 letters.
- **Signature:** the probe's province 1 reads 梅迪 with `utf8_scripts`; without it the game
  drops the first entry and the province keeps its name.
- **Saves:** a text save holds the names in UTF-8, with no escape left; with `utf8_scripts`
  off the same game's save has 152,536 escape bytes. A binary ironman save written with it off
  (346,592 escape bytes) loads with it on: 29,737 tokens decoded, none rejected, in ironman
  (Mei stayed on, Tongs was suspended by Anvil as it should be).
- **State:** the saves of the two seeded games, one with `utf8_scripts` and one without, are
  1.67 million lines. After decoding the escapes, 142 lines differ: names, capitals, the file's
  own hash, and the probe's province. `multiplayer_random_count` is 163,153 in both.
- No multiplayer session was run.

### In-game test of the search

The province finder (`minimap_panel/button_goto`, "Exact matches only" off), the same queries
without the plugin, with the build before the fix (`633ff58`) and with the fix (`587ab6e`),
on 2.11.2026 with the display on (the game drew 79–83 frames per second in every run).
Screenshots, logs and conditions are in the EU4 engine lab (`docs/anvil-unicode-patch-research.md`).

| Query | Without the plugin | Before the fix | With the fix |
| --- | --- | --- | --- |
| `ostergotland` | Östergötland, Gotland, Easter Island, Shetland, Östra Götaland, Västerbotten, Ingermanland, Ostróda | Gotland, Easter Island, Shetland, Ingermanland, Vogtland, Sutherland, Teotitlan, Stargard | Östergötland, Östra Götaland, Gotland, Easter Island, Shetland, Østjylland, Västerbotten, Ingermanland |
| `MOSKV` | Moskva, Mosul, Moshi, Morea, York, Pskov, Minsk, Mokha | the same | the same |
| `götaland` | — | — | Östra Götaland, Västra Götaland, Gotland, Åland, Lolland, Vogtland, Holland, Holland |

- The cause: the original's search throws on text that is not valid UTF-8, and the
  detours caught it and dropped the candidate, so every accented province went to the end
  of the finder and every accented country left the diplomacy search (2816 and 1704
  warnings in the log of the run before the fix, none with it).
- The first test (1.11.2026) ran with the PC's display asleep. Its `MOSKV` result
  (no Moskva in the first 8) did not repeat with the display on; the accented names did.
- With the fix, the distance-ranked part of the list differs from the game's in places
  (Östra Götaland 2nd instead of 5th, Østjylland in the first 8), probably because the original's
  Latin keys fold more letters than the game's accent stripping (not checked in the game's
  code).
- Not checked yet: a comparison with the original patch itself. The diplomacy country list
  with Chinese and pinyin search is checked below.

### In-game test of the diplomacy country list

On 15.11.2026 with Mei 0.8.0, Anvil 1.23.0, Tongs 0.35.0 and the default settings, in a
junction copy of the Steam 1.37.5 game with a private game profile: the Simplified Chinese mod,
its supplementary mod and a local mod with Mei's fonts. A new game at 1444 as the Ottomans; the
country view's diplomacy tab, queries typed into `countrydiplomacyview/sort_search_edit` and
the list read from `diploopinion_list`.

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

- The list drew the matches in Chinese with their opinions; the top bar read `1444年11月11日`.
- `anvil.log` has no "search failed" warning.
- Not checked: Chinese characters typed into the field (the test sends Latin-1 text only), and
  the game's own search without Mei on the same profile.

### In-game test of the dates

On 15.11.2026 with Anvil 1.23.0 and Tongs 0.35.0, the same profiles and steps as the country
list test, the top bar's date (`speed_controls/DateText`) of a new 1444 game read by Tongs and
seen in a screenshot.

| Game | Translation | Mei | Top bar |
| --- | --- | --- | --- |
| Steam 1.37.5 | Korean Language Mod (2714934430) and Mei's fonts | 0.8.0 | `11 11월 1444`, the game's order |
| Steam 1.37.5 | the same | after mei#73 | `1444년 11월 11일` |
| GOG 1.37.5.2 | Simplified Chinese with its supplementary mod and Mei's fonts | 0.8.0 | `1444年11月11日` |

- The Korean mod has no Hangul in its files: it draws Hangul from Latin-1 letters of its own
  fonts, so its 월 is `±ÈÖ`, and Mei 0.8.0 did not see a Korean month. Mei now also reads the
  mod's 년, 월 and 일 (`¥ÀÒ`, `±ÈÖ`, `±ÎÖ`) and writes the date with them.
- Not checked in the game: a month with a year (`1447년 4월`) and Korean battle titles. The
  Korean mod writes its battle prefix in its own letters too, so Mei keeps the game's order there.

### In-game test of the localisation import

Three starts on 2.11.2026 with the conditions above (Anvil 1.6.0, Tongs 0.24.0, Russia 1719
save, English; 74–80 frames per second): the plugin's defaults, `utf8_localization` with
`search`, and `utf8_localization` alone.

- The import kept all 259096 values of the English localisation in UTF-8: none rejected,
  none with EU4DLL escapes, every file already signed. With the defaults the plugin
  changes nothing (`0 change(s)` in `anvil.log`).
- Text from the localisation is in UTF-8 in memory and drawn wrong: the province view's
  area name "Östra Götaland" reads as "Ã–stra GÃ¶taland" through Tongs, and the game draws
  "Ã– stra GÃ¶taland" and "VÃ¤stra GÃ¶taland". With the defaults it is drawn right.
- Province and capital names (Östergötland, Linköping) stay Windows-1252 and are drawn
  right: in a loaded game they come from the save and the culture name lists, which the
  game reads through its script lexer, not through the localisation.
- The province finder, "Exact matches only" off:

| Query | Defaults | `utf8_localization` and `search` | `utf8_localization` alone |
| --- | --- | --- | --- |
| `ostergotland` | the game's list (Östergötland, Gotland, Easter Island, Shetland, Östra Götaland, Västerbotten, Ingermanland, Ostróda) | the list of the search fix (Östergötland, Östra Götaland, Gotland, …) | Östergötland, Gotland, Easter Island, Shetland, Västerbotten, Ingermanland, Ostróda, Vogtland: Östra Götaland is gone |
| `MOSKV` | — | the game's list | — |
| `götaland` | — | Östra Götaland, Västra Götaland, Gotland, Åland, Lolland, Vogtland, Holland, Holland | Gotland, Lolland, Vogtland, Holland, Holland, Norrland, Värmland, Jämtland: both Götalands are gone |

So the import needs the ported search: the game's own lower-casing and accent stripping
break UTF-8 names, and the import should switch the search on with it.

### In-game test of the text drawing

Three starts on 2.11.2026 with the conditions above (63–78 frames per second): two with
`utf8_localization` and `search` (`profile = true`, closed through the game's Exit Game so
that Anvil wrote its call counts), one with the defaults.

- The area name "Östra Götaland", UTF-8 from the localisation, is drawn right in the
  province view's header and tab, in the province finder ("Östra Götaland", "Västra
  Götaland") and in the tooltip "Östergötland is located in the Östra Götaland area",
  where the Windows-1252 province name and the UTF-8 area name share one string. The
  province finder gives the same lists as before.
- The English interface shows no difference on the screens checked: the top bar, the
  outliner ("Içel"), the province view, map tooltips ("Hälsingland"), map labels.
- The blocks ran about 2,900 and 3,150 times per frame (32.3 million calls in 11,250
  frames, 18.9 million in 6,000; 85% in the main text routine). The popup blocks ran 0 times:
  the tooltips seen went through the main text routine.
- Main-thread CPU per frame on the open province view, three 30-second samples with the
  blocks (12.16, 12.28, 12.42 ms) against two without (12.08, 12.93 ms): no difference
  within the spread. Anvil's budget for a block replacement is 25 ns a call, so the
  estimate is about 0.1 ms per frame (about 1% of the main thread), not checked apart.

### In-game test of CJK fonts from a mod

Five starts on 2.11.2026 (Anvil 1.6.0, Tongs 0.24.0), each with a private game profile
(`-userdir`, the player's own profile unchanged) that enables one test mod: the original's
probe localisation (`fixtures/localisation/eu4_unicode_probe_l_english.yml`: the main
menu's buttons, FRA, CAS, ENG, TUR and others in Chinese, Japanese and Korean) and fonts
from `fontpack` (339 characters, 22 UI fonts), laid out as `tools/make-font-mod.py` does.

- With `utf8_localization`: the font loader kept 6,808 glyphs above U+00FF in 46 font
  tables; the main menu's buttons read 单人游戏 UTF8, 中文与 English, 日本語 한국어, 设置
  UTF8 (yellow, from its colour code), 退出游戏; in the single-player lobby the selected
  nation reads 奥斯曼 and the bookmark tooltip "奥斯曼 is an interesting choice during this
  period" mixes it with English, both right.
- Before the map blocks, the map label of the same country showed Latin-1 letters in
  place of 奥斯曼. With them (and the map atlas for Mapfont) the 1444 map in the lobby reads
  奥 斯 曼 along the Ottoman curve, spaced by characters, and 英格兰, 卡斯蒂利亚 and 法兰西 for
  England, Castile and France; the other labels are in English as before.
- Map label cost on the lobby's map (165 frames per second): main-thread CPU per frame
  1.49 ms with the map blocks, 1.58 ms with the build before them. In that run (about
  12,000 frames, the lobby open most of it) the map blocks ran about 2.6 million times and
  the lower-case block 46.2 million times: `0x15503F0` lowers strings byte by byte for more
  than the map (searches, string comparisons), so its block is the busiest of the plugin.
  Since lab #140 (10.11.2026) the plugin replaces that function and its upper-case twin
  (`0x14BA7F0`) whole, one call per text instead of a block per byte: in a 1444 game with the
  Simplified Chinese mods the game lowered about 10,000 bytes a frame, 95% of all the
  plugin's block calls, and main-thread CPU per frame on the map fell from 4.40 to 4.26 ms.
- Clicking the lobby's Back ended that game: it exited by itself through `ExitProcess` (Anvil
  wrote its call counts), with no crash report. The build before the map blocks does the
  same in this profile, so it is not the map blocks; why the game exits there is not known.
- Without the plugin's changes the menu is in English: the game leaves out the probe file,
  which has no UTF-8 signature (the localisation import gives it one).
- Cost at the main menu (165 frames per second): the text blocks ran about 0.2 times a frame
  there (the game keeps laid-out menu text), the font loader blocks 15,812 times while the
  fonts loaded. Main-thread CPU per frame 1.14 ms with the plugin, 0.97 and about 1.04 ms
  without: no difference that the blocks could explain at that call rate.
- Starting the private profile straight into the save (`continue=`) crashed twice in
  `pops_api.dll` (a null read, no plugin on the stack); starting it in the menu did not.
  The first start ran with the display asleep (8 frames per second) and does not count.

### In-game test of the text input

Three starts on 2.11.2026 in the same private profile and test mod (165 frames per second),
in the single-player lobby's finder (Find, the same `goto_box` as the province finder).
Text was sent as `WM_CHAR` messages to the game window (`PostMessageW`, no change of
focus), which SDL turns into the same text event an IME commit ends in; Tongs typed Latin-1.

- With `utf8_input`: 法兰 reached the field whole as UTF-8, and the finder listed 法兰西
  (France) by the Chinese search; 法xö日本 (Latin, accented and Japanese mixed) too.
- Without it the same messages left only xö in the field, in Windows-1252: the game drops
  Chinese and Japanese.
- Before the key hooks one Backspace removed one byte of 兰 (the field showed 法 and a
  broken letter). With them: Backspace removed 西 whole, Left then x gave 法x兰, Delete
  removed 兰 whole, Tongs' bä then Backspace left b, and a Latin query (bohemia) found
  Bohemia.
- Not checked: IME composition itself (the candidate window, `WM_IME_COMPOSITION` and the
  composing text in the field). A real IME commit reaches the game through
  `ImmGetCompositionString`, which a message from another process cannot fill, so it needs
  typing with an IME by hand.

### In-game test of the text field

On 4.11.2026 with Anvil 1.9.0, Tongs 0.26.0 and the Simplified Chinese mods, on the Steam
and the GOG build, in the lobby's finder. Text went to the window as `WM_CHAR`, keys through
Tongs, and Ctrl and Shift as window messages with the game thread's key state set, as Tongs
has no modifiers; the lab's clipboard was put back after each run. Both builds gave:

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
| Ctrl+V with 240 Chinese characters | 24 characters that fit the field, valid UTF-8 |

Tongs' `bä`, Backspace (b), `falanxi` (the finder's list) and the tooltip of a lobby shield,
which goes through a temporary editor, work as before.

- Before the window message hook, Ctrl+Shift+Z never reached the field: the log showed its
  Shift and Ctrl, and no Z.
- Not checked: a field of several rows (none found in the game's interface files that a player
  reaches easily), selecting with a mouse drag (window messages for it did not reach the
  game, the hooks for clicks and selections ran by other paths), and refused characters by
  hand (the original's tests cover them).

### Cost of the lexer and the text field

On 4.11.2026 on the Steam build, Anvil 1.9.0 and Tongs 0.26.0, in a new game's profile with the
files in the disk cache, 3440×1440.

| Measure | Without | With |
| --- | --- | --- |
| Start to menu with both Chinese mods (`game ready at`, median of 3, `utf8_scripts` off and on) | 31.95 s (31.3–35.0) | 32.81 s (31.3–34.4) |
| Start to menu without mods, the same arms | 25.83 s (25.7–26.9) | 25.93 s (25.7–29.2) |
| Main-thread CPU per frame on the paused 1444 map, the 0.2.0 release and this build (6 samples of 30 s in 2 starts each) | 4.31 ms (4.06–4.56) | 4.28 ms (4.09–4.77) |

The differences are smaller than the spread between starts of one arm. The lexer's hooks run
while scripts and saves load, and the text field's when a field is used or a tooltip is built,
so nothing was expected per frame.

With Bellows 0.19.0 next to Mei (both Chinese mods) the game started in 14.7 s, 5 plugins
loaded, the same 229,719 tokens were decoded and the save holds the same names (one start).

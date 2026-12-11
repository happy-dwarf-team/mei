# How Mei works

For contributors: what Mei changes in the game and where the code comes from. What a player gets is
on the [plugin's page](https://anvil.happydwarf.dev/plugins/mei/); the in-game tests are in
[testing.md](testing.md).

## Which code is EU4 Unicode Patch's?

Mei builds the text, search, pinyin, input and editor, font and layout code of EU4 Unicode Patch
(VulonLok, MIT) from the pinned `upstream/` submodule, without copying it. It does not use the
original's MinHook, MASM stubs or proxy loader: Anvil's hooks and loader take their place.
[CONTRIBUTING.md](../CONTRIBUTING.md) says how the pin moves.

The original's code is built as C++17, as in its own build (`u8""` literals are `char` there). Mei's
own code is C++20.

## Why is Mei not a standard Anvil plugin?

Anvil's design §4 keeps in the core only what must work before any plugin loads or needs a view
across all plugins. Standard plugins are the few that every plugin may build on (`anvil-game`,
`anvil-overlay`) or that every player benefits from (`anvil-log-throttle`). Mei is none of those:

- it changes how every text of the game is laid out, drawn and typed, which only players who read
  or write CJK (or other non-Latin) text need;
- it follows an active upstream (several releases a month) and is large: 315 symbols and about 170
  changes;
- its licence and credit belong to the original's author.

Upstream's own repository (an Anvil target next to its proxy) stays the preferred long-term home;
that needs the author's agreement.

## What does each setting change?

| Feature | Setting | Changes in the game |
| --- | --- | --- |
| [Search](#how-search-matches-chinese-and-pinyin) | `search` | 2 hooks, 19 byte patches |
| [Localisation import](#how-the-localisation-stays-utf-8) | `utf8_localization` | 2 hooks, 1 call |
| [Script and save lexer](#how-scripts-and-saves-keep-eu4dll-names) | `utf8_scripts`, with `utf8_localization` | 5 hooks |
| [Text drawing and line breaks](#how-text-is-drawn-and-wrapped) | with `utf8_localization` | 36 blocks, 3 line break blocks |
| [Arabic, Hebrew, Devanagari and other joined scripts](#how-joined-scripts-are-drawn) | with `utf8_localization` and `system_glyphs` | 6 blocks, 2 hooks |
| [Colour stripping](#how-colour-markers-are-stripped) | with `utf8_localization` | 1 hook |
| [Unit names and idea labels](#how-short-names-are-cut) | with `utf8_localization` | 2 hooks |
| [Font loader](#how-cjk-fonts-load) | with `utf8_localization` | the U+10FFFF limit, the 64 MiB texture limit, 3 blocks, 2 hooks, the glyph sets |
| [Mei's fonts](#how-cjk-fonts-load) | `bundled_fonts`, with `utf8_localization` and `system_glyphs` | the font loader's entry, 5 fonts without glyphs (`tools/mei-seed-fonts.py`) drawn at run time |
| [Missing characters from system fonts](#how-a-missing-character-is-drawn) | `system_glyphs`, with `utf8_localization` | 2 imports of `d3dx9_43.dll` while a font loads |
| [Translation mods' fonts from system fonts](#how-cjk-fonts-load) | `mod_fonts` (off), with `bundled_fonts` | as Mei's fonts |
| [Map labels](#how-map-labels-are-drawn) | with `utf8_localization` | 16 blocks; the game's two ASCII case functions replaced whole (2 hooks) |
| [Map name size](#how-map-labels-are-drawn) | `map_name_size` other than 100 | 2 blocks |
| [Text input](#how-typed-text-reaches-a-field) | `utf8_input` | 5 blocks, 21 hooks, the IME patch |
| [Dates and combat titles](#how-dates-and-combat-titles-are-reordered) | `cjk_dates`, with `utf8_localization` | 6 redirects, 1 hook |
| [Family names first](#how-family-names-come-first) | `name_order` | 5 blocks; the module `generated_names`: 2 blocks |
| [Save names](#how-save-names-keep-their-characters) | `utf8_save_names`, with `utf8_localization` | 7 calls, 1 redirect |
| [Steam Rich Presence](#how-steam-rich-presence-gets-utf-8) | with `utf8_localization` | 1 call (Steam only) |
| [Achievements](#how-achievements-show-the-translation) | with `utf8_localization` | 3 hooks |

Every setting is on by default except `fuzzy_pinyin`; `settings.toml` has the full list.

## How search matches Chinese and pinyin

The diplomacy country list, the province finder, the ledger's country filter and the message
settings search use the original's matching: characters, full pinyin, initials, mixed input, one
typo in long pinyin, optional fuzzy pinyin.

| Symbol | The game | Mei |
| --- | --- | --- |
| `find_country_name` `0x17061A0` | substring search of a country list entry | the original's matching for the three callers the original changes (`native_search.cpp`) and for two more, as EU4 Harmony 1.2.0 does: the ledger's country filter (`ledger_find_call_11989ba`) and the message settings search (`message_find_call_825aa2`); every other caller gets the game's function |
| `find_province_distance` `0x171F880` | fuzzy distance in the province finder | the same for its two callers |
| 10 × `search_lower_call_*`, 9 × `search_unaccent_call_*` | lower-case search keys and strip Latin-1 accents in place, which breaks UTF-8 | NOPs, as in the original; the original's matching ignores case and accents itself |

The original's search rejects text that is not UTF-8. Without the localisation import the game's
names are Windows-1252, and the typed query always is. A text can also mix both: a save of another
patch keeps European characters as single bytes and the rest in UTF-8 (匈雅提·亚诺什 with a
single-byte ·). So `src/game_text.cpp` reads the text character by character before it reaches the
original's code: a valid UTF-8 sequence stays, any other byte is decoded as Windows-1252, as the text
blocks draw it. Valid UTF-8, such as an imported name, passes unchanged.

The two boxes the original leaves to the game:

- The hook picks them by where the call returns, as it does the original's callers; a GOG build's
  call is mapped to the Steam address by its symbol. Both search from the start of the name and read
  only whether it was found, so a match answers 0 and a miss `UINT64_MAX`, which the ledger reads
  by its sign and the message settings as -1.
- The ledger's filter (`0x11985A0`, every ledger page with countries) passes the whole query: spaces
  between pinyin syllables do not count, as in the diplomacy list.
- The message settings search (`0x8259B0`) splits the query into words and calls once per word, and
  a message matches when every word does: `xuan zhan` finds 宣战 as `xuanzhan` does.
- Both lower-case the name and the query first with `0x15503F0`, which with `utf8_localization`
  Mei replaces with one that changes ASCII letters only ([map labels](#how-map-labels-are-drawn)),
  and strip no accents, so neither needs a NOP.

## How the localisation stays UTF-8

The game reads its localisation files as UTF-8 and converts every value to Windows-1252 before it
stores it. A character without a Windows-1252 form becomes `?`, so Chinese, Japanese and Korean
cannot load. Mei replaces that function with the original's (`src/localisation.cpp`):

| Symbol | The game | Mei |
| --- | --- | --- |
| `import_legacy_localization` `0x16FD650` | converts key and value to Windows-1252 (`0x17059E0`), then registers them | registers valid UTF-8 as it is, decodes EU4DLL escapes of old translation packs to UTF-8, rejects anything else and logs it (the first 20, then only a count) |
| `parse_utf8_yaml` `0x16FC3D0` | parses a localisation file | gives a valid UTF-8 file without the signature one, in a copy, as the original does |
| `register_imported_text` `0x16FA8D0` | registers one value | called by Mei, not changed |

At the main menu Mei logs how many values it kept, decoded and rejected. The import needs the
search above: the game's own lower-casing and accent stripping break UTF-8 names
([the test](testing.md#localisation-import)).

## How scripts and saves keep EU4DLL names

The game reads scripts and saves byte by byte, so UTF-8 passes through its lexer, except a
signature, which it takes as the start of the first token. EU4DLL translation packs keep names in
scripts as escapes, and old saves hold them too. As in the original (`src/script_lexer.cpp`):

| Symbol | The game | Mei |
| --- | --- | --- |
| `construct_script_file` `0x170CD10`, `construct_script_file_mode` `0x170CA20`, `construct_script_stream` `0x170D1D0` | opens a script | skips a UTF-8 signature at the start and remembers that the file has one |
| `read_legacy_script_token` `0x170E700` | reads one token of a script or a text save | turns a text token with EU4DLL escapes into UTF-8 in the token's 512-byte buffer; other tokens and Windows-1252 names stay |
| `read_legacy_binary_token` `0x170EBF0` | reads one token of a binary save | the same for strings |

- A file with a UTF-8 signature was saved in UTF-8 as a whole, its escapes' bytes as the characters
  they are in Windows-1252, so Mei reads them back through Windows-1252. The original's v0.1.16
  takes them as bytes and reads 京 as 곂N. Its later `normalize_legacy_text` guesses by the token,
  which Mei does not: the same bytes are a valid escape of another character in a file without a
  signature (`Punjab.txt` of the Chinese supplementary mod has such a name).
- A byte scan runs before the original's import: the game reads millions of tokens and few have an
  escape.
- A damaged escape (cut short, or one that makes no character) stays as it is, the rest of
  the token is decoded and the log names it ([the test](testing.md#damaged-and-mixed-names)). The
  original empties the token and tells the game that the text ended.
- At the main menu and at each session Mei logs how many tokens it decoded.
- Only the text of names changes: two seeded games with and without `utf8_scripts` differ in names
  alone, with the same count of random numbers ([the test](testing.md#script-and-save-lexer)).
  Files are not touched, so the checksum stays. That is why Mei has `affects_gameplay = false`.

## How text is drawn and wrapped

The game walks text byte by byte and takes each byte as the index into its font's 256 glyphs.
Without Mei's blocks, UTF-8 accents show as two wrong letters ("Ã–stra GÃ¶taland").

36 of the original's per-glyph blocks (`text_hooks.asm`, `layout_hooks.asm`, `popup_hooks.asm`)
are Anvil block replacements in `src/text_blocks.cpp`. Each does what the original's stub does with
registers, flags and continuations:

| Game routine | Blocks |
| --- | --- |
| main text `0x15988E0` (labels, lists, tooltips) | copy, measure, format, draw, two icon ends, the 32,000-byte input limit |
| button text `0x1596660` | copy, format, measure, advance, draw format, draw, two icon ends |
| width routines `0x159B470`, `0x159B7C0`, `0x159EC30`, `0x159F510` | format, measure, split, advance, icon end |
| popup text `0x159C600` | copy (3), format, measure, advance, draw format, draw, icon end |

What a block does (`src/text_drawing.cpp`):

- It takes one UTF-8 character and its glyph instead of one byte.
- A character above U+00FF is drawn from the font's own glyph for it, when the font has one (see
  [fonts](#how-cjk-fonts-load)). Otherwise it is drawn from the font's glyph at its Windows-1252
  byte (U+2013 at 0x96, where the game's fonts hold it), or as `?`, as the game shows it.
- The index the game's code sees after a block (kerning) is always that byte, never above 0xFF. So
  the original's blocks for its own glyphs (atlas pages, kerning above U+00FF) are not needed.
- Text that is not UTF-8, such as Windows-1252 names from scripts and saves, stays one byte per
  glyph, so both encodings draw side by side.
- The decoder is Mei's own. The original's throws a C++ exception on every byte that is not UTF-8,
  which here would be every accented name of a save in every frame.

Line breaks:

- The game ends a line only after a glyph whose height field is 0, a space. A Chinese or Japanese
  paragraph has nowhere to break, and a long one (the 1444 bookmark's description in a Chinese
  translation) crashed the game in the lobby, with or without Mei
  ([the test](testing.md#translation-mods)).
- Three more blocks of the original (`main_wrap_hook`, `button_wrap_hook`, `popup_wrap_hook`) let a
  line also end after any glyph where Unicode's line breaking rules (UAX #14, through the original's
  `formatted_text.cpp`) allow a break: not before a comma, a full stop or a closing bracket, and not
  after an opening one.
- The original's main and button blocks ask about the break *before* a character above U+00FF,
  while the game breaks *after* it, so a line could start with ，or 」 and end with 「. Mei asks
  about the break after the glyph in all three.
- The country history lays its text out in a hidden field of several rows, whose rows end at a space
  or, when the row has none, where `editor_width_fit` (`0x1537210`) says the row is full: a number or
  a Latin name in Chinese text was cut in two. Mei moves that end back to the last place where the
  rules allow a break (`row_end`, after EU4 Harmony's `fit_prefix`). The history's colour codes are
  single bytes, so its text is not valid UTF-8; the game still measures it.
- Text without a character of three or more bytes keeps the game's breaks and costs nothing.

## How joined scripts are drawn

In Arabic, Hebrew, Devanagari, Thai and other scripts a letter's shape and place come from the
letters around it, and Arabic and Hebrew are written from the right. A glyph per character, as the
game draws text, gives loose letters in the wrong order. Mei lays such a text out as the original
does (`shaped_paragraph.cpp`: DirectWrite shapes it, orders it and breaks its lines) but draws it in
another way (`src/shaping.hpp`, `src/shaped_text.hpp`):

- **A text in place of the text.** Where a routine of the game takes its text, Mei gives it another:
  a private character (U+F0000 and up) for each glyph, in the order they stand on the line from left
  to right, with the game's own colour codes and icons among them and a line feed where a line ends.
  The game measures, aligns, colours and draws it as any text. The original keeps the text and
  redraws each of its runs as one picture when the routine ends.
- **The glyphs.** A private character is a record of the font page (`src/glyph_sets.cpp`): the glyph's
  picture, which the page's source draws once for all texts with that glyph (to a quarter of a pixel,
  so that joined letters meet), and the pen's way to the next one. The original's pictures of whole
  runs fill its pages with every new text.
- **The lines.** A text as wide as its box or narrower keeps its lines, and a wider one wraps at the box's width. Lines
  of a paragraph that reads from the right end at the same place on the right. The game sets lines
  as far apart as the font is tall, so Devanagari and the scripts like it are laid out an eighth smaller.
- **Which texts.** One look at the bytes tells most texts apart: Latin, Greek and Cyrillic letters,
  Chinese, Japanese and Korean are never laid out. A text with a command the layout does not know, or
  with a character no font has, is drawn as before.

| Place | What Mei changes |
| --- | --- |
| main text `0x15988E0`, button text `0x1596660`, popup text `0x159C600` | the block where each takes its text |
| the widths and heights of texts `0x159B7C0`, `0x159B470` | hooks: those of the text that is drawn |
| the map name fit `0x159E510` | its first block, which Mei replaces anyway |
| country names `0xFD5B70`, province names `0xFD7200` | the block before the label is built; a shaped country name keeps its letters together instead of spreading them along its territory. Of any name the game keeps 45 bytes, and a character cut there is left out |
| a text field of one row | the caret, a click and the arrow keys go where the letters are on the screen (`src/one_line_fields.cpp`), and a selection is marked where its letters stand, in several boxes where Arabic meets Latin (the original's, `src/selection_boxes.cpp`); in a field of several rows they go as in other text |

A translation of which at least 100 values are in such a script takes Mei's fonts, as a Chinese one
does (`drawn_translation`, `src/localisation.hpp`); in the game's own fonts a word of such a text is drawn when
the font's page has room ([below](#how-a-missing-character-is-drawn)).

## How colour markers are stripped

The game's routine that strips colour markers (`construct_colorless_text` `0x17046A0`) drops a 0xA7
byte and the byte after it. In UTF-8 that is the last byte of a character such as 大 or 控 and the
first byte of the next. Of a marker `§Y` it leaves the 0xC2. So stripped names showed stray letters
or broken text: mercenary company names, institution tooltips, the game set-up's names, `/save`.

As in the original (v0.1.16, `native_color_strip.cpp`), Mei replaces the function: whole markers go,
every other byte stays, and single-byte markers of the game's own text go too.

## How short names are cut

The game cuts two texts to fit a box by bytes, at `max_length - 3` and "...": a unit's name in the
unit lists and the label of an idea's modifier in the nation designer. In UTF-8 the cut can fall inside
a character, whose first bytes then drew as Windows-1252 letters ("å†..."), and a European name in
UTF-8 came out shorter than in Windows-1252, one column per extra byte.

| Symbol | The game | Mei |
| --- | --- | --- |
| `unit_short_name` `0xD46E10` | an army's or a navy's name (the virtual function at +0x48), cut when it has more bytes than `max_length` | the game's whole name, then cut on whole characters to `max_length - 3` columns |
| `idea_modifier_label` `0x125F570` | `name: value` of an idea's modifier (27 in the idea list, 45 in its picker, 999 in a tooltip), the name cut when the last `:` is past `max_length` | the same for the name before the last `:`; the value stays |

The cut (`src/short_names.cpp`) is EU4 Harmony's (`strings.rs`, MIT): a character is one column, a
Chinese, Japanese or Korean one or a full-width form two, a colour code (`§` and a character) none and
an icon (`£name£`) two, kept whole. A colour that the kept text opened and the dropped text closed is
closed again (`§!`). Text that fits stays as the game makes it; ASCII is cut where the game cuts it.

## How CJK fonts load

The game's font loader drops every glyph above U+00FF (`font_codepoint_limit`), and the Steam
1.37.5 fonts have none. As in the original:

- the limit becomes U+10FFFF, together with the loader's lookup, allocation and store blocks
  (`font_hooks.asm`);
- those glyphs are kept apart from the font's table of 256 (alone, the limit would let the loader
  write past it), as the original's glyph registry (`glyph_registry.cpp`) does, but once per font
  page instead of once per font (`src/glyph_sets.cpp`): the fonts that load the same page (the same
  paths at `font+0xE0` and `font+0x100`) read the same `.fnt`, so the first fills the page's set and
  the others skip their copies. The Simplified Chinese mod loads 6 files into 46 fonts, and Mei's
  fonts 5 into 47. Once its font has loaded (`load_font_atlas`) a set is a sorted array, 20 bytes
  a glyph; `destroy_font_table` releases a font, and the set goes with the page's last font;
- a file is read once: the game reads a font's whole `.fnt` again for every font that uses it (up
  to 21,563 lines in that mod), so the hook on that reader (`read_font_file`, `src/font_files.cpp`)
  keeps what the first font got, and a later font of the same file, paths and UI scale gets a copy:
  the line height, the base and its own records of the 256 glyphs. A file with kerning pairs (the
  game's own small ones) is still read every time, and a kept result goes with the font that read
  it. An error in a file is logged once instead of once a font;
- the texture file limit goes from 16 to 64 MiB (`texture_file_limit`): EU4DLL translation packs
  have larger textures.

So a font that holds Chinese, Japanese or Korean glyphs on its one texture page draws them with the
game's own renderer.

Which font is used:

- A font that a mod supplies is not replaced, also without CJK glyphs: Korean packs that need no
  DLL draw Hangul from pairs of Latin-1 glyphs of their own fonts. With `mod_fonts` (off by default)
  a translation mod's fonts are replaced too, by the Mei font their name points to (a game font's
  name, else the last number in it: `zh-hans-18` takes `ui-18`, `*map*` the map font), and only with
  a CJK translation, so such a Korean pack keeps its fonts.
- Where the game would load one of its own fonts, Mei's mod has a font of the same size
  ([`fonts/README.md`](../fonts/README.md)). The hook on the font loader's entry (`load_font_atlas`,
  `src/fonts.cpp`) puts its path in place, as the original does with its own atlases
  (`bundled_fonts`). Mei's fonts have no glyphs: their pages are drawn while the game runs
  ([below](#how-a-missing-character-is-drawn)), so without `system_glyphs` the game keeps its fonts
  and the log says so.
- Only with a Chinese, Japanese or Korean translation: the localisation import counts the values it
  stores with Han, kana, bopomofo or Hangul (escaped ones after decoding), and from 100 of them
  (`cjk_translation`, `src/localisation.hpp`) the game's fonts give way. The game itself has none
  and a translation mod hundreds of thousands, so in English, French, German and Spanish the game
  keeps its own fonts and looks as without Mei; the original replaces them in every language. The
  game reads its localisation before it loads its fonts, and the log's font line says how many
  values decided it.
- The original's `fontpack` tool (built here) and `tools/make-font-mod.py` make a test mod's fonts
  from the system's fonts.

## How a missing character is drawn

A character that the font's page lacks (a rare name, a Chinese save name in the English game, a
Japanese name in a Chinese translation) is drawn from a Windows font onto the page the first time a
text routine asks for it (`system_glyphs`, [run-time-glyphs.md](run-time-glyphs.md) stage 1):

- **Room.** While the font loader's entry runs, Mei replaces two imports of `eu4.exe` from
  `d3dx9_43.dll` (`src/glyph_pages.cpp`): `D3DXCreateTexture` makes the page taller by a strip
  (`max(256, H / 8)` rows, 128 for a page of at most 1024 rows, never past the device's limit or
  16,384), and `D3DXLoadSurfaceFromMemory` loads each level as one copy of the file's rows and the
  strip's zeros, instead of stretching the file. The game reads the page's size from the texture before it lays
  anything out, so its UVs are right from the start.
- **The glyph.** `glyph()` in `src/text_blocks.cpp`, which every text routine asks, finds the
  character in no set: the page's source draws it with DirectWrite (`src/system_fonts.cpp`) in the
  face the system's font fallback picks from the base family of the translation's language
  (Microsoft YaHei, Microsoft JhengHei, Yu Gothic UI or Malgun Gothic). Where that family is missing
  (Proton has no Microsoft JhengHei and no Yu Gothic UI) or leads to no face, the other CJK families
  are asked in turn (`language_faces`, `src/system_fonts.cpp`). The language comes from the
  localisation import's count of kana, Hangul and characters only one Chinese script writes
  (`translation_language`, `src/localisation.hpp`). Its size and place follow a glyph of the page's
  own (中, 国, 國, 的, あ, 한 or 가) when it has one, else the font's line height and base.
- **The pixels.** The coverage (natural symmetric rendering, grayscale antialiasing, EU4 Harmony's
  tone curve on light ink) is packed into the strip and uploaded in the page's format (A8R8G8B8, DXT3
  or DXT5; `src/glyph_cells.cpp`) with its mips, through a one-level system-memory texture and
  `UpdateSurface`; a map page's ink is the colour of its own glyphs.
  The record joins the page's set, so the glyph is drawn once per page.
- **What stays.** A font's own glyphs are never redrawn, a Latin letter with a plain form keeps it,
  and a character no installed face has, or that finds the strip full, stays `?`. The log line at
  the main menu counts the pages, the glyphs drawn and refused, and the time spent drawing.

Mei's own fonts are drawn the same way, whole ([run-time-glyphs.md](run-time-glyphs.md) stage 2):

- Their files are a `.fnt` with the line height and base and no glyphs, and a 4×4 DXT5 page.
  `D3DXCreateTexture` makes the page 2048×2048 (the map's 4096×4096 with 4 levels, the least a cell
  aligned to 32 keeps whole blocks in), and `D3DXLoadSurfaceFromMemory` clears every level of it.
  The game creates its device with `Direct3DCreate9Ex`, so the page, in the default pool, keeps
  what is drawn on it across a device reset.
- Once the font has loaded and its set is sealed, its 256 glyphs (Latin-1, Windows-1252 at
  0x80–0x9F) are drawn and stored in its table in records of the game's own allocator, as the
  loader stores a file's, so the game frees them with the font; the font is then known by its 'A'.
  The fonts that share the page take the same records, drawn once.
- Every glyph is drawn at the font's size (the em is its line height, as Mei's atlases were), on
  the baseline of its base, in white. A character the page has no room for stays `?`, and the log line counts Mei's pages, the
  bytes of their level 0 and their glyphs drawn.

Two checks keep text where Mei cannot draw it:

- Before the first font of the game gives way, Mei draws an A and one character of the translation's
  language (`system_fonts_draw`). If one has no ink, the game keeps its own fonts, which show at least
  Latin text, and the log says why.
- A page under `gfx/fonts/mei/` larger than 4×4 holds the glyphs of an earlier Mei's `mei-fonts.zip`,
  which a GOG player unpacked into a local mod and an update of the plugin does not replace. It is
  used as a mod's page is: its glyphs stay, and a missing one goes on a strip. The log says so.

The map names' page holds distance fields instead of glyphs ([run-time-glyphs.md](run-time-glyphs.md)
stage 4, as EU4 Harmony 1.3.2 does it; `src/map_field.hpp`, `src/map_shader.hpp`), so the names stay sharp at
any zoom, where a magnified bitmap is soft:

- A texel's alpha is its distance from the ink's edge, half on it and 8 texels from it at 0 and 1. The page is
  `D3DFMT_A8`, as large as DXT5; a device that refuses it gets DXT5.
- As the page is made, Mei reads `gfx/FX/mapname.shader`, replaces its one read of the page with a function that
  draws the ink and the outline around it from the distance, and mounts the result from memory through PhysFS,
  whose functions `eu4.exe` exports, before every other source. The game reads it later, when it sets up the map,
  and its shader cache is keyed on the whole source, so the cached original stays and is never taken for it.
- A shader without exactly that one read (a mod's own) is left as it is, and the page holds plain black glyphs.
- Only the game's map font, `tahoma_60`, takes this page: no other text draws with that shader. With `mod_fonts`
  another large font of a mod stays the mod's own. The log line says whether map names come from fields.

Above UI scale 1 the game stretches a font's page with a linear filter, so its text is soft. Mei's
interface fonts are drawn denser instead ([run-time-glyphs.md](run-time-glyphs.md) stage 3, as EU4
Harmony 1.2.0 does it; `src/sharp_text.hpp`):

- The page is drawn as many times denser as the UI scale (at most 4) and grows as much (2560×2560 at
  1.25). As the font loads, its scale (`font+0x968`, by which every text path multiplies the line
  height and each glyph's size, offsets and advance) becomes one over the density and its line height
  the least the game still takes as the old one, so the text keeps its GUI units. The map's font stays
  at 1: the UI scale does not stretch the map.
- A glyph's ink is drawn at the font's size times the density, but its advance is the one it has at UI
  scale 1 times the density, in whole pixels (a full-width glyph's rounded down), not its own at the
  larger size: the game cuts a text that does not fit its box, and one that fits at UI scale 1 fits at
  any.
- Main text puts each glyph's corners on pixel edges, from the device's projection and viewport.
  Button and tooltip text is drawn into a texture made in pixels rather than GUI units, its glyphs'
  corners kept as floats and put on the texture's pixel edges, and the texture is shown at its own
  size on pixel edges (unless the game makes such textures a power of two).
- A font whose scale is 1, every font but a dense one of Mei's, is drawn as the game draws it. The log
  line counts the dense pages, and a second line the glyphs and textures put on pixels.

## How map labels are drawn

Country names on the map come from the localisation and go through their own routines. 15 of the
original's map blocks (`map_hooks.asm`) decode them as the text blocks do, one block of Mei's own
stands a one-character name upright, and two hooks replace the case change:

| Game routine | Blocks |
| --- | --- |
| province labels `0x159DA60` | copy, measure, draw |
| the label fit `0x159E510` | format, measure, icon end |
| country labels along their curve `0xFD3850` | draw, character count (letter spacing divides by characters, not bytes), spacing, advance; Mei's `map_upright_block` `0xFD4683` (below) |
| country labels `0xFD5B70`: letter spacing and glyph count | copy, gap end, last character, glyph |
| straight labels `0xFD7200` | vertex count |
| case change of label text `0x14BA7F0`, `0x15503F0` | upper and lower case of ASCII letters only, as in the original (the C runtime's byte-wise change would alter UTF-8 bytes). The original replaces the loop body with a block per byte; Mei hooks both functions whole (mei#61), one call per text |

The curve turns each glyph to its direction at the glyph's place along it, from 0 to 1, and a
single glyph takes 1, the curve's end, where the curve may hook back: a one-character name such as
明 lay on its side or upside down. Right after the game normalizes that direction,
`map_upright_block` gives a name of one character (the count `map_justify_count` keeps) the
direction (1, 0), so it stands upright; longer names keep their curve.

`map_name_size` (50 to 150 %, default 100) scales every name on the map, with or without the
localisation import. Two blocks of Mei's own multiply the scale the game passes to the mesh builder:
`map_curved_scale_block` `0xFD6A6A` in `0xFD5B70`, after the game fitted a country label to its
territory and rounded the scale to one of its steps, and `map_straight_scale_block` `0xFD7457` in
`0xFD7200`. At 100 neither is installed. The mesh grows, not the font: a mod's bitmap glyph above 100 is
drawn larger and softer, and a name may run past its territory.

The original's atlas page tags and kerning above U+00FF are not in Mei. Mei's
map font (for Mapfont and tahoma_60) holds distance fields, which the map names' shader draws as black
ink with an outline ([above](#how-a-missing-character-is-drawn)).

## How typed text reaches a field

SDL hands the game each typed or IME-committed text as UTF-8. The game keeps only what its
conversion allows, so Chinese, Japanese and Korean never reach a text field. As in the original
(`src/text_input.cpp`):

| Symbol | The game | Mei |
| --- | --- | --- |
| `input_block` `0x1569F91` | handles SDL's text event byte by byte | the original's `dispatch_utf8`: the whole text as one tagged event on the game's queue; continues at `input_return` |
| `consume_editor_commit` `0x15354E0` | a text field takes one character | for the queue's caller only: the whole tagged text, through the field's refused characters and the game's seven-character restriction |
| `insert_editor_commit` `0x1536B80` | inserts the field's text | for that consumer's call only: inserts the whole text, records the undo step and puts the caret on a grapheme boundary |
| `editor_key` `0x15366C0`, `editor_left` `0x15384D0`, `editor_right` `0x15385A0` | Backspace, Delete and the arrows step by byte | in a UTF-8 field, step by grapheme; in every field, plain Home and End move the caret to the row's start and end (the game's select it, as Shift+Home and Shift+End do); Ctrl+A selects all, Ctrl+Z and Ctrl+Shift+Z undo and redo, up and down move between rows (the original's `editor_key` and `editor_arrow` without its shaped paragraphs and IME state; `native_editor_text.cpp`) |
| `editor_selection` `0x153B170` | keeps a selection in bytes | takes in every grapheme it touches, whichever way it runs |
| `editor_point` `0x15361F0` | a click lands on a byte | lands on the nearest grapheme boundary |
| `paste_editor_clipboard` `0x1539240` | pastes what Windows-1252 has | pastes the clipboard's UTF-8 as one commit, through the field's refused characters |
| `filter_editor_text` `0xB19590` | takes refused Latin-1 bytes out of the text, also out of UTF-8 sequences | for the field's two calls, takes out whole characters |
| `editor_fit_block` `0x1536E51` | drops a text's last byte when it does not fit | drops its last grapheme |
| `editor_width_fit` `0x1537210`, `editor_word_break` `0x1539820`, `construct_editor_space_row` `0x1539620` | fit and wrap a row by bytes | by whole graphemes, and a full row ends where the [line breaking rules](#how-text-is-drawn-and-wrapped) allow it |
| `editor_rows` `0x1537480`, `draw_editor_text` `0x1534BB0`, `editor_caret_position` `0x1536060`, `editor_anchor_position` `0x1535EB0` | a field of one row wraps its text at its width and shows the row the caret is on | the text stays one row and the field shows a part of it (below) |
| `prefix_assign_block_*` (three calls of `std::string` assign) | cut a text at a byte limit | cut at the last whole grapheme. The original hooks the assign itself, which has 17,000 call sites; Mei replaces the three calls |
| `destroy_editor` `0x1533D90` | destroys a field | forgets its undo history and its selection boxes |
| `setup_editor` `0x1534100` | puts a field into another window | its selection boxes go along (`src/selection_boxes.cpp`) |
| `focus_editor_ime_rect` `0x1535250`, `blur_editor_ime_rect` `0x15353F0`, `hide_editor` `0x15340A0`, `show_native_ime_candidates` `0x1764940` | focus, and SDL's window messages | the game's dispatch consumes Ctrl+Shift+Z before a field sees it, so Ctrl+Z with or without Shift comes from the window's messages while a field has the keyboard (the original's path, without its IME state). The IME's messages: see below |
| `paint_editor_ime_rect` `0x1534250` | moves a field's caret | while the field has the keyboard, places the IME's windows at the caret (`ime_window.cpp`); also places a selection's boxes |

- A field whose text is not all UTF-8 (a name from a save, in Windows-1252 or in both encodings)
  becomes UTF-8 once the player uses the field, with the caret and the selection at the same
  characters. The name reads the same, and one whose field nobody uses keeps its bytes.
- The temporary editors of tooltips and the lobby's chat (two more call sites) are left alone, as in
  the original.
- A field of one row (`src/one_line_fields.cpp`, after EU4 Harmony's `edit_box_view.rs`): the game
  wraps its text like any other and draws the row the caret is on, so an army named 大明皇家禁卫第一军团
  showed only the end of its name. With Mei the text does not wrap. Without the keyboard the field
  shows the beginning and `...`; with it, the part around the caret, which moves by whole characters.
  Passwords, masked texts, fields of several rows and boxes at least three rows high stay as they
  were. The game stopped the typing where the row was full; now a name can be longer than its
  field, up to the field's own limit.
- There is no word step to add: the game's key handler has none, and word breaks are the soft wraps
  above.
- As in the original, SDL's IME set-up skips the UI-less TSF manager (`sdl_ime_ui_less`), which
  would ask the game to draw the candidates itself, so the IME's own windows show.

SDL 2.0.4 keeps those windows hidden: it clears the flags of `WM_IME_SETCONTEXT`, swallows the
composition messages, and makes a game key of each key the IME takes. While a field has the
keyboard, Mei's hook of SDL's IME handler (`show_native_ime_candidates`) changes that
(`ime_route` in `ime_window.hpp`):

| Message | SDL | Mei, while a field has the keyboard |
| --- | --- | --- |
| `WM_IME_SETCONTEXT` | clears the flags that show the IME's windows | gives them back, outside a field too: there the composition messages stay with SDL, so nothing shows |
| `WM_IME_STARTCOMPOSITION`, `WM_IME_COMPOSITION`, `WM_IME_NOTIFY` | swallowed | to `DefWindowProc`, so Windows shows the composition and the candidates. `WM_IME_COMPOSITION` goes without its result flags: SDL has already sent the committed text |
| `WM_KEYDOWN`, `WM_KEYUP` with `VK_PROCESSKEY` | the key's scan code becomes a game key | ends in the IME handler: Enter that picks a candidate does not confirm the dialog, Backspace that edits the composition deletes nothing in the field. Ctrl+Z outside a composition is still the field's undo |
| `WM_IME_ENDCOMPOSITION` | swallowed | to `DefWindowProc`, also after the field lost the keyboard; losing the keyboard cancels the composition |

The caret hook places the composition window at the caret (`CFS_FORCE_POSITION`) and the
candidate window below the caret's line (`CFS_EXCLUDE` with that line across the window, so it
never covers the text being typed), at each caret move and at each new composition or candidate
list. Outside a field nothing changes: SDL keeps the windows hidden and the game's shortcuts work
with an IME switched on.

## How dates and combat titles are reordered

The game builds dates and titles in English order ("11 November 1444", "Battle of Varna"), and a
translation changes only the words, so a Chinese one read "11 11月 1444" and "战役 瓦尔纳". The long
date (`LONG_EU3_DATE_STRING`) is the translation's own: the Chinese mod writes
`$YYYY$年$MONTH$$DD$日`. For the rest, `src/cjk_format.cpp` puts the words in the translation's order.

How it picks the language, from the words:

| Word | Language |
| --- | --- |
| a month that ends with 月 (the original's `localized_format.cpp`) | Chinese or Japanese |
| a month that ends with 월, or with `±ÈÖ` | Korean |
| a title prefix in Han or kana | Chinese or Japanese |
| a title prefix in Hangul | Korean |
| anything else | the game's text stays |

The Korean Language Mod (2714934430) writes no Hangul: its fonts draw Hangul from Latin-1 letters,
so its 년, 월 and 일 are `¥ÀÒ`, `±ÈÖ` and `±ÎÖ`. For that mod the date takes the mod's year and day
words.

| Symbol | The game | Mei |
| --- | --- | --- |
| `topbar_date_call_1432256` | the top bar's date text, "d w mw w y" | "1444年11月11日" or "1444년 11월 11일" (the original picks this call by its return address) |
| `end_of_month_date_call_6e5cef`, `month_year_date_call_6e61b9` | `operator+` of a month ("4月 ," or "4月 ") and a year in the end-of-month and long month-and-year texts (`0x6E5CEF`, `0x6E61B9`) | "1447年4月" or "1447년 4월" (the original's two calls) |
| `claim_strength_date_call_a52956`, `rebel_date_call_12ba0e6`, `game_setup_date_call_1133a58` | the same join in a claim's strength, the rebels' outliner entry and the game set-up | the same; EU4DLL changes these three too |
| `format_localized_battle_title` `0x23A900` | the combat's title: `BATTLE_OF`, `SIEGE_OF` or `OCCUPATION_OF`, a space and the place | place first: "瓦尔纳战役", "君士坦丁堡围攻", "北京占领", "바르나 전투" |

- The original turns only 之战 and 之围 round and leaves occupations. The current Chinese translation
  (2976470733) writes 战役, 围攻 and 占领, and EU4DLL turns every title round. So Mei does as EU4DLL
  for any Chinese or Japanese prefix, and adds the Korean order with a space.
- The place is read as the original reads it: the combat's location at +0x30, its template at
  +0x28 and the name there at +0x10.

## How family names come first

The game writes a name as given name, space, family name ("Qizhen Zhu"), and a translation changes
only the words, so a Chinese one read "祁镇 朱". `src/name_order.cpp` decides the order from the
person's culture, with upstream's rules (`name_policy.hpp`) and Mei's own:

| Culture | Order | Between the names |
| --- | --- | --- |
| `manchu`, `manchu_new` | family first | a space: "爱新觉罗 玄烨" |
| upstream's Chinese, Korean and Japanese cultures, `vietnamese`, and the groups `east_asian`, `korean_g` and `japanese_g` (not `tibetan_new`, `altaic_new` or `zhuang_new`) | family first | none when both names start with Han, kana or Hangul ("朱祁镇"), else a space |
| `hungarian` | family first | a space |
| any other | the game's | the game's |

A mod can mark a family name with a leading `¿` (in UTF-8 or as the byte 0xBF). The marked name comes
first in any culture, and the mark is stripped from what is shown: the dynasty's name in text and in
the dynasty map mode's label. The dynasty's own string keeps the mark, so a save is unchanged.
Everything waits for `cjk_translation()`: with an English game the names stay as they are.

| Symbol | The game | Mei |
| --- | --- | --- |
| `person_name_block` | a ruler's, heir's or consort's full name (`0xA4B2C0`) | family first; the call from the ruler who becomes a general (`ruler_leader_name_call_a4bef2`, known by where it returns) keeps the game's order, because the general keeps that name in saves |
| `heir_succeeds_name_call_319257`, `heir_regency_name_call_319324` | the heir's name in the lines on what follows a ruler's death (`0x318870`) | family first |
| `dynasty_name_assign_jump_5b9c0d` | the dynasty's name as a localisation property | the name without the mark |
| `dynasty_map_label_copy_call_10ab97c` | the copy of a dynasty's name into its 45-byte map label | the name without the mark, cut on a character |

The module `generated_names` (`affects_gameplay = true`) changes names the game builds once and keeps
in saves. In ironman and multiplayer Anvil pauses it unless the player allows it, since two clients
with different settings would build different names:

| Symbol | The game | Mei |
| --- | --- | --- |
| `generated_name_call_3142f7` | a generated person's name (`0x313F40`): advisors, generals, envoys, rulers without a dynasty | family first |
| `mercenary_leader_name_call_868c0f` | a mercenary company's new leader (`0x868A20`) | family first |

Not taken from upstream: the localisation keys `EU4_UNICODE_NAME_<culture>` that override a
culture's order. The general a ruler becomes (`0xA4BAA0`) keeps the game's order.

## How save names keep their characters

The game turns a save's name into Latin letters before it builds the file name
(`transliterate_save_path` `0x1705180`). It replaces the lead byte of each UTF-8 character by a
letter and drops the rest, so the Ottomans of a Chinese translation (奥斯曼) got `aaa1444_11_11.eu4`,
and different countries could get the same file name. As in the original:

| Symbol | The game | Mei |
| --- | --- | --- |
| 7 × `save_transliterate_call_*` | transliterate the name in the in-game save and load menus, the ironman dialog and the front end's selection and confirmation | NOPs; the name is UTF-8 already. The three calls of v0.1.16 keep a chosen Chinese save's name when it is overwritten |
| `save_path_transliterate_call_5ca246` | the builder of a save's full path transliterates it | redirected: a path that starts with `save games/` and is valid UTF-8 stays, one that mixes UTF-8 with Windows-1252 letters becomes UTF-8, and any other goes to the game's function (the original picks this call by its return address `0x5CA24B`) |

The game's other callers of the function keep it: the save folder, settings, the multiplayer view,
the nation designer, the idler's name and the set-up's control sequences. So does the file system's
own check of illegal characters. EU4DLL names save files in UTF-8 too.

## How Steam Rich Presence gets UTF-8

The game converts the Rich Presence text it hands Steam (the country played, say) from Windows-1252
to UTF-8. A name the localisation import keeps in UTF-8 reached Steam friends converted twice, as
Latin-1 letters. The original hooks the conversion and changes only the call whose return address
is the Steam one (`native_steam_presence.cpp`); Mei redirects that call alone:

| Symbol | The game | Mei |
| --- | --- | --- |
| `presence_conversion_call_a901fe` | calls `convert_steam_presence` `0x1706010` on the Rich Presence text | the original's `construct_steam_presence`: valid UTF-8 is assigned as it is (through `assign_editor_prefix`, the game's `std::string` assign); anything else goes through the game's conversion |

The game's other caller of the conversion keeps it. The GOG builds have no Steam Rich Presence: the
call and the function are declared absent there.

## How achievements show the translation

The game localises each achievement when it reads `common/achievements.txt`: `<key>_NAME` and
`<key>_DESC` of the localisation go to the achievement at +0x30 and +0x50 (through `0x14B34A0`,
which stores the key itself when the localisation has no such key). Its getters prefer the
platform's text, though: Steam's (or GOG Galaxy's) name and description, through the platform
object at +0x70, narrowed from UTF-8 to Windows-1252 (`0x1705E00`). Steam carries EU4's
achievements in English, French, German and Spanish only, so a translation mod's
`achievements_l_<lang>.yml` stayed hidden while online, and an accented French name lost its UTF-8.
The idea and the hook sites are EU4 Harmony's achievements module (MIT); `src/achievements.cpp`
and `src/achievement_hooks.cpp` are Mei's own:

| Symbol | The game | Mei |
| --- | --- | --- |
| `achievement_name` `0x95D30`, `achievement_description` `0x95ED0` | the platform's text narrowed to Windows-1252 when it has one, else the localised text | the localised text when the localisation has the key; else the platform's text as UTF-8; else (no platform text, or not UTF-8) the game's function |
| `sort_achievements` `0xDEE070` | sorts the achievements window's lists stably by the bytes of their names, which puts Chinese names in the order of their code points | a list of Chinese names (some Han, no kana or Hangul) in pinyin order: Windows' `zh-CN` sort key of each name without its colour markers, ties by the bytes, stable; any other list goes to the game's function |

- The offsets come from the bytes of the game's own instructions that read them
  (`achievement_platform_read`, `achievement_local_name_read`, `achievement_list_count_read` and the
  rest in `symbols.toml`), so a build where they differ fails `anvil check`.
- The pinyin order needs no language setting: Mei picks it from the names, as the dates pick theirs
  from the words. A Traditional Chinese list sorts by pinyin too.

## What does `symbols.toml` declare?

- Every address of the original: 91 blocks with their 113 continuations, 57 functions, 29 byte
  patches.
- The call site of the Rich Presence text.
- Mei's own blocks, which the original does not have: `map_upright_block`, `map_curved_scale_block`
  and `map_straight_scale_block`, with their continuations.
- Mei's own hook of a field's rows, `editor_rows`, and the two vtables that tell a text box's field
  from other editors.
- Mei's own hooks of the achievements and the instructions whose bytes give the offsets they read.
- The game functions Mei calls (`register_imported_text`, `repeat_text`, `append_text`).
- The copy buffer of the main text routine and the game's operator new (values of their blocks'
  bytes).

`tools/gen-symbols.py` generates it from the original's hook tables, so later features only add
changes. `anvil check . --exe` passes on the Steam `eu4.exe` (SHA-256 `9AD3EFE1…D771A`), and
`symbols.lock` is committed. [CONTRIBUTING.md](../CONTRIBUTING.md) has the commands.

## What is not done yet?

In the original's order, from the lab's analysis:

1. **Glyphs drawn while the game runs**: a missing character is drawn from a system font (stage 1),
   Mei's fonts are drawn from the system's in the translation's shapes (stage 2) and stay sharp
   above UI scale 1 (stage 3), and map names are drawn from distance fields (stage 4, above).
   [run-time-glyphs.md](run-time-glyphs.md) is the design and its stages; it takes the original's way
   of keeping a mod's fonts, but not its D3D9 hooks and supplemental pages.
2. **The IME**: the composition drawn inside the field, as the original does (Mei shows the IME's
   own windows at the caret), and how it works with Anvil's overlay, which also takes text input.
   After this the typed query is always UTF-8, and the Windows-1252 conversion of
   `src/game_text.cpp` can go. The original's selection boxes in fields of several rows come with it.

The mod registry fix decides which mods load and does not belong in Mei.

## For plugin authors: is the game's text UTF-8? (`mei.text`)

A plugin that hands the game text of its own (a tooltip, a map mode's legend) needs to know how the
game keeps its text. Mei registers the service `mei.text` version 1
([`include/mei/mei_text.h`](../include/mei/mei_text.h), plain C11):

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

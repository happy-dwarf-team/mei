# Run-time glyphs: design

Status: proposed (December 2026). Each stage below ships as its own pull request. How the code
works once a stage is in goes to [how-it-works.md](how-it-works.md), and its tests to
[testing.md](testing.md).

## What players lack today

- A character that no loaded font has shows as `?`. Mei's five atlases hold about 13,000 characters
  (GB 2312, Big5 level 1, KS X 1001 Hangul, JIS level 1). A translation mod's fonts hold what the mod
  needed. A rare name, a typed Hangul syllable outside KS X 1001 or a Big5 level-2 character falls
  outside both.
- Mei's atlases are drawn from Source Han Sans **SC**, so Japanese kanji and Traditional Chinese
  characters take Simplified Chinese shapes (直, 骨, 角 and the like).
- Above UI scale 1 the game stretches every font page with a linear filter, so text is soft
  (the game's own pages and the mods' alike).
- Names on the map are bitmaps magnified up to three or four times when the camera is close.
- Memory: the glyph registry keeps every glyph above U+00FF once per font, not once per font file.
  The Simplified Chinese mod (2976470733) loads 6 `.fnt` files of about 21,500 glyphs into 46 fonts,
  so about 990,000 records in hash maps.

## What exists to build on

### The original (EU4 Unicode Patch)

At the pin (v0.1.16) and at its `main` of 8 December 2026 the original:

- writes five atlases (14, 16, 18, 24 and 88 px, 2048×4096 A8R8G8B8, about 160 MiB) into the game's
  folder at every start, drawn with DirectWrite from Microsoft YaHei UI with the `zh-CN` locale, and
  points the game's fonts at them (`font_atlas_assets.cpp`, `font_assets.cpp`);
- keeps a translation mod's fonts and adds only the glyphs they lack;
- rasterizes a missing glyph when a text routine first asks for it, on that thread, and uploads it from a
  SYSTEMMEM copy of the whole page (`native_font_atlas.cpp`; 0142121 fixes a row offset in its batch
  upload);
- puts glyphs that do not fit page 0 on supplemental pages: it tags their vertices with the page, copies
  the game's vertex buffers and splits each draw by page in hooks of seven `IDirect3DDevice9` methods
  (`native_font_draw.cpp`, `font_draw_batches.cpp`);
- has no per-language shapes, no high-DPI drawing and no distance fields.

### EU4 Harmony 1.2.0 (MIT)

- draws every font from system or bundled fonts (DirectWrite, grayscale antialiasing in both directions),
  in faces chosen by the player's language, and replaces a translation mod's glyphs entirely;
- swaps the texture at the game's texture wrapper (`+0`) for one of its own, so every text path draws from
  it without a draw hook; a page starts at a quarter of its size and doubles before a frame is presented,
  after which the 40 cached layouts of every font on it (`font+0x3A28`) are dropped and the map's names
  rebuilt;
- shares the glyphs a `.fnt` brings above U+00FF between the fonts that load it (about 66 MB with the
  Simplified Chinese mod before it did);
- draws interface fonts `s` times denser at UI scale `s` (font scale `1/s` at `font+0x968`), snaps glyph
  quads to pixels and sizes button text textures in pixels;
- draws the map font as a distance field and splices `gfx/FX/mapname.shader` as the game reads it;
- in English, French, German and Spanish leaves the game's bitmap fonts alone.

### What Mei takes

- From the original: its glyph registry and font loader blocks (as today), and its DirectWrite code only
  as a reference; no D3D9 device hooks, no vertex tags, no files in the game's folder.
- From Harmony: the model of one page per font that the game draws as it is, the rasterizer settings,
  the tone curve, the line metrics fit, the shelf packer, the pixel snapping and the distance field and
  shader splice, adapted in C++ (MIT, credited in the source).
- Mei's own rules stay: a translation mod's fonts are preferred, and without a CJK translation the game's
  fonts look as without Mei (mei#112).

## Principles

1. **One page per font.** The game draws a text from one texture, so a glyph goes on the page of the
   font that draws it. No draw is split and no device method is hooked; Anvil's overlay keeps the
   device's vtable to itself.
2. **Room is made when the page is made.** The page's texture is created larger than its file, with the
   file's pixels in its top left. The game takes the page's size from the texture (`GetLevelDesc`) before
   it lays out anything, so its UVs (`x / W`, `y / H`) are right from the start and never change: nothing
   laid out has to be laid out again.
3. **The game's own code path.** A new glyph is a 16-byte record of the game's layout in the font's glyph
   set, which the text blocks already consult (`text_blocks.cpp` `glyph`, the one place every text
   routine asks).
4. **Cost only on first sight.** A glyph is drawn the first time a text routine asks for it; after that
   the lookup is what it is today.
5. **Every stage on its own.** Each stage is a release-ready change with its own setting where a player
   could want it off.

## Stage 0: glyph sets per page (`perf`)

- The registry keys glyphs by the page's texture wrapper instead of the font's table: the font loader
  blocks know the font, and `font+0x970` (the texture manager's index, written before the `.fnt` is read)
  gives the wrapper through `[[font+0x48]+0x480]+8 + index*0x48`.
- The first font to read a page's `.fnt` fills its set; the fonts after it find the set complete and skip
  each glyph above U+00FF (the loader's `font_allocate` block goes on to the next line, as after a stored
  glyph; the loader's own skip path, `0x1595F01`, logs the line as an invalid character).
- A sealed set is a sorted array of code points and a parallel array of records: about 20 bytes a glyph
  instead of about 90 (two heap blocks and a hash node). Glyphs added at run time (stage 1) go into a
  small map beside it, under the page's lock; a sealed set is read without one.
- `destroy_font_table` drops a font's reference; the set goes with the last one.
- Expected: about 130,000 glyphs instead of 990,000 with the Simplified Chinese mod, 65,000 instead of
  600,000 with Mei's atlases. Measured before and after as the process's private bytes at the main menu
  (diagnostic).

## Stage 1: a missing glyph from a system font (`feat`)

Built: the `system_glyphs` setting ([how-it-works.md](how-it-works.md#how-a-missing-character-is-drawn)).

### Room on the page

- Mei already hooks the font loader's entry (`load_font_atlas` `0x15953C0`). While it runs, Mei replaces
  two imports of `eu4.exe` from `d3dx9_43.dll` (`replace_import`, the same on every build):
  - `D3DXCreateTexture`: the height grows by a strip of rows (below), rounded so that a DXT format stays a
    multiple of 4 and each mip level keeps the file's rows;
  - `D3DXLoadSurfaceFromMemory`: each level loads as one copy of the file's rows followed by the strip's
    zeros, so the file's pixels are not stretched. Built so after the first game test (9 December 2026):
    with the file loaded into a destination rectangle and the strip cleared by a second load, the game
    drew none of its text.
- A page the texture manager already holds (another font with the same file) is not created again and keeps
  its strip.
- The strip: `max(256, H / 8)` rows for a page of a mod or of Mei, 128 rows for the game's own pages, never
  past the device's `MaxTextureHeight` or 16,384 (glyph coordinates are signed 16-bit). For the mods'
  pages that is 0.5–3.4 MB of video memory a page in DXT5 (the Simplified Chinese mod, about 8 MB in all)
  and about 2–4 MB in A8R8G8B8 (the Traditional Chinese mod).

### Drawing the glyph

- `glyph()` finds no record: Mei asks the page for one. A character it could not draw is remembered, so
  it is asked once.
- The face: DirectWrite (`IDWriteFactory2`), the system's font fallback (`MapCharacters`) with the locale
  and base family of the translation's language:

  | Language | Locale | Base family |
  | --- | --- | --- |
  | Simplified Chinese (default) | `zh-CN` | Microsoft YaHei |
  | Traditional Chinese | `zh-TW` | Microsoft JhengHei |
  | Japanese | `ja-JP` | Yu Gothic UI |
  | Korean | `ko-KR` | Malgun Gothic |

  The language comes from the localisation import, which already counts values with CJK characters: it
  also counts kana (Japanese), Hangul (Korean) and two short lists of characters that only Simplified or
  only Traditional Chinese writes (们/們, 这/這, 国/國 …). Hangul and kana pick their own fonts whatever
  the language. All four families are part of Windows 10 and 11 (all four are on the Polish Windows 11 of
  the tests); a character no installed face has stays `?`.
- Size: matched to a reference glyph of the page when it has one (中, 国 or 國, あ, 한: its advance is
  the em and its top the cap line), otherwise to the line height (`font+0x960`) and base (`font+0x964`)
  as Harmony fits a face's ascent and descent into the line.
- Raster: `CreateGlyphRunAnalysis`, natural symmetric rendering, grayscale antialiasing in both
  directions, an `ALIASED_1x1` alpha texture. On a light page (a white ink times the font's colour at
  `font+0x58`) the coverage takes Harmony's tone curve, as the mods' own pages are drawn heavier than
  their outlines.
- Ink: white on interface pages; on a map page (a line over 48 pixels) the colour of the page's own
  glyphs, read from the file's pixels as they pass `D3DXLoadSurfaceFromMemory`.
- Upload: the glyph's cell, aligned to 4 pixels, encoded in the page's format (A8R8G8B8, DXT3 or DXT5:
  a flat colour block and an alpha block) into a one-level SYSTEMMEM texture of the cell's size, then
  `UpdateSurface` into level 0 of the page; on a page with mips, the levels below too, box-filtered.
  (An offscreen plain surface, the first choice, refuses DXT3 and DXT5 with `D3DERR_INVALIDCALL`.)
  A page in another format gets no glyphs (`?`, logged once).
- Threads: text is laid out on the main thread and on the loading screen's; each page has a lock, and the
  game creates its device with `D3DCREATE_MULTITHREADED`. The new glyph is on the page before the draw
  that asked for it.
- When the strip is full: `?` as today, and the log line counts it. Growing a page (Harmony's way, a new
  texture and every layout again) waits until a log shows a full strip.

### What stays

A mod's glyphs and the game's own are never redrawn; a fallback glyph sits among them in the system's
face. Without a CJK translation the game's fonts stay as they are and only a character they lack (a typed
Chinese save name) is filled in.

## Stage 2: Mei's fonts drawn at run time (`feat`)

Built: `bundled_fonts` with `system_glyphs`, and `mod_fonts`
([how-it-works.md](how-it-works.md#how-a-missing-character-is-drawn)). As built, the map page has 4
levels (a cell aligned to 32 keeps whole blocks down to the fourth) and every glyph of Mei's pages
takes the font's size as its em, as the atlases did, instead of a reference glyph. The game makes
its device with `Direct3DCreate9Ex`, so the pages keep their glyphs across a device reset.

- Where Mei today points a game font at one of its five atlases, it points it at one of five small fonts
  of the same sizes in Mei's mod: a `.fnt` with the line height and base and no glyphs, and a 4×4 page.
  Its page is made 2048×2048 (map: 4096×4096) DXT5 by stage 1's hooks, and after the `.fnt` is read Mei
  fills the 256 records with Latin-1 and Windows-1252 glyphs from the system font. Everything else is
  drawn on first sight, in the shapes of the translation's language.
- The five atlases (about 67 MB in the release and in memory) go; the five pages take about 32 MB at full
  size.
- With this, Japanese and Traditional Chinese text in fonts Mei draws takes its own shapes, and every
  character a system font has is drawn.
- `bundled_fonts` keeps its name and meaning (Mei's fonts where the game would use its own); its
  description changes.

## Stage 3: sharp text above UI scale 1 (`feat`)

Built, with no setting of its own: it comes with Mei's fonts (`bundled_fonts` with `system_glyphs`)
([how-it-works.md](how-it-works.md#how-a-missing-character-is-drawn)). As built, the conversion at
`0x1598594` is inside the block at `0x159858C` (11 bytes), so three NOPs remain; a page drawn denser
grows with the density in steps of 256 (2560×2560 at 1.25) so it holds about as many glyphs; and a
font whose scale is 1 keeps the game's own whole GUI units in button text, as floats.

For pages Mei draws (stage 2), as Harmony does:

- density `s` = the UI scale (`[font+0x48]+0x32600`) when above 1, at most 4; map fonts stay at 1;
- glyphs drawn `s` times larger, the font's scale `1/s` (`font+0x968`) and its line height the least
  value whose product with `1/s` truncates to the old one;
- glyph quads snapped to pixel edges in main text (`0x159A1EA`, `0x159A954`) and button text
  (`0x159858C`, the four conversions at `0x1598594`, `0x159859C`, `0x1598601`, `0x1598643`), text
  textures shown at their own size (`0x1551A73`), and button and tooltip textures made in pixels
  (`0x15978BF`, `0x15978FD`).

These are new addresses: each needs both GOG builds in `tools/gog-*.json`. A mod's bitmap font stays a
bitmap and stays soft unless the player turns on the setting of decision 1 below.

## Stage 4: map names as distance fields (`feat`)

Built, with no setting of its own: it comes with Mei's fonts
([how-it-works.md](how-it-works.md#how-a-missing-character-is-drawn)). As built, the changed shader is mounted
from memory through PhysFS (`PHYSFS_mountMemory`, also exported) before every other source, instead of a hook
on each read; the page is A8, as large as DXT5 and without its eight levels of alpha a block; and only the
font named `tahoma_60`, which the game draws map names with, takes Mei's map page.

For Mei's map page (stage 2):

- the glyph's coverage becomes a signed distance (an exact Euclidean transform with a sub-pixel edge,
  spread 8 pixels), stored in the alpha with white colour, with mips;
- `gfx/FX/mapname.shader` is spliced as the game reads it (`PHYSFS_openRead` and `PHYSFS_readBytes`,
  exported by `eu4.exe`): its one `tex2D( DiffuseTexture, v.vTexCoord )` becomes a function that turns
  the distance into ink and the outline band of the map font, sharp at any zoom. A file without that one
  sample (a mod's own shader) is left alone and the page keeps a plain bitmap.

## Cost

| | Memory | Main thread |
| --- | --- | --- |
| Stage 0 | about −60 MB (registry) with the Chinese mod | none |
| Stage 1 | the strips: up to about 10 MB of video memory with a mod | a lookup that misses: one DirectWrite raster and one `UpdateSurface`, once per glyph and page |
| Stage 2 | about −35 MB (atlases out, pages in) | Latin-1 of five pages at load, on the loading thread |
| Stage 3 | pages fill `s²` times faster | snapping per glyph quad |
| Stage 4 | mips of the map page | none per frame |

Each stage records, diagnostic only, under the lab's start-up procedure: the start to the main menu,
the private bytes at the main menu and the video memory of the pages Mei changes, before and after, and its own
counters (glyphs drawn, time spent drawing them, glyphs refused) in the log line Mei writes at the main
menu.

## Game builds

- Stages 0–2 use what `symbols.toml` already declares for all three builds (`load_font_atlas`,
  `destroy_font_table`, the font loader blocks) and imports and exports that are found by name.
- The font's fields (`+0x48`, `+0x58`, `+0x960`, `+0x964`, `+0x968`, `+0x970`, `+0x978`, `+0x3A28`) are at
  the same offsets in the GOG builds (checked in the lab).
- Stage 3's addresses are new and need the GOG maps; stage 4's splice uses exports.

## Tests

- Unit tests (`ctest`): the glyph sets (sealing, lookup, sharing), the strip's size and rounding, the
  language count, the cell encoders (A8R8G8B8, DXT3, DXT5 decoded back within a bound), the packer, the
  metrics fit, the tone curve, the distance transform.
- In the game, each stage, under the game lock, with the Simplified Chinese, Traditional Chinese and
  Korean mods: screenshots of a rare character, of Japanese and Traditional shapes, and of UI scale 1.25.

## Decisions

1. **Translation mods' fonts drawn from system fonts, as an opt-in.** Decided by the maintainer on
   9 December 2026: stage 2 adds the setting, off by default; a mod's own fonts stay as they are
   unless the player turns it on. All three translation mods tested bring their own interface and map
   fonts, so with the rule "a mod's fonts stay" stages 3 and 4 change nothing for their players: only
   stage 1's missing glyphs reach them. With the setting on, Mei draws those fonts too, with stage 2's
   mechanism, picking the size from the font's name: sharp text at any UI scale and distance-field
   names for Simplified and Traditional Chinese players, at the cost of the mod's look. Built in
   stage 2 as `mod_fonts`.
2. **No bundled font file.** Stage 2 relies on the system's fonts. A player could add `.otf` files to
   Mei's data folder for more coverage (Ext B and later); shipping Source Han Sans (16.5 MB) is not
   proposed.

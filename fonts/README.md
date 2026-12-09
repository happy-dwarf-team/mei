# Mei's fonts

The game's fonts (`gfx/fonts/*.fnt`, 24 files in the Steam 1.37.5 build) have no glyph
above U+00FF. Mei puts five fonts of its own where the game would load one of its own
fonts (`src/fonts.cpp`), and draws every glyph of them from the system's fonts while the
game runs ([run-time-glyphs.md](../docs/run-time-glyphs.md), stage 2):

| Font | Size | Page | For the game's fonts |
| --- | --- | --- | --- |
| `ui-14` | 14 px | 2048×2048 DXT5 | Arial12, Arial12_bold, garamond_12, garamond_14, garamond_14_bold, standard, standard_18, standard_22, tahoma_20_bold |
| `ui-16` | 16 px | 2048×2048 DXT5 | garamond_16, garamond_16_bold, vic_18, vic_18_grey, vic_18s |
| `ui-18` | 18 px | 2048×2048 DXT5 | vic_22, vic_22_bl, vic_22s |
| `ui-24` | 24 px | 2048×2048 DXT5 | garamond_24, vic_29, vic_29s, vic_36, vic_36s |
| `map` | 48 px | 4096×4096 DXT5, 4 levels | Mapfont, tahoma_60 (map labels; the map shader takes the colour, so it is black) |

The sizes are the original's (upstream `src/font_assets.cpp`). Each font is a `.fnt` with
its line height (the size) and base (0.8 of it) and no glyphs, and a 4×4 DXT5 page with
nothing on it, written by `tools/mei-seed-fonts.py`:

```
python -I tools/mei-seed-fonts.py dist/fonts
```

When the game makes the page, Mei makes it the size above and clears it. When the font has
loaded, Mei draws its 256 glyphs (Latin-1, and the Windows-1252 characters at 0x80–0x9F, as
the game's fonts hold them); every other character is drawn the first time a text asks for
it. The em is the font's size, the face the system's for the translation's language
(Microsoft YaHei, Microsoft JhengHei, Yu Gothic UI, Malgun Gothic and their fallbacks), so
Japanese and Traditional Chinese text takes its own shapes, and every character an
installed font has is drawn.

The five pages take about 37 MB of video memory at full size (four of 4 MiB and the map's
21 MiB with its levels), against about 67 MB for the atlases of Mei 0.9 and earlier, which
were drawn from Source Han Sans SC ahead of time and held about 13,000 characters.

A font that a mod supplies stays: an EU4DLL translation pack brings its own, and the
Korean packs that need no DLL draw Hangul from pairs of Latin-1 glyphs of their fonts. The
`mod_fonts` setting, off by default, has Mei draw a translation mod's fonts as its own,
picking the size from the font's name (`src/glyph_cells.cpp`, `mei_font_for`).

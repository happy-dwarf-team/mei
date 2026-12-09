// Glyphs a font page lacks, drawn from a system font onto a strip of the page (docs/run-time-glyphs.md,
// stage 1). While the font loader's entry runs (text_blocks.cpp, load_font), Mei replaces two
// imports of eu4.exe from d3dx9_43.dll:
//
// - D3DXCreateTexture: the page is made taller than its file by a strip (glyph_cells.hpp,
//   strip_rows). The game reads the page's size from the texture before it lays anything out, so
//   its UVs are right from the start.
// - D3DXLoadSurfaceFromMemory: each level of the file goes into the top rows, not stretched over
//   the whole surface, and the strip is cleared.
//
// The page then becomes its font's glyph source (glyph_sets.hpp): a character the text blocks find
// in no set is drawn by DirectWrite (system_fonts.hpp), packed into the strip and uploaded in the
// page's format (A8R8G8B8, DXT3 or DXT5), with its mips.
//
// Stage 2: Mei's fonts (gfx/fonts/mei/, fonts.hpp) are a .fnt without glyphs and a 4x4 page. Their
// page is made whole instead (2048x2048, the map's 4096x4096 with 4 levels) and cleared; the
// font's 256 glyphs are drawn when it has loaded (text_blocks.cpp) and the rest on first sight,
// at the font's size, in the shapes of the translation's language.
//
// Stage 3: above UI scale 1 an interface page of Mei's is drawn as many times denser and grows as
// much (text_pixels.hpp); its font's scale follows as it loads (text_blocks.cpp), and its glyphs go
// to pixel edges as text is drawn (sharp_text.hpp).
#pragma once

#include "glyph_cells.hpp"
#include "glyph_sets.hpp"

#include <anvil/anvil.hpp>

#include <memory>

struct IDirect3DDevice9;
#include <string>
#include <string_view>

namespace unicode_patch {

// Replaces the two imports; false when they are not there (then no page gets a strip).
bool load_glyph_pages(anvil::Host& host);
// Around the font's load: a page the loader makes meanwhile gets a strip; afterwards its source,
// or null when the load made no page (the texture manager had it, or its format has no encoder).
// `path` is the font's file (font+0xE0) and `line` its line height and base. `density` (stage 3,
// text_pixels.hpp) is how many pixels a GUI unit of one of Mei's interface fonts takes on its page,
// the UI scale above 1; every other page keeps 1.
void begin_font_page(std::string_view path, float density) noexcept;
std::shared_ptr<GlyphSource> end_font_page(std::string_view path, FontLine line) noexcept;
// The game's Direct3D device, once a page was made (null before): stage 3 reads where its pixels are.
IDirect3DDevice9* glyph_device() noexcept;
// One log line: pages with a strip, glyphs drawn and refused, the time spent drawing.
std::string glyph_pages_summary();

}  // namespace unicode_patch

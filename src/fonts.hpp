// Mei's fonts (fonts/README.md): the game's own fonts have no glyph above U+00FF, so where
// the game would load one of them while a Chinese, Japanese or Korean translation, or one in a joined
// script such as Arabic or Devanagari, is in use (localisation.hpp, drawn_translation), the font loader takes Mei's font of the same size
// instead: a .fnt without glyphs whose page Mei draws from the system's fonts
// (docs/run-time-glyphs.md, stage 2; glyph_pages.cpp). Without such a translation the game
// keeps its own fonts, so English, French, German and Spanish look as without Mei. A font that
// a mod supplies stays, unless the player turns on mod_fonts.
#pragma once

#include <anvil/anvil.hpp>

#include <cstddef>
#include <string>

namespace unicode_patch {

// Finds the game functions the redirect calls; false when it cannot run. With `mod_fonts` a
// translation mod's fonts take Mei's too, picked by their names (glyph_cells.hpp mei_font_for).
bool load_font_redirect(anvil::Host& host, bool mod_fonts);
// From the font loader's entry (text_blocks.cpp), before the game loads `font`.
void redirect_font(void* font) noexcept;
// Which fonts were replaced and which stayed.
std::string font_redirect_summary();

}  // namespace unicode_patch

// The original's per-glyph text blocks and font loader blocks on Anvil's block
// replacements (text_blocks.cpp), so that the game draws, measures and wraps
// UTF-8 text, with the glyphs above U+00FF a font holds.
#pragma once

#include <anvil/anvil.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace unicode_patch {

// Replaces the blocks; returns how many.
std::size_t load_text_blocks(anvil::Host& host, std::vector<anvil::Change>& changes);

// The map label blocks; returns how many.
std::size_t load_map_blocks(anvil::Host& host, std::vector<anvil::Change>& changes);

// Scales the names on the map by the map_name_size setting, in percent: two blocks,
// none at 100. Returns how many.
std::size_t load_map_name_size(anvil::Host& host, std::vector<anvil::Change>& changes, int percent);

// The font loader keeps glyphs above U+00FF (limit, 3 blocks, the font
// destructor hook, the loader's entry, its file reader); with `system_glyphs` a character no font has is drawn
// from a system font onto the font's page (glyph_pages.hpp); with `redirect` as well, Mei's fonts,
// drawn the same way, take the place of the game's (fonts.cpp), and with `mod_fonts` of a
// translation mod's too. Returns how many changes.
std::size_t load_font_loader(anvil::Host& host, std::vector<anvil::Change>& changes, bool redirect,
                             bool system_glyphs, bool mod_fonts);
// How many glyphs above U+00FF the loaded fonts hold, on how many pages.
std::string font_loader_summary();

}  // namespace unicode_patch

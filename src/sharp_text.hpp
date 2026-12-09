// Sharp text above UI scale 1 (docs/run-time-glyphs.md, stage 3), in the game. One of Mei's interface
// fonts is drawn denser than its GUI units (text_pixels.hpp, glyph_pages.cpp, text_blocks.cpp); these
// blocks then draw its glyphs a texel to a pixel, as EU4 Harmony 1.2.0 does:
//
// - main text (0x15988E0), which draws straight to the screen: each glyph's corners go to pixel edges
//   (main_text_begin_block reads where the pixels are, main_text_quad_block moves the corners);
// - button and tooltip text (0x1596660), which draws into a texture of its own: the texture is made in
//   pixels rather than GUI units (texture_kept_block, texture_make_block), each glyph's corners are
//   kept as floats rather than cut to whole GUI units and go to the texture's pixel edges
//   (button_quad_block and three NOPs), and the texture is shown at its own size on pixel edges
//   (texture_shown_block).
//
// A font whose scale is 1 (every font but a dense one of Mei's) is drawn as the game draws it.
#pragma once

#include <anvil/anvil.hpp>

#include <cstddef>
#include <vector>

namespace unicode_patch {

// Installs the blocks; 0 and none of them when one cannot be made (then no font is drawn denser).
std::size_t load_sharp_text(anvil::Host& host, std::vector<anvil::Change>& changes);
// Whether the blocks are in: a font is drawn denser only then.
bool sharp_text_loaded() noexcept;

}  // namespace unicode_patch

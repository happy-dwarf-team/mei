// Mei's bundled fonts (fonts/README.md): the game's own fonts have no glyph above
// U+00FF, so where the game would load one of them while a Chinese, Japanese or Korean
// translation is in use (localisation.hpp, cjk_translation), the font loader takes Mei's
// atlas of the same size instead. Without one the game keeps its own fonts, so English,
// French, German and Spanish look as without Mei. A font that a mod supplies (an EU4DLL
// translation pack's) stays, as in the original (plugin.cpp load_font_atlas).
#pragma once

#include <anvil/anvil.hpp>

#include <cstddef>
#include <string>

namespace unicode_patch {

// Finds the game functions the redirect calls; false when it cannot run.
bool load_font_redirect(anvil::Host& host);
// From the font loader's entry (text_blocks.cpp), before the game loads `font`.
void redirect_font(void* font) noexcept;
// Which fonts were replaced and which stayed.
std::string font_redirect_summary();

}  // namespace unicode_patch

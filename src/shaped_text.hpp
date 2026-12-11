// Shaped text in the game (shaping.hpp): Arabic, Hebrew, Devanagari and the like, drawn, measured and
// wrapped by the game's own routines from a text of private characters that stands for theirs. Its
// places are the original's (text_hooks.asm, popup_hooks.asm, map_hooks.asm, native_paragraph.cpp).
#pragma once

#include <anvil/anvil.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace eu4unicode {
struct EngineString;
class ShapedParagraph;
}

namespace unicode_patch {

// What a routine of the game does with the text.
enum class ShapedUse : std::uint8_t {
    drawn,    // in the interface, with every format command
    tooltip,  // by the routine without flags and currency symbols
    map,      // a name on the map
};

// The text to take instead of `source` in `font`: itself unless it needs shaping and its font's page
// draws it. `pixels` is the width it wraps at in GUI units, 0 for a text that does not wrap. What it
// gives lives until this thread asked for a good many more.
const eu4unicode::EngineString* shaped_source(void* font, const eu4unicode::EngineString* source, float pixels,
                                              bool formatted, ShapedUse use) noexcept;

// The layout of a line of `text` as it is drawn in `font`, for the caret of a text field, in pixels
// of the font's page: `scale` GUI units each. Null for a text that is not shaped.
std::shared_ptr<const eu4unicode::ShapedParagraph> shaped_line(void* font, std::string_view text, bool formatted,
                                                               float& scale) noexcept;

// The hooks and blocks; returns how many.
std::size_t load_shaped_text(anvil::Host& host, std::vector<anvil::Change>& changes);

}  // namespace unicode_patch

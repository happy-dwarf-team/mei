// Text whose characters take their shape and place from their neighbours (Arabic, Hebrew, Devanagari,
// Thai, combining marks), without the game: laid out by DirectWrite through the original's
// paragraphs (shaped_paragraph.cpp) and turned into a text of private characters, one for each glyph
// in the order it is drawn, so that the game's own routines draw it character by character.
//
// The original draws such a text as one picture per run on pages of its own. Here each glyph is a
// picture of its own, kept on the font's page once for all texts that use it (glyph_sets.hpp), and
// what differs from text to text, the pen's way to the next glyph, is in the private character.
#pragma once

#include "glyph_cells.hpp"

#include <compare>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace eu4unicode {
struct GlyphRun;
}

namespace unicode_patch {

// The private characters: planes 15 and 16, whose last two characters of each are no characters.
inline constexpr std::uint32_t kFirstShaped = 0xF0000, kLastShaped = 0x10FFFD;
constexpr bool shaped_scalar(std::uint32_t scalar) noexcept {
    return scalar >= kFirstShaped && scalar <= kLastShaped && (scalar & 0xFFFE) != 0xFFFE;
}

// Whether `text` needs it. False at the first look for English, French, German, Spanish, Chinese,
// Japanese and Korean. `formatted`: with the game's colour codes and icons.
bool needs_shaping(std::string_view text, bool formatted) noexcept;

// A glyph's picture: of a face (its family's name and the size tell them apart), in quarters of a
// pixel along the line. No glyph (`family` empty) draws nothing.
struct ShapeInk {
    std::string family;
    std::uint16_t glyph = 0;
    std::uint8_t phase = 0;  // 0-3
    float em = 0;
    auto operator<=>(const ShapeInk&) const = default;
};
struct DrawnInk {
    Coverage coverage;  // empty without ink
    std::int32_t left = 0, top = 0;  // from the pen on the baseline; top < 0 above it
};
// One private character: its picture, moved by (`shift`, `drop`), and the pen's advance.
struct ShapeToken {
    ShapeInk ink;
    std::int16_t shift = 0, drop = 0, advance = 0;
    auto operator<=>(const ShapeToken&) const = default;
};

// Gives the private character of a token, whose picture `draw` makes; nothing when the page has no
// room, and the text stays as it is.
using TokenSource = std::function<std::optional<std::uint32_t>(const ShapeToken&, const std::function<DrawnInk()>& draw)>;

// What the game's font says of a text's icons, in pixels of the font's page. A negative width: the
// text is not shaped.
struct InlineMetrics {
    std::function<float(std::string_view name)> icon;
    std::function<float()> flag;
    std::function<float(std::string_view command)> symbol;
};

struct ShapeRequest {
    float em = 0;        // the font's size on its page, in pixels
    float width = 0;     // the line's, in the same pixels; 0 does not wrap
    float scale = 1;     // the font's: GUI units a pixel of its page takes
    bool formatted = false;
    bool map = false;    // a map name: one line, whose glyphs the game sets along a curve
};

// The size `text` is laid out at in a font of size `em`: a little smaller for the scripts whose marks
// above and below a letter reach into the lines next to it, which the game sets an em apart.
int shaped_size(std::string_view text, float em) noexcept;

// `text` without the first bytes of a character at its end, as a cut by bytes leaves them.
std::string_view whole_characters(std::string_view text) noexcept;

// The text to draw in place of `text`: private characters, the game's colour codes and icons, and
// line feeds. Nothing when a font has no glyph for a character, the text has a command the layout
// does not know, or `tokens` gives nothing.
std::optional<std::string> shape_text(std::string_view text, const ShapeRequest& request, const InlineMetrics& metrics,
                                      const TokenSource& tokens) noexcept;

}  // namespace unicode_patch

// The glyphs above U+00FF of the game's fonts, one set per font page (docs/run-time-glyphs.md,
// stage 0). The game keeps a font's 256 glyphs at font+0x120; the font loader blocks
// (text_blocks.cpp) raise its code point limit and keep the glyphs above it here.
//
// Fonts that load the same page (the same paths at font+0xE0 and font+0x100) read the same
// .fnt: the Simplified Chinese translation mod (2976470733) loads 6 files of about 21,500
// glyphs into 46 fonts, and Mei's atlases 5 into 47. The first font to read a page's file
// fills its set; the fonts after it share the set and skip their own copies. A set is
// sealed when its font has loaded: then a sorted array of code points and one of 16-byte
// records, read without a lock.
//
// A font is known by its table's 'A' glyph once the loader stored it, as in the original's
// glyph registry (glyph_registry.cpp): copies of a font share it.
#pragma once

#include "glyph_registry.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace unicode_patch {

using eu4unicode::NativeGlyph;

struct GlyphSetUsage {
    std::size_t fonts;   // fonts with glyphs above U+00FF
    std::size_t shared;  // of them, fonts that share an earlier font's set
    std::size_t pages;   // sets
    std::size_t glyphs;  // records in all sets
    std::size_t bytes;   // their code points and records
};

// While the loader reads a font's file. `table` is font+0x120 and `page` the font's
// page paths. Code points at or below 0xFF are the game's own table's, not these.
//
// The record of `scalar` this font's own file already gave (a duplicate line), or null.
// Null for a font that shares an earlier font's set: its file is not kept.
NativeGlyph* loading_glyph(void* const* table, std::string_view page, std::uint32_t scalar) noexcept;
// A record for the loader to fill, or null when the font shares an earlier font's set (the
// loader skips the line), for a code point outside U+0100-U+10FFFF or a surrogate, or when
// memory runs out.
NativeGlyph* allocate_glyph(void* const* table, std::string_view page, std::uint32_t scalar) noexcept;
// After the loader stored the font's 'A': the font is known by that glyph from now on.
void bind_glyph_font(void* const* table) noexcept;
// After the font's load: its set, if it filled one, becomes sorted and read-only.
void seal_glyph_font(void* const* table) noexcept;
// Before the game frees the font's table.
void release_glyph_font(void* const* table) noexcept;

// The text blocks: the font's glyph for `scalar` above U+00FF, or null.
const NativeGlyph* find_glyph(void* const* table, std::uint32_t scalar) noexcept;

GlyphSetUsage glyph_set_usage() noexcept;

}  // namespace unicode_patch

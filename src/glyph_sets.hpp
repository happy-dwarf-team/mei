// The glyphs above U+00FF of the game's fonts, one set per font page (docs/run-time-glyphs.md,
// stage 0). The game keeps a font's 256 glyphs at font+0x120; the font loader blocks
// (text_blocks.cpp) raise its code point limit and keep the glyphs above it here.
//
// Fonts that load the same page (the same paths at font+0xE0 and font+0x100) read the same
// .fnt: the Simplified Chinese translation mod (2976470733) loads 6 files of about 21,500
// glyphs into 46 fonts, and Mei's fonts 5 into 47. The first font to read a page's file
// fills its set; the fonts after it share the set and skip their own copies. A set is
// sealed when its font has loaded: then a sorted array of code points and one of 16-byte
// records, read without a lock.
//
// A font is known by its table's 'A' glyph once the loader stored it, as in the original's
// glyph registry (glyph_registry.cpp): copies of a font share it.
#pragma once

#include "glyph_registry.hpp"
#include "shaping.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace unicode_patch {

using eu4unicode::NativeGlyph;

struct GlyphSetUsage {
    std::size_t fonts = 0;    // fonts with glyphs above U+00FF
    std::size_t shared = 0;   // of them, fonts that share an earlier font's set
    std::size_t pages = 0;    // sets
    std::size_t glyphs = 0;   // records in all sets
    std::size_t bytes = 0;    // their code points and records
    std::size_t drawn = 0;    // glyphs a source drew at run time (stage 1)
    std::size_t refused = 0;  // characters a source could not draw
    std::size_t byte_glyphs = 0;  // of the 256 of fonts without glyphs (stage 2), drawn
    std::size_t shapes = 0;       // pictures of shaped text's glyphs (shaping.hpp)
    std::size_t tokens = 0;       // private characters that draw them
    std::size_t texts = 0;        // shaped texts kept
};

// The page's own glyphs, for a source that fits a new glyph to them.
class GlyphLookup {
public:
    virtual const NativeGlyph* find(std::uint32_t scalar) const noexcept = 0;

protected:
    ~GlyphLookup() = default;
};

// A page that draws a glyph its file lacks (docs/run-time-glyphs.md, stage 1: glyph_pages.cpp).
class GlyphSource {
public:
    virtual ~GlyphSource() = default;
    // Draws `scalar` onto the page and fills `record`; false when no face has it or the page is
    // full. Called once per character and page, under the page's lock.
    virtual bool draw(std::uint32_t scalar, const GlyphLookup& own, NativeGlyph& record) noexcept = 0;
    // Stage 2: one of the font's 256 glyphs (Latin-1 and Windows-1252) on a page with none of its
    // own (Mei's fonts); false on any other page. Called once per byte and page, under its lock.
    virtual bool draw_byte(std::uint32_t scalar, NativeGlyph& record) noexcept {
        (void)scalar, (void)record;
        return false;
    }
    // Stage 3: how many pixels of the page a GUI unit of its fonts takes (text_pixels.hpp); 1 for a
    // page whose glyphs are as large as their GUI units.
    virtual float density() const noexcept { return 1.0f; }
    // Shaped text (shaping.hpp): the size its glyphs are drawn at, in pixels of the page, 0 when the
    // page draws none, and the picture of one, its record with the pen at 0 and no advance. Called
    // under the page's lock.
    virtual float shaped_em(const GlyphLookup& own) noexcept {
        (void)own;
        return 0.0f;
    }
    virtual bool draw_shape(const DrawnInk& ink, NativeGlyph& record) noexcept {
        (void)ink, (void)record;
        return false;
    }
};

// While the loader reads a font's file. `table` is font+0x120 and `page` the font's
// page paths. Code points at or below 0xFF are the game's own table's, not these.
//
// The record of `scalar` this font's own file already gave (a duplicate line), or null.
// Null for a font that shares an earlier font's set: its file is not kept.
NativeGlyph* loading_glyph(void* const* table, std::string_view page, std::uint32_t scalar) noexcept;
// A record for the loader to fill, or null when the font shares an earlier font's set
// (page_holds: the loader goes on to the next line), for a code point outside U+0100-U+10FFFF
// or a surrogate, or when memory runs out.
NativeGlyph* allocate_glyph(void* const* table, std::string_view page, std::uint32_t scalar) noexcept;
// After allocate_glyph gave null: the font's page was read before (by an earlier font, or by this
// one), so its set already answers for `scalar`, and the line is no error.
bool page_holds(void* const* table, std::uint32_t scalar) noexcept;
// Whether the page has a set now.
bool page_has_set(std::string_view page) noexcept;
// The font shares the page's set without reading its file (font_files.hpp); false when it has none.
bool share_page_set(void* const* table, std::string_view page) noexcept;
// After the loader stored the font's 'A': the font is known by that glyph from now on.
void bind_glyph_font(void* const* table) noexcept;
// After the font's load: its set, if it filled one, becomes sorted and read-only.
void seal_glyph_font(void* const* table) noexcept;
// Before the game frees the font's table.
void release_glyph_font(void* const* table) noexcept;

// The text blocks: the font's glyph for `scalar` above U+00FF (of its file or drawn), or null.
const NativeGlyph* find_glyph(void* const* table, std::uint32_t scalar) noexcept;

// At the end of the font's load: the page's source of missing glyphs. The first source a page
// gets stays (null keeps it); the font gets an entry even without glyphs above U+00FF, so a
// later font of the page shares the source.
void attach_glyph_source(void* const* table, std::string_view page, std::shared_ptr<GlyphSource> source) noexcept;
// The density of the source of the font's set (GlyphSource::density), 1 without one.
float glyph_source_density(void* const* table) noexcept;
// After find_glyph found nothing: the glyph the page's source draws, or null (no source, or the
// source could not draw it; it is not asked again).
const NativeGlyph* draw_glyph(void* const* table, std::uint32_t scalar) noexcept;

// Stage 2, after the font's load, before its 'A' is stored: the glyph of byte `id` that draws
// `scalar`, as the page's source draws it (once per page), or nothing.
std::optional<NativeGlyph> byte_glyph(void* const* table, std::uint32_t id, std::uint32_t scalar) noexcept;

// Shaped text on the font's page: the size of its glyphs (0: the page draws none), the private
// character that draws `token` on this page (shaping.hpp's TokenSource) and the texts made so far.
float shaped_em(void* const* table) noexcept;
std::optional<std::uint32_t> shaped_token(void* const* table, const ShapeToken& token,
                                          const std::function<DrawnInk()>& draw) noexcept;
// The text kept under `key`, else what `make` gives, which is kept too, also when it gives nothing (null).
std::shared_ptr<const std::string> shaped_text(void* const* table, const std::string& key,
                                               const std::function<std::optional<std::string>()>& make) noexcept;

GlyphSetUsage glyph_set_usage() noexcept;

}  // namespace unicode_patch

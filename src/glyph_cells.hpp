// The parts of a run-time glyph that need no game and no GPU (docs/run-time-glyphs.md, stage 1):
// the strip of rows a font page gets below its file's pixels, the packing of glyph cells into it,
// the cell's pixels in the page's format, the tone curve and the glyph's metrics in the font.
//
// The shelf packer, the tone curve and the line fit follow EU4 Harmony 1.2.0's glyph atlas
// (MIT), adapted.
#pragma once

#include "glyph_registry.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace unicode_patch {

using eu4unicode::NativeGlyph;

// The page formats a glyph can be written in (D3DFORMAT values).
enum class PageFormat : std::uint32_t {
    argb = 21,          // D3DFMT_A8R8G8B8
    a8 = 28,            // D3DFMT_A8: only Mei's map page with distance fields (stage 4)
    dxt3 = 0x33545844,  // 'DXT3'
    dxt5 = 0x35545844,  // 'DXT5'
};
std::optional<PageFormat> page_format(std::uint32_t d3d_format) noexcept;  // of a file's page
bool block_format(PageFormat format) noexcept;

// Whether a page of one of Mei's fonts is this version's, which has nothing on it and is made whole. A
// larger one holds the glyphs its .fnt lists (Mei 0.9.1's mei-fonts.zip, left in a mod).
constexpr bool empty_page(std::uint32_t width, std::uint32_t height) noexcept { return width <= 4 && height <= 4; }

// The rows a page of `height` rows gets below its file's pixels: max(256, height / 8) for a mod's
// or Mei's page, 128 for one of the game's own, never past `max_height` (the device's
// MaxTextureHeight) or 16,384 (a glyph's coordinates are signed 16-bit). A multiple of 4 (a
// block format's rows), or of 64 on a page with mips (each level keeps whole cells). 0 when less
// than one cell row would fit.
std::uint32_t strip_rows(std::uint32_t height, bool game_page, bool mips, std::uint32_t max_height) noexcept;

// Cells for glyphs in the strip, shelf by shelf, left to right. Cells start on multiples of
// `align` and their size is rounded up to it.
class ShelfPacker {
public:
    ShelfPacker() = default;
    ShelfPacker(std::uint32_t width, std::uint32_t top, std::uint32_t bottom, std::uint32_t align) noexcept;
    struct Cell {
        std::uint32_t x, y, width, height;
    };
    // A cell of at least width × height, or nothing when the strip is full.
    std::optional<Cell> place(std::uint32_t width, std::uint32_t height) noexcept;
    std::uint32_t used_rows() const noexcept { return shelf_y_ + shelf_height_ - top_; }
    std::uint32_t rows() const noexcept { return bottom_ - top_; }

private:
    std::uint32_t width_ = 0, top_ = 0, bottom_ = 0, align_ = 4;
    std::uint32_t shelf_x_ = 0, shelf_y_ = 0, shelf_height_ = 0;
};

// Coverage (0–255, one byte a pixel, `width` × `height`, rows of `width`).
struct Coverage {
    std::uint32_t width = 0, height = 0;
    std::vector<std::uint8_t> alpha;
    std::uint8_t at(std::uint32_t x, std::uint32_t y) const noexcept {
        return x < width && y < height ? alpha[static_cast<std::size_t>(y) * width + x] : 0;
    }
};

// The coverage placed at (`left`, `top`) in a cell of `width` × `height`, the rest empty.
Coverage place_coverage(const Coverage& glyph, std::uint32_t left, std::uint32_t top, std::uint32_t width,
                        std::uint32_t height);
// The next mip level: each pixel the mean of a 2×2 box (an odd edge keeps its last column or row).
Coverage half_coverage(const Coverage& coverage);

// Harmony's tone curve for light ink: the coverage encoded as sRGB, so antialiased strokes keep
// the weight of the mods' bitmap glyphs when the game blends them linearly.
const std::array<std::uint8_t, 256>& light_tone() noexcept;
void apply_tone(Coverage& coverage, const std::array<std::uint8_t, 256>& tone) noexcept;

// The cell's pixels in the page's format, rows of `pitch` bytes (a row of 4×4 blocks in a block
// format), each pixel the ink (0xRRGGBB) with the coverage as alpha. A block format needs a
// width and height that are multiples of 4.
std::size_t cell_pitch(PageFormat format, std::uint32_t width) noexcept;
std::size_t cell_rows(PageFormat format, std::uint32_t height) noexcept;
void encode_cell(PageFormat format, const Coverage& coverage, std::uint32_t ink, std::uint8_t* out,
                 std::size_t pitch) noexcept;
// The alpha of a cell encode_cell wrote (for the tests) and its colour at (x, y); a8 has none (0).
Coverage decode_alpha(PageFormat format, const std::uint8_t* data, std::size_t pitch, std::uint32_t width,
                      std::uint32_t height);
std::uint32_t decode_color(PageFormat format, const std::uint8_t* data, std::size_t pitch, std::uint32_t x,
                           std::uint32_t y) noexcept;

// The mean colour (0xRRGGBB) of the nearly opaque pixels of a page level, for the ink of a map
// page's new glyphs; `fallback` when none.
std::uint32_t ink_of(PageFormat format, const std::uint8_t* data, std::size_t pitch, std::uint32_t width,
                     std::uint32_t height, std::uint32_t fallback) noexcept;

// A glyph's ink box as the rasterizer gives it: its top-left pixel from the pen on the baseline
// (top < 0 above the baseline) and the pen's advance, in pixels.
struct InkBox {
    std::int32_t left = 0, top = 0;
    std::uint32_t width = 0, height = 0;
    float advance = 0;
};
// The face's vertical metrics in design units.
struct FaceMetrics {
    std::uint32_t units_per_em = 1;
    std::uint32_t ascent = 1, descent = 0;
};
// The font's line: line height and base (font+0x960, font+0x964).
struct FontLine {
    std::int32_t line_height = 0, base = 0;
};

// The em in pixels: the reference glyph's advance (a Han, kana or Hangul glyph of the page),
// else the face's ascent and descent fitted into the line height.
float fit_em(const NativeGlyph* reference, FontLine line, FaceMetrics face) noexcept;
// The record of a new glyph whose cell is at (x, y). With a reference glyph of the page and the
// same character's ink box in the system face (`reference_box`), the new glyph sits where the
// page's own would; otherwise its baseline is the font's base.
NativeGlyph fit_glyph(const InkBox& box, std::uint32_t x, std::uint32_t y, const NativeGlyph* reference,
                      const InkBox* reference_box, FontLine line) noexcept;

// The characters a page's own glyphs can be a reference for, most used first.
std::span<const std::uint32_t> reference_scalars() noexcept;

// Stage 2: the character a font's glyph `id` (0-255) draws, as the game's fonts hold them: Latin-1,
// and at 0x80-0x9F Windows-1252. 0 for a control character or a byte Windows-1252 leaves out.
std::uint32_t byte_scalar(std::uint32_t id) noexcept;

// Stage 2: which of Mei's fonts (ui-14, ui-16, ui-18, ui-24, map) takes the place of a font whose
// file is `name` (gfx/fonts/<name>.fnt). The game's own 24 as the original maps them; a
// translation mod's (`mod`) by its name too, else by the last number in it (zh-hans-18 → ui-18,
// Trad-zh-12 → ui-14, *map* or a number above 40 → map). Empty when none fits.
std::string_view mei_font_for(std::string_view name, bool mod) noexcept;

}  // namespace unicode_patch

// Sharp text above UI scale 1 (docs/run-time-glyphs.md, stage 3), without the game: the arithmetic of
// fonts drawn denser than their GUI units, as EU4 Harmony 1.2.0 does it (text/unicode/fill.rs,
// pixels.rs, buttons.rs).
//
// The game draws every font's glyphs `scale` times larger than its UI scale says, with a linear filter
// (1.25 times at 1.25), so their texels fall between pixels and text is soft. One of Mei's interface
// fonts is drawn that many times denser instead: its glyphs as many times larger on its page, its
// scale (`font+0x968`, which every text path multiplies the line height and each glyph's size, offsets
// and advance by) one over as much, so that it takes the same GUI units and reaches the window a texel
// to a pixel. Its glyphs' corners are then put on pixel edges as text is drawn (sharp_text.cpp).
#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace unicode_patch {

// The densest a font is drawn: at UI scale 4 a 24-pixel line takes 96 pixels of the page.
inline constexpr float kMostDense = 4.0f;

// How many pixels of its page a GUI unit of an interface font takes at UI scale `ui_scale` (the
// context's, as the font loads): the scale when above 1, at most kMostDense; 1 otherwise.
float font_density(float ui_scale) noexcept;

// A font's line drawn `density` times denser: the line height the font keeps and its scale. The game
// takes a line as `(line height * scale)` cut to an int, so the line height is the least at or above
// `line * density` that gives `line` again. None when none does (it always does up to kMostDense).
struct DenseLine {
    std::int32_t line_height = 0;
    float scale = 1.0f;
};
std::optional<DenseLine> dense_line(std::int32_t line, float density) noexcept;

// A glyph's advance on a page drawn `density` times denser, for `advance`, its own at UI scale 1 in
// a font of `line` GUI units: whole pixels that take as much of a line as the whole pixels it takes
// at UI scale 1, so that a text that fits its box there fits it at every scale. The nearest, half a
// pixel down; for a full-width glyph never more, as a line of those gains as much on each.
std::int16_t dense_advance(float advance, std::int32_t line, float density) noexcept;

// The side of one of Mei's interface pages drawn `density` times denser: `side` grown with the
// density, in steps of 256, so that it holds about as many glyphs; at most `most`.
std::uint32_t dense_page_side(std::uint32_t side, float density, std::uint32_t most) noexcept;

// How GUI units become pixels: x in pixels is `ax * x + bx`, y is `ay * y + by`; GUI y grows upward,
// so `ay` is negative.
struct PixelTransform {
    float ax = 0, bx = 0, ay = 0, by = 0;
};
struct Viewport {
    float x = 0, y = 0, width = 0, height = 0;
};
// From a projection, the vertex shader's constants c0 to c3 as 16 floats, and the viewport: none for
// anything but a plain 2D projection.
std::optional<PixelTransform> pixel_transform(const std::array<float, 16>& m, Viewport viewport) noexcept;
// Puts `t` into `m`, a plain 2D projection with `viewport`.
void write_transform(PixelTransform t, std::array<float, 16>& m, Viewport viewport) noexcept;

// A glyph's corners in GUI units, before the origin is added.
struct GlyphQuad {
    float left = 0, right = 0, bottom = 0, top = 0;
};
// `exact`, `width` by `height` texels, moved so that with the origin (`ox`, `oy`) added its edges fall
// on pixel edges and it is as many pixels wide and tall: none when `t` does not draw it about a texel
// to a pixel. In Direct3D 9 pixel `k` is centred on `k`, so its edges are at `k - 0.5` and `k + 0.5`.
// A glyph goes to the pixel its own density puts it at, so that a texture a little denser than its
// glyphs (sized up to whole pixels) does not spread them apart along a line.
std::optional<GlyphQuad> snap_quad(PixelTransform t, float ox, float oy, GlyphQuad exact, int width,
                                   int height) noexcept;

// A text texture of `texels` that `t` shows over a mesh of `size` GUI units, from `corner` (its
// bottom left) to `extent` from it: `t` changed so that the texture's edges fall on pixel edges and it
// is shown a texel to a pixel. None when the mesh is cut or turned (`extent` is not `size`), or when
// `t` does not show the texture about a texel to a pixel (the texture is the size in pixels rounded
// up).
std::optional<PixelTransform> show_texture(PixelTransform t, std::array<float, 2> corner, std::array<float, 2> extent,
                                           std::array<std::int32_t, 2> size,
                                           std::array<std::uint32_t, 2> texels) noexcept;

// The pixels a text texture of `size` GUI units takes for text drawn from glyphs of `scale` GUI units
// a pixel (a font's scale): as many pixels a GUI unit as the glyphs have, and powers of two when the
// game makes them so. `size` itself for a scale of 1.
std::array<std::int32_t, 2> texture_pixels(float scale, std::array<std::int32_t, 2> size,
                                           bool powers_of_two) noexcept;

}  // namespace unicode_patch

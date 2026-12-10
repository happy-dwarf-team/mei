// Sharp text above UI scale 1 without the game (text_pixels.cpp): the density, the dense line, the
// page's side, the pixels of a projection, a glyph put on pixel edges, a text texture shown at its
// size and its size in pixels. The cases of EU4 Harmony 1.2.0's own tests (pixels.rs, fill.rs).
#include "text_pixels.hpp"

#include <cmath>
#include <cstdio>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++g_failures;
    }
}

using namespace unicode_patch;

void densities() {
    check(font_density(1.0f) == 1.0f, "UI scale 1: 1");
    check(font_density(0.8f) == 1.0f, "below 1: 1");
    check(font_density(1.25f) == 1.25f, "1.25: 1.25");
    check(font_density(6.0f) == kMostDense, "at most 4");
    check(font_density(std::nanf("")) == 1.0f, "no number: 1");
    for (const std::int32_t line : {11, 14, 16, 18, 24, 31}) {
        for (const float density : {1.0f, 1.1f, 1.25f, 1.5f, 1.75f, 2.0f, 3.0f, 4.0f}) {
            const auto dense = dense_line(line, density);
            check(dense.has_value(), "a dense line at every density");
            if (!dense) continue;
            check(static_cast<std::int32_t>(static_cast<float>(dense->line_height) * dense->scale) == line,
                  "the game takes the old line from it");
            check(static_cast<float>(dense->line_height) >= static_cast<float>(line) * density,
                  "at least the line times the density");
        }
    }
    check(dense_line(18, 1.25f)->line_height == 23, "18 at 1.25: 23 (22.5 up)");
    check(!dense_line(0, 1.25f), "no line: none");
    check(dense_advance(18.0f, 18, 1.25f) == 22, "a full-width glyph never takes more of a line: 22 of 22.5");
    check(dense_advance(18.0f, 18, 1.1f) == 19, "nor at 1.1: 19 of 19.8");
    check(dense_advance(9.42f, 18, 1.25f) == 11, "a letter 9 wide at scale 1: 11 of 11.25, not its own 11.78");
    check(dense_advance(9.6f, 18, 1.25f) == 12, "one 10 wide: 12.5 down");
    check(dense_advance(6.8f, 18, 1.25f) == 9, "one 7 wide: 8.75 up");
    check(dense_advance(4.2f, 18, 1.25f) == 5 && dense_advance(0.0f, 18, 1.25f) == 0, "whole pixels stay whole");
    for (const float advance : {0.0f, 4.4f, 9.6f, 16.0f, 18.0f})
        for (const float density : {1.0f, 2.0f, 3.0f, 4.0f})
            check(static_cast<float>(dense_advance(advance, 16, density)) == std::round(advance) * density,
                  "at a whole scale the advance is the one at scale 1 as many times over");
    check(dense_page_side(2048, 1.0f, 16384) == 2048, "a page at 1 keeps its side");
    check(dense_page_side(2048, 1.25f, 16384) == 2560, "1.25: 2560");
    check(dense_page_side(2048, 1.1f, 16384) == 2304, "1.1: up to 256");
    check(dense_page_side(2048, 4.0f, 4096) == 4096, "never past the device's limit");
}

Viewport viewport(float width, float height) { return {0, 0, width, height}; }

// The interface's projection at 3840x2160 and a scale of `s`, moved by (tx, ty), as the game sets it.
PixelTransform screen(float s, float tx, float ty) {
    const float w = 3840.0f / s, h = 2160.0f / s;
    std::array<float, 16> m{};
    m[0] = 2.0f / w, m[5] = 2.0f / h, m[10] = 1.0f, m[12] = tx, m[13] = ty, m[15] = 1.0f;
    return *pixel_transform(m, viewport(3840, 2160));
}

bool on_pixel_edges(PixelTransform t, float ox, float oy, GlyphQuad q) {
    const auto px = [&](float v) { return t.ax * (v + ox) + t.bx + 0.5f; };
    const auto py = [&](float v) { return t.ay * (v + oy) + t.by + 0.5f; };
    for (const float e : {px(q.left), px(q.right), py(q.top), py(q.bottom)})
        if (std::fabs(e - std::round(e)) >= 1e-3f) return false;
    return true;
}

void glyphs() {
    for (const auto& [s, tx] : {std::pair{1.5f, 0.56875f}, std::pair{1.6f, -0.22416669f}, std::pair{1.0f, 0.3f}}) {
        const auto t = screen(s, tx, -0.1377778f);
        // A 22 by 21 glyph at a pen between pixels, as main text has it.
        const GlyphQuad exact{103.3f, 103.3f + 22.0f / s, 40.1f, 40.1f + 21.0f / s};
        const auto q = snap_quad(t, -0.5f, 0.5f, exact, 22, 21);
        check(q.has_value(), "a glyph drawn a texel to a pixel is snapped");
        if (!q) continue;
        check(on_pixel_edges(t, -0.5f, 0.5f, *q), "its edges on pixel edges");
        check(std::fabs(t.ax * (q->right - q->left) - 22.0f) < 1e-3f, "22 pixels wide");
        check(std::fabs(-t.ay * (q->top - q->bottom) - 21.0f) < 1e-3f, "21 pixels tall");
        check(std::fabs(t.ax * (q->left - exact.left)) <= 1.0f, "moved by less than a pixel");
    }
    // 149 by 31 GUI units drawn into a texture of 239 by 50 pixels, as a button's text is at 1.6.
    std::array<float, 16> m{};
    m[0] = 2.0f / 149.0f, m[5] = 2.0f / 31.0f, m[10] = 1.0f, m[12] = -1.0f, m[13] = -1.0f, m[15] = 1.0f;
    const auto t = *pixel_transform(m, viewport(239, 50));
    const auto glyph = [](float pen) { return GlyphQuad{pen, pen + 13.75f, 9.125f, 22.25f}; };
    const auto a = snap_quad(t, -0.5f, 0.5f, glyph(46.5f), 22, 21);
    const auto b = snap_quad(t, -0.5f, 0.5f, glyph(46.5f + 13.75f * 20.0f), 22, 21);
    check(a && b, "a texture a little denser than its glyphs still snaps them");
    if (a && b) {
        check(on_pixel_edges(t, -0.5f, 0.5f, *a) && on_pixel_edges(t, -0.5f, 0.5f, *b), "both on pixel edges");
        check(std::fabs(t.ax * (b->left - a->left) - 440.0f) < 1e-2f, "twenty glyphs on, still 22 pixels a glyph");
    }
    // A bitmap font's 12-pixel glyph drawn 1.6 times larger is left alone.
    check(!snap_quad(screen(1.6f, 0, 0), -0.5f, 0.5f, {10, 22, 0, 14}, 12, 14), "a stretched glyph is left alone");
}

std::array<float, 16> placed(float s, float x, float y) {
    const float w = 3840.0f / s, h = 2160.0f / s;
    std::array<float, 16> m{};
    m[0] = 2.0f / w, m[5] = 2.0f / h, m[10] = 1.0f, m[12] = 2.0f * x / w - 1.0f, m[13] = 2.0f * y / h - 1.0f,
    m[15] = 1.0f;
    return m;
}

void projections_and_textures() {
    std::array<float, 16> m{};
    m[0] = 0.001f, m[5] = 0.001f, m[10] = 1.0f, m[15] = 1.0f;
    check(pixel_transform(m, viewport(100, 100)).has_value(), "a plain projection has pixels");
    m[1] = 0.0005f;
    check(!pixel_transform(m, viewport(100, 100)), "a turned one has none");

    // The treasury tooltip at 1.5 and a button's text at 1.6, both at places between pixels.
    const auto v = viewport(3840, 2160);
    struct Case {
        float s;
        std::array<std::int32_t, 2> size;
        std::array<std::uint32_t, 2> texels;
        float x, y;
    };
    for (const auto& c : {Case{1.5f, {358, 292}, {537, 438}, 1001, 517}, Case{1.6f, {149, 31}, {239, 50}, 931, 420}}) {
        auto mm = placed(c.s, c.x, c.y);
        const auto t = *pixel_transform(mm, v);
        const std::array<float, 2> corner{-0.5f, 0.5f};
        const std::array<float, 2> extent{static_cast<float>(c.size[0]), static_cast<float>(c.size[1])};
        const auto shown = show_texture(t, corner, extent, c.size, c.texels);
        check(shown.has_value(), "a texture made a texel to a pixel is shown at its size");
        if (!shown) continue;
        write_transform(*shown, mm, v);
        const auto back = *pixel_transform(mm, v);
        check(std::fabs(back.ax - shown->ax) < 1e-2f && std::fabs(back.bx - shown->bx) < 1e-2f &&
                  std::fabs(back.ay - shown->ay) < 1e-2f && std::fabs(back.by - shown->by) < 1e-2f,
              "written and read back");
        const float left = back.ax * corner[0] + back.bx + 0.5f, bottom = back.ay * corner[1] + back.by + 0.5f;
        const float right = left + back.ax * extent[0], top = bottom + back.ay * extent[1];
        bool edges = true;
        for (const float e : {left, right, bottom, top}) edges = edges && std::fabs(e - std::round(e)) < 1e-2f;
        check(edges, "the texture's edges on pixel edges");
        check(std::fabs(right - left - static_cast<float>(c.texels[0])) < 1e-2f &&
                  std::fabs(bottom - top - static_cast<float>(c.texels[1])) < 1e-2f,
              "a texel to a pixel");
    }
    const auto t = *pixel_transform(placed(1.5f, 1001, 517), v);
    check(!show_texture(t, {-0.5f, 0.5f}, {358, 292}, {358, 292}, {358, 292}), "a stretched texture is left alone");
    check(!show_texture(t, {-0.5f, 0.5f}, {356, 292}, {358, 292}, {537, 438}), "a cut mesh is left alone");

    check(texture_pixels(1.0f, {150, 31}, false) == std::array<std::int32_t, 2>{150, 31}, "scale 1: GUI units");
    check(texture_pixels(1.0f / 1.5f, {100, 31}, false) == std::array<std::int32_t, 2>{150, 47}, "1.5: up to pixels");
    check(texture_pixels(1.0f / 1.6f, {149, 31}, false) == std::array<std::int32_t, 2>{239, 50}, "1.6: 239 by 50");
    check(texture_pixels(1.0f / 1.5f, {100, 31}, true) == std::array<std::int32_t, 2>{256, 64}, "powers of two");
}

}  // namespace

int text_pixels_tests() {
    densities();
    glyphs();
    projections_and_textures();
    return g_failures;
}

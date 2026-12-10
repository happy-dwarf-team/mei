// Sharp text above UI scale 1: the arithmetic (text_pixels.hpp), after EU4 Harmony 1.2.0 (MIT).
#include "text_pixels.hpp"

#include <algorithm>
#include <cmath>

namespace unicode_patch {

float font_density(float ui_scale) noexcept {
    return std::isfinite(ui_scale) && ui_scale > 1.0f ? std::min(ui_scale, kMostDense) : 1.0f;
}

std::optional<DenseLine> dense_line(std::int32_t line, float density) noexcept {
    if (line <= 0 || !(density >= 1.0f) || density > kMostDense) return std::nullopt;
    const float scale = 1.0f / density;
    const auto least = static_cast<std::int32_t>(std::ceil(static_cast<float>(line) * density));
    for (std::int32_t l = least; l < least + 2; ++l)
        if (static_cast<std::int32_t>(static_cast<float>(l) * scale) == line) return DenseLine{l, scale};
    return std::nullopt;
}

std::int16_t dense_advance(float advance, std::int32_t line, float density) noexcept {
    // The density is a scale the game keeps as a float: the slack keeps 20.000001 at 20.
    constexpr float kSlack = 0.001f;
    const auto plain = std::max(0L, std::lround(advance));
    const float pixels = static_cast<float>(plain) * std::clamp(density, 1.0f, kMostDense);
    return static_cast<std::int16_t>(plain >= line ? std::floor(pixels + kSlack) : std::ceil(pixels - 0.5f - kSlack));
}

std::uint32_t dense_page_side(std::uint32_t side, float density, std::uint32_t most) noexcept {
    const float grown = static_cast<float>(side) * std::clamp(density, 1.0f, kMostDense);
    const auto steps = static_cast<std::uint32_t>(std::ceil(grown / 256.0f));
    return std::min(steps * 256u, most);
}

std::optional<PixelTransform> pixel_transform(const std::array<float, 16>& m, Viewport v) noexcept {
    const bool plain = m[1] == 0.0f && m[4] == 0.0f && m[8] == 0.0f && m[9] == 0.0f && m[3] == 0.0f &&
                       m[7] == 0.0f && m[11] == 0.0f && m[15] == 1.0f;
    const PixelTransform t{m[0] * v.width / 2.0f, (m[12] + 1.0f) * v.width / 2.0f + v.x, -m[5] * v.height / 2.0f,
                           (1.0f - m[13]) * v.height / 2.0f + v.y};
    if (!plain || !(t.ax > 0.0f) || !(t.ay < 0.0f)) return std::nullopt;
    return t;
}

void write_transform(PixelTransform t, std::array<float, 16>& m, Viewport v) noexcept {
    m[0] = t.ax * 2.0f / v.width;
    m[12] = (t.bx - v.x) * 2.0f / v.width - 1.0f;
    m[5] = -t.ay * 2.0f / v.height;
    m[13] = 1.0f - (t.by - v.y) * 2.0f / v.height;
}

std::optional<GlyphQuad> snap_quad(PixelTransform t, float ox, float oy, GlyphQuad exact, int width,
                                   int height) noexcept {
    const auto w = static_cast<float>(width), h = static_cast<float>(height);
    const float across = exact.right - exact.left, down = exact.top - exact.bottom;
    const auto near = [](float pixels, float texels) { return std::fabs(pixels - texels) <= 0.5f + texels * 0.015f; };
    if (w < 1.0f || h < 1.0f || !near(t.ax * across, w) || !near(-t.ay * down, h)) return std::nullopt;
    const float left = std::round((w / across) * (exact.left + ox) + t.bx + 0.5f);
    const float top = std::round(-(h / down) * (exact.top + oy) + t.by + 0.5f);
    const auto x = [&](float edge) { return (edge - 0.5f - t.bx) / t.ax - ox; };
    const auto y = [&](float edge) { return (edge - 0.5f - t.by) / t.ay - oy; };
    return GlyphQuad{x(left), x(left + w), y(top + h), y(top)};
}

std::optional<PixelTransform> show_texture(PixelTransform t, std::array<float, 2> corner, std::array<float, 2> extent,
                                           std::array<std::int32_t, 2> size,
                                           std::array<std::uint32_t, 2> texels) noexcept {
    const auto width = static_cast<float>(size[0]), height = static_cast<float>(size[1]);
    const auto across = static_cast<float>(texels[0]), down = static_cast<float>(texels[1]);
    const auto rounded_up = [](float pixels, float count) { return count >= pixels - 0.01f && count < pixels + 1.01f; };
    if (width < 1.0f || height < 1.0f || extent[0] != width || extent[1] != height ||
        !rounded_up(t.ax * width, across) || !rounded_up(-t.ay * height, down))
        return std::nullopt;
    const float ax = across / width, ay = -down / height;
    const float left = std::round(t.ax * corner[0] + t.bx + 0.5f) - 0.5f;
    const float bottom = std::round(t.ay * corner[1] + t.by + 0.5f) - 0.5f;
    return PixelTransform{ax, left - ax * corner[0], ay, bottom - ay * corner[1]};
}

std::array<std::int32_t, 2> texture_pixels(float scale, std::array<std::int32_t, 2> size,
                                           bool powers_of_two) noexcept {
    if (!(scale > 0.0f && scale < 1.0f)) return size;
    std::array<std::int32_t, 2> pixels{};
    for (std::size_t i = 0; i < 2; ++i) {
        // The scale is one over the density as a float: the slack keeps 150.00001 pixels at 150.
        auto v = static_cast<std::int32_t>(
            std::max(1.0, std::ceil(static_cast<double>(size[i]) / static_cast<double>(scale) - 1e-3)));
        if (powers_of_two) {
            std::uint32_t p = 1;
            while (p < static_cast<std::uint32_t>(v)) p <<= 1;
            v = static_cast<std::int32_t>(p);
        }
        pixels[i] = v;
    }
    return pixels;
}

}  // namespace unicode_patch

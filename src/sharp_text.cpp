// Sharp text above UI scale 1 in the game (sharp_text.hpp), after EU4 Harmony 1.2.0 (MIT):
// text/unicode/pixels.rs and buttons.rs.
#include "sharp_text.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <exception>
#include <optional>

#include <windows.h>
#include <d3d9.h>
#include <xmmintrin.h>

#include "symbols.gen.hpp"

#include "glyph_pages.hpp"
#include "text_pixels.hpp"

namespace unicode_patch {

namespace {

using anvil::Cpu;

template <class T> T& at(std::uintptr_t address) noexcept { return *reinterpret_cast<T*>(address); }

// The font's fields: its scale (f32, 1 unless it is drawn denser), its page's width (u32).
constexpr std::uintptr_t kFontScale = 0x968, kFontPageWidth = 0x978;
// A text texture's element (text_texture.rs of Harmony): the texture's wrapper (its
// IDirect3DTexture9 first), the text's size in GUI units (i32 each), the mesh's first vertex and its
// extent to the last (f32 each).
constexpr std::uintptr_t kElementTexture = 0x278, kElementSize = 0x280, kElementCorner = 0x2C8,
                         kElementExtent = 0x2D0;

std::atomic<bool> g_loaded{false};
const std::uint8_t* g_powers_of_two = nullptr;
std::uintptr_t g_texture_kept_reuse = 0;
std::atomic<std::uint64_t> g_snapped{0}, g_textures{0}, g_shown{0};

// Drawn denser than its GUI units: Mei sets the scale below 1 only for such a font.
float dense_scale(std::uintptr_t font) noexcept {
    const float scale = font ? at<float>(font + kFontScale) : 1.0f;
    return scale > 0.0f && scale < 1.0f ? scale : 1.0f;
}

bool powers_of_two() noexcept { return g_powers_of_two && *g_powers_of_two != 0; }

Viewport viewport_of(const D3DVIEWPORT9& v) noexcept {
    return {static_cast<float>(v.X), static_cast<float>(v.Y), static_cast<float>(v.Width),
            static_cast<float>(v.Height)};
}

// Where the device draws GUI units now: the projection in the vertex shader's first four constants
// and the viewport, as the text effect takes them.
std::optional<PixelTransform> device_pixels() noexcept {
    auto* const device = glyph_device();
    if (!device) return std::nullopt;
    std::array<float, 16> m{};
    D3DVIEWPORT9 viewport{};
    if (FAILED(device->GetVertexShaderConstantF(0, m.data(), 4)) || FAILED(device->GetViewport(&viewport)))
        return std::nullopt;
    return pixel_transform(m, viewport_of(viewport));
}

// A glyph record's size in texels (the game's 16-bit fields at +4 and +6).
int glyph_width(std::uintptr_t glyph) noexcept { return at<std::int16_t>(glyph + 4); }
int glyph_height(std::uintptr_t glyph) noexcept { return at<std::int16_t>(glyph + 6); }

// --- main text (0x15988E0) ---

// Main text's pixels for the call drawing on this thread: none when its font is not dense.
thread_local std::optional<PixelTransform> t_main;

// mov rax, -1: once main text has set its origin; the font is in r14.
void main_text_begin(Cpu& c) noexcept {
    t_main = dense_scale(c.r14) < 1.0f ? device_pixels() : std::nullopt;
    c.rax = ~std::uint64_t{0};
}

// movsx eax, word [rdx]; movd xmm0, [r14+0x978]: the glyph (rdx) with its corners known, left in xmm4
// and [rsp+0x50], right in xmm14, bottom in xmm2 and [rsp+0x70], top in xmm15; the origin at
// [rbp-0x20].
void main_text_quad(Cpu& c) noexcept {
    if (t_main) {
        const GlyphQuad exact{c.xmm[4].f32[0], c.xmm[14].f32[0], c.xmm[2].f32[0], c.xmm[15].f32[0]};
        const float ox = at<float>(c.rbp - 0x20), oy = at<float>(c.rbp - 0x1C);
        if (const auto q = snap_quad(*t_main, ox, oy, exact, glyph_width(c.rdx), glyph_height(c.rdx))) {
            c.xmm[4].f32[0] = q->left;
            at<float>(c.rsp + 0x50) = q->left;
            c.xmm[14].f32[0] = q->right;
            c.xmm[2].f32[0] = q->bottom;
            at<float>(c.rsp + 0x70) = q->bottom;
            c.xmm[15].f32[0] = q->top;
            g_snapped.fetch_add(1, std::memory_order_relaxed);
        }
    }
    c.rax = static_cast<std::uint32_t>(static_cast<std::int32_t>(at<std::int16_t>(c.rdx)));
    c.xmm[0] = {};
    c.xmm[0].u32[0] = at<std::uint32_t>(c.r14 + kFontPageWidth);
}

// --- button and tooltip text (0x1596660) ---

std::uint32_t bits(float f) noexcept {
    std::uint32_t u;
    std::memcpy(&u, &f, sizeof u);
    return u;
}

// cvttss2si eax, xmm1; movd xmm2, eax; cvtdq2ps xmm2, xmm2: the glyph (r8) of the font (rdi) at pen
// xmm10 with the font's scale in xmm11, its exact bottom in xmm1, the origin in xmm14 and xmm15; its
// left and right cut to whole GUI units in r10d and r11d, its top in [rbp+0x2c]. The three NOPs leave
// the four as floats: a dense font's on the texture's pixel edges, any other's as the game cuts them.
void button_quad(Cpu& c) noexcept {
    const float bottom = c.xmm[1].f32[0];
    const auto cut = [](float v) { return static_cast<float>(_mm_cvtt_ss2si(_mm_set_ss(v))); };
    GlyphQuad q{static_cast<float>(static_cast<std::int32_t>(c.r10)), static_cast<float>(static_cast<std::int32_t>(c.r11)),
                cut(bottom), static_cast<float>(at<std::int32_t>(c.rbp + 0x2C))};
    if (dense_scale(c.rdi) < 1.0f) {
        const float pen = c.xmm[10].f32[0], scale = c.xmm[11].f32[0];
        const float left = pen + static_cast<float>(at<std::int16_t>(c.r8 + 8)) * scale;
        const GlyphQuad exact{left, left + static_cast<float>(glyph_width(c.r8)) * scale, bottom,
                              bottom + static_cast<float>(glyph_height(c.r8)) * scale};
        if (const auto t = device_pixels())
            if (const auto snapped =
                    snap_quad(*t, c.xmm[14].f32[0], c.xmm[15].f32[0], exact, glyph_width(c.r8), glyph_height(c.r8))) {
                q = *snapped;
                g_snapped.fetch_add(1, std::memory_order_relaxed);
            }
    }
    c.rax = static_cast<std::uint32_t>(_mm_cvtt_ss2si(_mm_set_ss(bottom)));
    c.r10 = bits(q.left);
    c.r11 = bits(q.right);
    at<std::uint32_t>(c.rbp + 0x2C) = bits(q.top);
    c.xmm[2] = {};
    c.xmm[2].f32[0] = q.bottom;
}

// The pixels the texture of the font's (rdi) text of `size` GUI units takes, as many a GUI unit as
// its glyphs have.
std::array<std::int32_t, 2> pixels_for(std::uintptr_t font, std::array<std::int32_t, 2> size) noexcept {
    return texture_pixels(dense_scale(font), size, powers_of_two());
}

// mov eax, [rbp-0x68]; cmp [rsp+0x48], eax; jne remake; mov eax, [rbp-0x64]; cmp [rsp+0x4c], eax;
// je reuse: the texture kept ([rsp+0x48]) against the pixels the size wanted ([rbp-0x68]) takes.
void texture_kept(Cpu& c) noexcept {
    const std::array<std::int32_t, 2> wanted{at<std::int32_t>(c.rbp - 0x68), at<std::int32_t>(c.rbp - 0x64)};
    const auto pixels = pixels_for(c.rdi, wanted);
    const bool same = at<std::int32_t>(c.rsp + 0x48) == pixels[0] && at<std::int32_t>(c.rsp + 0x4C) == pixels[1];
    c.rax = static_cast<std::uint32_t>(wanted[same ? 1 : 0]);
    if (same) c.rip = g_texture_kept_reuse;
}

// mov r9d, 0xb; mov edx, r10d; mov rcx, r12: the texture is made r10d by r8d, in pixels.
void texture_make(Cpu& c) noexcept {
    const std::array<std::int32_t, 2> wanted{static_cast<std::int32_t>(c.r10), static_cast<std::int32_t>(c.r8)};
    const auto pixels = pixels_for(c.rdi, wanted);
    if (pixels != wanted) g_textures.fetch_add(1, std::memory_order_relaxed);
    c.r10 = static_cast<std::uint32_t>(pixels[0]);
    c.r8 = static_cast<std::uint32_t>(pixels[1]);
    c.r9 = 0xB;
    c.rdx = static_cast<std::uint32_t>(c.r10);
    c.rcx = c.r12;
}

// mov r9d, -1; lea r8, [rbp-0x40]: a text texture's element (rbx) is shown with the matrix at
// [rbp-0x40], which goes to the vertex shader's constants next. A texture made in pixels (more texels
// than the text's GUI units) is shown at its own size, its edges on pixel edges.
void texture_shown(Cpu& c) noexcept {
    c.r9 = 0xFFFFFFFF;
    c.r8 = c.rbp - 0x40;
    const auto wrapper = at<std::uintptr_t>(c.rbx + kElementTexture);
    // A texture a power of two across shows only the part of it the text takes.
    if (!wrapper || powers_of_two()) return;
    auto* const texture = at<IDirect3DTexture9*>(wrapper);
    auto* const device = glyph_device();
    if (!texture || !device) return;
    D3DSURFACE_DESC desc{};
    D3DVIEWPORT9 viewport{};
    if (FAILED(texture->GetLevelDesc(0, &desc)) || FAILED(device->GetViewport(&viewport))) return;
    const std::array<std::int32_t, 2> size{at<std::int32_t>(c.rbx + kElementSize),
                                           at<std::int32_t>(c.rbx + kElementSize + 4)};
    if (size[0] < 1 || size[1] < 1 || (static_cast<std::int64_t>(desc.Width) <= size[0] &&
                                       static_cast<std::int64_t>(desc.Height) <= size[1]))
        return;
    auto& m = at<std::array<float, 16>>(c.rbp - 0x40);
    const auto v = viewport_of(viewport);
    const auto t = pixel_transform(m, v);
    if (!t) return;
    const std::array<float, 2> corner{at<float>(c.rbx + kElementCorner), at<float>(c.rbx + kElementCorner + 4)};
    const std::array<float, 2> extent{at<float>(c.rbx + kElementExtent), at<float>(c.rbx + kElementExtent + 4)};
    if (const auto shown = show_texture(*t, corner, extent, size, {desc.Width, desc.Height})) {
        write_transform(*shown, m, v);
        g_shown.fetch_add(1, std::memory_order_relaxed);
    }
}

}  // namespace

std::size_t load_sharp_text(anvil::Host& host, std::vector<anvil::Change>& changes) {
    std::vector<anvil::Change> made;
    try {
        g_powers_of_two = host.data(sym::text_texture_powers_of_two);
        g_texture_kept_reuse = reinterpret_cast<std::uintptr_t>(host.address(sym::texture_kept_reuse));
        made.push_back(host.replace_block(sym::main_text_begin_block, main_text_begin));
        made.push_back(host.replace_block(sym::main_text_quad_block, main_text_quad));
        made.push_back(host.replace_block(sym::button_quad_block, button_quad));
        static constexpr std::array<std::uint8_t, 3> nop{0x0F, 0x1F, 0x00};
        made.push_back(host.patch(sym::button_left_float, nop));
        made.push_back(host.patch(sym::button_top_float, nop));
        made.push_back(host.patch(sym::button_right_float, nop));
        made.push_back(host.replace_block(sym::texture_kept_block, texture_kept));
        made.push_back(host.replace_block(sym::texture_make_block, texture_make));
        made.push_back(host.replace_block(sym::texture_shown_block, texture_shown));
    } catch (const std::exception& e) {
        // Destroying them takes back the ones made: every font keeps its scale of 1.
        host.warn("sharp text above UI scale 1 off: {}", e.what());
        return 0;
    }
    const auto count = made.size();
    for (auto& change : made) changes.push_back(std::move(change));
    g_loaded.store(true, std::memory_order_release);
    host.subscribe("anvil-game.ready", [] {
        anvil::Host{}.info("sharp text: {} glyph corners put on pixel edges, {} text textures made in pixels, {} "
                           "shown at their size",
                           g_snapped.load(), g_textures.load(), g_shown.load());
    });
    return count;
}

bool sharp_text_loaded() noexcept { return g_loaded.load(std::memory_order_acquire); }

}  // namespace unicode_patch

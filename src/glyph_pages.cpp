#include "glyph_pages.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d9.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>
#include <optional>
#include <vector>

#include "localisation.hpp"
#include "map_field.hpp"
#include "map_shader.hpp"
#include "system_fonts.hpp"
#include "text_pixels.hpp"

namespace unicode_patch {

namespace {

// d3dx9_43.dll's functions as eu4.exe imports them.
using CreateTexture = HRESULT(IDirect3DDevice9*, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture9**);
using LoadSurface = HRESULT(IDirect3DSurface9*, const PALETTEENTRY*, const RECT*, const void*, D3DFORMAT, UINT,
                            const PALETTEENTRY*, const RECT*, DWORD, D3DCOLOR);
anvil::FunctionHook<CreateTexture> g_create_texture;
anvil::FunctionHook<LoadSurface> g_load_surface;

// The ink of a map page whose file has no opaque pixels to read it from: the game's map names'.
constexpr std::uint32_t kMapInk = 0x100C10;
// A font whose line is taller than this draws map names.
constexpr std::int32_t kMapLine = 48;
// Mei's fonts (stage 2): their folder, and the size their pages are made at. The map page has mips
// down to an eighth, as far as a cell aligned to 32 keeps whole 4x4 blocks.
constexpr std::string_view kMeiFonts = "gfx/fonts/mei/";
constexpr std::uint32_t kMeiSide = 2048, kMeiMapSide = 4096, kMeiMapLevels = 4;
// The first glyphs drawn and refused are logged; later ones only counted.
constexpr std::uint64_t kLogged = 20;

std::atomic<std::uint64_t> g_pages{0}, g_strip_bytes{0}, g_full{0}, g_draw_us{0}, g_mei_pages{0}, g_mei_bytes{0},
    g_dense_pages{0};
std::atomic<IDirect3DDevice9*> g_device{nullptr};
std::atomic<std::uint64_t> g_logged_drawn{0}, g_logged_refused{0}, g_logged_loads{0}, g_other_formats{0};
std::atomic<bool> g_logged_old{false};

std::string ascii_lower(std::string_view text) {
    std::string lower(text);
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
    return lower;
}

std::string scalar_text(std::uint32_t scalar) { return std::format("U+{:04X}", scalar); }

class Page final : public GlyphSource {
public:
    // The game owns the texture: a font page lives as long as its fonts, which this page's set does
    // not outlive, so it is neither referenced nor released here.
    IDirect3DTexture9* texture = nullptr;
    PageFormat format = PageFormat::argb;
    D3DPOOL pool = D3DPOOL_DEFAULT;
    bool autogen = false;
    std::uint32_t levels = 1, width = 0, height = 0, file_height = 0, align = 4;
    std::optional<std::uint32_t> file_ink;
    // One of Mei's fonts (stage 2): the whole page is drawn, at the font's size.
    bool mei = false, mei_map = false;
    // Stage 4: the map page holds its glyphs' distance fields, which the map names' shader draws.
    bool field = false;
    // Stage 3: pixels a GUI unit of its fonts takes (one of Mei's interface pages above UI scale 1).
    float dense = 1.0f;
    // One of Mei's: its fonts' line in GUI units, which is the em of their glyphs.
    std::int32_t gui_line = 0;
    // Set at the end of the font's load.
    std::string path;
    FontLine line;
    bool map = false, bold = false;
    std::uint32_t ink = 0xFFFFFF;
    ShelfPacker packer;
    bool full = false;
    std::string last_face;  // of the last glyph drawn, for the log
    float last_em = 0;
    const char* last_failure = "";
    std::string upload_failure;  // the step of the last failed upload, for the log

    bool draw(std::uint32_t scalar, const GlyphLookup& own, NativeGlyph& record) noexcept override {
        const auto start = std::chrono::steady_clock::now();
        const bool drawn = draw_glyph(scalar, own, record);
        const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start);
        g_draw_us.fetch_add(static_cast<std::uint64_t>(us.count()), std::memory_order_relaxed);
        auto& logged = drawn ? g_logged_drawn : g_logged_refused;
        if (logged.fetch_add(1, std::memory_order_relaxed) < kLogged) {
            try {
                if (drawn)
                    anvil::Host{}.info("run-time glyph {} on {} from {} ({}x{} at {},{}, advance {}), {} us",
                                       scalar_text(scalar), path, last_face, record.width, record.height, record.x,
                                       record.y, record.advance, us.count());
                else
                    anvil::Host{}.info("run-time glyph {} on {} (em {}): {}", scalar_text(scalar), path, last_em,
                                       full ? "the page's strip is full"
                                            : (*last_failure ? last_failure : "not uploaded"));
            } catch (...) {
            }
        }
        return drawn;
    }

    bool draw_byte(std::uint32_t scalar, NativeGlyph& record) noexcept override {
        if (!mei) return false;
        struct None final : GlyphLookup {
            const NativeGlyph* find(std::uint32_t) const noexcept override { return nullptr; }
        } none;
        const auto start = std::chrono::steady_clock::now();
        const bool drawn = draw_glyph(scalar, none, record);
        const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start);
        g_draw_us.fetch_add(static_cast<std::uint64_t>(us.count()), std::memory_order_relaxed);
        if (!drawn && g_logged_refused.fetch_add(1, std::memory_order_relaxed) < kLogged) {
            try {
                anvil::Host{}.info("run-time glyph {} on {} (em {}): {}", scalar_text(scalar), path, last_em,
                                   full ? "the page is full" : (*last_failure ? last_failure : "not uploaded"));
            } catch (...) {
            }
        }
        return drawn;
    }

    float density() const noexcept override { return dense; }

    float shaped_em(const GlyphLookup& own) noexcept override {
        std::uint32_t reference = 0;
        return page_em(own, reference);
    }

    bool draw_shape(const DrawnInk& ink, NativeGlyph& record) noexcept override {
        const auto start = std::chrono::steady_clock::now();
        last_failure = "";
        try {
            const InkBox box{ink.left, ink.top, ink.coverage.width, ink.coverage.height, 0.0f};
            const bool drawn = place({box, ink.coverage, {}}, nullptr, nullptr, record);
            const auto us =
                std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start);
            g_draw_us.fetch_add(static_cast<std::uint64_t>(us.count()), std::memory_order_relaxed);
            if (!drawn && g_logged_refused.fetch_add(1, std::memory_order_relaxed) < kLogged)
                anvil::Host{}.info("a glyph of shaped text on {}: {}", path,
                                   full ? "the page is full" : (*last_failure ? last_failure : "not uploaded"));
            return drawn;
        } catch (...) {
            return false;
        }
    }

private:
    // The reference glyph's ink box in the system face, per language and em.
    std::optional<InkBox> reference_box;
    std::uint32_t reference_scalar = 0;
    CjkLanguage reference_language = CjkLanguage::simplified;
    float reference_em = 0;

    bool draw_glyph(std::uint32_t scalar, const GlyphLookup& own, NativeGlyph& record) noexcept {
        InkBox box;
        if (!draw_ink(scalar, own, record, box)) return false;
        if (mei && dense > 1.0f) record.advance = dense_advance(box.advance / dense, gui_line, dense);
        return true;
    }

    // The size of the page's glyphs in pixels. Mei's own pages are drawn at their font's size (the em
    // is the line height, as the atlases of Mei 0.9 were); another page's follow a glyph of its own
    // (`reference`, 0 when it has none of those asked for).
    float page_em(const GlyphLookup& own, std::uint32_t& reference) noexcept {
        reference = 0;
        if (mei) return static_cast<float>(gui_line) * dense;
        const NativeGlyph* glyph = nullptr;
        for (const auto s : reference_scalars())
            if ((glyph = own.find(s)) != nullptr) {
                reference = s;
                break;
            }
        return fit_em(glyph, line, system_face_metrics(translation_language(), bold));
    }

    bool draw_ink(std::uint32_t scalar, const GlyphLookup& own, NativeGlyph& record, InkBox& box) noexcept {
        if (full) return false;
        const auto language = translation_language();
        std::uint32_t reference_of = 0;
        const float em = page_em(own, reference_of);
        const NativeGlyph* reference = reference_of ? own.find(reference_of) : nullptr;
        last_em = em;
        last_failure = "";
        const InkBox* reference_ink = nullptr;
        if (reference) {
            if (reference_scalar != reference_of || reference_language != language || reference_em != em) {
                const auto glyph = draw_system_glyph(reference_of, language, em, bold);
                reference_box = glyph ? std::optional<InkBox>(glyph->box) : std::nullopt;
                reference_scalar = reference_of;
                reference_language = language;
                reference_em = em;
            }
            if (reference_box && reference_box->width) reference_ink = &*reference_box;
        }
        auto glyph = draw_system_glyph(scalar, language, em, bold);
        if (!glyph) {
            last_failure = system_glyph_failure();
            return false;
        }
        last_face = glyph->face;
        box = glyph->box;
        return place(std::move(*glyph), reference_ink ? reference : nullptr, reference_ink, record);
    }

    // The glyph's picture on the page, and its record.
    bool place(SystemGlyph picture, const NativeGlyph* reference, const InkBox* reference_ink,
               NativeGlyph& record) noexcept {
        auto* const glyph = &picture;
        if (!glyph->box.width) {  // no ink: only its advance
            record = fit_glyph(glyph->box, 0, 0, reference, reference_ink, line);
            return true;
        }
        if (full) return false;
        // A field reaches kFieldSpread texels past the ink, where the outline is drawn, and ends in
        // nothing; a plain glyph gets an empty texel around it.
        const std::uint32_t margin = field ? 0 : 1;
        if (field) {
            try {
                glyph->coverage = distance_field(glyph->coverage, kFieldSpread);
            } catch (...) {
                last_failure = "no memory for its distance field";
                return false;
            }
            glyph->box.left -= static_cast<std::int32_t>(kFieldSpread);
            glyph->box.top -= static_cast<std::int32_t>(kFieldSpread);
            glyph->box.width = glyph->coverage.width;
            glyph->box.height = glyph->coverage.height;
        }
        const auto cell = packer.place(glyph->box.width + 2 * margin, glyph->box.height + 2 * margin);
        if (!cell) {
            full = true;
            g_full.fetch_add(1, std::memory_order_relaxed);
            return false;
        }
        auto coverage = place_coverage(glyph->coverage, margin, margin, cell->width, cell->height);
        if (!map) apply_tone(coverage, light_tone());
        if (!upload(*cell, std::move(coverage))) {
            last_failure = upload_failure.c_str();
            return false;
        }
        record = fit_glyph(glyph->box, cell->x + margin, cell->y + margin, reference, reference_ink, line);
        return true;
    }

    // The cell on each level of the page: level 0 and, without automatic mips, the levels below
    // as far as the cell keeps whole blocks.
    bool upload(const ShelfPacker::Cell& cell, Coverage coverage) noexcept {
        upload_failure.clear();
        try {
            IDirect3DDevice9* device = nullptr;
            const auto failed = [&](const char* step, HRESULT hr, std::uint32_t level) {
                upload_failure = std::format("{} failed: 0x{:08X} (level {} of {}, cell {}x{} at {},{}, pool {}, "
                                             "format 0x{:X}, autogen {})",
                                             step, static_cast<std::uint32_t>(hr), level, levels, cell.width,
                                             cell.height, cell.x, cell.y, static_cast<int>(pool),
                                             static_cast<std::uint32_t>(format), autogen);
            };
            if (const auto hr = texture->GetDevice(&device); FAILED(hr) || !device) {
                failed("GetDevice", hr, 0);
                return false;
            }
            const auto d3d_format = static_cast<D3DFORMAT>(format);
            const bool block = block_format(format);
            bool ok = true;
            const std::uint32_t last = autogen ? 0 : levels - 1;
            for (std::uint32_t level = 0; level <= last && ok; ++level) {
                const auto w = cell.width >> level, h = cell.height >> level;
                const auto x = cell.x >> level, y = cell.y >> level;
                if (!w || !h || (block && (w % 4 || h % 4 || x % 4 || y % 4))) break;
                if (level > 0) coverage = half_coverage(coverage);
                const auto pitch = cell_pitch(format, w);
                const auto rows = cell_rows(format, h);
                std::vector<std::uint8_t> data(pitch * rows);
                encode_cell(format, coverage, ink, data.data(), pitch);
                IDirect3DSurface9* target = nullptr;
                if (const auto hr = texture->GetSurfaceLevel(level, &target); FAILED(hr) || !target) {
                    failed("GetSurfaceLevel", hr, level);
                    ok = false;
                    break;
                }
                const auto copy = [&](const D3DLOCKED_RECT& locked) {
                    const auto row_bytes = std::min<std::size_t>(pitch, static_cast<std::size_t>(locked.Pitch));
                    for (std::size_t r = 0; r < rows; ++r)
                        std::memcpy(static_cast<std::uint8_t*>(locked.pBits) + r * locked.Pitch, data.data() + r * pitch,
                                    row_bytes);
                };
                if (pool != D3DPOOL_DEFAULT) {
                    const RECT area{static_cast<LONG>(x), static_cast<LONG>(y), static_cast<LONG>(x + w),
                                    static_cast<LONG>(y + h)};
                    D3DLOCKED_RECT locked{};
                    const auto hr = target->LockRect(&locked, &area, 0);
                    ok = SUCCEEDED(hr);
                    if (!ok) failed("LockRect", hr, level);
                    if (ok) {
                        copy(locked);
                        target->UnlockRect();
                    }
                } else {
                    // A system-memory texture of one level: an offscreen plain surface refuses DXT3 and DXT5
                    // (D3DERR_INVALIDCALL on 9 December 2026).
                    IDirect3DTexture9* staging_texture = nullptr;
                    IDirect3DSurface9* staging = nullptr;
                    const auto made = device->CreateTexture(w, h, 1, 0, d3d_format, D3DPOOL_SYSTEMMEM, &staging_texture,
                                                            nullptr);
                    ok = SUCCEEDED(made) && staging_texture;
                    if (!ok) failed("CreateTexture in system memory", made, level);
                    if (ok) {
                        const auto got = staging_texture->GetSurfaceLevel(0, &staging);
                        ok = SUCCEEDED(got) && staging;
                        if (!ok) failed("GetSurfaceLevel of the system-memory texture", got, level);
                    }
                    if (ok) {
                        D3DLOCKED_RECT locked{};
                        const auto locked_hr = staging->LockRect(&locked, nullptr, 0);
                        ok = SUCCEEDED(locked_hr);
                        if (!ok) failed("LockRect of the staging surface", locked_hr, level);
                        if (ok) {
                            copy(locked);
                            staging->UnlockRect();
                            const POINT at{static_cast<LONG>(x), static_cast<LONG>(y)};
                            const auto updated = device->UpdateSurface(staging, nullptr, target, &at);
                            ok = SUCCEEDED(updated);
                            if (!ok) failed("UpdateSurface", updated, level);
                        }
                        staging->Release();
                    }
                    if (staging_texture) staging_texture->Release();
                }
                target->Release();
            }
            if (ok && autogen) texture->GenerateMipSubLevels();
            if (!ok && upload_failure.empty()) upload_failure = "no level written";
            device->Release();
            return ok;
        } catch (...) {
            upload_failure = "an exception";
            return false;
        }
    }
};

// The font being loaded on this thread and the page made meanwhile.
struct Loading {
    bool active = false;
    bool mei = false, mei_map = false;
    float density = 1.0f;
    std::shared_ptr<Page> page;
};
thread_local Loading t_loading;

HRESULT create_texture(IDirect3DDevice9* device, UINT width, UINT height, UINT mips, DWORD usage, D3DFORMAT d3d_format,
                       D3DPOOL pool, IDirect3DTexture9** out) noexcept {
    auto& loading = t_loading;
    if (device) g_device.store(device, std::memory_order_relaxed);
    if (!loading.active || loading.page || !device || !out)
        return g_create_texture.next(device, width, height, mips, usage, d3d_format, pool, out);
    const auto format = page_format(static_cast<std::uint32_t>(d3d_format));
    if (!format) {
        g_other_formats.fetch_add(1, std::memory_order_relaxed);
        return g_create_texture.next(device, width, height, mips, usage, d3d_format, pool, out);
    }
    D3DCAPS9 caps{};
    const UINT max_height = SUCCEEDED(device->GetDeviceCaps(&caps)) ? caps.MaxTextureHeight : 0;
    // A page with glyphs of an earlier version's is one like a mod's: it stays, with a strip.
    if (loading.mei && empty_page(width, height)) {
        // Mei's font: a 4x4 file whose page is made whole, every glyph drawn on it (stage 2).
        const UINT most = std::min(static_cast<UINT>(caps.MaxTextureWidth), max_height);
        const UINT side = loading.mei_map ? std::min(kMeiMapSide, most) : dense_page_side(kMeiSide, loading.density, most);
        const UINT levels = loading.mei_map ? kMeiMapLevels : 1;
        // The map's page holds distance fields when the map names' shader draws from them (stage 4),
        // alone in alpha: a DXT5 block's eight levels are too few for a smooth edge.
        const bool field = loading.mei_map && map_names_from_fields();
        for (const auto made_as : {field ? PageFormat::a8 : *format, *format}) {
            if (side < 256) break;
            const auto hr = g_create_texture.next(device, side, side, levels, usage & ~D3DUSAGE_AUTOGENMIPMAP,
                                                  static_cast<D3DFORMAT>(made_as), pool, out);
            D3DSURFACE_DESC desc{};
            if (SUCCEEDED(hr) && *out && SUCCEEDED((*out)->GetLevelDesc(0, &desc)) &&
                desc.Format == static_cast<D3DFORMAT>(made_as)) {
                auto page = std::make_shared<Page>();
                page->texture = *out;
                page->format = made_as;
                page->field = field;
                page->pool = pool;
                page->levels = (*out)->GetLevelCount();
                page->width = desc.Width;
                page->height = desc.Height;
                page->align = page->levels > 1 ? 32 : 4;
                page->mei = true;
                page->mei_map = loading.mei_map;
                page->dense = loading.density;
                loading.page = std::move(page);
                return hr;
            }
            if (SUCCEEDED(hr) && *out) {
                (*out)->Release();
                *out = nullptr;
            }
        }
        return g_create_texture.next(device, width, height, mips, usage, d3d_format, pool, out);
    }
    const bool autogen = (usage & D3DUSAGE_AUTOGENMIPMAP) != 0;
    const bool mipped = autogen || mips != 1;
    // A page of at most 1024 rows (the game's own are 256 to 1024) gets the smaller strip.
    const auto rows = strip_rows(height, height <= 1024, mipped, max_height);
    if (!rows) return g_create_texture.next(device, width, height, mips, usage, d3d_format, pool, out);
    auto hr = g_create_texture.next(device, width, height + rows, mips, usage, d3d_format, pool, out);
    if (FAILED(hr) || !*out) return g_create_texture.next(device, width, height, mips, usage, d3d_format, pool, out);
    D3DSURFACE_DESC desc{};
    if (FAILED((*out)->GetLevelDesc(0, &desc)) || desc.Format != d3d_format || desc.Height < height + rows ||
        desc.Width < width) {
        // Not a page this module can draw on: the game's own texture instead.
        (*out)->Release();
        *out = nullptr;
        return g_create_texture.next(device, width, height, mips, usage, d3d_format, pool, out);
    }
    auto page = std::make_shared<Page>();
    page->texture = *out;
    page->format = *format;
    page->pool = pool;
    page->autogen = autogen;
    page->levels = (*out)->GetLevelCount();
    page->width = desc.Width;
    page->height = desc.Height;
    page->file_height = height;
    page->align = mipped ? 32 : 4;
    loading.page = std::move(page);
    return hr;
}

HRESULT load_surface(IDirect3DSurface9* target, const PALETTEENTRY* target_palette, const RECT* target_rect,
                     const void* source, D3DFORMAT source_format, UINT source_pitch, const PALETTEENTRY* source_palette,
                     const RECT* source_rect, DWORD filter, D3DCOLOR color_key) noexcept {
    const auto pass = [&] {
        return g_load_surface.next(target, target_palette, target_rect, source, source_format, source_pitch,
                                   source_palette, source_rect, filter, color_key);
    };
    auto& loading = t_loading;
    if (!loading.active || !loading.page || target_rect || !source_rect || !target || !source) return pass();
    auto& page = *loading.page;
    D3DSURFACE_DESC desc{};
    if (FAILED(target->GetDesc(&desc)) ||
        static_cast<std::uint32_t>(desc.Format) != static_cast<std::uint32_t>(page.format))
        return pass();
    if (page.mei) {
        // Mei's page: its file has nothing on it, so the whole level is cleared, and with level 0
        // the levels the file does not have. A field of 0 is far from any ink.
        try {
            const auto clear = [&](IDirect3DSurface9* surface, UINT w, UINT h) {
                const auto pitch = cell_pitch(page.format, w);
                std::vector<std::uint8_t> zeros(pitch * cell_rows(page.format, h));
                const RECT whole{0, 0, static_cast<LONG>(w), static_cast<LONG>(h)};
                return g_load_surface.next(surface, nullptr, nullptr, zeros.data(), desc.Format,
                                           static_cast<UINT>(pitch), nullptr, &whole, filter, 0);
            };
            const auto hr = clear(target, desc.Width, desc.Height);
            if (desc.Width == page.width && desc.Height == page.height)
                for (UINT level = 1; level < page.levels; ++level) {
                    IDirect3DSurface9* surface = nullptr;
                    D3DSURFACE_DESC level_desc{};
                    if (FAILED(page.texture->GetSurfaceLevel(level, &surface)) || !surface) continue;
                    if (SUCCEEDED(surface->GetDesc(&level_desc))) clear(surface, level_desc.Width, level_desc.Height);
                    surface->Release();
                }
            if (FAILED(hr) && g_logged_loads.fetch_add(1, std::memory_order_relaxed) < kLogged)
                anvil::Host{}.info("Mei's page {}x{} was not cleared: 0x{:08X}", desc.Width, desc.Height,
                                   static_cast<std::uint32_t>(hr));
            return hr;
        } catch (...) {
            return pass();
        }
    }
    if (desc.Format != source_format) return pass();
    if (source_rect->left != 0 || source_rect->top != 0 || source_rect->right <= 0 || source_rect->bottom <= 0)
        return pass();
    const auto file_width = static_cast<UINT>(source_rect->right), file_height = static_cast<UINT>(source_rect->bottom);
    if (desc.Height <= file_height || desc.Width < file_width) return pass();
    try {
        // Level 0: the colour of the file's own glyphs, for a map page's ink.
        if (desc.Width == page.width && desc.Height == page.height && !page.file_ink)
            page.file_ink = ink_of(page.format, static_cast<const std::uint8_t*>(source), source_pitch, file_width,
                                   file_height, kMapInk);
        // The file's rows and the strip's zeros (transparent black, also as DXT3 and DXT5 blocks) in
        // one load of the whole level, as the game loads it. With the file and the strip loaded
        // apart, the game drew none of its text (9 December 2026).
        const auto source_rows = cell_rows(page.format, file_height);
        std::vector<std::uint8_t> padded(static_cast<std::size_t>(source_pitch) * cell_rows(page.format, desc.Height));
        std::memcpy(padded.data(), source, static_cast<std::size_t>(source_pitch) * source_rows);
        const RECT whole{0, 0, static_cast<LONG>(file_width), static_cast<LONG>(desc.Height)};
        const auto hr = g_load_surface.next(target, target_palette, nullptr, padded.data(), source_format,
                                            source_pitch, source_palette, &whole, filter, color_key);
        if (FAILED(hr) && g_logged_loads.fetch_add(1, std::memory_order_relaxed) < kLogged)
            anvil::Host{}.info("glyph page level {}x{} ({}x{} from the file) did not load: 0x{:08X}", desc.Width,
                               desc.Height, file_width, file_height, static_cast<std::uint32_t>(hr));
        return hr;
    } catch (...) {
        return pass();
    }
}

}  // namespace

bool load_glyph_pages(anvil::Host& host) {
    try {
        host.replace_import(g_create_texture, "d3dx9_43.dll", "D3DXCreateTexture", create_texture);
        host.replace_import(g_load_surface, "d3dx9_43.dll", "D3DXLoadSurfaceFromMemory", load_surface);
        return true;
    } catch (const std::exception& e) {
        g_create_texture.remove();
        g_load_surface.remove();
        host.warn("run-time glyphs off: {}", e.what());
        return false;
    }
}

void begin_font_page(std::string_view path, float density) noexcept {
    t_loading.active = true;
    t_loading.page.reset();
    t_loading.mei = path.starts_with(kMeiFonts);
    t_loading.mei_map = t_loading.mei && path.substr(kMeiFonts.size()) == "map";
    // The map's names are drawn on the map, which the UI scale does not stretch.
    t_loading.density = t_loading.mei && !t_loading.mei_map ? std::clamp(density, 1.0f, kMostDense) : 1.0f;
}

IDirect3DDevice9* glyph_device() noexcept { return g_device.load(std::memory_order_relaxed); }

std::shared_ptr<GlyphSource> end_font_page(std::string_view path, FontLine line) noexcept {
    auto page = std::move(t_loading.page);
    const bool mei = t_loading.mei, mei_map = t_loading.mei_map;
    t_loading = {};
    if (!page) return nullptr;
    try {
        if (mei && !page->mei && !g_logged_old.exchange(true))
            anvil::Host{}.warn("{} and the like in the game's files are an earlier Mei's, used as they are: for this "
                               "version's fonts, put its mei-fonts.zip in their place",
                               path);
        page->path = std::string(path);
        page->line = line;
        page->gui_line = line.line_height;
        if (page->dense > 1.0f) {
            // Its glyphs are drawn as many times larger, the font's line (sharp_text.cpp, as the font
            // loads) as many times denser.
            const auto dense = dense_line(line.line_height, page->dense);
            page->line = {dense ? dense->line_height
                                : static_cast<std::int32_t>(std::ceil(static_cast<float>(line.line_height) * page->dense)),
                          static_cast<std::int32_t>(std::lround(static_cast<float>(line.base) * page->dense))};
            g_dense_pages.fetch_add(1, std::memory_order_relaxed);
        }
        const auto lower = ascii_lower(path);
        page->bold = lower.find("bold") != std::string::npos;
        if (page->mei) {
            // Mei's map page is black, as the map shader takes the page's colour for the names'; a
            // page of fields has no colour, the shader draws the ink and the outline.
            page->map = page->mei_map;
            page->ink = page->map ? 0x000000 : 0xFFFFFF;
            g_mei_pages.fetch_add(1, std::memory_order_relaxed);
            g_mei_bytes.fetch_add(cell_pitch(page->format, page->width) * cell_rows(page->format, page->height),
                                  std::memory_order_relaxed);
        } else {
            page->map = mei_map || line.line_height > kMapLine;
            page->ink = page->map ? page->file_ink.value_or(kMapInk) : 0xFFFFFF;
            g_pages.fetch_add(1, std::memory_order_relaxed);
            g_strip_bytes.fetch_add(cell_pitch(page->format, page->width) *
                                        cell_rows(page->format, page->height - page->file_height),
                                    std::memory_order_relaxed);
        }
        page->packer = ShelfPacker(page->width, page->file_height, page->height, page->align);
        return page;
    } catch (...) {
        return nullptr;
    }
}

std::string glyph_pages_summary() {
    const auto usage = glyph_set_usage();
    const auto map_names = map_shader_summary();
    return std::format("run-time glyphs ({}): {} pages with a strip ({} KiB of level 0), {} of Mei's fonts ({} KiB of "
                       "level 0, {} of them denser than their GUI units, {} glyphs below U+0100 drawn for them), {} "
                       "glyphs drawn from system fonts and {} refused in {} ms, {} pages full, {} pages in other "
                       "formats; shaped text: {} glyphs as {} characters in {} texts{}{}",
                       language_name(translation_language()), g_pages.load(), g_strip_bytes.load() / 1024,
                       g_mei_pages.load(), g_mei_bytes.load() / 1024, g_dense_pages.load(), usage.byte_glyphs,
                       usage.drawn, usage.refused,
                       g_draw_us.load() / 1000, g_full.load(), g_other_formats.load(),
                       usage.shapes, usage.tokens, usage.texts, map_names.empty() ? "" : "; ", map_names);
}

}  // namespace unicode_patch

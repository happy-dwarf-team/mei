#include "glyph_cells.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace unicode_patch {

namespace {

constexpr std::uint32_t kMaxCoordinate = 16384;  // a glyph's y is a signed 16-bit value

std::uint32_t round_up(std::uint32_t value, std::uint32_t align) noexcept {
    return (value + align - 1) / align * align;
}
std::uint32_t round_down(std::uint32_t value, std::uint32_t align) noexcept { return value / align * align; }

std::uint16_t to565(std::uint32_t rgb) noexcept {
    const auto r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
    return static_cast<std::uint16_t>(((r * 31 + 127) / 255) << 11 | ((g * 63 + 127) / 255) << 5 |
                                      ((b * 31 + 127) / 255));
}
std::uint32_t from565(std::uint16_t c) noexcept {
    const std::uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    return (r * 255 + 15) / 31 << 16 | (g * 255 + 31) / 63 << 8 | (b * 255 + 15) / 31;
}

void put16(std::uint8_t* out, std::uint16_t value) noexcept {
    out[0] = static_cast<std::uint8_t>(value);
    out[1] = static_cast<std::uint8_t>(value >> 8);
}
std::uint16_t get16(const std::uint8_t* in) noexcept { return static_cast<std::uint16_t>(in[0] | in[1] << 8); }
std::uint32_t get32(const std::uint8_t* in) noexcept {
    return in[0] | in[1] << 8 | in[2] << 16 | static_cast<std::uint32_t>(in[3]) << 24;
}

// A colour block of one colour: both endpoints the ink, every index 0.
void color_block(std::uint32_t ink, std::uint8_t* out) noexcept {
    const auto c = to565(ink);
    put16(out, c);
    put16(out + 2, c);
    std::fill(out + 4, out + 8, std::uint8_t{0});
}
std::uint32_t block_color(const std::uint8_t* block, std::uint32_t pixel) noexcept {
    const auto c0 = get16(block), c1 = get16(block + 2);
    const auto index = (get32(block + 4) >> (2 * pixel)) & 3;
    const auto a = from565(c0), b = from565(c1);
    if (index == 0) return a;
    if (index == 1) return b;
    std::uint32_t result = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        const auto ca = (a >> shift) & 0xFF, cb = (b >> shift) & 0xFF;
        const auto mix = index == 2 ? (2 * ca + cb) / 3 : (ca + 2 * cb) / 3;
        result |= mix << shift;
    }
    return result;
}

void alpha_block_dxt3(const std::array<std::uint8_t, 16>& alpha, std::uint8_t* out) noexcept {
    for (int i = 0; i < 8; ++i) {
        const auto lo = (alpha[2 * i] * 15 + 127) / 255, hi = (alpha[2 * i + 1] * 15 + 127) / 255;
        out[i] = static_cast<std::uint8_t>(lo | hi << 4);
    }
}
std::array<std::uint8_t, 8> dxt5_palette(std::uint8_t a0, std::uint8_t a1) noexcept {
    std::array<std::uint8_t, 8> p{a0, a1};
    if (a0 > a1) {
        for (int i = 1; i < 7; ++i) p[i + 1] = static_cast<std::uint8_t>(((7 - i) * a0 + i * a1 + 3) / 7);
    } else {
        for (int i = 1; i < 5; ++i) p[i + 1] = static_cast<std::uint8_t>(((5 - i) * a0 + i * a1 + 2) / 5);
        p[6] = 0;
        p[7] = 255;
    }
    return p;
}
void alpha_block_dxt5(const std::array<std::uint8_t, 16>& alpha, std::uint8_t* out) noexcept {
    const auto [low, high] = std::minmax_element(alpha.begin(), alpha.end());
    const std::uint8_t a0 = *high, a1 = *low;
    out[0] = a0;
    out[1] = a1;
    const auto palette = dxt5_palette(a0, a1);
    std::uint64_t bits = 0;
    if (a0 != a1)
        for (int i = 0; i < 16; ++i) {
            int best = 0, distance = 256;
            for (int k = 0; k < 8; ++k) {
                const int d = std::abs(palette[k] - alpha[i]);
                if (d < distance) distance = d, best = k;
            }
            bits |= static_cast<std::uint64_t>(best) << (3 * i);
        }
    for (int i = 0; i < 6; ++i) out[2 + i] = static_cast<std::uint8_t>(bits >> (8 * i));
}
// A pixel's bytes in a format without blocks; its alpha is the last.
std::size_t pixel_bytes(PageFormat format) noexcept { return format == PageFormat::a8 ? 1 : 4; }

std::uint8_t block_alpha(PageFormat format, const std::uint8_t* block, std::uint32_t pixel) noexcept {
    if (format == PageFormat::dxt3) return static_cast<std::uint8_t>(((block[pixel / 2] >> (4 * (pixel & 1))) & 15) * 17);
    std::uint64_t bits = 0;
    for (int i = 0; i < 6; ++i) bits |= static_cast<std::uint64_t>(block[2 + i]) << (8 * i);
    return dxt5_palette(block[0], block[1])[(bits >> (3 * pixel)) & 7];
}

}  // namespace

std::optional<PageFormat> page_format(std::uint32_t d3d_format) noexcept {
    switch (d3d_format) {
    case static_cast<std::uint32_t>(PageFormat::argb):
    case static_cast<std::uint32_t>(PageFormat::dxt3):
    case static_cast<std::uint32_t>(PageFormat::dxt5):
        return static_cast<PageFormat>(d3d_format);
    default:
        return std::nullopt;
    }
}
bool block_format(PageFormat format) noexcept { return format == PageFormat::dxt3 || format == PageFormat::dxt5; }

std::uint32_t strip_rows(std::uint32_t height, bool game_page, bool mips, std::uint32_t max_height) noexcept {
    const std::uint32_t align = mips ? 64 : 4;
    const std::uint32_t wanted = game_page ? 128 : std::max<std::uint32_t>(256, height / 8);
    const std::uint32_t limit = round_down(std::min(max_height ? max_height : kMaxCoordinate, kMaxCoordinate), align);
    const std::uint32_t total = std::min(round_up(height + wanted, align), limit);
    const std::uint32_t top = round_up(height, mips ? 32 : 4);
    if (total < top + (mips ? 64 : 32)) return 0;
    return total - height;
}

ShelfPacker::ShelfPacker(std::uint32_t width, std::uint32_t top, std::uint32_t bottom, std::uint32_t align) noexcept
    : width_(width), top_(round_up(top, align)), bottom_(bottom), align_(align), shelf_y_(round_up(top, align)) {
    if (top_ > bottom_) top_ = shelf_y_ = bottom_;
}

std::optional<ShelfPacker::Cell> ShelfPacker::place(std::uint32_t width, std::uint32_t height) noexcept {
    const auto w = round_up(std::max<std::uint32_t>(width, 1), align_);
    const auto h = round_up(std::max<std::uint32_t>(height, 1), align_);
    if (w > width_) return std::nullopt;
    auto x = shelf_x_, y = shelf_y_, shelf = shelf_height_;
    if (x + w > width_) {  // a new shelf below
        y += shelf;
        x = 0;
        shelf = 0;
    }
    if (y + std::max(shelf, h) > bottom_) return std::nullopt;
    shelf_x_ = x + w;
    shelf_y_ = y;
    shelf_height_ = std::max(shelf, h);
    return Cell{x, y, w, h};
}

Coverage place_coverage(const Coverage& glyph, std::uint32_t left, std::uint32_t top, std::uint32_t width,
                        std::uint32_t height) {
    Coverage cell{width, height, std::vector<std::uint8_t>(static_cast<std::size_t>(width) * height)};
    for (std::uint32_t y = 0; y < glyph.height && top + y < height; ++y)
        for (std::uint32_t x = 0; x < glyph.width && left + x < width; ++x)
            cell.alpha[static_cast<std::size_t>(top + y) * width + left + x] = glyph.at(x, y);
    return cell;
}

Coverage half_coverage(const Coverage& coverage) {
    Coverage half{std::max<std::uint32_t>(coverage.width / 2, 1), std::max<std::uint32_t>(coverage.height / 2, 1), {}};
    half.alpha.resize(static_cast<std::size_t>(half.width) * half.height);
    for (std::uint32_t y = 0; y < half.height; ++y)
        for (std::uint32_t x = 0; x < half.width; ++x) {
            const auto x0 = std::min(2 * x, coverage.width - 1), x1 = std::min(2 * x + 1, coverage.width - 1);
            const auto y0 = std::min(2 * y, coverage.height - 1), y1 = std::min(2 * y + 1, coverage.height - 1);
            const auto sum = coverage.at(x0, y0) + coverage.at(x1, y0) + coverage.at(x0, y1) + coverage.at(x1, y1);
            half.alpha[static_cast<std::size_t>(y) * half.width + x] = static_cast<std::uint8_t>((sum + 2) / 4);
        }
    return half;
}

const std::array<std::uint8_t, 256>& light_tone() noexcept {
    static const auto table = [] {
        std::array<std::uint8_t, 256> t{};
        for (int i = 0; i < 256; ++i) {
            const double v = i / 255.0;
            const double s = v <= 0.0031308 ? 12.92 * v : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055;
            t[i] = static_cast<std::uint8_t>(std::clamp(std::lround(s * 255.0), 0L, 255L));
        }
        return t;
    }();
    return table;
}

void apply_tone(Coverage& coverage, const std::array<std::uint8_t, 256>& tone) noexcept {
    for (auto& a : coverage.alpha) a = tone[a];
}

std::size_t cell_pitch(PageFormat format, std::uint32_t width) noexcept {
    return block_format(format) ? static_cast<std::size_t>((width + 3) / 4) * 16 : width * pixel_bytes(format);
}
std::size_t cell_rows(PageFormat format, std::uint32_t height) noexcept {
    return block_format(format) ? (height + 3) / 4 : height;
}

void encode_cell(PageFormat format, const Coverage& coverage, std::uint32_t ink, std::uint8_t* out,
                 std::size_t pitch) noexcept {
    if (!block_format(format)) {
        for (std::uint32_t y = 0; y < coverage.height; ++y) {
            auto* row = out + y * pitch;
            if (format == PageFormat::a8) {
                for (std::uint32_t x = 0; x < coverage.width; ++x) row[x] = coverage.at(x, y);
                continue;
            }
            for (std::uint32_t x = 0; x < coverage.width; ++x) {
                row[4 * x + 0] = static_cast<std::uint8_t>(ink);
                row[4 * x + 1] = static_cast<std::uint8_t>(ink >> 8);
                row[4 * x + 2] = static_cast<std::uint8_t>(ink >> 16);
                row[4 * x + 3] = coverage.at(x, y);
            }
        }
        return;
    }
    for (std::uint32_t by = 0; by < (coverage.height + 3) / 4; ++by)
        for (std::uint32_t bx = 0; bx < (coverage.width + 3) / 4; ++bx) {
            std::array<std::uint8_t, 16> alpha{};
            for (std::uint32_t i = 0; i < 16; ++i) alpha[i] = coverage.at(bx * 4 + i % 4, by * 4 + i / 4);
            auto* block = out + by * pitch + bx * 16;
            if (format == PageFormat::dxt3)
                alpha_block_dxt3(alpha, block);
            else
                alpha_block_dxt5(alpha, block);
            color_block(ink, block + 8);
        }
}

Coverage decode_alpha(PageFormat format, const std::uint8_t* data, std::size_t pitch, std::uint32_t width,
                      std::uint32_t height) {
    Coverage coverage{width, height, std::vector<std::uint8_t>(static_cast<std::size_t>(width) * height)};
    for (std::uint32_t y = 0; y < height; ++y)
        for (std::uint32_t x = 0; x < width; ++x) {
            std::uint8_t a;
            if (block_format(format))
                a = block_alpha(format, data + (y / 4) * pitch + (x / 4) * 16, (y % 4) * 4 + x % 4);
            else
                a = data[y * pitch + pixel_bytes(format) * (x + 1) - 1];
            coverage.alpha[static_cast<std::size_t>(y) * width + x] = a;
        }
    return coverage;
}

std::uint32_t decode_color(PageFormat format, const std::uint8_t* data, std::size_t pitch, std::uint32_t x,
                           std::uint32_t y) noexcept {
    if (format == PageFormat::a8) return 0;
    if (!block_format(format)) {
        const auto* p = data + y * pitch + 4 * x;
        return p[2] << 16 | p[1] << 8 | p[0];
    }
    return block_color(data + (y / 4) * pitch + (x / 4) * 16 + 8, (y % 4) * 4 + x % 4);
}

std::uint32_t ink_of(PageFormat format, const std::uint8_t* data, std::size_t pitch, std::uint32_t width,
                     std::uint32_t height, std::uint32_t fallback) noexcept {
    if (!data || !width || !height) return fallback;
    // At most about 64K samples: a map page of the Chinese mod has 49 million pixels.
    const auto pixels = static_cast<std::uint64_t>(width) * height;
    std::uint32_t step = 1;
    while (pixels / (static_cast<std::uint64_t>(step) * step) > 65536) step *= 2;
    std::uint64_t r = 0, g = 0, b = 0, n = 0;
    for (std::uint32_t y = 0; y < height; y += step)
        for (std::uint32_t x = 0; x < width; x += step) {
            std::uint8_t a;
            if (block_format(format))
                a = block_alpha(format, data + (y / 4) * pitch + (x / 4) * 16, (y % 4) * 4 + x % 4);
            else
                a = data[y * pitch + pixel_bytes(format) * (x + 1) - 1];
            if (a < 192) continue;
            const auto c = decode_color(format, data, pitch, x, y);
            r += (c >> 16) & 0xFF, g += (c >> 8) & 0xFF, b += c & 0xFF, ++n;
        }
    if (!n) return fallback;
    return static_cast<std::uint32_t>((r / n) << 16 | (g / n) << 8 | (b / n));
}

float fit_em(const NativeGlyph* reference, FontLine line, FaceMetrics face) noexcept {
    if (reference && reference->advance > 0) return static_cast<float>(reference->advance);
    const auto height = line.line_height > 0 ? line.line_height : 16;
    const auto units = face.ascent + face.descent;
    if (!units || !face.units_per_em) return static_cast<float>(height);
    return static_cast<float>(height) * static_cast<float>(face.units_per_em) / static_cast<float>(units);
}

NativeGlyph fit_glyph(const InkBox& box, std::uint32_t x, std::uint32_t y, const NativeGlyph* reference,
                      const InkBox* reference_box, FontLine line) noexcept {
    NativeGlyph glyph{};
    glyph.x = static_cast<std::int16_t>(x);
    glyph.y = static_cast<std::int16_t>(y);
    glyph.width = static_cast<std::int16_t>(box.width);
    glyph.height = static_cast<std::int16_t>(box.height);
    const auto advance = std::lround(box.advance);
    if (reference && reference_box) {
        glyph.x_offset = static_cast<std::int16_t>(reference->x_offset + box.left - reference_box->left);
        glyph.y_offset = static_cast<std::int16_t>(reference->y_offset + box.top - reference_box->top);
        glyph.advance = static_cast<std::int16_t>(
            std::max(0L, advance + reference->advance - std::lround(reference_box->advance)));
    } else {
        glyph.x_offset = static_cast<std::int16_t>(box.left);
        glyph.y_offset = static_cast<std::int16_t>(line.base + box.top);
        glyph.advance = static_cast<std::int16_t>(advance);
    }
    return glyph;
}

std::span<const std::uint32_t> reference_scalars() noexcept {
    // 中 国 國 的 あ 한 가
    static constexpr std::uint32_t scalars[] = {0x4E2D, 0x56FD, 0x570B, 0x7684, 0x3042, 0xD55C, 0xAC00};
    return scalars;
}

std::uint32_t byte_scalar(std::uint32_t id) noexcept {
    // Windows-1252 at 0x80-0x9F (0 where the code page has no character).
    static constexpr std::array<std::uint32_t, 32> cp1252 = {
        0x20AC, 0,      0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
        0x2039, 0x0152, 0,      0x017D, 0,      0,      0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
        0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0,      0x017E, 0x0178};
    if (id < 0x20 || id == 0x7F || id > 0xFF) return 0;
    if (id >= 0x80 && id <= 0x9F) return cp1252[id - 0x80];
    return id;
}

std::string_view mei_font_for(std::string_view name, bool mod) noexcept {
    // The game's fonts and Mei's font of each, as the original maps them (upstream
    // src/font_assets.cpp player_font_path).
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 24> game = {{
        {"Arial12", "ui-14"},  {"Arial12_bold", "ui-14"},     {"garamond_12", "ui-14"},   {"garamond_14", "ui-14"},
        {"garamond_14_bold", "ui-14"}, {"garamond_16", "ui-16"}, {"garamond_16_bold", "ui-16"}, {"garamond_24", "ui-24"},
        {"Mapfont", "map"},    {"standard", "ui-14"},         {"standard_18", "ui-14"},   {"standard_22", "ui-14"},
        {"tahoma_20_bold", "ui-14"}, {"tahoma_60", "map"},    {"vic_18", "ui-16"},        {"vic_18_grey", "ui-16"},
        {"vic_18s", "ui-16"},  {"vic_22", "ui-18"},           {"vic_22_bl", "ui-18"},     {"vic_22s", "ui-18"},
        {"vic_29", "ui-24"},   {"vic_29s", "ui-24"},          {"vic_36", "ui-24"},        {"vic_36s", "ui-24"},
    }};
    for (const auto& [font, mei] : game)
        if (name == font) return mei;
    if (!mod) return {};
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
    for (std::size_t i = 0; i + 3 <= name.size(); ++i)
        if (lower(name[i]) == 'm' && lower(name[i + 1]) == 'a' && lower(name[i + 2]) == 'p') return "map";
    // The last number in the name.
    auto end = name.size();
    while (end > 0 && (name[end - 1] < '0' || name[end - 1] > '9')) --end;
    if (end == 0) return {};
    std::uint32_t size = 0, scale = 1;
    for (auto i = end; i > 0 && name[i - 1] >= '0' && name[i - 1] <= '9' && scale <= 1000; --i, scale *= 10)
        size += static_cast<std::uint32_t>(name[i - 1] - '0') * scale;
    if (size > 40) return "map";
    if (size <= 14) return "ui-14";
    if (size <= 16) return "ui-16";
    if (size <= 20) return "ui-18";
    return "ui-24";
}

}  // namespace unicode_patch

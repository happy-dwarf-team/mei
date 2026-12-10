#include "map_field.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace unicode_patch {

namespace {

// Far from everything.
constexpr float kFar = 1e20f;

// What the pixel shader reads the page with, and what takes its place.
constexpr std::string_view kSample = "tex2D( DiffuseTexture, v.vTexCoord )";
constexpr std::string_view kDecoded = "MeiMapName( v.vTexCoord )";

// The names' ink and the outline around it, with its opacity one to six texels from the ink, as the
// Simplified Chinese translation mod's map font has them. The game's own map font is drawn alike.
constexpr std::string_view kInk = "float3( 0.0627f, 0.0471f, 0.0627f )";
constexpr std::string_view kOutline = "float3( 0.5137f, 0.5098f, 0.5137f )";
constexpr std::array<int, 6> kOutlineAlpha = {190, 141, 94, 50, 21, 7};

// For each place p on a line, the least of value[q] + (p - q)^2 over every q, and that q: the lower
// envelope of the parabolas rooted at each place.
void along(const std::vector<float>& value, std::vector<float>& least, std::vector<std::size_t>& at) {
    const auto n = value.size();
    least.resize(n);
    at.resize(n);
    if (!n) return;
    std::vector<std::size_t> roots(n, 0);
    std::vector<float> starts(n + 1, 0.0f);
    std::size_t k = 0;
    starts[0] = -kFar;
    starts[1] = kFar;
    for (std::size_t q = 1; q < n; ++q) {
        const auto meets = [&](std::size_t r) {
            return ((value[q] + static_cast<float>(q * q)) - (value[r] + static_cast<float>(r * r))) /
                   static_cast<float>(2 * q - 2 * r);
        };
        float s = meets(roots[k]);
        while (k > 0 && s <= starts[k]) s = meets(roots[--k]);
        roots[++k] = q;
        starts[k] = s;
        starts[k + 1] = kFar;
    }
    k = 0;
    for (std::size_t p = 0; p < n; ++p) {
        while (starts[k + 1] < static_cast<float>(p)) ++k;
        const auto apart = static_cast<float>(p) - static_cast<float>(roots[k]);
        least[p] = apart * apart + value[roots[k]];
        at[p] = roots[k];
    }
}

std::string decoder(std::uint32_t spread) {
    std::string band;
    for (std::size_t i = 0; i < kOutlineAlpha.size(); ++i)
        band += std::format("\t\t\tvBand += {:.4f}f * saturate( 1.0f - abs( t - {}.0f ) );\n",
                            static_cast<float>(kOutlineAlpha[i]) / 255.0f, i + 1);
    return std::format(
        "\n"
        "\t\t// Mei: the map font's page holds each glyph's distance from its ink's edge,\n"
        "\t\t// 0.5 on the edge and {0} texels from it at 0 and 1.\n"
        "\t\tfloat4 MeiMapName( float2 vUV )\n"
        "\t\t{{\n"
        "\t\t\tfloat vDistance = ( 0.5f - tex2D( DiffuseTexture, vUV ).a ) * {1}.0f;\n"
        "\t\t\tfloat vPixel = max( length( float2( ddx( vDistance ), ddy( vDistance ) ) ), 0.0001f );\n"
        "\t\t\tfloat vInk = saturate( 0.5f - vDistance / vPixel );\n"
        "\t\t\tfloat vBand = 0.0f;\n"
        "\t\t\tfloat t = max( vDistance + 0.5f, 1.0f );\n"
        "{2}"
        "\t\t\tfloat vAlpha = vInk + vBand * ( 1.0f - vInk );\n"
        "\t\t\tfloat3 vColor = ( {3} * vInk + {4} * ( vBand * ( 1.0f - vInk ) ) ) / max( vAlpha, 0.0001f );\n"
        "\t\t\treturn float4( vColor, vAlpha );\n"
        "\t\t}}\n",
        spread, 2 * spread, band, kInk, kOutline);
}

std::uint32_t crc32(std::string_view data) noexcept {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (const char c : data) {
        crc ^= static_cast<std::uint8_t>(c);
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (crc & 1 ? 0xEDB88320u : 0u);
    }
    return ~crc;
}

void put(std::string& out, std::uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) out.push_back(static_cast<char>(value >> (8 * i) & 0xFF));
}

}  // namespace

std::vector<std::pair<float, std::size_t>> nearest_seed(const std::vector<bool>& seeds, std::uint32_t width,
                                                        std::uint32_t height) {
    const std::size_t w = width, h = height;
    // Across each row: the squared distance to the nearest seed in it, and its column.
    std::vector<float> squared(w * h), line, least;
    std::vector<std::size_t> column(w * h), at;
    for (std::size_t y = 0; y < h; ++y) {
        line.resize(w);
        for (std::size_t x = 0; x < w; ++x) line[x] = seeds[y * w + x] ? 0.0f : kFar;
        along(line, least, at);
        std::copy(least.begin(), least.end(), squared.begin() + static_cast<std::ptrdiff_t>(y * w));
        std::copy(at.begin(), at.end(), column.begin() + static_cast<std::ptrdiff_t>(y * w));
    }
    // Down each column: the row whose nearest seed is nearest.
    std::vector<std::pair<float, std::size_t>> found(w * h);
    for (std::size_t x = 0; x < w; ++x) {
        line.resize(h);
        for (std::size_t y = 0; y < h; ++y) line[y] = squared[y * w + x];
        along(line, least, at);
        for (std::size_t y = 0; y < h; ++y)
            found[y * w + x] = least[y] >= kFar ? std::pair<float, std::size_t>(1e10f, 0)
                                                : std::pair(std::sqrt(least[y]), at[y] * w + column[at[y] * w + x]);
    }
    return found;
}

Coverage distance_field(const Coverage& glyph, std::uint32_t spread) {
    const auto width = glyph.width + 2 * spread, height = glyph.height + 2 * spread;
    auto field = place_coverage(glyph, spread, spread, width, height);
    const auto coverage = field.alpha;
    std::vector<bool> edges(coverage.size());
    for (std::uint32_t y = 0; y < height; ++y)
        for (std::uint32_t x = 0; x < width; ++x) {
            const auto c = field.at(x, y);
            // Covered in part, or whole ink beside none: the edge is here or between them.
            const auto beside = [&](bool inside, std::uint32_t bx, std::uint32_t by) {
                return inside && field.at(bx, by) == 255 - c;
            };
            edges[static_cast<std::size_t>(y) * width + x] =
                (c > 0 && c < 255) || beside(x > 0, x - 1, y) || beside(x + 1 < width, x + 1, y) ||
                beside(y > 0, x, y - 1) || beside(y + 1 < height, x, y + 1);
        }
    const auto nearest = nearest_seed(edges, width, height);
    for (std::size_t i = 0; i < coverage.size(); ++i) {
        const auto [distance, edge] = nearest[i];
        // The edge lies half a texel less the edge pixel's coverage from its centre, outwards.
        const float out = (coverage[i] >= 0x80 ? -distance : distance) + 0.5f -
                          static_cast<float>(coverage[edge]) / 255.0f;
        const float value = std::clamp(0.5f - out / static_cast<float>(2 * spread), 0.0f, 1.0f);
        field.alpha[i] = static_cast<std::uint8_t>(std::lround(value * 255.0f));
    }
    return field;
}

std::optional<std::string> field_shader(std::string_view text, std::uint32_t spread) {
    const auto at = text.find(kSample);
    if (at == std::string_view::npos || text.find(kSample, at + 1) != std::string_view::npos) return std::nullopt;
    const auto code = text.rfind("[[", at);
    if (code == std::string_view::npos) return std::nullopt;
    std::string out(text.substr(0, code + 2));
    out += decoder(spread);
    out += text.substr(code + 2, at - code - 2);
    out += kDecoded;
    out += text.substr(at + kSample.size());
    return out;
}

std::string stored_zip(std::string_view path, std::string_view data) {
    const auto name_size = static_cast<std::uint32_t>(path.size()), size = static_cast<std::uint32_t>(data.size());
    const auto crc = crc32(data);
    // What the local and the central header share: version 1.0, no flags, stored, 1 January 1980.
    const auto common = [&](std::string& out) {
        put(out, 10, 2);
        put(out, 0, 2);
        put(out, 0, 2);
        put(out, 0, 2);
        put(out, 0x21, 2);
        put(out, crc, 4);
        put(out, size, 4);
        put(out, size, 4);
        put(out, name_size, 2);
        put(out, 0, 2);
    };
    std::string zip;
    put(zip, 0x04034B50, 4);
    common(zip);
    zip += path;
    zip += data;
    const auto central = static_cast<std::uint32_t>(zip.size());
    put(zip, 0x02014B50, 4);
    put(zip, 10, 2);
    common(zip);
    put(zip, 0, 2);  // comment
    put(zip, 0, 2);  // disk
    put(zip, 0, 2);  // attributes
    put(zip, 0, 4);
    put(zip, 0, 4);  // the local header
    zip += path;
    const auto central_size = static_cast<std::uint32_t>(zip.size()) - central;
    put(zip, 0x06054B50, 4);
    put(zip, 0, 2);
    put(zip, 0, 2);
    put(zip, 1, 2);
    put(zip, 1, 2);
    put(zip, central_size, 4);
    put(zip, central, 4);
    put(zip, 0, 2);
    return zip;
}

}  // namespace unicode_patch

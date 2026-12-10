// Map names from distance fields without the game (map_field.cpp): the distance transform against
// a search of every seed, a glyph's field, the shader's changed text, the page's format and the
// archive PhysFS mounts. The shader's cases follow EU4 Harmony 1.3.2's own tests.
#include "map_field.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++g_failures;
    }
}

using namespace unicode_patch;

void distances() {
    constexpr std::uint32_t kWidth = 23, kHeight = 17;
    std::uint32_t state = 12345;
    bool right = true, seeded = true;
    for (int round = 0; round < 20; ++round) {
        std::vector<bool> seeds(kWidth * kHeight);
        for (std::size_t i = 0; i < seeds.size(); ++i) {
            state = state * 1103515245u + 12345u;
            seeds[i] = (state >> 16) % (round + 2) == 0;
        }
        const auto found = nearest_seed(seeds, kWidth, kHeight);
        for (std::uint32_t y = 0; y < kHeight; ++y)
            for (std::uint32_t x = 0; x < kWidth; ++x) {
                float least = std::numeric_limits<float>::max();
                for (std::size_t s = 0; s < seeds.size(); ++s)
                    if (seeds[s])
                        least = std::min(least, std::hypot(static_cast<float>(x) - static_cast<float>(s % kWidth),
                                                           static_cast<float>(y) - static_cast<float>(s / kWidth)));
                const auto [distance, seed] = found[y * kWidth + x];
                right = right && std::fabs(distance - least) < 1e-3f;
                seeded = seeded && seeds[seed] &&
                         std::fabs(std::hypot(static_cast<float>(x) - static_cast<float>(seed % kWidth),
                                              static_cast<float>(y) - static_cast<float>(seed / kWidth)) -
                                   distance) < 1e-3f;
            }
    }
    check(right, "the distance of the nearest seed");
    check(seeded, "the seed found is that far");
    const auto none = nearest_seed(std::vector<bool>(12), 4, 3);
    check(none.size() == 12 && none[5].first > 1e9f, "no seed: far from everything");
    check(nearest_seed({}, 0, 0).empty(), "an empty grid");
}

// A 20 x 20 square of ink: the field along the row through its middle.
void fields() {
    Coverage square{20, 20, std::vector<std::uint8_t>(400, 255)};
    const auto field = distance_field(square, kFieldSpread);
    check(field.width == 36 && field.height == 36, "larger by the spread on every side");
    const auto texels = [&](std::uint32_t x) {  // from the ink's edge, outwards
        return (0.5f - static_cast<float>(field.at(x, 18)) / 255.0f) * 2 * kFieldSpread;
    };
    // The edge is at x = 8 (between texels 7 and 8, whose centres are half a texel from it).
    bool even = true;
    for (std::uint32_t x = 1; x < 15; ++x) even = even && std::fabs(texels(x) - (7.5f - static_cast<float>(x))) < 0.07f;
    check(even, "a texel's distance from a whole edge");
    check(field.at(0, 0) == 0, "nothing in the corner");
    check(field.at(18, 18) == 255, "whole ink inside, past the spread");

    // The same square with a column of ink covered by a quarter before it: the edge is a quarter out.
    Coverage soft{21, 20, std::vector<std::uint8_t>(420, 255)};
    for (std::uint32_t y = 0; y < 20; ++y) soft.alpha[y * 21] = 64;
    const auto moved = distance_field(soft, kFieldSpread);
    const float at = (0.5f - static_cast<float>(moved.at(5, 18)) / 255.0f) * 2 * kFieldSpread;
    check(std::fabs(at - 3.25f) < 0.1f, "the edge to a fraction of a texel");

    // A field's bilinear half is on the ink's edge: between texels 7 and 8 here.
    check(std::abs((field.at(7, 18) + field.at(8, 18)) / 2 - 128) <= 1, "half on the edge");

    const auto blank = distance_field(Coverage{4, 4, std::vector<std::uint8_t>(16, 0)}, kFieldSpread);
    bool empty = true;
    for (const auto a : blank.alpha) empty = empty && a == 0;
    check(empty, "no ink: an empty field");
}

constexpr std::string_view kGame =
    "VertexShader =\n{\n\tMainCode VertexShader\n\t[[\n\t\tVS_OUTPUT main( const VS_INPUT v )\n\t\t{}\n\t]]\n}\n"
    "PixelShader = \n{\n\tMainCode PixelShader\n\t[[\n\t\tfloat4 main( VS_OUTPUT v ) : PDX_COLOR\n\t\t{\n"
    "\t\t\tfloat4 vSample = tex2D( DiffuseTexture, v.vTexCoord );\n\t\t\treturn vSample;\n\t\t}\n\t]]\n}\n";

void shaders() {
    const auto changed = field_shader(kGame, kFieldSpread);
    check(changed.has_value(), "a shader like the game's is changed");
    if (changed) {
        const auto function = changed->find("float4 MeiMapName( float2 vUV )");
        const auto main = changed->find("float4 main( VS_OUTPUT v ) : PDX_COLOR");
        check(function != std::string::npos && main != std::string::npos && function < main &&
                  changed->rfind("[[", function) == changed->rfind("[[", main),
              "the function before main, in the pixel shader's code");
        check(changed->find("vSample = MeiMapName( v.vTexCoord );") != std::string::npos, "the read goes through it");
        check(changed->find("tex2D( DiffuseTexture, v.vTexCoord )") == std::string::npos, "and is gone");
        check(changed->find(".a ) * 16.0f") != std::string::npos, "the page's values become texels");
        check(!field_shader(*changed, kFieldSpread), "a changed shader is not changed again");
        if (const char* out = std::getenv("MEI_TEST_SHADER")) {
            if (std::FILE* f = nullptr; !fopen_s(&f, out, "wb")) {
                std::fwrite(changed->data(), 1, changed->size(), f);
                std::fclose(f);
            }
        }
    }
    check(!field_shader("no shader", kFieldSpread), "no read of the page: not changed");
    check(!field_shader(std::string(kGame) + std::string(kGame), kFieldSpread), "two reads: not changed");
    check(!field_shader("tex2D( DiffuseTexture, v.vTexCoord )", kFieldSpread), "no code block: not changed");
    check(!field_shader("", kFieldSpread), "an empty file: not changed");
}

void pages() {
    Coverage ramp{8, 8, std::vector<std::uint8_t>(64)};
    for (std::size_t i = 0; i < 64; ++i) ramp.alpha[i] = static_cast<std::uint8_t>(i * 4);
    check(cell_pitch(PageFormat::a8, 8) == 8 && cell_rows(PageFormat::a8, 8) == 8, "A8: a byte a texel");
    std::vector<std::uint8_t> data(64);
    encode_cell(PageFormat::a8, ramp, 0xFFFFFF, data.data(), 8);
    check(data == ramp.alpha, "A8: the values as they are");
    check(decode_alpha(PageFormat::a8, data.data(), 8, 8, 8).alpha == ramp.alpha, "and read back");
    check(!block_format(PageFormat::a8), "A8 has no blocks");
    check(!page_format(28), "a file's A8 page is not one to draw on");
}

std::uint32_t number(std::string_view zip, std::size_t at, int bytes) {
    std::uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) value |= static_cast<std::uint32_t>(static_cast<std::uint8_t>(zip[at + i])) << (8 * i);
    return value;
}

void archives() {
    const std::string_view path = "gfx/FX/mapname.shader", data = "123456789";
    const auto zip = stored_zip(path, data);
    check(zip.size() == 30 + 46 + 22 + 2 * path.size() + data.size(), "a header, the file, the directory and its end");
    check(number(zip, 0, 4) == 0x04034B50 && number(zip, 14, 4) == 0xCBF43926 && number(zip, 8, 2) == 0,
          "the file's header, stored, with its CRC-32");
    check(number(zip, 18, 4) == 9 && number(zip, 22, 4) == 9 && number(zip, 26, 2) == path.size() &&
              zip.substr(30, path.size()) == path && zip.substr(30 + path.size(), 9) == data,
          "its sizes, name and bytes");
    const auto end = zip.size() - 22;
    const auto central = number(zip, end + 16, 4);
    check(number(zip, end, 4) == 0x06054B50 && number(zip, end + 8, 2) == 1 && number(zip, end + 10, 2) == 1 &&
              number(zip, end + 12, 4) == 46 + path.size() && central + 46 + path.size() == end,
          "the directory's end");
    check(number(zip, central, 4) == 0x02014B50 && number(zip, central + 16, 4) == 0xCBF43926 &&
              number(zip, central + 24, 4) == 9 && number(zip, central + 28, 2) == path.size() &&
              number(zip, central + 42, 4) == 0 && zip.substr(central + 46, path.size()) == path,
          "the directory's entry");
    if (const char* out = std::getenv("MEI_TEST_ZIP")) {
        if (std::FILE* f = nullptr; !fopen_s(&f, out, "wb")) {
            std::fwrite(zip.data(), 1, zip.size(), f);
            std::fclose(f);
        }
    }
}

}  // namespace

int map_field_tests() {
    distances();
    fields();
    shaders();
    pages();
    archives();
    return g_failures;
}

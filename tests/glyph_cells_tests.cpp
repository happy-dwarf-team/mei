// Run-time glyphs without the game (glyph_cells.cpp, system_fonts.cpp, the language count of
// localisation.cpp): the strip's size, the packer, the cell encoders decoded back, the tone curve,
// the mips, the metrics fit, the translation's language and, where Windows has the face, one glyph
// drawn by DirectWrite.
#include "glyph_cells.hpp"
#include "localisation.hpp"
#include "system_fonts.hpp"

#include <cmath>
#include <cstdio>
#include <array>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dwrite_2.h>
#include <wrl/client.h>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++g_failures;
    }
}

using namespace unicode_patch;

std::string u8(const char8_t* text) { return reinterpret_cast<const char*>(text); }

void strips() {
    check(strip_rows(2048, false, false, 16384) == 256, "a mod's page of 2048 rows: 256");
    check(strip_rows(4096, false, false, 16384) == 512, "4096 rows: an eighth");
    check(strip_rows(1610, false, false, 16384) == 258, "rows to a multiple of 4");
    check(strip_rows(7663, false, true, 16384) == 977, "a page with mips: a multiple of 64 in all");
    check(strip_rows(256, true, false, 16384) == 128, "the game's own page: 128");
    check(strip_rows(16000, false, false, 16384) == 384, "never past 16,384 rows");
    check(strip_rows(16380, false, false, 16384) == 0, "no strip where less than a cell row fits");
    check(strip_rows(4096, false, false, 4096) == 0, "never past the device's limit");
    check(strip_rows(3000, false, false, 0) == 376, "no limit from the device: 16,384");
}

void packing() {
    ShelfPacker packer(64, 10, 40, 4);
    const auto a = packer.place(10, 10);
    check(a && a->x == 0 && a->y == 12 && a->width == 12 && a->height == 12, "the first cell, aligned below the file");
    const auto b = packer.place(60, 5);
    check(b && b->x == 0 && b->y == 24 && b->width == 60 && b->height == 8, "a cell too wide for the shelf opens one");
    check(!packer.place(10, 20), "a cell past the strip's bottom");
    const auto c = packer.place(8, 4);
    check(c && c->x == 0 && c->y == 32, "a refused cell takes no room: a small one fits on the next shelf");
    check(!packer.place(100, 4), "wider than the page");
    ShelfPacker mips(256, 100, 400, 32);
    const auto d = mips.place(40, 40);
    check(d && d->y == 128 && d->width == 64 && d->x % 32 == 0, "cells on a page with mips are aligned to 32");
}

Coverage sample(std::uint32_t width, std::uint32_t height) {
    Coverage c{width, height, std::vector<std::uint8_t>(static_cast<std::size_t>(width) * height)};
    std::uint32_t state = 12345;
    for (auto& a : c.alpha) {
        state = state * 1103515245 + 12345;
        a = static_cast<std::uint8_t>(state >> 16);
    }
    c.alpha[0] = 0;
    c.alpha[1] = 255;
    return c;
}

int max_error(const Coverage& a, const Coverage& b) {
    int error = 0;
    for (std::size_t i = 0; i < a.alpha.size(); ++i) error = std::max(error, std::abs(a.alpha[i] - b.alpha[i]));
    return error;
}

bool near_color(std::uint32_t a, std::uint32_t b, int bound) {
    for (int shift = 0; shift <= 16; shift += 8)
        if (std::abs(static_cast<int>((a >> shift) & 0xFF) - static_cast<int>((b >> shift) & 0xFF)) > bound)
            return false;
    return true;
}

void encoders() {
    const auto coverage = sample(16, 8);
    const std::uint32_t ink = 0x204080;
    for (const auto format : {PageFormat::argb, PageFormat::dxt3, PageFormat::dxt5}) {
        const auto pitch = cell_pitch(format, 16);
        std::vector<std::uint8_t> data(pitch * cell_rows(format, 8));
        encode_cell(format, coverage, ink, data.data(), pitch);
        const auto back = decode_alpha(format, data.data(), pitch, 16, 8);
        const int bound = format == PageFormat::argb ? 0 : format == PageFormat::dxt3 ? 9 : 19;
        check(max_error(coverage, back) <= bound, "the alpha decodes back within the format's step");
        check(near_color(decode_color(format, data.data(), pitch, 5, 3), ink, 8), "the colour is the ink");
        check(back.alpha[0] == 0, "zero stays transparent");
    }
    check(cell_pitch(PageFormat::dxt5, 16) == 64 && cell_rows(PageFormat::dxt5, 8) == 2, "a DXT5 row of blocks");
    check(cell_pitch(PageFormat::argb, 16) == 64 && cell_rows(PageFormat::argb, 8) == 8, "an A8R8G8B8 row");
    check(page_format(21) == PageFormat::argb && page_format(0x35545844) == PageFormat::dxt5 && !page_format(28),
          "the formats with an encoder");

    // A map page's ink from its opaque pixels.
    std::vector<std::uint8_t> page(8 * 8 * 4, 0);
    for (int i = 0; i < 4; ++i) {
        page[i * 4 + 0] = 0x30, page[i * 4 + 1] = 0x20, page[i * 4 + 2] = 0x10, page[i * 4 + 3] = 0xFF;
    }
    check(ink_of(PageFormat::argb, page.data(), 32, 8, 8, 1) == 0x102030, "the mean of the opaque pixels");
    std::vector<std::uint8_t> clear(8 * 8 * 4, 0);
    check(ink_of(PageFormat::argb, clear.data(), 32, 8, 8, 7) == 7, "none opaque: the fallback");
}

void tone_and_mips() {
    const auto& tone = light_tone();
    check(tone[0] == 0 && tone[255] == 255, "the tone curve keeps both ends");
    check(tone[128] == 188, "and lifts the middle as sRGB does");
    Coverage c{4, 2, {0, 255, 100, 100, 255, 0, 100, 100}};
    const auto half = half_coverage(c);
    check(half.width == 2 && half.height == 1 && half.alpha[0] == 128 && half.alpha[1] == 100, "a 2x2 box mean");
    Coverage glyph{2, 2, {1, 2, 3, 4}};
    const auto placed = place_coverage(glyph, 1, 1, 4, 4);
    check(placed.at(1, 1) == 1 && placed.at(2, 2) == 4 && placed.at(0, 0) == 0 && placed.at(3, 3) == 0,
          "the coverage inside its cell's margin");
}

void metrics() {
    NativeGlyph reference{};
    reference.x_offset = 1;
    reference.y_offset = 5;
    reference.advance = 24;
    check(fit_em(&reference, {30, 25}, {2048, 2167, 536}) == 24, "the em is the reference glyph's advance");
    check(std::fabs(fit_em(nullptr, {30, 25}, {2048, 2167, 536}) - 22.73f) < 0.01f, "or the face fitted into the line");
    const InkBox reference_box{1, -20, 22, 22, 24.2f};
    const InkBox box{2, -18, 20, 22, 24.4f};
    const auto fitted = fit_glyph(box, 100, 200, &reference, &reference_box, {30, 25});
    check(fitted.x == 100 && fitted.y == 200 && fitted.width == 20 && fitted.height == 22, "the cell");
    check(fitted.x_offset == 2 && fitted.y_offset == 7 && fitted.advance == 24, "placed as the page's own glyph");
    const auto plain = fit_glyph(box, 0, 0, nullptr, nullptr, {30, 25});
    check(plain.x_offset == 2 && plain.y_offset == 7 && plain.advance == 24, "or on the font's base");
}

void languages() {
    const auto language_of = [](std::initializer_list<std::string> values) {
        LanguageCounts counts;
        for (const auto& value : values) count_language(value, counts);
        return pick_language(counts, values.size());
    };
    check(language_of({u8(u8"我们的国家"), u8(u8"中国")}) == CjkLanguage::simplified, "Simplified Chinese");
    check(language_of({u8(u8"我們的國家"), u8(u8"中國")}) == CjkLanguage::traditional, "Traditional Chinese");
    check(language_of({u8(u8"こんにちは"), u8(u8"日本の国")}) == CjkLanguage::japanese, "Japanese by its kana");
    check(language_of({u8(u8"한국어"), u8(u8"대한민국")}) == CjkLanguage::korean, "Korean by its Hangul");
    check(language_of({u8(u8"中文"), u8(u8"・")}) == CjkLanguage::simplified, "no telling: Simplified");
    LanguageCounts few;
    few.kana = 3;
    check(pick_language(few, 100) == CjkLanguage::simplified, "a few Japanese names in a Chinese translation");
}

void system_glyph() {
    const auto glyph = draw_system_glyph(0x4E2D, CjkLanguage::simplified, 32, false);
    if (!glyph) {
        std::printf("SKIP: no system face has U+4E2D\n");
        return;
    }
    check(glyph->box.width > 8 && glyph->box.height > 8 && glyph->box.width <= 40, "中 has ink at 32 px");
    check(glyph->box.top < 0, "above the baseline");
    check(glyph->box.advance > 28 && glyph->box.advance < 36, "and an em's advance");
    check(glyph->coverage.alpha.size() == static_cast<std::size_t>(glyph->box.width) * glyph->box.height, "coverage");
    const auto space = draw_system_glyph(0x3000, CjkLanguage::simplified, 32, false);
    check(space && space->box.width == 0 && space->box.advance > 28, "an ideographic space: no ink, an advance");
    check(!draw_system_glyph(0xD800, CjkLanguage::simplified, 32, false), "no surrogate");
    // 骨 is one code point with a Simplified, a Traditional and a Japanese shape.
    const auto sc = draw_system_glyph(0x9AA8, CjkLanguage::simplified, 48, false);
    const auto tc = draw_system_glyph(0x9AA8, CjkLanguage::traditional, 48, false);
    const auto ja = draw_system_glyph(0x9AA8, CjkLanguage::japanese, 48, false);
    std::printf("faces of U+9AA8: %s, %s, %s\n", sc ? sc->face.c_str() : "-", tc ? tc->face.c_str() : "-",
                ja ? ja->face.c_str() : "-");
    if (sc && tc && sc->face != tc->face) check(sc->coverage.alpha != tc->coverage.alpha, "骨 in the Traditional face");
    if (sc && ja && sc->face != ja->face) check(sc->coverage.alpha != ja->coverage.alpha, "骨 in the Japanese face");
    const auto metrics = system_face_metrics(CjkLanguage::simplified, false);
    check(metrics.units_per_em > 0 && metrics.ascent > 0, "the base face's metrics");
}

// The face lookup where the language's family is missing, with a font fallback that maps nothing, as
// Wine's for the ranges it has no family for.
void missing_faces() {
    using Microsoft::WRL::ComPtr;
    ComPtr<IDWriteFactory2> factory;
    ComPtr<IDWriteFontFallbackBuilder> builder;
    ComPtr<IDWriteFontFallback> nothing;
    ComPtr<IDWriteFontCollection> fonts;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory2),
                                   reinterpret_cast<IUnknown**>(factory.GetAddressOf()))) ||
        FAILED(factory->CreateFontFallbackBuilder(&builder)) || FAILED(builder->CreateFontFallback(&nothing)) ||
        FAILED(factory->GetSystemFontCollection(&fonts, FALSE)))
        return check(false, "DirectWrite makes a fallback that maps nothing");
    const auto installed = [&](const wchar_t* family) {
        UINT32 index = 0;
        BOOL exists = FALSE;
        return SUCCEEDED(fonts->FindFamilyName(family, &index, &exists)) && exists;
    };
    constexpr std::array missing{L"No Such Family of Mei's", L"Nor This One"};
    constexpr std::array second{L"No Such Family of Mei's", L"Arial"};
    const FaceSource none{missing, nothing.Get()}, next{second, nothing.Get()};

    check(!draw_system_glyph('A', CjkLanguage::japanese, 32, false, none), "no family and no fallback: no glyph");
    check(std::string_view(system_glyph_failure()) == "no system font has it", "and the log can say why");
    check(!system_fonts_draw(CjkLanguage::japanese, none), "Mei's fonts stay off where nothing is drawn");
    const auto a = draw_system_glyph('A', CjkLanguage::japanese, 32, false, next);
    check(a && a->face == "Arial" && a->box.width > 8, "the next family where the language's is missing");
    const auto dots = draw_system_glyph(0x2026, CjkLanguage::japanese, 32, false, next);
    check(dots && dots->face == "Arial" && dots->box.width > 8, "and its ellipsis, which Wine's fallback lacks");
    check(!system_fonts_draw(CjkLanguage::japanese, next), "Latin alone is not enough for a Japanese translation");
    check(system_glyph_failure()[0] != 0, "with a reason");
    // The system's own fallback, the language's family missing.
    check(draw_system_glyph('A', CjkLanguage::japanese, 32, false, FaceSource{missing}).has_value(),
          "the system's fallback when no family is there");

    for (const auto language : {CjkLanguage::simplified, CjkLanguage::traditional, CjkLanguage::japanese,
                                CjkLanguage::korean}) {
        const auto faces = language_faces(language);
        check(std::wstring_view(faces.families.front()) == language_family(language), "the language's family first");
        if (!installed(faces.families.front())) {
            std::printf("SKIP: %ls is not installed\n", faces.families.front());
            continue;
        }
        check(system_fonts_draw(language, faces), "the system's fonts draw the language");
        // As on Proton for Traditional Chinese and Japanese: the language's own family missing.
        const FaceSource others{faces.families.subspan(1), nothing.Get()};
        if (installed(L"Microsoft YaHei"))
            check(system_fonts_draw(language, others) || language == CjkLanguage::korean,
                  "the others draw it without the language's family and without a fallback");
    }
}

void mei_fonts() {
    check(empty_page(4, 4) && empty_page(1, 1), "this version's page has nothing on it");
    check(!empty_page(2048, 2048) && !empty_page(8, 4) && !empty_page(4, 8), "an earlier version's has its glyphs");
    check(byte_scalar(0x41) == 0x41 && byte_scalar(0x20) == 0x20 && byte_scalar(0xE9) == 0xE9, "Latin-1 as it is");
    check(byte_scalar(0x80) == 0x20AC && byte_scalar(0x99) == 0x2122 && byte_scalar(0x9F) == 0x178,
          "0x80-0x9F as Windows-1252");
    check(!byte_scalar(0x81) && !byte_scalar(0x1F) && !byte_scalar(0x7F) && !byte_scalar(0x100),
          "no character for a control byte or a hole in Windows-1252");
    std::uint32_t drawn = 0;
    for (std::uint32_t id = 0; id <= 0xFF; ++id) drawn += byte_scalar(id) != 0;
    check(drawn == 95 + 27 + 96, "218 of the 256 draw a character");

    check(mei_font_for("vic_22", false) == "ui-18" && mei_font_for("Mapfont", false) == "map" &&
              mei_font_for("garamond_12", false) == "ui-14" && mei_font_for("vic_36s", false) == "ui-24",
          "the game's fonts as the original maps them");
    check(mei_font_for("zh-hans-18", false).empty() && mei_font_for("vic_22x", false).empty(),
          "another name only for a mod's font");
    check(mei_font_for("zh-hans-18", true) == "ui-18" && mei_font_for("zh-hans-12", true) == "ui-14" &&
              mei_font_for("Trad-zh-16", true) == "ui-16" && mei_font_for("Trad-zh-24", true) == "ui-24",
          "a mod's font by the number in its name");
    check(mei_font_for("zh-hans-map", true) == "map" && mei_font_for("Trad-zh-MAP", true) == "map" &&
              mei_font_for("cn_60", true) == "map",
          "a mod's map font by name or size");
    check(mei_font_for("vic_22", true) == "ui-18", "a mod's font with a game font's name maps as the game's");
    check(mei_font_for("chinese", true).empty() && mei_font_for("", true).empty(), "no number: none");
    check(mei_font_for("cn_20_bold", true) == "ui-18", "the last number in the name");
}

}  // namespace

int glyph_cells_tests() {
    strips();
    packing();
    encoders();
    tone_and_mips();
    metrics();
    languages();
    system_glyph();
    missing_faces();
    mei_fonts();
    return g_failures;
}

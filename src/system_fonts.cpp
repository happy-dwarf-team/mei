#include "system_fonts.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dwrite_2.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <mutex>

namespace unicode_patch {

namespace {

using Microsoft::WRL::ComPtr;

// One character for the fallback's analysis, in the language's locale.
class OneCharacter final : public IDWriteTextAnalysisSource {
public:
    OneCharacter(const wchar_t* text, UINT32 length, const wchar_t* locale) noexcept
        : text_(text), length_(length), locale_(locale) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) noexcept override {
        if (id == __uuidof(IUnknown) || id == __uuidof(IDWriteTextAnalysisSource)) {
            *out = static_cast<IDWriteTextAnalysisSource*>(this);
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    // On the stack for one call: no reference counting.
    ULONG STDMETHODCALLTYPE AddRef() noexcept override { return 1; }
    ULONG STDMETHODCALLTYPE Release() noexcept override { return 1; }

    HRESULT STDMETHODCALLTYPE GetTextAtPosition(UINT32 position, const WCHAR** text, UINT32* length) noexcept override {
        *text = position < length_ ? text_ + position : nullptr;
        *length = position < length_ ? length_ - position : 0;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetTextBeforePosition(UINT32 position, const WCHAR** text,
                                                    UINT32* length) noexcept override {
        *text = position > 0 && position <= length_ ? text_ : nullptr;
        *length = position > 0 && position <= length_ ? position : 0;
        return S_OK;
    }
    DWRITE_READING_DIRECTION STDMETHODCALLTYPE GetParagraphReadingDirection() noexcept override {
        return DWRITE_READING_DIRECTION_LEFT_TO_RIGHT;
    }
    HRESULT STDMETHODCALLTYPE GetLocaleName(UINT32 position, UINT32* length, const WCHAR** locale) noexcept override {
        *length = position < length_ ? length_ - position : 0;
        *locale = locale_;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetNumberSubstitution(UINT32 position, UINT32* length,
                                                    IDWriteNumberSubstitution** substitution) noexcept override {
        *length = position < length_ ? length_ - position : 0;
        *substitution = nullptr;
        return S_OK;
    }

private:
    const wchar_t* text_;
    UINT32 length_;
    const wchar_t* locale_;
};

struct DirectWrite {
    ComPtr<IDWriteFactory2> factory;
    ComPtr<IDWriteFontFallback> fallback;
    ComPtr<IDWriteFontCollection> fonts;
};

// The shared factory, made on first use; null members when DirectWrite 2 is missing.
DirectWrite& direct_write() noexcept {
    static DirectWrite dw = [] {
        DirectWrite d;
        if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory2),
                                       reinterpret_cast<IUnknown**>(d.factory.GetAddressOf()))))
            return DirectWrite{};
        if (FAILED(d.factory->GetSystemFontFallback(&d.fallback)) ||
            FAILED(d.factory->GetSystemFontCollection(&d.fonts, FALSE)))
            return DirectWrite{};
        return d;
    }();
    return dw;
}

// The font's family name in English (or its first name), as UTF-8.
std::string family_name(IDWriteFont* font) {
    ComPtr<IDWriteFontFamily> family;
    ComPtr<IDWriteLocalizedStrings> names;
    if (FAILED(font->GetFontFamily(&family)) || FAILED(family->GetFamilyNames(&names))) return {};
    UINT32 index = 0;
    BOOL exists = FALSE;
    if (FAILED(names->FindLocaleName(L"en-us", &index, &exists)) || !exists) index = 0;
    UINT32 length = 0;
    if (FAILED(names->GetStringLength(index, &length))) return {};
    std::wstring wide(length + 1, L'\0');
    if (FAILED(names->GetString(index, wide.data(), length + 1))) return {};
    wide.resize(length);
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<std::size_t>(std::max(bytes, 0)), '\0');
    if (bytes > 0) WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), utf8.data(), bytes, nullptr, nullptr);
    return utf8;
}

// DirectWrite's objects are thread-safe; one lock keeps a glyph's calls together.
std::mutex g_mutex;
thread_local const char* t_failure = "";

}  // namespace

const wchar_t* language_locale(CjkLanguage language) noexcept {
    switch (language) {
    case CjkLanguage::traditional: return L"zh-TW";
    case CjkLanguage::japanese: return L"ja-JP";
    case CjkLanguage::korean: return L"ko-KR";
    case CjkLanguage::arabic: return L"ar-SA";
    case CjkLanguage::hebrew: return L"he-IL";
    case CjkLanguage::devanagari: return L"hi-IN";
    case CjkLanguage::joined: return L"en-US";
    default: return L"zh-CN";
    }
}

FaceSource language_faces(CjkLanguage language) noexcept {
    static constexpr std::array<std::array<const wchar_t*, 4>, 6> families{{
        {L"Microsoft YaHei", L"MS Gothic", L"Malgun Gothic", L"Yu Gothic UI"},
        {L"Microsoft JhengHei", L"Microsoft YaHei", L"MS Gothic", L"Malgun Gothic"},
        {L"Yu Gothic UI", L"MS Gothic", L"Microsoft YaHei", L"Malgun Gothic"},
        {L"Malgun Gothic", L"Microsoft YaHei", L"MS Gothic", L"Yu Gothic UI"},
        // The joined scripts: the fallback of these leads to the system's face of each.
        {L"Segoe UI", L"Tahoma", L"Arial", L"Microsoft YaHei"},
        {L"Nirmala UI", L"Segoe UI", L"Mangal", L"Arial"},
    }};
    switch (language) {
    case CjkLanguage::traditional: return {families[1]};
    case CjkLanguage::japanese: return {families[2]};
    case CjkLanguage::korean: return {families[3]};
    case CjkLanguage::arabic:
    case CjkLanguage::hebrew:
    case CjkLanguage::joined: return {families[4]};
    case CjkLanguage::devanagari: return {families[5]};
    default: return {families[0]};
    }
}

const wchar_t* language_family(CjkLanguage language) noexcept { return language_faces(language).families.front(); }

std::optional<SystemGlyph> draw_system_glyph(std::uint32_t scalar, CjkLanguage language, float em, bool bold,
                                             const FaceSource& faces) noexcept {
    const auto fail = [](const char* why) -> std::optional<SystemGlyph> {
        t_failure = why;
        return std::nullopt;
    };
    t_failure = "";
    if (scalar > 0x10FFFF || (scalar >= 0xD800 && scalar <= 0xDFFF) || !(em > 0) || em > 1024)
        return fail("no size or no character");
    try {
        std::lock_guard lock(g_mutex);
        auto& dw = direct_write();
        if (!dw.factory) return fail("DirectWrite 2 is missing");
        wchar_t text[2];
        UINT32 length = 1;
        if (scalar >= 0x10000) {
            text[0] = static_cast<wchar_t>(0xD800 + ((scalar - 0x10000) >> 10));
            text[1] = static_cast<wchar_t>(0xDC00 + ((scalar - 0x10000) & 0x3FF));
            length = 2;
        } else {
            text[0] = static_cast<wchar_t>(scalar);
        }
        OneCharacter source(text, length, language_locale(language));
        ComPtr<IDWriteFont> font;
        FLOAT scale = 1;
        const auto weight = bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL;
        auto* const fallback = faces.fallback ? faces.fallback : dw.fallback.Get();
        const auto map = [&](const wchar_t* family) {
            UINT32 mapped = 0;
            if (SUCCEEDED(fallback->MapCharacters(&source, 0, length, dw.fonts.Get(), family, weight,
                                                  DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, &mapped, &font,
                                                  &scale)) &&
                font && mapped >= length)
                return true;
            font.Reset();
            return false;
        };
        const auto installed = [&](const wchar_t* family) {
            UINT32 index = 0;
            BOOL exists = FALSE;
            return SUCCEEDED(dw.fonts->FindFamilyName(family, &index, &exists)) && exists;
        };
        if (faces.families.empty()) return fail("no family to ask");
        // A missing family last: its fallback would pick a face per character, where the next family
        // draws the whole text.
        if (std::none_of(faces.families.begin(), faces.families.end(),
                         [&](auto* family) { return installed(family) && map(family); }) &&
            !map(faces.families.front()))
            return fail("no system font has it");
        ComPtr<IDWriteFontFace> face;
        if (FAILED(font->CreateFontFace(&face))) return fail("no font face");
        SystemGlyph glyph;
        glyph.face = family_name(font.Get());
        const UINT32 code = scalar;
        UINT16 index = 0;
        if (FAILED(face->GetGlyphIndices(&code, 1, &index)) || index == 0)
            return fail("the mapped font has no glyph for it");
        DWRITE_FONT_METRICS metrics{};
        face->GetMetrics(&metrics);
        DWRITE_GLYPH_METRICS glyph_metrics{};
        if (FAILED(face->GetDesignGlyphMetrics(&index, 1, &glyph_metrics, FALSE)) || !metrics.designUnitsPerEm)
            return fail("no glyph metrics");
        const float size = em * scale;
        glyph.box.advance = static_cast<float>(glyph_metrics.advanceWidth) * size / metrics.designUnitsPerEm;

        const FLOAT advance = 0;
        const DWRITE_GLYPH_OFFSET offset{};
        DWRITE_GLYPH_RUN run{};
        run.fontFace = face.Get();
        run.fontEmSize = size;
        run.glyphCount = 1;
        run.glyphIndices = &index;
        run.glyphAdvances = &advance;
        run.glyphOffsets = &offset;
        ComPtr<IDWriteGlyphRunAnalysis> analysis;
        if (FAILED(dw.factory->CreateGlyphRunAnalysis(&run, nullptr, DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,
                                                      DWRITE_MEASURING_MODE_NATURAL, DWRITE_GRID_FIT_MODE_DEFAULT,
                                                      DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE, 0, 0, &analysis)))
            return fail("no glyph run analysis");
        RECT bounds{};
        if (FAILED(analysis->GetAlphaTextureBounds(DWRITE_TEXTURE_ALIASED_1x1, &bounds))) return fail("no ink bounds");
        if (bounds.right <= bounds.left || bounds.bottom <= bounds.top) return glyph;  // no ink
        glyph.box.left = bounds.left;
        glyph.box.top = bounds.top;
        glyph.box.width = static_cast<std::uint32_t>(bounds.right - bounds.left);
        glyph.box.height = static_cast<std::uint32_t>(bounds.bottom - bounds.top);
        if (glyph.box.width > 2048 || glyph.box.height > 2048) return fail("too large");
        glyph.coverage.width = glyph.box.width;
        glyph.coverage.height = glyph.box.height;
        glyph.coverage.alpha.resize(static_cast<std::size_t>(glyph.box.width) * glyph.box.height);
        if (FAILED(analysis->CreateAlphaTexture(DWRITE_TEXTURE_ALIASED_1x1, &bounds, glyph.coverage.alpha.data(),
                                                static_cast<UINT32>(glyph.coverage.alpha.size()))))
            return fail("no alpha texture");
        return glyph;
    } catch (...) {
        return fail("an exception");
    }
}

const char* system_glyph_failure() noexcept { return t_failure; }

bool system_fonts_draw(CjkLanguage language, const FaceSource& faces) noexcept {
    const auto own = [&]() -> std::uint32_t {
        switch (language) {
        case CjkLanguage::japanese: return 0x306E;  // の
        case CjkLanguage::korean: return 0xD55C;    // 한
        case CjkLanguage::arabic: return 0x0628;      // ب
        case CjkLanguage::hebrew: return 0x05D0;      // א
        case CjkLanguage::devanagari: return 0x0915;  // क
        case CjkLanguage::joined: return 'A';
        default: return 0x7684;                     // 的
        }
    }();
    for (const std::uint32_t scalar : {std::uint32_t{'A'}, own}) {
        const auto glyph = draw_system_glyph(scalar, language, 16, false, faces);
        if (!glyph) return false;
        if (std::none_of(glyph->coverage.alpha.begin(), glyph->coverage.alpha.end(), [](auto a) { return a > 0x7F; })) {
            t_failure = "a character has no ink";
            return false;
        }
    }
    return true;
}

FaceMetrics system_face_metrics(CjkLanguage language, bool bold) noexcept {
    // Microsoft YaHei's: 2048 units, ascent 2167, descent 536.
    const FaceMetrics typical{2048, 2167, 536};
    try {
        std::lock_guard lock(g_mutex);
        auto& dw = direct_write();
        if (!dw.fonts) return typical;
        UINT32 index = 0;
        BOOL exists = FALSE;
        if (FAILED(dw.fonts->FindFamilyName(language_family(language), &index, &exists)) || !exists) return typical;
        ComPtr<IDWriteFontFamily> family;
        ComPtr<IDWriteFont> font;
        if (FAILED(dw.fonts->GetFontFamily(index, &family)) ||
            FAILED(family->GetFirstMatchingFont(bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                                                DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font)))
            return typical;
        DWRITE_FONT_METRICS metrics{};
        font->GetMetrics(&metrics);
        if (!metrics.designUnitsPerEm) return typical;
        return {metrics.designUnitsPerEm, metrics.ascent, metrics.descent};
    } catch (...) {
        return typical;
    }
}

}  // namespace unicode_patch

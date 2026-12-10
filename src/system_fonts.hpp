// Glyphs drawn from the system's fonts by DirectWrite (docs/run-time-glyphs.md, stage 1): the face
// the system's font fallback picks for a character in the translation's language, rasterized as
// EU4 Harmony 1.2.0 does (MIT): natural symmetric rendering, grayscale antialiasing, an aliased
// 1×1 alpha texture.
#pragma once

#include "glyph_cells.hpp"
#include "localisation.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>

struct IDWriteFontFallback;

namespace unicode_patch {

struct SystemGlyph {
    InkBox box;         // empty (0 × 0) for a character without ink, such as a space
    Coverage coverage;  // box.width × box.height
    std::string face;   // the family DirectWrite picked, for the log
};

// The language's locale and base family: zh-CN Microsoft YaHei, zh-TW Microsoft JhengHei, ja-JP Yu
// Gothic UI, ko-KR Malgun Gothic.
const wchar_t* language_locale(CjkLanguage language) noexcept;
const wchar_t* language_family(CjkLanguage language) noexcept;

// The families asked for a character in turn, each as the base family of the system's font fallback,
// or of a test's. The language's own comes first. The others matter where it is missing: Wine's
// fallback has no family for general punctuation, symbols and more, and Proton comes without
// Microsoft JhengHei and Yu Gothic UI, but with these.
struct FaceSource {
    std::span<const wchar_t* const> families;
    IDWriteFontFallback* fallback = nullptr;
};
FaceSource language_faces(CjkLanguage language) noexcept;

// `scalar` at `em` pixels in the face the fallback maps it to from the first family that leads to
// one, or nothing when no installed face has it. Thread-safe.
std::optional<SystemGlyph> draw_system_glyph(std::uint32_t scalar, CjkLanguage language, float em, bool bold,
                                             const FaceSource& faces) noexcept;
inline std::optional<SystemGlyph> draw_system_glyph(std::uint32_t scalar, CjkLanguage language, float em,
                                                    bool bold) noexcept {
    return draw_system_glyph(scalar, language, em, bold, language_faces(language));
}
// Whether the system's fonts draw text in the language: an A and one character of the language's
// own, each with ink. If not, system_glyph_failure() says why.
bool system_fonts_draw(CjkLanguage language, const FaceSource& faces) noexcept;
// Why the last draw_system_glyph on this thread returned nothing, for the log.
const char* system_glyph_failure() noexcept;
// The base family's vertical metrics (a typical CJK face's when it is not installed).
FaceMetrics system_face_metrics(CjkLanguage language, bool bold) noexcept;

}  // namespace unicode_patch

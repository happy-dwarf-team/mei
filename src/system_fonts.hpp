// Glyphs drawn from the system's fonts by DirectWrite (docs/run-time-glyphs.md, stage 1): the face
// the system's font fallback picks for a character in the translation's language, rasterized as
// EU4 Harmony 1.2.0 does (MIT): natural symmetric rendering, grayscale antialiasing, an aliased
// 1×1 alpha texture.
#pragma once

#include "glyph_cells.hpp"
#include "localisation.hpp"

#include <cstdint>
#include <optional>
#include <string>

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

// `scalar` at `em` pixels in the face the system's fallback maps it to from the language's base
// family, or nothing when no installed face has it. Thread-safe.
std::optional<SystemGlyph> draw_system_glyph(std::uint32_t scalar, CjkLanguage language, float em, bool bold) noexcept;
// Why the last draw_system_glyph on this thread returned nothing, for the log.
const char* system_glyph_failure() noexcept;
// The base family's vertical metrics (a typical CJK face's when it is not installed).
FaceMetrics system_face_metrics(CjkLanguage language, bool bold) noexcept;

}  // namespace unicode_patch

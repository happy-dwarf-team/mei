#include "localisation.hpp"

#include <algorithm>
#include <atomic>
#include <format>
#include <optional>

#include "native_legacy_import.hpp"
#include "native_yaml.hpp"
#include "yaml_input.hpp"

namespace unicode_patch {

namespace {

ParseYaml g_parse_yaml = nullptr;
ImportWarning g_warn = nullptr;
RegisterText g_register = nullptr;
std::atomic<std::uint64_t> g_values{0}, g_signed_files{0}, g_logged{0}, g_rejected_values{0}, g_cjk{0};

// Every value the import stores, in UTF-8: counted when it has CJK characters.
void register_counted(void* collection, const char* key, const char* value, int line, int version, bool replace) {
    if (value && has_cjk(value)) g_cjk.fetch_add(1, std::memory_order_relaxed);
    g_register(collection, key, value, line, version, replace);
}

// The original's message (plugin.cpp, legacy_import_error), logged up to kLoggedRejections times.
// The original counts every rejection in one counter; a localisation value's source is
// "localization", a token's is its file (native_legacy_import.cpp), so the values are counted here.
void rejected(std::string_view source, int line, std::string_view key, std::size_t offset, const char* error) {
    if (source == "localization") g_rejected_values.fetch_add(1, std::memory_order_relaxed);
    const auto n = g_logged.fetch_add(1, std::memory_order_relaxed);
    if (!g_warn || n > kLoggedRejections) return;
    if (n == kLoggedRejections) {
        g_warn("further rejected values are only counted");
        return;
    }
    g_warn(std::format("rejected text import: {}, line {}, key {}, byte {}: {}", source.substr(0, 300), line,
                       key.substr(0, 200), offset, error));
}

}  // namespace

void set_localisation_natives(RegisterText register_text, ParseYaml parse_yaml, ImportWarning warn) {
    g_register = register_text;
    eu4unicode::register_imported_text = register_counted;
    eu4unicode::legacy_import_diagnostic = rejected;
    g_parse_yaml = parse_yaml;
    g_warn = warn;
}

void import_localisation(const void* key, const void* value, int version, int unused, const void* context) noexcept {
    g_values.fetch_add(1, std::memory_order_relaxed);
    // noexcept itself: it reports a failure as a rejection.
    eu4unicode::import_legacy_localization(static_cast<const eu4unicode::EngineString*>(key),
                                           static_cast<const eu4unicode::EngineString*>(value), version, unused,
                                           static_cast<const eu4unicode::NativeLocalizationContext*>(context));
}

// native_yaml.cpp's parse_utf8_yaml, except that a failure to build the signed
// copy leaves the file to the game as it is instead of unwinding into it.
void parse_localisation_file(void* file, const void* input, const char* name, void* language, void* key,
                             void* context) noexcept {
    const auto* bytes = static_cast<const eu4unicode::NativeYamlBytes*>(input);
    std::optional<std::string> signed_copy;
    try {
        if (bytes->begin)
            signed_copy = eu4unicode::yaml_parse_buffer({bytes->begin, static_cast<std::size_t>(bytes->end - bytes->begin)});
    } catch (...) {
        signed_copy.reset();
    }
    if (!signed_copy) return g_parse_yaml(file, input, name, language, key, context);
    g_signed_files.fetch_add(1, std::memory_order_relaxed);
    const char* begin = signed_copy->data();
    const eu4unicode::NativeYamlBytes buffer{begin, begin + signed_copy->size(), begin + signed_copy->size()};
    g_parse_yaml(file, &buffer, name, language, key, context);
}

LocalisationCounts localisation_counts() noexcept {
    const auto legacy = eu4unicode::legacy_import_counts();
    return {g_values.load(std::memory_order_relaxed), legacy.localization,
            g_rejected_values.load(std::memory_order_relaxed), g_signed_files.load(std::memory_order_relaxed),
            g_cjk.load(std::memory_order_relaxed)};
}

bool has_cjk(std::string_view utf8) noexcept {
    for (std::size_t i = 0; i < utf8.size();) {
        const auto lead = static_cast<unsigned char>(utf8[i]);
        std::size_t length = lead < 0x80 ? 1 : lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
        if (length == 1 || i + length > utf8.size()) {
            ++i;
            continue;
        }
        char32_t code = lead & (0x7F >> length);
        for (std::size_t k = 1; k < length; ++k) code = (code << 6) | (static_cast<unsigned char>(utf8[i + k]) & 0x3F);
        if ((code >= 0x1100 && code <= 0x11FF) ||  // Hangul jamo
            (code >= 0x2E80 && code <= 0x9FFF) ||  // CJK radicals, symbols and punctuation, kana, bopomofo, Han
            (code >= 0xA960 && code <= 0xA97F) ||  // Hangul jamo extended A
            (code >= 0xAC00 && code <= 0xD7FF) ||  // Hangul syllables, jamo extended B
            (code >= 0xF900 && code <= 0xFAFF) ||  // CJK compatibility ideographs
            (code >= 0xFF00 && code <= 0xFFEF) ||  // half-width and full-width forms
            (code >= 0x20000 && code <= 0x3FFFF))  // Han extensions B and later
            return true;
        i += length;
    }
    return false;
}

bool cjk_translation() noexcept { return g_cjk.load(std::memory_order_relaxed) >= kCjkTranslationValues; }

std::string localisation_summary() {
    const auto c = localisation_counts();
    return std::format("localisation import: {} values kept in UTF-8, {} of them decoded from EU4DLL escapes, {} with "
                       "Chinese, Japanese or Korean, {} rejected; {} files without a UTF-8 signature",
                       c.values - std::min(c.values, c.rejected), c.escaped, c.cjk, c.rejected, c.signed_files);
}

bool token_has_legacy_escape(const char* text, std::size_t capacity) noexcept {
    for (const char* end = text + capacity; text != end && *text; ++text) {
        if (static_cast<unsigned char>(*text - 0x10) < 4) return true;
    }
    return false;
}

LexerCounts lexer_counts() noexcept {
    const auto legacy = eu4unicode::legacy_import_counts();
    const auto values = g_rejected_values.load(std::memory_order_relaxed);
    return {legacy.script, legacy.binary, legacy.rejected - std::min(legacy.rejected, values)};
}

std::string lexer_summary() {
    const auto c = lexer_counts();
    return std::format("script lexer: {} script tokens and {} save tokens decoded from EU4DLL escapes, {} tokens "
                       "rejected",
                       c.script, c.binary, c.rejected);
}

}  // namespace unicode_patch

#include "localisation.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <format>
#include <optional>
#include <utility>

#include "legacy_text.hpp"
#include "native_legacy_import.hpp"
#include "native_yaml.hpp"
#include "yaml_input.hpp"

namespace unicode_patch {

namespace {

ParseYaml g_parse_yaml = nullptr;
ImportWarning g_warn = nullptr;
RegisterText g_register = nullptr;
std::atomic<std::uint64_t> g_values{0}, g_signed_files{0}, g_logged{0}, g_rejected_values{0}, g_cjk{0};
std::atomic<std::uint64_t> g_arabic{0}, g_hebrew{0}, g_devanagari{0}, g_joined{0};
std::atomic<std::uint64_t> g_kana{0}, g_hangul{0}, g_simplified{0}, g_traditional{0};

// Every value the import stores, in UTF-8: counted when it has CJK characters.
void register_counted(void* collection, const char* key, const char* value, int line, int version, bool replace) {
    if (value && has_cjk(value)) {
        g_cjk.fetch_add(1, std::memory_order_relaxed);
        LanguageCounts counts;
        count_language(value, counts);
        if (counts.kana) g_kana.fetch_add(1, std::memory_order_relaxed);
        if (counts.hangul) g_hangul.fetch_add(1, std::memory_order_relaxed);
        if (counts.simplified) g_simplified.fetch_add(1, std::memory_order_relaxed);
        if (counts.traditional) g_traditional.fetch_add(1, std::memory_order_relaxed);
    }
    if (value && has_joined(value)) {
        g_joined.fetch_add(1, std::memory_order_relaxed);
        LanguageCounts counts;
        count_language(value, counts);
        if (counts.arabic) g_arabic.fetch_add(1, std::memory_order_relaxed);
        if (counts.hebrew) g_hebrew.fetch_add(1, std::memory_order_relaxed);
        if (counts.devanagari) g_devanagari.fetch_add(1, std::memory_order_relaxed);
    }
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
    if (source != "localization") {
        g_warn(std::format("damaged EU4DLL text kept as it is: {}, line {}, byte {} of a {}: {}", source.substr(0, 300),
                           line, offset, key.substr(0, 200), error));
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
            g_cjk.load(std::memory_order_relaxed), g_joined.load(std::memory_order_relaxed)};
}

namespace {

// Hebrew, Arabic, the scripts of India, Thai, Lao, Tibetan and Burmese; Khmer, Mongolian and their
// neighbours; the presentation forms.
constexpr bool joined_script(char32_t code) noexcept {
    return (code >= 0x0590 && code <= 0x109F) || (code >= 0x1780 && code <= 0x1AFF) ||
           (code >= 0x1B00 && code <= 0x1C7F) || (code >= 0xFB1D && code <= 0xFDFF) ||
           (code >= 0xFE70 && code <= 0xFEFE);
}

}  // namespace

bool has_joined(std::string_view utf8) noexcept {
    for (std::size_t i = 0; i + 1 < utf8.size(); ++i) {
        const auto lead = static_cast<unsigned char>(utf8[i]);
        const auto next = static_cast<unsigned char>(utf8[i + 1]) & 0x3F;
        if (lead >= 0xD6 && lead <= 0xDF && joined_script((lead & 0x1Fu) << 6 | next)) return true;
        if ((lead == 0xE0 || lead == 0xE1 || lead == 0xEF) && i + 2 < utf8.size() &&
            joined_script((lead & 0x0Fu) << 12 | next << 6 | (static_cast<unsigned char>(utf8[i + 2]) & 0x3Fu)))
            return true;
    }
    return false;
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

namespace {

// Characters only one of the two Chinese scripts writes, in pairs (Simplified, Traditional);
// Japanese writes some of the simplified ones too, but its values have kana.
constexpr std::pair<char32_t, char32_t> kScriptPairs[] = {
    {U'们', U'們'}, {U'这', U'這'}, {U'国', U'國'}, {U'说', U'說'}, {U'时', U'時'}, {U'会', U'會'},
    {U'个', U'個'}, {U'为', U'為'}, {U'对', U'對'}, {U'发', U'發'}, {U'经', U'經'}, {U'过', U'過'},
    {U'东', U'東'}, {U'动', U'動'}, {U'学', U'學'}, {U'长', U'長'}, {U'门', U'門'}, {U'问', U'問'},
    {U'间', U'間'}, {U'军', U'軍'}, {U'战', U'戰'}, {U'领', U'領'}, {U'万', U'萬'}, {U'头', U'頭'},
    {U'实', U'實'}, {U'现', U'現'}, {U'进', U'進'}, {U'还', U'還'}, {U'贸', U'貿'}, {U'权', U'權'},
};

}  // namespace

void count_language(std::string_view utf8, LanguageCounts& counts) noexcept {
    bool kana = false, hangul = false, simplified = false, traditional = false;
    bool arabic = false, hebrew = false, devanagari = false, joined = false;
    for (std::size_t i = 0; i < utf8.size();) {
        const auto lead = static_cast<unsigned char>(utf8[i]);
        std::size_t length = lead < 0x80 ? 1 : lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
        if (length == 1 || i + length > utf8.size()) {
            ++i;
            continue;
        }
        char32_t code = lead & (0x7F >> length);
        for (std::size_t k = 1; k < length; ++k) code = (code << 6) | (static_cast<unsigned char>(utf8[i + k]) & 0x3F);
        i += length;
        if ((code >= 0x3041 && code <= 0x30FF && code != 0x30FB) || (code >= 0x31F0 && code <= 0x31FF))
            kana = true;  // hiragana, katakana (not the middle dot Chinese uses too)
        else if ((code >= 0xAC00 && code <= 0xD7A3) || (code >= 0x1100 && code <= 0x11FF) ||
                 (code >= 0x3130 && code <= 0x318F))
            hangul = true;
        else if (joined_script(code)) {
            joined = true;
            if ((code >= 0x0600 && code <= 0x06FF) || (code >= 0x0750 && code <= 0x077F) || code >= 0xFB50)
                arabic = true;
            else if ((code >= 0x0590 && code <= 0x05FF) || (code >= 0xFB1D && code <= 0xFB4F))
                hebrew = true;
            else if (code >= 0x0900 && code <= 0x097F)
                devanagari = true;
        } else if (code >= 0x4E00 && code <= 0x9FFF)
            for (const auto& [s, t] : kScriptPairs) {
                if (code == s) simplified = true;
                if (code == t) traditional = true;
            }
    }
    counts.kana += kana;
    counts.hangul += hangul;
    counts.simplified += simplified;
    counts.traditional += traditional;
    counts.arabic += arabic;
    counts.hebrew += hebrew;
    counts.devanagari += devanagari;
    counts.joined += joined;
}

CjkLanguage pick_language(const LanguageCounts& counts, std::uint64_t cjk_values) noexcept {
    if (counts.joined > cjk_values) {
        if (counts.arabic * 2 > counts.joined) return CjkLanguage::arabic;
        if (counts.hebrew * 2 > counts.joined) return CjkLanguage::hebrew;
        if (counts.devanagari * 2 > counts.joined) return CjkLanguage::devanagari;
        return CjkLanguage::joined;
    }
    if (cjk_values && counts.hangul * 4 >= cjk_values) return CjkLanguage::korean;
    if (cjk_values && counts.kana * 4 >= cjk_values) return CjkLanguage::japanese;
    if (counts.traditional > counts.simplified) return CjkLanguage::traditional;
    return CjkLanguage::simplified;
}

CjkLanguage translation_language() noexcept {
    const LanguageCounts counts{g_kana.load(std::memory_order_relaxed), g_hangul.load(std::memory_order_relaxed),
                                g_simplified.load(std::memory_order_relaxed),
                                g_traditional.load(std::memory_order_relaxed),
                                g_arabic.load(std::memory_order_relaxed),
                                g_hebrew.load(std::memory_order_relaxed),
                                g_devanagari.load(std::memory_order_relaxed),
                                g_joined.load(std::memory_order_relaxed)};
    return pick_language(counts, g_cjk.load(std::memory_order_relaxed));
}

const char* language_name(CjkLanguage language) noexcept {
    switch (language) {
    case CjkLanguage::traditional: return "Traditional Chinese";
    case CjkLanguage::japanese: return "Japanese";
    case CjkLanguage::korean: return "Korean";
    case CjkLanguage::arabic: return "Arabic";
    case CjkLanguage::hebrew: return "Hebrew";
    case CjkLanguage::devanagari: return "Devanagari";
    case CjkLanguage::joined: return "a joined script";
    default: return "Simplified Chinese";
    }
}

bool cjk_translation() noexcept { return g_cjk.load(std::memory_order_relaxed) >= kCjkTranslationValues; }

bool drawn_translation() noexcept {
    return cjk_translation() || g_joined.load(std::memory_order_relaxed) >= kCjkTranslationValues;
}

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

std::string decode_readable_escapes(std::string_view text) {
    constexpr std::size_t kEscape = 3;  // the marker and a UTF-16 unit's two bytes
    std::string result;
    result.reserve(text.size());
    while (!text.empty()) {
        std::size_t taken = 1;
        if (static_cast<unsigned char>(text[0] - 0x10) < 4) {
            // One escape, or the two of a surrogate pair.
            for (const std::size_t size : {kEscape, 2 * kEscape}) {
                if (text.size() < size) break;
                // The whole escape is skipped when it makes no character: its bytes are no markers.
                taken = kEscape;
                const auto decoded =
                    eu4unicode::decode_legacy_text(text.substr(0, size), eu4unicode::LegacyPayload::raw_bytes);
                if (decoded.error == eu4unicode::LegacyError::none) {
                    result += decoded.text;
                    text.remove_prefix(size);
                    taken = 0;
                    break;
                }
                if (decoded.error != eu4unicode::LegacyError::unpaired_surrogate) break;
            }
        }
        result.append(text.substr(0, taken));
        text.remove_prefix(taken);
    }
    return result;
}

std::optional<std::string> decode_utf8_escapes(std::string_view text) {
    auto decoded = eu4unicode::decode_legacy_text(text, eu4unicode::LegacyPayload::cp1252_in_utf8);
    if (decoded.error != eu4unicode::LegacyError::none) return std::nullopt;
    return std::move(decoded.text);
}

namespace {

// More than the game nests; the oldest gives way.
thread_local std::array<const void*, 16> t_signed_lexers{};
thread_local std::size_t t_next_lexer = 0;
std::atomic<std::uint64_t> g_utf8_tokens{0};

}  // namespace

void set_signed_lexer(const void* lexer, bool has_signature) noexcept {
    // A lexer of an earlier file can have been at the same address.
    std::replace(t_signed_lexers.begin(), t_signed_lexers.end(), lexer, static_cast<const void*>(nullptr));
    if (has_signature) t_signed_lexers[t_next_lexer++ % t_signed_lexers.size()] = lexer;
}

bool signed_lexer(const void* lexer) noexcept {
    return lexer && std::find(t_signed_lexers.begin(), t_signed_lexers.end(), lexer) != t_signed_lexers.end();
}

void count_utf8_token() noexcept { g_utf8_tokens.fetch_add(1, std::memory_order_relaxed); }

LexerCounts lexer_counts() noexcept {
    const auto legacy = eu4unicode::legacy_import_counts();
    const auto values = g_rejected_values.load(std::memory_order_relaxed);
    return {legacy.script + g_utf8_tokens.load(std::memory_order_relaxed), legacy.binary, legacy.rejected - std::min(legacy.rejected, values)};
}

std::string lexer_summary() {
    const auto c = lexer_counts();
    return std::format("script lexer: {} script tokens and {} save tokens decoded from EU4DLL escapes, {} tokens "
                       "with a damaged escape left as it is",
                       c.script, c.binary, c.damaged);
}

}  // namespace unicode_patch

// The original's localisation import on Anvil's hooks. The game reads its
// localisation files as UTF-8 and converts every value to Windows-1252 before
// it stores it (0x16FD650 through 0x17059E0; a character without a Windows-1252
// form becomes '?'). The original replaces that function: valid UTF-8 is stored
// as it is, EU4DLL escapes of old translation packs are decoded to UTF-8 and
// anything else is rejected (native_legacy_import.cpp). It also gives a
// localisation file without a UTF-8 signature the one the game's parser needs
// (native_yaml.cpp).
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace unicode_patch {

// The game's functions, with the signatures symbols.toml declares.
using RegisterText = void (*)(void* collection, const char* key, const char* value, int line, int version,
                              bool replace);
using ParseYaml = void (*)(void* file, const void* input, const char* name, void* language, void* key, void* context);
// Gets one line about a rejected value.
using ImportWarning = void (*)(const std::string& message);

// Before the hooks are made.
void set_localisation_natives(RegisterText register_text, ParseYaml parse_yaml, ImportWarning warn);

// The detours of import_legacy_localization and parse_utf8_yaml.
void import_localisation(const void* key, const void* value, int version, int unused, const void* context) noexcept;
void parse_localisation_file(void* file, const void* input, const char* name, void* language, void* key,
                             void* context) noexcept;

// Rejections are logged up to this many; later ones are only counted.
inline constexpr std::uint64_t kLoggedRejections = 20;

struct LocalisationCounts {
    std::uint64_t values;     // values the game handed to the import
    std::uint64_t escaped;    // of them, with EU4DLL escapes, decoded
    std::uint64_t rejected;   // of them, not stored (invalid UTF-8 or a bad escape)
    std::uint64_t signed_files;  // files without a UTF-8 signature that got one
    std::uint64_t cjk;        // values stored with Chinese, Japanese or Korean characters
    std::uint64_t joined;     // values stored with letters of a joined script (has_joined)
};
LocalisationCounts localisation_counts() noexcept;
std::string localisation_summary();

// Whether UTF-8 text has a Chinese, Japanese or Korean character: Han (with the CJK
// symbols, punctuation and full-width forms), kana, bopomofo or Hangul. Greek, Cyrillic
// and the Latin letters the game's own fonts draw are not.
bool has_cjk(std::string_view utf8) noexcept;

// Whether UTF-8 text has a letter of a script that is written from the right or joins its letters:
// Hebrew, Arabic and their neighbours, and the scripts of India and South-East Asia. The game's fonts
// have no glyphs for them, and Mei shapes their text (shaping.hpp).
bool has_joined(std::string_view utf8) noexcept;

// From this many values with such characters the localisation is a Chinese, Japanese or
// Korean translation (a translation mod has hundreds of thousands, the game itself none),
// and Mei's fonts take the place of the game's (fonts.cpp). Fewer, from a mod's stray
// line, keep the game's fonts.
inline constexpr std::uint64_t kCjkTranslationValues = 100;
bool cjk_translation() noexcept;
// As many values in Chinese, Japanese, Korean or a joined script: Mei's fonts draw the game's text.
bool drawn_translation() noexcept;

// The language of a CJK translation, for the shapes of the glyphs Mei draws from system fonts
// (docs/run-time-glyphs.md, stage 1). Each value with CJK characters counts once for each of: kana
// (Japanese), Hangul (Korean), a character only Simplified Chinese writes (们, 这, 国 …) and one
// only Traditional Chinese writes (們, 這, 國 …).
// `joined` is any other translation in a joined script than Arabic's (Persian, Urdu), Hebrew's and
// Devanagari's (Hindi, Nepali).
enum class CjkLanguage { simplified, traditional, japanese, korean, arabic, hebrew, devanagari, joined };
struct LanguageCounts {
    std::uint64_t kana = 0, hangul = 0, simplified = 0, traditional = 0;
    std::uint64_t arabic = 0, hebrew = 0, devanagari = 0, joined = 0;  // `joined`: of any joined script
};
void count_language(std::string_view utf8, LanguageCounts& counts) noexcept;
// A joined script when more values have one than have CJK characters: Arabic, Hebrew or Devanagari
// when most of them have its letters. Else Korean when a quarter of the CJK values have Hangul, Japanese when a quarter have kana,
// Traditional Chinese when more values have its own characters than Simplified's, else Simplified.
CjkLanguage pick_language(const LanguageCounts& counts, std::uint64_t cjk_values) noexcept;
// The import's language so far.
CjkLanguage translation_language() noexcept;
const char* language_name(CjkLanguage language) noexcept;

// The lexer's token buffer holds an EU4DLL escape marker. The game reads millions
// of tokens and almost none has one, so this comes before the original's import.
bool token_has_legacy_escape(const char* text, std::size_t capacity) noexcept;

// A token's text with each EU4DLL escape it can read decoded to UTF-8, and any other byte as it
// is: an escape cut short or one that makes no character stays. For a token the original's import
// rejects as a whole.
std::string decode_readable_escapes(std::string_view text);

// A token's escapes as a file saved in UTF-8 as a whole holds them: each byte of an escape is the
// Windows-1252 character it stood for, so a byte of 0x80 and above takes two or three bytes. Empty
// when the token is not written so. In a file in Windows-1252 the same bytes can be whole escapes
// of other characters (0x10 C2 AC 4E is 京 here and 곂N there), so only the file can tell.
std::optional<std::string> decode_utf8_escapes(std::string_view text);

// The script files open on this thread that start with a UTF-8 signature, by their lexer.
void set_signed_lexer(const void* lexer, bool has_signature) noexcept;
bool signed_lexer(const void* lexer) noexcept;
// A script token was decoded by decode_utf8_escapes.
void count_utf8_token() noexcept;

struct LexerCounts {
    std::uint64_t script;    // script tokens decoded from EU4DLL escapes
    std::uint64_t binary;    // binary save tokens decoded from them
    std::uint64_t damaged;   // tokens with a damaged escape, left as it is
};
LexerCounts lexer_counts() noexcept;
std::string lexer_summary();

}  // namespace unicode_patch

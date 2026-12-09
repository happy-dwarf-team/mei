#include "short_names.hpp"

#include <cstddef>
#include <cstdint>

#include "game_text.hpp"

namespace unicode_patch {

namespace {

enum class Kind { visible, colour, reset };

struct Token {
    std::size_t size;
    std::size_t columns;
    Kind kind;
};

// Han, kana, Hangul and the other CJK blocks, and the full-width forms: about two
// columns of a Latin letter.
bool wide(std::uint32_t c) {
    return (c >= 0x2E80 && c <= 0x9FFF) || (c >= 0xAC00 && c <= 0xD7AF) || (c >= 0xF900 && c <= 0xFAFF) ||
           (c >= 0x20000 && c <= 0x3FFFF) || (c >= 0xFF01 && c <= 0xFF60) || (c >= 0xFFE0 && c <= 0xFFE6);
}

// The characters of an icon's name, as the game reads one.
bool icon_name(std::uint32_t c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == '|';
}

// What a cut keeps or drops whole: a character, a colour code (§ and the character
// after it, in UTF-8 or as single bytes) or an icon (£, its name and the character
// that ends it). Size 0 at the end of the text.
Token next_token(std::string_view text) {
    const auto c = game_char(text);
    if (c.size == 0) return {0, 0, Kind::visible};
    if (c.scalar == 0xA7) {
        const auto after = game_char(text.substr(c.size));
        const bool reset = after.size == 1 && text[c.size] == '!';
        return {c.size + after.size, 0, reset ? Kind::reset : Kind::colour};
    }
    if (c.scalar == 0xA3) {
        std::size_t at = c.size;
        while (at < text.size()) {
            const auto inner = game_char(text.substr(at));
            if (!icon_name(inner.scalar)) break;
            at += inner.size;
        }
        at += game_char(text.substr(at)).size;
        return {at, 2, Kind::visible};
    }
    return {c.size, wide(c.scalar) ? std::size_t{2} : std::size_t{1}, Kind::visible};
}

std::optional<std::string> ellipsize(std::string_view text, std::size_t max_columns) {
    std::size_t total = 0;
    for (std::size_t at = 0; at < text.size();) {
        const auto token = next_token(text.substr(at));
        total += token.columns;
        at += token.size;
    }
    if (total <= max_columns) return std::nullopt;

    const std::size_t limit = max_columns - 3;
    std::size_t used = 0, cut = 0;
    bool open = false, cut_open = false;
    for (std::size_t at = 0; at < text.size();) {
        const auto token = next_token(text.substr(at));
        if (token.kind == Kind::colour) {
            open = true;
        } else if (token.kind == Kind::reset) {
            open = false;
        } else {
            if (used + token.columns > limit) break;
            used += token.columns;
            cut = at + token.size;
            cut_open = open;
        }
        at += token.size;
    }

    bool dropped_reset = false;
    for (std::size_t at = cut; at < text.size();) {
        const auto token = next_token(text.substr(at));
        if (token.kind == Kind::reset) {
            dropped_reset = true;
            break;
        }
        at += token.size;
    }

    std::string result(text.substr(0, cut));
    result += "...";
    // The colour the kept text is in ends where the dropped text ended it. The code is
    // UTF-8 when the kept text has one, as the localisation keeps it.
    if (cut_open && dropped_reset) result += text.substr(0, cut).find("\xC2\xA7") != std::string_view::npos ? "\xC2\xA7!" : "\xA7!";
    return result;
}

}  // namespace

std::optional<std::string> short_unit_name(std::string_view text, int max_columns) {
    if (max_columns < 3) return std::nullopt;
    return ellipsize(text, static_cast<std::size_t>(max_columns));
}

std::optional<std::string> short_idea_label(std::string_view text, int max_columns) {
    if (max_columns < 3) return std::nullopt;
    const auto colon = text.rfind(':');
    if (colon == std::string_view::npos) return std::nullopt;
    auto result = ellipsize(text.substr(0, colon), static_cast<std::size_t>(max_columns));
    if (result) result->append(text.substr(colon));
    return result;
}

}  // namespace unicode_patch

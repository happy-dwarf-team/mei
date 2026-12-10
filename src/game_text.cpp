#include "game_text.hpp"

#include <array>
#include <cstring>
#include <utility>

#include "unicode_search.hpp"
#include "unicode_services.hpp"
#include "unicode_text.hpp"

namespace unicode_patch {

namespace {

// 0x80-0x9F of Windows-1252; its five unassigned bytes stay C1 controls, as in
// the original's legacy_text.cpp.
constexpr std::array<std::uint32_t, 32> kCp1252High = {
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
    0x2039, 0x0152, 0x008D, 0x017D, 0x008F, 0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
    0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};

// A string with the game's layout that points at `text`, which must outlive it.
eu4unicode::EngineString borrowed_string(const std::string& text) {
    eu4unicode::EngineString result{};
    result.size = text.size();
    if (text.size() < 16) {
        result.capacity = 15;
        std::memcpy(result.storage.inline_bytes, text.c_str(), text.size() + 1);
    } else {
        result.capacity = text.size();
        result.storage.pointer = text.c_str();
    }
    return result;
}

std::string_view view(const eu4unicode::EngineString* text) {
    return {text->data(), static_cast<std::size_t>(text->size)};
}

}  // namespace

GameChar game_char(std::string_view text) noexcept {
    if (text.empty()) return {0, 0};
    const auto at = [&](std::size_t i) { return static_cast<unsigned char>(text[i]); };
    const unsigned char lead = at(0);
    if (lead < 0x80) return {lead, 1};
    // The UTF-8 sequence that starts here, as utf8::next accepts it: no overlong
    // form, surrogate or value above U+10FFFF.
    std::size_t length = 0;
    std::uint32_t value = 0;
    unsigned char low = 0x80, high = 0xBF;
    if (lead >= 0xC2 && lead <= 0xDF) {
        length = 2;
        value = lead & 0x1F;
    } else if (lead >= 0xE0 && lead <= 0xEF) {
        length = 3;
        value = lead & 0x0F;
        if (lead == 0xE0) low = 0xA0;
        if (lead == 0xED) high = 0x9F;
    } else if (lead >= 0xF0 && lead <= 0xF4) {
        length = 4;
        value = lead & 0x07;
        if (lead == 0xF0) low = 0x90;
        if (lead == 0xF4) high = 0x8F;
    }
    bool valid = length != 0 && text.size() >= length;
    for (std::size_t i = 1; valid && i < length; ++i) {
        const unsigned char next = at(i);
        valid = next >= (i == 1 ? low : 0x80) && next <= (i == 1 ? high : 0xBF);
        value = value << 6 | (next & 0x3F);
    }
    if (valid) return {value, length};
    return {lead < 0xA0 ? kCp1252High[lead - 0x80] : lead, 1};
}

std::string utf8_game_text(std::string_view text) {
    if (eu4unicode::valid_utf8(text)) return std::string(text);
    std::string result;
    result.reserve(text.size() * 2);
    while (!text.empty()) {
        const auto c = game_char(text);
        if (c.size > 1 || c.scalar < 0x80)
            result.append(text.substr(0, c.size));
        else
            result += eu4unicode::encode(c.scalar);
        text.remove_prefix(c.size);
    }
    return result;
}

namespace {
// The bytes game_char's character takes in UTF-8.
std::size_t utf8_size(const GameChar& c) noexcept {
    if (c.size != 1) return c.size;
    return c.scalar < 0x80 ? 1 : c.scalar < 0x800 ? 2 : 3;
}
}  // namespace

std::size_t utf8_game_offset(std::string_view text, std::size_t offset) noexcept {
    std::size_t result = 0;
    while (!text.empty()) {
        const auto c = game_char(text);
        if (offset < c.size) break;
        offset -= c.size;
        result += utf8_size(c);
        text.remove_prefix(c.size);
    }
    return result;
}

std::vector<std::size_t> game_graphemes(std::string_view text) {
    if (eu4unicode::valid_utf8(text)) return eu4unicode::grapheme_boundaries(text);
    auto result = eu4unicode::grapheme_boundaries(utf8_game_text(text));
    // Each boundary is a character's start; its offset in the game's own bytes.
    std::size_t source = 0, converted = 0;
    for (auto& boundary : result) {
        while (converted < boundary) {
            const auto c = game_char(text.substr(source));
            source += c.size;
            converted += utf8_size(c);
        }
        boundary = source;
    }
    return result;
}

std::optional<std::string> utf8_save_path(std::string_view path) {
    if (!path.starts_with("save games/")) return std::nullopt;
    if (eu4unicode::valid_utf8(path)) return std::string(path);
    for (auto rest = path; !rest.empty();) {
        const auto c = game_char(rest);
        if (c.size > 1) return utf8_game_text(path);
        rest.remove_prefix(c.size);
    }
    return std::nullopt;
}

std::uint64_t find_game_name(std::uintptr_t caller, const char* name, std::uint64_t length, std::uint64_t start,
                             const char* query, std::uint64_t query_length, eu4unicode::NativeFindText original) {
    if (!search_find_caller(caller)) return original(name, length, start, query, query_length);
    if (start > length) return UINT64_MAX;
    // `start` counts the game's bytes, so the name is cut before it is converted.
    const auto n = utf8_game_text(std::string_view(name + start, static_cast<std::size_t>(length - start)));
    const auto q = utf8_game_text(std::string_view(query, static_cast<std::size_t>(query_length)));
    // What the original's find_display_name does for its own callers, for all five.
    return eu4unicode::display_search_contains(n, q) ? 0 : UINT64_MAX;
}

bool search_find_caller(std::uintptr_t caller) noexcept {
    return eu4unicode::display_find_caller(caller) || caller == kLedgerFindReturn || caller == kMessageFindReturn;
}

std::int64_t province_game_distance(std::uintptr_t caller, const eu4unicode::EngineString* name,
                                    const eu4unicode::EngineString* query,
                                    eu4unicode::NativeSearchDistance original) {
    if (!eu4unicode::province_distance_caller(caller)) return original(name, query);
    const auto n = utf8_game_text(view(name));
    const auto q = utf8_game_text(view(query));
    if (n == view(name) && q == view(query)) return eu4unicode::province_search_distance(caller, name, query, original);
    const auto converted_name = borrowed_string(n);
    const auto converted_query = borrowed_string(q);
    return eu4unicode::province_search_distance(caller, &converted_name, &converted_query, original);
}

namespace {
// Written once while the plugin loads, before any of its hooks are enabled.
std::array<std::pair<std::uintptr_t, std::uintptr_t>, 16> g_callers{};
std::size_t g_caller_count = 0;
}  // namespace

void record_caller(std::uintptr_t rva, std::uintptr_t steam_rva) noexcept {
    if (rva != steam_rva && g_caller_count < g_callers.size()) g_callers[g_caller_count++] = {rva, steam_rva};
}

std::uintptr_t steam_caller(std::uintptr_t rva) noexcept {
    for (std::size_t i = 0; i < g_caller_count; ++i) {
        if (g_callers[i].first == rva) return g_callers[i].second;
    }
    return rva;
}

}  // namespace unicode_patch

#include "achievements.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <numeric>

namespace unicode_patch {

namespace {

// The next code point of UTF-8 text at i, or U+FFFD for a byte that starts none (it
// advances one byte then).
char32_t next_code_point(std::string_view text, std::size_t& i) noexcept {
    const auto lead = static_cast<unsigned char>(text[i]);
    const std::size_t length = lead < 0x80 ? 1 : (lead >> 5) == 0x6 ? 2 : (lead >> 4) == 0xE ? 3 : (lead >> 3) == 0x1E ? 4 : 0;
    if (length == 0 || i + length > text.size()) {
        ++i;
        return 0xFFFD;
    }
    char32_t cp = length == 1 ? lead : lead & (0x7F >> length);
    for (std::size_t k = 1; k < length; ++k) {
        const auto next = static_cast<unsigned char>(text[i + k]);
        if ((next & 0xC0) != 0x80) {
            ++i;
            return 0xFFFD;
        }
        cp = (cp << 6) | (next & 0x3F);
    }
    i += length;
    return cp;
}

bool han(char32_t c) noexcept {
    return (c >= 0x3400 && c <= 0x4DBF) || (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0xF900 && c <= 0xFAFF) ||
           (c >= 0x20000 && c <= 0x3FFFF);
}

bool kana_or_hangul(char32_t c) noexcept {
    return (c >= 0x3040 && c <= 0x30FF) || (c >= 0x31F0 && c <= 0x31FF) || (c >= 0xFF66 && c <= 0xFF9F) ||
           (c >= 0x1100 && c <= 0x11FF) || (c >= 0x3130 && c <= 0x318F) || (c >= 0xAC00 && c <= 0xD7AF);
}

}  // namespace

bool localised_text(std::string_view text, std::string_view suffix) noexcept {
    if (text.empty()) return false;
    if (!text.ends_with(suffix)) return true;
    return std::any_of(text.begin(), text.end(), [](char c) {
        const auto byte = static_cast<unsigned char>(c);
        return byte >= 0x80 || byte <= 0x20;
    });
}

std::string plain_name(std::string_view text) {
    std::string plain;
    plain.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        // § in UTF-8 and the colour's letter (or ! for the end) after it.
        if (text[i] == '\xC2' && i + 1 < text.size() && text[i + 1] == '\xA7') {
            i += 2;
            continue;
        }
        plain += text[i];
    }
    return plain;
}

bool chinese_names(const std::vector<std::string>& names) noexcept {
    bool any_han = false;
    for (const auto& name : names) {
        for (std::size_t i = 0; i < name.size();) {
            const char32_t c = next_code_point(name, i);
            if (kana_or_hangul(c)) return false;
            any_han = any_han || han(c);
        }
    }
    return any_han;
}

std::string pinyin_sort_key(std::string_view text) {
    const std::string plain = plain_name(text);
    if (plain.empty()) return {};
    const int size = static_cast<int>(std::min<std::size_t>(plain.size(), INT32_MAX));
    const int wide_size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, plain.data(), size, nullptr, 0);
    if (wide_size <= 0) return plain;
    std::wstring wide(static_cast<std::size_t>(wide_size), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, plain.data(), size, wide.data(), wide_size);
    // With LCMAP_SORTKEY the destination holds bytes and its size is a byte count: a wide buffer of
    // at least that many bytes takes them, and the key is copied out of it byte by byte.
    const int needed = LCMapStringEx(L"zh-CN", LCMAP_SORTKEY, wide.data(), wide_size, nullptr, 0, nullptr, nullptr, 0);
    if (needed <= 0) return plain;
    std::wstring buffer((static_cast<std::size_t>(needed) + 1) / 2, L'\0');
    const int written = LCMapStringEx(L"zh-CN", LCMAP_SORTKEY, wide.data(), wide_size, buffer.data(), needed,
                                      nullptr, nullptr, 0);
    if (written <= 0 || written > needed) return plain;
    std::string key(static_cast<std::size_t>(written), '\0');
    std::memcpy(key.data(), buffer.data(), key.size());
    // The key ends with a zero byte, which only shorter keys would compare by.
    if (!key.empty() && key.back() == '\0') key.pop_back();
    return key;
}

std::vector<std::size_t> pinyin_order(const std::vector<std::string>& names) {
    std::vector<std::string> keys;
    keys.reserve(names.size());
    for (const auto& name : names) keys.push_back(pinyin_sort_key(name));
    std::vector<std::size_t> order(names.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        if (keys[a] != keys[b]) return keys[a] < keys[b];
        return names[a] < names[b];
    });
    return order;
}

}  // namespace unicode_patch

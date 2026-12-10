// The game's own text as the original's search code expects it. The original
// converts the game's localisation to UTF-8 when it loads (its localisation
// import), so its search code rejects any other text: a name that is not valid
// UTF-8 throws. Mei carries that import (utf8_localization), but text it does not
// reach can still be Windows-1252 (Östergötland is "\xD6sterg\xF6tland"): such text
// is converted here before it reaches the original's code.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "native_search.hpp"

namespace unicode_patch {

// One character of the game's text: a valid UTF-8 sequence, or else one byte, the
// Windows-1252 character it stands for (0x81, 0x8D, 0x8F, 0x90 and 0x9D, which
// Windows-1252 leaves out, as their C1 controls). The game's text mixes both: a
// UTF-8 name from the localisation next to a Windows-1252 one from a save, or a
// save of another patch that keeps European characters as single bytes and the rest
// in UTF-8 (匈雅提·亚诺什 with a single-byte ·). Only Windows-1252 bytes that happen
// to form a UTF-8 sequence (Ã© reads as é) are misread, which real text hardly has.
// `size` is 0 for no text.
struct GameChar {
    std::uint32_t scalar;
    std::size_t size;
};
GameChar game_char(std::string_view text) noexcept;

// The game's text in UTF-8, character by character as game_char reads it: UTF-8
// sequences as they are, any other byte decoded as Windows-1252, the game's own
// encoding without the original's localisation import.
std::string utf8_game_text(std::string_view text);

// Where the character that holds byte `offset` of `text` starts in utf8_game_text(text); the
// end for an offset past it.
std::size_t utf8_game_offset(std::string_view text, std::size_t offset) noexcept;

// The byte offsets in `text` between which its graphemes lie, from 0 to its size: the original's
// grapheme_boundaries for text that can mix encodings.
std::vector<std::size_t> game_graphemes(std::string_view text);

// A save's path in UTF-8 when its name has a UTF-8 character, also next to Windows-1252 ones.
// None for a name without one, which the game turns into Latin letters, and for other paths.
std::optional<std::string> utf8_save_path(std::string_view path);

// Where the two substring searches Mei takes over beyond the original's return
// on Steam, as EU4 Harmony 1.2.0 does: the ledger's country filter (0x11989BA)
// tests the result's sign, and the message settings search (0x825AA2), which the
// game calls once per word of the query, tests it against -1. Both search from
// the start and use only found or not found.
inline constexpr std::uintptr_t kLedgerFindReturn = 0x11989BF;
inline constexpr std::uintptr_t kMessageFindReturn = 0x825AA7;

// The callers of find_country_name whose names find_game_name matches: the
// original's three (display_find_caller) and the two above.
bool search_find_caller(std::uintptr_t caller) noexcept;

// The original's matching (display_search_contains for search_find_caller's
// callers, province_search_distance) on the game's text converted by
// utf8_game_text: 0 for a match, UINT64_MAX for none, as the original's
// find_display_name. Other callers get `original` with the game's strings
// untouched, as in the original.
std::uint64_t find_game_name(std::uintptr_t caller, const char* name, std::uint64_t length, std::uint64_t start,
                             const char* query, std::uint64_t query_length, eu4unicode::NativeFindText original);
std::int64_t province_game_distance(std::uintptr_t caller, const eu4unicode::EngineString* name,
                                    const eu4unicode::EngineString* query,
                                    eu4unicode::NativeSearchDistance original);

// The original recognises some of the game's calls by where they return in the
// Steam build (native_search.cpp, and its plugin.cpp for text input). Their call
// instructions are declared in symbols.toml for every build: record_caller maps
// where one returns in the running build to where it returns on Steam, and
// steam_caller gives that address for a return address of the running build
// (unchanged for any other caller, and on Steam).
void record_caller(std::uintptr_t rva, std::uintptr_t steam_rva) noexcept;
std::uintptr_t steam_caller(std::uintptr_t rva) noexcept;

}  // namespace unicode_patch

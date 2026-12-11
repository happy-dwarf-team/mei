// What Mei relies on when it removes the game's own lower-casing and
// accent stripping from the search paths (the 19 search_*_call patches): the
// matching in the original's search code must still find vanilla names the way
// the game did, and the Chinese and pinyin forms of its README.
#include "game_text.hpp"
#include "unicode_search.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++g_failures;
    }
}

}  // namespace

int localisation_tests();  // localisation_tests.cpp: its failures
int text_drawing_tests();  // text_drawing_tests.cpp: its failures
int cjk_format_tests();    // cjk_format_tests.cpp: its failures
int settings_notes_tests(); // settings_notes_tests.cpp: its failures
int glyph_sets_tests();     // glyph_sets_tests.cpp: its failures
int font_files_tests();     // font_files_tests.cpp: its failures
int glyph_cells_tests();    // glyph_cells_tests.cpp: its failures
int short_names_tests();    // short_names_tests.cpp: its failures
int one_line_text_tests();  // one_line_text_tests.cpp: its failures
int achievements_tests();  // achievements_tests.cpp: its failures
int name_order_tests();    // name_order_tests.cpp: its failures
int text_pixels_tests();    // text_pixels_tests.cpp: its failures
int map_field_tests();      // map_field_tests.cpp: its failures
int ime_window_tests();     // ime_window_tests.cpp: its failures
int shaping_tests();        // shaping_tests.cpp: its failures

int main() {
    using eu4unicode::display_search_contains;
    eu4unicode::set_search_options({true, false});

    // Vanilla English: the game lower-cased both sides and stripped Latin-1 accents.
    check(display_search_contains("France", "fra"), "case-insensitive prefix");
    check(display_search_contains("France", "FRANCE"), "upper-case query");
    check(display_search_contains("Holy Roman Empire", "roman"), "substring");
    check(display_search_contains(reinterpret_cast<const char*>(u8"Österreich"), "osterreich"), "accent-insensitive");
    check(display_search_contains(reinterpret_cast<const char*>(u8"Côte d'Ivoire"), "cote"), "accent in the middle");
    check(!display_search_contains("France", "spain"), "no false match");

    // The README's example: 法兰西 by characters, full pinyin, initials and a mix.
    const std::string france = reinterpret_cast<const char*>(u8"法兰西");
    check(display_search_contains(france, france), "Chinese characters");
    check(display_search_contains(france, "falanxi"), "full pinyin");
    check(display_search_contains(france, "flx"), "initials");
    check(display_search_contains(france, reinterpret_cast<const char*>(u8"法lanxi")), "mixed input");
    check(!display_search_contains(france, "deguo"), "other pinyin does not match");

    // The game's names without the original's localisation import are Windows-1252,
    // which the original's matching rejects (it throws); the plugin converts them.
    using unicode_patch::utf8_game_text;
    const std::string ostergotland_1252 = "\xD6sterg\xF6tland";
    const std::string ostergotland = reinterpret_cast<const char*>(u8"Östergötland");
    check(utf8_game_text(ostergotland_1252) == ostergotland, "Windows-1252 to UTF-8");
    check(utf8_game_text(ostergotland) == ostergotland, "UTF-8 stays as it is");
    check(utf8_game_text("\x80\x8A\x9F") == reinterpret_cast<const char*>(u8"€ŠŸ"), "0x80-0x9F of Windows-1252");
    check(utf8_game_text("Moskva") == "Moskva", "ASCII");

    // The province finder (FUN_141141e00): a found name ranks above every distance,
    // and the distance ranks the rest; the 19 NOPs leave both strings as the game has them.
    constexpr std::uintptr_t finder_find = 0x11420e2, finder_distance = 0x1142192;
    const auto not_called_find = [](const char*, std::uint64_t, std::uint64_t, const char*, std::uint64_t) {
        return std::uint64_t{42};
    };
    const auto find = [&](const std::string& name, const std::string& query) {
        return unicode_patch::find_game_name(finder_find, name.data(), name.size(), 0, query.data(), query.size(),
                                             not_called_find);
    };
    bool threw = false;
    try {
        check(find(ostergotland_1252, "ostergotland") == 0, "finder finds a Windows-1252 name");
        check(find(ostergotland_1252, "\xF6sterg") == 0, "finder takes a Windows-1252 query");
        check(find("Moskva", "MOSKV") == 0, "finder, upper-case query");
        check(find("Mosul", "MOSKV") == UINT64_MAX, "finder, no match");
    } catch (...) {
        threw = true;
    }
    check(!threw, "finder does not throw on the game's text");
    check(unicode_patch::find_game_name(0x1234, "x", 1, 0, "y", 1, not_called_find) == 42,
          "other callers get the game's function");

    // The ledger's country filter and the message settings search (as in EU4 Harmony 1.2.0):
    // the game lower-cases both texts, searches from the start and reads only found (0) or
    // not found; the ledger tests the sign, the message settings -1, so UINT64_MAX is a miss
    // for both. The message settings call once per word of the query.
    const auto search_in = [&](std::uintptr_t caller, const std::string& name, const std::string& query) {
        return unicode_patch::find_game_name(caller, name.data(), name.size(), 0, query.data(), query.size(),
                                             not_called_find);
    };
    const std::string declare_war = reinterpret_cast<const char*>(u8"宣战");
    for (const auto caller : {unicode_patch::kLedgerFindReturn, unicode_patch::kMessageFindReturn}) {
        check(unicode_patch::search_find_caller(caller), "the ledger and message settings are search callers");
        check(search_in(caller, france, france) == 0, "ledger/messages: Chinese characters");
        check(search_in(caller, france, reinterpret_cast<const char*>(u8"兰")) == 0, "ledger/messages: one character");
        check(search_in(caller, france, "falanxi") == 0, "ledger/messages: full pinyin");
        check(search_in(caller, france, "lanxi") == 0, "ledger/messages: pinyin inside the name");
        check(search_in(caller, france, "flx") == 0, "ledger/messages: initials");
        check(search_in(caller, france, reinterpret_cast<const char*>(u8"法lanxi")) == 0, "ledger/messages: mixed input");
        check(search_in(caller, france, "falanxx") == 0, "ledger/messages: one typo in long pinyin");
        check(search_in(caller, france, "deguo") == UINT64_MAX, "ledger/messages: other pinyin");
        check(search_in(caller, declare_war, "xuanzhan") == 0, "ledger/messages: a message name");
        check(search_in(caller, ostergotland_1252, "osterg") == 0, "ledger/messages: Windows-1252 name");
        check(search_in(caller, "france", "fra") == 0, "ledger/messages: the game's lower-cased Latin name");
        check(search_in(caller, "france", "spa") == UINT64_MAX, "ledger/messages: no Latin match");
        check(search_in(caller, france, "") == 0, "ledger/messages: an empty word matches, as in the game");
    }
    // The ledger passes the whole query, spaces too; the message settings split it into words.
    check(search_in(unicode_patch::kLedgerFindReturn, france, "fa lan xi") == 0, "ledger: pinyin with spaces");
    check(search_in(unicode_patch::kMessageFindReturn, declare_war, "xuan") == 0 &&
              search_in(unicode_patch::kMessageFindReturn, declare_war, "zhan") == 0,
          "message settings: each word of 'xuan zhan'");
    check(search_in(unicode_patch::kMessageFindReturn, declare_war, "xz") == 0, "message settings: initials");
    // Fuzzy pinyin (setting fuzzy_pinyin) reaches the new boxes too: zh/z.
    eu4unicode::set_search_options({true, true});
    check(search_in(unicode_patch::kLedgerFindReturn, declare_war, "xuanzan") == 0, "ledger: fuzzy pinyin zh/z");
    eu4unicode::set_search_options({false, false});
    check(search_in(unicode_patch::kLedgerFindReturn, france, "falanxx") == UINT64_MAX,
          "ledger: no typo tolerance when it is off");
    eu4unicode::set_search_options({true, false});
    check(!unicode_patch::search_find_caller(0x11989BA) && !unicode_patch::search_find_caller(0x825AA2),
          "the call instruction itself is no caller");

    const auto engine = [](const std::string& text) {
        eu4unicode::EngineString s{};
        s.size = text.size();
        s.capacity = text.size() < 16 ? 15 : text.size();
        if (text.size() < 16)
            std::memcpy(s.storage.inline_bytes, text.c_str(), text.size() + 1);
        else
            s.storage.pointer = text.c_str();
        return s;
    };
    // The game's Levenshtein distance stands in for its own function.
    const auto levenshtein = [](const eu4unicode::EngineString* a, const eu4unicode::EngineString* b) {
        const std::string_view x(a->data(), a->size), y(b->data(), b->size);
        std::vector<std::int64_t> row(y.size() + 1);
        for (std::size_t j = 0; j <= y.size(); ++j) row[j] = static_cast<std::int64_t>(j);
        for (std::size_t i = 1; i <= x.size(); ++i) {
            std::int64_t diagonal = row[0];
            row[0] = static_cast<std::int64_t>(i);
            for (std::size_t j = 1; j <= y.size(); ++j) {
                const std::int64_t up = row[j];
                row[j] = std::min({row[j] + 1, row[j - 1] + 1, diagonal + (x[i - 1] == y[j - 1] ? 0 : 1)});
                diagonal = up;
            }
        }
        return row[y.size()];
    };
    const auto distance = [&](const std::string& name, const std::string& query) {
        const auto n = engine(name), q = engine(query);
        return unicode_patch::province_game_distance(finder_distance, &n, &q, levenshtein);
    };
    threw = false;
    try {
        check(distance(ostergotland_1252, "ostergotland") == 0, "distance, same Windows-1252 name");
        const auto latin_name = engine("ostra gotaland"), latin_query = engine("ostergotland");
        check(distance("\xD6stra G\xF6taland", "ostergotland") == levenshtein(&latin_name, &latin_query),
              "distance of a Windows-1252 name on its Latin key");
        check(distance("Mosul", "MOSKV") == 2, "distance, upper-case query");
        check(distance("Kristianopel och Blekinge l\xE4n", "ostergotland") > 2, "long Windows-1252 name");
    } catch (...) {
        threw = true;
    }
    check(!threw, "distance does not throw on the game's text");

    // Another build's return addresses map to Steam's; others stay as they are.
    unicode_patch::record_caller(0xEFAB44, 0xEFC394);
    unicode_patch::record_caller(0x1141FEB, 0x1141FEB);  // the same on Steam: not recorded
    check(unicode_patch::steam_caller(0xEFAB44) == 0xEFC394, "a GOG caller maps to its Steam address");
    check(unicode_patch::steam_caller(0x1141FEB) == 0x1141FEB, "a Steam caller stays");
    check(unicode_patch::steam_caller(0x1234) == 0x1234, "an unknown caller stays");
    // GOG 1.37.5.2 and 1.37.5.0: the ledger's call at 0x1192D0A, the message settings' at 0x824E02.
    unicode_patch::record_caller(0x1192D0F, unicode_patch::kLedgerFindReturn);
    unicode_patch::record_caller(0x824E07, unicode_patch::kMessageFindReturn);
    check(unicode_patch::search_find_caller(unicode_patch::steam_caller(0x1192D0F)), "GOG ledger caller");
    check(unicode_patch::search_find_caller(unicode_patch::steam_caller(0x824E07)), "GOG message settings caller");

    g_failures += localisation_tests();
    g_failures += text_drawing_tests();
    g_failures += cjk_format_tests();
    g_failures += name_order_tests();
    g_failures += settings_notes_tests();
    g_failures += glyph_sets_tests();
    g_failures += font_files_tests();
    g_failures += glyph_cells_tests();
    g_failures += short_names_tests();
    g_failures += one_line_text_tests();
    g_failures += achievements_tests();
    g_failures += text_pixels_tests();
    g_failures += map_field_tests();
    g_failures += ime_window_tests();
    g_failures += shaping_tests();
    std::printf("%s\n", g_failures == 0 ? "ok" : "failed");
    return g_failures == 0 ? 0 : 1;
}

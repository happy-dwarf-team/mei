// Unit names and the nation designer's idea labels cut on whole characters by width
// (short_names.hpp), and the game's mixed text read character by character
// (game_text.hpp). The cases follow EU4 Harmony's strings.rs tests, in the UTF-8 the
// localisation import keeps and in the single bytes of scripts, saves and other patches.
#include "game_text.hpp"
#include "short_names.hpp"
#include "unicode_services.hpp"

#include <cstdio>
#include <optional>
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

std::string u(const char8_t* text) { return reinterpret_cast<const char*>(text); }

bool cut(const std::optional<std::string>& result, const std::string& expected) {
    return result.has_value() && *result == expected;
}

}  // namespace

int short_names_tests() {
    using unicode_patch::game_char;
    using unicode_patch::short_idea_label;
    using unicode_patch::short_unit_name;
    using unicode_patch::utf8_game_text;

    // game_char: a valid UTF-8 sequence is one character, any other byte its Windows-1252 one.
    check(game_char("A").scalar == 'A' && game_char("A").size == 1, "ASCII");
    check(game_char(u(u8"中")).scalar == 0x4E2D && game_char(u(u8"中")).size == 3, "a UTF-8 character");
    check(game_char(u(u8"\U00020BB7")).size == 4, "a 4-byte character");
    check(game_char("\xE9t").scalar == 0xE9 && game_char("\xE9t").size == 1, "a Windows-1252 letter");
    check(game_char("\x93x").scalar == 0x201C, "a Windows-1252 quote");
    check(game_char("\xE4\xB8").scalar == 0xE4 && game_char("\xE4\xB8").size == 1, "a cut sequence is one byte");
    check(game_char("\xC0\xAF").size == 1, "an overlong form is one byte");
    check(game_char("\xED\xA0\x80").size == 1, "a surrogate is one byte");
    check(game_char("").size == 0, "no text");

    // utf8_game_text: mixed text keeps its UTF-8 and decodes only the other bytes.
    const std::string hunyadi = u(u8"匈雅提") + "\xB7" + u(u8"亚诺什");  // a single-byte middle dot
    check(utf8_game_text(hunyadi) == u(u8"匈雅提·亚诺什"), "UTF-8 with a Windows-1252 middle dot");
    check(utf8_game_text("\x93" + u(u8"大明") + "\x94") == u(u8"“大明”"), "Windows-1252 quotes around UTF-8");
    check(utf8_game_text(u(u8"Östra ") + "G\xF6taland") == u(u8"Östra Götaland"), "a UTF-8 and a Windows-1252 word");
    check(utf8_game_text("\xA7Y" + u(u8"法兰西") + "\xA7!") == u(u8"§Y法兰西§!"), "single-byte colour codes");
    check(utf8_game_text("a\xE4\xB8") == u(u8"aä¸"), "a cut sequence is Windows-1252");
    // utf8_game_offset: a caret in mixed text, at the same character of its UTF-8.
    using unicode_patch::utf8_game_offset;
    const auto mixed = "\xD6" + u(u8"中") + "\x93z";  // Ö 中 “ z at 0, 1, 4, 5
    check(utf8_game_offset(mixed, 0) == 0 && utf8_game_offset(mixed, 1) == 2, "after a Windows-1252 letter");
    check(utf8_game_offset(mixed, 3) == 2, "inside a character: its start");
    check(utf8_game_offset(mixed, 4) == 5 && utf8_game_offset(mixed, 5) == 8, "a letter of three bytes in UTF-8");
    check(utf8_game_offset(mixed, 6) == utf8_game_text(mixed).size() && utf8_game_offset(mixed, 99) == 9, "the end");

    // game_graphemes: boundaries in the game's own bytes.
    using unicode_patch::game_graphemes;
    using Offsets = std::vector<std::size_t>;
    check(game_graphemes(mixed) == Offsets{0, 1, 4, 5, 6}, "mixed text by character");
    check(game_graphemes("\xD6" + u(u8"e\u0301x")) == Offsets{0, 1, 4, 5}, "a combining mark stays with its letter");
    check(game_graphemes(u(u8"中x")) == Offsets{0, 3, 4}, "UTF-8");
    check(game_graphemes("") == eu4unicode::grapheme_boundaries(""), "no text");

    // utf8_save_path: which save names stay as they are written.
    using unicode_patch::utf8_save_path;
    check(utf8_save_path("save games/Moskva.eu4") == "save games/Moskva.eu4", "an ASCII name");
    check(utf8_save_path(u(u8"save games/奥斯曼.eu4")) == u(u8"save games/奥斯曼.eu4"), "a UTF-8 name");
    check(utf8_save_path("save games/" + hunyadi) == u(u8"save games/匈雅提·亚诺什"), "a mixed name");
    check(!utf8_save_path("save games/\xD6sterreich.eu4"), "a Windows-1252 name is the game's");
    check(!utf8_save_path(u(u8"settings/中.txt")), "another path is the game's");
    check(utf8_game_text("\x81\x8D") == "\xC2\x81\xC2\x8D", "the bytes Windows-1252 leaves out");

    // Unit names: 15 - 3 = 12 columns are 6 Chinese characters.
    const std::string guard = u(u8"大明皇家禁卫第一军团");
    check(!short_unit_name(guard, 20).has_value(), "a name that fits stays");
    check(cut(short_unit_name(guard, 15), u(u8"大明皇家禁卫...")), "Chinese cut on whole characters");
    check(!short_unit_name(guard, 2).has_value(), "below 3 the game leaves the name whole");
    check(cut(short_unit_name(u(u8"1st 皇家禁卫军团"), 12), u(u8"1st 皇家...")), "ASCII and Chinese");
    check(cut(short_unit_name("Royal Guard Regiment", 15), "Royal Guard ..."), "ASCII as the game cuts it");
    check(cut(short_unit_name(u(u8"Régiment de Gardes Françaises"), 15), u(u8"Régiment de ...")),
          "a UTF-8 accent counts one column, as its Windows-1252 byte");
    check(cut(short_unit_name("R\xE9giment de Gardes", 15), "R\xE9giment de ..."), "a Windows-1252 accent");
    check(!short_unit_name(u(u8"abc§"), 4).has_value(), "a colour code at the end");
    check(cut(short_unit_name(u(u8"abcdef§"), 5), "ab..."), "a colour code at the end of a long name");
    check(cut(short_unit_name(u(u8"AB£icon_tax£CDEF"), 6), "AB..."), "an icon that does not fit goes whole");
    check(cut(short_unit_name(u(u8"AB£icon_tax£CDEF"), 7), u(u8"AB£icon_tax£...")), "an icon that fits stays whole");
    check(cut(short_unit_name(u(u8"“大明”——（禁卫军）…"), 12), u(u8"“大明”——...")), "full-width brackets are wide");
    check(cut(short_unit_name("\x93" + u(u8"大明") + "\x94\x97\x97" + u(u8"（禁卫军）"), 12),
              "\x93" + u(u8"大明") + "\x94\x97\x97..."),
          "Windows-1252 punctuation in UTF-8 text");

    // Idea labels: the modifier's name is cut, the value after the last ':' stays.
    check(!short_idea_label(u(u8"§D§!§M§!§V侵略扩张影响§!: §G-5.0%§!"), 27).has_value(),
          "colour codes take no width");
    check(cut(short_idea_label(u(u8"§D§!§M§!§V一二三四五六七八九十甲乙丙丁§!: §G+5.0%§!"), 27),
              u(u8"§D§!§M§!§V一二三四五六七八九十甲乙...§!: §G+5.0%§!")),
          "a long Chinese modifier, with its colour closed");
    check(cut(short_idea_label(u(u8"Diplomatic Reputation Gain Modifier: §G+1.00§!"), 27),
              u(u8"Diplomatic Reputation Ga...: §G+1.00§!")),
          "English as the game cuts it");
    check(!short_idea_label(u(u8"Discipline: §G+2.5%§!"), 27).has_value(), "a short label stays");
    check(!short_idea_label("No colon here at all whatsoever", 10).has_value(), "a label without ':' stays");
    check(!short_idea_label("ABCDEFGH: +1", 2).has_value(), "below 3 the game leaves the label whole");
    check(cut(short_idea_label("ABCDEFGH: +1", 3), "...: +1"), "3 columns leave only the dots");
    check(cut(short_idea_label(u(u8"§Yabc§!defgh: +1"), 6), u(u8"§Yabc...§!: +1")), "a reset right after the cut");
    check(cut(short_idea_label(u(u8"§R§G§Y测试甲乙丙丁§!: +5%"), 9), u(u8"§R§G§Y测试甲...§!: +5%")),
          "several colour codes before the cut");
    check(cut(short_idea_label("\xA7Yabc\xA7!defgh: +1", 6), "\xA7Yabc...\xA7!: +1"),
          "single-byte colour codes are closed with a single byte");
    check(cut(short_idea_label(u(u8"A: 侵略扩张影响测试长度超限: +5%"), 13), u(u8"A: 侵略扩...: +5%")),
          "the last ':' splits the label");
    return g_failures;
}

// The text blocks' decoding: a UTF-8 character gives the index of its glyph in
// the game's fonts and its length; text that is not UTF-8 stays one byte per
// glyph, as the game reads it; nothing gets an index above 0xFF.
#include "formatted_text.hpp"
#include "text_drawing.hpp"
#include "unicode_text.hpp"

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++g_failures;
    }
}

std::string utf8(const char8_t* text) { return reinterpret_cast<const char*>(text); }

using unicode_patch::Glyph;

bool same(Glyph a, std::uint32_t index, std::uint32_t extra) { return a.index == index && a.extra == extra; }

// The game's string append: inline up to 15 bytes, then in a block that the next one replaces.
std::vector<std::unique_ptr<char[]>> g_blocks;
void* append_to_word(void* target, const char* text, std::uint64_t size) {
    auto& word = *static_cast<eu4unicode::EngineString*>(target);
    std::string value(word.data(), word.size);
    value.append(text, size);
    if (value.size() > word.capacity) {
        word.capacity = value.size() | 15;
        g_blocks.push_back(std::make_unique<char[]>(word.capacity + 1));
        word.storage.pointer = g_blocks.back().get();
    }
    std::memcpy(const_cast<char*>(word.data()), value.c_str(), value.size() + 1);
    word.size = value.size();
    return target;
}

// The original's decode_z (plugin.cpp) with its index, the character itself,
// replaced by the glyph index of the game's fonts.
Glyph original_decode_z(const char* text) {
    std::size_t length = 0;
    while (length < 4 && text[length]) ++length;
    const auto scalar = eu4unicode::decode({text, length});
    const auto index = scalar.valid ? unicode_patch::glyph_index(scalar.value) : static_cast<unsigned char>(*text);
    const auto consumed = scalar.bytes ? scalar.bytes : 1;
    return {index, static_cast<std::uint32_t>(consumed - 1)};
}

}  // namespace

int text_drawing_tests() {
    using namespace unicode_patch;

    // The glyph index: ASCII and Latin-1 as they are, the rest of Windows-1252 at
    // its byte, anything else '?'.
    check(glyph_index('A') == 'A' && glyph_index(0xF6) == 0xF6 && glyph_index(0xA0) == 0xA0, "Latin-1 keeps its index");
    check(glyph_index(0x2013) == 0x96 && glyph_index(0x20AC) == 0x80 && glyph_index(0x2019) == 0x92 &&
              glyph_index(0x0178) == 0x9F,
          "the rest of Windows-1252 is drawn from its byte");
    check(glyph_index(0x4E2D) == '?' && glyph_index(0x81) == '?' && glyph_index(0x20BAF) == '?',
          "characters the game's fonts lack are '?'");
    // Latin letters outside Windows-1252 draw their plain letter, as the game writes them
    // without the UTF-8 import (Władysław reads Wladyslaw).
    check(glyph_index(0x0142) == 'l' && glyph_index(0x0141) == 'L', "ł and Ł are l and L");
    check(glyph_index(0x0101) == 'a' && glyph_index(0x0131) == 'i' && glyph_index(0x0113) == 'e' &&
              glyph_index(0x014D) == 'o' && glyph_index(0x0151) == 'o' && glyph_index(0x0219) == 's',
          "ā, ı, ē, ō, ő and ș are plain letters");
    check(glyph_index(0x0161) == 0x9A && glyph_index(0x017D) == 0x8E, "Windows-1252 letters keep their byte");
    check(plain_letter(0x0161) == 's' && plain_letter(0x0160) == 'S' && plain_letter(0x017E) == 'z' &&
              plain_letter(0x017D) == 'Z' && plain_letter(0x0178) == 'Y' && plain_letter(0x02C6) == '^' &&
              plain_letter(0x02DC) == '~',
          "but have a plain letter for a font without them");
    check(plain_letter(0x4E2D) == 0 && plain_letter(0xF6) == 0 && plain_letter(0x0250) == 0 && plain_letter(0x2019) == 0,
          "no plain letter outside Latin");
    check(same(decode_glyph(utf8(u8"ł").c_str()), 'l', 1), "UTF-8 ł is the glyph l of two bytes");

    // decode_z: the localisation's UTF-8 and the game's Windows-1252 side by side.
    const auto ostra = utf8(u8"Östra Götaland");
    check(same(decode_glyph(ostra.c_str()), 0xD6, 1), "UTF-8 Ö is one glyph of two bytes");
    check(same(decode_glyph("\xD6sterg\xF6tland"), 0xD6, 0), "Windows-1252 Ö stays one byte");
    check(same(decode_glyph(utf8(u8"–").c_str()), 0x96, 2), "an en dash is the font's 0x96");
    check(same(decode_glyph(utf8(u8"中文").c_str()), '?', 2), "Chinese is '?' of three bytes");
    check(same(decode_glyph(utf8(u8"𠮷").c_str()), '?', 3), "a character outside the BMP is '?' of four bytes");
    check(same(decode_glyph("\xC3"), 0xC3, 0), "a cut sequence at the end of the text is one byte");
    // The character itself, whose glyph a font may hold apart above U+00FF.
    check(decode_glyph(utf8(u8"中文").c_str()).scalar == 0x4E2D && decode_glyph(ostra.c_str()).scalar == 0xD6 &&
              decode_glyph("\xD6s").scalar == 0xD6 && format_glyph(utf8(u8"中").c_str()).scalar == 0x4E2D,
          "the decoded character is kept with its glyph index");

    // The decoder agrees with the original's (utf8::next, which throws on bad
    // input) on every 2-byte prefix and on 3- and 4-byte forms around each limit.
    int disagreements = 0;
    const unsigned char tails[] = {0x00, 0x41, 0x7F, 0x80, 0x8F, 0x90, 0x9F, 0xA0, 0xBF, 0xC0, 0xFF};
    for (int a = 1; a < 256; ++a)
        for (int b = 0; b < 256; ++b)
            for (unsigned char c : tails)
                for (unsigned char d : tails) {
                    const char text[5] = {static_cast<char>(a), static_cast<char>(b), static_cast<char>(c),
                                          static_cast<char>(d), 0};
                    const auto mine = decode_glyph(text), theirs = original_decode_z(text);
                    if (mine.index != theirs.index || mine.extra != theirs.extra) ++disagreements;
                }
    check(disagreements == 0, "the decoder agrees with the original's on every tested sequence");

    // format_scalar: only § £ ¤ advance before the game's format parser.
    check(same(format_glyph(utf8(u8"§Yred§!").c_str()), 0xA7, 1), "a UTF-8 § advances past its first byte");
    check(same(format_glyph("\xA7Yred"), 0xA7, 0), "a Windows-1252 § is one byte");
    check(same(format_glyph(utf8(u8"£gold£").c_str()), 0xA3, 1), "a UTF-8 £ advances past its first byte");
    check(same(format_glyph(ostra.c_str()), 0xD6, 0), "any other character is left to the glyph blocks");

    // decode_layout_range and format_layout_range.
    Glyph glyph{};
    check(!layout_glyph({}, glyph), "empty text ends the routine");
    check(!layout_glyph(std::string_view("\xC3", 1), glyph), "a sequence that the text's end cuts ends it");
    check(layout_glyph(std::string_view("\xC3x", 2), glyph) && same(glyph, 0xC3, 0), "a bad sequence is one byte");
    check(layout_glyph(ostra, glyph) && same(glyph, 0xD6, 1), "a character in layout");
    check(!format_layout_glyph(utf8(u8"§"), glyph), "a § at the end of the text ends the routine");
    check(!format_layout_glyph("@AB", glyph) && format_layout_glyph("@ABC", glyph) && same(glyph, '@', 0),
          "a flag token needs three letters");
    check(format_layout_glyph(utf8(u8"£gold£"), glyph) && same(glyph, 0xA3, 1), "an icon keeps its £ length");
    check(!format_layout_glyph(utf8(u8"£ gold"), glyph), "a £ that opens no icon ends the routine");
    check(format_layout_glyph(ostra, glyph) && same(glyph, 0xD6, 0), "a character is left to the measuring block");

    // native_scalar_next and the input limit.
    check(next_glyph(ostra, 0) == 2 && next_glyph(ostra, 2) == 3 && next_glyph(ostra, 99) == ostra.size(),
          "the next character's offset");
    check(next_glyph("\xD6s", 0) == 1, "Windows-1252 advances one byte");
    const std::string limit = std::string(31999, 'a') + utf8(u8"ö") + "b";
    check(bounded_text_length(limit) == 31999, "the 32000-byte limit does not cut a character");
    check(bounded_text_length(std::string(32005, 'a')) == 32000 && bounded_text_length("abc") == 3, "the limit");

    // The map label routines count and step by characters.
    check(glyph_count(ostra) == 14 && glyph_count("\xD6sterg\xF6tland") == 12 && glyph_count({}) == 0,
          "characters of a label, UTF-8 or Windows-1252");
    check(glyph_size(ostra, 0) == 2 && glyph_size(ostra, 2) == 1 && glyph_size(ostra, 99) == 1, "a character's bytes");
    check(last_glyph_offset(utf8(u8"Götaland")) == 8 && last_glyph_offset(utf8(u8"Kö")) == 1 &&
              last_glyph_offset("A") == 0 && last_glyph_offset({}) == 0,
          "where the last character starts");

    // copy_scalar: the whole character when it fits, and its glyph for the
    // measuring block after it.
    char buffer[8] = {};
    check(same(copy_glyph(ostra.data(), ostra.size(), buffer, sizeof buffer), 0xD6, 1) &&
              std::memcmp(buffer, ostra.data(), 2) == 0 && text_state().last_index == 0xD6,
          "a character is copied whole");
    copy_glyph(utf8(u8"中").c_str(), 3, buffer, sizeof buffer);
    check(text_state().last_index == '?' && text_state().last_scalar == 0x4E2D, "the measuring block gets the character");
    char small[1] = {'x'};
    check(same(copy_glyph(ostra.data(), ostra.size(), small, 1), 0xD6, 1) && small[0] == 'x',
          "a character that does not fit is not copied");
    check(text_state().last_bytes == 2, "the block remembers how many bytes the character had");

    // The main routine's check for $ @ £ ¤ § after the copy reads the character's last
    // byte: only § £ ¤ themselves and single bytes may reach it (mei#38).
    const auto copied = [&](std::string_view s) { return copy_glyph(s.data(), s.size(), buffer, sizeof buffer); };
    check(reaches_format_check(copied(utf8(u8"§Y"))) && reaches_format_check(copied(utf8(u8"£icon£"))) &&
              reaches_format_check(copied(utf8(u8"¤"))),
          "the game's format introducers in UTF-8 reach its check");
    check(reaches_format_check(copied("$")) && reaches_format_check(copied("a")) &&
              reaches_format_check(copied("\xA7Y")),
          "single bytes, Windows-1252 § among them, reach it");
    check(!reaches_format_check(copied(utf8(u8"控制"))) && !reaches_format_check(copied(utf8(u8"代表"))) &&
              !reaches_format_check(copied(utf8(u8"令"))) && !reaches_format_check(copied(utf8(u8"中"))),
          "a Chinese character, ending in A7, A3, A4 or not, does not");
    check(!reaches_format_check(copied(utf8(u8"ä"))) && !reaches_format_check(copied(utf8(u8"ç"))) &&
              !reaches_format_check(copied(utf8(u8"ã"))),
          "nor does a Latin letter ending in A4, A7 or A3");

    // Line breaks: a paragraph without spaces may break between Chinese characters, not
    // before closing punctuation; Latin text is left to the game, which breaks at spaces.
    const auto paragraph = utf8(u8"奥斯曼军队，取得胜利。");
    const auto breaks = line_breaks(paragraph);
    check(breaks != nullptr, "Chinese text gets its line breaks");
    check(line_before(breaks.get(), 3) && line_before(breaks.get(), 6), "a line may break between characters");
    check(!line_before(breaks.get(), 15) && !line_before(breaks.get(), 30), "not before a comma or a full stop");
    check(line_breaks("Ottoman army") == nullptr && line_breaks(ostra) == nullptr, "Latin text keeps the game's breaks");
    check(line_breaks("Jean-Fran\xE7ois de Lorraine") == nullptr && line_breaks("Gr\xE0" "ce \xE0 Dieu") == nullptr,
          "so does Windows-1252 text with a letter from E0 to FF");
    check(line_breaks(std::string("Jean-Fran\xE7ois ") + paragraph) != nullptr,
          "but not when it also holds a Chinese character");
    check(!line_before(nullptr, 3), "no breaks, no break");

    // The game ends a line after its candidate glyph, so a glyph is one where the rules
    // allow a break after it. The 1444 introduction of the Chinese mod ended a line with
    // 「 and began the next with 」， when the rules were asked before the glyph.
    const auto quoted = utf8(u8"为了「大突厥」，奥斯曼");  // 为 了 「 大 突 厥 」 ， 奥 斯 曼, 3 bytes each
    const auto q = line_breaks(quoted);
    const auto after = [&](std::size_t glyph) { return wrap_after(q.get(), (glyph + 1) * 3, false); };
    check(after(0) && after(1), "a line may end after a Chinese character");
    check(!after(2), "not after an opening bracket");
    check(!after(5) && !after(6), "not before a closing bracket or a comma");
    check(after(7), "but after the comma");
    check(wrap_after(nullptr, 1, true) && !wrap_after(nullptr, 1, false), "Latin text wraps at spaces only");
    check(wrap_after(q.get(), 1, true), "a space always ends a line");

    // A row of a field of several rows, such as the country history's.
    using unicode_patch::row_end;
    const auto history = utf8(u8"乌兹别克军的34000兵马在Offenberg");  // 18 bytes, 5 digits, 兵马在 to byte 32
    check(row_end(history, 19) == 18, "a number stays whole");
    check(row_end(history, 29) == 29, "a row may end after a Chinese character");
    check(row_end(history, 30) == 29, "and not inside one");
    check(row_end(history, 36) == 32, "a name stays whole");
    check(row_end(history, history.size()) == history.size(), "a row with nothing left over");
    const auto colored = utf8(u8"的") + "\xA7Y" + utf8(u8"战争") + "\xA7!Tambov";  // 3, 2, 6, 2 and 6 bytes
    check(row_end(colored, 15) == 13 || row_end(colored, 15) == 11, "single-byte colour codes");
    check(row_end("Offenberg Regiment", 5) == 5, "Latin text keeps the game's rows");
    check(row_end(utf8(u8"Offenberg的"), 4) == 4, "a name wider than the row");

    // A word of a button's text that ends in an icon: the second byte of its closing '£' makes the
    // game's string move, at 16 bytes off its inline storage and later to a larger block, and the
    // register the game reads the word through has to follow (EU4 Unicode Patch's PR 23).
    const std::string tail = "\xC2\xA3";
    for (const std::string& start : {utf8(u8"§G100§!£dip") + "\xC2", "12345678901" + utf8(u8"§G100§!£manpower") + "\xC2",
                                     utf8(u8"£dip") + "\xC2"}) {
        g_blocks.clear();
        eu4unicode::EngineString word{{}, 0, 15};
        append_to_word(&word, start.data(), start.size());
        std::uintptr_t first = 0;
        std::memcpy(&first, &word.storage, sizeof first);
        check(!append_icon_tail(word, "a", append_to_word, first) && word.size == start.size(), "not an icon's end");
        check(append_icon_tail(word, tail.c_str(), append_to_word, first), "an icon's end");
        const char* read = word.capacity >= 16 ? reinterpret_cast<const char*>(first) : word.storage.inline_bytes;
        check(std::string_view(read, word.size) == start + "\xA3", "the game reads the word where it moved to");
    }

    // The state between a routine's blocks is the thread's own, as the original's: text
    // laid out on another thread does not change what this one's next block reads.
    text_state() = TextState{};
    text_state().last_scalar = 0x4E2D;
    text_state().button_extra = 2;
    TextState seen;
    std::thread other([&] {
        seen = text_state();
        text_state().last_scalar = 0x41;
        text_state().button_extra = 0;
    });
    other.join();
    check(seen.last_scalar == 0 && seen.button_extra == 0, "another thread starts with its own text state");
    check(text_state().last_scalar == 0x4E2D && text_state().button_extra == 2, "and leaves this thread's alone");

    return g_failures;
}

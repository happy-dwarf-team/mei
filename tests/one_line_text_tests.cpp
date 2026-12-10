// What a field of one row shows of a text wider than it (one_line_text.hpp). The cases
// follow EU4 Harmony's edit_box_view.rs tests.
#include "one_line_text.hpp"

#include "game_text.hpp"

#include <cstdio>
#include <string>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++g_failures;
    }
}

std::string u(const char8_t* text) { return reinterpret_cast<const char*>(text); }

// A dot is 4 wide, any other ASCII character 8, a Chinese one 16.
int width(std::string_view text) {
    int sum = 0;
    while (!text.empty()) {
        const auto c = unicode_patch::game_char(text);
        sum += c.scalar == '.' ? 4 : c.scalar < 0x80 ? 8 : 16;
        text.remove_prefix(c.size);
    }
    return sum;
}

}  // namespace

int one_line_text_tests() {
    using unicode_patch::clicked_offset;
    using unicode_patch::one_line_cuts;
    using unicode_patch::OneLineView;
    using unicode_patch::scrolled_line;
    using unicode_patch::shortened_line;
    using unicode_patch::within;

    const auto name = u(u8"弗里斯兰自由佣兵团");  // 9 characters, 27 bytes, 144 wide

    // Without the keyboard: the beginning and "...".
    check(shortened_line(name, 144, width).shown == name, "a text that just fits stays");
    const auto cut = shortened_line(name, 130, width);
    check(cut.shown == u(u8"弗里斯兰自由佣...") && cut.kept == 21, "a wide text is cut on a character");
    check(shortened_line("abcdef", 10, width).shown == "a", "a field too narrow for the dots");
    check(shortened_line("abcdef", 4, width).shown.empty(), "a field too narrow for a letter");
    check(shortened_line("", 130, width).shown.empty(), "no text");
    const auto mixed = shortened_line(u(u8"匈雅提") + "\xB7" + u(u8"亚诺什"), 80, width);
    check(mixed.shown == u(u8"匈雅提") + "\xB7..." && mixed.kept == 10, "a text with a Windows-1252 character");

    // With the keyboard: the caret stays in view, 126 of 130 for the text before it.
    const auto shown = [&](std::size_t caret, std::size_t before) { return scrolled_line(name, caret, before, 130, 4, width); };
    check(shown(27, 0) == OneLineView{6, 27}, "the caret at the end");
    check(shown(9, 6) == OneLineView{6, 27}, "the caret moves inside the part in view");
    check(shown(3, 6) == OneLineView{3, 27}, "the caret moves past its left end");
    check(shown(0, 3) == OneLineView{0, 24}, "the caret at the beginning");
    const auto shorter = u(u8"弗里斯兰自由佣");
    check(scrolled_line(shorter, shorter.size(), 6, 130, 4, width) == OneLineView{0, shorter.size()}, "a text that fits again");
    check(scrolled_line(name, 100, 100, 130, 4, width) == OneLineView{6, 27}, "a caret and a part past the end");
    check(scrolled_line("", 0, 0, 130, 4, width) == OneLineView{0, 0}, "no text with the keyboard");

    // A click.
    check(clicked_offset(name, {6, 27}, 0, width) == 6, "a click at the left end");
    check(clicked_offset(name, {6, 27}, 7, width) == 6, "a click in a character's first half");
    check(clicked_offset(name, {6, 27}, 9, width) == 9, "a click in its second half");
    check(clicked_offset(name, {6, 27}, 200, width) == 27, "a click past the text");
    check(clicked_offset(name, {0, 21}, 200, width) == 21, "a click past a shortened text");

    // A part of another text.
    check(within(shorter, {6, 27}) == OneLineView{6, 21}, "a part past a shorter text");
    check(within(name, {7, 8}) == OneLineView{6, 6}, "a part inside a character");
    check(within("", {6, 27}) == OneLineView{0, 0}, "a part of no text");
    check(one_line_cuts("\xE9t").size() == 3, "the cuts of a Windows-1252 text");

    return g_failures;
}

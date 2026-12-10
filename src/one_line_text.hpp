// What a text field of one row shows of a text wider than the field: the beginning and
// "..." while another thing has the keyboard, and the part around the caret while the
// field has it. The way and the test cases follow EU4 Harmony's edit_box_view.rs (MIT).
#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace unicode_patch {

// How wide a text is, in the field's font.
using TextMeasure = std::function<int(std::string_view)>;

// The part of a field's text that it shows, in bytes of the text.
struct OneLineView {
    std::size_t begin = 0;
    std::size_t end = 0;
    bool operator==(const OneLineView&) const = default;
};

// Where a text may be cut: its graphemes when it is UTF-8, else its characters as the
// text blocks draw them (game_char). From 0 to the text's size.
std::vector<std::size_t> one_line_cuts(std::string_view text);

// What the field shows without the keyboard: the whole text when it fits in `width`,
// else as much of its beginning as fits with "..." after it (without the dots in a
// field too narrow for them).
struct ShortenedLine {
    std::string shown;
    std::size_t kept;  // the bytes of the text in `shown`
};
ShortenedLine shortened_line(std::string_view text, int width, const TextMeasure& measure);

// What the field shows with the keyboard: the part that holds the caret, moved from the
// part `previous` begins at only as far as it must, and never past the text's end while
// text is left out at its beginning. `margin` is the room the caret takes at the right.
OneLineView scrolled_line(std::string_view text, std::size_t caret, std::size_t previous, int width, int margin,
                          const TextMeasure& measure);

// The byte offset in the text that a click `x` pixels into the field is nearest to.
std::size_t clicked_offset(std::string_view text, OneLineView view, int x, const TextMeasure& measure);

// `view` with both ends inside the text and on its cuts: the text may have changed since.
OneLineView within(std::string_view text, OneLineView view);

}  // namespace unicode_patch

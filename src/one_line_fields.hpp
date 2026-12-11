// Text fields of one row whose text is wider than the field (one_line_text.hpp).
//
// The game wraps every field's text at the field's width and draws the row the caret is
// on, also in a field of one row: an army's name in Chinese could show only its last
// character. Here such a field's text stays one row, and the field shows its beginning
// with "...", or the part around the caret while it has the keyboard. EU4 Harmony's
// edit_box_view.rs (MIT) showed the way and the functions.
#pragma once

#include <anvil/anvil.hpp>

#include <cstddef>
#include <optional>
#include <vector>

namespace unicode_patch {

// Four hooks: a field's rows, the text it shows, and where its caret and selection are.
std::size_t load_one_line_fields(anvil::Host& host);

// For text_input.cpp's hooks of the same fields. `outer` is the text box, `field` the
// text field in it.

// Shows a one-row field's text anew after it got or lost the keyboard; false for any other.
bool show_one_line(void* outer) noexcept;
// The byte a click `x` pixels into a one-row field is at; nothing for any other field.
std::optional<std::size_t> one_line_click(void* field, int x) noexcept;
// In a one-row field with shaped text (shaped_text.hpp): the byte the caret moves to from `offset`
// when it goes left or right on the screen, which in Arabic and Hebrew is on and back in the text.
std::optional<std::size_t> one_line_arrow(void* field, std::size_t offset, bool right) noexcept;
// In a one-row field with shaped text: where the selected letters it shows stand, from the left of
// the text, in GUI units. Empty without a selection and for any other field.
struct SelectedPart {
    float x, width;
};
std::vector<SelectedPart> one_line_selection(void* outer);
// The text box is gone.
void forget_one_line(void* outer) noexcept;

}  // namespace unicode_patch

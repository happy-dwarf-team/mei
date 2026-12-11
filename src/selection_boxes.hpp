// The boxes that mark what is selected in a text field with shaped text (shaped_text.hpp).
//
// The game draws one box, from the caret to where the selection starts. Where text of both
// directions meets, the selected letters can stand in several places, and the game's box marks
// only some of them. The original's sprites (native_editor_selection.cpp) mark the rest.
#pragma once

#include <anvil/anvil.hpp>

#include <cstddef>

namespace unicode_patch {

// For text_input.cpp's hooks of the text box `outer`: after its caret and the game's box are in
// place, when it hides, and before it is gone.
void paint_selection(void* outer) noexcept;
void hide_selection(void* outer) noexcept;
void forget_selection(void* outer) noexcept;

// One hook: a text box put into another window.
std::size_t load_selection_boxes(anvil::Host& host);

}  // namespace unicode_patch

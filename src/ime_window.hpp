// What Mei does with SDL's input method messages and where it puts the input method's
// own windows (text_input.cpp, window_message and caret). Kept apart from the game's
// code so the tests can check it.
//
// SDL hides the input method's composition and candidate windows to draw them itself,
// which the game never does, and it is never told where the caret is. While a text field
// has the keyboard, Mei lets Windows draw both windows at the field's caret. A key the
// input method takes (VK_PROCESSKEY) still reaches SDL, which makes a game key of its
// scan code: Enter that picks a candidate would also confirm the dialog, Backspace that
// edits the composition would also delete text. While a field has the keyboard such keys
// go to the input method alone. Outside a field everything stays as SDL has it, so the
// game's shortcuts keep working with an input method switched on.
#pragma once

#include <windows.h>

#include <optional>

namespace unicode_patch {

// What happens to one window message after SDL has seen it.
enum class ImeRoute {
    game,          // as SDL decided
    method_key,    // a key the input method took, while a field has the keyboard: not for the game
    context,       // WM_IME_SETCONTEXT: give back the flags SDL cleared, so Windows may show its windows
    start,         // a composition starts in a field: Windows shows its composition window
    composition,   // the composition changed in a field: Windows updates its window (SDL has sent the text)
    end,           // a composition ends: Windows closes its windows
    notify,        // WM_IME_NOTIFY in a field: the candidate window
};

ImeRoute ime_route(UINT message, WPARAM parameter, bool field_has_keyboard) noexcept;

// WM_IME_COMPOSITION's flags without the result ones, which would make DefWindowProc
// send the committed text again (WM_IME_CHAR), after SDL has sent it once.
LPARAM without_result(LPARAM flags) noexcept;

// Where the input method's windows go, in the window's client pixels: the composition
// window starts at the caret, the candidate window goes below the caret's line and never
// over it (above it at the bottom of the window, as Windows picks).
struct ImePlace {
    POINT composition;
    POINT candidate;
    RECT line;  // the caret's line across the window, which the candidate window keeps clear of
    bool operator==(const ImePlace& other) const noexcept;
};

// The caret's top at (x, y) on a line line_height high, in a client area width x height.
// Nothing when the caret is outside the client area or has no height.
std::optional<ImePlace> ime_place(float x, float y, int line_height, int width, int height) noexcept;

}  // namespace unicode_patch

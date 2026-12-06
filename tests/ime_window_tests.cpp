// Where SDL's input method messages go and where the input method's windows sit (ime_window.hpp).
#include "ime_window.hpp"

#include <imm.h>

#include <cstdio>
#include <limits>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++g_failures;
    }
}

}  // namespace

int ime_window_tests() {
    using unicode_patch::ime_route;
    using unicode_patch::ImeRoute;

    // Keys the input method took stay with it while a field has the keyboard, and only those.
    check(ime_route(WM_KEYDOWN, VK_PROCESSKEY, true) == ImeRoute::method_key, "Enter or Backspace in the IME: not the game's");
    check(ime_route(WM_KEYUP, VK_PROCESSKEY, true) == ImeRoute::method_key, "its key-up too");
    check(ime_route(WM_SYSKEYDOWN, VK_PROCESSKEY, true) == ImeRoute::method_key, "with Alt too");
    check(ime_route(WM_KEYDOWN, VK_RETURN, true) == ImeRoute::game, "Enter outside a composition reaches the game");
    check(ime_route(WM_KEYDOWN, VK_BACK, true) == ImeRoute::game, "Backspace outside a composition edits the field");
    check(ime_route(WM_KEYDOWN, VK_PROCESSKEY, false) == ImeRoute::game, "without a field the game's shortcuts keep working");
    check(ime_route(WM_CHAR, VK_PROCESSKEY, true) == ImeRoute::game, "only key messages");

    // The input method's windows only for a field.
    check(ime_route(WM_IME_SETCONTEXT, 1, false) == ImeRoute::context, "the context flags come back in any case");
    check(ime_route(WM_IME_STARTCOMPOSITION, 0, true) == ImeRoute::start, "a composition in a field shows");
    check(ime_route(WM_IME_STARTCOMPOSITION, 0, false) == ImeRoute::game, "outside a field it stays hidden");
    check(ime_route(WM_IME_COMPOSITION, 0, true) == ImeRoute::composition, "the composition window follows the text");
    check(ime_route(WM_IME_COMPOSITION, 0, false) == ImeRoute::game, "SDL alone outside a field");
    check(ime_route(WM_IME_NOTIFY, IMN_OPENCANDIDATE, true) == ImeRoute::notify, "the candidate window in a field");
    check(ime_route(WM_IME_NOTIFY, IMN_OPENCANDIDATE, false) == ImeRoute::game, "no candidate window outside a field");
    check(ime_route(WM_IME_ENDCOMPOSITION, 0, false) == ImeRoute::end, "a composition that outlived its field closes");
    check(ime_route(WM_MOUSEMOVE, 0, true) == ImeRoute::game, "other messages are SDL's");

    // SDL sends the committed text; Windows only redraws its window, or the text would come twice.
    const auto flags = static_cast<LPARAM>(GCS_COMPSTR | GCS_CURSORPOS | GCS_RESULTSTR | GCS_RESULTCLAUSE);
    check(unicode_patch::without_result(flags) == static_cast<LPARAM>(GCS_COMPSTR | GCS_CURSORPOS),
          "the result flags go, the composition's stay");
    check(unicode_patch::without_result(GCS_RESULTSTR | GCS_RESULTREADSTR) == 0, "a commit alone leaves nothing");

    // The composition starts at the caret; the candidates go below its line and keep clear of it.
    const auto place = unicode_patch::ime_place(224.6f, 203.2f, 16, 1920, 1080);
    check(place.has_value(), "a caret inside the window is placed");
    if (place) {
        check(place->composition.x == 224 && place->composition.y == 203, "composition at the caret");
        check(place->candidate.x == 224 && place->candidate.y == 219, "candidates below the caret's line");
        check(place->line.left == 0 && place->line.right == 1920 && place->line.top == 203 && place->line.bottom == 219,
              "the line the candidate window must not cover");
        check(*place == *unicode_patch::ime_place(224.9f, 203.0f, 16, 1920, 1080), "the same pixel is the same place");
        check(!(*place == *unicode_patch::ime_place(230.0f, 203.0f, 16, 1920, 1080)), "a moved caret is a new place");
    }
    const auto bottom = unicode_patch::ime_place(10.0f, 1070.0f, 16, 1920, 1080);
    check(bottom && bottom->line.bottom == 1080, "the line ends at the window's edge");
    check(!unicode_patch::ime_place(-1.0f, 10.0f, 16, 1920, 1080), "left of the window: not placed");
    check(!unicode_patch::ime_place(10.0f, 1080.0f, 16, 1920, 1080), "below the window: not placed");
    check(!unicode_patch::ime_place(10.0f, 10.0f, 0, 1920, 1080), "a font without height: not placed");
    check(!unicode_patch::ime_place(std::numeric_limits<float>::quiet_NaN(), 10.0f, 16, 1920, 1080), "not a number: not placed");
    check(!unicode_patch::ime_place(10.0f, 10.0f, 16, 0, 0), "a minimised window: not placed");
    return g_failures;
}

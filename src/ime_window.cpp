#include "ime_window.hpp"

#include <imm.h>

#include <algorithm>
#include <cmath>

namespace unicode_patch {

ImeRoute ime_route(UINT message, WPARAM parameter, bool field_has_keyboard) noexcept {
    switch (message) {
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
        return field_has_keyboard && parameter == VK_PROCESSKEY ? ImeRoute::method_key : ImeRoute::game;
    case WM_IME_SETCONTEXT:
        return ImeRoute::context;
    case WM_IME_ENDCOMPOSITION:
        // Also outside a field: a composition the field started may end after it lost the keyboard.
        return ImeRoute::end;
    case WM_IME_STARTCOMPOSITION:
        return field_has_keyboard ? ImeRoute::start : ImeRoute::game;
    case WM_IME_COMPOSITION:
        return field_has_keyboard ? ImeRoute::composition : ImeRoute::game;
    case WM_IME_NOTIFY:
        return field_has_keyboard ? ImeRoute::notify : ImeRoute::game;
    default:
        return ImeRoute::game;
    }
}

LPARAM without_result(LPARAM flags) noexcept {
    return flags & ~static_cast<LPARAM>(GCS_RESULTREADSTR | GCS_RESULTREADCLAUSE | GCS_RESULTSTR | GCS_RESULTCLAUSE);
}

bool ImePlace::operator==(const ImePlace& other) const noexcept {
    return composition.x == other.composition.x && composition.y == other.composition.y &&
           candidate.x == other.candidate.x && candidate.y == other.candidate.y && line.left == other.line.left &&
           line.top == other.line.top && line.right == other.line.right && line.bottom == other.line.bottom;
}

std::optional<ImePlace> ime_place(float x, float y, int line_height, int width, int height) noexcept {
    if (!std::isfinite(x) || !std::isfinite(y) || line_height <= 0 || width <= 0 || height <= 0) return std::nullopt;
    if (x < 0 || y < 0 || x >= static_cast<float>(width) || y >= static_cast<float>(height)) return std::nullopt;
    const auto left = static_cast<LONG>(x), top = static_cast<LONG>(y);
    const auto bottom = static_cast<LONG>((std::min)(static_cast<long long>(top) + line_height, static_cast<long long>(height)));
    ImePlace place{};
    place.composition = {left, top};
    place.candidate = {left, bottom};
    // The whole row across the window: the candidate window can go above or below the line, never beside the caret on it.
    place.line = {0, top, static_cast<LONG>(width), bottom};
    return place;
}

}  // namespace unicode_patch

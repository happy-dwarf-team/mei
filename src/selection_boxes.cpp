#include "selection_boxes.hpp"

#include <cmath>
#include <cstdint>
#include <vector>

#include "symbols.gen.hpp"

#include "native_editor_selection.hpp"
#include "one_line_fields.hpp"

namespace unicode_patch {

namespace {

anvil::HookOf<sym::setup_editor> g_setup;
void* (*g_caret_position)(void*, void*) = nullptr;
// Never deleted: its sprites are the game's, and end with their text box.
eu4unicode::NativeEditorSelections* g_boxes = nullptr;

template <class T> T& at(void* object, std::size_t offset) {
    return *reinterpret_cast<T*>(static_cast<std::byte*>(object) + offset);
}

// The text box, and the font of the text field in it.
constexpr std::size_t kShown = 0xC5, kField = 0xC8, kFieldFont = 0x98, kGraphics = 0x1E0, kCaretSprite = 0x1F0,
                      kSelectionSprite = 0x1F8, kParent = 0x298;

// The boxes of the selected parts, as the game places its own: 3 units right of the first letter,
// half a row high.
std::vector<eu4unicode::NativeSelectionRect> boxes(void* outer, const std::vector<SelectedPart>& parts) {
    auto* field = static_cast<std::byte*>(outer) + kField;
    auto* font = at<void*>(field, kFieldFont);
    auto* caret = at<void*>(outer, kCaretSprite);
    if (!font || !caret) return {};
    // Where the text begins: the caret's sprite less the caret's place in the text.
    auto origin = eu4unicode::native_sprite_input_position(caret);
    struct {
        std::uint16_t x, y;
    } pixel{};
    g_caret_position(field, &pixel);
    origin.x -= pixel.x;
    origin.y -= pixel.y;
    if (!std::isfinite(origin.x) || !std::isfinite(origin.y)) return {};
    const auto row = reinterpret_cast<int (*)(void*)>((*static_cast<void***>(font))[0x68 / 8])(font);
    std::vector<eu4unicode::NativeSelectionRect> result;
    for (const auto& part : parts)
        result.push_back({static_cast<int>(std::lround(origin.x + part.x)) + at<std::int32_t>(font, 0x38) + 3,
                          static_cast<int>(std::lround(origin.y)) + at<std::int32_t>(font, 0x3C) + row / 2,
                          static_cast<int>(std::ceil(part.width)) + 2, row / 2 + 2});
    return result;
}

// setup_editor: the sprites go along with their text box.
void setup(void* outer, void* parent) noexcept {
    g_setup.next(outer, parent);
    try {
        g_boxes->setup(outer, parent);
    } catch (...) {
    }
}

}  // namespace

void paint_selection(void* outer) noexcept {
    if (!g_boxes) return;
    try {
        if (auto* sprite = at<void*>(outer, kSelectionSprite); sprite && at<std::uint8_t>(outer, kShown)) {
            if (const auto parts = one_line_selection(outer); !parts.empty()) {
                if (const auto rectangles = boxes(outer, parts); !rectangles.empty()) {
                    // The game's factory takes no notice of the flags.
                    g_boxes->capture(sprite, at<void*>(outer, kGraphics), 0);
                    g_boxes->update(outer, sprite, at<void*>(outer, kParent), rectangles);
                    return;
                }
            }
        }
    } catch (...) {
    }
    hide_selection(outer);
}

void hide_selection(void* outer) noexcept {
    try {
        if (g_boxes) g_boxes->hide(outer);
    } catch (...) {
    }
}

void forget_selection(void* outer) noexcept {
    try {
        if (g_boxes) g_boxes->release(outer, at<void*>(outer, kSelectionSprite));
    } catch (...) {
    }
}

std::size_t load_selection_boxes(anvil::Host& host) {
    g_caret_position = host.function(sym::editor_caret_position);
    g_boxes = new eu4unicode::NativeEditorSelections(
        reinterpret_cast<eu4unicode::NativeSpriteFactory>(host.function(sym::create_editor_sprite)),
        reinterpret_cast<eu4unicode::NativeSpriteDestroy>(host.function(sym::delete_sprite)),
        reinterpret_cast<eu4unicode::NativeStringDestroy>(host.function(sym::string_destroy)));
    host.hook(g_setup, sym::setup_editor, setup);
    return 1;
}

}  // namespace unicode_patch

#include "one_line_fields.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "symbols.gen.hpp"

#include "engine_string.hpp"
#include "one_line_text.hpp"
#include "shaped_paragraph.hpp"
#include "shaped_text.hpp"
#include "unicode_services.hpp"

namespace unicode_patch {

namespace {

using eu4unicode::EngineString;

anvil::HookOf<sym::editor_rows> g_rows;
anvil::HookOf<sym::draw_editor_text> g_draw;
anvil::HookOf<sym::editor_caret_position> g_caret;
anvil::HookOf<sym::editor_anchor_position> g_anchor;
const void* g_box_class = nullptr;    // the text box's vtable
const void* g_field_class = nullptr;  // the vtable of the text field in a text box, which no other editor has
EngineString* (*g_assign)(EngineString*, const char*, std::uint64_t) = nullptr;
void (*g_string_destroy)(EngineString*) = nullptr;
std::uint32_t (*g_row_offset)(void*, std::uint32_t, std::uint32_t) = nullptr;
void (*g_update_caret)(void*) = nullptr;

// What each one-row field shows of its text. The game may build its interface on a
// loading thread.
std::mutex g_mutex;
std::unordered_map<const void*, OneLineView> g_views;

std::optional<OneLineView> stored(const void* outer) {
    const std::lock_guard lock(g_mutex);
    const auto found = g_views.find(outer);
    return found == g_views.end() ? std::nullopt : std::optional(found->second);
}

template <class T> T& at(void* object, std::size_t offset) {
    return *reinterpret_cast<T*>(static_cast<std::byte*>(object) + offset);
}
std::uintptr_t method(void* object, std::size_t slot) { return (*static_cast<std::uintptr_t**>(object))[slot / 8]; }

constexpr std::size_t kFieldOfBox = 0xC8;
// The text box.
constexpr std::size_t kTextNode = 0x1E8, kTextureName = 0x200, kFontName = 0x220, kBorder = 0x240, kSizeX = 0x258,
                      kSizeY = 0x25C, kFocused = 0x260, kPassword = 0x262, kMaskSize = 0x2D0, kMaskedSize = 0x2F0;
// The text field in it.
constexpr std::size_t kSelecting = 0x90, kText = 0x30, kCaretColumn = 0x54, kCaretRow = 0x56, kWidth = 0x68, kHeight = 0x6A,
                      kAnchorColumn = 0x92, kAnchorRow = 0x94, kFont = 0x98, kCaretCache = 0xA2, kAnchorCache = 0xA6,
                      kCaretKey = 0xAA, kAnchorKey = 0xAE, kEnterBreaks = 0xD8, kSeveralRows = 0xD9, kNoWrap = 0xDA,
                      kMostRows = 0xDC, kFormatting = 0xE4;

std::string_view view(const EngineString& s) { return {s.data(), static_cast<std::size_t>(s.size)}; }
std::string_view text_of(void* field) { return view(at<const EngineString>(field, kText)); }

// Whether a text box is a field of one row that shows its text as it is: not a password
// or a masked text, and not a tall box, where the game's wrapped rows have room.
bool one_line(void* outer) {
    if (!outer || *static_cast<const void* const*>(outer) != g_box_class || !at<void*>(outer, kTextNode) ||
        at<std::uint8_t>(outer, kPassword) || at<std::uint64_t>(outer, kMaskSize) || at<std::uint64_t>(outer, kMaskedSize))
        return false;
    auto* field = static_cast<std::byte*>(outer) + kFieldOfBox;
    auto* font = at<void*>(field, kFont);
    if (at<std::uint8_t>(field, kEnterBreaks) || at<std::uint8_t>(field, kSeveralRows) || at<std::int32_t>(field, kMostRows) > 1 ||
        !at<std::uint16_t>(field, kWidth) || !font)
        return false;
    const auto row = reinterpret_cast<int (*)(void*)>(method(font, 0x68))(font);
    if (row > 0 && at<std::uint16_t>(field, kHeight) >= row * 3) return false;
    return text_of(field).find('\n') == std::string_view::npos;
}

// The text box of a one-row field; nothing for any other editor.
void* one_line_box(void* field) {
    if (*static_cast<const void* const*>(field) != g_field_class) return nullptr;
    auto* outer = static_cast<std::byte*>(field) - kFieldOfBox;
    return one_line(outer) ? outer : nullptr;
}

TextMeasure measure_of(void* field) {
    auto* font = at<void*>(field, kFont);
    const auto flags = at<std::uint8_t>(field, kFormatting);
    const auto measure = reinterpret_cast<int (*)(void*, const char*, int, std::uint8_t)>(method(font, 0x60));
    return [font, flags, measure](std::string_view text) {
        const std::string copy(text);
        return copy.empty() ? 0 : measure(font, copy.c_str(), static_cast<int>(copy.size()), flags);
    };
}

// The byte of the text at a row and column: the rows are one, unless the game made them
// before the box was one of one row.
std::size_t offset_of(void* field, std::size_t column, std::size_t row) {
    const auto row_number = at<std::uint16_t>(field, row), column_number = at<std::uint16_t>(field, column);
    const std::size_t offset = row_number ? g_row_offset(field, row_number, column_number) : column_number;
    return (std::min)(offset, text_of(field).size());
}

void set_shown(void* outer, std::string_view shown) {
    EngineString text{};
    text.capacity = 15;
    struct Destroy {
        EngineString* text;
        ~Destroy() { g_string_destroy(text); }
    } destroy{&text};
    g_assign(&text, shown.data(), shown.size());
    auto* node = at<void*>(outer, kTextNode);
    using SetText = void (*)(void*, const EngineString*, void*, void*, std::uint32_t, std::uint32_t, std::uint64_t,
                             std::uint32_t, std::uint8_t);
    auto* base = static_cast<std::byte*>(outer);
    reinterpret_cast<SetText>(method(node, 0x1B8))(node, &text, base + kTextureName, base + kFontName,
                                                  at<std::uint32_t>(outer, kSizeX), at<std::uint32_t>(outer, kSizeY),
                                                  at<std::uint64_t>(outer, kBorder), 0, 0);
}

// The room the caret takes at the field's right end, in GUI units.
constexpr int kCaretMargin = 4;

// Shows a one-row field's text; whether the part it shows begins elsewhere than before.
bool show(void* outer) {
    auto* field = static_cast<std::byte*>(outer) + kFieldOfBox;
    const auto text = text_of(field);
    const int width = at<std::uint16_t>(field, kWidth);
    const auto measure = measure_of(field);
    const auto before = stored(outer);
    OneLineView now;
    std::string shown;
    if (at<std::uint8_t>(outer, kFocused)) {
        now = scrolled_line(text, offset_of(field, kCaretColumn, kCaretRow), before ? before->begin : 0, width, kCaretMargin,
                            measure);
        shown = text.substr(now.begin, now.end - now.begin);
    } else {
        auto line = shortened_line(text, width, measure);
        now = {0, line.kept};
        shown = std::move(line.shown);
    }
    {
        const std::lock_guard lock(g_mutex);
        g_views[outer] = now;
    }
    set_shown(outer, shown);
    return before && before->begin != now.begin;
}

// draw_editor_text: the text a box shows.
void draw(void* outer) noexcept {
    try {
        if (one_line(outer)) {
            if (show(outer) && at<std::uint8_t>(outer, kFocused)) g_update_caret(outer);
            return;
        }
    } catch (...) {
    }
    forget_one_line(outer);
    g_draw.next(outer);
}

// editor_rows: the field's text as rows. A one-row field's text does not wrap.
void rows(void* field, void* text, void* result) noexcept {
    auto& no_wrap = at<std::uint8_t>(field, kNoWrap);
    if (no_wrap || !one_line_box(field) || view(*static_cast<const EngineString*>(text)).find('\n') != std::string_view::npos)
        return g_rows.next(field, text, result);
    no_wrap = 1;
    g_rows.next(field, text, result);
    no_wrap = 0;
}

// Where text of both directions meets, one byte of it is at two places: which of them the caret was
// put at last, as the original keeps it.
struct Side {
    const void* field = nullptr;
    std::string text;
    std::size_t offset = 0;
    bool trailing = false;
};
thread_local Side t_side;

bool trailing_side(const void* field, std::string_view text, std::size_t offset) {
    return t_side.field == field && t_side.offset == offset && t_side.trailing && t_side.text == text;
}

std::shared_ptr<const eu4unicode::ShapedParagraph> shaped_part(void* field, std::string_view part, float& scale) {
    return shaped_line(at<void*>(field, kFont), part, at<std::uint8_t>(field, kFormatting) != 0, scale);
}

// Where byte `end` of the part a field shows is, from the part's left.
int part_x(void* field, std::string_view text, OneLineView shown, std::size_t end, bool caret) {
    const auto part = text.substr(shown.begin, shown.end - shown.begin);
    float scale = 1;
    if (const auto paragraph = shaped_part(field, part, scale)) {
        try {
            const bool trailing = caret && trailing_side(field, text, end);
            return static_cast<int>(std::lround(paragraph->caret(end - shown.begin, trailing).x * scale));
        } catch (...) {  // not between two graphemes
        }
    }
    return measure_of(field)(text.substr(shown.begin, end - shown.begin));
}

struct PixelPoint {
    std::uint16_t x, y;
};

// Where a byte of a one-row field's text is in the field, as the game keeps it: with the
// font's offsets, and remembered for the column it is for.
void* position(void* outer, void* field, std::size_t column, std::size_t row, int extra, std::size_t cache, std::size_t key,
               void* result) {
    const auto text = text_of(field);
    const auto shown = within(text, stored(outer).value_or(OneLineView{0, text.size()}));
    const auto end = std::clamp(offset_of(field, column, row), shown.begin, shown.end);
    const int width = at<std::uint16_t>(field, kWidth);
    const auto x = (std::min)(part_x(field, text, shown, end, column == kCaretColumn), width);
    auto* font = at<void*>(field, kFont);
    auto* point = static_cast<PixelPoint*>(result);
    point->x = static_cast<std::uint16_t>(std::clamp(x + extra + at<std::int32_t>(font, 0x38), 0, 0xFFFF));
    point->y = static_cast<std::uint16_t>(std::clamp(at<std::int32_t>(font, 0x3C), 0, 0xFFFF));
    std::memcpy(static_cast<std::byte*>(field) + cache, point, sizeof *point);
    std::memcpy(static_cast<std::byte*>(field) + key, static_cast<std::byte*>(field) + column, 4);
    return result;
}

void* caret_position(void* field, void* result) noexcept {
    try {
        if (auto* outer = one_line_box(field))
            return position(outer, field, kCaretColumn, kCaretRow, 0, kCaretCache, kCaretKey, result);
    } catch (...) {
    }
    return g_caret.next(field, result);
}
void* anchor_position(void* field, void* result) noexcept {
    try {
        // The game's selection starts 3 units right of its first character.
        if (auto* outer = one_line_box(field))
            return position(outer, field, kAnchorColumn, kAnchorRow, 3, kAnchorCache, kAnchorKey, result);
    } catch (...) {
    }
    return g_anchor.next(field, result);
}

}  // namespace

bool show_one_line(void* outer) noexcept {
    try {
        if (!g_assign || !one_line(outer)) return false;
        show(outer);
        return true;
    } catch (...) {
        return false;
    }
}

std::optional<std::size_t> one_line_click(void* field, int x) noexcept {
    try {
        auto* outer = g_assign ? one_line_box(field) : nullptr;
        if (!outer) return std::nullopt;
        const auto text = text_of(field);
        const auto shown = within(text, stored(outer).value_or(OneLineView{0, text.size()}));
        float scale = 1;
        if (const auto paragraph = shaped_part(field, text.substr(shown.begin, shown.end - shown.begin), scale)) {
            const auto hit = paragraph->hit_test(static_cast<float>(x) / scale, 0);
            const auto offset = shown.begin + hit.byte_offset;
            t_side = {field, std::string(text), offset, hit.trailing};
            return offset;
        }
        return clicked_offset(text, stored(outer).value_or(OneLineView{0, text.size()}), x, measure_of(field));
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<std::size_t> one_line_arrow(void* field, std::size_t offset, bool right) noexcept {
    try {
        auto* outer = g_assign ? one_line_box(field) : nullptr;
        if (!outer) return std::nullopt;
        const auto text = text_of(field);
        const auto shown = within(text, stored(outer).value_or(OneLineView{0, text.size()}));
        if (offset < shown.begin || offset > shown.end) return std::nullopt;
        const auto part = text.substr(shown.begin, shown.end - shown.begin);
        float scale = 1;
        const auto paragraph = shaped_part(field, part, scale);
        if (!paragraph) return std::nullopt;
        const auto here = offset - shown.begin;
        const bool trailing = trailing_side(field, text, offset);
        const auto target = paragraph->move_caret(here, trailing, right);
        if (target.byte_offset != here || target.trailing != trailing) {
            const auto moved = shown.begin + target.byte_offset;
            t_side = {field, std::string(text), moved, target.trailing};
            return moved;
        }
        // At the edge of the part shown: on or back in the text, as its first letters and its end lie.
        t_side = {};
        const bool from_right = paragraph->caret(0).x > paragraph->caret(part.size()).x;
        return right == from_right ? eu4unicode::previous_grapheme(text, offset) : eu4unicode::next_grapheme(text, offset);
    } catch (...) {
        return std::nullopt;
    }
}

std::vector<SelectedPart> one_line_selection(void* outer) {
    if (!g_assign || !one_line(outer)) return {};
    auto* field = static_cast<std::byte*>(outer) + kFieldOfBox;
    if (!at<std::uint8_t>(field, kSelecting)) return {};
    const auto text = text_of(field);
    const auto shown = within(text, stored(outer).value_or(OneLineView{0, text.size()}));
    const auto [begin, end] = std::minmax({std::clamp(offset_of(field, kCaretColumn, kCaretRow), shown.begin, shown.end),
                                           std::clamp(offset_of(field, kAnchorColumn, kAnchorRow), shown.begin, shown.end)});
    if (begin == end) return {};
    float scale = 1;
    const auto paragraph = shaped_part(field, text.substr(shown.begin, shown.end - shown.begin), scale);
    if (!paragraph) return {};
    std::vector<SelectedPart> parts;
    for (const auto& region : paragraph->selection(begin - shown.begin, end - shown.begin)) {
        const float left = region.x * scale;
        const float right = (std::min)(left + region.width * scale, static_cast<float>(at<std::uint16_t>(field, kWidth)));
        if (right > left) parts.push_back({left, right - left});
    }
    // Parts that touch are one, so that their boxes do not overlap.
    std::ranges::sort(parts, {}, &SelectedPart::x);
    std::vector<SelectedPart> joined;
    for (const auto& part : parts) {
        if (!joined.empty() && part.x <= joined.back().x + joined.back().width + 1)
            joined.back().width = (std::max)(joined.back().width, part.x + part.width - joined.back().x);
        else
            joined.push_back(part);
    }
    return joined;
}

void forget_one_line(void* outer) noexcept {
    const std::lock_guard lock(g_mutex);
    g_views.erase(outer);
}

std::size_t load_one_line_fields(anvil::Host& host) {
    g_box_class = host.data(sym::text_box_class);
    g_field_class = host.data(sym::text_box_field_class);
    g_assign = reinterpret_cast<EngineString* (*)(EngineString*, const char*, std::uint64_t)>(
        host.function(sym::assign_editor_prefix));
    g_string_destroy = reinterpret_cast<void (*)(EngineString*)>(host.function(sym::string_destroy));
    g_row_offset = host.function(sym::editor_row_offset);
    g_update_caret = host.function(sym::paint_editor_ime_rect);
    host.hook(g_rows, sym::editor_rows, rows);
    host.hook(g_draw, sym::draw_editor_text, draw);
    host.hook(g_caret, sym::editor_caret_position, caret_position);
    host.hook(g_anchor, sym::editor_anchor_position, anchor_position);
    return 4;
}

}  // namespace unicode_patch

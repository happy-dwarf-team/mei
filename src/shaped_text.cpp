#include "shaped_text.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <memory>
#include <string>

#include "symbols.gen.hpp"

#include "engine_string.hpp"
#include "glyph_sets.hpp"
#include "shaped_paragraph.hpp"
#include "shaping.hpp"

namespace unicode_patch {
namespace {

using anvil::Cpu;
using eu4unicode::EngineString;

template <class T> T& at(std::uintptr_t address) noexcept { return *reinterpret_cast<T*>(address); }

std::string_view view(const EngineString& s) noexcept { return {s.data(), static_cast<std::size_t>(s.size)}; }

// The font's table of 256 glyphs, its scale, and its virtual functions that measure icons.
constexpr std::uintptr_t kTable = 0x120, kScale = 0x968;
constexpr std::uintptr_t kIconWidth = 0xE8, kSymbolWidth = 0xF0, kFlagWidth = 0xF8;
// The game's width for a text box without one.
constexpr int kDefaultWidth = 320;
// The text of a map label, in the block the straight labels read (0xFD7200), and the block's size.
constexpr std::uintptr_t kLabelText = 0x10;
constexpr std::size_t kLabelSize = 0x30;

// A text given to a routine of the game. The routine reads it until it returns, and it may start
// another before, so the last ones of each thread stay.
struct Given {
    std::shared_ptr<const std::string> text;
    EngineString string{};
    std::array<std::byte, kLabelSize> label{};
};
thread_local std::array<Given, 64> t_given;
thread_local std::size_t t_next = 0;

template <class R, class... Args> R call_virtual(void* font, std::uintptr_t slot, Args... args) {
    auto* const function = *reinterpret_cast<R (**)(void*, Args...)>(*static_cast<std::byte**>(font) + slot);
    return function(font, args...);
}

// What the text is kept under: what it looks like depends on these.
std::string key_of(std::string_view text, float width, float scale, bool formatted, ShapedUse use) {
    std::string key;
    const std::array<std::uint32_t, 3> numbers{std::bit_cast<std::uint32_t>(width), std::bit_cast<std::uint32_t>(scale),
                                               (formatted ? 1u : 0u) | static_cast<std::uint32_t>(use) << 1};
    key.append(reinterpret_cast<const char*>(numbers.data()), sizeof numbers);
    key += text;
    return key;
}

std::shared_ptr<const std::string> shaped(void* font, std::string_view text, float pixels, bool formatted,
                                          ShapedUse use) {
    const auto address = reinterpret_cast<std::uintptr_t>(font);
    const float scale = at<float>(address + kScale);
    if (!std::isfinite(scale) || scale <= 0 || !std::isfinite(pixels) || pixels < 0) return {};
    const auto table = reinterpret_cast<void* const*>(address + kTable);
    const float em = shaped_em(table);
    if (em < 1) return {};
    const float width = pixels / scale;
    return shaped_text(table, key_of(text, width, scale, formatted, use), [&] {
        InlineMetrics metrics;
        metrics.icon = [&](std::string_view name) {
            const std::string terminated(name);
            return static_cast<float>(call_virtual<int, const char*>(font, kIconWidth, terminated.c_str())) / scale;
        };
        if (use != ShapedUse::tooltip) {
            metrics.flag = [&] { return static_cast<float>(call_virtual<int>(font, kFlagWidth)) / scale; };
            // A numbered symbol takes eight GUI units in the game's routines, a currency's its own.
            metrics.symbol = [&](std::string_view command) {
                return (command.front() == '{' ? 8.0f : static_cast<float>(call_virtual<int>(font, kSymbolWidth))) /
                       scale;
            };
        }
        const ShapeRequest request{em, width, scale, formatted, use == ShapedUse::map};
        return shape_text(text, request, metrics, [&](const ShapeToken& token, const std::function<DrawnInk()>& draw) {
            return shaped_token(table, token, draw);
        });
    });
}

// A text box's width less its margins, or 0 (no shaping) when nothing is left of it.
float inner_width(int width, int margin) noexcept {
    return static_cast<float>(std::max<std::int64_t>((width ? width : kDefaultWidth) - 2ll * margin, 0));
}

// A routine that wraps at `pixels`: a width of 0 does not wrap, so a box without room is left alone.
std::uintptr_t wrapped(std::uintptr_t font, std::uintptr_t source, float pixels, bool formatted, ShapedUse use) noexcept {
    if (!(pixels > 0)) return source;
    return reinterpret_cast<std::uintptr_t>(shaped_source(reinterpret_cast<void*>(font),
                                                          reinterpret_cast<const EngineString*>(source), pixels,
                                                          formatted, use));
}

// --- the interface's text routines, where each takes its text ---

// 0x15988E0: mov r12, rdx; mov r14, rcx. The font is in rcx, the text in rdx; the box (its width an
// int at +8), the margin and whether the text has format commands are on the stack.
void main_text(Cpu& c) noexcept {
    const auto box = at<std::uintptr_t>(c.rbp + 0x2380);
    const auto margin = at<int>(c.rbp + 0x2388);
    if (box && margin >= 0)
        c.rdx = wrapped(c.rcx, c.rdx, inner_width(at<int>(box + 8), margin), at<std::uint8_t>(c.rbp + 0x23A0) != 0,
                        ShapedUse::drawn);
    c.r12 = c.rdx;
    c.r14 = c.rcx;
}

// 0x1596660: mov rbx, r8; mov rdi, rcx. The font is in rcx, the text at [rbp+0x21c8], the width at
// [rbp+0x21d8], the margins at [rbp+0x21e8] and the format flag at [rbp+0x2210].
void button_text(Cpu& c) noexcept {
    if (const auto margin = at<std::uintptr_t>(c.rbp + 0x21E8)) {
        auto& source = at<std::uintptr_t>(c.rbp + 0x21C8);
        source = wrapped(c.rcx, source, inner_width(at<int>(c.rbp + 0x21D8), at<int>(margin)),
                         at<std::uint8_t>(c.rbp + 0x2210) != 0, ShapedUse::drawn);
    }
    c.rbx = c.r8;
    c.rdi = c.rcx;
}

// 0x159C600: mov rcx, rdx and a call of the text's data. The font is in r15, the text in rsi and rdx,
// the width at [rbp+0x398], below 0 for a text that does not wrap.
void popup_text(Cpu& c) noexcept {
    const auto width = at<int>(c.rbp + 0x398);
    const auto* source = reinterpret_cast<const EngineString*>(c.rsi);
    if (width)
        source = shaped_source(reinterpret_cast<void*>(c.r15), source, width < 0 ? 0.0f : static_cast<float>(width),
                               true, ShapedUse::tooltip);
    c.rsi = c.rdx = c.rcx = reinterpret_cast<std::uintptr_t>(source);
    c.rax = reinterpret_cast<std::uintptr_t>(source->data());
}

// --- the width and the height of a text ---

anvil::HookOf<sym::measure_paragraph_text> g_width;
anvil::HookOf<sym::measure_paragraph_height> g_height;

int text_width(void* font, const char* text, int length, bool formatted) noexcept {
    constexpr int kLongest = 32000;
    if (font && text) {
        try {
            const auto size = length < 0 ? strnlen(text, kLongest + 1) : static_cast<std::size_t>(length);
            const std::string_view source(text, size);
            if (size <= kLongest && needs_shaping(source, formatted))
                if (const auto tokens = shaped(font, source, 0.0f, formatted, ShapedUse::drawn))
                    return g_width.next(font, tokens->c_str(), static_cast<int>(tokens->size()), formatted);
        } catch (...) {
        }
    }
    return g_width.next(font, text, length, formatted);
}

int text_height(void* font, const void* text, int width, int height, const int* margin, bool formatted) noexcept {
    const void* source = text;
    if (font && text && margin)
        if (const float inner = inner_width(width, margin[0]); inner > 0)
            source = shaped_source(font, static_cast<const EngineString*>(text), inner, formatted, ShapedUse::drawn);
    return g_height.next(font, source, width, height, margin, formatted);
}

// --- the names on the map ---

sym::Types::assign_editor_prefix::Pointer g_assign = nullptr;
std::uintptr_t g_country_gap_skip = 0;
// Whether the country label being made on this thread is shaped.
thread_local bool t_country_shaped = false;

// 0xFD5B70, once the label's text is in upper case: the text at [rbp+0xb0], the font at +0x30 of
// [rbp+0x240]. The game keeps 45 bytes of a name, which may end inside a character.
void country_text(Cpu& c) noexcept {
    auto* const source = reinterpret_cast<EngineString*>(c.rbp + 0xB0);
    auto* const font = at<void*>(at<std::uintptr_t>(c.rbp + 0x240) + 0x30);
    if (const auto whole = whole_characters(view(*source)); whole.size() < source->size) {
        const std::string kept(whole);
        g_assign(source, kept.data(), kept.size());
    }
    const auto* text = shaped_source(font, source, 0.0f, false, ShapedUse::map);
    t_country_shaped = text != source;
    if (t_country_shaped) g_assign(source, text->data(), text->size);
    at<std::uint64_t>(c.rbp + 0xF8) = 0;
    at<std::uint64_t>(c.rbp + 0x20) = 0;
}

// comiss xmm12, xmm1; jbe skip: whether the label's letters are spread along its territory, which
// would break joined ones apart.
void country_gap(Cpu& c) noexcept {
    if (t_country_shaped || !(c.xmm[12].f32[0] > c.xmm[1].f32[0])) c.rip = g_country_gap_skip;
}

// 0xFD7200: movsxd r8, dword ptr [rbx+0x20]; mov edi, r13d. The font is in r12, the label in rbx.
void province_text(Cpu& c) noexcept {
    const auto* source = reinterpret_cast<const EngineString*>(c.rbx + kLabelText);
    const auto* text = shaped_source(reinterpret_cast<void*>(c.r12), source, 0.0f, false, ShapedUse::map);
    if (text != source) {
        // The text shaped_source gave is in this thread's last entry.
        auto& label = t_given[(t_next + t_given.size() - 1) % t_given.size()].label;
        std::memcpy(label.data(), reinterpret_cast<const void*>(c.rbx), label.size());
        std::memcpy(label.data() + kLabelText, text, sizeof *text);
        c.rbx = reinterpret_cast<std::uintptr_t>(label.data());
    }
    c.r8 = static_cast<std::uint64_t>(static_cast<std::int64_t>(at<std::int32_t>(c.rbx + 0x20)));
    c.rdi = static_cast<std::uint32_t>(c.r13);
}

}  // namespace

const EngineString* shaped_source(void* font, const EngineString* source, float pixels, bool formatted,
                                  ShapedUse use) noexcept {
    if (!font || !source || !source->size) return source;
    try {
        const auto text = view(*source);
        if (!needs_shaping(text, formatted)) return source;
        auto tokens = shaped(font, text, pixels, formatted, use);
        if (!tokens) return source;
        auto& given = t_given[t_next++ % t_given.size()];
        given.text = std::move(tokens);
        given.string.storage.pointer = given.text->c_str();
        given.string.size = given.text->size();
        given.string.capacity = std::max<std::uint64_t>(given.text->size(), 16);
        return &given.string;
    } catch (...) {
        return source;
    }
}

std::shared_ptr<const eu4unicode::ShapedParagraph> shaped_line(void* font, std::string_view text, bool formatted,
                                                               float& scale) noexcept {
    // The last one: a field asks for its caret at every frame.
    struct Last {
        std::string text;
        int em = 0;
        std::shared_ptr<const eu4unicode::ShapedParagraph> paragraph;
    };
    thread_local Last last;
    if (!g_assign || !font || !needs_shaping(text, formatted)) return {};
    try {
        const auto address = reinterpret_cast<std::uintptr_t>(font);
        scale = at<float>(address + kScale);
        const auto em = shaped_size(text, shaped_em(reinterpret_cast<void* const*>(address + kTable)));
        if (em < 1 || !std::isfinite(scale) || scale <= 0) return {};
        if (last.em != em || last.text != text) {
            last = {};
            auto paragraph = std::make_shared<const eu4unicode::ShapedParagraph>(text, em, 32767.0f, false);
            if (!paragraph->missing_glyphs()) last.paragraph = std::move(paragraph);
            last.text = text;
            last.em = em;
        }
        return last.paragraph;
    } catch (...) {
        return {};
    }
}

std::size_t load_shaped_text(anvil::Host& host, std::vector<anvil::Change>& changes) {
    g_assign = host.function(sym::assign_editor_prefix);
    g_country_gap_skip = reinterpret_cast<std::uintptr_t>(host.address(sym::country_gap_skip));
    const auto start = changes.size();
    changes.push_back(host.replace_block(sym::main_geometry_entry_block, main_text));
    changes.push_back(host.replace_block(sym::button_geometry_entry_block, button_text));
    changes.push_back(host.replace_block(sym::popup_entry_block, popup_text));
    changes.push_back(host.replace_block(sym::country_shape_block, country_text));
    changes.push_back(host.replace_block(sym::country_shape_gap_block, country_gap));
    changes.push_back(host.replace_block(sym::province_shape_block, province_text));
    host.hook(g_width, sym::measure_paragraph_text, text_width);
    host.hook(g_height, sym::measure_paragraph_height, text_height);
    return changes.size() - start + 2;
}

}  // namespace unicode_patch

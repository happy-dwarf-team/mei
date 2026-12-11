// The original's per-glyph text blocks (text_hooks.asm, layout_hooks.asm,
// popup_hooks.asm) as
// Anvil block replacements. Each callback does what the original's MASM stub
// does with the registers, flags and continuation, with the decoding of
// text_drawing.cpp. Offsets like [rsp+138h] in a stub address its own frame,
// 0xF0 below the game's stack pointer (SAVE_CONTEXT), so [rsp+138h] is the
// game's rsp+48h.
//
// Not ported: the blocks that only serve the original's own glyphs (shaped
// paragraphs, atlas pages and kerning above U+00FF). With the game's fonts no
// glyph index is above 0xFF (text_drawing.hpp), so the game's own code at those
// places does what the stubs' native paths do. The line break blocks are ported:
// without them a Chinese paragraph has no place to wrap.
#include "text_blocks.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <format>
#include <optional>

#include <windows.h>

#include "symbols.gen.hpp"

#include "engine_string.hpp"
#include "formatted_text.hpp"
#include "font_files.hpp"
#include "fonts.hpp"
#include "glyph_pages.hpp"
#include "glyph_sets.hpp"
#include "text_drawing.hpp"
#include "sharp_text.hpp"
#include "text_pixels.hpp"

namespace unicode_patch {

namespace {

using anvil::Cpu;
using eu4unicode::EngineString;

constexpr std::uintptr_t kCarry = 0x1, kParity = 0x4, kAdjust = 0x10, kZero = 0x40, kSign = 0x80, kOverflow = 0x800;
constexpr std::uintptr_t kArithmetic = kCarry | kParity | kAdjust | kZero | kSign | kOverflow;

bool even_parity(std::uint8_t value) noexcept {
    value ^= value >> 4;
    value ^= value >> 2;
    value ^= value >> 1;
    return (value & 1) == 0;
}

// The flags of `test value, value` on a 64-bit register.
void test_flags(Cpu& cpu, std::uint64_t value) noexcept {
    cpu.rflags &= ~kArithmetic;
    if (value == 0) cpu.rflags |= kZero;
    if (value >> 63) cpu.rflags |= kSign;
    if (even_parity(static_cast<std::uint8_t>(value))) cpu.rflags |= kParity;
}

// The flags of `cmp a, b` on 8 or 32 bits.
template <class T> void compare_flags(Cpu& cpu, T a, T b) noexcept {
    constexpr int top = sizeof(T) * 8 - 1;
    const T result = static_cast<T>(a - b);
    cpu.rflags &= ~kArithmetic;
    if (a < b) cpu.rflags |= kCarry;
    if (result == 0) cpu.rflags |= kZero;
    if ((result >> top) & 1) cpu.rflags |= kSign;
    if ((((a ^ b) & (a ^ result)) >> top) & 1) cpu.rflags |= kOverflow;
    if ((a ^ b ^ result) & 0x10) cpu.rflags |= kAdjust;
    if (even_parity(static_cast<std::uint8_t>(result))) cpu.rflags |= kParity;
}

template <class T> T& at(std::uintptr_t address) noexcept { return *reinterpret_cast<T*>(address); }
const char* text(std::uintptr_t address) noexcept { return reinterpret_cast<const char*>(address); }
// A 32-bit register write, which clears the upper half.
std::uintptr_t low(std::uint64_t value) noexcept { return static_cast<std::uint32_t>(value); }
// movss xmm, dword ptr [address]
void load_float(AnvilXmm& xmm, std::uintptr_t address) noexcept {
    xmm = {};
    xmm.u32[0] = at<std::uint32_t>(address);
}
// The game's own glyph lookup: the font's table of 256 glyph pointers.
// The glyph of a character: the font's own record above U+00FF when the font
// loader stored one (the original's find_supplementary_glyph, without its
// paragraph and atlas glyphs), else one drawn from a system font onto the font's
// page (glyph_pages.hpp), else the game's table of 256 glyph pointers.
std::uintptr_t glyph(std::uintptr_t table, const Glyph& g) noexcept {
    if (g.scalar > 0xFF) {
        const auto fonts_table = reinterpret_cast<void* const*>(table);
        if (const auto* own = find_glyph(fonts_table, g.scalar)) return reinterpret_cast<std::uintptr_t>(own);
        // A Latin letter with a plain form keeps it, in the font's own look.
        if (!plain_letter(g.scalar))
            if (const auto* drawn = draw_glyph(fonts_table, g.scalar)) return reinterpret_cast<std::uintptr_t>(drawn);
    }
    const auto native = at<std::uintptr_t>(table + g.index * 8);
    // A font without this glyph (Mei 0.9's atlases had no Š, š, Ž, ž or Ÿ) draws its plain
    // letter, as the game's own conversion to Windows-1252 would have written it.
    if (native == 0)
        if (const auto plain = plain_letter(g.scalar)) return at<std::uintptr_t>(table + plain * 8);
    return native;
}
// A UTF-8 '£' (C2 A3), the icon delimiter.
bool icon_tail(std::uintptr_t address) noexcept {
    return at<std::uint8_t>(address) == 0xC2 && at<std::uint8_t>(address + 1) == 0xA3;
}
std::string_view engine_text(std::uintptr_t address) noexcept {
    const auto& s = at<const EngineString>(address);
    return {s.data(), static_cast<std::size_t>(s.size)};
}

struct Natives {
    std::uint8_t* copy_buffer;
    char* (*repeat_text)(void* target, std::uint64_t count, std::uint8_t character);
    void* (*append_text)(void* target, const char* text, std::uint64_t size);
    std::uintptr_t main_measure_entry, main_plain_entry, button_plain_entry, button_draw_plain_entry,
        bitmap_plain_entry, button_loop, button_end, alternate_end, alternate_plain_entry, popup_plain_entry,
        popup_draw_plain_entry, font_allocate, font_duplicate, font_initialize, font_next, font_skip,
        map_fit_plain_entry, map_justify_single_return, wrap_branch, button_wrap_branch, popup_advance_entry, map_fit_wrap_skip;
    void* (*engine_new)(std::uint64_t size);
} g;

// Where the text a routine lays out may break (line_breaks), set at its first character.
// Per thread, as the original's: a shared_ptr assigned on two threads at once frees twice.
thread_local std::shared_ptr<const eu4unicode::FormattedText> g_main_breaks, g_button_breaks, g_popup_breaks, g_fit_breaks;

// --- the main text routine (0x15988E0) ---

void main_copy(Cpu& c) noexcept {
    if (static_cast<std::uint32_t>(c.rdi) == 0)
        g_main_breaks = line_breaks({text(at<std::uintptr_t>(c.rbp - 8)), at<std::uint64_t>(c.r12 + 0x10)});
    c.r9 = static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(c.rdi))) + at<std::uint64_t>(c.rbp - 8);
    c.rdx = at<std::uint64_t>(c.rbp - 8);
    c.rcx = static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(c.rsi)));
    c.r11 = reinterpret_cast<std::uintptr_t>(g.copy_buffer);
    const std::uint64_t remaining = at<std::uint64_t>(c.r12 + 0x10) - c.rdi;
    const std::uint32_t available = 0x7D00u - static_cast<std::uint32_t>(c.rsi);
    const auto glyph_copy = copy_glyph(text(c.r9), remaining, reinterpret_cast<char*>(c.r11 + c.rsi), available);
    c.rdi = low(c.rdi + glyph_copy.extra);
    c.rsi = low(c.rsi + glyph_copy.extra + 1);
    c.r9 += glyph_copy.extra;
    c.rax = glyph_copy.index;
    // The game's code after this block reads the byte at r9, the character's last.
    if (glyph_copy.index > 0xFF || !reaches_format_check(glyph_copy)) c.rip = g.main_measure_entry;
}

void main_measure(Cpu& c) noexcept {
    c.rax = text_state().last_index;
    c.rcx = glyph(c.r14 + 0x120, Glyph{text_state().last_index, 0, text_state().last_scalar});
    at<std::uintptr_t>(c.rbp) = c.rcx;
    test_flags(c, c.rcx);
}

void main_format(Cpu& c) noexcept {
    c.r8 = c.rcx + c.r9;
    const auto f = format_glyph(text(c.r8));
    if (f.index > 0xFF) {
        c.rip = g.main_plain_entry;
        return;
    }
    c.r15 = low(c.r15 + f.extra);
    c.rcx += f.extra;
    c.r8 += f.extra;
    c.rax = f.index;
    compare_flags<std::uint8_t>(c, static_cast<std::uint8_t>(f.index), 0xA7);
}

void main_icon_copy(Cpu& c) noexcept {
    if (icon_tail(c.r9)) {
        at<std::uint8_t>(c.r8) = 0xA3;
        c.rdi = low(c.rdi + 1);
        c.rsi = low(c.rsi + 1);
    }
    at<std::uint8_t>(c.rbp + c.rdx + 0x1D0) = 0;
}

void main_icon_draw(Cpu& c) noexcept {
    if (icon_tail(c.r8)) c.r15 = low(c.r15 + 1);
    at<std::uint8_t>(c.rbp + c.rcx + 0x1D0) = 0;
}

// The game ends a line after a glyph whose height field (+6) is 0, a space, and moves
// the glyphs after it to the next line; with Unicode's rules, also after any glyph where
// they allow a break after it (wrap_after). RDI is the glyph's last byte. The original
// asks before a character above U+00FF, which left 「 last on a line and put 」 and ，
// first on the next.
void main_wrap(Cpu& c) noexcept {
    const auto height = at<std::uint16_t>(c.rcx + 6);
    compare_flags<std::uint16_t>(c, height, 0);
    const bool allow = wrap_after(g_main_breaks.get(), static_cast<std::uint32_t>(c.rdi) + 1, height == 0);
    if (!allow) {
        c.rip = g.wrap_branch;
        return;
    }
    c.rax = low(c.rbx + c.rbx);
    c.xmm[1] = {};
    c.xmm[1].u32[0] = static_cast<std::uint32_t>(c.rax);
}

void main_draw(Cpu& c) noexcept {
    const auto d = decode_glyph(text(c.rcx + c.r9));
    c.r15 = low(c.r15 + d.extra);
    c.r8 = d.index;
    load_float(c.xmm[3], c.r14 + 0x968);
    c.rdx = glyph(c.r14 + 0x120, d);
    test_flags(c, c.rdx);
}

// --- the button text routine (0x1596660) ---

void button_copy(Cpu& c) noexcept {
    if (static_cast<std::uint32_t>(c.r14) == 0) g_button_breaks = line_breaks(engine_text(c.rbp - 0x38));
    const char* source = text(c.rax + c.rbx);
    const auto d = decode_glyph(source);
    text_state().button_extra = d.extra;
    text_state().button_scalar = d.scalar;
    const std::uint64_t size = d.extra + 1;
    char* destination = g.repeat_text(reinterpret_cast<void*>(c.rsp + 0x48), size, static_cast<std::uint8_t>(*source));
    std::memcpy(destination, source, size);
    c.rax = reinterpret_cast<std::uintptr_t>(destination);
}

void button_format(Cpu& c) noexcept {
    c.rax = c.r15 >= 0x10 ? c.r12 : c.rbp - 0x38;
    const auto f = format_glyph(text(c.rax + c.rbx));
    if (f.index > 0xFF) {
        c.rip = g.button_plain_entry;
        return;
    }
    c.r14 = low(c.r14 + f.extra);
    c.rbx += f.extra;
    if (f.extra) text_state().button_extra = 0;
    compare_flags<std::uint8_t>(c, at<std::uint8_t>(c.rbx + c.rax), 0xA7);
}

void button_icon_copy(Cpu& c) noexcept {
    std::uintptr_t source = c.rbp - 0x38;
    if (at<std::uint64_t>(c.rbp - 0x20) >= 0x10) source = at<std::uintptr_t>(source);
    source += c.r14;
    if (icon_tail(source)) {
        g.append_text(reinterpret_cast<void*>(c.rsp + 0x78), text(source + 1), 1);
        c.r14 = low(c.r14 + 1);
    }
    at<std::uint8_t>(c.rbp + c.rdx + 0xA0) = 0;
}

void button_measure(Cpu& c) noexcept {
    c.r9 = low(c.r14);
    const auto d = decode_glyph(text(c.r9 + c.rax));
    c.r9 += d.extra;
    c.rax = d.index;
    c.r11 = glyph(c.rcx, d);
    test_flags(c, c.r11);
}

void button_advance(Cpu& c) noexcept {
    c.r14 = low(c.r14 + text_state().button_extra + 1);
    const auto bound = at<std::int32_t>(c.rbp - 0x28);
    compare_flags<std::uint32_t>(c, static_cast<std::uint32_t>(c.r14), static_cast<std::uint32_t>(bound));
    if (static_cast<std::int32_t>(c.r14) < bound) {
        c.rip = g.button_loop;
        return;
    }
    c.r15 = at<std::uint32_t>(c.rbp + 0x21C8);
    c.rip = g.button_end;
}

// As main_wrap; R14 is the glyph's first byte until the advance block.
void button_wrap(Cpu& c) noexcept {
    const auto height = at<std::uint16_t>(c.r11 + 6);
    compare_flags<std::uint16_t>(c, height, 0);
    const auto end = static_cast<std::uint32_t>(c.r14) + text_state().button_extra + 1;
    if (!wrap_after(g_button_breaks.get(), end, height == 0)) c.rip = g.button_wrap_branch;
}

void button_draw_format(Cpu& c) noexcept {
    const std::uintptr_t base = c.r12 >= 0x10 ? c.r13 : c.rbp - 0x60;
    c.rax = base;
    c.rcx = low(c.r15);
    const auto f = format_glyph(text(c.rcx + base));
    if (f.index > 0xFF) {
        c.rip = g.button_draw_plain_entry;
        return;
    }
    c.r15 = low(c.r15 + f.extra);
    c.rcx += f.extra;
    compare_flags<std::uint8_t>(c, at<std::uint8_t>(base + c.rcx), 0xA7);
    c.rax = c.rbp - 0x60;
}

void button_icon_draw(Cpu& c) noexcept {
    c.rax = c.r12 >= 0x10 ? c.r13 : c.rbp - 0x60;
    if (icon_tail(c.rax + c.r15)) c.r15 = low(c.r15 + 1);
    at<std::uint8_t>(c.rbp + c.rdx + 0xA0) = 0;
}

void button_draw(Cpu& c) noexcept {
    c.rcx = low(c.r15);
    const auto d = decode_glyph(text(c.rcx + c.rax));
    c.r15 = low(c.r15 + d.extra);
    c.rax = d.index;
    load_float(c.xmm[11], c.rdx + 0x848);
    c.r8 = glyph(c.rdx, d);
    at<std::uintptr_t>(c.rbp + 0x58) = c.r8;
    test_flags(c, c.r8);
}

// --- the text width routines (0x159B470, 0x159B7C0, 0x159EC30, 0x159F510) and
// the input limit of the main routine ---

void text_limit(Cpu& c) noexcept {
    c.r15 = low(bounded_text_length({text(c.rdi), static_cast<std::uint32_t>(c.r15)}));
    c.rax = 0x7D00;
}

void bitmap_format(Cpu& c) noexcept {
    c.r9 = at<std::uint64_t>(c.rbx + 0x18);
    c.rcx = c.r9 >= 0x10 ? at<std::uintptr_t>(c.rbx) : c.rbx;
    const auto f = format_glyph(text(c.rcx + c.rdi));
    if (f.index > 0xFF) {
        c.rip = g.bitmap_plain_entry;
        return;
    }
    c.rdi = low(c.rdi + f.extra);
    compare_flags<std::uint8_t>(c, at<std::uint8_t>(c.rdi + c.rcx), 0xA7);
}

void bitmap_icon_end(Cpu& c) noexcept {
    // RDX still addresses the source string at this loop exit.
    if (icon_tail(c.rdx + c.rdi)) c.rdi = low(c.rdi + 1);
    c.rax = at<std::uintptr_t>(c.r14);
    c.rdx = c.rsp + 0x20;
    at<std::uint8_t>(c.rsp + c.rcx + 0x20) = 0;
}

void bitmap_measure(Cpu& c) noexcept {
    const auto d = decode_glyph(text(c.rdi + c.rax));
    c.rdi = low(c.rdi + d.extra);
    if (d.extra) c.xmm[6] = {};
    c.rax = d.index;
    c.rcx = glyph(c.r14 + 0x120, d);
    test_flags(c, c.rcx);
}

void bitmap_split(Cpu& c) noexcept {
    const auto d = decode_glyph(text(c.rdx + c.rax));
    c.rax = d.index;
    load_float(c.xmm[6], c.r14 + 0x848);
    c.r15 = glyph(c.r14, d);
    test_flags(c, c.r15);
}

void bitmap_advance(Cpu& c) noexcept {
    c.rdi = low(next_glyph(engine_text(c.rbx), static_cast<std::uint32_t>(c.rdi)));
    c.rdx = c.rdi;
    c.r10 = at<std::uint32_t>(c.rbx + 0x10);
    compare_flags<std::uint32_t>(c, static_cast<std::uint32_t>(c.rdi), static_cast<std::uint32_t>(c.r10));
}

void split_format(Cpu& c) noexcept {
    c.r9 = at<std::uint64_t>(c.rbx + 0x18);
    c.rcx = c.r9 >= 0x10 ? at<std::uintptr_t>(c.rbx) : c.rbx;
    const auto f = format_glyph(text(c.rcx + c.rdx));
    c.rdi = low(c.rdi + f.extra);
    c.rdx += f.extra;
}

void list_format(Cpu& c) noexcept {
    c.r8 = at<std::uint64_t>(c.rdi + 0x18);
    c.rcx = c.r8 >= 0x10 ? at<std::uintptr_t>(c.rdi) : c.rdi;
    const auto f = format_glyph(text(c.rcx + c.rsi));
    c.rbx = low(c.rbx + f.extra);
    c.rsi = low(c.rsi + f.extra);
}

void list_measure(Cpu& c) noexcept {
    const auto d = decode_glyph(text(c.rax + c.rdx));
    c.rax = d.index;
    c.r8 = at<std::uintptr_t>(c.rbp - 0x48);
    load_float(c.xmm[6], c.r8 + 0x848);
    c.r12 = glyph(c.r8, d);
    test_flags(c, c.r12);
}

void list_advance(Cpu& c) noexcept {
    c.rbx = low(next_glyph(engine_text(c.rdi), static_cast<std::uint32_t>(c.rbx)));
    c.rsi = c.rbx;
    c.rcx = at<std::uint32_t>(c.rdi + 0x10);
    c.r9 = at<std::uint8_t>(c.rbp + 0x148);
}

void alternate_format(Cpu& c) noexcept {
    Glyph f{};
    if (!format_layout_glyph({text(c.rbx + c.rbp), static_cast<std::size_t>(c.r12 - c.rbx)}, f)) {
        c.rip = g.alternate_end;
        return;
    }
    if (f.index > 0xFF) {
        c.rip = g.alternate_plain_entry;
        return;
    }
    c.rbx += f.extra;
    c.rdi = low(c.rdi + f.extra);
    c.rax = f.index;
    compare_flags<std::uint8_t>(c, static_cast<std::uint8_t>(f.index), 0xA7);
}

void alternate_measure(Cpu& c) noexcept {
    Glyph d{};
    if (!layout_glyph({text(c.rbx + c.rbp), static_cast<std::size_t>(c.r12 - c.rbx)}, d)) {
        c.rip = g.alternate_end;
        return;
    }
    c.rbx += d.extra;
    c.rdi = low(c.rdi + d.extra);
    c.rdx = d.index;
    c.rcx = c.r15 + 0x120;
    c.r11 = glyph(c.rcx, d);
    test_flags(c, c.r11);
}

void alternate_advance(Cpu& c) noexcept {
    const auto next = next_glyph({text(c.rbp), static_cast<std::size_t>(c.r12)}, c.rbx);
    c.rdi = low(next);
    c.rbx = next;
}

// --- the tooltip routine (0x159C600) ---

// copy_popup_scalar: the character at `source` as a new string at `target`.
Glyph copy_popup_glyph(std::uintptr_t target, const char* source) noexcept {
    auto& s = at<EngineString>(target);
    s = {};
    s.capacity = 15;
    const auto d = decode_glyph(source);
    const std::uint64_t size = d.extra + 1;
    char* destination = g.repeat_text(&s, size, static_cast<std::uint8_t>(*source));
    std::memcpy(destination, source, size);
    return d;
}

void popup_copy(Cpu& c) noexcept {
    if (static_cast<std::uint32_t>(c.rdi) == 0) g_popup_breaks = line_breaks(engine_text(c.rsi));
    copy_popup_glyph(c.rbp + 0x50, text(c.rax + c.rdi));
}

// A space wraps as in the game; any other glyph where the rules allow a break after it.
void popup_wrap(Cpu& c) noexcept {
    const auto width = at<std::uint16_t>(c.r12 + 6);
    compare_flags<std::uint16_t>(c, width, 0);
    if (width != 0 && !line_before(g_popup_breaks.get(), static_cast<std::uint32_t>(c.rdi) + 1))
        c.rip = g.popup_advance_entry;
}

void popup_color_copy(Cpu& c) noexcept {
    const auto d = copy_popup_glyph(c.rbp + 0x50, text(c.rax + c.rdi));
    c.rdi = low(c.rdi + d.extra);
}

void popup_icon_copy(Cpu& c) noexcept {
    const auto d = copy_popup_glyph(c.rbp + 0x50, text(c.rax + c.rdi));
    c.rbx = d.index;
    c.rdi = low(c.rdi + d.extra);
}

void popup_format(Cpu& c) noexcept {
    c.rax = at<std::uint64_t>(c.rsi + 0x18) >= 0x10 ? at<std::uintptr_t>(c.rsi) : c.rsi;
    const auto f = format_glyph(text(c.rax + c.rdi));
    if (f.index > 0xFF) {
        c.rip = g.popup_plain_entry;
        return;
    }
    c.rdi = low(c.rdi + f.extra);
    c.rcx = c.rsi;
    compare_flags<std::uint8_t>(c, at<std::uint8_t>(c.rax + c.rdi), 0xA7);
}

void popup_measure(Cpu& c) noexcept {
    const auto d = decode_glyph(text(c.rax + c.rdi));
    c.rdi = low(c.rdi + d.extra);
    c.rax = d.index;
    c.r12 = glyph(c.r15 + 0x120, d);
    test_flags(c, c.r12);
}

void popup_advance(Cpu& c) noexcept {
    c.rdi = low(next_glyph(engine_text(c.rsi), static_cast<std::uint32_t>(c.rdi)));
    compare_flags<std::uint32_t>(c, static_cast<std::uint32_t>(c.rdi), at<std::uint32_t>(c.rsi + 0x10));
}

void popup_draw_format(Cpu& c) noexcept {
    c.rax = c.r8 >= 0x10 ? c.r9 : c.rsp + 0x60;
    const auto f = format_glyph(text(c.rax + c.rsi));
    if (f.index > 0xFF) {
        c.rip = g.popup_draw_plain_entry;
        return;
    }
    c.rsi = low(c.rsi + f.extra);
    compare_flags<std::uint8_t>(c, at<std::uint8_t>(c.rax + c.rsi), 0xA7);
    c.rax = c.rsp + 0x60;
}

void popup_draw(Cpu& c) noexcept {
    const auto d = decode_glyph(text(c.rax + c.rsi));
    c.rsi = low(c.rsi + d.extra);
    c.rax = d.index;
    c.r13 = glyph(c.r15 + 0x120, d);
    test_flags(c, c.r13);
}

void popup_icon_end(Cpu& c) noexcept {
    c.rax = c.r8 >= 0x10 ? c.r9 : c.rsp + 0x60;
    if (icon_tail(c.rax + c.rsi)) c.rsi = low(c.rsi + 1);
    at<std::uint8_t>(c.rbp + c.rdx - 0x70) = 0;
}

// --- the map labels (map_hooks.asm): province labels 0x159DA60, the label fit
// 0x159E510, country labels along their curve 0xFD3850 and their letter spacing
// and glyph count 0xFD5B70, straight labels 0xFD7200, and the upper and lower case
// of label text ---
// The original's shaping of whole labels, its atlas page tags, line breaks and
// kerning for characters above U+00FF are not ported, as for the UI text.

void map_copy(Cpu& c) noexcept {
    const char* source = text(c.r15 + c.rax);
    const auto d = decode_glyph(source);
    const std::uint64_t size = d.extra + 1;
    char* destination = g.repeat_text(reinterpret_cast<void*>(c.rsp + 0x58), size, static_cast<std::uint8_t>(*source));
    std::memcpy(destination, source, size);
    c.rax = reinterpret_cast<std::uintptr_t>(destination);
}

void map_measure(Cpu& c) noexcept {
    const auto d = decode_glyph(text(c.r15 + c.rax));
    c.r14 = low(c.r14 + d.extra);
    c.r15 += d.extra;
    c.rax = d.index;
    c.r11 = glyph(c.r9 + 0x120, d);
    test_flags(c, c.r11);
}

void map_draw(Cpu& c) noexcept {
    at<std::uint32_t>(c.rbp - 0x60) = c.xmm[3].u32[0];
    const auto d = decode_glyph(text(c.r9 + c.rax));
    c.r11 += d.extra;
    c.r9 += d.extra;
    c.rax = d.index;
    c.rdx = glyph(c.r15, d);
    test_flags(c, c.rdx);
}

void map_fit_format(Cpu& c) noexcept {
    c.r8 = at<std::uint64_t>(c.rbx + 0x18);
    c.rax = c.r8 >= 0x10 ? at<std::uintptr_t>(c.rbx) : c.rbx;
    c.rdx = low(c.rdi);
    const auto f = format_glyph(text(c.rax + c.rdx));
    if (f.index > 0xFF) {
        c.rip = g.map_fit_plain_entry;
        return;
    }
    c.rdi = low(c.rdi + f.extra);
    c.rdx = low(c.rdi);
}

// 0x159E510 measures a text box's text, and the event window takes the height of its
// description from it. It ends a line only after a space, and a line that grows too wide
// at another glyph starts the next one with the width since the last space: in Chinese,
// which has no spaces, the paragraph so far, so the next glyph ended a line again and every
// line counted twice. As in the drawing routine, a line may also end after a glyph where
// Unicode's rules allow a break (the original's map_fit_begin_hook and map_fit_wrap_hook).

// The loop's set-up, then where the text may break.
void map_fit_begin(Cpu& c) noexcept {
    c.r15 = low(c.rcx);
    c.rsi = low(c.r12);
    c.rdi = low(c.r12);
    c.r9 = at<std::uint32_t>(c.rbx + 0x10);
    g_fit_breaks = line_breaks(engine_text(c.rbx));
}

// XMM0 is the glyph's height field, scaled by XMM1 below; 0 (XMM8) is a space. RDI is the
// glyph's last byte.
void map_fit_wrap(Cpu& c) noexcept {
    for (int i = 0; i < 4; ++i) {
        const auto value = static_cast<std::int32_t>(c.xmm[0].u32[i]);
        c.xmm[0].f32[i] = static_cast<float>(value);
    }
    c.xmm[0].f32[0] *= c.xmm[1].f32[0];
    const bool space = c.xmm[0].f32[0] == c.xmm[8].f32[0];
    if (!wrap_after(g_fit_breaks.get(), static_cast<std::uint32_t>(c.rdi) + 1, space)) c.rip = g.map_fit_wrap_skip;
}

void map_fit_measure(Cpu& c) noexcept {
    const auto d = decode_glyph(text(c.rax + c.rdx));
    c.rdi = low(c.rdi + d.extra);
    c.rdx += d.extra;
    c.rax = d.index;
    c.r11 = glyph(c.r13 + 0x120, d);
    load_float(c.xmm[1], c.r13 + 0x968);
    test_flags(c, c.r11);
}

void map_fit_icon_end(Cpu& c) noexcept {
    c.rax = at<std::uint64_t>(c.rbx + 0x18) >= 0x10 ? at<std::uintptr_t>(c.rbx) : c.rbx;
    if (icon_tail(c.rax + c.rdi)) c.rdi = low(c.rdi + 1);
    at<std::uint8_t>(c.rsp + c.rcx + 0x40) = static_cast<std::uint8_t>(c.r12);
    c.rax = at<std::uintptr_t>(c.r13);
    c.rdx = c.rsp + 0x40;
    c.rcx = c.r13;
}

void map_vertex_count(Cpu& c) noexcept {
    c.rax = c.r9 >= 0x10 ? at<std::uintptr_t>(c.rbx + 0x10) : c.rbx + 0x10;
    const auto d = decode_glyph(text(c.rcx + c.rax));
    c.rcx += d.extra;
    c.rax = d.index;
    c.rdx = glyph(c.r12 + 0x120, d);
}

void map_justify_draw(Cpu& c) noexcept {
    const auto d = decode_glyph(text(c.rcx + c.rax));
    c.rax = d.index;
    at<std::uint8_t>(c.rbp + 0x808) = static_cast<std::uint8_t>(d.index);
    load_float(c.xmm[12], c.rdx + 0x848);
    c.r14 = glyph(c.rdx, d);
    test_flags(c, c.r14);
}

// The letter spacing of a country label divides by its characters, not its bytes.
void map_justify_count(Cpu& c) noexcept {
    c.rax = glyph_count(engine_text(c.rdi));
    c.rcx = at<std::uint64_t>(c.rdi + 0x10);
    at<std::uint64_t>(c.rbp + 0x168) = c.rax;
    c.rax = low(c.rax - 2);
}

void map_justify_measure(Cpu& c) noexcept {
    const auto count = at<std::uint64_t>(c.rbp + 0x168);
    if (count <= 1) {  // the native spacing of a single character, set to 1
        c.rip = g.map_justify_single_return;
        return;
    }
    c.rax = low(count - 1);
    c.xmm[6] = {};
    c.xmm[6].f32[0] = static_cast<float>(static_cast<std::int32_t>(c.rsi));
    c.xmm[1] = {};
    c.xmm[1].u32[0] = static_cast<std::uint32_t>(c.rax);
}

void map_justify_advance(Cpu& c) noexcept {
    c.rcx += glyph_size(engine_text(c.rdi), c.rcx);
    c.rsi = low(c.rsi + 1);
    at<std::uint32_t>(c.rbp + 0x7E8) = static_cast<std::uint32_t>(c.rsi);
    at<std::uint64_t>(c.rbp + 0x118) = c.rcx;
}

// A label of one character stands upright. The curve turns each glyph to its direction
// at the glyph's place along it, from 0 to 1, and a single glyph takes 1, the curve's
// end, where the curve may hook back: a one-character Chinese country name lay on its
// side or upside down. Here the glyph's direction, two floats at [rbp], has just been
// normalized; a label of one character (map_justify_count) gets (1, 0), along the map's
// x axis. Mei's own block: the original leaves the curve's direction alone.
void map_upright(Cpu& c) noexcept {
    if (at<std::uint64_t>(c.rbp + 0x168) == 1) {
        at<float>(c.rbp) = 1.0f;
        at<float>(c.rbp + 4) = 0.0f;
    }
    c.rdx = c.rbp;
    c.rcx = c.rbp + 0x320;
}

// The map name size setting, as a factor of the game's own scale (Mei's own blocks).
float g_map_name_scale = 1.0f;

// A country label's scale (xmm12 in 0xFD5B70) once the game fitted it to its territory
// and rounded it to one of its steps: from here it centres the label and builds its mesh.
void map_curved_scale(Cpu& c) noexcept {
    c.xmm[12].f32[0] *= g_map_name_scale;
    c.rax = at<std::uint64_t>(c.r12 + 0x30);
    at<std::uint64_t>(c.rdi) = c.rax;
}

// A straight label's scale in 0xFD7200, which it passes to the mesh builder 0x159DA60.
void map_straight_scale(Cpu& c) noexcept {
    load_float(c.xmm[2], c.rax + 0x6B0);
    c.xmm[2].f32[0] *= g_map_name_scale;
}

void map_adjust_copy(Cpu& c) noexcept {
    c.rax = c.r13 >= 0x10 ? c.rsi : c.rbp + 0x90;
    const std::uint64_t remaining = at<std::uint64_t>(c.rbp + 0xA0) - c.rbx;
    const auto d = copy_glyph(text(c.rax + c.rbx), remaining, reinterpret_cast<char*>(c.rbp), 4);
    c.rbx += d.extra;
    c.r8 = d.extra + 1;
}

void map_adjust_glyph(Cpu& c) noexcept {
    c.rax = c.r13 >= 0x10 ? c.rsi : c.rbp + 0x90;
    const auto d = decode_glyph(text(c.rcx + c.rax));
    c.rcx += d.extra;
    c.rax = d.index;
    c.rdx = glyph(c.r14, d);
}

void map_adjust_gap_end(Cpu& c) noexcept {
    c.rax = last_glyph_offset(engine_text(c.rbp + 0x90));
    c.r12 = c.rax;
}

void map_adjust_last(Cpu& c) noexcept {
    const auto source = engine_text(c.rbp + 0x90);
    const auto offset = last_glyph_offset(source);
    const auto size = source.size() - offset;
    auto* destination = reinterpret_cast<char*>(c.rbp);
    if (size) std::memcpy(destination, source.data() + offset, size);
    destination[size] = 0;
    c.r8 = size;
}

// Upper and lower case of ASCII letters only: the C runtime's byte-wise case
// change would alter UTF-8 bytes. The original replaces the loop body of the
// game's two functions (map_upper_block, map_lower_block), one block per byte;
// these replace the functions whole, one call per text. The game lowers about
// 10,000 bytes a frame this way (lab #140), so the per-byte blocks cost more than
// all the text drawing blocks together.
anvil::HookOf<sym::lower_ascii_text> g_lower_text;
anvil::HookOf<sym::upper_ascii_text> g_upper_text;

// The game's loop: from the first byte while it is not zero and below size.
void upper_text(char* text, std::uint64_t size) noexcept {
    for (std::uint64_t i = 0; i < size && text[i]; ++i)
        if (text[i] >= 'a' && text[i] <= 'z') text[i] = static_cast<char>(text[i] - 0x20);
}

void lower_text(char* text, std::uint64_t size) noexcept {
    for (std::uint64_t i = 0; i < size && text[i]; ++i)
        if (text[i] >= 'A' && text[i] <= 'Z') text[i] = static_cast<char>(text[i] + 0x20);
}

// --- the font loader (0x1595570) ---
// It reads a font's glyph lines and keeps each glyph in a table of 256 pointers
// at font+0x120, after `cmp edi, 0xFF` drops any glyph above it. The original
// raises that limit to U+10FFFF and keeps the glyphs above 0xFF in its glyph
// registry (font_hooks.asm). Mei keeps them in one set per font page
// (glyph_sets.cpp), which the fonts that load the same page share.

std::uintptr_t font_table(Cpu& c) noexcept { return at<std::uintptr_t>(c.rbp + 0x1130) + 0x120; }

// The font's page: its path and its path for the large interface (font+0xE0, font+0x100),
// from which the game loads the page's texture and .fnt.
std::string page_key(std::uintptr_t font) {
    std::string key(engine_text(font + 0xE0));
    key.push_back('\n');
    key.append(engine_text(font + 0x100));
    return key;
}

// The page of the font being read, kept for its lines.
std::string_view font_page(Cpu& c) noexcept {
    thread_local std::uintptr_t font = 0;
    thread_local std::string key;
    const auto current = at<std::uintptr_t>(c.rbp + 0x1130);
    if (current != font) {
        try {
            key = page_key(current);
            font = current;
        } catch (...) {
            font = 0;
            key.clear();
        }
    }
    return key;
}

void font_lookup(Cpu& c) noexcept {
    const auto id = static_cast<std::uint32_t>(c.rdi);
    const auto table = font_table(c);
    c.rax = id <= 0xFF ? at<std::uintptr_t>(table + id * 8)
                       : reinterpret_cast<std::uintptr_t>(
                             loading_glyph(reinterpret_cast<void* const*>(table), font_page(c), id));
    test_flags(c, c.rax);
    c.rip = c.rax ? g.font_duplicate : g.font_allocate;
}

void font_allocate(Cpu& c) noexcept {
    const auto id = static_cast<std::uint32_t>(c.rdi);
    if (id <= 0xFF) {
        c.rcx = 0x10;
        c.rax = reinterpret_cast<std::uintptr_t>(g.engine_new(0x10));
        c.rip = g.font_initialize;
        return;
    }
    const auto table = reinterpret_cast<void* const*>(font_table(c));
    c.rax = reinterpret_cast<std::uintptr_t>(allocate_glyph(table, font_page(c), id));
    test_flags(c, c.rax);
    if (!c.rax && page_holds(table, id)) {
        // A line of a page an earlier font read: on to the next one, as after a stored glyph.
        // font_skip would log each as an invalid character ID (error.log, 100 bytes a line).
        c.r15 = at<std::uintptr_t>(c.rbp + 0x1130);
        c.rip = g.font_next;
        return;
    }
    c.rip = c.rax ? g.font_initialize : g.font_skip;
}

void font_store(Cpu& c) noexcept {
    c.r15 = at<std::uintptr_t>(c.rbp + 0x1130);
    const auto table = c.r15 + 0x120;
    const auto id = static_cast<std::uint32_t>(c.rdi);
    if (id > 0xFF) return;  // the page's set already holds it
    at<std::uintptr_t>(table + id * 8) = c.rax;
    // 'A' names the font from now on (bind_glyph_font).
    if (id == 0x41) bind_glyph_font(reinterpret_cast<void* const*>(table));
}

// The font files read so far, for the fonts that read them again, and what that took.
FontFiles g_font_files;
std::atomic<std::uint64_t> g_files_read{0}, g_files_given{0};
std::atomic<std::int64_t> g_read_time{0}, g_give_time{0};  // microseconds

anvil::HookOf<sym::destroy_font_table> g_destroy_font;

void destroy_font_table(void* table) noexcept {
    g_font_files.forget(static_cast<std::byte*>(table) - 0x120);
    release_glyph_font(static_cast<void* const*>(table));
    g_destroy_font.next(table);
}

// The game's reader of a font's file (font_files.hpp): a font whose file an earlier one read gets
// what that one got, instead of a read of its own.
anvil::HookOf<sym::read_font_file> g_read_font_file;

bool give_kept_file(const std::string& key, std::string_view page, std::uintptr_t font) {
    const auto file = g_font_files.find(key);
    if (!file) return false;
    auto* const table = reinterpret_cast<void* const*>(font + 0x120);
    if (file->wide && !share_page_set(table, page)) return false;
    give_font_file(*file, reinterpret_cast<void*>(font), g.engine_new);
    bind_glyph_font(table);
    return true;
}

bool check_fonts() noexcept {
    static const bool on = GetEnvironmentVariableW(L"MEI_FONT_CHECK", nullptr, 0) > 0;
    return on;
}

void read_font_file(void* font) noexcept {
    const auto started = std::chrono::steady_clock::now();
    const auto since = [started] {
        return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - started).count();
    };
    const auto address = reinterpret_cast<std::uintptr_t>(font);
    std::string page, key;
    try {
        // Which of the page's two files the game reads depends on the UI scale.
        if (const auto context = at<std::uintptr_t>(address + 0x48); context && font_is_empty(font)) {
            page = page_key(address);
            key = std::format("{}\n{:08x}", page, at<std::uint32_t>(context + 0x32600));
            // TEMPORARY: MEI_FONT_CHECK=1 lets the game read every file and compares.
            if (check_fonts()) {
                if (const auto kept = g_font_files.find(key)) {
                    g_read_font_file.next(font);
                    g_files_read.fetch_add(1, std::memory_order_relaxed);
                    const auto took = since();
                    g_read_time.fetch_add(took, std::memory_order_relaxed);
                    const auto now = take_font_file(font);
                    const bool line = now && now->line_height == kept->line_height && now->base == kept->base;
                    int wrong = 0, count = 0;
                    if (now)
                        for (std::size_t id = 0; id < 256; ++id) {
                            count += now->has[id];
                            wrong += now->has[id] != kept->has[id] ||
                                     (now->has[id] && std::memcmp(&now->glyphs[id], &kept->glyphs[id], 15) != 0);
                        }
                    const bool wide = page_has_set(page) == kept->wide;
                    anvil::Host{}.info("font check: {} glyphs, {} wrong, line {}, wide {} ({}), {} us: {}", count, wrong, line,
                                       wide, kept->wide, took, engine_text(address + 0xE0));
                    return;
                }
            } else if (give_kept_file(key, page, address)) {
                g_files_given.fetch_add(1, std::memory_order_relaxed);
                g_give_time.fetch_add(since(), std::memory_order_relaxed);
                return;
            }
        }
    } catch (...) {
        key.clear();
    }
    g_read_font_file.next(font);
    g_files_read.fetch_add(1, std::memory_order_relaxed);
    g_read_time.fetch_add(since(), std::memory_order_relaxed);
    anvil::Host{}.info("font read: {} us: {}", since(), engine_text(address + 0xE0));
    if (key.empty()) return;
    try {
        if (auto file = take_font_file(font)) {
            file->wide = page_has_set(page);
            g_font_files.keep(key, font, std::move(*file));
        }
    } catch (...) {
    }
}

// A font whose file has no glyphs (one of Mei's, stage 2) gets its 256 from its page's source,
// in records of the game's allocator as the loader makes them, so the game frees them with the
// font. Before its 'A' is stored: until then the font is known by its table.
void fill_byte_glyphs(std::uintptr_t font) noexcept {
    auto* const table = reinterpret_cast<void**>(font + 0x120);
    std::array<std::optional<NativeGlyph>, 256> glyphs;
    for (std::uint32_t id = 0; id <= 0xFF; ++id)
        if (!table[id]) glyphs[id] = byte_glyph(table, id, byte_scalar(id));
    for (std::uint32_t id = 0; id <= 0xFF; ++id) {
        if (!glyphs[id]) continue;
        auto* record = g.engine_new(sizeof(NativeGlyph));
        if (!record) break;
        std::memcpy(record, &*glyphs[id], sizeof(NativeGlyph));
        table[id] = record;
    }
    bind_glyph_font(table);
}

// The font loader's entry (0x15953C0): Mei's fonts take the place of the game's first
// (fonts.cpp), a page it makes gets a strip for glyphs from system fonts, or, for one of Mei's,
// is made whole (glyph_pages.cpp), and once the font has loaded its page's set is sealed.
anvil::HookOf<sym::load_font_atlas> g_load_font;
bool g_redirect = false;
bool g_system_glyphs = false;

// Stage 3 (text_pixels.hpp): a font whose page is drawn denser than its GUI units takes a line as
// many times taller and one over as much as its scale, so that it keeps its GUI units. Once, as it
// loads: its scale is still the 1.0 the game makes fonts with.
std::atomic<std::uint64_t> g_dense_fonts{0};

void make_font_dense(std::uintptr_t font, float density) noexcept {
    if (!(density > 1.0f) || at<float>(font + 0x968) != 1.0f) return;
    if (const auto dense = dense_line(at<std::int32_t>(font + 0x960), density)) {
        at<std::int32_t>(font + 0x960) = dense->line_height;
        at<float>(font + 0x968) = dense->scale;
        g_dense_fonts.fetch_add(1, std::memory_order_relaxed);
    }
}

void load_font(void* font) noexcept {
    if (g_redirect) redirect_font(font);
    const auto address = reinterpret_cast<std::uintptr_t>(font);
    if (g_system_glyphs) {
        // The UI scale as the game's loader reads it: the font's graphics context (font+0x48), +0x32600.
        const auto context = at<std::uintptr_t>(address + 0x48);
        const bool sharp = context && sharp_text_loaded();
        begin_font_page(engine_text(address + 0xE0), sharp ? font_density(at<float>(context + 0x32600)) : 1.0f);
    }
    g_load_font.next(font);
    const auto table = reinterpret_cast<void* const*>(address + 0x120);
    if (g_system_glyphs) {
        try {
            const FontLine line{at<std::int32_t>(address + 0x960), at<std::int32_t>(address + 0x964)};
            // A later font of the page (the texture manager had it) shares the first one's source.
            attach_glyph_source(table, page_key(address), end_font_page(engine_text(address + 0xE0), line));
            // The page's density, not this load's UI scale: a later font draws from the same glyphs.
            make_font_dense(address, glyph_source_density(table));
        } catch (...) {
        }
    }
    seal_glyph_font(table);
    if (g_system_glyphs && !table[0x41]) fill_byte_glyphs(address);
}

}  // namespace

std::size_t load_font_loader(anvil::Host& host, std::vector<anvil::Change>& changes, bool redirect,
                             bool system_glyphs, bool mod_fonts) {
    const auto address = [&](const auto& symbol) { return reinterpret_cast<std::uintptr_t>(host.address(symbol)); };
    g.font_allocate = address(sym::font_allocate);
    g.font_duplicate = address(sym::font_duplicate);
    g.font_initialize = address(sym::font_initialize);
    g.font_next = address(sym::font_store_return);
    g.font_skip = address(sym::font_skip);
    // An RVA that differs between the game builds: read when the game loads.
    g.engine_new = reinterpret_cast<void* (*)(std::uint64_t)>(host.game().image_base +
                                                           host.value(sym::font_allocate_block, "engine_new"));
    const auto start = changes.size();
    changes.push_back(host.patch(sym::font_codepoint_limit, {0xFF, 0xFF, 0x10, 0x00}));
    changes.push_back(host.replace_block(sym::font_lookup_block, font_lookup));
    changes.push_back(host.replace_block(sym::font_allocate_block, font_allocate));
    changes.push_back(host.replace_block(sym::font_store_block, font_store));
    host.hook(g_destroy_font, sym::destroy_font_table, destroy_font_table);
    host.hook(g_read_font_file, sym::read_font_file, read_font_file);
    g_system_glyphs = system_glyphs && load_glyph_pages(host);
    // Mei's fonts have no glyphs of their own: without run-time glyphs the game keeps its fonts.
    g_redirect = redirect && g_system_glyphs && load_font_redirect(host, mod_fonts);
    // Stage 3: Mei's interface fonts drawn as dense as the UI scale, a texel to a pixel.
    if (g_redirect) load_sharp_text(host, changes);
    host.hook(g_load_font, sym::load_font_atlas, load_font);
    return changes.size() - start + 3 + (g_system_glyphs ? 2 : 0);
}

std::size_t load_map_blocks(anvil::Host& host, std::vector<anvil::Change>& changes) {
    g.map_fit_plain_entry = reinterpret_cast<std::uintptr_t>(host.address(sym::map_fit_plain_entry));
    g.map_justify_single_return = reinterpret_cast<std::uintptr_t>(host.address(sym::map_justify_single_return));
    const auto start = changes.size();
    const auto replace = [&](const auto& block, void (*callback)(Cpu&) noexcept) {
        changes.push_back(host.replace_block(block, callback));
    };
    replace(sym::map_copy_block, map_copy);
    replace(sym::map_measure_block, map_measure);
    replace(sym::map_draw_block, map_draw);
    replace(sym::map_fit_format_block, map_fit_format);
    replace(sym::map_fit_begin_block, map_fit_begin);
    replace(sym::map_fit_measure_block, map_fit_measure);
    replace(sym::map_fit_wrap_block, map_fit_wrap);
    replace(sym::map_fit_icon_end_block, map_fit_icon_end);
    replace(sym::map_vertex_count_block, map_vertex_count);
    replace(sym::map_justify_draw_block, map_justify_draw);
    replace(sym::map_justify_count_block, map_justify_count);
    replace(sym::map_justify_measure_block, map_justify_measure);
    replace(sym::map_justify_advance_block, map_justify_advance);
    replace(sym::map_upright_block, map_upright);
    replace(sym::map_adjust_copy_block, map_adjust_copy);
    replace(sym::map_adjust_glyph_block, map_adjust_glyph);
    replace(sym::map_adjust_gap_end_block, map_adjust_gap_end);
    replace(sym::map_adjust_last_block, map_adjust_last);
    host.hook(g_upper_text, sym::upper_ascii_text, upper_text);
    host.hook(g_lower_text, sym::lower_ascii_text, lower_text);
    return changes.size() - start + 2;
}

std::size_t load_map_name_size(anvil::Host& host, std::vector<anvil::Change>& changes, int percent) {
    if (percent == 100) return 0;
    g_map_name_scale = static_cast<float>(percent) / 100.0f;
    changes.push_back(host.replace_block(sym::map_curved_scale_block, map_curved_scale));
    changes.push_back(host.replace_block(sym::map_straight_scale_block, map_straight_scale));
    return 2;
}

std::string font_loader_summary() {
    const auto usage = glyph_set_usage();
    return std::format("font loader: {} glyphs above U+00FF on {} pages ({} KiB) for {} fonts, {} of them sharing an "
                       "earlier font's page; {} font files read in {} ms, {} fonts given an earlier font's in {} ms",
                       usage.glyphs, usage.pages, usage.bytes / 1024, usage.fonts, usage.shared, g_files_read.load(),
                       g_read_time.load() / 1000, g_files_given.load(), g_give_time.load() / 1000);
}

std::size_t load_text_blocks(anvil::Host& host, std::vector<anvil::Change>& changes) {
    g.copy_buffer = host.data(sym::copy_buffer);
    g.repeat_text = host.function(sym::repeat_text);
    g.append_text = host.function(sym::append_text);
    const auto address = [&](const auto& symbol) { return reinterpret_cast<std::uintptr_t>(host.address(symbol)); };
    g.main_measure_entry = address(sym::main_measure_entry);
    g.main_plain_entry = address(sym::main_plain_entry);
    g.button_plain_entry = address(sym::button_plain_entry);
    g.button_draw_plain_entry = address(sym::button_draw_plain_entry);
    g.bitmap_plain_entry = address(sym::bitmap_plain_entry);
    g.button_loop = address(sym::button_loop);
    g.button_end = address(sym::button_end);
    g.alternate_end = address(sym::alternate_end);
    g.alternate_plain_entry = address(sym::alternate_plain_entry);
    g.popup_plain_entry = address(sym::popup_plain_entry);
    g.popup_draw_plain_entry = address(sym::popup_draw_plain_entry);
    g.wrap_branch = address(sym::wrap_branch);
    g.button_wrap_branch = address(sym::button_wrap_branch);
    g.map_fit_wrap_skip = address(sym::map_fit_wrap_skip);
    g.popup_advance_entry = address(sym::popup_advance_entry);

    const auto start = changes.size();
    const auto replace = [&](const auto& block, void (*callback)(Cpu&) noexcept) {
        changes.push_back(host.replace_block(block, callback));
    };
    replace(sym::main_copy_block, main_copy);
    replace(sym::main_measure_block, main_measure);
    replace(sym::main_format_block, main_format);
    replace(sym::main_icon_copy_block, main_icon_copy);
    replace(sym::main_icon_draw_block, main_icon_draw);
    replace(sym::main_draw_block, main_draw);
    replace(sym::main_wrap_block, main_wrap);
    replace(sym::button_copy_block, button_copy);
    replace(sym::button_format_block, button_format);
    replace(sym::button_icon_copy_block, button_icon_copy);
    replace(sym::button_measure_block, button_measure);
    replace(sym::button_advance_block, button_advance);
    replace(sym::button_draw_format_block, button_draw_format);
    replace(sym::button_icon_draw_block, button_icon_draw);
    replace(sym::button_draw_block, button_draw);
    replace(sym::button_wrap_block, button_wrap);
    replace(sym::text_limit_block, text_limit);
    replace(sym::bitmap_format_block, bitmap_format);
    replace(sym::bitmap_icon_end_block, bitmap_icon_end);
    replace(sym::bitmap_measure_block, bitmap_measure);
    replace(sym::bitmap_split_block, bitmap_split);
    replace(sym::bitmap_advance_block, bitmap_advance);
    replace(sym::split_format_block, split_format);
    replace(sym::list_format_block, list_format);
    replace(sym::list_measure_block, list_measure);
    replace(sym::list_advance_block, list_advance);
    replace(sym::alternate_format_block, alternate_format);
    replace(sym::alternate_measure_block, alternate_measure);
    replace(sym::alternate_advance_block, alternate_advance);
    replace(sym::popup_copy_block, popup_copy);
    replace(sym::popup_color_copy_block, popup_color_copy);
    replace(sym::popup_icon_copy_block, popup_icon_copy);
    replace(sym::popup_format_block, popup_format);
    replace(sym::popup_measure_block, popup_measure);
    replace(sym::popup_advance_block, popup_advance);
    replace(sym::popup_draw_format_block, popup_draw_format);
    replace(sym::popup_draw_block, popup_draw);
    replace(sym::popup_icon_end_block, popup_icon_end);
    replace(sym::popup_wrap_block, popup_wrap);
    return changes.size() - start;
}

}  // namespace unicode_patch

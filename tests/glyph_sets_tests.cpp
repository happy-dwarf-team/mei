// The glyph sets per font page (glyph_sets.cpp): the first font of a page fills its set from
// its file; later fonts of the page share it and skip their own lines; a font is found by its
// 'A' glyph once bound; a set lives as long as one of its fonts.
#include "glyph_sets.hpp"

#include <array>
#include <cstdio>
#include <cstdint>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++g_failures;
    }
}

using namespace unicode_patch;

// A font's table of 256 glyph pointers, as at font+0x120.
struct Table {
    std::array<void*, 256> slots{};
    NativeGlyph a{};
    void* const* get() const { return slots.data(); }
    void store_a() { slots[0x41] = &a; }
};

// What the loader does with one line of a font's file above U+00FF.
bool read_line(const Table& table, std::string_view page, std::uint32_t scalar, std::int16_t x) {
    if (loading_glyph(table.get(), page, scalar)) return false;  // a duplicate
    auto* record = allocate_glyph(table.get(), page, scalar);
    if (!record) return false;  // skipped
    record->x = x;
    return true;
}

void sharing() {
    Table first, second, other;
    const std::string_view page = "gfx/fonts/zh-hans-14\n", other_page = "gfx/fonts/zh-hans-24\n";
    check(read_line(first, page, 0x4E2D, 10), "the first font of a page keeps its glyph");
    check(read_line(first, page, 0x56FD, 20), "and the next one");
    check(!read_line(first, page, 0x4E2D, 30), "a duplicate line goes to the game's duplicate path");
    check(find_glyph(first.get(), 0x4E2D) && find_glyph(first.get(), 0x4E2D)->x == 10,
          "the glyph is found while the font loads");
    first.store_a();
    bind_glyph_font(first.get());
    seal_glyph_font(first.get());
    check(find_glyph(first.get(), 0x56FD) && find_glyph(first.get(), 0x56FD)->x == 20, "found after sealing");
    check(!find_glyph(first.get(), 0x4E00), "a glyph the file lacks is not found");
    check(!find_glyph(first.get(), 0x41), "the game's own table holds U+00FF and below");

    check(!read_line(second, page, 0x4E2D, 99), "a later font of the page skips its line");
    check(!read_line(second, page, 0x4E00, 99), "every line");
    second.store_a();
    bind_glyph_font(second.get());
    seal_glyph_font(second.get());
    check(find_glyph(second.get(), 0x4E2D) && find_glyph(second.get(), 0x4E2D)->x == 10,
          "and draws the first font's glyph");
    check(find_glyph(second.get(), 0x4E2D) == find_glyph(first.get(), 0x4E2D), "the same record");

    check(read_line(other, other_page, 0x4E2D, 7), "another page has a set of its own");
    seal_glyph_font(other.get());
    check(find_glyph(other.get(), 0x4E2D)->x == 7, "with its own glyph");

    auto usage = glyph_set_usage();
    check(usage.fonts == 3 && usage.shared == 1 && usage.pages == 2 && usage.glyphs == 3, "usage counts");
    check(usage.bytes == 3 * 20, "20 bytes a glyph");

    release_glyph_font(first.get());
    check(find_glyph(second.get(), 0x4E2D) && find_glyph(second.get(), 0x4E2D)->x == 10,
          "the set lives while a font of the page does");
    release_glyph_font(second.get());
    release_glyph_font(other.get());
    usage = glyph_set_usage();
    check(usage.fonts == 0 && usage.pages == 0 && usage.glyphs == 0, "nothing left after the last font");

    Table again;
    check(read_line(again, page, 0x4E2D, 42), "a page loaded again is read again");
    seal_glyph_font(again.get());
    check(find_glyph(again.get(), 0x4E2D)->x == 42, "from its new file");
    release_glyph_font(again.get());
}

void ranges() {
    Table table;
    const std::string_view page = "p\n";
    check(!allocate_glyph(table.get(), page, 0xFF), "U+00FF is the game's");
    check(!allocate_glyph(table.get(), page, 0xD800), "no surrogates");
    check(!allocate_glyph(table.get(), page, 0x110000), "nothing past U+10FFFF");
    check(allocate_glyph(table.get(), page, 0x10FFFF) != nullptr, "U+10FFFF is kept");
    check(!find_glyph(nullptr, 0x4E2D), "no table, no glyph");
    release_glyph_font(table.get());
}

void many() {
    // More records than one chunk; their order in the file does not matter.
    Table table;
    const std::string_view page = "many\n";
    bool kept = true;
    for (std::uint32_t i = 0; i < 3000; ++i) kept = read_line(table, page, 0x9FFF - i, static_cast<std::int16_t>(i)) && kept;
    check(kept, "3000 glyphs kept");
    check(find_glyph(table.get(), 0x9FFF - 1500)->x == 1500, "found before sealing, past the first chunk");
    seal_glyph_font(table.get());
    bool found = true;
    for (std::uint32_t i = 0; i < 3000; ++i) {
        const auto* glyph = find_glyph(table.get(), 0x9FFF - i);
        found = found && glyph && glyph->x == static_cast<std::int16_t>(i);
    }
    check(found, "all found after sealing");
    release_glyph_font(table.get());
}

}  // namespace

int glyph_sets_tests() {
    sharing();
    ranges();
    many();
    return g_failures;
}

// The glyph sets per font page (glyph_sets.cpp): the first font of a page fills its set from
// its file; later fonts of the page share it and skip their own lines; a font is found by its
// 'A' glyph once bound; a set lives as long as one of its fonts.
#include "glyph_sets.hpp"

#include <array>
#include <cstdio>
#include <cstdint>
#include <memory>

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
    check(!page_holds(first.get(), 0x4E2D), "the font that reads the page has no line to pass over");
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
    Table third;
    check(!share_page_set(third.get(), "gfx/fonts/unread\n") && !page_has_set("gfx/fonts/unread\n"),
          "a page no font read has no set to share");
    check(page_has_set(page) && share_page_set(third.get(), page), "a font shares a page's set without reading its file");
    third.store_a();
    bind_glyph_font(third.get());
    check(find_glyph(third.get(), 0x56FD) == find_glyph(first.get(), 0x56FD), "and finds its glyphs");
    release_glyph_font(third.get());
    check(page_holds(second.get(), 0x4E2D) && page_holds(second.get(), 0x4E00), "without an error in the game's log");
    check(!page_holds(second.get(), 0xD800) && !page_holds(second.get(), 0x110000),
          "but a line that is no character is one");
    check(!read_line(first, page, 0x4E00, 99) && page_holds(first.get(), 0x4E00),
          "also when the first font reads it again");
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
    check(!page_holds(nullptr, 0x4E2D) && !page_holds(Table{}.get(), 0x4E2D), "nor a page");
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

// A page that draws what is below U+5000, at x = the code point's low byte, and sees the
// page's own glyph of 中 as its reference.
struct FakeSource final : GlyphSource {
    int calls = 0;
    bool saw_reference = false;
    bool draw(std::uint32_t scalar, const GlyphLookup& own, NativeGlyph& record) noexcept override {
        ++calls;
        saw_reference = own.find(0x4E2D) != nullptr;
        if (scalar >= 0x5000) return false;
        record = {};
        record.x = static_cast<std::int16_t>(scalar & 0xFF);
        return true;
    }
};

void drawing() {
    Table first, second;
    const std::string_view page = "drawn\n";
    check(read_line(first, page, 0x4E2D, 1), "the page's own glyph");
    auto source = std::make_shared<FakeSource>();
    check(!draw_glyph(first.get(), 0x4E00), "no source yet: nothing drawn");
    attach_glyph_source(first.get(), page, source);
    check(!draw_glyph(first.get(), 0x4E00), "nothing drawn while the page's file is still read");
    seal_glyph_font(first.get());
    const auto* drawn = draw_glyph(first.get(), 0x4E01);
    check(drawn && drawn->x == 0x01 && source->calls == 1, "a missing glyph is drawn");
    check(source->saw_reference, "the source sees the page's own glyphs");
    check(draw_glyph(first.get(), 0x4E01) == drawn && source->calls == 1, "and drawn once");
    check(find_glyph(first.get(), 0x4E01) == drawn, "then found like the file's own");
    check(find_glyph(first.get(), 0x4E2D) && find_glyph(first.get(), 0x4E2D)->x == 1, "the file's glyph stays");
    check(!draw_glyph(first.get(), 0x6000) && source->calls == 2, "a glyph the source cannot draw");
    check(!draw_glyph(first.get(), 0x6000) && source->calls == 2, "is not asked again");

    // A later font of the page shares what was drawn; a second source does not replace the first.
    check(!read_line(second, page, 0x4E2D, 99), "a later font of the page");
    attach_glyph_source(second.get(), page, std::make_shared<FakeSource>());
    seal_glyph_font(second.get());
    check(find_glyph(second.get(), 0x4E01) == drawn, "shares the drawn glyph");
    check(draw_glyph(second.get(), 0x4E02) != nullptr && source->calls == 3, "and the first source draws for it");

    const auto usage = glyph_set_usage();
    check(usage.drawn == 2 && usage.refused == 1, "drawn and refused counts");

    // A font without glyphs above U+00FF gets an entry from its source alone.
    Table plain;
    auto plain_source = std::make_shared<FakeSource>();
    attach_glyph_source(plain.get(), "plain\n", plain_source);
    seal_glyph_font(plain.get());
    check(draw_glyph(plain.get(), 0x4E03) && plain_source->calls == 1, "a font with no CJK glyphs draws too");
    release_glyph_font(first.get());
    release_glyph_font(second.get());
    release_glyph_font(plain.get());
}

// A page without glyphs of its own (one of Mei's fonts): draws a byte's glyph at x = its scalar's
// low byte, except U+0041.
struct ByteSource final : GlyphSource {
    int calls = 0;
    bool draw(std::uint32_t, const GlyphLookup&, NativeGlyph&) noexcept override { return false; }
    bool draw_byte(std::uint32_t scalar, NativeGlyph& record) noexcept override {
        ++calls;
        if (scalar == 0x41) return false;
        record = {};
        record.x = static_cast<std::int16_t>(scalar & 0xFF);
        return true;
    }
};

void bytes() {
    Table first, second;
    const std::string_view page = "gfx/fonts/mei/ui-14\n";
    auto source = std::make_shared<ByteSource>();
    check(!byte_glyph(first.get(), 0x42, 0x42), "no font yet: no byte glyph");
    attach_glyph_source(first.get(), page, source);
    seal_glyph_font(first.get());
    const auto b = byte_glyph(first.get(), 0x42, 0x42);
    check(b && b->x == 0x42 && source->calls == 1, "a byte's glyph from the page's source");
    check(byte_glyph(first.get(), 0x42, 0x42) && source->calls == 1, "drawn once");
    const auto euro = byte_glyph(first.get(), 0x80, 0x20AC);
    check(euro && euro->x == 0xAC, "a byte draws the character it stands for");
    check(!byte_glyph(first.get(), 0x41, 0x41) && !byte_glyph(first.get(), 0x41, 0x41) && source->calls == 3,
          "a byte the source cannot draw is asked once");
    check(!byte_glyph(first.get(), 0x43, 0) && source->calls == 3, "no character: not asked");

    attach_glyph_source(second.get(), page, std::make_shared<ByteSource>());
    seal_glyph_font(second.get());
    check(byte_glyph(second.get(), 0x42, 0x42) && source->calls == 3, "a later font of the page shares them");
    check(glyph_set_usage().byte_glyphs == 2, "two byte glyphs drawn on the page");

    Table other;
    attach_glyph_source(other.get(), "other\n", std::make_shared<FakeSource>());
    seal_glyph_font(other.get());
    check(!byte_glyph(other.get(), 0x42, 0x42), "a page with its own glyphs draws no bytes");
    release_glyph_font(first.get());
    release_glyph_font(second.get());
    release_glyph_font(other.get());
}

}  // namespace

int glyph_sets_tests() {
    sharing();
    ranges();
    many();
    drawing();
    bytes();
    return g_failures;
}

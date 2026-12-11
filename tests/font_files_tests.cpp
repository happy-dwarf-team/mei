// A font's file kept for the fonts that read it after the first (font_files.cpp): what the first
// font holds, and what a later one gets.
#include "font_files.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++g_failures;
    }
}

using namespace unicode_patch;
using eu4unicode::NativeGlyph;

std::vector<std::unique_ptr<NativeGlyph>> g_records;

void* allocate(std::uint64_t size) {
    check(size == sizeof(NativeGlyph), "a record is 16 bytes");
    return g_records.emplace_back(std::make_unique<NativeGlyph>()).get();
}

// The game's font object, as far as its reader writes it.
struct Font {
    alignas(8) std::byte bytes[0x980]{};
    template <class T> T& at(std::size_t offset) { return *reinterpret_cast<T*>(bytes + offset); }
    NativeGlyph*& glyph(std::size_t id) { return at<NativeGlyph*>(0x120 + id * 8); }
    void add(std::size_t id, NativeGlyph value) { *(glyph(id) = static_cast<NativeGlyph*>(allocate(16))) = value; }
};

void copying() {
    Font first;
    check(font_is_empty(&first), "a new font is empty");
    first.at<std::int32_t>(0x960) = 18;
    first.at<std::int32_t>(0x964) = 15;
    first.add(0, {1, 2, 3, 4, 5, 6, 7, 0, 0});
    first.add(0x41, {10, 20, 30, 40, -5, -6, 70, 1, 0});
    first.add(0xFF, {100, 200, 300, 400, 0, 0, 1, 0, 0});
    check(!font_is_empty(&first), "a font with glyphs is not");

    const auto file = take_font_file(&first);
    check(file && file->has.count() == 3 && file->line_height == 18 && file->base == 15, "the first font's file");
    if (!file) return;

    Font second;
    give_font_file(*file, &second, allocate);
    check(second.at<std::int32_t>(0x960) == 18 && second.at<std::int32_t>(0x964) == 15, "the line's height and base");
    bool same = true;
    for (std::size_t id = 0; id < 256; ++id) {
        const auto* a = first.glyph(id);
        const auto* b = second.glyph(id);
        if (!a != !b || (a && (a == b || std::memcmp(a, b, sizeof(NativeGlyph)) != 0))) same = false;
    }
    check(same, "the same glyphs, in records of its own");

    Font nothing;
    nothing.at<std::int32_t>(0x960) = 20;
    const auto empty = take_font_file(&nothing);
    check(empty && empty->has.none() && empty->line_height == 20, "a file without glyphs");
}

void kerning() {
    Font font;
    font.at<std::uint64_t>(0x930) = 2;  // the size of the map at +0x920
    check(!font_is_empty(&font), "a font with kerning pairs is not empty");
    check(!take_font_file(&font), "a file with kerning pairs is not kept");
}

void keeping() {
    FontFiles files;
    Font first, second;
    FontFile file;
    file.line_height = 12;
    check(!files.find("a"), "no file yet");
    files.keep("a", &first, file);
    check(files.find("a") && files.find("a")->line_height == 12, "kept");
    check(!files.find("b"), "another file is not it");
    files.forget(&second);
    const auto held = files.find("a");
    check(held != nullptr, "another font's end leaves it");
    files.forget(&first);
    check(!files.find("a"), "gone with the font that read it");
    check(held->line_height == 12, "a font being given it still has it");
    file.line_height = 14;
    files.keep("a", &second, file);
    check(files.find("a")->line_height == 14, "the next font's read is kept");
}

}  // namespace

int font_files_tests() {
    copying();
    kerning();
    keeping();
    return g_failures;
}

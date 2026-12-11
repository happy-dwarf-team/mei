// What the game's reader of a font's .fnt file (read_font_file, 0x1595570) leaves in the font, kept
// for the fonts that read the same file after it (docs/how-it-works.md, "How CJK fonts load").
//
// The game reads the whole file again for every font: the Simplified Chinese translation mod
// (2976470733) loads 6 files of up to 21,563 glyphs into 46 fonts. Its reader writes into the font
// only the line height (font+0x960) and the base (+0x964), up to 256 records of 16 bytes
// (the pointers at +0x120) and the kerning pairs (the hash map at +0x920); Mei's blocks in it keep
// the glyphs above U+00FF in the page's set (glyph_sets.hpp). A file with kerning pairs stays the
// game's to read: of the fonts the game and the CJK mods load, the large ones have none.
#pragma once

#include "glyph_registry.hpp"

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

namespace unicode_patch {

struct FontFile {
    std::int32_t line_height = 0;
    std::int32_t base = 0;
    std::bitset<256> has;
    std::array<eu4unicode::NativeGlyph, 256> glyphs{};
    bool wide = false;  // the page's set holds its glyphs above U+00FF
};

// A font no file was read into yet: no record and no kerning pair.
bool font_is_empty(const void* font) noexcept;
// What the reader left in a font that was empty before, or nothing when the file has kerning pairs.
std::optional<FontFile> take_font_file(const void* font) noexcept;
// Writes it into an empty font, with records from `allocate`, the game's, so the game frees them.
void give_font_file(const FontFile& file, void* font, void* (*allocate)(std::uint64_t)) noexcept;

// The files read so far, each as long as the font that read it lives.
class FontFiles {
public:
    std::shared_ptr<const FontFile> find(const std::string& key);
    void keep(const std::string& key, const void* font, FontFile file);
    void forget(const void* font) noexcept;

private:
    struct Kept {
        const void* font;
        std::shared_ptr<const FontFile> file;
    };
    std::mutex mutex_;
    std::unordered_map<std::string, Kept> files_;
};

}  // namespace unicode_patch

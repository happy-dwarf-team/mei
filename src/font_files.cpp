#include "font_files.hpp"

#include <cstring>
#include <utility>

namespace unicode_patch {
namespace {

using eu4unicode::NativeGlyph;

constexpr std::size_t kRecords = 0x120, kKerningCount = 0x920 + 0x10, kLineHeight = 0x960, kBase = 0x964;

template <class T> T read(const void* font, std::size_t offset) noexcept {
    T value;
    std::memcpy(&value, static_cast<const std::byte*>(font) + offset, sizeof(T));
    return value;
}

template <class T> void write(void* font, std::size_t offset, const T& value) noexcept {
    std::memcpy(static_cast<std::byte*>(font) + offset, &value, sizeof(T));
}

const void* record(const void* font, std::size_t id) noexcept { return read<const void*>(font, kRecords + id * 8); }

}  // namespace

bool font_is_empty(const void* font) noexcept {
    if (read<std::uint64_t>(font, kKerningCount)) return false;
    for (std::size_t id = 0; id < 256; ++id)
        if (record(font, id)) return false;
    return true;
}

std::optional<FontFile> take_font_file(const void* font) noexcept {
    if (read<std::uint64_t>(font, kKerningCount)) return std::nullopt;
    FontFile file;
    file.line_height = read<std::int32_t>(font, kLineHeight);
    file.base = read<std::int32_t>(font, kBase);
    for (std::size_t id = 0; id < 256; ++id)
        if (const auto* glyph = record(font, id)) {
            file.has.set(id);
            std::memcpy(&file.glyphs[id], glyph, sizeof(NativeGlyph));
        }
    return file;
}

void give_font_file(const FontFile& file, void* font, void* (*allocate)(std::uint64_t)) noexcept {
    write(font, kLineHeight, file.line_height);
    write(font, kBase, file.base);
    for (std::size_t id = 0; id < 256; ++id) {
        if (!file.has[id]) continue;
        auto* const glyph = allocate(sizeof(NativeGlyph));
        if (!glyph) continue;
        std::memcpy(glyph, &file.glyphs[id], sizeof(NativeGlyph));
        write(font, kRecords + id * 8, glyph);
    }
}

std::shared_ptr<const FontFile> FontFiles::find(const std::string& key) {
    std::lock_guard lock(mutex_);
    const auto found = files_.find(key);
    return found == files_.end() ? nullptr : found->second.file;
}

void FontFiles::keep(const std::string& key, const void* font, FontFile file) {
    auto kept = std::make_shared<const FontFile>(std::move(file));
    std::lock_guard lock(mutex_);
    files_.insert_or_assign(key, Kept{font, std::move(kept)});
}

void FontFiles::forget(const void* font) noexcept {
    try {
        std::lock_guard lock(mutex_);
        std::erase_if(files_, [font](const auto& file) { return file.second.font == font; });
    } catch (...) {
    }
}

}  // namespace unicode_patch

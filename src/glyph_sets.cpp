#include "glyph_sets.hpp"

#include <algorithm>
#include <atomic>
#include <array>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace unicode_patch {
namespace {

struct Set {
    std::atomic<bool> sealed{false};
    // While its first font reads the file, under `mutex`: records at stable addresses.
    std::mutex mutex;
    // Chunks of records (MSVC's deque would allocate each 16-byte record on its own).
    std::vector<std::unique_ptr<std::array<NativeGlyph, 1024>>> chunks;
    std::size_t loading = 0;
    std::unordered_map<std::uint32_t, NativeGlyph*> loading_index;
    // Once sealed: sorted code points and their records, never changed again.
    std::vector<std::uint32_t> scalars;
    std::vector<NativeGlyph> records;

    std::size_t size() noexcept {
        if (sealed.load(std::memory_order_acquire)) return records.size();
        std::lock_guard lock(mutex);
        return loading;
    }
};

struct Font {
    std::shared_ptr<Set> set;
    bool reads = false;  // this font fills the set from its file
};

std::shared_mutex g_mutex;
std::unordered_map<const void*, Font> g_fonts;                        // by identity
std::unordered_map<std::string, std::weak_ptr<Set>> g_pages;         // by page paths

const void* identity(void* const* table) noexcept { return table[0x41] ? table[0x41] : table; }

bool in_range(std::uint32_t scalar) noexcept {
    return scalar > 0xFF && scalar <= 0x10FFFF && (scalar < 0xD800 || scalar > 0xDFFF);
}

// The font's entry, made on its first glyph above U+00FF: it fills the page's set, or shares
// the set an earlier font of the page filled. Under the unique lock.
Font& font_of(void* const* table, std::string_view page) {
    const auto key = identity(table);
    if (const auto found = g_fonts.find(key); found != g_fonts.end()) return found->second;
    Font font;
    auto& slot = g_pages[std::string(page)];
    if (auto set = slot.lock()) {
        font.set = std::move(set);
    } else {
        font.set = std::make_shared<Set>();
        font.reads = true;
        slot = font.set;
    }
    return g_fonts.emplace(key, std::move(font)).first->second;
}

const NativeGlyph* sealed_glyph(const Set& set, std::uint32_t scalar) noexcept {
    const auto at = std::lower_bound(set.scalars.begin(), set.scalars.end(), scalar);
    if (at == set.scalars.end() || *at != scalar) return nullptr;
    return &set.records[static_cast<std::size_t>(at - set.scalars.begin())];
}

void seal(Set& set) {
    std::lock_guard lock(set.mutex);
    if (set.sealed.load(std::memory_order_relaxed)) return;
    std::vector<std::pair<std::uint32_t, const NativeGlyph*>> order;
    order.reserve(set.loading_index.size());
    for (const auto& [scalar, record] : set.loading_index) order.emplace_back(scalar, record);
    std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    set.scalars.reserve(order.size());
    set.records.reserve(order.size());
    for (const auto& [scalar, record] : order) {
        set.scalars.push_back(scalar);
        set.records.push_back(*record);
    }
    set.loading_index = {};
    std::vector<std::unique_ptr<std::array<NativeGlyph, 1024>>>().swap(set.chunks);
    set.loading = 0;
    set.sealed.store(true, std::memory_order_release);
}

}  // namespace

NativeGlyph* loading_glyph(void* const* table, std::string_view page, std::uint32_t scalar) noexcept {
    if (!table || !in_range(scalar)) return nullptr;
    try {
        std::unique_lock lock(g_mutex);
        auto& font = font_of(table, page);
        if (!font.reads) return nullptr;
        std::lock_guard set_lock(font.set->mutex);
        const auto found = font.set->loading_index.find(scalar);
        return found == font.set->loading_index.end() ? nullptr : found->second;
    } catch (...) {
        return nullptr;
    }
}

NativeGlyph* allocate_glyph(void* const* table, std::string_view page, std::uint32_t scalar) noexcept {
    if (!table || !in_range(scalar)) return nullptr;
    try {
        std::unique_lock lock(g_mutex);
        auto& font = font_of(table, page);
        if (!font.reads || font.set->sealed.load(std::memory_order_acquire)) return nullptr;
        std::lock_guard set_lock(font.set->mutex);
        if (font.set->loading_index.contains(scalar)) return nullptr;
        auto& set = *font.set;
        if (set.loading % 1024 == 0) set.chunks.push_back(std::make_unique<std::array<NativeGlyph, 1024>>());
        auto& record = (*set.chunks.back())[set.loading % 1024];
        record = {};
        set.loading_index.emplace(scalar, &record);
        ++set.loading;
        return &record;
    } catch (...) {
        return nullptr;
    }
}

void bind_glyph_font(void* const* table) noexcept {
    if (!table || !table[0x41]) return;
    try {
        std::unique_lock lock(g_mutex);
        const auto found = g_fonts.find(table);
        if (found == g_fonts.end()) return;
        auto font = std::move(found->second);
        g_fonts.erase(found);
        g_fonts.insert_or_assign(table[0x41], std::move(font));
    } catch (...) {
    }
}

void seal_glyph_font(void* const* table) noexcept {
    if (!table) return;
    try {
        std::shared_ptr<Set> set;
        {
            std::shared_lock lock(g_mutex);
            const auto found = g_fonts.find(identity(table));
            if (found == g_fonts.end() || !found->second.reads) return;
            set = found->second.set;
        }
        seal(*set);
    } catch (...) {
    }
}

void release_glyph_font(void* const* table) noexcept {
    if (!table) return;
    try {
        std::unique_lock lock(g_mutex);
        g_fonts.erase(identity(table));
        g_fonts.erase(table);
        std::erase_if(g_pages, [](const auto& page) { return page.second.expired(); });
    } catch (...) {
    }
}

const NativeGlyph* find_glyph(void* const* table, std::uint32_t scalar) noexcept {
    if (!table || scalar <= 0xFF) return nullptr;
    try {
        std::shared_lock lock(g_mutex);
        const auto found = g_fonts.find(identity(table));
        if (found == g_fonts.end()) return nullptr;
        auto& set = *found->second.set;
        if (set.sealed.load(std::memory_order_acquire)) return sealed_glyph(set, scalar);
        // A page whose first font is still loading (or has no load hook to seal it).
        std::lock_guard set_lock(set.mutex);
        if (set.sealed.load(std::memory_order_relaxed)) return sealed_glyph(set, scalar);
        const auto glyph = set.loading_index.find(scalar);
        return glyph == set.loading_index.end() ? nullptr : glyph->second;
    } catch (...) {
        return nullptr;
    }
}

GlyphSetUsage glyph_set_usage() noexcept {
    try {
        std::shared_lock lock(g_mutex);
        GlyphSetUsage usage{g_fonts.size(), 0, 0, 0, 0};
        for (const auto& [key, font] : g_fonts)
            if (!font.reads) ++usage.shared;
        for (const auto& [paths, page] : g_pages)
            if (const auto set = page.lock()) {
                ++usage.pages;
                const auto glyphs = set->size();
                usage.glyphs += glyphs;
                usage.bytes += glyphs * (sizeof(std::uint32_t) + sizeof(NativeGlyph));
            }
        return usage;
    } catch (...) {
        return {};
    }
}

}  // namespace unicode_patch

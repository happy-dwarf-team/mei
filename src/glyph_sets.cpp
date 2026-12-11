#include "glyph_sets.hpp"

#include <algorithm>
#include <atomic>
#include <array>
#include <bitset>
#include <map>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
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
    // Drawn at run time, under `mutex` (node-based: a record keeps its address).
    std::shared_ptr<GlyphSource> source;
    std::atomic<bool> has_added{false};
    std::unordered_map<std::uint32_t, NativeGlyph> added;
    std::unordered_set<std::uint32_t> refused;
    // Stage 2: the 256 glyphs of a page without its own, under `mutex`.
    std::array<std::optional<NativeGlyph>, 256> bytes;
    std::bitset<256> bytes_asked;
    // Shaped text, under `mutex`: the pictures (none: not drawn), the private characters, whose
    // records are in `added`, and the texts.
    std::map<ShapeInk, std::optional<NativeGlyph>> shapes;
    std::map<ShapeToken, std::uint32_t> tokens;
    std::uint32_t next_token = kFirstShaped;
    std::unordered_map<std::string, std::shared_ptr<const std::string>> texts;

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

// The set of a font, or null.
std::shared_ptr<Set> set_of(void* const* table) {
    if (!table) return {};
    std::shared_lock lock(g_mutex);
    const auto found = g_fonts.find(identity(table));
    return found == g_fonts.end() ? nullptr : found->second.set;
}

const NativeGlyph* sealed_glyph(const Set& set, std::uint32_t scalar) noexcept {
    const auto at = std::lower_bound(set.scalars.begin(), set.scalars.end(), scalar);
    if (at == set.scalars.end() || *at != scalar) return nullptr;
    return &set.records[static_cast<std::size_t>(at - set.scalars.begin())];
}

// Under the set's lock: the page's own records and those drawn before.
struct Own final : GlyphLookup {
    const Set& set;
    explicit Own(const Set& s) : set(s) {}
    const NativeGlyph* find(std::uint32_t s) const noexcept override {
        if (const auto* glyph = sealed_glyph(set, s)) return glyph;
        const auto added = set.added.find(s);
        return added == set.added.end() ? nullptr : &added->second;
    }
};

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

bool page_holds(void* const* table, std::uint32_t scalar) noexcept {
    if (!table || !in_range(scalar)) return false;
    try {
        std::shared_lock lock(g_mutex);
        const auto found = g_fonts.find(identity(table));
        if (found == g_fonts.end()) return false;
        return !found->second.reads || found->second.set->sealed.load(std::memory_order_acquire);
    } catch (...) {
        return false;
    }
}

bool page_has_set(std::string_view page) noexcept {
    try {
        std::shared_lock lock(g_mutex);
        const auto found = g_pages.find(std::string(page));
        return found != g_pages.end() && !found->second.expired();
    } catch (...) {
        return false;
    }
}

bool share_page_set(void* const* table, std::string_view page) noexcept {
    if (!table) return false;
    try {
        std::unique_lock lock(g_mutex);
        const auto found = g_pages.find(std::string(page));
        const auto set = found == g_pages.end() ? nullptr : found->second.lock();
        return set && font_of(table, page).set == set;
    } catch (...) {
        return false;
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
        if (set.sealed.load(std::memory_order_acquire)) {
            if (const auto* glyph = sealed_glyph(set, scalar)) return glyph;
            if (!set.has_added.load(std::memory_order_acquire)) return nullptr;
            std::lock_guard set_lock(set.mutex);
            const auto added = set.added.find(scalar);
            return added == set.added.end() ? nullptr : &added->second;
        }
        // A page whose first font is still loading (or has no load hook to seal it).
        std::lock_guard set_lock(set.mutex);
        if (set.sealed.load(std::memory_order_relaxed)) return sealed_glyph(set, scalar);
        const auto glyph = set.loading_index.find(scalar);
        return glyph == set.loading_index.end() ? nullptr : glyph->second;
    } catch (...) {
        return nullptr;
    }
}

void attach_glyph_source(void* const* table, std::string_view page, std::shared_ptr<GlyphSource> source) noexcept {
    if (!table) return;
    try {
        std::unique_lock lock(g_mutex);
        auto& font = font_of(table, page);
        std::lock_guard set_lock(font.set->mutex);
        if (!font.set->source) font.set->source = std::move(source);
    } catch (...) {
    }
}

float glyph_source_density(void* const* table) noexcept {
    if (!table) return 1.0f;
    try {
        std::shared_ptr<Set> set;
        {
            std::shared_lock lock(g_mutex);
            const auto found = g_fonts.find(identity(table));
            if (found == g_fonts.end()) return 1.0f;
            set = found->second.set;
        }
        std::lock_guard set_lock(set->mutex);
        return set->source ? set->source->density() : 1.0f;
    } catch (...) {
        return 1.0f;
    }
}

const NativeGlyph* draw_glyph(void* const* table, std::uint32_t scalar) noexcept {
    if (!table || !in_range(scalar)) return nullptr;
    try {
        std::shared_ptr<Set> set;
        {
            std::shared_lock lock(g_mutex);
            const auto found = g_fonts.find(identity(table));
            if (found == g_fonts.end()) return nullptr;
            set = found->second.set;
        }
        // A set is drawn into once sealed: before that its first font is still reading its file.
        if (!set->sealed.load(std::memory_order_acquire)) return nullptr;
        std::lock_guard set_lock(set->mutex);
        if (const auto added = set->added.find(scalar); added != set->added.end()) return &added->second;
        if (!set->source || set->refused.contains(scalar)) return nullptr;
        const Own own(*set);
        NativeGlyph record{};
        if (!set->source->draw(scalar, own, record)) {
            set->refused.insert(scalar);
            return nullptr;
        }
        const auto* glyph = &set->added.emplace(scalar, record).first->second;
        set->has_added.store(true, std::memory_order_release);
        return glyph;
    } catch (...) {
        return nullptr;
    }
}

std::optional<NativeGlyph> byte_glyph(void* const* table, std::uint32_t id, std::uint32_t scalar) noexcept {
    if (!table || id > 0xFF || !scalar) return std::nullopt;
    try {
        std::shared_ptr<Set> set;
        {
            std::shared_lock lock(g_mutex);
            const auto found = g_fonts.find(identity(table));
            if (found == g_fonts.end()) return std::nullopt;
            set = found->second.set;
        }
        std::lock_guard set_lock(set->mutex);
        if (!set->bytes_asked[id]) {
            set->bytes_asked[id] = true;
            NativeGlyph record{};
            if (set->source && set->source->draw_byte(scalar, record)) set->bytes[id] = record;
        }
        return set->bytes[id];
    } catch (...) {
        return std::nullopt;
    }
}

float shaped_em(void* const* table) noexcept {
    try {
        const auto set = set_of(table);
        if (!set || !set->sealed.load(std::memory_order_acquire)) return 0.0f;
        std::lock_guard set_lock(set->mutex);
        return set->source ? set->source->shaped_em(Own(*set)) : 0.0f;
    } catch (...) {
        return 0.0f;
    }
}

std::optional<std::uint32_t> shaped_token(void* const* table, const ShapeToken& token,
                                          const std::function<DrawnInk()>& draw) noexcept {
    try {
        const auto set = set_of(table);
        if (!set || !set->sealed.load(std::memory_order_acquire)) return std::nullopt;
        std::lock_guard set_lock(set->mutex);
        if (const auto known = set->tokens.find(token); known != set->tokens.end()) return known->second;
        NativeGlyph record{};
        if (!token.ink.family.empty()) {
            auto shape = set->shapes.find(token.ink);
            if (shape == set->shapes.end()) {
                // A picture that could not be drawn is not tried again: the page is full.
                NativeGlyph picture{};
                const bool drawn = set->source && set->source->draw_shape(draw(), picture);
                shape = set->shapes.emplace(token.ink, drawn ? std::optional(picture) : std::nullopt).first;
            }
            if (!shape->second) return std::nullopt;
            record = *shape->second;
        }
        record.x_offset = static_cast<std::int16_t>(record.x_offset + token.shift);
        record.y_offset = static_cast<std::int16_t>(record.y_offset + token.drop);
        record.advance = token.advance;
        auto scalar = set->next_token;
        while (scalar <= kLastShaped &&
               (!shaped_scalar(scalar) || sealed_glyph(*set, scalar) || set->added.contains(scalar)))
            ++scalar;
        if (scalar > kLastShaped) return std::nullopt;
        set->added.emplace(scalar, record);
        set->tokens.emplace(token, scalar);
        set->next_token = scalar + 1;
        set->has_added.store(true, std::memory_order_release);
        return scalar;
    } catch (...) {
        return std::nullopt;
    }
}

std::shared_ptr<const std::string> shaped_text(void* const* table, const std::string& key,
                                               const std::function<std::optional<std::string>()>& make) noexcept {
    // About a megabyte of texts; the game draws a few hundred at once.
    constexpr std::size_t kTexts = 4096;
    try {
        const auto set = set_of(table);
        if (!set) return {};
        {
            std::lock_guard set_lock(set->mutex);
            if (const auto known = set->texts.find(key); known != set->texts.end()) return known->second;
        }
        auto made = make();  // takes the lock for each character
        auto text = made ? std::make_shared<const std::string>(std::move(*made)) : nullptr;
        std::lock_guard set_lock(set->mutex);
        if (set->texts.size() >= kTexts) set->texts.clear();
        return set->texts.emplace(key, std::move(text)).first->second;
    } catch (...) {
        return {};
    }
}

GlyphSetUsage glyph_set_usage() noexcept {
    try {
        std::shared_lock lock(g_mutex);
        GlyphSetUsage usage;
        usage.fonts = g_fonts.size();
        for (const auto& [key, font] : g_fonts)
            if (!font.reads) ++usage.shared;
        for (const auto& [paths, page] : g_pages)
            if (const auto set = page.lock()) {
                ++usage.pages;
                const auto glyphs = set->size();
                usage.glyphs += glyphs;
                usage.bytes += glyphs * (sizeof(std::uint32_t) + sizeof(NativeGlyph));
                std::lock_guard set_lock(set->mutex);
                usage.drawn += set->added.size() - set->tokens.size();
                usage.shapes += set->shapes.size();
                usage.tokens += set->tokens.size();
                usage.texts += set->texts.size();
                usage.refused += set->refused.size();
                for (const auto& byte : set->bytes) usage.byte_glyphs += byte.has_value();
            }
        return usage;
    } catch (...) {
        return {};
    }
}

}  // namespace unicode_patch

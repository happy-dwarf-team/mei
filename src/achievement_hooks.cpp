#include "achievement_hooks.hpp"

#include <atomic>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "symbols.gen.hpp"

#include "achievements.hpp"
#include "engine_string.hpp"
#include "unicode_text.hpp"

namespace unicode_patch {

namespace {

using eu4unicode::EngineString;

anvil::HookOf<sym::achievement_name> g_name;
anvil::HookOf<sym::achievement_description> g_description;
anvil::HookOf<sym::sort_achievements> g_sort;
sym::Types::assign_editor_prefix::Pointer g_assign = nullptr;
sym::Types::string_destroy::Pointer g_destroy = nullptr;
std::atomic<bool> g_told_platform{false}, g_told_pinyin{false};

// The offsets the game's own code reads, from its verified bytes (symbols.toml).
constexpr std::size_t kPlatform = sym::Types::achievement_platform_read::offset;
constexpr std::size_t kNameSlot = sym::Types::achievement_platform_name_call::slot;
constexpr std::size_t kDescriptionSlot = sym::Types::achievement_platform_description_call::slot;
constexpr std::size_t kLocalName = sym::Types::achievement_local_name_read::offset;
constexpr std::size_t kLocalDescription = sym::Types::achievement_local_description_read::offset;
constexpr std::size_t kListData = sym::Types::achievement_list_data_read::offset;
constexpr std::size_t kListCount = sym::Types::achievement_list_count_read::offset;

std::string_view text(const EngineString* value) { return {value->data(), static_cast<std::size_t>(value->size)}; }

// The text the plugin gives instead of the game's, if any: the localisation's when it has
// the key, else the platform's when it is UTF-8, which the game would narrow to Windows-1252.
std::optional<std::string> chosen_text(const void* achievement, std::size_t local, std::size_t slot,
                                       std::string_view suffix) {
    if (achievement == nullptr) return std::nullopt;
    const auto* base = static_cast<const std::byte*>(achievement);
    const std::string_view localised = text(reinterpret_cast<const EngineString*>(base + local));
    if (localised_text(localised, suffix)) return std::string(localised);
    const void* platform = *reinterpret_cast<const void* const*>(base + kPlatform);
    if (platform == nullptr) return std::nullopt;
    using Getter = const EngineString* (*)(const void* self);
    const auto* vtable = *static_cast<const std::uintptr_t* const*>(platform);
    const auto getter = reinterpret_cast<Getter>(vtable[slot / sizeof(std::uintptr_t)]);
    const EngineString* value = getter(platform);
    if (value == nullptr) return std::nullopt;
    const std::string_view utf8 = text(value);
    if (utf8.empty() || !eu4unicode::valid_utf8(utf8)) return std::nullopt;
    if (!g_told_platform.exchange(true, std::memory_order_relaxed))
        anvil::Host{}.info("achievements: a text the localisation lacks comes from the platform as UTF-8");
    return std::string(utf8);
}

void* construct(void* result, const std::string& value) {
    // The game's empty string, which its assign fills.
    auto* target = static_cast<EngineString*>(result);
    std::memset(target, 0, sizeof(EngineString));
    target->capacity = 15;
    g_assign(target, value.data(), value.size());
    return result;
}

void* achievement_name(const void* achievement, void* result) noexcept {
    std::optional<std::string> chosen;
    try {
        chosen = chosen_text(achievement, kLocalName, kNameSlot, "_NAME");
    } catch (...) {
    }
    if (!chosen) return g_name.next(achievement, result);
    return construct(result, *chosen);
}

void* achievement_description(const void* achievement, void* result) noexcept {
    std::optional<std::string> chosen;
    try {
        chosen = chosen_text(achievement, kLocalDescription, kDescriptionSlot, "_DESC");
    } catch (...) {
    }
    if (!chosen) return g_description.next(achievement, result);
    return construct(result, *chosen);
}

// A name as the window shows it, through the hook above.
std::string displayed_name(const void* achievement) {
    EngineString value;
    achievement_name(achievement, &value);
    std::string name(text(&value));
    g_destroy(&value);
    return name;
}

// The game sorts by the names' bytes, which puts Chinese names in the order of their
// code points; a list of Chinese names goes in pinyin order instead.
void sort_achievements(void* list) noexcept {
    try {
        auto* base = static_cast<std::byte*>(list);
        const int count = *reinterpret_cast<const int*>(base + kListCount);
        auto* items = *reinterpret_cast<const void***>(base + kListData);
        if (count > 1 && items != nullptr) {
            std::vector<std::string> names;
            names.reserve(static_cast<std::size_t>(count));
            for (int i = 0; i < count; ++i) names.push_back(displayed_name(items[i]));
            if (chinese_names(names)) {
                const std::vector<const void*> before(items, items + count);
                const std::vector<std::size_t> order = pinyin_order(names);
                for (std::size_t i = 0; i < order.size(); ++i) items[i] = before[order[i]];
                if (!g_told_pinyin.exchange(true, std::memory_order_relaxed))
                    anvil::Host{}.info("achievements: a list of {} Chinese names sorted by pinyin", count);
                return;
            }
        }
    } catch (...) {
    }
    g_sort.next(list);
}

}  // namespace

std::size_t load_achievements(anvil::Host& host) {
    g_assign = host.function(sym::assign_editor_prefix);
    g_destroy = host.function(sym::string_destroy);
    host.hook(g_name, sym::achievement_name, achievement_name);
    host.hook(g_description, sym::achievement_description, achievement_description);
    host.hook(g_sort, sym::sort_achievements, sort_achievements);
    return 3;
}

}  // namespace unicode_patch

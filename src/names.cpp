#include "names.hpp"

#include <cstdint>
#include <string>
#include <string_view>

#include "symbols.gen.hpp"

#include "engine_string.hpp"
#include "localisation.hpp"
#include "name_order.hpp"

namespace unicode_patch {

namespace {

using anvil::Cpu;
using eu4unicode::EngineString;

// Fields read in EU4 1.37.5 (the original's native_name_order.hpp and the lab's notes): a person's
// culture, a culture's key and group, a culture group's key.
constexpr std::uintptr_t kPersonCulture = 0x60, kCultureKey = 0x48, kCultureGroup = 0x88, kGroupKey = 0x38;

struct Natives {
    sym::Types::append_text::Pointer append = nullptr;
    sym::Types::assign_editor_prefix::Pointer assign = nullptr;
    // Where the call in 0xA4BAA0 returns: that caller's name stays in the game's order.
    std::uintptr_t ruler_leader_return = 0;
} g;

std::string_view text(const void* value) {
    const auto* s = static_cast<const EngineString*>(value);
    return {s->data(), static_cast<std::size_t>(s->size)};
}

std::string_view key_at(std::uintptr_t object, std::uintptr_t offset) {
    return object == 0 ? std::string_view{} : text(reinterpret_cast<const void*>(object + offset));
}

std::uintptr_t pointer_at(std::uintptr_t object, std::uintptr_t offset) {
    return object == 0 ? 0 : *reinterpret_cast<const std::uintptr_t*>(object + offset);
}

// The culture's order of names, only with a Chinese, Japanese or Korean translation: an English
// game keeps the game's order, but for a mod's mark.
std::optional<eu4unicode::NamePolicy> order_of(std::uintptr_t culture) {
    if (culture == 0 || !cjk_translation()) return std::nullopt;
    return culture_name_order(key_at(culture, kCultureKey), key_at(pointer_at(culture, kCultureGroup), kGroupKey));
}

// The game's append of " " + family to `name`, or the name in family-first order in its place.
void* join(void* name, std::string_view suffix, std::uintptr_t culture) {
    std::string joined;
    try {
        if (suffix.starts_with(' ')) joined = family_first_name(text(name), suffix.substr(1), order_of(culture));
    } catch (...) {
        joined.clear();
    }
    if (joined.empty()) return g.append(name, suffix.data(), suffix.size());
    return g.assign(name, joined.data(), joined.size());
}

// The original's person_name_hook: the full name's given name in rbx gets " " + the dynasty from
// [rbp-48h]; the person is in rdi. 0xA4B2C0 keeps rbp at rsp after its three pushes, so its return
// address is at [rbp+18h].
void person_name(Cpu& c) noexcept {
    const auto* suffix = reinterpret_cast<const EngineString*>(c.rbp - 0x48);
    void* name = reinterpret_cast<void*>(c.rbx);
    const std::string_view family{suffix->data(), static_cast<std::size_t>(suffix->size)};
    const auto caller = *reinterpret_cast<const std::uintptr_t*>(c.rbp + 0x18);
    if (caller == g.ruler_leader_return) {
        c.rax = reinterpret_cast<std::uintptr_t>(g.append(name, family.data(), family.size()));
        return;
    }
    c.rax = reinterpret_cast<std::uintptr_t>(join(name, family, pointer_at(c.rdi, kPersonCulture)));
}

// The heir's given name in rcx gets " " + the dynasty (rdx, r8 bytes); the heir is in rbx.
void heir_name(Cpu& c) noexcept {
    const std::string_view suffix{reinterpret_cast<const char*>(c.rdx), static_cast<std::size_t>(c.r8)};
    c.rax = reinterpret_cast<std::uintptr_t>(join(reinterpret_cast<void*>(c.rcx), suffix, pointer_at(c.rbx, kPersonCulture)));
}

// A generated person: the given names in rcx, each with a space after it, get the family name
// (rdx, r8 bytes); the culture is in r14.
void generated_name(Cpu& c) noexcept {
    void* name = reinterpret_cast<void*>(c.rcx);
    const std::string_view family{reinterpret_cast<const char*>(c.rdx), static_cast<std::size_t>(c.r8)};
    std::string joined;
    try {
        joined = generated_family_first_name(text(name), family, order_of(c.r14));
    } catch (...) {
        joined.clear();
    }
    c.rax = reinterpret_cast<std::uintptr_t>(joined.empty() ? g.append(name, family.data(), family.size())
                                                            : g.assign(name, joined.data(), joined.size()));
}

// A mercenary company's new leader: the given name in rcx gets " " + the family name (rdx, r8
// bytes); the culture is in r14.
void mercenary_leader_name(Cpu& c) noexcept {
    const std::string_view suffix{reinterpret_cast<const char*>(c.rdx), static_cast<std::size_t>(c.r8)};
    c.rax = reinterpret_cast<std::uintptr_t>(join(reinterpret_cast<void*>(c.rcx), suffix, c.r14));
}

// The dynasty's name as a localisation property: the function's tail jump assigns the name (rdx,
// r8 bytes) to its result in rcx and returns it; the block's end is the function's ret.
void dynasty_name(Cpu& c) noexcept {
    std::string_view name{reinterpret_cast<const char*>(c.rdx), static_cast<std::size_t>(c.r8)};
    // The space a mod writes after a marked name stays, for templates that put the given name
    // right after it.
    if (const auto marked = strip_family_mark(name)) name = *marked;
    c.rax = reinterpret_cast<std::uintptr_t>(g.assign(reinterpret_cast<void*>(c.rcx), name.data(), name.size()));
}

// The dynasty map mode copies a dynasty's name (rdx) into its label (rcx, r8 bytes) with strncpy.
void dynasty_map_label(Cpu& c) noexcept {
    char* label = reinterpret_cast<char*>(c.rcx);
    const char* source = reinterpret_cast<const char*>(c.rdx);
    const auto size = static_cast<std::size_t>(c.r8);
    // The name is a std::string's text, so it ends with a zero; a marked name may be longer than
    // the label by its mark and its space.
    std::size_t length = 0;
    while (source != nullptr && length < size + 64 && source[length] != 0) ++length;
    const std::string_view name{source, length};
    if (strip_family_mark(name)) {
        copy_label(label, size, dynasty_label(name));
    } else {
        // strncpy's own copy: the game's label as before.
        std::size_t i = 0;
        for (; i < size && i < length; ++i) label[i] = source[i];
        for (; i < size; ++i) label[i] = 0;
    }
    c.rax = reinterpret_cast<std::uintptr_t>(label);
}

void set_natives(anvil::Host& host) {
    g.append = host.function(sym::append_text);
    g.assign = host.function(sym::assign_editor_prefix);
    g.ruler_leader_return = reinterpret_cast<std::uintptr_t>(host.address(sym::ruler_leader_name_call_a4bef2)) + 5;
}

}  // namespace

std::size_t load_names(anvil::Host& host, std::vector<anvil::Change>& changes) {
    set_natives(host);
    const auto start = changes.size();
    changes.push_back(host.replace_block(sym::person_name_block, person_name));
    changes.push_back(host.replace_block(sym::heir_succeeds_name_call_319257, heir_name));
    changes.push_back(host.replace_block(sym::heir_regency_name_call_319324, heir_name));
    changes.push_back(host.replace_block(sym::dynasty_name_assign_jump_5b9c0d, dynasty_name));
    changes.push_back(host.replace_block(sym::dynasty_map_label_copy_call_10ab97c, dynasty_map_label));
    return changes.size() - start;
}

std::size_t load_generated_names(anvil::Host& module, std::vector<anvil::Change>& changes) {
    set_natives(module);
    const auto start = changes.size();
    changes.push_back(module.replace_block(sym::generated_name_call_3142f7, generated_name));
    changes.push_back(module.replace_block(sym::mercenary_leader_name_call_868c0f, mercenary_leader_name));
    return changes.size() - start;
}

}  // namespace unicode_patch

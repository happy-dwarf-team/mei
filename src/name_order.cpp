#include "name_order.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace unicode_patch {

namespace {

using eu4unicode::NameOrder;
using eu4unicode::NamePolicy;
using eu4unicode::NameSeparator;

// As EU4 Harmony: the groups whose people put the family name first, the cultures in them that
// do not, and Vietnamese, in another group. 00_cultures.txt of EU4 1.37.5.
constexpr std::array<std::string_view, 3> kFamilyFirstGroups{"east_asian", "korean_g", "japanese_g"};
constexpr std::array<std::string_view, 3> kGivenFirstInGroups{"tibetan_new", "altaic_new", "zhuang_new"};
constexpr std::array<std::string_view, 2> kManchu{"manchu", "manchu_new"};

template <std::size_t N> bool listed(const std::array<std::string_view, N>& list, std::string_view key) {
    return std::find(list.begin(), list.end(), key) != list.end();
}

std::string_view trim_trailing_spaces(std::string_view text) {
    while (!text.empty() && text.back() == ' ') text.remove_suffix(1);
    return text;
}

}  // namespace

std::optional<NamePolicy> culture_name_order(std::string_view culture, std::string_view group) {
    if (listed(kManchu, culture)) return NamePolicy{NameOrder::surname_first, NameSeparator::space};
    if (NamePolicy policy; eu4unicode::culture_name_policy(culture, policy)) return policy;
    if (culture == "vietnamese" || (listed(kFamilyFirstGroups, group) && !listed(kGivenFirstInGroups, culture)))
        return NamePolicy{NameOrder::surname_first, NameSeparator::automatic};
    return std::nullopt;
}

std::optional<std::string_view> strip_family_mark(std::string_view name) {
    if (name.starts_with("\xC2\xBF")) return name.substr(2);
    if (!name.empty() && static_cast<unsigned char>(name.front()) == 0xBF) return name.substr(1);
    return std::nullopt;
}

std::string family_first_name(std::string_view given, std::string_view family, const std::optional<NamePolicy>& order) {
    const auto marked = strip_family_mark(family);
    if (!marked && !order) return {};
    // A mod's space after a marked name ("¿爱新觉罗 ") is its separator; an unmarked one is not.
    family = marked ? *marked : trim_trailing_spaces(family);
    if (marked) given = strip_family_mark(given).value_or(given);
    if (trim_trailing_spaces(family).empty()) return {};
    if (given.empty()) return marked ? std::string(trim_trailing_spaces(family)) : std::string{};
    // As the original: a marked name of a culture with no order of its own joins without a space.
    NamePolicy policy = order.value_or(NamePolicy{NameOrder::surname_first, NameSeparator::none});
    policy.order = NameOrder::surname_first;
    return eu4unicode::format_person_name(given, family, policy);
}

std::string generated_family_first_name(std::string_view given, std::string_view family,
                                        const std::optional<NamePolicy>& order) {
    // The game ends each given name with a space before it appends the family name.
    if (given.ends_with(' ')) given.remove_suffix(1);
    return family_first_name(given, family, order);
}

std::string_view dynasty_label(std::string_view name) {
    const auto marked = strip_family_mark(name);
    return marked ? trim_trailing_spaces(*marked) : name;
}

void copy_label(char* target, std::size_t size, std::string_view source) {
    if (target == nullptr || size == 0) return;
    std::size_t length = std::min(source.size(), size - 1);
    // Back to the start of a character: never a continuation byte first.
    if (length < source.size())
        while (length > 0 && (static_cast<unsigned char>(source[length]) & 0xC0) == 0x80) --length;
    std::memcpy(target, source.data(), length);
    std::memset(target + length, 0, size - length);
}

}  // namespace unicode_patch

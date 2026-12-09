// People's names family name first, the rules of names.cpp without the game. The game joins a
// person's given name, a space and the family name ("Qizhen Zhu", "祁镇 朱"). With a Chinese,
// Japanese or Korean translation, a person whose culture writes the family name first gets it
// first: the original's cultures (name_policy.cpp: Chinese, Korean, Japanese, Hungarian) and, as
// EU4 Harmony, the rest of the East Asian, Korean and Japanese culture groups and Vietnamese,
// with no space between two CJK names ("朱祁镇"), and Manchu, which keeps the space
// ("爱新觉罗 努尔哈赤"). A family name a mod marks with a leading ¿ comes first in any language,
// without the mark, keeping a space the mod wrote after it ("¿爱新觉罗 ").
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "name_policy.hpp"

namespace unicode_patch {

// How a culture orders a person's names, from its key and its group's key (common/cultures);
// none: given name first, as the game.
std::optional<eu4unicode::NamePolicy> culture_name_order(std::string_view culture, std::string_view group);

// A name without a mod's leading family-name mark (¿, in UTF-8 or as the Windows-1252 byte);
// none when it has no mark.
std::optional<std::string_view> strip_family_mark(std::string_view name);

// The name the game joins as `given`, a space and `family`, family name first: by `order` (the
// culture's, given only with a CJK translation) or by the mark on `family`. Empty: the game's
// order. A ¿ the mod also put on the given name goes too.
std::string family_first_name(std::string_view given, std::string_view family,
                              const std::optional<eu4unicode::NamePolicy>& order);

// The same for a generated person (0x313F40), whose given names each end with a space.
std::string generated_family_first_name(std::string_view given, std::string_view family,
                                        const std::optional<eu4unicode::NamePolicy>& order);

// A dynasty's name as the map labels it: without the mark and the space after it; `name` itself
// when it has no mark.
std::string_view dynasty_label(std::string_view name);

// Copies `source` into a `size`-byte C string as the map label does, cut on a whole UTF-8
// character with room for the terminating zero, the rest zeros.
void copy_label(char* target, std::size_t size, std::string_view source);

}  // namespace unicode_patch

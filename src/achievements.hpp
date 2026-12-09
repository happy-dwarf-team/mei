// The achievements window in the translation's words and order (after EU4 Harmony's
// achievements module, MIT). The game localises each achievement's name and description
// when it reads common/achievements.txt (the localisation's <key>_NAME and <key>_DESC),
// but its getters (achievement_name, achievement_description) prefer the platform's text:
// Steam carries EU4's achievements in its four languages only and the game narrows that
// UTF-8 text to Windows-1252, so a translation mod's achievements_l_<lang>.yml stayed
// hidden while online. Mei takes the localisation's text when it has the key, Steam's
// text as UTF-8 when it does not, and sorts a list of Chinese names by pinyin, where the
// game sorts by the bytes of the names.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace unicode_patch {

// Whether a localised text is the translation's own. When the localisation has no such
// key the game stores the key itself (0x14B34A0): an ASCII word such as ACH_FOO_NAME,
// which ends with `suffix` ("_NAME" or "_DESC") and has no space.
bool localised_text(std::string_view text, std::string_view suffix) noexcept;

// What a name sorts by: the UTF-8 text without the game's colour markers (§Y ... §!).
std::string plain_name(std::string_view text);

// Whether a list of UTF-8 names is Chinese: some name has a Han character and none has
// kana or Hangul, which a Japanese or Korean list has.
bool chinese_names(const std::vector<std::string>& names) noexcept;

// Windows' "zh-CN" sort key of a name's plain text: pinyin order, with Latin letters in
// alphabetical order before Han. The text's bytes when Windows gives no key (invalid UTF-8).
std::string pinyin_sort_key(std::string_view text);

// The order of a list of names by their pinyin keys, ties by their bytes, stable: for
// each place, the index of the name that goes there.
std::vector<std::size_t> pinyin_order(const std::vector<std::string>& names);

}  // namespace unicode_patch

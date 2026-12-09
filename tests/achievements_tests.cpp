// The achievements window: which localised texts are the translation's own, which lists
// are Chinese, and the pinyin order of their names (Windows' "zh-CN" collation).
#include "achievements.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++g_failures;
    }
}

std::string utf8(const char8_t* text) { return reinterpret_cast<const char*>(text); }

std::vector<std::string> sorted(const std::vector<std::string>& names) {
    std::vector<std::string> out;
    for (const std::size_t i : unicode_patch::pinyin_order(names)) out.push_back(names[i]);
    return out;
}

}  // namespace

int achievements_tests() {
    using unicode_patch::chinese_names;
    using unicode_patch::localised_text;
    using unicode_patch::pinyin_sort_key;
    using unicode_patch::plain_name;

    // The game stores the key itself when the localisation lacks it.
    check(localised_text(utf8(u8"为了荣耀"), "_NAME"), "a translated name");
    check(localised_text("For the Glory", "_NAME"), "an English name");
    check(!localised_text("ACH_FOR_THE_GLORY_NAME", "_NAME"), "a missing name's key");
    check(!localised_text("ach_custom_DESC", "_DESC"), "a missing description's key");
    check(localised_text("ACH_FOR_THE_GLORY_NAME", "_DESC"), "another suffix is text");
    check(localised_text("Not a KEY_NAME", "_NAME"), "a text with a space is text");
    check(!localised_text("", "_NAME"), "an empty text");

    check(plain_name(utf8(u8"§Y为了荣耀§!")) == utf8(u8"为了荣耀"), "colour markers go");
    check(plain_name(utf8(u8"大明")) == utf8(u8"大明"), "a 0xA7 inside a character stays");  // 大 is E5 A4 A7

    check(chinese_names({"Basileus", utf8(u8"为了荣耀")}), "Han names are Chinese");
    check(!chinese_names({"Basileus", "For the Glory"}), "English names are not");
    check(!chinese_names({utf8(u8"栄光のために"), utf8(u8"大明")}), "kana makes a list Japanese");
    check(!chinese_names({utf8(u8"영광을 위하여"), utf8(u8"大明")}), "Hangul makes a list Korean");
    check(!chinese_names({}), "an empty list");

    // Harmony's case: Latin letters first, then Han by pinyin (a, ba, da, qiang, wei).
    const std::vector<std::string> names{utf8(u8"为了荣耀"), utf8(u8"强大的陆军"), utf8(u8"巴塞尔"), utf8(u8"阿兹特克"),
                                         utf8(u8"大明"),     "Basileus",             "An early Reich"};
    const std::vector<std::string> pinyin{"An early Reich",      "Basileus",         utf8(u8"阿兹特克"), utf8(u8"巴塞尔"),
                                          utf8(u8"大明"),        utf8(u8"强大的陆军"), utf8(u8"为了荣耀")};
    check(sorted(names) == pinyin, "pinyin order");
    // By code points (the game's order) 为 (U+4E3A) came before 大 (U+5927).
    check(names[0] < names[4], "the game's byte order differs");

    check(pinyin_sort_key(utf8(u8"§Y为了荣耀§!")) == pinyin_sort_key(utf8(u8"为了荣耀")), "colours do not move a name");
    check(pinyin_sort_key("").empty(), "an empty name has an empty key");
    check(pinyin_sort_key("\xFF\xFE") == "\xFF\xFE", "invalid UTF-8 sorts by its bytes");

    // Equal keys go by the names' bytes, as the game's sort; equal names keep their order.
    const std::vector<std::string> same{utf8(u8"大明"), utf8(u8"§Y大明§!"), utf8(u8"大明")};
    check(unicode_patch::pinyin_order(same) == std::vector<std::size_t>{1, 0, 2}, "ties by bytes, then stable");
    return g_failures;
}

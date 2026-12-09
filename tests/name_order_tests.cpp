// People's names family name first (name_order.hpp): the cultures that write it so, a mod's ¿
// mark, generated names and the dynasty's map label.
#include "name_order.hpp"

#include <cstdio>
#include <string>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++g_failures;
    }
}

std::string utf8(const char8_t* text) { return reinterpret_cast<const char*>(text); }

}  // namespace

int name_order_tests() {
    using eu4unicode::NameOrder;
    using eu4unicode::NameSeparator;
    using unicode_patch::copy_label;
    using unicode_patch::culture_name_order;
    using unicode_patch::dynasty_label;
    using unicode_patch::family_first_name;
    using unicode_patch::generated_family_first_name;
    using unicode_patch::strip_family_mark;

    // The cultures: the original's list, and as EU4 Harmony the whole groups, Vietnamese and Manchu.
    const auto separator = [&](std::string_view culture, std::string_view group) {
        const auto order = culture_name_order(culture, group);
        return order ? order->separator : NameSeparator::space;
    };
    check(culture_name_order("chihan", "east_asian").has_value(), "Han Chinese");
    check(culture_name_order("korean", "korean_g").has_value(), "Korean");
    check(culture_name_order("japanese", "japanese_g").has_value(), "Japanese");
    check(culture_name_order("hungarian", "carpathian").has_value(), "Hungarian, as the original");
    check(culture_name_order("min", "east_asian").has_value(), "a culture of the East Asian group the original does not list");
    check(culture_name_order("ainu", "japanese_g").has_value(), "a culture of the Japanese group the original does not list");
    check(culture_name_order("vietnamese", "southeastasian_group").has_value(), "Vietnamese");
    check(separator("vietnamese", "southeastasian_group") == NameSeparator::automatic, "Vietnamese closes CJK spaces");
    check(separator("manchu", "evenks") == NameSeparator::space, "Manchu keeps the space");
    check(separator("manchu_new", "east_asian") == NameSeparator::space, "the Empire of China's Manchu too");
    check(!culture_name_order("tibetan_new", "east_asian"), "Tibetan in the East Asian group stays given first");
    check(!culture_name_order("zhuang_new", "east_asian"), "so does Zhuang");
    check(!culture_name_order("khmer", "southeastasian_group"), "Khmer");
    check(!culture_name_order("english", "british"), "English");

    // The mark.
    check(strip_family_mark(utf8(u8"¿朱")) == utf8(u8"朱"), "the mark in UTF-8");
    check(strip_family_mark("\xBF" "Zhu") == std::string_view("Zhu"), "the mark as the Windows-1252 byte");
    check(!strip_family_mark(utf8(u8"朱")), "no mark");

    const auto chinese = culture_name_order("chihan", "east_asian");
    const auto manchu = culture_name_order("manchu", "evenks");
    const std::optional<eu4unicode::NamePolicy> none;

    // Rulers, heirs and consorts (0xA4B2C0, 0x318870): the given name, regnal number included.
    check(family_first_name(utf8(u8"祁镇"), utf8(u8"朱"), chinese) == utf8(u8"朱祁镇"), "Chinese names close the space");
    check(family_first_name(utf8(u8"元璋 II"), utf8(u8"朱"), chinese) == utf8(u8"朱元璋 II"), "the regnal number stays after");
    check(family_first_name("Qizhen", "Zhu", chinese) == "Zhu Qizhen", "Latin letters keep a space");
    check(family_first_name(utf8(u8"充善"), utf8(u8"爱新觉罗"), manchu) == utf8(u8"爱新觉罗 充善"), "Manchu keeps the space");
    check(family_first_name(utf8(u8"充善"), utf8(u8"爱新觉罗 "), manchu) == utf8(u8"爱新觉罗 充善"),
          "an unmarked space after the family name is not doubled");
    check(family_first_name(utf8(u8"祁镇"), utf8(u8"朱 "), chinese) == utf8(u8"朱祁镇"), "nor kept between CJK names");
    check(family_first_name(utf8(u8"祁镇"), utf8(u8"朱"), none).empty(), "no order (no CJK translation): the game's");
    check(family_first_name("", utf8(u8"朱"), chinese).empty(), "no given name: the game's");
    check(family_first_name(utf8(u8"祁镇"), "", chinese).empty(), "no family name: the game's");

    // A mod's mark, in any language and culture.
    check(family_first_name(utf8(u8"元璋"), utf8(u8"¿朱"), none) == utf8(u8"朱元璋"), "a marked Han name");
    check(family_first_name(utf8(u8"努尔哈赤"), utf8(u8"¿爱新觉罗 "), none) == utf8(u8"爱新觉罗 努尔哈赤"),
          "the space a mod writes after a marked name stays");
    check(family_first_name(utf8(u8"¿季犛"), utf8(u8"¿胡"), none) == utf8(u8"胡季犛"), "a mark on the given name goes too");
    check(family_first_name("", utf8(u8"¿爱新觉罗 "), none) == utf8(u8"爱新觉罗"), "a marked name alone");
    check(family_first_name("Nurhaci", "\xBF" "Aisin Gioro ", none) == "Aisin Gioro Nurhaci", "the Windows-1252 mark");
    check(family_first_name(utf8(u8"努尔哈赤"), utf8(u8"¿爱新觉罗"), manchu) == utf8(u8"爱新觉罗 努尔哈赤"),
          "a marked name takes the culture's separator");

    // Generated people (0x313F40): each given name ends with a space.
    check(generated_family_first_name(utf8(u8"长芳 "), utf8(u8"袁"), chinese) == utf8(u8"袁长芳"), "a generated Chinese name");
    check(generated_family_first_name(utf8(u8"塔克世 "), utf8(u8"爱新觉罗"), manchu) == utf8(u8"爱新觉罗 塔克世"),
          "a generated Manchu name");
    check(generated_family_first_name(utf8(u8"尚烈 "), utf8(u8"¿朱"), none) == utf8(u8"朱尚烈"), "a generated marked name");
    check(generated_family_first_name(utf8(u8"哈剌 旭烈兀 "), utf8(u8"¿苏伦 赤那 "), none) ==
              utf8(u8"苏伦 赤那 哈剌 旭烈兀"),
          "two given names and a marked family name of two words");
    check(generated_family_first_name(utf8(u8"亚诺什 "), utf8(u8"匈雅提"), none).empty(), "no order: the game's");

    // The dynasty's map label.
    check(dynasty_label(utf8(u8"¿爱新觉罗 ")) == utf8(u8"爱新觉罗"), "the label drops the mark and the space");
    check(dynasty_label("von Habsburg") == "von Habsburg", "an unmarked name stays");
    char label[10];
    copy_label(label, sizeof label, utf8(u8"爱新觉罗"));
    check(std::string(label) == utf8(u8"爱新觉"), "cut on a whole character");
    check(label[9] == 0, "the terminating zero");
    copy_label(label, sizeof label, "Zhu");
    check(std::string(label) == "Zhu" && label[4] == 0 && label[9] == 0, "a short name, the rest zeros");
    return g_failures;
}

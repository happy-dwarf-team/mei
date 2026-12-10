// The log notes about settings that do nothing as set.
#include "settings_notes.hpp"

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

}  // namespace

int settings_notes_tests() {
    using unicode_patch::search_off_note;
    using unicode_patch::SettingState;
    using unicode_patch::skipped_settings_note;

    const SettingState defaults{true, true, true, true, true, true};
    check(skipped_settings_note(defaults).empty(), "the defaults skip nothing");
    check(search_off_note(defaults).empty(), "the defaults need no warning");

    SettingState off = defaults;
    off.utf8_localization = false;
    check(skipped_settings_note(off) ==
              "utf8_scripts, bundled_fonts, cjk_dates and utf8_save_names need utf8_localization, which is off: skipped",
          "all four skipped");
    check(search_off_note(off).empty(), "search off matters only with the import");

    SettingState one{false, true, false, true, false, false};
    check(skipped_settings_note(one) == "bundled_fonts needs utf8_localization, which is off: skipped", "one skipped");

    SettingState two{false, true, true, false, false, true};
    check(skipped_settings_note(two) == "utf8_scripts and utf8_save_names need utf8_localization, which is off: skipped",
          "two skipped");

    check(skipped_settings_note({false, false, false, false, false, false}).empty(), "nothing on, nothing skipped");

    SettingState no_search = defaults;
    no_search.search = false;
    check(!search_off_note(no_search).empty(), "the import without the search warns");
    check(skipped_settings_note(no_search).empty(), "and skips nothing");

    SettingState fonts = defaults;
    fonts.system_glyphs = true;
    check(fonts_note(fonts).empty(), "Mei's fonts with the run-time glyphs: no note");
    fonts.mod_fonts = true;
    check(fonts_note(fonts).empty(), "and a mod's fonts with them");
    fonts.system_glyphs = false;
    check(fonts_note(fonts) ==
              "bundled_fonts and mod_fonts need system_glyphs, which is off: the game's and the mods' fonts stay",
          "both fonts without the run-time glyphs");
    fonts.mod_fonts = false;
    check(fonts_note(fonts) == "bundled_fonts needs system_glyphs, which is off: the game's fonts stay",
          "Mei's fonts without the run-time glyphs");
    fonts.system_glyphs = true;
    fonts.bundled_fonts = false;
    fonts.mod_fonts = true;
    check(fonts_note(fonts) == "mod_fonts needs bundled_fonts, which is off: the mods' fonts stay",
          "a mod's fonts without Mei's");
    fonts.utf8_localization = false;
    check(fonts_note(fonts).empty() && skipped_settings_note(fonts).find("mod_fonts") != std::string::npos,
          "without the localisation import the skipped note names mod_fonts");
    return g_failures;
}

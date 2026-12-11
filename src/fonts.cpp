#include "fonts.hpp"

#include <windows.h>

#include <atomic>
#include <filesystem>
#include <format>
#include <string_view>

#include "symbols.gen.hpp"

#include "engine_string.hpp"
#include "glyph_cells.hpp"
#include "localisation.hpp"
#include "system_fonts.hpp"

namespace unicode_patch {
namespace {

constexpr std::string_view kPrefix = "gfx/fonts/";
constexpr std::string_view kMei = "gfx/fonts/mei/";

sym::Types::resolve_resource::Pointer g_resolve = nullptr;
sym::Types::assign_editor_prefix::Pointer g_assign = nullptr;
std::filesystem::path g_game_dir;
bool g_mod_fonts = false;

std::atomic<std::uint32_t> g_replaced{0}, g_kept{0}, g_unavailable{0}, g_vanilla{0}, g_before_localisation{0}, g_mods{0};

std::filesystem::path utf8_path(std::string_view text) {
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

// Whether the game takes a font from its own folder: the first mounted source of its
// .fnt (the game's resolver, as the original's native_font_source uses it). A mod's
// font stays even without CJK glyphs: Korean packs that need no DLL draw Hangul from
// pairs of Latin-1 glyphs of their own fonts.
bool game_font(std::string_view path) {
    const std::string fnt = std::string(path) + ".fnt";
    const auto* mount = static_cast<const std::byte*>(g_resolve(fnt.c_str()));
    if (!mount) return false;
    const auto root = *reinterpret_cast<const char* const*>(mount + 8);
    const auto prefix = *reinterpret_cast<const char* const*>(mount + 16);
    if (!root || (prefix && *prefix)) return false;
    std::error_code error;
    return std::filesystem::equivalent(utf8_path(root), g_game_dir, error) && !error;
}

// Mei's fonts have no glyphs but those drawn from the system's fonts, so where these draw nothing the
// game keeps its own: without Chinese, Japanese or Korean text, but with the rest. Asked once, at the
// first font Mei's would take the place of, when the translation's language is known.
bool system_fonts_work() {
    static const bool work = [] {
        const auto language = translation_language();
        if (system_fonts_draw(language, language_faces(language))) return true;
        anvil::Host{}.warn("Mei's fonts stay off and the game keeps its own: Windows' fonts draw no {} text ({})",
                           language_name(language), system_glyph_failure());
        return false;
    }();
    return work;
}

// The font the game draws the names on the map with; another font of the map's size is some mod's
// text in the interface, whose shader does not draw from Mei's map page (map_field.hpp).
constexpr std::string_view kMapFont = "tahoma_60", kMapPage = "map";

void redirect(eu4unicode::EngineString* path, std::string_view font) {
    const std::string_view requested(path->data(), static_cast<std::size_t>(path->size));
    if (!requested.starts_with(kPrefix) || requested.starts_with(kMei)) return;
    const auto name = requested.substr(kPrefix.size());
    const bool own = game_font(requested);
    // A mod's font stays unless the player has Mei draw those too (mod_fonts), and then only
    // with a CJK translation: a Korean pack that draws Hangul from Latin-1 pairs has none.
    if (!own && !g_mod_fonts) {
        if (!mei_font_for(name, false).empty()) ++g_kept;
        return;
    }
    const auto atlas = mei_font_for(name, !own);
    if (atlas.empty() || (atlas == kMapPage && font != kMapFont)) {
        if (!own) ++g_kept;
        return;
    }
    if (!own && !drawn_translation()) {
        ++g_kept;
        return;
    }
    // Without a translation into Chinese, Japanese, Korean or a joined script the game draws its own
    // text in its own fonts, exactly as without Mei (English, French, German and Spanish).
    if (!drawn_translation()) {
        ++g_vanilla;
        if (!localisation_counts().values) ++g_before_localisation;
        return;
    }
    if (!system_fonts_work()) {
        ++g_unavailable;
        return;
    }
    const std::string replacement = std::string(kMei) + std::string(atlas);
    if (!g_resolve((replacement + ".fnt").c_str())) {
        // The fonts come with Mei's mod; a plugin installed without it has none.
        if (g_unavailable++ == 0)
            anvil::Host{}.warn("Mei's fonts are not in the game's files ({}); is Mei's mod enabled?", kMei);
        return;
    }
    g_assign(path, replacement.data(), replacement.size());
    ++(own ? g_replaced : g_mods);
}

}  // namespace

void redirect_font(void* font) noexcept {
    // The font's name, its path and its path for the large interface (the original's offsets).
    const auto* name = reinterpret_cast<const eu4unicode::EngineString*>(static_cast<std::byte*>(font) + 0x18);
    for (const auto offset : {0xE0, 0x100}) {
        try {
            redirect(reinterpret_cast<eu4unicode::EngineString*>(static_cast<std::byte*>(font) + offset),
                     {name->data(), static_cast<std::size_t>(name->size)});
        } catch (const std::exception& e) {
            anvil::Host{}.warn("font redirect failed: {}", e.what());
        }
    }
}

bool load_font_redirect(anvil::Host& host, bool mod_fonts) {
    g_mod_fonts = mod_fonts;
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    g_game_dir = std::filesystem::path(exe).parent_path();
    g_resolve = host.function(sym::resolve_resource);
    g_assign = host.function(sym::assign_editor_prefix);
    return g_resolve && g_assign;
}

std::string font_redirect_summary() {
    const auto cjk = localisation_counts().cjk, joined = localisation_counts().joined;
    return std::format("Mei's fonts: {} font paths replaced, {} of mods kept, {} of the game kept ({}){}{}{}",
                       g_replaced.load(), g_kept.load(), g_vanilla.load(),
                       cjk_translation()     ? std::format("a CJK translation: {} values", cjk)
                       : drawn_translation() ? std::format("a translation in {}: {} values", language_name(translation_language()), joined)
                                             : std::format("no CJK translation: {} values with CJK characters", cjk),
                       g_mod_fonts ? std::format(", {} of mods drawn by Mei (mod_fonts)", g_mods.load()) : "",
                       g_unavailable ? std::format(", {} not replaced (no fonts)", g_unavailable.load()) : "",
                       g_before_localisation ? std::format(", {} asked for before the localisation", g_before_localisation.load())
                                             : "");
}

}  // namespace unicode_patch

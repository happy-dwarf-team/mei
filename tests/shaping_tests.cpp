// Text in joined scripts (shaping.cpp, glyph_sets.cpp): which texts need shaping, the private
// characters that stand for one, and how a font's page keeps them.
#include "glyph_sets.hpp"
#include "localisation.hpp"
#include "shaping.hpp"
#include "system_fonts.hpp"
#include "unicode_text.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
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

using namespace unicode_patch;

std::string u8(const char8_t* text) { return reinterpret_cast<const char*>(text); }

// A page that takes every glyph and remembers what each private character stands for.
struct Page {
    std::map<std::uint32_t, ShapeToken> tokens;
    std::map<ShapeToken, std::uint32_t> known;
    std::size_t inked = 0;
    std::size_t room = 100000;

    std::optional<std::uint32_t> token(const ShapeToken& token, const std::function<DrawnInk()>& draw) {
        if (const auto found = known.find(token); found != known.end()) return found->second;
        if (tokens.size() >= room) return std::nullopt;
        if (!token.ink.family.empty() && draw().coverage.width) ++inked;
        const auto scalar = kFirstShaped + static_cast<std::uint32_t>(tokens.size());
        tokens.emplace(scalar, token);
        known.emplace(token, scalar);
        return scalar;
    }
    std::optional<std::string> shape(std::string_view text, float width = 0, bool formatted = true, float scale = 1) {
        InlineMetrics metrics;
        metrics.icon = [](std::string_view) { return 20.0f; };
        ShapeRequest request;
        request.em = 24;
        request.width = width;
        request.scale = scale;
        request.formatted = formatted;
        return shape_text(text, request, metrics,
                          [this](const ShapeToken& t, const std::function<DrawnInk()>& draw) { return token(t, draw); });
    }
    // The tokens of each line, in the order they are drawn.
    std::vector<std::vector<ShapeToken>> lines(std::string_view text) const {
        std::vector<std::vector<ShapeToken>> result(1);
        while (!text.empty()) {
            const auto scalar = eu4unicode::decode(text);
            if (scalar.value == '\n') result.emplace_back();
            if (const auto found = tokens.find(scalar.value); found != tokens.end()) result.back().push_back(found->second);
            text.remove_prefix(scalar.bytes);
        }
        return result;
    }
};

int width_of(const std::vector<ShapeToken>& line) {
    int width = 0;
    for (const auto& token : line) width += token.advance;
    return width;
}

void which_texts() {
    check(!needs_shaping("Reichstag §YAugsburg§!", true), "English is drawn as it is");
    check(!needs_shaping(u8(u8"Österreich, Łódź — “x”…"), true), "Latin letters with marks, dashes and quotes");
    check(!needs_shaping(u8(u8"中文的文字，かな、한국어！"), true), "Chinese, Japanese and Korean");
    check(!needs_shaping(u8(u8"Ελλάδα Россия"), true), "Greek and Cyrillic");
    check(!needs_shaping("\xC4\xD6\xDC\xE4\xE0", true), "Windows-1252 letters are no UTF-8");
    check(!needs_shaping("\xF3\xB0\x80\x80", true), "a text already shaped");
    check(needs_shaping(u8(u8"سلام"), true), "Arabic");
    check(needs_shaping(u8(u8"§Yשלום§! 中文"), true), "Hebrew among Chinese");
    check(needs_shaping(u8(u8"हिन्दी"), true), "Devanagari");
    check(needs_shaping(u8(u8"ภาษาไทย"), true), "Thai");
}

void arabic() {
    Page page;
    const auto joined = page.shape(u8(u8"سلام"));
    check(joined.has_value(), "an Arabic word is shaped");
    if (!joined) return;
    const auto word = page.lines(*joined);
    check(word.size() == 1 && word[0].size() >= 3 && word[0].size() <= 4, "a glyph a letter, lam and alef as one");
    check(page.inked == page.tokens.size(), "each with ink");

    Page alone;
    const auto seen = alone.shape(u8(u8"س"));
    const auto meem = alone.shape(u8(u8"م"));
    check(seen && meem, "letters on their own");
    if (seen && meem) {
        const auto last = alone.lines(*meem).front().front().ink.glyph;
        check(word[0].front().ink.glyph != alone.lines(*seen).front().front().ink.glyph,
              "the first letter of the text is not the first drawn");
        check(word[0].back().ink.glyph != alone.lines(*seen).front().front().ink.glyph,
              "and has another shape in front of a letter");
        // Alef does not join the letter after it, so meem keeps the shape it has alone.
        check(word[0].front().ink.glyph == last, "the last letter is drawn first, on the left");
    }

    Page twice;
    const auto once = twice.shape(u8(u8"سلام سلام"));
    const auto glyphs = twice.tokens.size();
    check(once && twice.shape(u8(u8"سلام سلام")) == once, "a text gives the same characters again");
    check(twice.tokens.size() == glyphs, "and no new ones");

    Page mixed;
    const auto colours = mixed.shape(u8(u8"§Yسلام§! EU4"));
    check(colours && colours->find(u8(u8"§Y")) != std::string::npos, "a colour code stays");
    check(colours && colours->find(u8(u8"§!")) != std::string::npos, "and its end");
    check(colours && colours->find("EU4") == std::string::npos, "Latin letters in it are shaped too");
    const auto icon = mixed.shape(u8(u8"سلام £adm£ سلام"));
    check(icon && icon->find(u8(u8"£adm£")) != std::string::npos, "an icon stays a command of the game");
    check(!mixed.shape(u8(u8"سلام $X$")), "a command the layout does not know leaves the text alone");

    Page small;
    small.room = 1;
    check(!small.shape(u8(u8"سلام")), "a page without room leaves the text alone");
    check(!Page{}.shape(u8(u8"سلام"), -1.0f), "no negative width");
}

void wrapping() {
    const auto text = u8(u8"هذا نص طويل جدا يجب أن ينقسم إلى عدة أسطر في مربع النص");
    Page page;
    const auto whole = page.shape(text);
    if (!whole) {
        check(false, "a long Arabic text is shaped");
        return;
    }
    const int natural = width_of(page.lines(*whole).front());
    check(page.lines(*whole).size() == 1, "without a width it stays on a line");
    const auto fits = page.shape(text, static_cast<float>(natural));
    check(fits && page.lines(*fits).size() == 1, "and in a box of its own width");
    const auto wrapped = page.shape(text, 150.0f);
    check(wrapped.has_value(), "a narrower one wraps");
    if (!wrapped) return;
    const auto lines = page.lines(*wrapped);
    check(lines.size() > 2, "into several lines");
    bool within = true, aligned = true;
    for (const auto& line : lines) {
        within = within && width_of(line) <= 150;
        aligned = aligned && std::abs(width_of(line) - width_of(lines.front())) <= 1;
    }
    check(within, "none wider than the box");
    check(aligned, "which end at the same place on the right");
    const auto breaks = page.shape(u8(u8"سلام\n\nسلام"));
    check(breaks && page.lines(*breaks).size() == 3, "line feeds stay");
}

void devanagari() {
    if (!draw_system_glyph(0x0915, CjkLanguage::devanagari, 24, false)) {
        std::printf("no font here has Devanagari: not tested\n");
        return;
    }
    Page page;
    // The vowel sign i stands before the consonant it follows in the text.
    const auto syllable = page.shape(u8(u8"कि"));
    const auto consonant = page.shape(u8(u8"क"));
    check(syllable && consonant, "Devanagari is shaped");
    if (!syllable || !consonant) return;
    const auto line = page.lines(*syllable).front();
    const auto ka = page.lines(*consonant).front().front().ink.glyph;
    check(line.size() == 2 && line[1].ink.glyph == ka && line[0].ink.glyph != ka, "a vowel sign goes before its consonant");
    const auto conjunct = page.shape(u8(u8"क्ष"));
    check(conjunct && page.lines(*conjunct).front().size() < 3, "consonants join into one sign");

    // A mark after the last letter of a word, drawn to its right, stays before the space.
    const auto twice = page.shape(u8(u8"नहीं नहीं"));
    check(twice.has_value(), "two words with a mark at the end");
    if (!twice) return;
    std::vector<std::vector<std::uint16_t>> words(1);
    for (const auto& token : page.lines(*twice).front()) {
        if (token.ink.family.empty())
            words.emplace_back();
        else
            words.back().push_back(token.ink.glyph);
        check(token.advance >= 0, "the pen does not go back");
    }
    const bool together = words.size() == 2 && words[0] == words[1];
    check(together, "a mark stays with its word");
    if (!together)
        for (const auto& token : page.lines(*twice).front())
            std::printf("  %s glyph %u shift %d drop %d advance %d\n", token.ink.family.c_str(), token.ink.glyph,
                        token.shift, token.drop, token.advance);
}

void cut_names() {
    const std::string name = u8(u8"اللي");
    check(whole_characters(name) == name, "a whole name stays");
    check(whole_characters(name + "\xD8") == name, "a character's first byte goes");
    check(whole_characters(u8(u8"中文") + "\xE5\x9B") == u8(u8"中文"), "or its first two");
    check(whole_characters("Caf\xE9") == "Caf\xE9", "a Windows-1252 letter stays");
    check(whole_characters("\xC4\xD6") == "\xC4\xD6" && whole_characters("").empty(), "and several");
    check(shaped_size(u8(u8"हिन्दी"), 16) == 14 && shaped_size(u8(u8"سلام"), 16) == 16, "Devanagari is a little smaller");
}

void words() {
    Page page;
    std::string text;
    for (int i = 0; i < 100; ++i) text += u8(u8"ب");
    const auto shaped = page.shape(text);
    check(shaped.has_value(), "a word of 100 letters");
    if (!shaped) return;
    std::size_t run = 0, longest = 0;
    for (const auto& token : page.lines(*shaped).front()) {
        run = token.ink.family.empty() ? 0 : run + 4;
        longest = std::max(longest, run);
    }
    check(longest <= 240, "has pauses for the game's buffer of a word");
}

// A page as the game's: what shaped_token gives is drawn by find_glyph.
void on_a_page() {
    struct Source final : GlyphSource {
        int drawn = 0;
        bool full = false;
        bool draw(std::uint32_t, const GlyphLookup&, NativeGlyph&) noexcept override { return false; }
        float shaped_em(const GlyphLookup&) noexcept override { return 18.0f; }
        bool draw_shape(const DrawnInk&, NativeGlyph& record) noexcept override {
            if (full) return false;
            ++drawn;
            record.x_offset = 1;
            record.y_offset = 2;
            record.width = record.height = 5;
            return true;
        }
    };
    std::array<void*, 256> table{};
    NativeGlyph a{};
    const auto source = std::make_shared<Source>();
    attach_glyph_source(table.data(), "gfx/fonts/shaped\n", source);
    check(shaped_em(table.data()) == 0.0f, "no shaped text before the font has loaded");
    seal_glyph_font(table.data());
    table[0x41] = &a;
    bind_glyph_font(table.data());  // under the table until here
    check(shaped_em(table.data()) == 18.0f, "the page's size");

    ShapeToken token;
    token.ink = {"Segoe UI", 7, 0, 18.0f};
    token.shift = 3;
    token.drop = -1;
    token.advance = 9;
    const auto draw = [] { return DrawnInk{}; };
    const auto first = shaped_token(table.data(), token, draw);
    check(first && shaped_scalar(*first), "a private character");
    check(shaped_token(table.data(), token, draw) == first && source->drawn == 1, "the same for the same token");
    const auto* glyph = first ? find_glyph(table.data(), *first) : nullptr;
    check(glyph && glyph->x_offset == 4 && glyph->y_offset == 1 && glyph->advance == 9, "its glyph, moved");
    token.advance = 10;
    const auto second = shaped_token(table.data(), token, draw);
    check(second && second != first && source->drawn == 1, "another advance draws the same picture");
    const auto blank = shaped_token(table.data(), ShapeToken{}, draw);
    const auto* space = blank ? find_glyph(table.data(), *blank) : nullptr;
    check(space && space->height == 0 && source->drawn == 1, "a space has no picture");
    source->full = true;
    token.ink.glyph = 8;
    check(!shaped_token(table.data(), token, draw), "no room, no character");
    source->full = false;
    check(!shaped_token(table.data(), token, draw), "and it is not asked again");

    int made = 0;
    const auto make = [&]() -> std::optional<std::string> { return ++made, "text"; };
    const auto kept = shaped_text(table.data(), "key", make);
    check(kept && *kept == "text" && shaped_text(table.data(), "key", make) == kept && made == 1, "a text is made once");
    const auto none = [&]() -> std::optional<std::string> { return ++made, std::nullopt; };
    check(!shaped_text(table.data(), "none", none) && !shaped_text(table.data(), "none", none) && made == 2,
          "also one that cannot be");
    const auto usage = glyph_set_usage();
    check(usage.shapes >= 2 && usage.tokens >= 3 && usage.texts >= 2, "counted");
    release_glyph_font(table.data());
    check(!shaped_token(table.data(), token, draw), "nothing once the font is gone");
}

void languages() {
    check(has_joined(u8(u8"x سلام")) && has_joined(u8(u8"שלום")) && has_joined(u8(u8"हिन्दी")) && has_joined(u8(u8"ไทย")),
          "letters of joined scripts");
    check(!has_joined("Augsburg") && !has_joined(u8(u8"中文 かな 한국어 Österreich Россия —")), "and others");
    const auto language = [](const char8_t* text) {
        LanguageCounts counts;
        count_language(u8(text), counts);
        return pick_language(counts, 0);
    };
    check(language(u8"سلام") == CjkLanguage::arabic, "Arabic");
    check(language(u8"שלום") == CjkLanguage::hebrew, "Hebrew");
    check(language(u8"हिन्दी") == CjkLanguage::devanagari, "Devanagari");
    check(language(u8"ไทย") == CjkLanguage::joined, "Thai");
    LanguageCounts chinese;
    chinese.joined = chinese.arabic = 10;
    chinese.simplified = 1000;
    check(pick_language(chinese, 2000) == CjkLanguage::simplified, "a few Arabic names in a Chinese translation");
}

}  // namespace

int shaping_tests() {
    which_texts();
    arabic();
    wrapping();
    devanagari();
    cut_names();
    words();
    on_a_page();
    languages();
    return g_failures;
}

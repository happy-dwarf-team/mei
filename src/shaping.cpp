#include "shaping.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include <icu.h>

#include "formatted_paragraph.hpp"
#include "shaped_paragraph.hpp"
#include "unicode_text.hpp"

namespace unicode_patch {
namespace {

// The widest a line may be: the original's, whose coordinates are the game's 16-bit fields.
constexpr float kNoWrap = 32767.0f;
// The main text routine copies a word at a time into 256 bytes; a glyph without height ends a word.
constexpr std::size_t kWordBytes = 200;

// A byte that starts a character past U+0300 that may need shaping. Not one of the Chinese, Japanese
// and Korean blocks, whose texts the game's routines ask about for every label they draw.
bool may_need_shaping(std::string_view text) noexcept {
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto lead = static_cast<unsigned char>(text[i]);
        if (lead < 0xCC) continue;
        const auto next = i + 1 < text.size() ? static_cast<unsigned char>(text[i + 1]) : 0;
        if (lead <= 0xCD) return true;                  // combining marks, Greek
        if (lead >= 0xD6 && lead <= 0xDF) return true;  // Hebrew, Arabic, Syriac, Thaana, N'Ko
        if (lead == 0xE0 || lead == 0xE1) return true;  // the scripts of India and South-East Asia
        if (lead == 0xE2 && (next == 0x80 || next == 0x81)) return true;  // bidi controls, among the dashes
        if (lead == 0xEF && next >= 0xAC && next <= 0xBB) return true;    // Arabic's presentation forms
        if (lead == 0xF0 && next >= 0x90 && next <= 0x9E) return true;    // the scripts of plane 1
    }
    return false;
}

struct Item {
    float at = 0;  // the pen along the line; a mark's is that of the letter's end
    float x = 0;   // where it is drawn, in whole pixels for a glyph
    ShapeToken token;
    const eu4unicode::GlyphRun* run = nullptr;  // a glyph; null for a space and an icon
    const eu4unicode::ParagraphIcon* icon = nullptr;
    std::uint32_t style = 0;
};

// Whether a paragraph reads from the right: by its first letter of a direction of its own.
bool reads_from_right(std::string_view text) {
    while (!text.empty()) {
        const auto scalar = eu4unicode::decode(text);
        const auto direction = u_charDirection(static_cast<UChar32>(scalar.value));
        if (direction == U_LEFT_TO_RIGHT) return false;
        if (direction == U_RIGHT_TO_LEFT || direction == U_RIGHT_TO_LEFT_ARABIC) return true;
        text.remove_prefix(std::max<std::size_t>(scalar.bytes, 1));
    }
    return false;
}

std::int16_t to_int16(float value) {
    if (!std::isfinite(value) || value < -32768.0f || value > 32767.0f) throw std::length_error("too far along the line");
    return static_cast<std::int16_t>(std::lround(value));
}

DrawnInk draw_ink(const eu4unicode::GlyphRun& run, const ShapeInk& ink) {
    eu4unicode::GlyphRun one{};
    one.font_family = run.font_family;
    one.em_size = run.em_size;
    one.baseline_x = static_cast<float>(ink.phase) / 4.0f;
    one.sideways = run.sideways;
    one.face = run.face;
    one.measuring = run.measuring;
    one.glyphs = {ink.glyph};
    one.advances = {0.0f};
    one.offsets = {{0.0f, 0.0f}};
    auto bitmap = eu4unicode::rasterize_glyph_run(one);
    DrawnInk drawn;
    if (!bitmap.width || !bitmap.height) return drawn;
    drawn.coverage = {bitmap.width, bitmap.height, std::move(bitmap.alpha)};
    drawn.left = bitmap.left;
    drawn.top = bitmap.top;
    return drawn;
}

// The glyphs and icons of each line, from left to right.
std::vector<std::vector<Item>> lines_of(const eu4unicode::ShapedParagraph& paragraph) {
    const auto& lines = paragraph.lines();
    std::vector<std::vector<Item>> result(lines.size());
    const auto line_at = [&](float y) {
        const auto found =
            std::upper_bound(lines.begin(), lines.end(), y, [](float value, const auto& line) { return value < line.top; });
        return found == lines.begin() ? std::size_t{0} : static_cast<std::size_t>(found - lines.begin()) - 1;
    };
    for (const auto& run : paragraph.runs()) {
        const bool rtl = (run.bidi_level & 1) != 0;
        auto& items = result.at(line_at(run.baseline_y));
        std::vector<bool> space(run.glyphs.size());
        for (const auto& cluster : run.clusters)
            if (cluster.glyph_count == 1 && paragraph.text().at(cluster.text_start) == ' ')
                space.at(cluster.first_glyph) = true;
        float pen = 0;
        for (std::size_t i = 0; i < run.glyphs.size(); ++i) {
            const float before = pen;
            pen += run.advances[i];
            // A glyph of a right-to-left run stands at the left end of its advance.
            const float origin = rtl ? run.baseline_x - pen - run.offsets[i].advance
                                     : run.baseline_x + before + run.offsets[i].advance;
            const auto quarters = static_cast<long>(std::floor(origin * 4.0f + 0.5f));
            const auto phase = static_cast<std::uint8_t>(((quarters % 4) + 4) % 4);
            Item item;
            item.at = rtl ? run.baseline_x - pen : run.baseline_x + before;
            item.x = static_cast<float>((quarters - phase) / 4);
            item.style = run.style;
            if (!space[i]) {
                item.run = &run;
                item.token.ink = {run.font_family, run.glyphs[i], phase, run.em_size};
                item.token.drop = to_int16(-run.offsets[i].ascender);
            }
            items.push_back(std::move(item));
        }
    }
    for (const auto& object : paragraph.objects()) {
        Item item;
        item.at = item.x = object.x;
        item.icon = &paragraph.content().icons().at(object.id);
        item.style = object.style;
        // An icon stands on the line its box starts at.
        result.at(line_at(object.y + object.height / 2)).push_back(std::move(item));
    }
    // By the pen: a mark may be drawn beyond the space after its letter, which ends the game's word.
    for (auto& items : result)
        std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.at < b.at; });
    return result;
}

}  // namespace

bool needs_shaping(std::string_view text, bool formatted) noexcept {
    return may_need_shaping(text) && eu4unicode::needs_native_paragraph_shaping(text, formatted);
}

int shaped_size(std::string_view text, float em) noexcept {
    bool tall = false;
    for (std::size_t i = 0; i < text.size() && !tall;) {
        const auto scalar = eu4unicode::decode(text.substr(i));
        const auto value = scalar.valid ? static_cast<std::uint32_t>(scalar.value) : 0;
        tall = (value >= 0x0900 && value <= 0x0DFF) || (value >= 0x0F00 && value <= 0x109F) ||
               (value >= 0x1780 && value <= 0x17FF);
        i += std::max<std::size_t>(scalar.bytes, 1);
    }
    return static_cast<int>(std::lround(tall ? em * 7 / 8 : em));
}

std::string_view whole_characters(std::string_view text) noexcept {
    std::size_t end = 0;
    bool wide = false;
    while (end < text.size()) {
        const auto scalar = eu4unicode::decode(text.substr(end));
        if (!scalar.valid) break;
        wide = wide || scalar.bytes > 1;
        end += scalar.bytes;
    }
    // Only a character's first bytes may be left, after others of UTF-8.
    const auto rest = text.substr(end);
    if (rest.empty() || !wide || rest.size() > 3) return text;
    const auto lead = static_cast<unsigned char>(rest.front());
    const std::size_t expected = lead >= 0xC2 && lead <= 0xDF   ? 2
                                 : lead >= 0xE0 && lead <= 0xEF ? 3
                                 : lead >= 0xF0 && lead <= 0xF4 ? 4
                                                                : 0;
    if (rest.size() >= expected) return text;
    for (const char byte : rest.substr(1))
        if ((static_cast<unsigned char>(byte) & 0xC0) != 0x80) return text;
    return text.substr(0, end);
}

std::optional<std::string> shape_text(std::string_view text, const ShapeRequest& request, const InlineMetrics& metrics,
                                      const TokenSource& tokens) noexcept {
    try {
        if (!(request.scale > 0) || !(request.em >= 1) || request.em > 512 || !(request.width >= 0)) return std::nullopt;
        if (request.map && text.find_first_of("\r\n") != std::string_view::npos) return std::nullopt;
        const int size = request.map ? static_cast<int>(std::lround(request.em)) : shaped_size(text, request.em);
        const auto content = std::make_shared<const eu4unicode::ParagraphText>(
            text, request.formatted, metrics.icon, eu4unicode::ParagraphText::ColorLookup{},
            [&](std::string_view) { return metrics.flag ? metrics.flag() : -1.0f; },
            eu4unicode::ParagraphText::BitmapMeasure{}, metrics.symbol);
        auto paragraph =
            std::make_unique<eu4unicode::ShapedParagraph>(text, size, kNoWrap, false, nullptr, content);
        // A text as wide as its box, which is how the game sizes many of them, stays on its line; one
        // that wraps leaves a pixel for the whole pixels its glyphs stand at.
        if (request.width > 0 && std::ceil(paragraph->metrics().width) > request.width + 0.5f / request.scale)
            paragraph = std::make_unique<eu4unicode::ShapedParagraph>(text, size, std::max(request.width - 1.0f, 1.0f),
                                                                      true, nullptr, content);
        if (paragraph->missing_glyphs()) return std::nullopt;

        const auto& lines = paragraph->lines();
        auto items = lines_of(*paragraph);
        // Where each line ends on the right, without the spaces a line break leaves outside it: on the
        // right of a line that reads from the left, and before its start in one that reads from the right.
        std::vector<float> ends(lines.size());
        for (std::size_t line = 0; line < lines.size(); ++line) {
            auto& row = items[line];
            ends[line] = lines[line].width;
            const auto blank = [](const Item& item) { return !item.run && !item.icon; };
            if (!row.empty() && row.front().at < 0) ends[line] += row.front().at;
            if (line + 1 == lines.size() || lines[line].newline_length) continue;
            while (!row.empty() && row.front().at < 0 && blank(row.front())) row.erase(row.begin());
            while (!row.empty() && blank(row.back())) {
                ends[line] = std::min(ends[line], row.back().at);
                row.pop_back();
            }
        }
        const float widest = *std::max_element(ends.begin(), ends.end());
        // The lines of a paragraph that reads from the right end at the same place.
        const bool from_right = lines.size() > 1 && reads_from_right(content->visible());
        std::string result, color;
        std::size_t word = 0;
        const auto& colors = content->colors();
        const auto append = [&](std::string_view part) {
            result += part;
            word += part.size();
        };
        const auto add = [&](const ShapeToken& token, const std::function<DrawnInk()>& draw) {
            const bool blank = token.ink.family.empty();
            if (!blank && word > kWordBytes) {
                const auto pause = tokens(ShapeToken{}, draw);
                if (!pause) return false;
                append(eu4unicode::encode(*pause));
                word = 0;
            }
            const auto scalar = tokens(token, draw);
            if (!scalar) return false;
            append(eu4unicode::encode(*scalar));
            if (blank) word = 0;
            return true;
        };
        const auto nothing = [] { return DrawnInk{}; };
        const auto select = [&](std::uint32_t style) {
            const auto& next = colors.at(style);
            append(eu4unicode::paragraph_color_transition(color, next));
            color = next;
        };
        for (std::size_t line = 0; line < lines.size(); ++line) {
            float pad = 0;
            if (from_right) pad = std::floor(std::max(widest - ends[line], 0.0f));
            float pen = 0;
            const auto& row = items[line];
            if (pad > 0 && !row.empty() && row.front().icon) {
                ShapeToken gap;
                gap.advance = to_int16(pad);
                if (!add(gap, nothing)) return std::nullopt;
                pen = pad;
            }
            for (std::size_t i = 0; i < row.size(); ++i) {
                const auto& item = row[i];
                select(item.style);
                if (item.icon) {
                    append(item.icon->command);
                    // The game takes an icon's width in whole GUI units.
                    pen += std::round(item.icon->advance * request.scale) / request.scale;
                    continue;
                }
                auto token = item.token;
                token.shift = to_int16(std::round(pad + item.x - pen));
                const float end = i + 1 < row.size() ? std::round(row[i + 1].at) : std::ceil(ends[line]);
                token.advance = to_int16(std::round(pad + end - pen));
                pen += token.advance;
                if (!item.run) token.shift = 0;
                if (!add(token, item.run ? std::function<DrawnInk()>([&] { return draw_ink(*item.run, item.token.ink); })
                                         : std::function<DrawnInk()>(nothing)))
                    return std::nullopt;
            }
            if (line + 1 < lines.size()) {
                result += '\n';
                word = 0;
            }
        }
        append(eu4unicode::paragraph_color_transition(color, ""));
        return result;
    } catch (...) {
        return std::nullopt;
    }
}

}  // namespace unicode_patch

#include "one_line_text.hpp"

#include <algorithm>
#include <cstdlib>

#include "game_text.hpp"
#include "unicode_services.hpp"
#include "unicode_text.hpp"

namespace unicode_patch {

namespace {

// How many of the cuts `fits` accepts, at least the first one (0): the widths grow with
// the text, so the last one that fits is found by halving.
template <class Fits> std::size_t last_fitting(const std::vector<std::size_t>& cuts, Fits fits) {
    std::size_t low = 0, high = cuts.size() - 1;
    while (low < high) {
        const auto middle = (low + high + 1) / 2;
        if (fits(cuts[middle]))
            low = middle;
        else
            high = middle - 1;
    }
    return low;
}

// The index of the last cut at or before `offset`.
std::size_t cut_at(const std::vector<std::size_t>& cuts, std::size_t offset) {
    return static_cast<std::size_t>(std::upper_bound(cuts.begin(), cuts.end(), offset) - cuts.begin()) - 1;
}

}  // namespace

std::vector<std::size_t> one_line_cuts(std::string_view text) {
    if (text.empty()) return {0};
    if (eu4unicode::valid_utf8(text)) return eu4unicode::grapheme_boundaries(text);
    std::vector<std::size_t> cuts{0};
    for (std::size_t at = 0; at < text.size();) {
        at += (std::max)(game_char(text.substr(at)).size, std::size_t{1});
        cuts.push_back(at);
    }
    return cuts;
}

ShortenedLine shortened_line(std::string_view text, int width, const TextMeasure& measure) {
    if (text.empty() || width <= 0 || measure(text) <= width) return {std::string(text), text.size()};
    constexpr std::string_view dots = "...";
    const std::string_view tail = measure(dots) <= width ? dots : std::string_view{};
    auto cuts = one_line_cuts(text);
    cuts.pop_back();  // the whole text does not fit
    const auto with_tail = [&](std::size_t cut) { return std::string(text.substr(0, cut)).append(tail); };
    const auto kept = cuts[last_fitting(cuts, [&](std::size_t cut) { return measure(with_tail(cut)) <= width; })];
    return {with_tail(kept), kept};
}

OneLineView scrolled_line(std::string_view text, std::size_t caret, std::size_t previous, int width, int margin,
                          const TextMeasure& measure) {
    if (text.empty() || width <= 0) return {0, text.size()};
    const auto usable = (std::max)(width - (std::min)(margin, width / 4), 1);
    if (measure(text) <= usable) return {0, text.size()};
    const auto cuts = one_line_cuts(text);
    const auto at = cut_at(cuts, (std::min)(caret, text.size()));
    auto first = (std::min)(cut_at(cuts, (std::min)(previous, text.size())), at);
    while (first < at && measure(text.substr(cuts[first], cuts[at] - cuts[first])) > usable) ++first;
    // Text taken out at the end leaves room for what is left out at the beginning.
    while (first > 0 && measure(text.substr(cuts[first - 1])) <= usable) --first;
    const auto begin = cuts[first];
    const std::vector<std::size_t> rest(cuts.begin() + static_cast<std::ptrdiff_t>(first), cuts.end());
    const auto last =
        first + last_fitting(rest, [&](std::size_t cut) { return measure(text.substr(begin, cut - begin)) <= width; });
    return {begin, cuts[(std::max)(last, at)]};
}

std::size_t clicked_offset(std::string_view text, OneLineView view, int x, const TextMeasure& measure) {
    view = within(text, view);
    auto best = view.begin;
    if (x <= 0) return best;
    auto distance = x;
    for (const auto cut : one_line_cuts(text)) {
        if (cut <= view.begin) continue;
        if (cut > view.end) break;
        const auto reach = measure(text.substr(view.begin, cut - view.begin));
        if (std::abs(reach - x) < distance) {
            distance = std::abs(reach - x);
            best = cut;
        }
        if (reach >= x) break;
    }
    return best;
}

OneLineView within(std::string_view text, OneLineView view) {
    const auto cuts = one_line_cuts(text);
    const auto begin = cuts[cut_at(cuts, (std::min)(view.begin, text.size()))];
    const auto end = cuts[cut_at(cuts, (std::min)(view.end, text.size()))];
    return {begin, (std::max)(begin, end)};
}

}  // namespace unicode_patch

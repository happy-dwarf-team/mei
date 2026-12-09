// Short names the game cuts to fit a box: a unit's name in the unit lists (0xD46E10, an
// army's and a navy's virtual function at +0x48) and the label of an idea's modifier in
// the nation designer (0x125F570: 27 bytes in the idea list, 45 in its picker, 999 in a
// tooltip). The game cuts both by bytes at max_length - 3 and adds "...", so a UTF-8
// name lost the end of a character, which then drew as Windows-1252 letters ("å†..."),
// and a European name in UTF-8 came out shorter than the same name in Windows-1252.
//
// These cut on whole characters by visible width instead, as EU4 Harmony does
// (strings.rs, MIT): a character is 1 column, a Chinese, Japanese or Korean one or a
// full-width form 2, a colour code (§ and a character) 0 and an icon (£name£) 2, kept
// whole. A colour the kept text opened is closed again (§!) when the cut text closed
// it. Text that fits stays as the game has it.
#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace unicode_patch {

// `text` cut to `max_columns - 3` columns and "...", or nothing when it is at most
// `max_columns` wide or `max_columns` is below 3 (the game leaves such names whole).
std::optional<std::string> short_unit_name(std::string_view text, int max_columns);

// The same for the modifier's name before the label's last ':'; the value after it
// stays. Nothing for a label without ':'.
std::optional<std::string> short_idea_label(std::string_view text, int max_columns);

}  // namespace unicode_patch

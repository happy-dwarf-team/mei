// People's names family name first (name_order.hpp) on the game's calls, Mei's own: the
// original has the rules (name_policy.cpp) and two of the places, which Mei ports here.
//
// Under Mei's own handle, which keeps the game's answers (display only):
// - rulers', heirs' and consorts' full names (the original's block in 0xA4B2C0): the court view,
//   their tooltips and most messages; not the copy of a ruler's name into the general he
//   becomes (0xA4BAA0), which is stored;
// - the heir in the lines on what follows a ruler's death (0x318870);
// - a mod's ¿ mark off a dynasty's name where it shows alone: the localisation property
//   (0x5B9BE0) and the dynasty map mode's labels (0x10A9BE0). The dynasty keeps its name, so
//   scripts (dynasty = "¿朱") and saves match as before.
//
// The module `generated_names` (affects_gameplay): the names of generated advisors, generals,
// rulers without a dynasty (the original's block in 0x313F40) and mercenary leaders
// (0x868A20). The game keeps those names as one text, written into saves, so they are made in
// the new order when the person is made.
#pragma once

#include <cstddef>
#include <vector>

#include <anvil/anvil.hpp>

namespace unicode_patch {

// Each returns the number of changes; load_generated_names takes the module's host.
std::size_t load_names(anvil::Host& host, std::vector<anvil::Change>& changes);
std::size_t load_generated_names(anvil::Host& module, std::vector<anvil::Change>& changes);

}  // namespace unicode_patch

// The achievements window on Anvil's hooks (achievements.hpp): the getters of an
// achievement's name and description, and the sort of the window's lists.
#pragma once

#include <cstddef>

#include <anvil/anvil.hpp>

namespace unicode_patch {

// Returns the number of hooks.
std::size_t load_achievements(anvil::Host& host);

}  // namespace unicode_patch

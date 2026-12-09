// The map names' shader, changed to draw from distance fields (docs/run-time-glyphs.md, stage 4).
//
// The game reads gfx/FX/mapname.shader through PhysFS, whose functions eu4.exe exports, when it sets
// up the map, after its fonts have loaded. Mei reads the same file, changes it (map_field.hpp) and
// mounts the result from memory before every other source, as a mod's file would be. The game's
// shader cache is keyed on the whole source, so the changed shader is compiled once and the cache
// entry of the game's own stays as it is.
#pragma once

#include <string>

namespace unicode_patch {

// Whether the game will draw map names from fields: mounts the changed shader, the first time.
// False when the file cannot be read or is not like the game's (a mod's own); the page then holds
// plain glyphs.
bool map_names_from_fields() noexcept;

// One log line at the main menu: whether map names come from fields and the game still finds Mei's
// shader; empty when no map page of Mei's was made.
std::string map_shader_summary();

}  // namespace unicode_patch

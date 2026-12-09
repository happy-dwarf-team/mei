// Map names drawn from distance fields (docs/run-time-glyphs.md, stage 4): the parts that need no
// game. Mei's map page holds, for each glyph, the distance from its ink's edge, and the map names'
// shader (gfx/FX/mapname.shader), changed as the game reads it (map_shader.hpp), draws the ink and
// the outline around it from that distance, sharp at any zoom.
//
// The distance transform, the field, the outline and the shader's function follow EU4 Harmony 1.3.2
// (MIT), adapted.
#pragma once

#include "glyph_cells.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace unicode_patch {

// How far from the ink's edge a field reaches, in texels on each side: past the outline (6 texels).
inline constexpr std::uint32_t kFieldSpread = 8;

// For each pixel of a `width` x `height` grid, the distance from its centre to the nearest seed's
// and that seed's index; 1e10 and 0 when there is no seed. Exact (Felzenszwalb and Huttenlocher).
std::vector<std::pair<float, std::size_t>> nearest_seed(const std::vector<bool>& seeds, std::uint32_t width,
                                                        std::uint32_t height);

// The field of a glyph's coverage: larger by `spread` on every side, half (128) on the ink's edge,
// 0 `spread` texels outside it and 255 as far inside. The edge is found to a fraction of a texel
// from the pixels the ink covers in part.
Coverage distance_field(const Coverage& glyph, std::uint32_t spread);

// The map names' shader drawing from fields: its one read of the page goes through a function put
// at the start of the pixel shader's code. Nothing when the text does not read the page exactly
// once as the game's own shader does (a mod's own shader).
std::optional<std::string> field_shader(std::string_view text, std::uint32_t spread);

// A zip archive of one stored file, for PhysFS to mount from memory.
std::string stored_zip(std::string_view path, std::string_view data);

}  // namespace unicode_patch

cmake_minimum_required(VERSION 3.25)
project(mei LANGUAGES CXX)

if(MSVC AND CMAKE_GENERATOR MATCHES "^Visual Studio")
    # Compile a target's sources on every core; the Visual Studio generator runs cl one file at a time
    # (Ninja, as CI uses it, runs one cl per source on its own).
    add_compile_options(/MP)
endif()

include(FetchContent)

# The Anvil SDK: the AnvilPlugin CMake package (anvil_add_plugin) and anvil.exe,
# from the SDK archive of an Anvil release. URL_HASH is the archive's line in
# the release's SHA256SUMS.txt.
FetchContent_Declare(anvil_sdk
    URL https://github.com/happy-dwarf-team/anvil/releases/download/v1.27.0/anvil-sdk-windows-x64.zip
    URL_HASH SHA256=4b7206c00fe7a4f3551b71f65cc87d2f03a5a6a6dceb00cdc5091acfec375da7)
FetchContent_MakeAvailable(anvil_sdk)

# The original's text logic, built from the upstream/ submodule as its own
# cmake/shared-core.cmake and cmake/windows.cmake build it (same sources, the
# static CRT the plugin uses). Nothing of it is copied into this repository.
set(UPSTREAM "${CMAKE_CURRENT_SOURCE_DIR}/upstream")
if(NOT EXISTS "${UPSTREAM}/src/unicode_search.cpp" OR NOT EXISTS "${UPSTREAM}/vendor/utfcpp/source/utf8.h")
    message(FATAL_ERROR "upstream/ is missing: git submodule update --init upstream && "
            "git -C upstream submodule update --init vendor/utfcpp")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_library(unicode_text STATIC
    ${UPSTREAM}/src/unicode_text.cpp ${UPSTREAM}/src/native_text_event.cpp ${UPSTREAM}/src/yaml_input.cpp)
target_include_directories(unicode_text PUBLIC ${UPSTREAM}/include PRIVATE ${UPSTREAM}/vendor/utfcpp/source)
add_library(unicode_services STATIC ${UPSTREAM}/src/unicode_services.cpp)
# icu.dll of Windows 10 1903 and later, as in the original.
target_link_libraries(unicode_services PUBLIC unicode_text icu)

set(PINYIN_DATA "${CMAKE_CURRENT_BINARY_DIR}/generated/pinyin_data.inc")
add_custom_command(OUTPUT "${PINYIN_DATA}"
    COMMAND "${Python3_EXECUTABLE}" -I "${UPSTREAM}/tools/generate-pinyin-data.py"
        "${UPSTREAM}/vendor/phrase-pinyin-data" "${PINYIN_DATA}"
    DEPENDS "${UPSTREAM}/tools/generate-pinyin-data.py" "${UPSTREAM}/vendor/phrase-pinyin-data/pinyin.txt"
    VERBATIM)
add_library(unicode_search STATIC
    ${UPSTREAM}/src/unicode_search.cpp ${UPSTREAM}/src/unicode_search_fuzzy.cpp ${UPSTREAM}/src/unicode_pinyin.cpp
    ${UPSTREAM}/src/search_resources.cpp ${UPSTREAM}/src/native_search.cpp "${PINYIN_DATA}")
target_include_directories(unicode_search PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated" ${UPSTREAM}/vendor/utfcpp/source)
target_link_libraries(unicode_search PUBLIC unicode_services)
set_source_files_properties(${UPSTREAM}/src/unicode_pinyin.cpp PROPERTIES COMPILE_OPTIONS /bigobj)

add_library(formatted_text STATIC ${UPSTREAM}/src/formatted_text.cpp ${UPSTREAM}/src/formatted_text_cache.cpp)
target_link_libraries(formatted_text PUBLIC unicode_services)
# The game's colour stripping by character instead of by byte.
add_library(native_color_strip STATIC ${UPSTREAM}/src/native_color_strip.cpp)
target_link_libraries(native_color_strip PUBLIC formatted_text)
add_library(unicode_editor STATIC ${UPSTREAM}/src/unicode_editor.cpp ${UPSTREAM}/src/editor_document.cpp
    ${UPSTREAM}/src/native_editor_text.cpp)
target_link_libraries(unicode_editor PUBLIC unicode_services)
add_library(glyph_registry STATIC ${UPSTREAM}/src/glyph_registry.cpp)
target_include_directories(glyph_registry PUBLIC ${UPSTREAM}/include)
# The original's fontpack tool: font atlases (.fnt and .dds) of the characters of a
# UTF-8 file, drawn by DirectWrite from the system's fonts (tools/make-font-mod.py).
add_library(unicode_layout STATIC ${UPSTREAM}/src/unicode_layout.cpp)
target_link_libraries(unicode_layout PUBLIC unicode_services dwrite d2d1 windowscodecs ole32)
add_library(font_atlas_assets STATIC ${UPSTREAM}/src/font_atlas_assets.cpp)
target_link_libraries(font_atlas_assets PUBLIC unicode_layout)
# The original's paragraphs laid out by DirectWrite, for the scripts that need it (src/shaping.cpp).
add_library(shaped_paragraph STATIC ${UPSTREAM}/src/shaped_paragraph.cpp ${UPSTREAM}/src/formatted_paragraph.cpp)
target_link_libraries(shaped_paragraph PUBLIC unicode_layout formatted_text)
foreach(target unicode_layout font_atlas_assets shaped_paragraph)
    target_compile_definitions(${target} PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
endforeach()
add_executable(fontpack ${UPSTREAM}/tools/fontpack.cpp)
target_link_libraries(fontpack PRIVATE font_atlas_assets)
# Not /W4: unicode_layout.cpp hides a parameter (C4457), which is the original's to change.
foreach(target unicode_layout font_atlas_assets shaped_paragraph fontpack)
    set_target_properties(${target} PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
    target_compile_options(${target} PRIVATE /utf-8 /EHsc)
endforeach()

# The boxes of a selection in text of both directions (src/selection_boxes.cpp).
add_library(native_editor_selection STATIC ${UPSTREAM}/src/native_editor_selection.cpp)
target_include_directories(native_editor_selection PUBLIC ${UPSTREAM}/include)

# The Steam Rich Presence text as UTF-8 (Steam only; the GOG builds have no such call).
add_library(native_steam_presence STATIC ${UPSTREAM}/src/native_steam_presence.cpp)
target_link_libraries(native_steam_presence PUBLIC unicode_text)
add_library(native_script_bom STATIC ${UPSTREAM}/src/native_script_bom.cpp)
target_include_directories(native_script_bom PUBLIC ${UPSTREAM}/include PRIVATE ${UPSTREAM}/vendor/utfcpp/source)
add_library(legacy_text STATIC ${UPSTREAM}/src/legacy_text.cpp ${UPSTREAM}/src/native_legacy_import.cpp)
target_link_libraries(legacy_text PUBLIC unicode_text native_script_bom)

# C++17 as in the original: its u8"" literals are char there, char8_t in C++20.
foreach(target unicode_text unicode_services unicode_search formatted_text unicode_editor glyph_registry native_script_bom
               legacy_text native_steam_presence native_color_strip native_editor_selection)
    set_target_properties(${target} PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
    target_compile_options(${target} PRIVATE /W4 /utf-8 /EHsc)
endforeach()

# Reads plugin.toml, runs `anvil gen` on symbols.toml and settings.toml, builds
# the DLL and lays out build/plugin/<id>/. Adds mei-check and, with
# -DEU4_DIR=<game folder>, mei-deploy.
# The plugin's glue to the original's search, the game's short names and its fields of one row, shared with port_tests.
add_library(port_search STATIC src/game_text.cpp src/short_names.cpp src/one_line_text.cpp)
target_include_directories(port_search PUBLIC src)
target_compile_features(port_search PUBLIC cxx_std_20)
target_link_libraries(port_search PUBLIC unicode_search)
target_compile_options(port_search PRIVATE /W4 /utf-8 /EHsc)
# The plugin's glue to the original's localisation import, shared with port_tests.
add_library(port_localisation STATIC src/localisation.cpp)
target_include_directories(port_localisation PUBLIC src)
target_compile_features(port_localisation PUBLIC cxx_std_20)
target_link_libraries(port_localisation PUBLIC legacy_text)
target_compile_options(port_localisation PRIVATE /W4 /utf-8 /EHsc)

# Dates and combat titles in CJK word order, shared with port_tests: the original's
# localized_format.cpp and Mei's Korean and title rules.
add_library(localized_format STATIC ${UPSTREAM}/src/localized_format.cpp)
target_include_directories(localized_format PUBLIC ${UPSTREAM}/include)
set_target_properties(localized_format PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_compile_options(localized_format PRIVATE /W4 /utf-8 /EHsc)
add_library(port_cjk_format STATIC src/cjk_format.cpp)
target_include_directories(port_cjk_format PUBLIC src)
target_compile_features(port_cjk_format PUBLIC cxx_std_20)
target_link_libraries(port_cjk_format PUBLIC localized_format)
target_compile_options(port_cjk_format PRIVATE /W4 /utf-8 /EHsc)

# The decoding of the per-glyph text blocks, shared with port_tests.
add_library(port_text_drawing STATIC src/text_drawing.cpp)
target_include_directories(port_text_drawing PUBLIC src)
target_compile_features(port_text_drawing PUBLIC cxx_std_20)
target_link_libraries(port_text_drawing PUBLIC formatted_text)
target_compile_options(port_text_drawing PRIVATE /W4 /utf-8 /EHsc)

# The glyphs above U+00FF of the game's fonts, one set per font page, and the font files read once,
# shared with port_tests.
add_library(port_glyph_sets STATIC src/glyph_sets.cpp src/font_files.cpp)
target_include_directories(port_glyph_sets PUBLIC src)
target_compile_features(port_glyph_sets PUBLIC cxx_std_20)
target_link_libraries(port_glyph_sets PUBLIC glyph_registry)
target_compile_options(port_glyph_sets PRIVATE /W4 /utf-8 /EHsc)

# Text in joined scripts, laid out by DirectWrite (src/shaping.hpp), shared with port_tests.
add_library(port_shaping STATIC src/shaping.cpp)
target_include_directories(port_shaping PUBLIC src)
target_compile_features(port_shaping PUBLIC cxx_std_20)
target_compile_definitions(port_shaping PRIVATE NOMINMAX)
target_link_libraries(port_shaping PUBLIC shaped_paragraph)
target_compile_options(port_shaping PRIVATE /W4 /utf-8 /EHsc)

# Run-time glyphs (docs/run-time-glyphs.md): the cells, encoders and metrics, the glyphs
# DirectWrite draws from the system's fonts, the arithmetic of sharp text and the distance fields of
# map names, shared with port_tests.
add_library(port_glyph_cells STATIC src/glyph_cells.cpp src/system_fonts.cpp src/text_pixels.cpp src/map_field.cpp)
target_include_directories(port_glyph_cells PUBLIC src)
target_compile_features(port_glyph_cells PUBLIC cxx_std_20)
target_link_libraries(port_glyph_cells PUBLIC glyph_registry port_localisation dwrite)
target_compile_options(port_glyph_cells PRIVATE /W4 /utf-8 /EHsc)

# The achievements window's texts and pinyin order (after EU4 Harmony), shared with port_tests.
add_library(port_achievements STATIC src/achievements.cpp)
target_include_directories(port_achievements PUBLIC src)
target_compile_features(port_achievements PUBLIC cxx_std_20)
target_compile_options(port_achievements PRIVATE /W4 /utf-8 /EHsc)

# People's names family name first, shared with port_tests: the original's name_policy.cpp and
# Mei's further cultures, marks and dynasty labels.
add_library(name_policy STATIC ${UPSTREAM}/src/name_policy.cpp)
target_link_libraries(name_policy PUBLIC unicode_services)
set_target_properties(name_policy PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_compile_options(name_policy PRIVATE /W4 /utf-8 /EHsc)
add_library(port_name_order STATIC src/name_order.cpp)
target_include_directories(port_name_order PUBLIC src)
target_compile_features(port_name_order PUBLIC cxx_std_20)
target_link_libraries(port_name_order PUBLIC name_policy)
target_compile_options(port_name_order PRIVATE /W4 /utf-8 /EHsc)

# Where the input method's messages go and where its windows sit, shared with port_tests.
add_library(port_ime STATIC src/ime_window.cpp)
target_include_directories(port_ime PUBLIC src)
target_compile_features(port_ime PUBLIC cxx_std_20)
target_link_libraries(port_ime PUBLIC imm32)
target_compile_options(port_ime PRIVATE /W4 /utf-8 /EHsc)

anvil_add_plugin(mei SOURCES src/plugin.cpp src/text_blocks.cpp src/text_input.cpp src/fonts.cpp src/script_lexer.cpp
    src/dates_titles.cpp src/glyph_pages.cpp src/achievement_hooks.cpp src/names.cpp src/sharp_text.cpp
    src/map_shader.cpp src/one_line_fields.cpp src/shaped_text.cpp src/selection_boxes.cpp)
target_include_directories(mei PRIVATE include)
target_link_libraries(mei PRIVATE port_search port_localisation port_text_drawing port_glyph_sets port_glyph_cells
    unicode_editor native_steam_presence native_color_strip port_cjk_format port_achievements
    port_name_order port_ime port_shaping native_editor_selection)

# The release package (`cmake --install build --component plugin --prefix dist/package`):
# mei/ as Anvil loads it, with the licences of the code it holds. Mei's fonts are written
# apart (tools/mei-seed-fonts.py) and go to the Workshop mod's gfx/fonts/mei/.
install(TARGETS mei RUNTIME DESTINATION mei COMPONENT plugin)
install(FILES plugin.toml symbols.toml settings.toml LICENSE DESTINATION mei COMPONENT plugin)
install(DIRECTORY translations DESTINATION mei COMPONENT plugin FILES_MATCHING PATTERN "*.toml")
install(FILES ${UPSTREAM}/THIRD_PARTY_NOTICES.md DESTINATION mei/third-party COMPONENT plugin)
install(FILES ${UPSTREAM}/vendor/utfcpp/LICENSE DESTINATION mei/third-party RENAME utfcpp-LICENSE.txt COMPONENT plugin)

# The original's own unit tests of the parts this plugin uses: UTF-8 text, the
# EU4DLL escape conversion, search, pinyin, the glyph registry, the Rich Presence text and colour stripping.
# They run on this build of them.
enable_testing()
foreach(test unicode_text unicode_services unicode_search native_search pinyin_fuzzy search_resources yaml_input
             legacy_text glyph_registry native_script_bom unicode_editor native_editor_select_all native_steam_presence
             native_color_strip localized_format)
    add_executable(${test}_tests ${UPSTREAM}/tests/${test}_tests.cpp)
    set_target_properties(${test}_tests PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
    target_compile_options(${test}_tests PRIVATE /W4 /utf-8 /EHsc /D_CRT_SECURE_NO_WARNINGS)
    add_test(NAME ${test} COMMAND ${test}_tests WORKING_DIRECTORY ${UPSTREAM})
endforeach()
target_link_libraries(unicode_text_tests PRIVATE unicode_text)
target_link_libraries(unicode_services_tests PRIVATE unicode_services)
target_link_libraries(yaml_input_tests PRIVATE unicode_text)
target_link_libraries(legacy_text_tests PRIVATE legacy_text)
target_link_libraries(glyph_registry_tests PRIVATE glyph_registry)
target_link_libraries(native_script_bom_tests PRIVATE native_script_bom)
target_link_libraries(unicode_editor_tests PRIVATE unicode_editor)
target_link_libraries(native_editor_select_all_tests PRIVATE unicode_editor)
target_link_libraries(native_steam_presence_tests PRIVATE native_steam_presence)
target_link_libraries(native_color_strip_tests PRIVATE native_color_strip)
target_link_libraries(localized_format_tests PRIVATE localized_format)
foreach(test unicode_search native_search pinyin_fuzzy search_resources)
    target_link_libraries(${test}_tests PRIVATE unicode_search)
endforeach()

# This plugin's own glue: the detours pick the same callers as the original, the
# localisation import keeps the game's text in UTF-8, and the text blocks decode it.
add_executable(port_tests tests/port_tests.cpp tests/localisation_tests.cpp tests/text_drawing_tests.cpp
    tests/cjk_format_tests.cpp tests/settings_notes_tests.cpp tests/glyph_sets_tests.cpp tests/font_files_tests.cpp tests/glyph_cells_tests.cpp
    tests/short_names_tests.cpp tests/one_line_text_tests.cpp
    tests/achievements_tests.cpp tests/name_order_tests.cpp tests/text_pixels_tests.cpp
    tests/map_field_tests.cpp tests/ime_window_tests.cpp tests/shaping_tests.cpp)
target_compile_features(port_tests PRIVATE cxx_std_20)
target_link_libraries(port_tests PRIVATE port_search port_localisation port_text_drawing port_cjk_format
    port_glyph_sets port_glyph_cells port_achievements port_name_order port_ime port_shaping)
target_compile_options(port_tests PRIVATE /W4 /utf-8 /EHsc)
add_test(NAME port COMMAND port_tests)

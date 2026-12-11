"""Writes symbols.toml from the original's hook tables, so that every address is written once.

Usage: python -I tools/gen-symbols.py <eu4.exe> [upstream] [--build <eu4.exe> <map.json>]... > symbols.toml

It reads the original (the `upstream` submodule): the MinHook table and calls in src/plugin.cpp,
the stubs in src/*_hooks.asm and the continuation addresses they jump to, and the byte patches.
The bytes are read from <eu4.exe> (EU4 1.37.5 Steam, SHA-256 9AD3EFE1...D771A) and written only
as their digest, `sha256` and `size` (Anvil ADR 0003, Anvil 1.10), never as the bytes themselves;
a value that is the same on every build gets its `is`. `anvil check . --exe` then verifies them
and the instruction boundaries.

Each --build adds a game build (Anvil design 5.2), GOG 1.37.5.2 first: tools/gog-1.37.5.2.json with
the GOG eu4.exe (SHA-256 D29CF745...155319). A symbol's address comes from the map, its digest from
that eu4.exe, shared when its bytes equal every other build's. A symbol the map gives null is
`absent` on that build (Anvil 1.9).

A map is the report of `anvil port symbols.toml ... --format json`: `build` and `symbols`. Its
`symbols` holds only what the port placed, so add what it left by hand: the address, or null.
"""
import hashlib
import json
import re
import struct
import sys
from pathlib import Path

STEAM = "eu4-1.37.5-steam-win64"
args = sys.argv[1:]
further = []  # the builds after Steam: id, map path, image, addresses
while "--build" in args:
    i = args.index("--build")
    image, map_path = Path(args[i + 1]).read_bytes(), Path(args[i + 2])
    port = json.loads(map_path.read_text(encoding="utf-8"))
    further.append((port["build"], map_path, image, {k: (None if v is None else int(v, 16)) for k, v in port["symbols"].items()}))
    del args[i:i + 3]
exe = Path(args[0]).read_bytes()
src = Path(args[1] if len(args) > 1 else "upstream")
plugin = (src / "src/plugin.cpp").read_text(encoding="utf-8")


def sections_of(image):
    pe = struct.unpack_from("<I", image, 0x3C)[0]
    count = struct.unpack_from("<H", image, pe + 6)[0]
    optional = struct.unpack_from("<H", image, pe + 20)[0]
    return [struct.unpack_from("<IIII", image, pe + 24 + optional + 40 * i + 8) for i in range(count)]


sections = sections_of(exe)
sections_by_build = {build: sections_of(image) for build, _, image, _ in further}


def at(rva, n, image=None, secs=None):
    image, secs = (exe, sections) if image is None else (image, secs)
    for vsize, va, rsize, raw in secs:
        if va <= rva < va + max(vsize, rsize):
            return image[raw + rva - va: raw + rva - va + n]
    raise ValueError(hex(rva))


placements = {}  # symbol -> [(build, rva, bytes)], for the values' `is`


def where(name, rva, n):
    """The keys that place a symbol: rva and, with n, the digest of its n bytes; in every build with --build."""
    placed, absent = [(STEAM, rva, at(rva, n) if n else None)], []
    placements[name] = placed
    for build, map_path, image, addresses in further:
        if name not in addresses:
            raise SystemExit(f"{name}: not in {map_path}: add its address for {build}, or null if the build has no such code")
        other = addresses[name]
        if other is None:
            absent.append(build)
        else:
            placed.append((build, other, at(other, n, image, sections_by_build[build]) if n else None))
    missing = ['absent = [' + ", ".join(f'"{build}"' for build in absent) + "]"] if absent else []
    if len(placed) == 1:
        return [f"rva = 0x{rva:X}"] + (digest(placed[0][2]) if n else []) + missing
    if not n:
        return [f'build."{build}" = {{ rva = 0x{place:X} }}' for build, place, _ in placed] + missing
    if len({code for _, _, code in placed}) == 1:
        return digest(placed[0][2]) + [f'build."{build}" = {{ rva = 0x{place:X} }}' for build, place, _ in placed] + missing
    return [f'build."{build}" = {{ rva = 0x{place:X}, {", ".join(digest(code))} }}' for build, place, code in placed] + missing


def digest(code):
    """The keys that verify bytes without stating them (Anvil ADR 0003): SHA-256 of the bytes and their count."""
    return [f'sha256 = "{hashlib.sha256(code).hexdigest().upper()}"', f"size = {len(code)}"]


def value_line(symbol, name, fields):
    """A `values` entry; with `is` when the value its bytes give is the same on every build (as Anvil's
    tools/symbols-to-digest.py writes it), so that `anvil gen` keeps it a constant."""
    found = set()
    for _, rva, code in placements[symbol]:
        raw = int.from_bytes(code[fields["at"]: fields["at"] + (4 if "rip_relative" in fields else fields["size"])], "little")
        if "rip_relative" in fields:
            raw = rva + fields["rip_relative"] + (raw - (1 << 32) if raw >= 1 << 31 else raw)
        found.add(raw)
    keys = [f'{key} = "{value}"' if isinstance(value, str) else f"{key} = {value}" for key, value in fields.items()]
    if len(found) == 1:
        number = found.pop()
        keys.append(f"is = 0x{number:X}" if number < 1 << 63 else f'is = "0x{number:X}"')
    return f"values.{name} = {{ {', '.join(keys)} }}"


# Function hooks are declared up to the first instruction boundary at or after 16 bytes
# (anvil check names the boundary when a declaration cuts an instruction).
FUNCTION_BYTES = {0x16FD650: 20, 0x1705180: 21, 0x1704AF0: 17, 0x159B470: 18, 0x16FC3D0: 20, 0x170CD10: 17,
                  0x170D1D0: 21, 0x170EBF0: 18, 0x15105B0: 20, 0x1594360: 18, 0xFD5B70: 20, 0x16D6640: 19,
                  0x1765850: 17, 0x1764940: 18, 0x15385A0: 20, 0x15361F0: 20, 0x1536060: 20, 0x1535EB0: 20,
                  0x1537210: 20, 0x1534250: 19, 0x15353F0: 17, 0x14DB940: 17, 0x1534100: 17, 0xB19590: 18,
                  0x15354E0: 20, 0x1536B80: 19, 0x1506D30: 20, 0x14C7890: 20, 0xE3D40: 18, 0x1539820: 19, 0x1536F50: 20, 0x95660: 17,
                  0x95110: 18, 0x19FAD70: 19, 0x1734490: 7, 0x1735E00: 7, 0x153AA90: 20,
                  0x1537480: 17, 0x1595570: 17}
# The hooks this plugin makes so far, with their C signatures.
SIGNATURES = {
    "find_country_name": "uint64_t (const char* name, uint64_t length, uint64_t start, const char* query, uint64_t query_length)",
    "find_province_distance": "int64_t (const void* name, const void* query)",
    "construct_colorless_text": "void* (const void* source, void* target)",
    "format_localized_battle_title": "void* (const void* combat, void* result)",
    "import_legacy_localization": "void (const void* key, const void* value, int version, int unused, const void* context)",
    "parse_utf8_yaml": "void (void* file, const void* input, const char* name, void* language, void* key, void* context)",
    "destroy_font_table": "void (void* table)",
    "measure_paragraph_text": "int (void* font, const char* text, int length, bool formatted)",
    "measure_paragraph_height": "int (void* font, const void* text, int width, int height, const int* margin, bool formatted)",
    "consume_editor_commit": "bool (void* callback, const char* character)",
    "insert_editor_commit": "void (void* widget, const void* text)",
    "editor_key": "bool (void* widget, const void* event)",
    "editor_left": "void (void* widget)",
    "editor_right": "void (void* widget)",
    "assign_editor_prefix": "void* (void* target, const char* text, uint64_t size)",
    "load_font_atlas": "void (void* font)",
    "construct_script_file": "void* (void* lexer, void* path)",
    "construct_script_file_mode": "void* (void* lexer, void* path, int mode)",
    "construct_script_stream": "void* (void* lexer, void* input, bool own_input)",
    "read_legacy_script_token": "int (void* lexer)",
    "read_legacy_binary_token": "int (void* lexer)",
    "editor_selection": "void (void* widget)",
    "editor_point": "void (void* widget, const void* row, const void* point)",
    "editor_caret_position": "void* (void* widget, void* result)",
    "editor_anchor_position": "void* (void* widget, void* result)",
    "draw_editor_text": "void (void* outer)",
    "editor_width_fit": "int (void* widget, const void* text)",
    "editor_word_break": "int (void* widget, const void* text, int fit)",
    "construct_editor_space_row": "void* (void* row, const void* source)",
    "paste_editor_clipboard": "void (void* widget)",
    "filter_editor_text": "void (void* text, const void* blacklist)",
    "create_editor_sprite": "void* (void* graphics, const void* name, void* parent, uint8_t flags, void* output)",
    "setup_editor": "void (void* outer, void* parent)",
    "destroy_editor": "void (void* outer)",
    "focus_editor_ime_rect": "void (void* outer)",
    "blur_editor_ime_rect": "void (void* outer)",
    "hide_editor": "void (void* outer)",
    "show_native_ime_candidates": "int (void* window, uint32_t message, uint64_t parameter, void* flags, void* video)",
    "paint_editor_ime_rect": "void (void* outer)",
}
# The game's functions this plugin calls, with their C signatures; the address is the
# original's `address(0x...)` for the same name in src/plugin.cpp.
CALLS = {
    "register_imported_text": ("void (void* collection, const char* key, const char* value, int line, int version, bool replace)",
                               "the game's registration of one localisation value, which import_legacy_localization calls"),
    "repeat_text": ("char* (void* target, uint64_t count, uint8_t character)",
                    "the game's std::string assign of count copies of a character, which the copy blocks call"),
    "append_text": ("void* (void* target, const char* text, uint64_t size)",
                    "the game's std::string append, which button_icon_copy_block calls"),
}
# Game functions and data the original reaches as image+0x... inside a function body
# (plugin.cpp consume_editor_commit), with their C signatures or types.
INLINE = {
    "find_element": (0x14DB3C0, 'signature = "void* (void* set, const void* key)"',
                     "the game's set lookup that consume_editor_commit calls for its seven-character restriction"),
    "string_destroy": (0x95660, 'signature = "void (void* target)"',
                       "the game's std::string destructor (native_editor_text.cpp)"),
    "delete_sprite": (0x14DB6A0, 'signature = "void (void* graphics, void* sprite)"',
                      "the end of a sprite that create_editor_sprite made (the original's selection boxes)"),
    "editor_move_caret": (0x1536F50, 'signature = "void (void* widget, uint32_t offset)"',
                          "the text field's caret move to a byte offset (native_editor_text.cpp)"),
    "resolve_resource": (0x19FAD70, 'signature = "const void* (const char* path)"',
                         "the game's resource resolver: the first mounted source of a path (the original's native_font_source)"),
    "clipboard_text": (0x1734490, 'signature = "char* ()"', "SDL_GetClipboardText, which the original's paste calls"),
    "clipboard_free": (0x1735E00, 'signature = "void (void* text)"', "SDL_free, which the original's paste calls"),
    "editor_row_offset": (0x153AA90, 'signature = "uint32_t (void* widget, uint32_t row, uint32_t column)"',
                          "the text field's byte offset of a row and column (the original's trim_editor_grapheme)"),
    "text_box_class": (0x1D91358, 'type = "void*"', "the text box's vtable, by which one_line_fields.cpp knows a text box"),
    "text_box_field_class": (0x1D915C0, 'type = "void*"',
                             "the vtable of the text field in a text box (at +0xC8), which no other editor has"),
    "editor_restricted_characters": (0x1D91328, 'type = "char"',
                                     "the seven characters a restricted text field refuses (consume_editor_commit)"),
}
# Game data this plugin reads that the game writes (memory "write"): Steam address, type and note.
OWN_DATA = {
    "text_texture_powers_of_two": (0x2453EC9, 'type = "uint8_t"',
                                   "nonzero when the game makes the texture a button's or tooltip's text is drawn into "
                                   "a power of two across and down (read at 0x1597890)"),
}
# Game functions this plugin hooks whole where the original replaces a block in their loop, with
# their C signatures: one call per text instead of one block per byte (lab #140).
OWN_HOOKS = {
    "lower_ascii_text": (0x15503F0, "void (char* text, uint64_t size)",
                         "lowers a text in place with the C runtime's tolower up to its first zero or size bytes "
                         "(map_lower_block is its loop body); the plugin replaces it whole and lowers ASCII only"),
    "upper_ascii_text": (0x14BA7F0, "void (char* text, uint64_t size)",
                         "uppers a text in place with the C runtime's toupper up to its first zero or size bytes "
                         "(map_upper_block is its loop body); the plugin replaces it whole and uppers ASCII only"),
    "editor_rows": (0x1537480, "void (void* widget, void* text, void* rows)",
                    "splits an editor's text into rows at its width, or only at line feeds when the byte at +0xDA "
                    "is not 0; the plugin sets that byte for a field of one row"),
    "read_font_file": (0x1595570, "void (void* font)",
                       "reads a font's .fnt file into it, for load_font_atlas: the line height (+0x960) and base (+0x964), "
                       "the 256 glyph records (+0x120) and the kerning pairs (+0x920); the plugin gives a font the "
                       "result of an earlier font that read the same file"),
    "unit_short_name": (0xD46E10, "void* (const void* unit, void* result, int max_length)",
                        "a unit's name (+0x148) in result, cut to max_length - 3 bytes and '...' when its size "
                        "(+0x158) is above max_length and max_length is 3 or more (an army's and a navy's "
                        "virtual function at +0x48); the plugin cuts on whole characters by width"),
    "idea_modifier_label": (0x125F570, "void* (void* result, const void* modifier, int level, int max_length)",
                            "the nation designer's label of an idea's modifier, 'name: value', with the name cut "
                            "to max_length - 3 bytes and '...' when the last ':' is past max_length; the plugin "
                            "cuts on whole characters by width"),
}
# Blocks this plugin replaces that the original leaves alone: Steam address, the block's size, and where it
# continues, with their names and what they do.
OWN_BLOCKS = {
    0xFD4683: ("map_upright_block", 11, 0xFD468E, "map_upright_return",
               "a country label's glyph along its curve, after its direction is normalized: lea rdx, [rbp]; "
               "lea rcx, [rbp+0x320]; the plugin turns the glyph of a one-character label upright"),
    0xFD6A6A: ("map_curved_scale_block", 8, 0xFD6A72, "map_curved_scale_return",
               "a country label's scale (xmm12 in 0xFD5B70) once the label fits: mov rax, [r12+0x30]; mov [rdi], rax; "
               "the plugin multiplies the scale by map_name_size"),
    0xFD7457: ("map_straight_scale_block", 8, 0xFD745F, "map_straight_scale_return",
               "a straight label's scale in 0xFD7200: movss xmm2, [rax+0x6b0]; the plugin multiplies it by map_name_size"),
    # Sharp text above UI scale 1 (docs/run-time-glyphs.md, stage 3): the glyphs of a font drawn denser than its
    # GUI units are placed on whole pixels, and button text is drawn into a texture of as many pixels.
    0x159A1EA: ("main_text_begin_block", 7, 0x159A1F1, "main_text_begin_return",
                "main text (0x15988E0, the font in r14) once it has set its origin at [rbp-0x20]: mov rax, -1; "
                "the plugin reads where the pixels are for the call"),
    0x159A954: ("main_text_quad_block", 12, 0x159A960, "main_text_quad_return",
                "main text's glyph (rdx) once its corners are known (left xmm4 and [rsp+0x50], right xmm14, bottom "
                "xmm2 and [rsp+0x70], top xmm15): movsx eax, word [rdx]; movd xmm0, [r14+0x978]; the plugin puts "
                "the corners of a dense font's glyph on pixel edges"),
    0x159858C: ("button_quad_block", 11, 0x1598597, "button_quad_return",
                "button text's glyph (r8, font rdi) where its bottom (xmm1) is cut to whole GUI units: "
                "cvttss2si eax, xmm1; movd xmm2, eax; cvtdq2ps xmm2, xmm2; the plugin keeps the four corners as "
                "floats (with button_left_float, button_top_float and button_right_float) and puts a dense font's "
                "on pixel edges"),
    0x1551A73: ("texture_shown_block", 10, 0x1551A7D, "texture_shown_return",
                "a text texture's element (rbx) shown, before its matrix ([rbp-0x40]) goes to the constants: "
                "mov r9d, -1; lea r8, [rbp-0x40]; the plugin shows a texture made in pixels at its own size"),
    0x15978BF: ("texture_kept_block", 18, 0x15978D1, "texture_kept_remake",
                "button text (font rdi): whether the texture kept ([rsp+0x48]) is the size wanted ([rbp-0x68]), "
                "then texture_kept_reuse; the plugin compares the pixels a dense font's text takes"),
    0x15978FD: ("texture_make_block", 12, 0x1597909, "texture_make_return",
                "button text (font rdi) makes its texture, r10d by r8d: mov r9d, 0xb; mov edx, r10d; mov rcx, r12; "
                "the plugin makes a dense font's texture in pixels"),
}
# Further places a replaced block of this plugin continues at, besides its resume.
OWN_CONTINUATIONS = {0x159791B: "texture_kept_reuse"}
# Instructions this plugin replaces with a three-byte NOP: button text converts its glyph's corners from whole GUI
# units to floats there, which button_quad_block leaves as floats already.
OWN_PATCHES = {
    0x159859C: ("button_left_float", 3, "button text's glyph left: cvtdq2ps xmm0, xmm0"),
    0x1598601: ("button_top_float", 3, "button text's glyph top: cvtdq2ps xmm7, xmm7"),
    0x1598643: ("button_right_float", 3, "button text's glyph right: cvtdq2ps xmm0, xmm0"),
}
# Mei's own hooks of the achievements window (EU4 Harmony's achievements module): the size of the
# declared bytes, the C signature and what the function does.
ACHIEVEMENT_HOOKS = {
    "achievement_name": (0x95D30, 20, "void* (const void* achievement, void* result)",
                         "constructs an achievement's name in result: the platform's text (Steam's, through its "
                         "object at achievement_platform_read) narrowed to Windows-1252 when it has one, else the "
                         "localised name; the plugin prefers the localised name"),
    "achievement_description": (0x95ED0, 20, "void* (const void* achievement, void* result)",
                                "constructs an achievement's description in result as achievement_name does; the "
                                "plugin prefers the localised description"),
    "sort_achievements": (0xDEE070, 17, "void (void* list)",
                          "sorts an array of achievements stably by the bytes of their names (achievement_name) "
                          "before the achievements window lists them; the plugin sorts Chinese names by pinyin"),
}
# The instructions whose bytes give the offsets the achievement hooks read: value name, the byte it is
# at and what it is.
ACHIEVEMENT_SITES = {
    0x95D73: ("achievement_platform_read", 4, "offset", 3, "achievement_name reads the achievement's platform object"),
    0x95D83: ("achievement_platform_name_call", 3, "slot", 2,
              "achievement_name calls the platform object's name getter, which returns a pointer to its string"),
    0x95F23: ("achievement_platform_description_call", 3, "slot", 2,
              "achievement_description calls the platform object's description getter"),
    0x95E78: ("achievement_local_name_read", 4, "offset", 3, "achievement_name takes the localised name"),
    0x96018: ("achievement_local_description_read", 4, "offset", 3,
              "achievement_description takes the localised description"),
    0xDEE131: ("achievement_list_data_read", 4, "offset", 3, "sort_achievements reads the array's elements"),
    0xDEE135: ("achievement_list_count_read", 4, "offset", 3, "sort_achievements reads the array's count, an int"),
}
# Calls the original recognises by where they return on Steam (native_search.cpp, and plugin.cpp
# for text input): their call instructions, so that the plugin finds them on every build.
CALL_SITES = {
    0xEFC38F: ("country_find_call_efc38f", 5, "lobby search: find_country_name on a country's name"),
    0x1141FE6: ("country_find_call_1141fe6", 5, "goto box: find_country_name on a name"),
    0x11420DD: ("country_find_call_11420dd", 5, "goto box: find_country_name on a second name"),
    0x114218D: ("province_distance_call_114218d", 5, "goto box: find_province_distance on a name"),
    0x11421AD: ("province_distance_call_11421ad", 5, "goto box: find_province_distance on a second name"),
    0x14E9CB3: ("queued_character_call_14e9cb3", 3, "the input queue's type-2 consumer: consume_editor_commit through the callback"),
    0x153560F: ("commit_insert_call_153560f", 6, "consume_editor_commit's insertion: insert_editor_commit through the widget"),
    0x1536C32: ("write_filter_call_1536c32", 5, "the field's refused characters in insert_editor_commit: filter_editor_text"),
    0x15A05A8: ("font_filter_call_15a05a8", 5, "the font's refused characters: filter_editor_text"),
    0x1415F33: ("tooltip_insert_call_1415f33", 5, "a tooltip's temporary editor: insert_editor_commit"),
    0x83EADB: ("lobby_chat_insert_call_83eadb", 5, "a lobby chat message's temporary editor: insert_editor_commit"),
}
# Calls of find_country_name that the original leaves to the game and Mei's search takes over, as
# EU4 Harmony 1.2.0 does (game_text.cpp): their call instructions, found the same way.
SEARCH_CALL_SITES = {
    0x11989BA: ("ledger_find_call_11989ba", 5, "the ledger's country filter: find_country_name on a country's name"),
    0x825AA2: ("message_find_call_825aa2", 5, "the message settings search: find_country_name on a message's name, once per word"),
}
# Where the text field cuts a text to a byte limit (the original hooks std::string assign, which has
# 17,000 call sites, and picks these by their return addresses; these blocks replace the three calls).
PREFIX_BLOCKS = {
    0x153A306: ("prefix_assign_block_153a306", "the text buffer's append of a text that may not fit"),
    0x153A717: ("prefix_assign_block_153a717", "the text buffer's append of a text to its string"),
    0x153A99B: ("prefix_assign_block_153a99b", "the text buffer's insertion of a text"),
}
# Mei's own name order (src/names.cpp): 5-byte calls and jumps it replaces as blocks, and a call it recognises by
# where it returns. The original has none of them.
NAME_SITES = {
    0x319257: ("heir_succeeds_name_call_319257",
               "the lines on what follows a ruler's death (0x318870): the append of a space and the dynasty to the "
               "heir's given name before MDEATH_HEIR_SUCCEEDS; the heir is in rbx; the plugin replaces it as a block"),
    0x319324: ("heir_regency_name_call_319324",
               "the same before MDEATH_REGENCY_RULE; the heir is in rbx; the plugin replaces it as a block"),
    0x3142F7: ("generated_name_call_3142f7",
               "a generated person's name (0x313F40: advisors, generals, new rulers without a dynasty): the append of "
               "the family name to the given names and a space; the culture is in r14; the plugin replaces it as a block"),
    0x868C0F: ("mercenary_leader_name_call_868c0f",
               "a mercenary company's new leader (0x868A20): the append of a space and the family name to the given "
               "name; the culture is in r14; the plugin replaces it as a block"),
    0x5B9C0D: ("dynasty_name_assign_jump_5b9c0d",
               "the dynasty's name as a localisation property: the tail jump to std::string assign of the name, "
               "followed by the function's ret; the plugin replaces it as a block"),
    0x10AB97C: ("dynasty_map_label_copy_call_10ab97c",
                "the dynasty map mode's copy of a dynasty's name into its 45-byte label (strncpy); the plugin "
                "replaces it as a block"),
    0xA4BEF2: ("ruler_leader_name_call_a4bef2",
               "the ruler's full name (0xA4B2C0) copied to the general a ruler becomes (0xA4BAA0); the plugin leaves "
               "the name of this caller, which it knows by where the call returns, in the game's order"),
}
# Calls the original picks by where they return on Steam and the plugin redirects instead, so its
# target sees only that caller (Anvil's redirect_call); a map gives null where a build has no such call.
REDIRECTS = {
    0x1432256: ("topbar_date_call_1432256",
                "the top bar's refresh of its speed controls: format_localized_date on the top bar's date, which the "
                "original picks by its return 0x143225B"),
    0x6E5CEF: ("end_of_month_date_call_6e5cef",
               "the date's end-of-month text: concat_localized_date of a month and a year, which the original "
               "picks by its return 0x6E5CF4"),
    0x6E61B9: ("month_year_date_call_6e61b9",
               "the date's long month-and-year text: concat_localized_date of a month and a year, which the original "
               "picks by its return 0x6E61BE"),
    0xA52956: ("claim_strength_date_call_a52956",
               "an heir's claim strength text: concat_localized_date of a month and a year (EU4DLL's M, Y)"),
    0x12BA0E6: ("rebel_date_call_12ba0e6",
                "a rebel faction's update (the rebels' outliner entry): concat_localized_date of a month and a year (EU4DLL's M, Y)"),
    0x1133A58: ("game_setup_date_call_1133a58",
                "the game set-up's date: concat_localized_date of a month and a year (EU4DLL's M Y)"),
    0x5CA246: ("save_path_transliterate_call_5ca246",
               "the save's full path: transliterate_save_path on the save's path, which the original "
               "picks by its return 0x5CA24B"),
    0xA901FE: ("presence_conversion_call_a901fe",
               "the Steam Rich Presence text: convert_steam_presence, which the original picks by its return 0xA90203"),
}
# Values of blocks, taken from their verified bytes: the original's address(0x...) for the same data.
VALUES = {
    "main_copy_block": [("copy_buffer", {"at": 20, "rip_relative": 24, "type": "uint8_t"})],
    # the relative call to the game's operator new (the original's g_engine_new)
    "font_allocate_block": [("engine_new", {"at": 6, "rip_relative": 10})],
}
# What the 26 byte patches change (Ghidra, EU4 engine lab docs/anvil-unicode-patch-research.md).
CALL_TARGETS = {0x1705180: ("save_transliterate", "CP1252 transliteration of a save name"),
                0x15503F0: ("search_lower", "per-byte tolower of a search key"),
                0x1704D70: ("search_unaccent", "Latin-1 accent stripping of a search key")}
CONSTANTS = {0x1595C88: ("font_codepoint_limit", "the font loader's highest code point, 0xFF, as a 32-bit immediate; the original makes it 0x10FFFF"),
             0x16C2CBA: ("texture_file_limit", "the largest texture file read through PHYSFS_read, 0x1000000, as a 32-bit immediate; the original makes it 0x4000000"),
             0x1764E56: ("sdl_ime_ui_less", "an address computation in the SDL IME set-up; the original jumps past the UI-less TSF manager")}

# Hooks of the original that Mei leaves out, with why. Their block and the continuations only they jump to are not
# written: anvil check --exe would report them, and no change of the plugin uses them.
LEFT_OUT = {"speed_increase_hook": "its block has a short branch before the last of its first 5 bytes, which Anvil "
                                   "cannot relocate (Anvil 1.26); Mei does not port the original's '=' alias of "
                                   "the speed-up key"}

asm = {}
for f in sorted(src.glob("src/*_hooks.asm")):
    for m in re.finditer(r"^(\w+) PROC\b(.*?)^\1 ENDP", f.read_text(encoding="utf-8", errors="replace"), re.S | re.M):
        asm[m.group(1)] = (f.stem, sorted(set(re.findall(r"jmp\s+qword ptr \[(g_\w+)\]", m.group(2)))))
returns = {m.group(1): int(m.group(2), 16) for m in re.finditer(r"\b(g_\w+)\s*=\s*address\(0x([0-9a-f]+)\)", plugin)}

hooks = []
table = re.search(r"const Hook hooks\[\]=\{(.*?)\};", plugin, re.S).group(1)
for m in re.finditer(r"\{0x([0-9a-f]+),reinterpret_cast<void\*>\(([\w:]+)\)\}", table):
    hooks.append((int(m.group(1), 16), m.group(2).split("::")[-1], False))
for m in re.finditer(r"MH_CreateHook\(image\+0x([0-9a-f]+),reinterpret_cast<void\*>\(([\w:]+)\),\s*(nullptr|reinterpret_cast)", plugin):
    hooks.append((int(m.group(1), 16), m.group(2).split("::")[-1], m.group(3) != "nullptr"))
patches = []
consts = re.search(r"const DataPatch constants\[\]=\{(.*?)\};", plugin, re.S).group(1)
for m in re.finditer(r"\{0x([0-9a-f]+),bytes\(\"([0-9a-f]+)\"\)", consts):
    patches.append((int(m.group(1), 16), bytes.fromhex(m.group(2))))

if further:
    out = ["# Generated by tools/gen-symbols.py from the original's hook tables (upstream/, see",
           "# README.md for the commit), eu4.exe 1.37.5 Steam and, for the GOG build 1.37.5.2,",
           "# tools/gog-1.37.5.2.json. Do not edit by hand: change the generator or the map and run",
           "# `anvil check . --exe <eu4.exe>` once per build to write symbols.lock.",
           *(f"# Later builds: tools/{map_path.name}." for _, map_path, _, _ in further[1:]),
           "builds = [" + ", ".join(f'"{build}"' for build in [STEAM] + [b[0] for b in further]) + "]", ""]
else:
    out = ["# Generated by tools/gen-symbols.py from the original's hook tables (upstream/, see",
           "# README.md for the commit) and eu4.exe 1.37.5 Steam. Do not edit by hand: change the",
           "# generator and run `anvil check . --exe <eu4.exe>` to write symbols.lock.",
           f'build = "{STEAM}"', ""]
continuations = {}
for rva, callback, trampoline in hooks:
    if callback in LEFT_OUT:
        continue
    if callback in asm:
        stub, targets = asm[callback]
        conts = sorted((returns[g], g) for g in targets)
        later = [c for c in conts if c[0] > rva and c[0] - rva <= 96]
        name = callback.removesuffix("_hook") + "_block"
        end = later[0][0] if later else None
        out += [f"[symbol.{name}]", *where(name, rva, (end - rva) if end else 5), 'memory = "code"']
        if end:
            out.append(f'resume = "{later[0][1].removeprefix("g_")}"')
        out += [value_line(name, value, fields) for value, fields in VALUES.get(name, [])]
        others = [g.removeprefix("g_") for c, g in conts if c != end]
        note = f"{stub}.asm {callback}" + (f"; also continues at {', '.join(others)}" if others else "")
        out += [f'note = "{note}"', ""]
        for c, g in conts:
            continuations.setdefault(c, g.removeprefix("g_"))
    else:
        out += [f"[symbol.{callback}]", *where(callback, rva, FUNCTION_BYTES.get(rva, 16)), 'memory = "code"']
        if callback in SIGNATURES:
            out.append(f'signature = "{SIGNATURES[callback]}"')
        out += [f'note = "function hook of the original{"" if trampoline else " that does not call the game function"} ({callback})"', ""]
for name, (signature, note) in CALLS.items():
    rva = int(re.search(rf"\b{name}=reinterpret_cast<[\w:]+>\(address\(0x([0-9a-f]+)\)\)", plugin).group(1), 16)
    out += [f"[symbol.{name}]", *where(name, rva, FUNCTION_BYTES.get(rva, 16)), 'memory = "code"',
            f'signature = "{signature}"', f'note = "{note}"', ""]
for name, (rva, kind, note) in INLINE.items():
    if kind.startswith("signature"):
        out += [f"[symbol.{name}]", *where(name, rva, FUNCTION_BYTES.get(rva, 16)), 'memory = "code"', kind,
                f'note = "{note}"', ""]
    else:
        out += [f"[symbol.{name}]", *where(name, rva, 0), 'memory = "read"', kind, f'note = "{note}"', ""]
for name, (rva, kind, note) in OWN_DATA.items():
    out += [f"[symbol.{name}]", *where(name, rva, 0), 'memory = "write"', kind, f'note = "{note}"', ""]
for name, (rva, signature, note) in OWN_HOOKS.items():
    out += [f"[symbol.{name}]", *where(name, rva, FUNCTION_BYTES.get(rva, 16)), 'memory = "code"', f'signature = "{signature}"',
            f'note = "{note}"', ""]
for rva, (name, size, resume, resume_name, note) in OWN_BLOCKS.items():
    out += [f"[symbol.{name}]", *where(name, rva, size), 'memory = "code"', f'resume = "{resume_name}"',
            f'note = "{note}"', ""]
    continuations.setdefault(resume, resume_name)
for rva, name in OWN_CONTINUATIONS.items():
    continuations.setdefault(rva, name)
for rva, (name, size, note) in OWN_PATCHES.items():
    out += [f"[symbol.{name}]", *where(name, rva, size), 'memory = "code"',
            f'note = "{note}; the plugin makes it a NOP"', ""]
for rva, (name, size, note) in CALL_SITES.items():
    out += [f"[symbol.{name}]", *where(name, rva, size), 'memory = "code"',
            f'note = "{note}; the plugin maps where it returns to the Steam address the original checks"', ""]
for rva, (name, size, note) in SEARCH_CALL_SITES.items():
    out += [f"[symbol.{name}]", *where(name, rva, size), 'memory = "code"',
            f'note = "{note}; the plugin maps where it returns to the Steam address its search checks"', ""]
for rva, (name, note) in REDIRECTS.items():
    out += [f"[symbol.{name}]", *where(name, rva, 5), 'memory = "code"', f'note = "{note}; the plugin redirects it"', ""]
for rva, (name, where_from) in PREFIX_BLOCKS.items():
    out += [f"[symbol.{name}]", *where(name, rva, 5), 'memory = "code"',
            f'note = "{where_from}: call of assign_editor_prefix with a byte-limited prefix"', ""]
for rva, (name, note) in NAME_SITES.items():
    out += [f"[symbol.{name}]", *where(name, rva, 5), 'memory = "code"', f'note = "{note}"', ""]
for c, name in sorted(continuations.items()):
    out += [f"[symbol.{name}]", *where(name, c, 4), 'memory = "code"', 'note = "where a replaced block continues"', ""]
for rva, before in patches:
    if rva in CONSTANTS:
        name, note = CONSTANTS[rva]
    else:
        target = (rva + 5 + struct.unpack("<i", before[1:5])[0]) & 0xFFFFFFFF
        prefix, what = CALL_TARGETS[target]
        name, note = f"{prefix}_call_{rva:x}", f"call 0x{target:X}, {what}; the original NOPs it"
    out += [f"[symbol.{name}]", *where(name, rva, len(before)), 'memory = "code"', f'note = "{note}"', ""]
for name, (rva, size, signature, note) in ACHIEVEMENT_HOOKS.items():
    out += [f"[symbol.{name}]", *where(name, rva, size), 'memory = "code"', f'signature = "{signature}"',
            f'note = "{note}"', ""]
for rva, (name, size, value, at_byte, note) in ACHIEVEMENT_SITES.items():
    out += [f"[symbol.{name}]", *where(name, rva, size), 'memory = "code"',
            value_line(name, value, {"at": at_byte, "size": 1}), f'note = "{note}"', ""]
sys.stdout.write("\n".join(out))

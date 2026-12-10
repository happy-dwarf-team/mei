"""Writes Mei's five fonts (fonts/README.md) into a folder: for each size a .fnt with the line
height and base and no glyphs, and a 4x4 DXT5 page with nothing on it. Mei makes the page full
size when the game creates it and draws every glyph from the system's fonts (src/glyph_pages.cpp).

    python -I tools/mei-seed-fonts.py dist/fonts
"""
import struct
import sys
from pathlib import Path

# name: pixel size (the em and the line height), as the atlases of Mei 0.9 had them.
FONTS = {"ui-14": 14, "ui-16": 16, "ui-18": 18, "ui-24": 24, "map": 48}


def fnt(size: int) -> str:
    base = round(size * 0.8)
    return (
        f'info face="Mei" size={size} bold=0 italic=0 charset="" stretchH=100 smooth=1 aa=1 '
        "padding=0,0,0,0 spacing=1,1\n"
        f"common lineHeight={size} base={base} scaleW=4 scaleH=4 pages=1\n"
    )


def dds(black: bool) -> bytes:
    header = [0] * 32
    header[0] = 0x20534444  # "DDS "
    header[1] = 124
    header[2] = 0x81007  # caps, height, width, pixel format, linear size
    header[3] = 4  # height
    header[4] = 4  # width
    header[5] = 16  # one 4x4 block
    header[7] = 1  # one level
    header[19] = 32
    header[20] = 0x4  # four CC
    header[21] = 0x35545844  # "DXT5"
    header[27] = 0x1000  # texture
    # Alpha 0 everywhere; the colour is the ink the page's glyphs take: white for the interface,
    # black for the map, whose shader colours the names.
    colour = 0x0000 if black else 0xFFFF
    block = bytes(8) + struct.pack("<HHI", colour, colour, 0)
    return struct.pack("<32I", *header) + block


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    for name, size in FONTS.items():
        (out / f"{name}.fnt").write_text(fnt(size), encoding="ascii", newline="\n")
        (out / f"{name}.dds").write_bytes(dds(name == "map"))
    return 0


if __name__ == "__main__":
    sys.exit(main())

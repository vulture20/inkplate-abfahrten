#!/usr/bin/env python3
"""Rastert Inter in die Größen des Layouts und schreibt src/fonts_data.cpp und .h.

Jedes Pixel hat 2 Bit (0 = leer, 3 = voll). Aufruf: python3 tools/make_fonts.py
Benötigt Pillow.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
TEXT = (
    [c for c in range(0x20, 0x7F)]
    + [c for c in range(0xA0, 0x180)]
    + [0x218, 0x219, 0x21A, 0x21B, 0x1E9E, 0x2013, 0x2014, 0x2018, 0x2019,
       0x201C, 0x201D, 0x201E, 0x2026, 0x2212]
)
DIGITS = [ord(c) for c in "0123456789:-\u2212\u2013 °CF"]
FONTS = [
    ("kText15", "Medium", 15, TEXT),
    ("kText18", "Medium", 18, TEXT),
    ("kText21", "Medium", 21, TEXT),
    ("kBold15", "SemiBold", 15, TEXT),
    ("kBold20", "SemiBold", 20, TEXT),
    ("kBold25", "SemiBold", 25, TEXT),
    ("kBold29", "SemiBold", 29, TEXT),
    ("kBold62", "SemiBold", 62, DIGITS),
    ("kBold134", "SemiBold", 134, DIGITS),
]


def main():
    out = ["// Erzeugt von tools/make_fonts.py. Nicht von Hand ändern.",
           "// Schrift: Inter, SIL Open Font License 1.1 (fonts/OFL.txt).",
           '#include "fonts_data.h"', ""]
    header = out[:2] + ["#pragma once", '#include "font.h"', ""]
    total = 0
    for name, weight, size, chars in FONTS:
        font = ImageFont.truetype(str(ROOT / f"fonts/Inter-{weight}.otf"), size,
                                  layout_engine=ImageFont.Layout.BASIC)
        # Gleich breite Ziffern, damit Zeiten beim Wechsel nicht springen
        digit = max(font.getlength(c) for c in "0123456789")
        data, glyphs = bytearray(), []
        for code in sorted(set(chars)):
            ch = chr(code)
            adv = font.getlength(ch)
            left, top, right, bottom = font.getbbox(ch, anchor="ls")
            w, h = max(0, right - left), max(0, bottom - top)
            shift = 0
            if ch.isdigit() and code < 0x80:
                shift = round((digit - adv) / 2)
                adv = digit
            offset = len(data)
            if w and h:
                im = Image.new("L", (w, h), 0)
                ImageDraw.Draw(im).text((-left, -top), ch, font=font, fill=255, anchor="ls")
                bits = [min(3, (v * 3 + 127) // 255) for v in im.tobytes()]
                for i in range(0, len(bits), 4):
                    b = bits[i:i + 4] + [0] * 3
                    data.append(b[0] << 6 | b[1] << 4 | b[2] << 2 | b[3])
            glyphs.append((code, offset, w, h, left + shift, top, round(adv * 16)))
        ascent, descent = font.getmetrics()
        out.append(f"static const uint8_t {name}Data[] = {{")
        for i in range(0, len(data), 24):
            out.append(",".join(map(str, data[i:i + 24])) + ",")
        out.append("};")
        out.append(f"static const Glyph {name}Glyphs[] = {{")
        out += ["{%d,%d,%d,%d,%d,%d,%d}," % g for g in glyphs]
        out.append("};")
        out.append(f"const Font {name} = {{{name}Data, {name}Glyphs, "
                   f"{len(glyphs)}, {ascent}, {descent}}};\n")
        header.append(f"extern const Font {name};")
        total += len(data) + 12 * len(glyphs)
    (ROOT / "src/fonts_data.cpp").write_text("\n".join(out), encoding="utf-8")
    (ROOT / "src/fonts_data.h").write_text("\n".join(header) + "\n", encoding="utf-8")
    print(f"{total / 1024:.0f} KiB Schriftdaten")


if __name__ == "__main__":
    main()

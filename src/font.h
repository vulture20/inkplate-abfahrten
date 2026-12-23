#pragma once
#include <stdint.h>

struct Glyph {
    uint16_t code;
    uint32_t offset;
    uint8_t w, h;
    int8_t x;
    int16_t y;
    uint16_t advance;  // in 1/16 Pixel
};

struct Font {
    const uint8_t *data;
    const Glyph *glyphs;
    uint16_t count;
    int16_t ascent, descent;
};

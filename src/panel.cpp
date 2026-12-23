#include "panel.h"

#include <Inkplate.h>

static Inkplate ink(INKPLATE_3BIT);

void Panel::begin() {
    ink.begin();
    // Sonst schaltet die Bibliothek nach 10 partiellen Updates von selbst auf
    // ein reines Schwarzweißbild um und löscht die Graustufen.
    ink.setFullUpdateThreshold(0);
}

void Panel::pixel(int x, int y, uint8_t gray) {
    // 3 Bit: 0 = schwarz bis 7 = weiß. 1 Bit: 1 = schwarz, 0 = weiß.
    ink.drawPixel(x, y, ink.getDisplayMode() == INKPLATE_3BIT ? gray : gray < 4);
}

void Panel::drawMoving(const Draw &moving) {
    crisp = true;
    if (moving) moving(*this);
    crisp = false;
}

void Panel::full(const Draw &fixed, const Draw &moving) {
    ink.selectDisplayMode(INKPLATE_3BIT);
    ink.clearDisplay();
    if (fixed) fixed(*this);
    drawMoving(moving);
    ink.display();

    // Was jetzt vom beweglichen Teil zu sehen ist, als Vergleichsbild merken
    ink.selectDisplayMode(INKPLATE_1BIT);
    ink.clearDisplay();
    drawMoving(moving);
    memcpy(ink.DMemoryNew, ink._partial, kWidth * kHeight / 8);
}

void Panel::partial(const Draw &moving) {
    ink.selectDisplayMode(INKPLATE_1BIT);
    ink.clearDisplay();
    drawMoving(moving);
    ink.partialUpdate(true);
}

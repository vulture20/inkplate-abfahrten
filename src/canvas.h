#pragma once
#include <stdint.h>

#include <string>

#include "font.h"

// Graustufen des Displays: 0 = schwarz, 7 = weiß.
constexpr uint8_t kBlack = 0, kDark = 2, kMid = 4, kLight = 6, kWhite = 7;

enum class Align { Left, Center, Right };

// Zeichenfläche ohne Bezug zur Hardware. Das Gerät und das Vorschauprogramm
// auf dem PC (test/preview.cpp) liefern jeweils nur pixel().
class Canvas {
  public:
    static constexpr int kWidth = 1200, kHeight = 825;
    virtual ~Canvas() = default;
    virtual void pixel(int x, int y, uint8_t gray) = 0;

    // true: Text ohne Zwischentöne, nötig für partielle Updates
    bool crisp = false;

    void fill(int x, int y, int w, int h, uint8_t gray);
    void frame(int x, int y, int w, int h, int border, uint8_t gray);
    void roundFill(int x, int y, int w, int h, int r, uint8_t gray);
    void circle(int cx, int cy, int r, uint8_t gray);

    static int textWidth(const Font &f, const std::string &s);
    // y ist die Grundlinie. maxWidth > 0 kürzt mit „…“.
    void text(const Font &f, int x, int y, const std::string &s, uint8_t gray = kBlack,
              uint8_t background = kWhite, Align align = Align::Left, int maxWidth = 0);
};

#include "canvas.h"

namespace {

// Nächstes Zeichen aus UTF-8; ungültige Bytes ergeben '?'.
uint32_t nextCode(const std::string &s, size_t &i) {
    const uint8_t c = s[i++];
    if (c < 0x80) return c;
    int extra = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : 0;
    if (!extra) return '?';
    uint32_t code = c & (0x3F >> extra);
    while (extra--) {
        if (i >= s.size() || (uint8_t(s[i]) & 0xC0) != 0x80) return '?';
        code = code << 6 | (uint8_t(s[i++]) & 0x3F);
    }
    return code;
}

const Glyph *lookup(const Font &f, uint32_t code) {
    int lo = 0, hi = f.count - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (f.glyphs[mid].code == code) return &f.glyphs[mid];
        if (f.glyphs[mid].code < code) lo = mid + 1;
        else hi = mid - 1;
    }
    return nullptr;
}

const Glyph *glyph(const Font &f, uint32_t code) {
    const Glyph *g = lookup(f, code);
    return g ? g : lookup(f, '?');
}

}  // namespace

void Canvas::fill(int x, int y, int w, int h, uint8_t gray) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) pixel(i, j, gray);
}

void Canvas::frame(int x, int y, int w, int h, int b, uint8_t gray) {
    fill(x, y, w, b, gray);
    fill(x, y + h - b, w, b, gray);
    fill(x, y + b, b, h - 2 * b, gray);
    fill(x + w - b, y + b, b, h - 2 * b, gray);
}

void Canvas::roundFill(int x, int y, int w, int h, int r, uint8_t gray) {
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            // Abstand zum Mittelpunkt der Ecke in halben Pixeln
            const int dx = i < r ? 2 * (r - i) - 1 : i >= w - r ? 2 * (i - w + r) + 1 : 0;
            const int dy = j < r ? 2 * (r - j) - 1 : j >= h - r ? 2 * (j - h + r) + 1 : 0;
            if (dx && dy && dx * dx + dy * dy > 4 * r * r) continue;
            pixel(x + i, y + j, gray);
        }
}

void Canvas::circle(int cx, int cy, int r, uint8_t gray) {
    roundFill(cx - r, cy - r, 2 * r, 2 * r, r, gray);
}

int Canvas::textWidth(const Font &f, const std::string &s) {
    int w = 0;
    for (size_t i = 0; i < s.size();)
        if (const Glyph *g = glyph(f, nextCode(s, i))) w += g->advance;
    return (w + 8) / 16;
}

void Canvas::text(const Font &f, int x, int y, const std::string &str, uint8_t gray,
                  uint8_t background, Align align, int maxWidth) {
    std::string s = str;
    if (maxWidth > 0 && textWidth(f, s) > maxWidth) {
        const std::string dots = "\u2026";
        while (!s.empty() && textWidth(f, s + dots) > maxWidth) {
            while (!s.empty() && (uint8_t(s.back()) & 0xC0) == 0x80) s.pop_back();
            if (!s.empty()) s.pop_back();
            while (!s.empty() && s.back() == ' ') s.pop_back();
        }
        s += dots;
    }
    if (align == Align::Right) x -= textWidth(f, s);
    if (align == Align::Center) x -= textWidth(f, s) / 2;

    int pen = x * 16;
    for (size_t i = 0; i < s.size();) {
        const Glyph *g = glyph(f, nextCode(s, i));
        if (!g) continue;
        const int px = (pen + 8) / 16 + g->x, py = y + g->y;
        for (int n = 0; n < g->w * g->h; n++) {
            const int a = f.data[g->offset + n / 4] >> (6 - 2 * (n % 4)) & 3;
            if (!a) continue;
            uint8_t c = gray;
            if (crisp) {
                if (a < 2) continue;
            } else {
                c = (gray * a + background * (3 - a) + 1) / 3;
            }
            pixel(px + n % g->w, py + n / g->w, c);
        }
        pen += g->advance;
    }
}

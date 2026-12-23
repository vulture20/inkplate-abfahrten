#include "icons.h"

#include <math.h>

namespace {

// Alle Maße beziehen sich auf ein Raster von 96 × 96.
constexpr float kOutline = 3;
constexpr int kNone = -1;

bool disc(float u, float v, float x, float y, float r) {
    return r > 0 && (u - x) * (u - x) + (v - y) * (v - y) <= r * r;
}

bool stroke(float u, float v, float x1, float y1, float x2, float y2, float w) {
    const float dx = x2 - x1, dy = y2 - y1;
    float t = ((u - x1) * dx + (v - y1) * dy) / (dx * dx + dy * dy);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return disc(u, v, x1 + t * dx, y1 + t * dy, w / 2);
}

int sun(float u, float v, float x, float y, float r) {
    if (disc(u, v, x, y, r - kOutline)) return 4;
    if (disc(u, v, x, y, r)) return kBlack;
    if (!disc(u, v, x, y, r * 1.95f)) return kNone;
    for (int i = 0; i < 8; i++) {
        const float a = i * float(M_PI) / 4, c = cosf(a) * r, s = sinf(a) * r;
        if (stroke(u, v, x + c * 1.35f, y + s * 1.35f, x + c * 1.75f, y + s * 1.75f, r * 0.24f))
            return kBlack;
    }
    return kNone;
}

int moon(float u, float v, float x, float y, float r) {
    const float cx = x + r * 0.45f, cy = y - r * 0.3f, cr = r * 0.85f;
    if (!disc(u, v, x, y, r) || disc(u, v, cx, cy, cr)) return kNone;
    return disc(u, v, x, y, r - kOutline) && !disc(u, v, cx, cy, cr + kOutline) ? 4 : kBlack;
}

bool cloudShape(float u, float v, float x, float y, float s, float inset) {
    return disc(u, v, x + 0.30f * s, y + 0.55f * s, 0.20f * s - inset) ||
           disc(u, v, x + 0.52f * s, y + 0.42f * s, 0.27f * s - inset) ||
           disc(u, v, x + 0.74f * s, y + 0.56f * s, 0.19f * s - inset) ||
           (u >= x + 0.30f * s && u <= x + 0.74f * s && v >= y + 0.5f * s &&
            v <= y + 0.75f * s - inset);
}

int cloud(float u, float v, float x, float y, float s, int gray) {
    if (!cloudShape(u, v, x, y, s, 0)) return kNone;
    return cloudShape(u, v, x, y, s, kOutline) ? gray : kBlack;
}

bool bolt(float u, float v) {
    static const float p[][2] = {{50, 58}, {34, 78}, {46, 78}, {39, 94}, {62, 71}, {50, 71}, {58, 58}};
    bool in = false;
    for (int i = 0, j = 6; i < 7; j = i++)
        if ((p[i][1] > v) != (p[j][1] > v) &&
            u < (p[j][0] - p[i][0]) * (v - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0])
            in = !in;
    return in;
}

// Farbe an einer Stelle; vordere Formen zuerst.
int shade(int code, bool night, float u, float v) {
    int g;
    if (code == 0 || code == 1) return night ? moon(u, v, 46, 48, 27) : sun(u, v, 48, 48, 21);
    if (code == 2) {
        if ((g = cloud(u, v, 8, 19, 86, kLight)) != kNone) return g;
        return night ? moon(u, v, 36, 33, 19) : sun(u, v, 36, 33, 15);
    }
    if (code == 45 || code == 48) {
        for (int i = 0; i < 3; i++)
            if (stroke(u, v, 14, 72 + i * 9, i == 1 ? 68 : 82, 72 + i * 9, 4)) return kBlack;
        return cloud(u, v, 5, 0, 86, kLight);
    }
    const bool snow = (code >= 71 && code <= 77) || code == 85 || code == 86;
    const bool thunder = code >= 95 && code <= 99;
    const bool rain = (code >= 51 && code <= 67) || (code >= 80 && code <= 82);
    if (thunder && bolt(u, v)) return kBlack;
    for (int i = 0; i < 3; i++) {
        const float x = 31 + i * 17;
        if (snow && disc(u, v, x, i == 1 ? 87 : 77, 5)) return kBlack;
        if (rain && stroke(u, v, x, 72, x - 6, 88, 6)) return kBlack;
    }
    if (snow || rain || thunder) return cloud(u, v, 5, 0, 86, thunder ? 4 : kLight);
    if ((g = cloud(u, v, 2, 15, 86, kLight)) != kNone) return g;
    return cloud(u, v, 22, 2, 72, 4);
}

}  // namespace

void drawWeatherIcon(Canvas &c, int code, bool night, int x, int y, int size) {
    const float step = 96.0f / size;
    for (int j = 0; j < size; j++)
        for (int i = 0; i < size; i++) {
            int sum = 0, hits = 0;
            for (int k = 0; k < 9; k++) {
                const int g = shade(code, night, (i + (k % 3 * 2 + 1) / 6.0f) * step,
                                    (j + (k / 3 * 2 + 1) / 6.0f) * step);
                sum += g == kNone ? kWhite : g;
                hits += g != kNone;
            }
            if (hits) c.pixel(x + i, y + j, (sum + 4) / 9);
        }
}

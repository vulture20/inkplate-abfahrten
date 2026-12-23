#pragma once
#include <vector>

#include "canvas.h"
#include "data.h"

struct DashboardView {
    Settings settings;
    std::vector<StopBoard> boards;  // je Haltestelle in settings.stops
    Weather weather;
    std::string ip;
    time_t now = 0;
};

// Fester Teil in Graustufen: Wetter, Überschriften, Linien, Fußzeile
void drawDashboardFixed(Canvas &c, const DashboardView &v);
// Beweglicher Teil in Schwarzweiß: Uhr und Abfahrten. Überlappt nie mit dem
// festen Teil, siehe Panel.
void drawDashboardMoving(Canvas &c, const DashboardView &v);

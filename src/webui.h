#pragma once
#include <functional>

#include "dashboard.h"
#include "net.h"
#include "settings.h"

struct WebActions {
    std::function<void()> settingsChanged, displayTest, refreshData, redraw;
    std::function<void(bool)> pause;  // Abfragen während eines Updates anhalten
    std::function<DashboardView()> view;
};

// Webseite und JSON-Schnittstelle des Geräts
void webBegin(Net &net, Settings &settings, const WebActions &actions);
void webLoop();

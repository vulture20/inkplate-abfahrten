#pragma once
#include <functional>

#include "net.h"
#include "settings.h"

// Webseite und JSON-Schnittstelle des Geräts
void webBegin(Net &net, Settings &settings, std::function<void()> onSettings,
              std::function<void()> onTest);
void webLoop();

#pragma once
#include <string>

#include "canvas.h"
#include "settings.h"

// Einrichtung: Zugangsdaten des eigenen WLANs. `error` darf leer sein.
void drawSetup(Canvas &c, const std::string &ssid, const std::string &password,
               const std::string &error);
void drawConnecting(Canvas &c, const std::string &ssid);
void drawStatus(Canvas &c, const Settings &s, const std::string &ip);

// Displaytest: feste Graustufen und ein Bereich, der partiell wechselt
void drawTestStatic(Canvas &c);
void drawTestDynamic(Canvas &c, int step, int steps);

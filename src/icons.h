#pragma once
#include "canvas.h"

// Wettersymbol nach WMO-Code in ein Quadrat der Kantenlänge `size` zeichnen.
// Die Formen folgen dem Wetter-Plugin von G19Screen.
void drawWeatherIcon(Canvas &c, int code, bool night, int x, int y, int size);

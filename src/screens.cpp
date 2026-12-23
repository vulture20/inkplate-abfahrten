#include "screens.h"

#include <stdio.h>

#include "fonts_data.h"

static void heading(Canvas &c, int x, int y, const std::string &s) {
    c.text(kBold25, x, y, s);
    c.roundFill(x, y + 10, 52, 5, 2, kBlack);
}

static void footer(Canvas &c, const std::string &left) {
    c.text(kText15, 24, 812, left, kDark);
    c.text(kText15, 1176, 812, "Daten: transitous.org · open-meteo.com", kDark, kWhite,
           Align::Right);
}

void drawSetup(Canvas &c, const std::string &ssid, const std::string &password,
               const std::string &error) {
    heading(c, 100, 130, "WLAN einrichten");
    int y = 215;
    if (!error.empty()) {
        c.roundFill(100, y - 32, 1000, 48, 8, kBlack);
        c.text(kText21, 120, y, error, kWhite, kBlack, Align::Left, 960);
        y += 75;
    }
    const auto step = [&](const char *n, const char *label, const std::string &value) {
        c.circle(122, y - 8, 22, kBlack);
        c.text(kBold20, 122, y, n, kWhite, kBlack, Align::Center);
        c.text(kText21, 165, y, label);
        c.text(kBold29, 165, y + 46, value);
        y += 125;
    };
    step("1", "Verbinde dein Handy oder deinen Computer mit diesem WLAN:", ssid);
    step("2", "Passwort:", password);
    step("3", "Öffne diese Adresse, falls die Seite nicht von selbst erscheint:",
         "http://192.168.4.1");
}

void drawConnecting(Canvas &c, const std::string &ssid) {
    heading(c, 100, 130, "Einen Moment");
    c.text(kText21, 100, 215, "Verbinde mit dem WLAN „" + ssid + "“ …", kBlack, kWhite,
           Align::Left, 1000);
}

void drawStatus(Canvas &c, const Settings &s, const std::string &ip) {
    heading(c, 100, 130, "Verbunden");
    c.text(kText21, 100, 215, "Einstellungen im Browser öffnen:");
    c.text(kBold29, 100, 261, "http://" + s.host + ".local");
    c.text(kText21, 100, 300, "oder http://" + ip);

    heading(c, 100, 390, "Haltestellen");
    int y = 450;
    if (s.stops.empty()) c.text(kText21, 100, y, "Noch keine ausgewählt", kDark);
    for (const Stop &stop : s.stops) {
        c.text(kText21, 100, y, stop.name, kBlack, kWhite, Align::Left, 460);
        y += 38;
    }
    heading(c, 640, 390, "Wetter");
    c.text(kText21, 640, 450, s.weather.valid() ? s.weather.name : "Noch kein Ort ausgewählt",
           s.weather.valid() ? kBlack : kDark, kWhite, Align::Left, 460);
    footer(c, ip + " · " + s.host + ".local");
}

void drawTestStatic(Canvas &c) {
    heading(c, 60, 70, "Displaytest");
    c.text(kText21, 60, 125,
           "Die grauen Felder und Kreise sollen sich nicht verändern, während unten gezählt wird.");
    for (int g = 0; g < 8; g++) {
        const int x = 60 + g * 135;
        c.fill(x, 170, 135, 150, g);
        c.text(kBold25, x + 67, 255, std::to_string(g), g < 4 ? kWhite : kBlack, g, Align::Center);
        c.circle(x + 67, 400, 50, kBlack);
        c.circle(x + 67, 400, 46, g);
    }
    c.frame(60, 170, 1080, 150, 2, kBlack);
    c.fill(60, 490, 1080, 2, 5);
}

void drawTestDynamic(Canvas &c, int step, int steps) {
    char digits[8];
    snprintf(digits, sizeof digits, "%02d:%02d", step, steps);
    c.text(kBold134, 60, 660, digits);
    c.frame(60, 700, 1080, 16, 2, kBlack);
    c.fill(60, 700, 1080 * step / steps, 16, kBlack);
    c.text(kText21, 640, 600, "Partielles Update " + std::to_string(step) + " von " +
                                  std::to_string(steps));
    c.text(kText18, 640, 635, "Kleine Schrift: Gleis 12 · +2 min · Köpenick");
}

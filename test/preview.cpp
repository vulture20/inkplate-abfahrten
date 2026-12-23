// Zeichnet die Bildschirme des Geräts auf dem PC als PGM-Bilder und prüft, dass
// fester und beweglicher Teil sich nicht überlappen.
// Aufruf: preview <Zielordner> <Ordner mit abfahrten.json, wetter.json>
#include <stdio.h>
#include <stdlib.h>

#include <fstream>
#include <iterator>
#include <vector>

#include "../src/dashboard.h"
#include "../src/screens.h"

class Image : public Canvas {
  public:
    std::vector<uint8_t> px = std::vector<uint8_t>(kWidth * kHeight, 7);
    std::vector<uint8_t> owner = std::vector<uint8_t>(kWidth * kHeight, 0);
    int outside = 0, overlap = 0, layer = 1;
    void pixel(int x, int y, uint8_t gray) override {
        if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) { outside++; return; }
        const int i = y * kWidth + x;
        overlap += owner[i] && owner[i] != layer;
        owner[i] = layer;
        px[i] = gray;
    }
    void moving() { layer = 2; crisp = true; }
    void save(const std::string &path) {
        std::ofstream f(path, std::ios::binary);
        f << "P5 " << kWidth << " " << kHeight << " 255\n";
        for (uint8_t v : px) f.put(char(v * 255 / 7));
        if (outside || overlap) {
            fprintf(stderr, "%s: %d Pixel außerhalb, %d überlappend\n", path.c_str(), outside, overlap);
            exit(1);
        }
    }
};

static JsonDocument load(const std::string &path, const JsonDocument &filter) {
    std::ifstream f(path);
    const std::string s((std::istreambuf_iterator<char>(f)), {});
    JsonDocument doc;
    if (deserializeJson(doc, s, DeserializationOption::Filter(filter))) {
        fprintf(stderr, "%s nicht lesbar\n", path.c_str());
        exit(1);
    }
    return doc;
}

static void dashboard(const DashboardView &v, const std::string &path) {
    Image i;
    drawDashboardFixed(i, v);
    i.moving();
    drawDashboardMoving(i, v);
    i.save(path);
}

int main(int argc, char **argv) {
    if (argc < 3) return 2;
    const std::string dir = argv[1], data = argv[2];
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();

    { Image i; drawSetup(i, "Inkplate-A1B2", "k7mwp3xz9q", "Keine Verbindung mit „Heimnetz“. Es wird weiter versucht."); i.save(dir + "/einrichtung.pgm"); }
    { Image i; drawTestStatic(i); i.moving(); drawTestDynamic(i, 7, 20); i.save(dir + "/displaytest.pgm"); }

    DashboardView v;
    v.ip = "192.168.178.42";
    v.settings.weather = {"Berlin", 52.5, 13.4};
    if (!parseWeather(load(data + "/wetter.json", weatherFilter()), v.weather)) return 1;
    StopBoard b;
    b.departures = parseDepartures(load(data + "/abfahrten.json", departuresFilter()));
    if (b.departures.size() < 7) return 1;
    v.now = b.departures[0].planned - 60;
    b.updated = v.weather.updated = v.now;
    v.settings.stops = {{"1", "Berlin Hbf", 0}, {"2", "S+U Hauptbahnhof/Washingtonplatz (Berlin)", 6}, {"3", "Köln Messe/Deutz", 0}};
    v.boards = {b, b, b};
    // Sonderfälle: Ausfall, Verspätung, Gleiswechsel, veralteter Stand
    Departure &x = v.boards[2].departures[1];
    x.cancelled = true;
    Departure &y = v.boards[2].departures[2];
    y.delay = 12, y.track = "8", y.plannedTrack = "7", y.line = "ICE 1005", y.mode = Mode::LongDistance;
    v.boards[2].departures[3].when += 3600;
    v.boards[2].updated -= 900;
    dashboard(v, dir + "/tafel3.pgm");
    v.settings.stops.pop_back();
    v.boards.pop_back();
    dashboard(v, dir + "/tafel2.pgm");
    v.settings.stops.pop_back();
    v.boards.pop_back();
    dashboard(v, dir + "/tafel1.pgm");
    v.boards[0] = StopBoard();
    v.boards[0].error = "Dienst nicht erreichbar";
    v.weather = Weather();
    dashboard(v, dir + "/fehler.pgm");
}

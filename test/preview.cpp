// Zeichnet die Bildschirme des Geräts auf dem PC als PGM-Bilder.
// Aufruf: preview <Zielordner>
#include <stdio.h>
#include <stdlib.h>

#include <fstream>
#include <vector>

#include "../src/screens.h"

class Image : public Canvas {
  public:
    std::vector<uint8_t> px = std::vector<uint8_t>(kWidth * kHeight, 255);
    int outside = 0;
    void pixel(int x, int y, uint8_t gray) override {
        if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) { outside++; return; }
        px[y * kWidth + x] = gray * 255 / 7;
    }
    void save(const std::string &path) {
        std::ofstream f(path, std::ios::binary);
        f << "P5 " << kWidth << " " << kHeight << " 255\n";
        f.write(reinterpret_cast<char *>(px.data()), px.size());
        if (outside) { fprintf(stderr, "%s: %d Pixel außerhalb\n", path.c_str(), outside); exit(1); }
    }
};

int main(int argc, char **argv) {
    const std::string dir = argc > 1 ? argv[1] : ".";
    Settings s;
    s.stops = {{"1", "Berlin Hauptbahnhof", 5}, {"2", "S+U Alexanderplatz", 0}, {"3", "Köln Messe/Deutz", 0}};
    s.weather = {"Berlin", 52.5, 13.4};
    { Image i; drawSetup(i, "Inkplate-A1B2", "k7mwp3xz9q", "Keine Verbindung mit „Heimnetz“. Es wird weiter versucht."); i.save(dir + "/einrichtung.pgm"); }
    { Image i; drawStatus(i, s, "192.168.178.42"); i.save(dir + "/status.pgm"); }
    { Image i; drawTestStatic(i); i.crisp = true; drawTestDynamic(i, 7, 20); i.save(dir + "/displaytest.pgm"); }
}

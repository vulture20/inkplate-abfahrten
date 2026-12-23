#pragma once
#include <stdint.h>

#include <string>
#include <vector>

struct Stop {
    std::string id;    // Kennung bei Transitous
    std::string name;  // Anzeigename
    int walk = 0;      // Fußweg in Minuten
};

struct WeatherPlace {
    std::string name;
    double lat = 0, lon = 0;
    bool valid() const { return !name.empty(); }
};

struct Settings {
    static constexpr size_t kMaxStops = 3;

    std::string host = "inkplate";
    std::vector<Stop> stops;
    WeatherPlace weather;
    int departureSeconds = 60;  // Abfahrten abrufen
    int weatherMinutes = 15;    // Wetter abrufen
    int fullMinutes = 20;       // kompletter Bildaufbau in Graustufen
};

std::string toJson(const Settings &s);
// Liest und prüft JSON. Liefert eine Fehlermeldung, leer bei Erfolg; `out`
// bleibt bei einem Fehler unverändert.
std::string fromJson(const std::string &json, Settings &out);

std::string urlEncode(const std::string &s);

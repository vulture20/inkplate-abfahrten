#pragma once
#include <ArduinoJson.h>
#include <time.h>

#include <string>
#include <vector>

#include "settings.h"

enum class Mode { Suburban, Subway, Regional, LongDistance, Tram, Bus, Other };

struct Departure {
    std::string line, headsign, track, plannedTrack;
    Mode mode = Mode::Other;
    time_t when = 0, planned = 0;
    int delay = 0;  // Minuten, nur bei Echtzeitdaten
    bool cancelled = false;
};

struct StopBoard {
    std::vector<Departure> departures;
    time_t updated = 0;  // letzter erfolgreicher Abruf
    std::string error;   // Fehler des letzten Abrufs, sonst leer
};

struct Weather {
    struct Slot {
        time_t time = 0;
        int code = 0;
        bool night = false;
        double temp = 0, tempMin = 0;
        int rain = -1;  // Prozent, -1 = unbekannt
    };
    time_t updated = 0;
    std::string error;
    int code = 0, humidity = 0;
    bool night = false;
    double temp = 0, feels = 0, wind = 0;
    std::vector<Slot> hours, days;
};

// "2026-12-23T10:46:00Z" -> Unixzeit, 0 bei Fehlern
time_t parseTime(const char *iso);
std::string formatUtc(time_t t);

std::string departuresUrl(const Stop &stop, time_t now);
JsonDocument departuresFilter();
std::vector<Departure> parseDepartures(JsonVariantConst doc);

std::string weatherUrl(const WeatherPlace &place);
JsonDocument weatherFilter();
bool parseWeather(JsonVariantConst doc, Weather &out);

// Kürzt Ziele wie „S Potsdam Hauptbahnhof“ auf „Potsdam Hbf“
std::string shortName(std::string s);
const char *describeWeather(int code);

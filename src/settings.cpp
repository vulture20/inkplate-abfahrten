#include "settings.h"

#include <ArduinoJson.h>

std::string toJson(const Settings &s) {
    JsonDocument doc;
    doc["host"] = s.host;
    JsonArray stops = doc["stops"].to<JsonArray>();
    for (const Stop &stop : s.stops) {
        JsonObject o = stops.add<JsonObject>();
        o["id"] = stop.id;
        o["name"] = stop.name;
        o["walk"] = stop.walk;
    }
    if (s.weather.valid()) {
        doc["weather"]["name"] = s.weather.name;
        doc["weather"]["lat"] = s.weather.lat;
        doc["weather"]["lon"] = s.weather.lon;
    }
    doc["departureSeconds"] = s.departureSeconds;
    doc["weatherMinutes"] = s.weatherMinutes;
    doc["fullMinutes"] = s.fullMinutes;
    std::string out;
    serializeJson(doc, out);
    return out;
}

static bool validHost(const std::string &h) {
    if (h.empty() || h.size() > 32 || h.front() == '-' || h.back() == '-') return false;
    for (char c : h)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
    return true;
}

static bool readRange(JsonVariantConst v, int lo, int hi, int &out) {
    if (v.isNull()) return true;
    if (!v.is<int>() || v.as<int>() < lo || v.as<int>() > hi) return false;
    out = v.as<int>();
    return true;
}

std::string fromJson(const std::string &json, Settings &out) {
    JsonDocument doc;
    if (deserializeJson(doc, json) || !doc.is<JsonObject>()) return "Ungültige Daten";
    Settings s;
    if (!doc["host"].isNull()) s.host = doc["host"] | "";
    if (!validHost(s.host))
        return "Der Gerätename darf nur Kleinbuchstaben, Ziffern und Bindestriche enthalten";

    for (JsonObjectConst o : doc["stops"].as<JsonArrayConst>()) {
        if (s.stops.size() == Settings::kMaxStops) return "Höchstens 3 Haltestellen";
        Stop stop;
        stop.id = o["id"] | "";
        stop.name = o["name"] | "";
        if (stop.id.empty() || stop.id.size() > 200 || stop.name.empty() || stop.name.size() > 100)
            return "Ungültige Haltestelle";
        if (!readRange(o["walk"], 0, 30, stop.walk)) return "Fußweg: 0 bis 30 Minuten";
        s.stops.push_back(stop);
    }

    JsonObjectConst w = doc["weather"];
    if (!w.isNull()) {
        s.weather.name = w["name"] | "";
        if (s.weather.name.empty() || s.weather.name.size() > 100 || !w["lat"].is<double>() ||
            !w["lon"].is<double>())
            return "Ungültiger Wetterort";
        s.weather.lat = w["lat"];
        s.weather.lon = w["lon"];
        if (s.weather.lat < -90 || s.weather.lat > 90 || s.weather.lon < -180 || s.weather.lon > 180)
            return "Ungültiger Wetterort";
    }

    if (!readRange(doc["departureSeconds"], 30, 600, s.departureSeconds))
        return "Abfahrten: alle 60 bis 600 Sekunden";
    // Version 0.1.0 erlaubte ab 30 s, die Anzeige wechselt aber nur jede Minute
    if (s.departureSeconds < 60) s.departureSeconds = 60;
    if (!readRange(doc["weatherMinutes"], 5, 120, s.weatherMinutes))
        return "Wetter: alle 5 bis 120 Minuten";
    if (!readRange(doc["fullMinutes"], 5, 120, s.fullMinutes))
        return "Kompletter Bildaufbau: alle 5 bis 120 Minuten";
    out = s;
    return "";
}

std::string urlEncode(const std::string &s) {
    static const char hex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            out += char(c);
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}

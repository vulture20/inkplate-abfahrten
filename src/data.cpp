#include "data.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

time_t parseTime(const char *iso) {
    int y, mo, d, h, mi, s;
    if (!iso || sscanf(iso, "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &s) != 6) return 0;
    // Tage seit 1970 im gregorianischen Kalender (timegm fehlt auf dem ESP32)
    y -= mo <= 2;
    const long era = y / 400, yoe = y - era * 400;
    const long doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const long days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
    return time_t(days) * 86400 + h * 3600 + mi * 60 + s;
}

std::string formatUtc(time_t t) {
    struct tm tm;
    gmtime_r(&t, &tm);
    char buf[24];
    strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buf;
}

static bool startsWith(const std::string &s, const char *p) { return s.rfind(p, 0) == 0; }

static bool cutEnd(std::string &s, const std::string &end) {
    if (s.size() <= end.size() || s.compare(s.size() - end.size(), end.size(), end)) return false;
    s.resize(s.size() - end.size());
    return true;
}

std::string shortName(std::string s) {
    for (const char *p : {"S+U ", "S ", "U "})
        if (startsWith(s, p)) {
            s.erase(0, std::string(p).size());
            break;
        }
    cutEnd(s, " (Berlin)");
    cutEnd(s, ", Bahnhof");
    cutEnd(s, " Bhf");
    if (cutEnd(s, "Hauptbahnhof")) s += "Hbf";
    return s;
}

static Mode parseMode(const std::string &m) {
    if (m == "SUBURBAN" || m == "METRO") return Mode::Suburban;
    if (m == "SUBWAY") return Mode::Subway;
    if (m == "HIGHSPEED_RAIL" || m == "LONG_DISTANCE" || m == "NIGHT_RAIL") return Mode::LongDistance;
    if (m == "REGIONAL_RAIL" || m == "REGIONAL_FAST_RAIL" || m == "RAIL") return Mode::Regional;
    if (m == "TRAM") return Mode::Tram;
    if (m == "BUS" || m == "COACH") return Mode::Bus;
    return Mode::Other;
}

// „RB10 (62062)“ -> „RB10“, „2 (U5)“ -> „2“
static std::string beforeParen(std::string s) {
    const size_t p = s.find(" (");
    if (p != std::string::npos && p > 0) s.resize(p);
    return s;
}

std::string departuresUrl(const Stop &stop, time_t now) {
    return "https://api.transitous.org/api/v6/stoptimes?n=20&stopId=" + urlEncode(stop.id) +
           "&time=" + urlEncode(formatUtc(now + stop.walk * 60));
}

JsonDocument departuresFilter() {
    JsonDocument f;
    JsonObject s = f["stopTimes"][0].to<JsonObject>();
    for (const char *k : {"mode", "realTime", "headsign", "routeShortName", "displayName",
                          "cancelled", "tripCancelled"})
        s[k] = true;
    for (const char *k : {"departure", "scheduledDeparture", "track", "scheduledTrack"})
        s["place"][k] = true;
    return f;
}

std::vector<Departure> parseDepartures(JsonVariantConst doc) {
    std::vector<Departure> out;
    for (JsonObjectConst s : doc["stopTimes"].as<JsonArrayConst>()) {
        Departure d;
        JsonObjectConst p = s["place"];
        d.planned = parseTime(p["scheduledDeparture"]);
        d.when = parseTime(p["departure"]);
        if (!d.when) d.when = d.planned;
        if (!d.planned) d.planned = d.when;
        if (!d.when) continue;
        if (s["realTime"] | false) d.delay = int((d.when - d.planned) / 60);
        d.line = s["displayName"] | "";
        if (d.line.empty()) d.line = s["routeShortName"] | "";
        d.line = beforeParen(d.line);
        if (d.line.empty()) d.line = "–";
        d.headsign = shortName(s["headsign"] | "");
        d.mode = parseMode(s["mode"] | "");
        d.plannedTrack = beforeParen(p["scheduledTrack"] | "");
        d.track = beforeParen(p["track"] | "");
        if (d.track.empty()) d.track = d.plannedTrack;
        d.cancelled = (s["cancelled"] | false) || (s["tripCancelled"] | false);
        // Dieselbe Fahrt kommt manchmal aus zwei Datenquellen
        bool known = false;
        for (Departure &o : out)
            if (o.line == d.line && o.planned == d.planned && o.headsign == d.headsign) {
                if (o.track.empty()) o.track = d.track, o.plannedTrack = d.plannedTrack;
                if (!o.delay) o.delay = d.delay, o.when = d.when;
                known = true;
            }
        if (!known) out.push_back(d);
    }
    return out;
}

std::string weatherUrl(const WeatherPlace &p) {
    char pos[64];
    snprintf(pos, sizeof pos, "latitude=%.4f&longitude=%.4f", p.lat, p.lon);
    return std::string("https://api.open-meteo.com/v1/forecast?") + pos +
           "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,"
           "wind_speed_10m,is_day"
           "&hourly=temperature_2m,weather_code,precipitation_probability,is_day"
           "&daily=weather_code,temperature_2m_max,temperature_2m_min"
           "&timezone=auto&forecast_days=4&timeformat=unixtime";
}

JsonDocument weatherFilter() {
    JsonDocument f;
    f["current"] = true;
    f["hourly"] = true;
    f["daily"] = true;
    return f;
}

bool parseWeather(JsonVariantConst doc, Weather &out) {
    JsonObjectConst c = doc["current"], h = doc["hourly"], d = doc["daily"];
    if (!c["temperature_2m"].is<double>()) return false;
    Weather w;
    w.temp = c["temperature_2m"];
    w.feels = c["apparent_temperature"];
    w.humidity = lround(c["relative_humidity_2m"].as<double>());
    w.wind = c["wind_speed_10m"];
    w.code = c["weather_code"];
    w.night = c["is_day"] == 0;
    const time_t now = c["time"].as<long>();
    size_t start = 0;
    while (start < h["time"].size() && h["time"][start].as<long>() <= now) start++;
    for (size_t i = start; i < h["time"].size() && w.hours.size() < 4; i += 2) {
        Weather::Slot s;
        s.time = h["time"][i].as<long>();
        s.code = h["weather_code"][i];
        s.night = h["is_day"][i] == 0;
        s.temp = h["temperature_2m"][i];
        if (!h["precipitation_probability"][i].isNull()) s.rain = h["precipitation_probability"][i];
        w.hours.push_back(s);
    }
    for (size_t i = 1; i < d["time"].size() && w.days.size() < 3; i++) {
        Weather::Slot s;
        s.time = d["time"][i].as<long>() + 12 * 3600;  // Mittag, damit der Wochentag sicher stimmt
        s.code = d["weather_code"][i];
        s.temp = d["temperature_2m_max"][i];
        s.tempMin = d["temperature_2m_min"][i];
        w.days.push_back(s);
    }
    out = w;
    return true;
}

const char *describeWeather(int code) {
    switch (code) {
        case 0: return "Klar";
        case 1: return "Überwiegend klar";
        case 2: return "Teils bewölkt";
        case 3: return "Bedeckt";
        case 45: case 48: return "Nebel";
        case 51: case 53: case 55: return "Nieselregen";
        case 56: case 57: return "Gefrierender Niesel";
        case 61: return "Leichter Regen";
        case 63: return "Regen";
        case 65: return "Starker Regen";
        case 66: case 67: return "Gefrierender Regen";
        case 71: return "Leichter Schneefall";
        case 73: return "Schneefall";
        case 75: return "Starker Schneefall";
        case 77: return "Schneegriesel";
        case 80: case 81: return "Regenschauer";
        case 82: return "Heftige Schauer";
        case 85: case 86: return "Schneeschauer";
        case 95: return "Gewitter";
        case 96: case 99: return "Gewitter mit Hagel";
        default: return "Unbekannt";
    }
}

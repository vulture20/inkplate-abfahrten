#include "fetcher.h"

#include <Arduino.h>

#include <mutex>

#include "https.h"

static std::mutex lock;  // schützt alles Folgende
static Settings settings;
static std::vector<StopBoard> boards;
static Weather weather;
static uint32_t version = 0;
static bool online = false, roundDone = false, force = false;

static constexpr time_t kValidTime = 1700000000;  // vorher ist die Uhr nicht gestellt
static constexpr uint32_t kRetryWeather = 60000;

void Fetcher::begin(const Settings &s) {
    configure(s);
    xTaskCreatePinnedToCore(task, "fetch", 16 * 1024, this, 1, nullptr, 0);
}

void Fetcher::configure(const Settings &s) {
    std::lock_guard<std::mutex> g(lock);
    settings = s;
    boards.assign(s.stops.size(), StopBoard());
    weather = Weather();
    roundDone = false;
    version++;
}

void Fetcher::refresh() {
    std::lock_guard<std::mutex> g(lock);
    force = true;
    roundDone = false;
}

void Fetcher::setOnline(bool on) {
    std::lock_guard<std::mutex> g(lock);
    online = on;
}

void Fetcher::read(DashboardView &v) {
    std::lock_guard<std::mutex> g(lock);
    v.settings = settings;
    v.boards = boards;
    v.weather = weather;
}

bool Fetcher::ready() {
    std::lock_guard<std::mutex> g(lock);
    return roundDone;
}

void Fetcher::task(void *self) { static_cast<Fetcher *>(self)->run(); }

void Fetcher::fetchStop(size_t i, uint32_t v) {
    Stop stop;
    {
        std::lock_guard<std::mutex> g(lock);
        if (v != version) return;
        stop = settings.stops[i];
    }
    JsonDocument doc;
    const std::string error = getJson(departuresUrl(stop, time(nullptr)), departuresFilter(), doc);
    std::vector<Departure> list;
    if (error.empty()) list = parseDepartures(doc);
    std::lock_guard<std::mutex> g(lock);
    if (v != version) return;  // Einstellungen haben sich inzwischen geändert
    boards[i].error = error;
    if (!error.empty()) return;  // alte Abfahrten stehen lassen
    boards[i].departures = std::move(list);
    boards[i].updated = time(nullptr);
}

void Fetcher::fetchWeather(uint32_t v) {
    WeatherPlace place;
    {
        std::lock_guard<std::mutex> g(lock);
        if (v != version) return;
        place = settings.weather;
    }
    JsonDocument doc;
    std::string error = getJson(weatherUrl(place), weatherFilter(), doc);
    Weather w;
    if (error.empty() && !parseWeather(doc, w)) error = "Antwort unlesbar";
    std::lock_guard<std::mutex> g(lock);
    if (v != version) return;
    weather.error = error;
    if (!error.empty()) return;
    weather = w;
    weather.updated = time(nullptr);
}

void Fetcher::run() {
    uint32_t seen = 0, lastStops = 0, lastWeather = 0, closedStops = 0, closedWeather = 0;
    bool weatherOk = false;
    for (;;) {
        delay(250);
        const time_t now = time(nullptr);
        Settings s;
        uint32_t v;
        bool forced;
        {
            std::lock_guard<std::mutex> g(lock);
            if (!online || now < kValidTime) continue;
            forced = force;
            force = false;
            s = settings;
            v = version;
        }
        const bool fresh = forced || v != seen;
        seen = v;
        // Kurz vor dem Minutenwechsel laden, damit die Anzeige aktuell umspringt
        if (fresh || (now % 60 >= 45 && millis() - lastStops >= (s.departureSeconds - 30) * 1000UL)) {
            lastStops = millis();
            for (size_t i = 0; i < s.stops.size(); i++) fetchStop(i, v);
        }
        const uint32_t wait = weatherOk ? s.weatherMinutes * 60000UL : kRetryWeather;
        if (s.weather.valid() && (fresh || millis() - lastWeather >= wait)) {
            lastWeather = millis();
            fetchWeather(v);
            std::lock_guard<std::mutex> g(lock);
            weatherOk = weather.error.empty();
        }
        // Verbindung zwischen den Runden nicht offen halten
        if (lastStops != closedStops || lastWeather != closedWeather) {
            closedStops = lastStops;
            closedWeather = lastWeather;
            httpsClose();
        }
        std::lock_guard<std::mutex> g(lock);
        if (v == version && !force) roundDone = true;
    }
}

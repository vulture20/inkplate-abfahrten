// Prüft die Teile ohne Hardwarebezug auf dem PC.
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "../src/canvas.h"
#include "../src/data.h"
#include "../src/fonts_data.h"
#include "../src/settings.h"

int main() {
    Settings s;
    s.host = "flur-display";
    s.stops = {{"de-DELFI_de:11000:900003201", "Köln \"Dom\"/Hbf", 4}};
    s.weather = {"Köln", 50.9375, 6.9603};
    s.departureSeconds = 90;
    Settings r;
    assert(fromJson(toJson(s), r).empty());
    assert(r.host == s.host && r.stops.size() == 1 && r.stops[0].id == s.stops[0].id);
    assert(r.stops[0].name == s.stops[0].name && r.stops[0].walk == 4);
    assert(r.weather.name == "Köln" && fabs(r.weather.lon - 6.9603) < 1e-6 && r.departureSeconds == 90);

    // Leere Einstellungen ergeben Standardwerte
    Settings d;
    assert(fromJson("{}", d).empty() && d.host == "inkplate" && d.fullMinutes == 20);

    // Fehler lassen die alten Werte stehen
    for (const char *bad :
         {"", "[]", "{", R"({"host":"Mein Gerät"})", R"({"host":""})", R"({"host":5})",
          R"({"departureSeconds":5})", R"({"weatherMinutes":"x"})", R"({"stops":[{"id":"a"}]})",
          R"({"stops":[{"id":"a","name":"b","walk":31}]})",
          R"({"stops":[{"id":"a","name":"b"},{"id":"a","name":"b"},{"id":"a","name":"b"},{"id":"a","name":"b"}]})",
          R"({"weather":{"name":"X","lat":95,"lon":1}})", R"({"weather":{"name":"X"}})"}) {
        if (fromJson(bad, r).empty()) {
            printf("angenommen: %s\n", bad);
            return 1;
        }
        assert(r.host == "flur-display");
    }

    assert(urlEncode("Köln Hbf/1") == "K%C3%B6ln%20Hbf%2F1");
    assert(Canvas::textWidth(kBold134, "11:11") == Canvas::textWidth(kBold134, "20:48"));
    assert(Canvas::textWidth(kText21, "ö") > 0 && Canvas::textWidth(kText21, "\xff") > 0);
    // Abfahrten: Dopplung aus zwei Quellen, Verspätung, Gleiswechsel, Ausfall
    JsonDocument doc;
    assert(!deserializeJson(doc, R"json({"stopTimes":[
      {"place":{"departure":"2026-12-23T10:47:00Z","scheduledDeparture":"2026-12-23T10:47:00Z"},"mode":"REGIONAL_RAIL","realTime":false,"headsign":"Nauen, Bahnhof","displayName":"RB10 (62062)","routeShortName":"RB10"},
      {"place":{"departure":"2026-12-23T10:49:00Z","scheduledDeparture":"2026-12-23T10:47:00Z","track":"3","scheduledTrack":"2"},"mode":"REGIONAL_RAIL","realTime":true,"headsign":"Nauen","displayName":"RB10"},
      {"place":{"scheduledDeparture":"2026-12-23T10:50:00Z","track":"2 (U5)"},"mode":"SUBWAY","realTime":false,"headsign":"U Hönow (Berlin)","routeShortName":"U5","tripCancelled":true},
      {"place":{},"mode":"BUS","headsign":"ohne Zeit"}]})json", DeserializationOption::Filter(departuresFilter())));
    const auto deps = parseDepartures(doc);
    assert(deps.size() == 2);
    assert(deps[0].line == "RB10" && deps[0].headsign == "Nauen" && deps[0].delay == 2);
    assert(deps[0].track == "3" && deps[0].plannedTrack == "2" && !deps[0].cancelled);
    assert(deps[1].line == "U5" && deps[1].headsign == "Hönow" && deps[1].cancelled);
    assert(deps[1].track == "2" && deps[1].when == 1798023000);
    assert(formatUtc(parseTime("2028-02-29T23:59:58Z")) == "2028-02-29T23:59:58Z");
    assert(parseTime("quatsch") == 0 && parseTime(nullptr) == 0);
    assert(shortName("S Potsdam Hauptbahnhof") == "Potsdam Hbf");
    assert(shortName("Frankfurt (Oder)") == "Frankfurt (Oder)" && shortName("Ulm") == "Ulm");

    JsonDocument none;
    Weather w;
    assert(!parseWeather(none, w) && parseDepartures(none).empty());

    puts("Alle Tests bestanden");
}

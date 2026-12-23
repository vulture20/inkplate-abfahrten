#include "dashboard.h"

#include <math.h>
#include <stdio.h>

#include "fonts_data.h"
#include "icons.h"

namespace {

constexpr int kRows = 7, kRowHeight = 64, kTop = 268, kFirstRow = 328, kBottom = 788;
constexpr int kStale = 5 * 60;

std::string degreeText(double t) {
    const long r = lround(t);
    return (r < 0 ? "\u2212" : "") + std::to_string(labs(r)) + "°";
}

std::string clock(time_t t) {
    struct tm tm;
    localtime_r(&t, &tm);
    char buf[8];
    strftime(buf, sizeof buf, "%H:%M", &tm);
    return buf;
}

void heading(Canvas &c, int x, int y, const std::string &s, int maxWidth) {
    c.text(kBold25, x, y, s, kBlack, kWhite, Align::Left, maxWidth);
    c.roundFill(x, y + 11, 52, 5, 2, kBlack);
}

void drawWeather(Canvas &c, const DashboardView &v) {
    c.fill(440, 16, 2, 236, 5);
    const WeatherPlace &place = v.settings.weather;
    heading(c, 466, 41, place.valid() ? "Wetter · " + place.name : "Wetter", 270);
    const Weather &w = v.weather;
    if (!place.valid() || !w.updated) {
        c.text(kText18, 466, 100,
               !place.valid()      ? "Ort auf der Webseite wählen"
               : w.error.empty() ? "Wird geladen …"
                                   : w.error,
               kDark, kWhite, Align::Left, 700);
        return;
    }
    drawWeatherIcon(c, w.code, w.night, 466, 62, 108);
    c.text(kBold62, 588, 140, degreeText(w.temp) + "C");
    c.text(kText21, 466, 192, describeWeather(w.code), kBlack, kWhite, Align::Left, 270);
    c.text(kText18, 466, 217, "gefühlt " + degreeText(w.feels) + " · Wind " +
                                  std::to_string(lround(w.wind)) + " km/h", kDark);
    c.text(kText18, 466, 241, "Feuchte " + std::to_string(w.humidity) + " %" +
                                  (v.now - w.updated > 2 * 3600 ? " · Stand " + clock(w.updated) : ""),
           kDark);

    for (size_t i = 0; i < w.hours.size(); i++) {
        const Weather::Slot &s = w.hours[i];
        const int x = 805 + int(i) * 106;
        c.text(kText15, x, 31, clock(s.time).substr(0, 2) + " Uhr", kDark, kWhite, Align::Center);
        drawWeatherIcon(c, s.code, s.night, x - 31, 35, 62);
        c.text(kBold20, x, 118, degreeText(s.temp), kBlack, kWhite, Align::Center);
        if (s.rain > 0)
            c.text(kText15, x, 138, "Regen " + std::to_string(s.rain) + " %", kDark, kWhite, Align::Center);
    }
    c.fill(752, 147, 424, 2, 5);
    static const char *const days[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};
    for (size_t i = 0; i < w.days.size(); i++) {
        const Weather::Slot &s = w.days[i];
        struct tm tm;
        localtime_r(&s.time, &tm);
        const int x = 823 + int(i) * 141;
        c.text(kText15, x, 167, days[tm.tm_wday], kDark, kWhite, Align::Center);
        drawWeatherIcon(c, s.code, false, x - 31, 170, 62);
        c.text(kBold20, x, 253, degreeText(s.temp) + " / " + degreeText(s.tempMin), kBlack, kWhite, Align::Center);
    }
}

// Farben der Plugins als Formen: S-Bahn gefüllt und rund, U-Bahn gefüllt und
// eckig, Fernzug gefüllt mit runden Ecken, der Rest mit Rahmen.
void badge(Canvas &c, const Departure &d, int x, int y) {
    constexpr int w = 78, h = 34, border = 3;
    int r = 0;
    bool filled = false;
    switch (d.mode) {
        case Mode::Suburban: r = h / 2, filled = true; break;
        case Mode::Subway: filled = true; break;
        case Mode::LongDistance: r = 7, filled = true; break;
        case Mode::Tram: r = 7; break;
        case Mode::Bus: r = h / 2; break;
        default: break;
    }
    c.roundFill(x, y, w, h, r, kBlack);
    if (!filled)
        c.roundFill(x + border, y + border, w - 2 * border, h - 2 * border,
                    r > border ? r - border : 0, kWhite);
    const uint8_t ink = filled ? kWhite : kBlack, paper = filled ? kBlack : kWhite;
    const bool small = Canvas::textWidth(kBold20, d.line) > w - 14;
    c.text(small ? kBold15 : kBold20, x + w / 2, y + (small ? 22 : 24), d.line, ink, paper,
           Align::Center, w - 8);
}

std::string trackLabel(const Departure &d) {
    if (d.track.empty()) return "";
    std::string s = d.track.rfind("Pos. ", 0) == 0 ? "Steig " + d.track.substr(5)
                    : d.track[0] >= '0' && d.track[0] <= '9' ? "Gleis " + d.track
                                                             : d.track;
    if (!d.plannedTrack.empty() && d.plannedTrack != d.track) s += " statt " + d.plannedTrack;
    return s;
}

void drawRow(Canvas &c, const Departure &d, time_t now, int x, int right, int y) {
    badge(c, d, x, y + 15);
    int timeWidth;
    const long mins = long(floor(difftime(d.when, now) / 60));
    if (d.cancelled) {
        c.text(kText18, right, y + 39, "fällt aus", kBlack, kWhite, Align::Right);
        timeWidth = Canvas::textWidth(kText18, "fällt aus");
    } else if (mins >= 1 && mins < 30) {
        const std::string n = std::to_string(mins);
        c.text(kText15, right, y + 42, "min", kBlack, kWhite, Align::Right);
        const int unit = Canvas::textWidth(kText15, "min") + 5;
        c.text(kBold29, right - unit, y + 42, n, kBlack, kWhite, Align::Right);
        timeWidth = unit + Canvas::textWidth(kBold29, n);
    } else {
        const std::string t = mins < 1 ? "jetzt" : clock(d.when);
        c.text(kBold29, right, y + 42, t, kBlack, kWhite, Align::Right);
        timeWidth = Canvas::textWidth(kBold29, t);
    }

    std::string sub = trackLabel(d);
    if (d.delay && !d.cancelled) {
        if (!sub.empty()) sub += " · ";
        sub += (d.delay > 0 ? "+" : "\u2212") + std::to_string(labs(d.delay)) + " min";
    }
    const int tx = x + 90, room = right - timeWidth - 10 - tx;
    const int base = y + (sub.empty() ? 39 : 30);
    c.text(kText21, tx, base, d.headsign, kBlack, kWhite, Align::Left, room);
    if (d.cancelled) {
        const int w = Canvas::textWidth(kText21, d.headsign);
        c.fill(tx, base - 8, w < room ? w : room, 2, kBlack);
    }
    c.text(kText15, tx, y + 51, sub, kBlack, kWhite, Align::Left, room);
}

}  // namespace

void drawDashboardFixed(Canvas &c, const DashboardView &v) {
    drawWeather(c, v);
    c.fill(0, kTop, Canvas::kWidth, 3, kBlack);
    const int n = v.settings.stops.size();
    if (!n) c.text(kText21, 24, 330, "Haltestellen auf der Webseite wählen", kDark);
    for (int i = 0; i < n; i++) {
        const int width = Canvas::kWidth / n, x = i * width;
        if (i) c.fill(x, kTop + 3, 2, kBottom - kTop - 3, 5);
        // Rechts bleibt Platz für „Stand 22:23“
        heading(c, x + 24, 307, v.settings.stops[i].name, width - 150);
        for (int r = 1; r < kRows; r++)
            c.fill(x + 24, kFirstRow + r * kRowHeight - 1, width - 44, 1, 5);
    }
    c.text(kText15, 24, 812, v.ip + " · " + v.settings.host + ".local", kDark);
    c.text(kText15, 1176, 812, "Daten: transitous.org · open-meteo.com", kDark, kWhite, Align::Right);
}

void drawDashboardMoving(Canvas &c, const DashboardView &v) {
    struct tm tm;
    localtime_r(&v.now, &tm);
    c.text(kBold134, 24, 142, clock(v.now));
    c.roundFill(28, 166, 380, 9, 4, kBlack);
    const int done = 376 * tm.tm_min / 60;
    c.fill(30 + done, 168, 376 - done, 5, kWhite);

    static const char *const days[] = {"Sonntag",    "Montag",  "Dienstag", "Mittwoch",
                                       "Donnerstag", "Freitag", "Samstag"};
    static const char *const months[] = {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli",
                                         "August", "September", "Oktober", "November", "Dezember"};
    c.text(kText21, 28, 212, std::string(days[tm.tm_wday]) + ", " + std::to_string(tm.tm_mday) + ". " +
                                 months[tm.tm_mon] + " " + std::to_string(tm.tm_year + 1900));

    const int n = v.settings.stops.size();
    for (int i = 0; i < n && i < int(v.boards.size()); i++) {
        const int width = Canvas::kWidth / n, x = i * width + 24, right = (i + 1) * width - 20;
        const StopBoard &b = v.boards[i];
        if (b.updated && v.now - b.updated > kStale)
            c.text(kText15, right, 307, "Stand " + clock(b.updated), kBlack, kWhite, Align::Right);
        int row = 0;
        for (const Departure &d : b.departures) {
            if (row == kRows) break;
            // Weg oder zu Fuß nicht mehr zu schaffen
            if (d.when < v.now - 30 + v.settings.stops[i].walk * 60) continue;
            drawRow(c, d, v.now, x, right, kFirstRow + row++ * kRowHeight);
        }
        if (!row)
            c.text(kText18, x, kFirstRow + 38,
                   !b.error.empty() ? b.error : b.updated ? "Keine Abfahrten" : "Wird geladen …",
                   kBlack, kWhite, Align::Left, right - x);
    }
}

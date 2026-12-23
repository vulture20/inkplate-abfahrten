#pragma once
#include "dashboard.h"

// Holt Abfahrten und Wetter in einer eigenen Aufgabe, damit Webseite und Uhr
// währenddessen weiterlaufen.
class Fetcher {
  public:
    void begin(const Settings &s);
    void configure(const Settings &s);  // neue Einstellungen, sofort neu laden
    void refresh();                     // gleiche Einstellungen, sofort neu laden
    void setOnline(bool online);
    // Kopiert den aktuellen Stand
    void read(DashboardView &v);
    // true, sobald nach configure() oder refresh() jede Quelle geantwortet hat
    // oder gescheitert ist
    bool ready();

  private:
    static void task(void *self);
    void run();
    void fetchStop(size_t i, uint32_t version);
    void fetchWeather(uint32_t version);
};

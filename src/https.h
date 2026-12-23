#pragma once
#include <ArduinoJson.h>

#include <string>

void httpsBegin();

// Holt JSON über HTTPS mit geprüftem Zertifikat und versucht es bei
// Netzfehlern bis zu dreimal. Einzelheiten stehen im Protokoll. Der Filter
// hält den Speicherbedarf klein. Liefert eine Fehlermeldung, leer bei Erfolg.
std::string getJson(const std::string &url, const JsonDocument &filter, JsonDocument &out);

// Offene Verbindung nach einer Reihe von Abfragen schließen
void httpsClose();

#pragma once
#include <ArduinoJson.h>

#include <string>

// Holt JSON über HTTPS mit geprüftem Zertifikat. Der Filter hält den
// Speicherbedarf klein. Liefert eine Fehlermeldung, leer bei Erfolg.
std::string getJson(const std::string &url, const JsonDocument &filter, JsonDocument &out);

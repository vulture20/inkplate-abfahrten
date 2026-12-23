#pragma once
#include <string>

// Protokoll im Arbeitsspeicher, auf der Webseite und seriell lesbar. Ältere
// Zeilen fallen heraus. Niemals Passwörter protokollieren.
void logBegin();
void logLine(const char *format, ...) __attribute__((format(printf, 1, 2)));
std::string logText();

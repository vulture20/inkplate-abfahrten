#pragma once
#include <string>

// Passwortschutz der Webseite. Gespeichert wird nur ein gesalzener Hash.
void authBegin();
bool authEnabled();
// Leeres Passwort schaltet den Schutz aus. Beendet alle Anmeldungen.
bool authSet(const std::string &password);
// Neue Sitzung; leer, wenn das Passwort falsch ist
std::string authLogin(const std::string &password);
std::string authNewSession();
bool authValid(const std::string &session);

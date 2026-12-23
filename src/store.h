#pragma once
#include "settings.h"

// Dauerhafter Speicher (NVS)
Settings loadSettings();
bool saveSettings(const Settings &s);

struct WifiLogin {
    std::string ssid, password;
};
WifiLogin loadWifi();
bool saveWifi(const WifiLogin &w);

// Passwort-Hash der Webseite, siehe auth.h
std::string loadAuth();
bool saveAuth(const std::string &value);

// Löscht alles Gespeicherte: Einstellungen, WLAN-Zugang, eigenes Passwort
bool factoryReset();

// Passwort des eigenen WLANs; wird beim ersten Mal zufällig erzeugt
std::string portalPassword();

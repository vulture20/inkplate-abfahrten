#include "store.h"

#include <Preferences.h>
#include <nvs_flash.h>

static const char *kSpace = "abfahrten";

static std::string get(const char *key) {
    Preferences p;
    if (!p.begin(kSpace, true)) return "";
    const String v = p.isKey(key) ? p.getString(key) : String();
    p.end();
    return v.c_str();
}

static bool put(const char *key, const std::string &value) {
    Preferences p;
    if (!p.begin(kSpace, false)) return false;
    const bool ok = p.putString(key, value.c_str()) == value.size();
    p.end();
    return ok;
}

Settings loadSettings() {
    Settings s;
    const std::string json = get("settings");
    if (!json.empty()) {
        const std::string error = fromJson(json, s);
        if (!error.empty()) log_e("Einstellungen verworfen: %s", error.c_str());
    }
    return s;
}

bool saveSettings(const Settings &s) { return put("settings", toJson(s)); }

WifiLogin loadWifi() { return {get("ssid"), get("password")}; }

bool saveWifi(const WifiLogin &w) { return put("password", w.password) && put("ssid", w.ssid); }

std::string loadAuth() { return get("auth"); }

bool saveAuth(const std::string &value) { return put("auth", value); }

bool factoryReset() {
    // Den ganzen Speicherbereich löschen, damit auch Reste früherer Firmware
    // (z. B. deren WLAN-Zugang) verschwinden
    nvs_flash_deinit();
    return nvs_flash_erase() == ESP_OK;
}

std::string portalPassword() {
    std::string pw = get("portal");
    if (pw.size() != 10) {
        // ohne leicht verwechselbare Zeichen
        static const char chars[] = "abcdefghjkmnpqrstuvwxyz23456789";
        pw.clear();
        for (int i = 0; i < 10; i++) pw += chars[esp_random() % (sizeof chars - 1)];
        put("portal", pw);
    }
    return pw;
}

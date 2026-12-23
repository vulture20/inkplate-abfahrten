#include "webui.h"

#include <ArduinoJson.h>
#include <WebServer.h>
#include <WiFi.h>

#include "auth.h"
#include "https.h"
#include "log.h"
#include "ota.h"

extern const char pageStart[] asm("_binary_web_index_html_start");

static WebServer server(80);
static Net *net;
static Settings *settings;
static WebActions actions;
static uint32_t restartAt = 0;
static uint32_t loginBlockedUntil = 0;

static void sendJson(int code, const JsonDocument &doc) {
    String body;
    serializeJson(doc, body);
    server.sendHeader("Cache-Control", "no-store");
    server.send(code, "application/json", body);
}

static void sendError(int code, const std::string &message) {
    JsonDocument doc;
    doc["error"] = message;
    sendJson(code, doc);
}

static void sendOk() {
    JsonDocument doc;
    doc["ok"] = true;
    sendJson(200, doc);
}

// Schreibende Aufrufe nur mit JSON-Kopfzeile: Fremde Webseiten können die ohne
// Erlaubnis des Geräts nicht senden.
static bool isJsonPost() {
    if (server.header("Content-Type").startsWith("application/json")) return true;
    sendError(415, "JSON erwartet");
    return false;
}

static bool inPortal() { return net->state() == Net::State::Portal; }

static bool loggedIn() {
    if (!authEnabled()) return true;
    const std::string cookies = server.header("Cookie").c_str();
    const std::string name = "sitzung=";
    const size_t p = cookies.find(name);
    return p != std::string::npos && authValid(cookies.substr(p + name.size(), 32));
}

using Handler = std::function<void()>;

static Handler guard(Handler h) {
    return [h] {
        if (loggedIn()) h();
        else sendError(401, "Bitte anmelden");
    };
}

static Handler guardPost(Handler h) {
    return guard([h] {
        if (isJsonPost()) h();
    });
}

// Einrichtung über das eigene WLAN geht ohne Anmeldung: Dessen Passwort steht
// auf dem Display. So kommt man auch nach vergessenem Passwort wieder heran.
static Handler orPortal(Handler h, Handler guarded) {
    return [h, guarded] { inPortal() ? h() : guarded(); };
}

static void sendSession(const std::string &session) {
    server.sendHeader("Set-Cookie", ("sitzung=" + session + "; Path=/; HttpOnly; SameSite=Strict").c_str());
    sendOk();
}

static void restartSoon() { restartAt = millis() + 1500; }

static std::string clockText(time_t t) {
    if (!t) return "";
    struct tm tm;
    localtime_r(&t, &tm);
    char buf[12];
    strftime(buf, sizeof buf, "%H:%M:%S", &tm);
    return buf;
}

static void handleStatus() {
    JsonDocument doc;
    doc["portal"] = inPortal();
    doc["protected"] = authEnabled();
    doc["locked"] = !loggedIn();
    doc["version"] = FIRMWARE_VERSION;
    if (!loggedIn()) return sendJson(200, doc);
    doc["variant"] = FIRMWARE_VARIANT;
    doc["ip"] = net->ip();
    doc["host"] = settings->host;
    doc["ssid"] = net->ssid();
    doc["rssi"] = WiFi.RSSI();
    doc["error"] = net->error();
    const DashboardView v = actions.view();
    JsonArray sources = doc["sources"].to<JsonArray>();
    for (size_t i = 0; i < v.boards.size() && i < v.settings.stops.size(); i++) {
        JsonObject o = sources.add<JsonObject>();
        o["name"] = v.settings.stops[i].name;
        o["updated"] = clockText(v.boards[i].updated);
        o["error"] = v.boards[i].error;
    }
    if (v.settings.weather.valid()) {
        JsonObject o = sources.add<JsonObject>();
        o["name"] = "Wetter " + v.settings.weather.name;
        o["updated"] = clockText(v.weather.updated);
        o["error"] = v.weather.error;
    }
    sendJson(200, doc);
}

static void handleLogin() {
    if (!isJsonPost()) return;
    if (int32_t(millis() - loginBlockedUntil) < 0)
        return sendError(429, "Bitte ein paar Sekunden warten");
    JsonDocument doc;
    deserializeJson(doc, server.arg("plain"));
    const std::string password = doc["password"] | "";
    const std::string session = password.size() > 64 ? "" : authLogin(password);
    if (session.empty()) {
        loginBlockedUntil = millis() + 3000;
        logLine("Anmeldung fehlgeschlagen von %s", server.client().remoteIP().toString().c_str());
        return sendError(403, "Das Passwort stimmt nicht");
    }
    sendSession(session);
}

static void handlePassword() {
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain"))) return sendError(400, "Ungültige Daten");
    const bool enable = doc["enabled"] | false;
    const std::string password = doc["password"] | "";
    if (enable && (password.size() < 8 || password.size() > 64))
        return sendError(400, "Das Passwort braucht 8 bis 64 Zeichen");
    if (!authSet(enable ? password : "")) return sendError(500, "Speichern fehlgeschlagen");
    logLine("Passwortschutz %s", enable ? "eingeschaltet" : "ausgeschaltet");
    if (enable) sendSession(authNewSession());
    else sendOk();
}

static void handleUpdateData() {
    HTTPRaw &raw = server.raw();
    std::string refused;
    if (raw.status == RAW_START) {
        if (!loggedIn()) refused = "Bitte anmelden";
        else if (!server.header("Content-Type").startsWith("application/octet-stream"))
            refused = "Ungültige Übertragung";
        else actions.pause(true);
    }
    otaChunk(raw, server.clientContentLength(), refused);
    if (raw.status == RAW_ABORTED) actions.pause(false);
}

static void handleUpdateDone() {
    const std::string error = otaError();
    if (!error.empty()) {
        actions.pause(false);
        return sendError(loggedIn() ? 400 : 401, error);
    }
    sendOk();
    restartSoon();
}

static void handleSaveSettings() {
    Settings s;
    const std::string error = fromJson(server.arg("plain").c_str(), s);
    if (!error.empty()) return sendError(400, error);
    if (!saveSettings(s)) return sendError(500, "Speichern fehlgeschlagen");
    const bool renamed = s.host != settings->host;
    *settings = s;
    JsonDocument doc;
    doc["ok"] = true;
    doc["restart"] = renamed;
    sendJson(200, doc);
    if (renamed) restartSoon();
    else actions.settingsChanged();
}

static void handleScan() {
    const int n = WiFi.scanComplete();
    JsonDocument doc;
    if (n < 0) {
        if (n != WIFI_SCAN_RUNNING) WiFi.scanNetworks(true);
        doc["running"] = true;
        return sendJson(200, doc);
    }
    JsonArray list = doc["networks"].to<JsonArray>();
    for (int i = 0; i < n; i++) {  // nach Signalstärke sortiert
        const String ssid = WiFi.SSID(i);
        bool known = ssid.isEmpty();
        for (JsonObject o : list) known |= ssid == o["ssid"].as<const char *>();
        if (known) continue;
        JsonObject o = list.add<JsonObject>();
        o["ssid"] = ssid;
        o["rssi"] = WiFi.RSSI(i);
        o["open"] = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
    }
    WiFi.scanDelete();
    sendJson(200, doc);
}

static void handleWifi() {
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain"))) return sendError(400, "Ungültige Daten");
    const WifiLogin w{doc["ssid"] | "", doc["password"] | ""};
    if (w.ssid.empty() || w.ssid.size() > 32) return sendError(400, "Bitte ein WLAN angeben");
    if (!w.password.empty() && (w.password.size() < 8 || w.password.size() > 64))
        return sendError(400, "Das WLAN-Passwort hat 8 bis 64 Zeichen");
    if (!saveWifi(w)) return sendError(500, "Speichern fehlgeschlagen");
    sendOk();
    restartSoon();
}

static void handleReset() {
    logLine("Zurücksetzen auf Werkseinstellungen");
    if (!factoryReset()) return sendError(500, "Zurücksetzen fehlgeschlagen");
    sendOk();
    restartSoon();
}

static void handleSearch() {
    const std::string q = server.arg("q").c_str();
    if (q.size() < 2 || q.size() > 100) return sendError(400, "Bitte mindestens 2 Zeichen eingeben");
    const bool stops = server.arg("type") == "stop";
    JsonDocument filter, in, out;
    std::string error;
    JsonArray list = out["results"].to<JsonArray>();
    if (stops) {
        for (const char *key : {"type", "id", "name"}) filter[0][key] = true;
        filter[0]["areas"][0]["name"] = true;
        filter[0]["areas"][0]["default"] = true;
        error = getJson("https://api.transitous.org/api/v1/geocode?type=STOP&language=de&text=" +
                            urlEncode(q),
                        filter, in);
        for (JsonObjectConst m : in.as<JsonArrayConst>()) {
            if (m["type"] != "STOP" || list.size() == 8) continue;
            JsonObject o = list.add<JsonObject>();
            o["id"] = m["id"];
            o["name"] = m["name"];
            for (JsonObjectConst a : m["areas"].as<JsonArrayConst>())
                if (a["default"] == true) o["area"] = a["name"];
        }
    } else {
        for (const char *key : {"name", "latitude", "longitude", "admin1", "country"})
            filter["results"][0][key] = true;
        error = getJson(
            "https://geocoding-api.open-meteo.com/v1/search?count=8&language=de&format=json&name=" +
                urlEncode(q),
            filter, in);
        for (JsonObjectConst m : in["results"].as<JsonArrayConst>()) {
            JsonObject o = list.add<JsonObject>();
            o["name"] = m["name"];
            o["lat"] = m["latitude"];
            o["lon"] = m["longitude"];
            std::string area = m["admin1"] | "";
            const std::string country = m["country"] | "";
            if (!area.empty() && !country.empty()) area += ", ";
            o["area"] = area + country;
        }
    }
    if (!error.empty()) return sendError(502, error);
    sendJson(200, out);
}

// Für Schaltflächen ohne Eingaben
static Handler trigger(std::function<void()> action) {
    return guardPost([action] {
        sendOk();
        action();
    });
}

void webBegin(Net &n, Settings &s, const WebActions &a) {
    net = &n;
    settings = &s;
    actions = a;

    static const char *headers[] = {"Content-Type", "Cookie"};
    server.collectHeaders(headers, 2);
    server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", pageStart); });
    server.on("/api/status", HTTP_GET, handleStatus);
    server.on("/api/login", HTTP_POST, handleLogin);
    server.on("/api/settings", HTTP_GET, guard([] {
                  server.send(200, "application/json", toJson(*settings).c_str());
              }));
    server.on("/api/settings", HTTP_POST, guardPost(handleSaveSettings));
    server.on("/api/search", HTTP_GET, guard(handleSearch));
    server.on("/api/password", HTTP_POST, guardPost(handlePassword));
    server.on("/api/log", HTTP_GET, guard([] {
                  server.sendHeader("Cache-Control", "no-store");
                  server.send(200, "text/plain; charset=utf-8", logText().c_str());
              }));
    server.on("/api/update", HTTP_POST, handleUpdateDone, handleUpdateData);
    server.on("/api/test", HTTP_POST, trigger(actions.displayTest));
    server.on("/api/refresh", HTTP_POST, trigger(actions.refreshData));
    server.on("/api/redraw", HTTP_POST, trigger(actions.redraw));
    const auto jsonOnly = [](Handler h) -> Handler {
        return [h] {
            if (isJsonPost()) h();
        };
    };
    server.on("/api/scan", HTTP_GET, orPortal(handleScan, guard(handleScan)));
    server.on("/api/wifi", HTTP_POST, orPortal(jsonOnly(handleWifi), guardPost(handleWifi)));
    server.on("/api/reset", HTTP_POST, orPortal(jsonOnly(handleReset), guardPost(handleReset)));
    server.onNotFound([] {
        // Handys prüfen nach dem Verbinden eine feste Adresse. Die Umleitung
        // lässt sie die Einrichtungsseite von selbst öffnen.
        if (inPortal() && server.method() == HTTP_GET) {
            server.sendHeader("Location", "http://192.168.4.1/");
            server.send(302, "text/plain", "");
        } else {
            sendError(404, "Nicht gefunden");
        }
    });
    server.begin();
}

void webLoop() {
    server.handleClient();
    if (restartAt && int32_t(millis() - restartAt) >= 0) ESP.restart();
}

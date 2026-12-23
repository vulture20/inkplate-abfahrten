#include "webui.h"

#include <ArduinoJson.h>
#include <WebServer.h>
#include <WiFi.h>

#include "https.h"

extern const char pageStart[] asm("_binary_web_index_html_start");

static WebServer server(80);
static Net *net;
static Settings *settings;
static std::function<void()> settingsChanged, testRequested;
static uint32_t restartAt = 0;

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

static void restartSoon() { restartAt = millis() + 1500; }

static void handleStatus() {
    JsonDocument doc;
    doc["portal"] = net->state() == Net::State::Portal;
    doc["ip"] = net->ip();
    doc["host"] = settings->host;
    doc["ssid"] = net->ssid();
    doc["rssi"] = WiFi.RSSI();
    doc["version"] = FIRMWARE_VERSION;
    doc["error"] = net->error();
    sendJson(200, doc);
}

static void handleSaveSettings() {
    if (!isJsonPost()) return;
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
    else settingsChanged();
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
    if (!isJsonPost()) return;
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
    if (!isJsonPost()) return;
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

void webBegin(Net &n, Settings &s, std::function<void()> onSettings, std::function<void()> onTest) {
    net = &n;
    settings = &s;
    settingsChanged = onSettings;
    testRequested = onTest;

    static const char *headers[] = {"Content-Type"};
    server.collectHeaders(headers, 1);
    server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", pageStart); });
    server.on("/api/status", HTTP_GET, handleStatus);
    server.on("/api/settings", HTTP_GET,
              [] { server.send(200, "application/json", toJson(*settings).c_str()); });
    server.on("/api/settings", HTTP_POST, handleSaveSettings);
    server.on("/api/scan", HTTP_GET, handleScan);
    server.on("/api/wifi", HTTP_POST, handleWifi);
    server.on("/api/reset", HTTP_POST, handleReset);
    server.on("/api/search", HTTP_GET, handleSearch);
    server.on("/api/test", HTTP_POST, [] {
        if (!isJsonPost()) return;
        sendOk();
        testRequested();
    });
    server.onNotFound([] {
        // Handys prüfen nach dem Verbinden eine feste Adresse. Die Umleitung
        // lässt sie die Einrichtungsseite von selbst öffnen.
        if (net->state() == Net::State::Portal && server.method() == HTTP_GET) {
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

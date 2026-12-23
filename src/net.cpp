#include "net.h"

#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>

#include "log.h"

static constexpr uint32_t kConnectTimeout = 30000;
static constexpr uint32_t kLostTimeout = 120000;
static constexpr uint32_t kRetryInterval = 60000;
static DNSServer dns;

void Net::begin(const std::string &host) {
    host_ = host;
    login_ = loadWifi();
    portalPassword_ = ::portalPassword();
    WiFi.persistent(false);
    WiFi.setHostname(host_.c_str());
    WiFi.onEvent(
        [](arduino_event_id_t, arduino_event_info_t info) {
            logLine("WLAN getrennt: %s",
                    WiFi.disconnectReasonName(
                        static_cast<wifi_err_reason_t>(info.wifi_sta_disconnected.reason)));
        },
        ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    if (login_.ssid.empty()) {
        startPortal();
    } else {
        WiFi.mode(WIFI_STA);
        connect();
        set(State::Connecting);
    }
}

void Net::connect() {
    WiFi.setAutoReconnect(true);
    WiFi.begin(login_.ssid.c_str(), login_.password.c_str());
}

void Net::set(State s) {
    state_ = s;
    changed_ = true;
    since_ = millis();
}

bool Net::changed() {
    const bool c = changed_;
    changed_ = false;
    return c;
}

std::string Net::portalSsid() const {
    char name[20];
    const uint64_t mac = ESP.getEfuseMac();
    snprintf(name, sizeof name, "Inkplate-%02X%02X", uint8_t(mac >> 32), uint8_t(mac >> 40));
    return name;
}

std::string Net::ip() const {
    return (state_ == State::Portal ? WiFi.softAPIP() : WiFi.localIP()).toString().c_str();
}

std::string Net::error() const {
    if (state_ != State::Portal || login_.ssid.empty()) return "";
    return "Keine Verbindung mit „" + login_.ssid + "“. Es wird weiter versucht.";
}

void Net::startPortal() {
    MDNS.end();
    // Im gemischten Betrieb funktioniert auch die Suche nach WLANs
    WiFi.setAutoReconnect(false);
    WiFi.disconnect();
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(portalSsid().c_str(), portalPassword_.c_str());
    dns.start(53, "*", WiFi.softAPIP());
    retry_ = millis();
    logLine("Eigenes WLAN %s geöffnet", portalSsid().c_str());
    set(State::Portal);
}

void Net::online() {
    if (state_ == State::Portal) {
        dns.stop();
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_STA);
    }
    WiFi.setAutoReconnect(true);
    WiFi.setSleep(false);  // Webseite reagiert schneller, Gerät hängt am Netzteil
    MDNS.end();
    if (MDNS.begin(host_.c_str())) MDNS.addService("http", "tcp", 80);
    configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "de.pool.ntp.org", "pool.ntp.org");
    logLine("WLAN verbunden: %s, %s, %d dBm, Kanal %d", login_.ssid.c_str(),
            WiFi.localIP().toString().c_str(), WiFi.RSSI(), WiFi.channel());
    set(State::Online);
}

void Net::loop() {
    const bool up = WiFi.status() == WL_CONNECTED;
    const uint32_t now = millis();
    switch (state_) {
        case State::Connecting:
            if (up) online();
            else if (now - since_ > kConnectTimeout) startPortal();
            break;
        case State::Online:
            // Kurze Aussetzer fängt die automatische Neuverbindung ab
            if (up) since_ = now;
            else if (now - since_ > kLostTimeout) startPortal();
            break;
        case State::Portal:
            dns.processNextRequest();
            if (login_.ssid.empty()) break;
            if (up) {
                online();
            } else if (now - retry_ > kRetryInterval && WiFi.softAPgetStationNum() == 0) {
                // Nur wenn niemand verbunden ist: Der Versuch stört das eigene WLAN
                retry_ = now;
                connect();
                WiFi.setAutoReconnect(false);
            }
            break;
    }
}

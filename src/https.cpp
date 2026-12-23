#include "https.h"

#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include <mutex>

// Mozilla-Zertifikate, die der Arduino-Kern mitbringt
extern const uint8_t caStart[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t caEnd[] asm("_binary_x509_crt_bundle_end");

std::string getJson(const std::string &url, const JsonDocument &filter, JsonDocument &out) {
    if (WiFi.status() != WL_CONNECTED) return "Kein Internet";
    // Eine verschlüsselte Verbindung braucht viel Speicher, daher nur eine zugleich
    static std::mutex one;
    std::lock_guard<std::mutex> guard(one);
    WiFiClientSecure client;
    client.setCACertBundle(caStart, caEnd - caStart);
    HTTPClient http;
    http.setConnectTimeout(8000);
    http.setTimeout(10000);
    // Transitous verlangt Name, Version und Kontakt
    http.setUserAgent("inkplate-abfahrten/" FIRMWARE_VERSION
                      " (+https://github.com/vulture20/inkplate-abfahrten)");
    http.useHTTP10(true);  // keine Blockübertragung, damit direkt gelesen werden kann
    if (!http.begin(client, url.c_str())) return "Ungültige Adresse";
    const int code = http.GET();
    std::string error;
    if (code == 429) error = "Zu viele Anfragen, bitte kurz warten";
    else if (code < 0) error = "Dienst nicht erreichbar";
    else if (code != 200) error = "Dienst meldet Fehler " + std::to_string(code);
    else if (deserializeJson(out, http.getStream(), DeserializationOption::Filter(filter),
                             DeserializationOption::NestingLimit(20)))
        error = "Antwort unlesbar";
    http.end();
    return error;
}

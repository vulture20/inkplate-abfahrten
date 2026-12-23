#include "https.h"

#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <mbedtls/platform.h>

#include <mutex>

#include "log.h"

// Mozilla-Zertifikate, die der Arduino-Kern mitbringt
extern const uint8_t caStart[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t caEnd[] asm("_binary_x509_crt_bundle_end");

static constexpr int kAttempts = 3;
static constexpr size_t kMaxBody = 512 * 1024;

// Eine Verbindung für alle: spart Speicher und Verbindungsaufbau, wenn mehrere
// Haltestellen nacheinander abgefragt werden
static std::mutex one;
static WiFiClientSecure client;
static HTTPClient http;

// Sammelt die Antwort im PSRAM. Erst wenn sie vollständig ist, wird sie gelesen.
class Body : public Stream {
  public:
    ~Body() { free(data); }
    size_t write(uint8_t c) override { return write(&c, 1); }
    size_t write(const uint8_t *p, size_t n) override {
        if (size + n > capacity) {
            const size_t next = max(size + n, capacity ? capacity * 2 : size_t(64 * 1024));
            char *bigger = next > kMaxBody ? nullptr : static_cast<char *>(ps_realloc(data, next));
            if (!bigger) return 0;
            data = bigger;
            capacity = next;
        }
        memcpy(data + size, p, n);
        size += n;
        return n;
    }
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }

    char *data = nullptr;
    size_t size = 0, capacity = 0;
};

// Die TLS-Puffer (2 × 16 KB am Stück) passen oft nicht mehr in den kleinen
// internen Speicher. Große Blöcke kommen deshalb in den PSRAM.
static void *tlsCalloc(size_t n, size_t size) {
    void *p = n * size >= 2048 ? heap_caps_calloc(n, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
                               : nullptr;
    if (!p) p = heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    return p ? p : heap_caps_calloc(n, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

void httpsBegin() {
    mbedtls_platform_set_calloc_free(tlsCalloc, heap_caps_free);
    client.setCACertBundle(caStart, caEnd - caStart);
    client.setHandshakeTimeout(15);
    http.setConnectTimeout(8000);
    http.setTimeout(10000);
    http.setReuse(true);
    // Transitous verlangt Name, Version und Kontakt
    http.setUserAgent("inkplate-abfahrten/" FIRMWARE_VERSION
                      " (+https://github.com/vulture20/inkplate-abfahrten)");
}

static void closeConnection() {
    http.end();
    client.stop();
}

void httpsClose() {
    std::lock_guard<std::mutex> guard(one);
    closeConnection();
}

std::string getJson(const std::string &url, const JsonDocument &filter, JsonDocument &out) {
    std::lock_guard<std::mutex> guard(one);
    const size_t start = url.find("//") + 2;
    const std::string where = url.substr(start, 110);
    std::string error;
    for (int attempt = 1; attempt <= kAttempts; attempt++) {
        if (WiFi.status() != WL_CONNECTED) {
            logLine("Abruf %s: kein WLAN", where.c_str());
            return "Kein WLAN";
        }
        if (attempt > 1) delay(1000 * attempt);
        const uint32_t begin = millis();
        Body body;
        if (!http.begin(client, url.c_str())) return "Ungültige Adresse";
        const int code = http.GET();
        int received = 0;
        if (code == 200) received = http.writeToStream(&body);
        const unsigned long ms = millis() - begin;

        bool retry = true;
        if (code == 200 && received >= 0) {
            http.end();  // Verbindung bleibt für die nächste Abfrage offen
            const DeserializationError e = deserializeJson(
                out, static_cast<const char *>(body.data), body.size,
                DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(20));
            logLine("Abruf %s: %u Byte in %lu ms%s%s", where.c_str(), (unsigned)body.size, ms,
                    e ? ", Lesefehler " : "", e ? e.c_str() : "");
            if (!e) return "";
            logLine("  Antwort beginnt mit: %.120s",
                    std::string(body.data ? body.data : "", min(body.size, size_t(120))).c_str());
            error = "Antwort unlesbar";
        } else if (code > 0 && code != 200) {
            error = code == 429 ? "Zu viele Anfragen, bitte kurz warten"
                                : "Dienst meldet Fehler " + std::to_string(code);
            retry = code >= 500;
            logLine("Abruf %s: HTTP %d nach %lu ms", where.c_str(), code, ms);
        } else {
            char tls[100] = "";
            const int tlsCode = client.lastError(tls, sizeof tls);
            error = code == 200 ? "Antwort unvollständig" : "Dienst nicht erreichbar";
            logLine("Abruf %s: %s nach %lu ms, %u Byte erhalten", where.c_str(),
                    HTTPClient::errorToString(code == 200 ? received : code).c_str(), ms,
                    (unsigned)body.size);
            logLine("  TLS %d %s, WLAN %d dBm, Speicher intern frei %u, größter Block %u", tlsCode,
                    tls, WiFi.RSSI(), (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                    (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
        }
        closeConnection();
        if (!retry) break;
        if (attempt < kAttempts) logLine("  Versuch %d von %d folgt", attempt + 1, kAttempts);
    }
    return error;
}

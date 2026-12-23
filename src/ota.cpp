#include "ota.h"

#include <Update.h>
#include <esp_ota_ops.h>

#include "log.h"

// Steht in jeder Firmware. So lässt sich eine Datei für das falsche Gerät
// erkennen, bevor sie aktiviert wird.
static const char kMarker[] __attribute__((used)) = "@inkplate-abfahrten:" FIRMWARE_VARIANT "@";

static std::string error, tail;
static bool found, finished;

// Der Arduino-Kern bestätigt neue Versionen sonst sofort beim Start
extern "C" bool verifyRollbackLater() { return true; }

static void fail(const std::string &message) {
    if (!error.empty()) return;
    error = message;
    if (Update.isRunning()) Update.abort();
    logLine("Update abgelehnt: %s", message.c_str());
}

void otaChunk(HTTPRaw &raw, size_t size, const std::string &refused) {
    switch (raw.status) {
        case RAW_START:
            error.clear();
            tail.clear();
            found = finished = false;
            if (!refused.empty()) return fail(refused);
            logLine("Update: %u Byte werden empfangen", (unsigned)size);
            if (size < 100000 || !Update.begin(size))
                fail("Die Datei hat keine passende Größe");
            break;
        case RAW_WRITE: {
            if (!error.empty()) return;
            if (raw.totalSize == raw.currentSize && raw.buf[0] != 0xE9)
                return fail("Das ist keine Update-Datei. Nötig ist " FIRMWARE_VARIANT "-update.bin");
            if (!found) {
                tail.append(reinterpret_cast<const char *>(raw.buf), raw.currentSize);
                found = tail.find(kMarker, 0, sizeof kMarker - 1) != std::string::npos;
                if (tail.size() > sizeof kMarker) tail.erase(0, tail.size() - sizeof kMarker);
            }
            if (Update.write(raw.buf, raw.currentSize) != raw.currentSize)
                fail(std::string("Schreiben fehlgeschlagen: ") + Update.errorString());
            break;
        }
        case RAW_END:
            if (!error.empty()) return;
            if (!found)
                return fail("Die Datei passt nicht zu diesem Gerät. Nötig ist " FIRMWARE_VARIANT
                            "-update.bin");
            if (!Update.end()) return fail(std::string("Prüfung fehlgeschlagen: ") + Update.errorString());
            finished = true;
            logLine("Update geschrieben, Neustart folgt");
            break;
        case RAW_ABORTED:
            fail("Übertragung abgebrochen");
            break;
    }
}

std::string otaError() {
    if (!error.empty()) return error;
    return finished ? "" : "Es ist keine Datei angekommen";
}

void otaConfirm() {
    static bool done = false;
    if (done) return;
    done = true;
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
        state == ESP_OTA_IMG_PENDING_VERIFY) {
        esp_ota_mark_app_valid_cancel_rollback();
        logLine("Neue Version läuft und ist bestätigt");
    }
}

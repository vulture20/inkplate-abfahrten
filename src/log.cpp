#include "log.h"

#include <Arduino.h>
#include <stdarg.h>
#include <time.h>

#include <mutex>

static constexpr size_t kSize = 24 * 1024;
static std::mutex lock;
static char *buffer = nullptr;
static size_t used = 0;

void logBegin() { buffer = static_cast<char *>(ps_malloc(kSize)); }

void logLine(const char *format, ...) {
    char line[320];
    const time_t now = time(nullptr);
    size_t n;
    if (now > 1700000000) {
        struct tm tm;
        localtime_r(&now, &tm);
        n = strftime(line, sizeof line, "%d.%m. %H:%M:%S  ", &tm);
    } else {
        n = snprintf(line, sizeof line, "Start +%lu s  ", (unsigned long)(millis() / 1000));
    }
    va_list args;
    va_start(args, format);
    const int m = vsnprintf(line + n, sizeof line - n - 1, format, args);
    va_end(args);
    n = m < 0 ? n : min(n + m, sizeof line - 2);
    for (size_t i = 0; i < n; i++)
        if (uint8_t(line[i]) < 32) line[i] = ' ';
    line[n++] = '\n';

    std::lock_guard<std::mutex> g(lock);
    Serial.write(reinterpret_cast<const uint8_t *>(line), n);
    if (!buffer) return;
    if (used + n > kSize) {
        // Ein Viertel freimachen, bis zum nächsten Zeilenende
        size_t cut = kSize / 4;
        while (cut < used && buffer[cut - 1] != '\n') cut++;
        memmove(buffer, buffer + cut, used - cut);
        used -= cut;
    }
    memcpy(buffer + used, line, n);
    used += n;
}

std::string logText() {
    std::lock_guard<std::mutex> g(lock);
    return buffer ? std::string(buffer, used) : std::string();
}

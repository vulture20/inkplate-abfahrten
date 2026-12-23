#include "auth.h"

#include <Arduino.h>
#include <mbedtls/pkcs5.h>

#include "store.h"

static constexpr int kSessions = 4, kIterations = 5000;
static std::string stored;  // Salz (32 Hexzeichen) + Hash (64 Hexzeichen)
static std::string sessions[kSessions];
static int nextSession = 0;

static std::string toHex(const uint8_t *p, size_t n) {
    static const char digits[] = "0123456789abcdef";
    std::string s;
    for (size_t i = 0; i < n; i++) {
        s += digits[p[i] >> 4];
        s += digits[p[i] & 15];
    }
    return s;
}

static std::string randomHex() {
    uint8_t bytes[16];
    esp_fill_random(bytes, sizeof bytes);
    return toHex(bytes, sizeof bytes);
}

static std::string hash(const std::string &salt, const std::string &password) {
    uint8_t out[32];
    if (mbedtls_pkcs5_pbkdf2_hmac_ext(
            MBEDTLS_MD_SHA256, reinterpret_cast<const uint8_t *>(password.data()), password.size(),
            reinterpret_cast<const uint8_t *>(salt.data()), salt.size(), kIterations, sizeof out, out))
        return "";
    return toHex(out, sizeof out);
}

static bool same(const std::string &a, const std::string &b) {
    if (a.empty() || a.size() != b.size()) return false;
    uint8_t diff = 0;
    for (size_t i = 0; i < a.size(); i++) diff |= a[i] ^ b[i];
    return !diff;
}

void authBegin() { stored = loadAuth(); }

bool authEnabled() { return !stored.empty(); }

bool authSet(const std::string &password) {
    std::string value;
    if (!password.empty()) {
        const std::string salt = randomHex(), h = hash(salt, password);
        if (h.empty()) return false;
        value = salt + h;
    }
    if (!saveAuth(value)) return false;
    stored = value;
    for (std::string &s : sessions) s.clear();
    return true;
}

std::string authNewSession() {
    std::string &s = sessions[nextSession];
    nextSession = (nextSession + 1) % kSessions;
    return s = randomHex();
}

std::string authLogin(const std::string &password) {
    if (stored.size() != 96 || !same(hash(stored.substr(0, 32), password), stored.substr(32)))
        return "";
    return authNewSession();
}

bool authValid(const std::string &session) {
    bool ok = false;
    for (const std::string &s : sessions) ok |= same(s, session);
    return ok;
}

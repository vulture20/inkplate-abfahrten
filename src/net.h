#pragma once
#include <string>

#include "store.h"

// WLAN-Verbindung. Ohne Zugangsdaten oder wenn das WLAN nicht erreichbar ist,
// öffnet das Gerät ein eigenes WLAN mit Einrichtungsseite.
class Net {
  public:
    enum class State { Connecting, Online, Portal };

    void begin(const std::string &host);
    void loop();

    State state() const { return state_; }
    bool changed();  // einmalig true nach jedem Zustandswechsel
    const std::string &ssid() const { return login_.ssid; }
    std::string portalSsid() const;
    std::string portalPassword() const { return portalPassword_; }
    std::string ip() const;
    std::string error() const;

  private:
    void set(State s);
    void connect();
    void startPortal();
    void online();

    State state_ = State::Connecting;
    bool changed_ = false;
    std::string host_, portalPassword_;
    WifiLogin login_;
    uint32_t since_ = 0, retry_ = 0;
};

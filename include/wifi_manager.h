#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <functional>
#include <vector>

// WiFi connection manager
// Station mode only (no AP/captive portal)

class WifiManager {
public:
    enum class State {
        DISCONNECTED,
        CONNECTING,
        CONNECTED,
        FAILED
    };

    struct NetworkInfo {
        String ssid;
        int32_t rssi;
        uint8_t encryptionType;
    };

    using StateChangeCallback = std::function<void(State state)>;

    WifiManager();

    bool begin(const String& hostname = "tinklink");
    void end();

    // Connection management
    bool connect(const String& ssid, const String& password);
    void disconnect();

    // Update - call from loop() to handle connection state
    void update();

    // Network scanning
    std::vector<NetworkInfo> scanNetworks();

    // State
    State getState() const { return _state; }
    bool isConnected() const { return _state == State::CONNECTED; }
    String getIP() const;
    String getSSID() const;
    int getRSSI() const;

    // Callback
    void onStateChange(StateChangeCallback callback);

private:
    State _state;
    String _hostname;
    String _ssid;
    String _password;
    unsigned long _connectStartTime;
    static const unsigned long CONNECT_TIMEOUT_MS = 30000;

    StateChangeCallback _stateCallback;

    void setState(State newState);
    void setupMDNS();
};

#endif // WIFI_MANAGER_H

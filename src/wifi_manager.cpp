#include "wifi_manager.h"

WifiManager::WifiManager()
    : _state(State::DISCONNECTED)
    , _hostname("tinklink")
    , _connectStartTime(0)
    , _stateCallback(nullptr)
{
}

bool WifiManager::begin(const String& hostname) {
    _hostname = hostname;

    // Set WiFi mode to station
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);

    Serial.printf("WifiManager: Initialized (hostname: %s)\n", _hostname.c_str());
    return true;
}

void WifiManager::end() {
    disconnect();
    WiFi.mode(WIFI_OFF);
}

bool WifiManager::connect(const String& ssid, const String& password) {
    if (ssid.length() == 0) {
        Serial.println("WifiManager: Cannot connect - no SSID provided");
        return false;
    }

    _ssid = ssid;
    _password = password;

    Serial.printf("WifiManager: Connecting to '%s'...\n", ssid.c_str());

    WiFi.disconnect(true);
    delay(100);

    WiFi.begin(ssid.c_str(), password.c_str());

    _connectStartTime = millis();
    setState(State::CONNECTING);

    return true;
}

void WifiManager::disconnect() {
    WiFi.disconnect(true);
    setState(State::DISCONNECTED);
    Serial.println("WifiManager: Disconnected");
}

void WifiManager::update() {
    wl_status_t status = WiFi.status();

    switch (_state) {
        case State::CONNECTING:
            if (status == WL_CONNECTED) {
                setState(State::CONNECTED);
                setupMDNS();
                Serial.printf("WifiManager: Connected to '%s' - IP: %s\n",
                              _ssid.c_str(), WiFi.localIP().toString().c_str());
            } else if (status == WL_CONNECT_FAILED ||
                       status == WL_NO_SSID_AVAIL ||
                       (millis() - _connectStartTime > CONNECT_TIMEOUT_MS)) {
                setState(State::FAILED);
                Serial.printf("WifiManager: Connection failed (status: %d)\n", status);
            }
            break;

        case State::CONNECTED:
            if (status != WL_CONNECTED) {
                setState(State::DISCONNECTED);
                Serial.println("WifiManager: Connection lost");
            }
            break;

        case State::DISCONNECTED:
        case State::FAILED:
            // Auto-reconnect is handled by WiFi library
            if (status == WL_CONNECTED) {
                setState(State::CONNECTED);
                setupMDNS();
                Serial.printf("WifiManager: Reconnected - IP: %s\n",
                              WiFi.localIP().toString().c_str());
            }
            break;
    }
}

std::vector<WifiManager::NetworkInfo> WifiManager::scanNetworks() {
    std::vector<NetworkInfo> networks;

    Serial.println("WifiManager: Scanning for networks...");
    int n = WiFi.scanNetworks();

    if (n > 0) {
        for (int i = 0; i < n; i++) {
            NetworkInfo info;
            info.ssid = WiFi.SSID(i);
            info.rssi = WiFi.RSSI(i);
            info.encryptionType = WiFi.encryptionType(i);
            networks.push_back(info);
        }
        Serial.printf("WifiManager: Found %d networks\n", n);
    } else {
        Serial.println("WifiManager: No networks found");
    }

    WiFi.scanDelete();
    return networks;
}

String WifiManager::getIP() const {
    if (_state == State::CONNECTED) {
        return WiFi.localIP().toString();
    }
    return "";
}

String WifiManager::getSSID() const {
    if (_state == State::CONNECTED) {
        return WiFi.SSID();
    }
    return _ssid;
}

int WifiManager::getRSSI() const {
    if (_state == State::CONNECTED) {
        return WiFi.RSSI();
    }
    return 0;
}

void WifiManager::onStateChange(StateChangeCallback callback) {
    _stateCallback = callback;
}

void WifiManager::setState(State newState) {
    if (_state != newState) {
        _state = newState;
        if (_stateCallback) {
            _stateCallback(newState);
        }
    }
}

void WifiManager::setupMDNS() {
    if (MDNS.begin(_hostname.c_str())) {
        MDNS.addService("http", "tcp", 80);
        Serial.printf("WifiManager: mDNS started - http://%s.local\n", _hostname.c_str());
    } else {
        Serial.println("WifiManager: mDNS setup failed");
    }
}

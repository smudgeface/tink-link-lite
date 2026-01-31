#include "config_manager.h"
#include <LittleFS.h>

ConfigManager::ConfigManager() {
    // Default pin assignments
    _tinkConfig.txPin = 1;
    _extronConfig.txPin = 21;
    _extronConfig.rxPin = 20;
    _wifiConfig.hostname = "tinklink";
}

bool ConfigManager::begin() {
    if (!LittleFS.begin(true)) {  // true = format if mount fails
        Serial.println("ConfigManager: Failed to mount LittleFS");
        return false;
    }

    Serial.println("ConfigManager: LittleFS mounted");

    // Load configurations
    loadConfig();
    loadWifiConfig();

    return true;
}

bool ConfigManager::loadConfig() {
    File file = LittleFS.open(CONFIG_PATH, "r");
    if (!file) {
        Serial.println("ConfigManager: No config.json found, using defaults");
        return loadDefaultConfig();
    }

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, file);
    file.close();

    if (error) {
        Serial.printf("ConfigManager: Failed to parse config.json: %s\n", error.c_str());
        return loadDefaultConfig();
    }

    // Parse tink config
    if (doc["tink"].is<JsonObject>()) {
        _tinkConfig.txPin = doc["tink"]["txPin"] | 1;
    }

    // Parse extron config
    if (doc["extron"].is<JsonObject>()) {
        _extronConfig.txPin = doc["extron"]["txPin"] | 21;
        _extronConfig.rxPin = doc["extron"]["rxPin"] | 20;
    }

    // Parse hostname (from root or wirelessClient for backwards compatibility)
    if (doc["hostname"].is<const char*>()) {
        _wifiConfig.hostname = doc["hostname"].as<String>();
    } else if (doc["wirelessClient"]["hostname"].is<const char*>()) {
        _wifiConfig.hostname = doc["wirelessClient"]["hostname"].as<String>();
    }

    // Parse triggers
    _triggers.clear();
    if (doc["triggers"].is<JsonArray>()) {
        for (JsonObject triggerObj : doc["triggers"].as<JsonArray>()) {
            TriggerMapping trigger;
            trigger.extronInput = triggerObj["input"] | 0;
            trigger.profile = triggerObj["profile"] | 0;
            trigger.name = triggerObj["name"] | "";
            trigger.mode = parseProfileMode(triggerObj["mode"] | "SVS");

            if (trigger.extronInput > 0 && trigger.profile > 0) {
                _triggers.push_back(trigger);
            }
        }
    }

    Serial.printf("ConfigManager: Loaded %d triggers from config\n", _triggers.size());
    return true;
}

bool ConfigManager::loadDefaultConfig() {
    // Set reasonable defaults
    _triggers.clear();

    // Add a couple of example triggers
    _triggers.push_back(TriggerMapping(1, ProfileMode::SVS, 1, "Input 1"));
    _triggers.push_back(TriggerMapping(2, ProfileMode::SVS, 2, "Input 2"));

    return true;
}

bool ConfigManager::saveConfig() {
    JsonDocument doc;

    // Tink config
    doc["tink"]["txPin"] = _tinkConfig.txPin;

    // Extron config
    doc["extron"]["txPin"] = _extronConfig.txPin;
    doc["extron"]["rxPin"] = _extronConfig.rxPin;

    // Hostname
    doc["hostname"] = _wifiConfig.hostname;

    // Triggers
    JsonArray triggersArray = doc["triggers"].to<JsonArray>();
    for (const auto& trigger : _triggers) {
        JsonObject triggerObj = triggersArray.add<JsonObject>();
        triggerObj["input"] = trigger.extronInput;
        triggerObj["mode"] = profileModeToString(trigger.mode);
        triggerObj["profile"] = trigger.profile;
        triggerObj["name"] = trigger.name;
    }

    File file = LittleFS.open(CONFIG_PATH, "w");
    if (!file) {
        Serial.println("ConfigManager: Failed to open config.json for writing");
        return false;
    }

    serializeJsonPretty(doc, file);
    file.close();

    Serial.println("ConfigManager: Configuration saved");
    return true;
}

bool ConfigManager::loadWifiConfig() {
    File file = LittleFS.open(WIFI_CONFIG_PATH, "r");
    if (!file) {
        Serial.println("ConfigManager: No wifi.json found");
        return false;
    }

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, file);
    file.close();

    if (error) {
        Serial.printf("ConfigManager: Failed to parse wifi.json: %s\n", error.c_str());
        return false;
    }

    _wifiConfig.ssid = doc["ssid"] | "";
    _wifiConfig.password = doc["password"] | "";

    if (doc["hostname"].is<const char*>()) {
        _wifiConfig.hostname = doc["hostname"].as<String>();
    }

    Serial.printf("ConfigManager: WiFi config loaded (SSID: %s)\n",
                  _wifiConfig.ssid.length() > 0 ? _wifiConfig.ssid.c_str() : "(none)");
    return true;
}

bool ConfigManager::saveWifiConfig() {
    JsonDocument doc;

    doc["ssid"] = _wifiConfig.ssid;
    doc["password"] = _wifiConfig.password;
    doc["hostname"] = _wifiConfig.hostname;

    File file = LittleFS.open(WIFI_CONFIG_PATH, "w");
    if (!file) {
        Serial.println("ConfigManager: Failed to open wifi.json for writing");
        return false;
    }

    serializeJsonPretty(doc, file);
    file.close();

    Serial.println("ConfigManager: WiFi configuration saved");
    return true;
}

void ConfigManager::setWifiCredentials(const String& ssid, const String& password) {
    _wifiConfig.ssid = ssid;
    _wifiConfig.password = password;
}

void ConfigManager::setHostname(const String& hostname) {
    _wifiConfig.hostname = hostname;
}

void ConfigManager::setTriggers(const std::vector<TriggerMapping>& triggers) {
    _triggers = triggers;
}

bool ConfigManager::hasWifiCredentials() const {
    return _wifiConfig.ssid.length() > 0;
}

ProfileMode ConfigManager::parseProfileMode(const char* mode) {
    if (mode && (strcasecmp(mode, "Remote") == 0 || strcasecmp(mode, "REMOTE") == 0)) {
        return ProfileMode::REMOTE;
    }
    return ProfileMode::SVS;
}

const char* ConfigManager::profileModeToString(ProfileMode mode) {
    switch (mode) {
        case ProfileMode::REMOTE:
            return "Remote";
        case ProfileMode::SVS:
        default:
            return "SVS";
    }
}

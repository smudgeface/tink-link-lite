#include <Arduino.h>
#include "config_manager.h"
#include "rmt_uart.h"
#include "extron_sw_vga.h"
#include "retrotink.h"
#include "wifi_manager.h"
#include "web_server.h"

// Blue LED on GPIO8 (shares with WS2812, but we'll just use the simple blue LED)
#define BLUE_LED_PIN 8

// Global instances
ConfigManager configManager;
RmtUart* rmtUart = nullptr;
ExtronSwVga* extron = nullptr;
RetroTink* tink = nullptr;
WifiManager wifiManager;
WebServer webServer;

void setup() {
    // Initialize serial for debug output
    Serial.begin(115200);
    delay(1000);  // Give USB CDC time to connect

    // Initialize blue LED (turn it off initially)
    pinMode(BLUE_LED_PIN, OUTPUT);
    digitalWrite(BLUE_LED_PIN, LOW);

    Serial.println();
    Serial.println("========================================");
    Serial.println("  TinkLink-Lite v1.0.0");
    Serial.println("  ESP32-C3 RetroTINK 4K Controller");
    Serial.println("========================================");
    Serial.println();

    // Initialize configuration manager (LittleFS)
    Serial.println("[1/6] Initializing configuration...");
    if (!configManager.begin()) {
        Serial.println("ERROR: Failed to initialize configuration manager!");
    }

    // Get pin configurations
    auto tinkConfig = configManager.getTinkConfig();
    auto extronConfig = configManager.getExtronConfig();
    auto wifiConfig = configManager.getWifiConfig();

    // Initialize RMT UART for RetroTINK
    Serial.println("[2/6] Initializing RetroTINK UART...");
    rmtUart = new RmtUart(tinkConfig.txPin, 9600);
    if (!rmtUart->begin()) {
        Serial.println("ERROR: Failed to initialize RMT UART!");
    }

    // Initialize RetroTINK controller
    Serial.println("[3/6] Initializing RetroTINK controller...");
    tink = new RetroTink(rmtUart);
    tink->begin();

    // Load triggers from config
    for (const auto& trigger : configManager.getTriggers()) {
        tink->addTrigger(trigger);
    }

    // Initialize Extron switcher
    Serial.println("[4/6] Initializing Extron SW VGA...");
    extron = new ExtronSwVga(extronConfig.txPin, extronConfig.rxPin, 9600);
    if (!extron->begin()) {
        Serial.println("ERROR: Failed to initialize Extron handler!");
    }

    // Connect Extron input changes to RetroTINK
    extron->onInputChange([](int input) {
        Serial.printf("Input change detected: %d\n", input);
        tink->onExtronInputChange(input);
    });

    // Initialize WiFi manager
    Serial.println("[5/6] Initializing WiFi...");
    wifiManager.begin(wifiConfig.hostname);

    // Set up WiFi state change callback
    wifiManager.onStateChange([](WifiManager::State state) {
        switch (state) {
            case WifiManager::State::CONNECTED:
                Serial.println("WiFi: Connected!");
                break;
            case WifiManager::State::DISCONNECTED:
                Serial.println("WiFi: Disconnected");
                break;
            case WifiManager::State::CONNECTING:
                Serial.println("WiFi: Connecting...");
                break;
            case WifiManager::State::FAILED:
                Serial.println("WiFi: Connection failed");
                break;
            case WifiManager::State::AP_ACTIVE:
                Serial.println("WiFi: Access Point active");
                break;
        }
    });

    // Auto-connect if credentials are saved, otherwise start AP mode
    if (configManager.hasWifiCredentials()) {
        Serial.printf("Attempting to connect to saved network: %s\n",
                      wifiConfig.ssid.c_str());
        wifiManager.connect(wifiConfig.ssid, wifiConfig.password);
    } else {
        Serial.println("No WiFi credentials saved - starting Access Point mode");
        Serial.println("Connect to the AP and configure WiFi via web interface");
        wifiManager.startAccessPoint();
    }

    // Initialize web server
    Serial.println("[6/6] Starting web server...");
    webServer.begin(&wifiManager, &configManager, extron, tink);

    Serial.println();
    Serial.println("========================================");
    Serial.println("  Initialization complete!");
    Serial.println("========================================");
    Serial.println();
    Serial.println("Pin assignments:");
    Serial.printf("  RetroTINK TX: GPIO%d\n", tinkConfig.txPin);
    Serial.printf("  Extron TX:    GPIO%d\n", extronConfig.txPin);
    Serial.printf("  Extron RX:    GPIO%d\n", extronConfig.rxPin);
    Serial.println();
    if (wifiManager.isAPActive()) {
        Serial.printf("Web interface: http://%s\n", wifiManager.getIP().c_str());
    } else {
        Serial.println("Web interface: http://tinklink.local");
    }
    Serial.println();
}

void loop() {
    // Update WiFi connection state
    wifiManager.update();

    // Process incoming Extron messages
    extron->update();

    // Simple blue LED blink using digitalWrite
    static unsigned long lastBlink = 0;
    static bool ledOn = false;
    unsigned long now = millis();

    if (wifiManager.getState() == WifiManager::State::AP_ACTIVE) {
        // Blink in AP mode (500ms interval)
        if (now - lastBlink >= 500) {
            lastBlink = now;
            ledOn = !ledOn;
            digitalWrite(BLUE_LED_PIN, ledOn ? HIGH : LOW);
        }
    } else if (wifiManager.getState() == WifiManager::State::CONNECTED) {
        // Solid on when connected
        digitalWrite(BLUE_LED_PIN, HIGH);
    } else {
        // Off for other states
        digitalWrite(BLUE_LED_PIN, LOW);
    }

    // Small delay to prevent tight loop
    delay(1);
}

#ifndef RETROTINK_H
#define RETROTINK_H

#include <Arduino.h>
#include <vector>
#include "rmt_uart.h"

// Profile mode for RetroTINK commands
enum class ProfileMode {
    SVS,    // Send "SVS NEW INPUT=N\r\n"
    REMOTE  // Send "remote profN\r\n"
};

// Trigger mapping: Extron input -> RetroTINK profile
struct TriggerMapping {
    int extronInput;
    ProfileMode mode;
    int profile;
    String name;

    TriggerMapping(int input = 0, ProfileMode m = ProfileMode::SVS, int prof = 0, const String& n = "")
        : extronInput(input), mode(m), profile(prof), name(n) {}
};

// RetroTINK 4K controller
class RetroTink {
public:
    RetroTink(RmtUart* uart);

    bool begin();
    void end();

    // Trigger management
    void addTrigger(const TriggerMapping& trigger);
    void removeTrigger(int extronInput);
    void clearTriggers();
    const TriggerMapping* findTrigger(int extronInput) const;
    const std::vector<TriggerMapping>& getTriggers() const { return _triggers; }

    // Handle input change from Extron
    void onExtronInputChange(int input);

    // Direct command sending
    void sendSvsCommand(int profile);
    void sendRemoteCommand(int profile);
    void sendRawCommand(const char* cmd);
    void sendContinuousTest(int count = 10);  // Send multiple test signals for scope triggering

    // Get last command sent
    const String& getLastCommand() const { return _lastCommand; }

private:
    RmtUart* _uart;
    std::vector<TriggerMapping> _triggers;
    String _lastCommand;
};

#endif // RETROTINK_H

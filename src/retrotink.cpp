#include "retrotink.h"

RetroTink::RetroTink(RmtUart* uart)
    : _uart(uart)
{
}

bool RetroTink::begin() {
    if (!_uart) {
        Serial.println("RetroTink: No UART provided");
        return false;
    }

    if (!_uart->isOpen()) {
        if (!_uart->begin()) {
            Serial.println("RetroTink: Failed to initialize UART");
            return false;
        }
    }

    Serial.println("RetroTink controller initialized");
    return true;
}

void RetroTink::end() {
    // UART is managed externally, don't close it here
}

void RetroTink::addTrigger(const TriggerMapping& trigger) {
    // Check for existing trigger with same input
    for (auto& t : _triggers) {
        if (t.extronInput == trigger.extronInput) {
            Serial.printf("RetroTink: Replacing trigger for input %d\n", trigger.extronInput);
            t = trigger;
            return;
        }
    }

    _triggers.push_back(trigger);
    Serial.printf("RetroTink: Added trigger - input %d -> profile %d (%s)\n",
                  trigger.extronInput, trigger.profile,
                  trigger.mode == ProfileMode::SVS ? "SVS" : "Remote");
}

void RetroTink::removeTrigger(int extronInput) {
    for (auto it = _triggers.begin(); it != _triggers.end(); ++it) {
        if (it->extronInput == extronInput) {
            _triggers.erase(it);
            Serial.printf("RetroTink: Removed trigger for input %d\n", extronInput);
            return;
        }
    }
}

void RetroTink::clearTriggers() {
    _triggers.clear();
    Serial.println("RetroTink: All triggers cleared");
}

const TriggerMapping* RetroTink::findTrigger(int extronInput) const {
    for (const auto& t : _triggers) {
        if (t.extronInput == extronInput) {
            return &t;
        }
    }
    return nullptr;
}

void RetroTink::onExtronInputChange(int input) {
    const TriggerMapping* trigger = findTrigger(input);

    if (!trigger) {
        Serial.printf("RetroTink: No trigger found for input %d\n", input);
        return;
    }

    Serial.printf("RetroTink: Input %d matched trigger '%s'\n",
                  input, trigger->name.c_str());

    switch (trigger->mode) {
        case ProfileMode::SVS:
            sendSvsCommand(trigger->profile);
            break;
        case ProfileMode::REMOTE:
            sendRemoteCommand(trigger->profile);
            break;
    }
}

void RetroTink::sendSvsCommand(int profile) {
    char cmd[32];
    snprintf(cmd, sizeof(cmd), "SVS NEW INPUT=%d", profile);
    _lastCommand = cmd;

    Serial.printf("RetroTink TX: [%s]\n", cmd);
    _uart->writeLine(cmd);
}

void RetroTink::sendRemoteCommand(int profile) {
    char cmd[32];
    snprintf(cmd, sizeof(cmd), "remote prof%d", profile);
    _lastCommand = cmd;

    Serial.printf("RetroTink TX: [%s]\n", cmd);
    _uart->writeLine(cmd);
}

void RetroTink::sendRawCommand(const char* cmd) {
    if (!cmd) {
        return;
    }

    _lastCommand = cmd;
    Serial.printf("RetroTink TX (raw): [%s]\n", cmd);
    _uart->writeLine(cmd);
}

void RetroTink::sendContinuousTest(int count) {
    Serial.printf("RetroTink: Sending %d test signals for scope triggering\n", count);
    for (int i = 0; i < count; i++) {
        _uart->writeLine("TEST");
        delay(100);  // 100ms between signals for easy triggering
    }
    _lastCommand = "Continuous test pattern";
    Serial.println("RetroTink: Continuous test complete");
}

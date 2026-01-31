#include "rmt_uart.h"

// RMT clock divider - 80MHz / 80 = 1MHz (1us per tick)
static const uint8_t RMT_CLK_DIV = 80;

// Maximum RMT items per byte: start + 8 data bits + stop = 10 transitions max
static const size_t MAX_ITEMS_PER_BYTE = 10;

RmtUart::RmtUart(uint8_t txPin, uint32_t baud)
    : _txPin(txPin)
    , _baud(baud)
    , _isOpen(false)
    , _rmtChannel(RMT_CHANNEL_0)
    , _ticksPerBit(0)
{
}

RmtUart::~RmtUart() {
    end();
}

bool RmtUart::begin() {
    if (_isOpen) {
        return true;
    }

    // Calculate ticks per bit at 1MHz (1us per tick)
    // At 9600 baud: 1000000 / 9600 = ~104 ticks per bit
    _ticksPerBit = 1000000 / _baud;

    // Configure RMT TX channel
    rmt_config_t config = {};
    config.rmt_mode = RMT_MODE_TX;
    config.channel = _rmtChannel;
    config.gpio_num = static_cast<gpio_num_t>(_txPin);
    config.clk_div = RMT_CLK_DIV;
    config.mem_block_num = 1;
    config.tx_config.carrier_en = false;
    config.tx_config.loop_en = false;
    config.tx_config.idle_output_en = true;
    config.tx_config.idle_level = RMT_IDLE_LEVEL_HIGH;  // Idle high for UART

    esp_err_t err = rmt_config(&config);
    if (err != ESP_OK) {
        Serial.printf("RMT: Config failed: %s\n", esp_err_to_name(err));
        return false;
    }

    err = rmt_driver_install(_rmtChannel, 0, 0);
    if (err != ESP_OK) {
        Serial.printf("RMT: Driver install failed: %s\n", esp_err_to_name(err));
        return false;
    }

    // ESP32-C3 workaround: Send a dummy pulse to initialize idle level
    // The RMT doesn't set idle_level correctly until after first transmission
    rmt_item32_t dummy = {};
    dummy.duration0 = 1;
    dummy.level0 = 1;
    dummy.duration1 = 0;
    dummy.level1 = 1;
    rmt_write_items(_rmtChannel, &dummy, 1, true);

    _isOpen = true;
    Serial.printf("RMT UART initialized on GPIO%d at %lu baud (%lu us/bit)\n",
                  _txPin, _baud, _ticksPerBit);
    return true;
}

void RmtUart::end() {
    if (!_isOpen) {
        return;
    }

    rmt_driver_uninstall(_rmtChannel);
    _isOpen = false;
}

size_t RmtUart::encodeByte(uint8_t byte, rmt_item32_t* items) {
    // UART frame: start bit (low) + 8 data bits (LSB first) + stop bit (high)
    // We combine consecutive same-level bits into single RMT items

    uint32_t duration = _ticksPerBit;
    size_t itemIdx = 0;

    // Start with start bit (always low)
    uint32_t currentDuration = duration;
    uint8_t currentLevel = 0;  // Start bit is low

    // Process 8 data bits, LSB first
    for (int bit = 0; bit < 8; bit++) {
        uint8_t bitValue = (byte >> bit) & 1;

        if (bitValue == currentLevel) {
            // Same level, extend current pulse
            currentDuration += duration;
        } else {
            // Level change - store current pulse and start new one
            items[itemIdx].duration0 = currentDuration;
            items[itemIdx].level0 = currentLevel;
            items[itemIdx].duration1 = 0;
            items[itemIdx].level1 = 0;
            itemIdx++;

            currentDuration = duration;
            currentLevel = bitValue;
        }
    }

    // Stop bit (always high)
    if (currentLevel == 1) {
        // Last data bit was high, extend into stop bit
        currentDuration += duration;
        items[itemIdx].duration0 = currentDuration;
        items[itemIdx].level0 = 1;
        items[itemIdx].duration1 = 0;
        items[itemIdx].level1 = 0;
        itemIdx++;
    } else {
        // Last data bit was low, output it then add stop bit
        items[itemIdx].duration0 = currentDuration;
        items[itemIdx].level0 = 0;
        items[itemIdx].duration1 = duration;  // Stop bit
        items[itemIdx].level1 = 1;
        itemIdx++;
    }

    return itemIdx;
}

bool RmtUart::transmitItems(const rmt_item32_t* items, size_t count) {
    if (!_isOpen || count == 0) {
        return false;
    }

    esp_err_t err = rmt_write_items(_rmtChannel, items, count, true);
    if (err != ESP_OK) {
        Serial.printf("RMT: Write failed: %s\n", esp_err_to_name(err));
        return false;
    }

    return true;
}

void RmtUart::write(uint8_t byte) {
    if (!_isOpen) {
        return;
    }

    rmt_item32_t items[MAX_ITEMS_PER_BYTE];
    size_t itemCount = encodeByte(byte, items);
    transmitItems(items, itemCount);
}

void RmtUart::write(const uint8_t* data, size_t len) {
    if (!_isOpen || !data) {
        return;
    }

    for (size_t i = 0; i < len; i++) {
        write(data[i]);
    }
}

void RmtUart::write(const char* str) {
    if (!_isOpen || !str) {
        return;
    }

    while (*str) {
        write(static_cast<uint8_t>(*str++));
    }
}

void RmtUart::writeLine(const char* str) {
    write(str);
    write("\r\n");
}

void RmtUart::writeLine(const String& str) {
    writeLine(str.c_str());
}

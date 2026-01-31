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
    // Build array of 10 bit levels first, then encode as RMT transitions

    uint32_t duration = _ticksPerBit;
    uint8_t bits[10];

    // Build the bit sequence
    bits[0] = 0;  // Start bit
    for (int i = 0; i < 8; i++) {
        bits[i + 1] = (byte >> i) & 1;  // Data bits LSB first
    }
    bits[9] = 1;  // Stop bit

    // Now encode as RMT items using BOTH duration0 and duration1
    // Each item encodes TWO bit periods to avoid gaps
    // 10 bits = 5 pairs exactly
    size_t itemIdx = 0;

    for (int i = 0; i < 10; i += 2) {
        items[itemIdx].duration0 = duration;
        items[itemIdx].level0 = bits[i];
        items[itemIdx].duration1 = duration;
        items[itemIdx].level1 = bits[i + 1];
        itemIdx++;
    }

    // All 10 bits encoded in 5 items
    // The RMT will return to idle_level (HIGH) after transmission
    return itemIdx;  // Returns 5 items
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

#include "rmt_uart.h"

// RMT resolution - 1MHz gives us 1us per tick
// At 9600 baud, each bit is ~104.17us = ~104 ticks
static const uint32_t RMT_RESOLUTION_HZ = 1000000;

// Maximum symbols per byte: start bit + 8 data bits + stop bit
// In worst case (alternating bits), we need up to 10 symbols
static const size_t MAX_SYMBOLS_PER_BYTE = 12;

RmtUart::RmtUart(uint8_t txPin, uint32_t baud)
    : _txPin(txPin)
    , _baud(baud)
    , _isOpen(false)
    , _rmtChannel(nullptr)
    , _rmtEncoder(nullptr)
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

    // Calculate ticks per bit
    // At 1MHz resolution and 9600 baud: 1000000 / 9600 = ~104 ticks
    _ticksPerBit = RMT_RESOLUTION_HZ / _baud;

    // Configure RMT TX channel
    rmt_tx_channel_config_t txConfig = {};
    txConfig.gpio_num = static_cast<gpio_num_t>(_txPin);
    txConfig.clk_src = RMT_CLK_SRC_DEFAULT;
    txConfig.resolution_hz = RMT_RESOLUTION_HZ;
    txConfig.mem_block_symbols = 64;  // Memory block size
    txConfig.trans_queue_depth = 4;   // Transaction queue depth
    txConfig.flags.invert_out = false;
    txConfig.flags.with_dma = false;
    txConfig.flags.io_loop_back = false;
    txConfig.flags.io_od_mode = true; // Open-drain mode for idle high

    esp_err_t err = rmt_new_tx_channel(&txConfig, &_rmtChannel);
    if (err != ESP_OK) {
        Serial.printf("RMT: Failed to create TX channel: %s\n", esp_err_to_name(err));
        return false;
    }

    // Create a simple copy encoder for raw symbols
    rmt_copy_encoder_config_t copyConfig = {};
    err = rmt_new_copy_encoder(&copyConfig, &_rmtEncoder);
    if (err != ESP_OK) {
        Serial.printf("RMT: Failed to create encoder: %s\n", esp_err_to_name(err));
        rmt_del_channel(_rmtChannel);
        _rmtChannel = nullptr;
        return false;
    }

    // Enable the channel
    err = rmt_enable(_rmtChannel);
    if (err != ESP_OK) {
        Serial.printf("RMT: Failed to enable channel: %s\n", esp_err_to_name(err));
        rmt_del_encoder(_rmtEncoder);
        rmt_del_channel(_rmtChannel);
        _rmtEncoder = nullptr;
        _rmtChannel = nullptr;
        return false;
    }

    // ESP32-C3 workaround: Send dummy pulse to fix idle_level bug
    // The RMT doesn't initialize to idle_level until after the first transmission
    rmt_symbol_word_t dummySymbol = {};
    dummySymbol.duration0 = 1;
    dummySymbol.level0 = 1;  // High (idle)
    dummySymbol.duration1 = 0;
    dummySymbol.level1 = 1;
    transmitSymbols(&dummySymbol, 1);

    _isOpen = true;
    Serial.printf("RMT UART initialized on GPIO%d at %lu baud (%lu ticks/bit)\n",
                  _txPin, _baud, _ticksPerBit);
    return true;
}

void RmtUart::end() {
    if (!_isOpen) {
        return;
    }

    if (_rmtChannel) {
        rmt_disable(_rmtChannel);
        rmt_del_channel(_rmtChannel);
        _rmtChannel = nullptr;
    }

    if (_rmtEncoder) {
        rmt_del_encoder(_rmtEncoder);
        _rmtEncoder = nullptr;
    }

    _isOpen = false;
}

void RmtUart::encodeByte(uint8_t byte, rmt_symbol_word_t* symbols, size_t* symbolCount) {
    // UART frame: start bit (low) + 8 data bits (LSB first) + stop bit (high)
    // RMT symbols alternate between levels, starting with the first level specified
    // We build pulses by combining consecutive bits of the same value

    uint32_t duration = _ticksPerBit;
    size_t idx = 0;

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
            // Level change, output current pulse and start new one
            if (idx % 2 == 0) {
                symbols[idx / 2].duration0 = currentDuration;
                symbols[idx / 2].level0 = currentLevel;
            } else {
                symbols[idx / 2].duration1 = currentDuration;
                symbols[idx / 2].level1 = currentLevel;
            }
            idx++;
            currentDuration = duration;
            currentLevel = bitValue;
        }
    }

    // Stop bit (always high)
    if (currentLevel == 1) {
        // Last data bit was high, extend into stop bit
        currentDuration += duration;
    } else {
        // Last data bit was low, output it and start stop bit
        if (idx % 2 == 0) {
            symbols[idx / 2].duration0 = currentDuration;
            symbols[idx / 2].level0 = currentLevel;
        } else {
            symbols[idx / 2].duration1 = currentDuration;
            symbols[idx / 2].level1 = currentLevel;
        }
        idx++;
        currentDuration = duration;
        currentLevel = 1;
    }

    // Output final pulse (includes stop bit)
    if (idx % 2 == 0) {
        symbols[idx / 2].duration0 = currentDuration;
        symbols[idx / 2].level0 = currentLevel;
        symbols[idx / 2].duration1 = 0;
        symbols[idx / 2].level1 = 1;  // End high (idle)
    } else {
        symbols[idx / 2].duration1 = currentDuration;
        symbols[idx / 2].level1 = currentLevel;
    }

    *symbolCount = (idx / 2) + 1;
}

bool RmtUart::transmitSymbols(const rmt_symbol_word_t* symbols, size_t count) {
    if (!_rmtChannel || !_rmtEncoder) {
        return false;
    }

    rmt_transmit_config_t txConfig = {};
    txConfig.loop_count = 0;  // No looping

    esp_err_t err = rmt_transmit(_rmtChannel, _rmtEncoder, symbols,
                                  count * sizeof(rmt_symbol_word_t), &txConfig);
    if (err != ESP_OK) {
        Serial.printf("RMT: Transmit failed: %s\n", esp_err_to_name(err));
        return false;
    }

    // Wait for transmission to complete
    err = rmt_tx_wait_all_done(_rmtChannel, portMAX_DELAY);
    if (err != ESP_OK) {
        Serial.printf("RMT: Wait failed: %s\n", esp_err_to_name(err));
        return false;
    }

    return true;
}

void RmtUart::write(uint8_t byte) {
    if (!_isOpen) {
        return;
    }

    rmt_symbol_word_t symbols[MAX_SYMBOLS_PER_BYTE];
    size_t symbolCount = 0;

    encodeByte(byte, symbols, &symbolCount);
    transmitSymbols(symbols, symbolCount);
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

#ifndef RMT_UART_H
#define RMT_UART_H

#include <Arduino.h>
#include <driver/rmt_tx.h>

// RMT-based UART for RetroTINK 4K communication
// Uses ESP32 RMT peripheral for precise bit-banging at 9600 baud
// Open-drain output configuration (idle high via external pull-up)

class RmtUart {
public:
    RmtUart(uint8_t txPin = 1, uint32_t baud = 9600);
    ~RmtUart();

    bool begin();
    void end();

    void write(uint8_t byte);
    void write(const uint8_t* data, size_t len);
    void write(const char* str);
    void writeLine(const char* str);
    void writeLine(const String& str);

    bool isOpen() const { return _isOpen; }

private:
    uint8_t _txPin;
    uint32_t _baud;
    bool _isOpen;

    rmt_channel_handle_t _rmtChannel;
    rmt_encoder_handle_t _rmtEncoder;

    uint32_t _ticksPerBit;

    void encodeByte(uint8_t byte, rmt_symbol_word_t* symbols, size_t* symbolCount);
    bool transmitSymbols(const rmt_symbol_word_t* symbols, size_t count);
};

#endif // RMT_UART_H

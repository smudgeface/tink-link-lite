# TinkLink-Lite

A lightweight ESP32-C3 bridge between video switchers and the RetroTINK 4K.

TinkLink-Lite automatically triggers RetroTINK 4K profile changes when your video switcher changes inputs. This allows for seamless, hands-free profile switching when you change between retro gaming consoles.

## Features

- **Extron SW VGA Support** - Monitors Extron SW series VGA switchers via RS-232
- **RetroTINK 4K Control** - Sends profile commands via serial (RMT-based UART)
- **Web Interface** - Monitor status and configure WiFi from any browser
- **mDNS Support** - Access via `http://tinklink.local`
- **Persistent Configuration** - Settings stored in flash via LittleFS

## Hardware Requirements

### Supported Boards

- **ESP32-C3 Super Mini Plus** (recommended) - Red PCB with external U.FL antenna
- **ESP32-C3 Super Mini** - Blue PCB with onboard antenna
- **Seeed Studio XIAO ESP32-C3**

### Pin Assignments

| Function | GPIO | Notes |
|----------|------|-------|
| RetroTINK TX | 1 | RMT-based UART, 9600 baud, open-drain |
| Extron TX | 21 | Hardware UART1 TX, 9600 baud |
| Extron RX | 20 | Hardware UART1 RX |

### Connections

**RetroTINK 4K:**
- Connect GPIO1 to RetroTINK serial input
- Uses 3.3V logic levels
- External pull-up resistor recommended (4.7kΩ to 3.3V)

**Extron SW VGA:**
- Connect to Extron RS-232 port via level shifter (3.3V ↔ RS-232)
- TX (GPIO21) → Extron RX
- RX (GPIO20) ← Extron TX

## Building

This project uses PlatformIO. Install [PlatformIO Core](https://platformio.org/install/cli) or the [VS Code extension](https://platformio.org/install/ide?install=vscode).

```bash
# Build
pio run

# Upload firmware
pio run -t upload

# Upload filesystem (web files)
pio run -t uploadfs

# Monitor serial output
pio device monitor
```

## Configuration

Edit `data/config.json` before uploading the filesystem, or use the web interface after initial setup.

### Trigger Configuration

Triggers map Extron inputs to RetroTINK profiles:

```json
{
  "triggers": [
    { "input": 1, "mode": "SVS", "profile": 1, "name": "NES" },
    { "input": 2, "mode": "SVS", "profile": 2, "name": "SNES" },
    { "input": 3, "mode": "Remote", "profile": 3, "name": "Genesis" }
  ]
}
```

**Profile Modes:**
- `SVS` - Uses SVS command: `SVS NEW INPUT=N`
- `Remote` - Uses remote command: `remote profN`

## Web Interface

After connecting to WiFi, access the web interface at:
- `http://tinklink.local` (mDNS)
- Or the device's IP address

The interface shows:
- Current Extron input
- Last RetroTINK command sent
- WiFi connection status

## License

MIT License - see [LICENSE](LICENSE) for details.

## Credits

Based on the original [tink-link](https://github.com/smudgeface/tink-link) MicroPython project.

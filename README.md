# TinkLink-Lite

> ✅ **Status**: Fully implemented and tested with hardware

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

| Board | Notes |
|-------|-------|
| **ESP32-C3 Super Mini Plus** | Recommended. Red PCB with external U.FL antenna for better WiFi range. [Board Details](https://www.espboards.dev/esp32/esp32-c3-super-mini-plus/) |
| **ESP32-C3 Super Mini** | Blue PCB with onboard ceramic antenna |
| **Seeed Studio XIAO ESP32-C3** | Compact form factor |

**Important:** ESP32-C3 only supports **2.4GHz WiFi**. 5GHz networks will not work.

### LED Status Indicator

The onboard **blue LED** (GPIO8) indicates WiFi status:
- **Blinking** (500ms interval) = Access Point mode active
- **Solid on** = Connected to WiFi network
- **Off** = Connecting or disconnected

### Pin Assignments

| Function | GPIO | Notes |
|----------|------|-------|
| RetroTINK TX | 1 | RMT-based UART, 9600 baud, open-drain |
| Extron TX | 21 | Hardware UART1 TX, 9600 baud |
| Extron RX | 20 | Hardware UART1 RX |

### Wiring Connections

**RetroTINK 4K:**
- Connect GPIO1 to RetroTINK serial input (directly)
- Uses 3.3V logic levels
- External pull-up resistor recommended (4.7kΩ to 3.3V)

**Extron SW VGA:**
- Requires RS-232 level shifter (3.3V ↔ RS-232 voltage levels)
- ESP32 TX (GPIO21) → Level Shifter → Extron RX
- Extron TX → Level Shifter → ESP32 RX (GPIO20)
- Common RS-232 level shifter: MAX3232

## Getting Started

### Prerequisites

1. **PlatformIO** - Install one of:
   - [VS Code](https://code.visualstudio.com/) with [PlatformIO IDE extension](https://platformio.org/install/ide?install=vscode) (recommended)
   - [PlatformIO Core CLI](https://platformio.org/install/cli)

   **Note:** If using PlatformIO Core CLI, add it to your PATH:
   ```bash
   # Add to ~/.zshrc or ~/.bashrc
   export PATH="$HOME/.platformio/penv/bin:$PATH"
   ```
   Then reload your shell or run `source ~/.zshrc` (or `~/.bashrc`).

2. **USB-C cable** - To connect the ESP32-C3 to your computer

3. **2.4GHz WiFi network** - For web interface access

### Installation

1. **Clone the repository:**
   ```bash
   git clone https://github.com/smudgeface/tink-link-lite.git
   cd tink-link-lite
   ```

2. **Configure triggers (optional):**

   Edit `data/config.json` to map Extron inputs to RetroTINK profiles:
   ```json
   {
       "tink": { "txPin": 1 },
       "extron": { "txPin": 21, "rxPin": 20 },
       "hostname": "tinklink",
       "triggers": [
           { "input": 1, "mode": "SVS", "profile": 1, "name": "NES" },
           { "input": 2, "mode": "SVS", "profile": 2, "name": "SNES" },
           { "input": 3, "mode": "SVS", "profile": 3, "name": "Genesis" },
           { "input": 4, "mode": "SVS", "profile": 4, "name": "PlayStation" }
       ]
   }
   ```

3. **Build and upload:**

   **Using VS Code + PlatformIO:**
   - Open the project folder in VS Code
   - Wait for PlatformIO to initialize (first time downloads toolchain)
   - Click the **checkmark** (✓) in the bottom toolbar to build
   - Click the **right arrow** (→) to upload firmware
   - Run "PlatformIO: Upload Filesystem Image" from command palette (Ctrl/Cmd+Shift+P)

   **Using command line:**
   ```bash
   # Build firmware
   pio run

   # Upload firmware to device
   pio run -t upload

   # Upload filesystem (web files + config)
   pio run -t uploadfs

   # Monitor serial output (optional)
   pio device monitor
   ```

   **Note:** If `pio` is not in your PATH, use the full path:
   ```bash
   ~/.platformio/penv/bin/platformio run -t upload
   ```
   Or add an alias to your shell config:
   ```bash
   alias pio='~/.platformio/penv/bin/platformio'
   ```

4. **Configure WiFi:**

   On first boot (no saved credentials), the device starts in AP mode:
   ```
   ========================================
     TinkLink-Lite v1.0.0
     ESP32-C3 RetroTINK 4K Controller
   ========================================

   [1/6] Initializing configuration... ✓
   [2/6] Initializing RetroTINK UART... ✓
   ...
   No WiFi credentials saved - starting Access Point mode
   ========================================
     Access Point Active
   ========================================
     SSID:     TinkLink-9088B0
     IP:       192.168.1.1
     Security: Open (no password)
   ```

   **To configure WiFi:**
   - Connect to the `TinkLink-XXXXXX` network
   - Browse to `http://192.168.1.1`
   - Click "Scan" to find your network
   - Select your network, enter password, click "Save & Connect"
   - Device will switch to Station mode and connect

5. **Access web interface:**
   - After WiFi configured: `http://tinklink.local` (mDNS)
   - In AP mode: `http://192.168.1.1`
   - Or use the IP address shown in serial output

## Configuration

### Trigger Configuration

Triggers define how Extron input changes map to RetroTINK profile switches.

| Field | Description |
|-------|-------------|
| `input` | Extron input number (1-16) |
| `mode` | `"SVS"` or `"Remote"` |
| `profile` | RetroTINK profile number |
| `name` | Friendly name (shown in web UI) |

**Profile Modes:**
- `SVS` - Sends `SVS NEW INPUT=N\r\n` (SVS profile switching)
- `Remote` - Sends `remote profN\r\n` (remote control emulation)

### WiFi Configuration

WiFi can be configured in three ways:

1. **Access Point Mode (Easiest)** - If no WiFi credentials are saved:
   - Device automatically starts AP mode on boot
   - Connect to `TinkLink-XXXXXX` network (XXXXXX = last 6 chars of MAC address)
   - Browse to `http://192.168.1.1`
   - Use web interface to scan and connect to your network

2. **Web Interface** - If already connected:
   - Navigate to `/config.html`
   - Scan networks, enter credentials, and save

3. **Manual Configuration** - Edit `data/wifi.json` and re-upload filesystem:
   ```json
   {
       "ssid": "YourNetwork",
       "password": "YourPassword",
       "hostname": "tinklink"
   }
   ```

**AP Fallback:** If the device fails to connect after 3 attempts (~60 seconds), it automatically falls back to AP mode for reconfiguration.

## Web Interface

The web interface provides:

| Page | URL | Description |
|------|-----|-------------|
| Status | `/` | Current input, last command, WiFi status, trigger list |
| WiFi Config | `/config.html` | Scan networks, connect, save credentials |
| Debug | `/debug.html` | Send raw commands, simulate input changes, continuous test signals |

### API Endpoints

| Endpoint | Method | Description |
|----------|--------|-------------|
| `/api/status` | GET | JSON status (input, command, WiFi, triggers) |
| `/api/scan` | GET | Scan for WiFi networks |
| `/api/connect` | POST | Connect to network (params: ssid, password) |
| `/api/disconnect` | POST | Disconnect from WiFi |
| `/api/save` | POST | Save WiFi credentials (params: ssid, password) |
| `/api/debug/send` | POST | Send raw command to RetroTINK (param: command) |
| `/api/debug/simulate` | POST | Simulate Extron input change (param: input) |
| `/api/debug/continuous` | POST | Send continuous test signals (param: count) |

## Troubleshooting

### Upload fails / Device not detected

- Try a different USB cable (some are charge-only)
- Check that the device shows up in system (macOS: `ls /dev/cu.usb*`)
- Hold BOOT button while connecting USB, then release after connection

### WiFi won't connect

- **Verify 2.4GHz network** - ESP32-C3 does not support 5GHz
- Check SSID spelling and case (case-sensitive)
- Verify password is correct
- Check serial output for error codes:
  - Status 1: `WL_NO_SSID_AVAIL` - Network not found
  - Status 4: `WL_CONNECT_FAILED` - Wrong password or auth failure
- **Automatic fallback:** After 3 failed attempts (~60 seconds), the device automatically switches to AP mode for reconfiguration

### mDNS not working

- Try accessing by IP address instead
- mDNS may not work on all networks (some routers block it)
- On Windows, install [Bonjour](https://support.apple.com/bonjour)

### RetroTINK not responding

- Verify wiring to GPIO1
- Check that RetroTINK serial is enabled in settings
- Use a logic analyzer to verify 9600 baud signal on GPIO1

### Extron input changes not detected

- Verify RS-232 level shifter is connected correctly
- Check TX/RX are not swapped
- Verify Extron is outputting status messages (some models need configuration)

## Technical Details

### RMT UART Implementation

The RetroTINK serial communication uses the ESP32's RMT (Remote Control) peripheral for precise bit-banging at 9600 baud. This approach:

- Provides accurate timing independent of CPU load (104µs per bit, 0.15% error)
- Encodes bits in pairs to avoid inter-item glitches
- Includes ESP32-C3 workaround for idle level initialization bug
- **Verified with oscilloscope**: Clean UART waveform at 9600 baud

### Memory Usage

```
RAM:   [=         ]  12.6% (41KB / 320KB)
Flash: [=======   ]  68.2% (894KB / 1.3MB)
```

## License

MIT License - see [LICENSE](LICENSE) for details.

## Credits

Based on the original [tink-link](https://github.com/smudgeface/tink-link) MicroPython project.

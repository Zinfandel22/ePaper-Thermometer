# E-Paper Thermometer & Hygrometer (Low-Power)

A battery-powered vertical thermometer with optional hygrometer display, using a 2.9" e-paper display and deep sleep (~14 µA at rest) for extended battery life.

## Features

- **Ultra-low power consumption** (~14 µA in deep sleep)
- **15-minute sampling intervals** with RTC timer wake
- **Button-toggle humidity display** (EXT0 GPIO wake interrupt)
- **Dual-scale temperature display** (°F on left, °C on right)
- **High-precision SHT40 sensor** for temperature and humidity
- **Persistent display mode** via RTC memory across sleep cycles
- **e-Paper hibernation** between refresh cycles
- **Vertical orientation** optimized for traditional thermometer layout

## Hardware

| Component | Model | Interface | Pins |
|-----------|-------|-----------|------|
| **MCU** | Seeed XIAO ESP32S3 | — | — |
| **Sensor** | SHT40 | I2C | D4 (SDA), D5 (SCL) |
| **Display** | 2.9" e-Paper 296×128 | SPI | D1 (BUSY), D2 (RST), D3 (DC), D7 (CS), D8 (CLK), D10 (DIN) |
| **Button** | Momentary switch | GPIO (RTC) | D0 (GPIO1) → GND |
| **Power** | 3.7V LiPo | — | BAT+, BAT— |

### Pin Connections

```
SHT40 (I2C):
  VCC → 3V3
  GND → GND
  SDA → D4 (GPIO5)
  SCL → D5 (GPIO6)

E-Paper Display (SPI):
  VCC → 3V3
  GND → GND
  BUSY → D1 (GPIO2)
  RST → D2 (GPIO3)
  DC → D3 (GPIO4)
  CS → D7 (GPIO44)
  CLK → D8 (GPIO7)
  DIN → D10 (GPIO9)

Button:
  One side → D0 (GPIO1)
  Other side → GND
```

## Software Architecture

### Main Flow

1. **Boot/Wake**: Check wake cause via `esp_sleep_get_wakeup_cause()`
   - `ESP_SLEEP_WAKEUP_EXT0` (button): Toggle `showHumidity` flag
   - `ESP_SLEEP_WAKEUP_TIMER` (15 min): Maintain current display mode
   - Cold boot: Default to temperature display

2. **Sensor Reading**: Single-shot SHT40 high-precision measurement

3. **Display Update**: Render vertical scale with temperature or humidity

4. **Sleep Configuration**:
   - Configure RTC GPIO pull-up on button pin
   - Enable EXT0 wake on GPIO1 (active-low)
   - Enable timer wake (15 minutes = 900 seconds)
   - Enter deep sleep

### Key Files

- **`src/main.cpp`**: Core firmware with sleep/wake logic, sensor reading, display rendering
- **`include/board_config.h`**: Pin definitions and power constants
- **`platformio.ini`**: Project configuration, library dependencies

### Libraries Used

- **Adafruit_SHT4x**: SHT40 sensor driver (1-wire, high precision)
- **GxEPD2**: Universal e-paper display driver (supports 3-color displays)
- **Arduino core**: Built-in Wire (I2C), GPIO, deep sleep APIs

## Display Modes

### Temperature Mode (Default)

- **Left side**: Fahrenheit scale (32–104°F)
  - Tick marks at 32°F, 68°F, 104°F
  - Vertical bar indicator
- **Right side**: Celsius scale (0–40°C)
  - Tick marks at 0°C, 20°C, 40°C
  - Vertical bar indicator
- **Central display**: Current temperature in both scales

### Humidity Mode (Button Toggle)

- **Central scale**: 0–100% relative humidity
  - Tick marks at 0%, 50%, 100%
  - Vertical bar indicator (black fill)
- **Display**: Current humidity percentage

## Power Optimization

### Sleep Current Consumption

| State | Current |
|-------|---------|
| Deep sleep (RTC-only) | ~14 µA |
| MCU active | ~80 mA (at 240 MHz) |
| Sensor idle | <1 µA |
| e-Paper hibernated | <10 µA |
| **Average (15 min cycle)** | ~15–20 µA |

### Battery Life Estimate

- **3000 mAh LiPo**
  - If average consumption = 20 µA
  - Runtime ≈ 3000 mAh / 20 µA ≈ 150,000 hours ≈ **17 years**
  - Practical life: 2–3 years (accounting for circuit inefficiencies, sensor warm-up, display refresh)

## Building and Uploading

### Prerequisites

- **PlatformIO** (VS Code extension or CLI)
- **USB-C cable** for XIAO ESP32S3
- **Drivers** for XIAO ESP32S3 (usually auto-installed)

### Build

```bash
# From project root
pio run -e seeed_xiao_esp32s3
```

### Upload

```bash
# Auto-detect serial port
pio run -e seeed_xiao_esp32s3 -t upload

# Or specify port explicitly
pio run -e seeed_xiao_esp32s3 -t upload --upload-port COM3
```

### Monitor Serial Output

```bash
pio device monitor
```

Output example:
```
=== E-Paper Thermometer/Hygrometer Starting ===
SHT40 sensor initialized successfully
Woke up by timer (15 min interval)
Temperature: 22.45°C
Humidity: 42.30%
Entering deep sleep for 15 minutes...
```

## Troubleshooting

### Sensor Not Detected

```
ERROR: Could not find SHT40 sensor!
```

**Check:**
- I2C wiring (SDA/SCL, power, ground)
- Pull-up resistors on I2C bus (typically 4.7 kΩ)
- Sensor address: 0x44 (default)

### Display Not Updating

**Check:**
- SPI wiring (CLK, DIN, CS, DC, RST, BUSY)
- Reset sequence (should see "firstPage" in serial output)
- Display power (3V3 rail)

### Battery Not Lasting

**Reduce display refresh rate:**
- Increase `SLEEP_INTERVAL_SEC` in `board_config.h` (e.g., 30 minutes)

**Reduce sensor precision:**
- Change `sht4.setPrecision(SHT4X_MEDIUM_PRECISION)` in `main.cpp`

### Button Not Waking

**Check:**
- GPIO1 continuity to GND when pressed
- RTC GPIO configuration enabled (should be automatic)
- Try longer button press (~1 second)

## Development Notes

### RTC Memory Persistence

Variables declared with `RTC_DATA_ATTR` survive deep sleep:

```c
RTC_DATA_ATTR bool showHumidity = false;  // Persists across sleep
bool tempVar = false;                      // Lost on sleep
```

### Display Refresh Time

E-paper full refresh: ~13–15 seconds (3-color mode)
Partial update available but not used to avoid complexity.

### Future Enhancements

- [ ] Partial display updates (faster refresh)
- [ ] WiFi sync to NTP for clock display
- [ ] Data logging to SPIFFS or SD card
- [ ] Multiple custom scales (medical, industrial)
- [ ] LED indicator for low battery
- [ ] Bluetooth connectivity (optional)

## References

- [Seeed XIAO ESP32S3 Docs](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/)
- [SHT40 Datasheet](https://sensirion.com/sht4x/)
- [GxEPD2 Library](https://github.com/ZinggJM/GxEPD2)
- [ESP32 Deep Sleep API](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/system/sleep_modes.html)

## License

MIT License

## Author

Copilot

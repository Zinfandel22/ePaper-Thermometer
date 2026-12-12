# E-Paper Thermometer & Hygrometer - Project Overview

## Project Summary

A **battery-powered, low-power e-paper thermometer** with optional hygrometer display using a Seeed Studio XIAO ESP32S3 microcontroller. The device sleeps at ~14 µA between measurements, taking readings every 15 minutes and toggling between temperature and humidity displays via a button press.

### Key Features
- ✅ Ultra-low power (~14 µA in deep sleep)
- ✅ 15-minute sampling intervals
- ✅ Button-toggle between temperature and humidity modes
- ✅ Dual-scale temperature display (°F and °C)
- ✅ Persistent display mode via RTC memory
- ✅ Estimated 2-3 year battery life on 3000 mAh LiPo

---

## Hardware Connections

### Component List
| Component | Model | Interface | Qty |
|-----------|-------|-----------|-----|
| **MCU** | Seeed XIAO ESP32S3 | — | 1 |
| **Sensor** | SHT40 (I2C) | I2C | 1 |
| **Display** | 2.9" e-Paper 296×128 | SPI | 1 |
| **Button** | Momentary Switch | GPIO (RTC) | 1 |
| **Power** | 3.7V LiPo Battery | — | 1 |

---

## Pinout Diagram

```
┌─────────────────────────────────────────────────────────────┐
│          Seeed XIAO ESP32S3 (Top View)                      │
├─────────────────────────────────────────────────────────────┤
│                                                              │
│  5V  GND  5V  3V3  3V3  GND                     USB-C        │
│  │   │    │   │    │    │                        │          │
│  ├───┼────┼───┼────┼────┼────────────────────────┤          │
│  │                                                 │          │
│  │  D0  D1  D2  D3  D4  D5  D6  D7  D8  D9  D10 │          │
│  ├────┬───┬───┬───┬───┬───┬───┬───┬───┬───┬────┤          │
│  │    │   │   │   │   │   │   │   │   │   │    │          │
│  │                                                 │          │
│  ├────┴───┴───┴───┴───┴───┴───┴───┴───┴───┴────┤          │
│  │   GPIO1 GPIO2 GPIO3 GPIO4 GPIO5 GPIO6        │          │
│  │                                                 │          │
│  └─────────────────────────────────────────────────┘          │
│                                                              │
│  3V3  GND  RST  BOOT  BAT+  BAT-                            │
└─────────────────────────────────────────────────────────────┘
```

---

## Connection Diagram

### **1. SHT40 Sensor (I2C) - 4 Pins**
```
SHT40 Module
├─ VCC      → XIAO 3V3 (3.3V power)
├─ GND      → XIAO GND (ground)
├─ SDA      → XIAO D4 (GPIO5)  [I2C data]
└─ SCL      → XIAO D5 (GPIO6)  [I2C clock]
```

### **2. E-Paper Display (SPI) - 6 Pins + Power**
```
2.9" E-Paper Display (296×128)
├─ VCC      → XIAO 3V3 (3.3V power)
├─ GND      → XIAO GND (ground)
├─ BUSY     → XIAO D1 (GPIO2)   [busy signal]
├─ RST      → XIAO D2 (GPIO3)   [reset]
├─ DC       → XIAO D3 (GPIO4)   [data/command]
├─ CS       → XIAO D7 (GPIO44)  [chip select]
├─ CLK      → XIAO D8 (GPIO7)   [SPI clock]
└─ DIN      → XIAO D10 (GPIO9)  [SPI MOSI]
```

### **3. Button (Wake Interrupt) - 2 Pins**
```
Momentary Push Button
├─ One side → XIAO D0 (GPIO1)  [RTC-capable GPIO]
└─ Other side → XIAO GND       [ground]
   
   [Push button pulls GPIO1 low when pressed]
```

### **4. Battery - 2 Pins**
```
3.7V LiPo Battery
├─ Positive → XIAO BAT+ (charging pad)
└─ Negative → XIAO BAT-  (charging pad)

   [Optional: Charge via USB-C on XIAO]
```

---

## Wiring Summary Table

| Component | Pin Name | XIAO GPIO | Function |
|-----------|----------|-----------|----------|
| **SHT40** | VCC | 3V3 | Power |
| | GND | GND | Ground |
| | SDA | D4 (GPIO5) | I2C Data |
| | SCL | D5 (GPIO6) | I2C Clock |
| **E-Paper** | VCC | 3V3 | Power |
| | GND | GND | Ground |
| | BUSY | D1 (GPIO2) | Busy signal |
| | RST | D2 (GPIO3) | Reset |
| | DC | D3 (GPIO4) | Data/Command |
| | CS | D7 (GPIO44) | Chip Select |
| | CLK | D8 (GPIO7) | SPI Clock |
| | DIN | D10 (GPIO9) | SPI MOSI |
| **Button** | — | D0 (GPIO1) | Wake Interrupt |
| | — | GND | Ground |
| **Battery** | — | BAT+ | +3.7V |
| | — | BAT- | Ground |

---

## Power Rails

```
Power Distribution
─────────────────

3V3 Rail (from XIAO 3V3 output):
├─ SHT40 VCC
└─ E-Paper VCC

GND Rail (from XIAO GND):
├─ SHT40 GND
├─ E-Paper GND
└─ Button (other side)

Battery (3.7V LiPo):
├─ Charges via USB-C (XIAO onboard charger)
└─ Supplies power to XIAO BAT+/BAT-
```

---

## Display Modes

### **Temperature Mode (Default)**
```
┌──────────────────────────────┐
│      TEMPERATURE              │
│                              │
│    72.5°F    |    22.5°C     │
│              |               │
│  32°F ───    |    ───  0°C   │
│        │     │     │         │
│        │  ▓▓▓│     │         │
│        │  ▓▓▓│     │         │
│  68°F ───    |    ───  20°C  │
│        │     │     │         │
│        │     │     │         │
│        │     │     │         │
│ 104°F ───    |    ───  40°C  │
│              |               │
└──────────────────────────────┘
  Left: °F Scale    Center Bar
  Right: °C Scale
```

### **Humidity Mode (Button Toggle)**
```
┌──────────────────────────────┐
│        HUMIDITY               │
│                              │
│           42.3%              │
│                              │
│    0% ────────               │
│        │                     │
│        │                     │
│    50% ────▓▓▓               │
│        │   ▓▓▓               │
│        │   ▓▓▓               │
│        │                     │
│   100% ────────               │
│                              │
└──────────────────────────────┘
  Center: 0-100% RH scale
  Bar indicates current humidity
```

---

## Power Budget

| State | Current | Duration |
|-------|---------|----------|
| Deep Sleep (RTC only) | ~14 µA | 15 minutes |
| Active (read + display) | ~80 mA | ~15 seconds |
| **Average** | ~20 µA | — |

**Battery Life Estimate (3000 mAh LiPo):**
- Theoretical: 3000 mAh / 20 µA ≈ 150,000 hours ≈ 17 years
- Practical: 2–3 years (accounting for circuit inefficiencies and aging)

---

## Software Workflow

```
Boot/Wake
    ↓
Check Wake Cause
    ├─ GPIO1 Button (EXT0) → Toggle showHumidity flag
    └─ Timer (15 min) → Keep current mode
    ↓
Initialize I2C + SPI
    ↓
Read SHT40 Sensor
    ├─ Temperature (°C)
    └─ Humidity (% RH)
    ↓
Render Display
    ├─ If showHumidity = true  → Humidity mode
    └─ If showHumidity = false → Temperature mode
    ↓
E-Paper Hibernation
    ↓
Configure RTC GPIO + Deep Sleep
    ├─ GPIO1 wake on button press
    └─ Timer wake every 15 minutes
    ↓
esp_deep_sleep_start()
    ↓
[Repeat cycle]
```

---

## Quick Reference: GPIO Mapping

| XIAO Pin | GPIO # | Function | Purpose |
|----------|--------|----------|---------|
| D0 | GPIO1 | Input (RTC) | Button interrupt |
| D1 | GPIO2 | Output (SPI) | Display BUSY |
| D2 | GPIO3 | Output (SPI) | Display RST |
| D3 | GPIO4 | Output (SPI) | Display DC |
| D4 | GPIO5 | I2C (SDA) | Sensor data |
| D5 | GPIO6 | I2C (SCL) | Sensor clock |
| D7 | GPIO44 | Output (SPI) | Display CS |
| D8 | GPIO7 | Output (SPI) | Display CLK |
| D10 | GPIO9 | Output (SPI) | Display DIN |

---

## Assembly Notes

1. **Button Placement**: Mount D0-to-GND button in an accessible location (e.g., top of enclosure)
2. **I2C Pull-ups**: SHT40 bus may need 4.7kΩ pull-up resistors if sensor doesn't work
3. **Display Orientation**: Set `setRotation(1)` or `setRotation(3)` for vertical layout
4. **Enclosure**: Design around 296×128 display dimensions (68.5mm × 29mm)
5. **Antenna Clearance**: Keep WiFi antenna area free (not applicable here—no WiFi)

---

## Files
- **Firmware**: [`src/main.cpp`](../src/main.cpp)
- **Configuration**: [`include/board_config.h`](../include/board_config.h)
- **Full Documentation**: [`README.md`](../README.md)

# SONAR-Integrity v2 | Bill of Materials (BOM)

## Summary
**Total Components:** 25+ items
**Estimated Cost:** €45–70 (USD $50–80)
**Assembly Time:** 3–4 hours (with soldering)
**PCB Size:** 120×80 mm (custom double-sided FR4)

---

## Core Microcontroller & Sensors

### Microcontroller Unit
| Qty | Part | Description | Supplier | Price (EUR) | Notes |
|-----|------|-------------|----------|------------|-------|
| 1 | ESP32-S3-DevKit-C-1 | 32-bit MCU, 384KB SRAM, Wifi/BLE | Espressif / Aliexpress | €12–18 | Or "DevKit-U" variant |

### Audio Sensing
| Qty | Part | Description | Supplier | Price | Notes |
|-----|------|-------------|----------|--------|-------|
| 1 | INMP441 | MEMS I2S microphone | InvenSense / Digikey | €8–12 | High SNR, I2S interface |

### Environmental Sensing
| Qty | Part | Description | Supplier | Price | Notes |
|-----|------|-------------|----------|--------|-------|
| 1 | BME280 | T/H/P sensor | Bosch / Aliexpress | €3–5 | I2C address 0x76 |
| 1 | MQ135 | VOC / air quality sensor | Winsen / Aliexpress | €4–6 | **Requires voltage divider** |

### Voltage Divider (for MQ135)
| Qty | Part | Value | Supplier | Price | Tolerance |
|-----|------|-------|----------|-------|-----------|
| 2 | Resistor | 10kΩ, 20kΩ | Any | €0.01 | 1/4W, 5% |

---

## Control & Actuation

### Lock Actuator
| Qty | Part | Description | Supplier | Price | Notes |
|-----|------|-------------|----------|--------|-------|
| 1 | SG90 | 9g servo motor | Tower Pro / Aliexpress | €2–3 | 180° rotation, 50 Hz |

### Status Indicators
| Qty | Part | Description | Supplier | Price | Notes |
|-----|------|-------------|----------|--------|-------|
| 8 | WS2812B | RGB LED (5mm through-hole) | Adafruit / Aliexpress | €0.3–0.5 ea | **8 individual, not ring** |
| 1 | Resistor | 330Ω (GPIO 4 series) | Any | €0.01 | 1/4W, for LED signal line |

**LED Power Considerations:**
- Max brightness per LED: 255 (full white = 20mA)
- 8× LEDs @ 50% brightness ≈ 80mA (acceptable from 5V supply)
- For full brightness, use dedicated 5A supply (not USB)

---

## Communication Module

### 4G LTE / GSM
| Qty | Part | Description | Supplier | Price | Notes |
|-----|------|-------------|----------|--------|-------|
| 1 | SIM7600G **OR** EC21 **OR** EC25 | LTE CAT-M module | Simcom / Quectel | €20–30 | 115200 baud UART |
| 1 | Micro SIM Card | 2G/LTE data plan | Local carrier | €5–10 | PIN-free recommended |

**Module Comparison:**
| Module | Bands | Latency | Power | Notes |
|--------|-------|---------|-------|-------|
| SIM7600G | 2G/3G/4G (global) | 5–10s connect | 500mA peak | Most compatible |
| EC21 | 4G LTE (US/Asia) | 3–5s connect | 400mA peak | Lower power |
| EC25 | 4G LTE (US/Americas) | 3–5s connect | 400mA peak | Regional |

---

## Passive Components & Connectors

### Capacitors
| Qty | Part | Value | Supplier | Price | Purpose |
|-----|------|-------|----------|-------|---------|
| 1 | Capacitor | 100µF/16V | Any | €0.10 | Servo 5V supply smoothing |
| 2 | Capacitor | 10µF/16V | Any | €0.10 | I2C pull-up filtering |
| 1 | Capacitor | 1000µF/16V | Any | €0.50 | LED supply bulk decoupling |

### Resistors (1/4W, 5% tolerance)
| Value | Qty | Purpose |
|-------|-----|---------|
| 10kΩ | 1 | MQ135 voltage divider (R1) |
| 20kΩ | 1 | MQ135 voltage divider (R2) |
| 330Ω | 1 | LED data line series (GPIO 4) |

### Connectors
| Qty | Part | Description | Price | Notes |
|-----|------|-------------|-------|-------|
| 4 | JST PH 2.0 | 2-pin connectors | €0.20 ea | Power distribution |
| 2 | JST PH 2.0 | 3-pin connectors | €0.25 ea | Servo + I2C expansion |
| 1 | USB-C | Breakout / USB host | €1–2 | For ESP32-S3 power |

---

## Mechanical & Assembly

### Enclosure & Mounting
| Qty | Part | Description | Supplier | Price | Notes |
|-----|------|-------------|----------|--------|-------|
| 1 | Enclosure | 120×80×60mm plastic | 3D printed or Bopla | €5–15 | Custom drill pattern |
| 8 | LED Mount | 5mm through-hole clips | Aliexpress | €0.05 ea | Holds individual LEDs |
| 2 | Rubber grommet | 5mm OD (INMP441 isolators) | Aliexpress | €0.10 | Acoustic isolation |
| 4 | M3 standoff | Nylon (PCB mounting) | Aliexpress | €0.10 ea | 15mm height |
| 16 | M3 screw | M3×6 socket head (nylon) | Any | €0.05 ea | Stainless preferred |

---

## Sourcing Guide

### Recommended Suppliers
| Supplier | Lead Time | Reliability |
|----------|-----------|------------|
| **Aliexpress** | 10–30 days | ⭐⭐⭐⭐ (verified sellers) |
| **Digikey** | 2–5 days | ⭐⭐⭐⭐⭐ (premium) |
| **LCSC** | 3–7 days | ⭐⭐⭐⭐ (parts + assembly) |

### Common Mistakes to Avoid
- ❌ Ordering BME680 instead of BME280 (different chip)
- ❌ Forgetting MQ135 voltage divider (5V→3.3V with 10k/20k)
- ❌ Buying 12-LED ring instead of 8 individual LEDs
- ❌ Powering GSM module from USB alone (need dedicated 5V supply)

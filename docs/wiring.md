# SONAR-Integrity v2 | Complete Wiring Guide

## Overview
ESP32-S3 integrates acoustic ML, environmental sensing, and lock control. All I2C/SPI devices share a single bus; careful pin assignment prevents conflicts.

---

## Pin Assignments (ESP32-S3)

### I2S Audio (INMP441 microphone)
| Signal  | GPIO | INMP441 Pin | Note |
|---------|------|-------------|------|
| SCK     | 14   | CLK         | 44.1 kHz bit clock |
| WS      | 15   | WS          | Word select (L/R) |
| SD      | 32   | SD          | Serial data input |
| GND     | GND  | GND         | Reference |
| 3.3V    | 3V3  | VCC         | Power |

**I2S Configuration:**
- 44.1 kHz sample rate, 32-bit per sample (left channel only)
- Interrupt-driven DMA (4× 256-sample buffers)
- No external oscillator; uses ESP32 internal PLL

---

### I2C Sensors (BME280, optional BMP280)
| Signal  | GPIO | Part      | Note |
|---------|------|-----------|------|
| SDA     | 21   | BME280(0x76)<br>BMP280(0x77) | 400 kHz I2C |
| SCL     | 22   | BME280/BMP280 | Pull-ups built-in |
| GND     | GND  | Both sensors | Ground |
| 3.3V    | 3V3  | Both sensors | Power |

**BME280 I2C Address:**
- Default: **0x76** (V2 board) — CSB pin pulled LOW
- Alternate: 0x77 (CSB pin pulled HIGH)
- Firmware tries 0x76 first; falls back to 0x77

**I2C Configuration:**
- 400 kHz (standard mode; no need for 1 MHz)
- No external pull-ups required (BME280 has integrated 10 kΩ)

---

### MQ135 Gas Sensor (Air Quality / VOC Detection)
⚠️ **CRITICAL:** MQ135 requires **voltage divider**; do NOT connect directly to ADC!

| Connection | Value | Note |
|-----------|-------|------|
| Vcc       | +5V   | Supply voltage (heater + electrodes) |
| GND       | GND   | Ground |
| AOUT      | See divider | Raw analog output (0–5V) |

**Voltage Divider Circuit:**
```
MQ135 AOUT
    │
    └─── [R1: 10 kΩ] ───┬─── [R2: 20 kΩ] ──→ GND
                        │
                        └─→ GPIO 34 (ADC1_CH6)
```

**Calculation:**
- Max input: 5V
- Output voltage: V_out = 5V × (20kΩ / (10kΩ + 20kΩ)) = **3.33V** ✓ Safe for ESP32

**Expected ADC Readings (12-bit):**
- Clean air: **1100–1500 counts** (0.9–1.2V after divider)
- Air freshener spray: **200–500 counts** (sharp drop as sensor detects gases)
- Solvent vapors: **100–300 counts**
- No sensor (open): **~4095 counts** (3.3V rail)

**Calibration:**
```
Baseline = average of 60 readings in clean air
VOC_drop = (baseline - current) / baseline × 100%
Alert threshold: VOC_drop > 40%
```

---

### Controls & Actuators
| Device  | GPIO | Signal    | Type  | Note |
|---------|------|-----------|-------|------|
| Servo   | 13   | PWM       | GPIO  | 50 Hz, 0°=unlocked, 90°=locked |
| LEDs    | 4    | DIN (data)| GPIO  | 8× WS2812B individual LEDs, serial protocol |

**Servo Wiring:**
- Brown/Black → GND
- Red → +5V (via separate 5V supply if current >500mA)
- Orange/Yellow → GPIO 13
- Use 100µF capacitor across 5V supply; 330Ω resistor on GPIO 13 signal line

**LED Chain (8× WS2812B):**
- 5V → VCC (each LED)
- GND → GND (common)
- GPIO 4 → DIN (first LED only); chain output to input
- Max brightness: 255; typical max per LED = 80 (60mA @ full white)
- **DO NOT exceed 8× 20mA = 160mA total** without separate 5V supply

---

### GSM / 4G LTE Module
| Signal  | GPIO | Module Pin | Note |
|---------|------|------------|------|
| RX      | 16   | TX         | Incoming serial data |
| TX      | 17   | RX         | Outgoing serial data |
| GND     | GND  | GND        | Ground |
| 5V      | VIN  | VCC        | Must use dedicated 5V supply (500mA+) |
| GND     | GND  | GND        | Common return |

**UART Configuration:**
- 115200 baud, 8N1
- Hardware flow control disabled
- Typical module: SIM7600G, EC21, or A7670C

**SIM Card:**
- Insert into module SIM slot (micro-SIM)
- Verify PIN-free mode or disable PIN in settings

**Serial Commands (example):**
```
AT                   → Test connection
AT+CMGF=1            → Text mode (SMS)
AT+CMGS="+91xxxxxxxx" → Send SMS to number
(message text)
Ctrl+Z               → Send
```

---

## Mechanical Assembly

### PCB Mounting
- Attach servo to lock mechanism (0° = unlock, 90° = lock)
- Route I2S wires away from servo power lines (noise immunity)
- Use ferrite clamp on UART TX line if GSM causes audio noise

### Hole Pattern for 8× LEDs
**Through-hole 5mm LEDs in 2×4 grid:**
```
[LED0]  [LED1]  [LED2]  [LED3]
[LED4]  [LED5]  [LED6]  [LED7]

Spacing: 15mm between centers
Mounting: Panel-mount clips or solder to front PCB
```

### Microphone (INMP441)
- Position on bottom edge facing inward (acoustic funnel optional)
- Avoid direct contact with metal; use rubber isolators
- Keep away from 4G module antenna (>10cm spacing)

---

## Component Bill of Materials (v2 Specific)

| Qty | Part | Value/Model | Supplier | Notes |
|-----|------|-------------|----------|-------|
| 1 | Microcontroller | ESP32-S3-DevKit | Espressif | 41-pin, 384 KB SRAM |
| 1 | Microphone | INMP441 | InvenSense | I2S + analog output |
| 1 | Pressure/Temp | BME280 | Bosch | I2C (0x76 default) |
| 1 | Gas Sensor | MQ135 | Zhengzhou Winsen | Heater + electrodes |
| 2 | Resistor | 10kΩ, 20kΩ | Any | 1/4W, 5% tolerance (MQ135 divider) |
| 1 | Servo | SG90 9g | Tower Pro | 50 Hz, 180° rotation |
| 8 | LED | WS2812B 5mm | Adafruit | Programmable RGB |
| 1 | GSM Module | SIM7600G *or* EC21 | Simcom/Quectel | LTE CAT-M / 2G fallback |
| 1 | SIM Card | Micro | Any | PIN-free, 2G/LTE coverage |
| 1 | LCD (Optional) | 16×2 I2C | Display diagnostics | |
| 1 | Enclosure | Plastic/Metal | 3D printed | 120×80×60 mm |

---

## Testing Checklist

### Before Full Assembly
- [ ] I2S audio captures at 44.1 kHz (observe FFT in Serial Monitor)
- [ ] BME280 reads T/H/P (Serial console shows values <60°C, 0–100%)
- [ ] MQ135 ADC: **1100–1500 counts in clean air** (spray air freshener to verify drop)
- [ ] Servo responds to PWM (0° to 90° rotation observed)
- [ ] 8 LEDs light individually (each test sequence in neopixel_test.ino)
- [ ] GSM module responds to AT commands (Echo visible on serial)

### Before Deployment
- [ ] All sensor baselines recorded
- [ ] SMS delivered to phone number on first test
- [ ] Model inference latency <10ms
- [ ] 8-hour runtime on battery verified (if applicable)

---

## Troubleshooting

### "BME280 not found"
1. Check SCL/SDA continuity to GPIO 21/22
2. Measure 3.3V on VCC pin
3. Try both I2C addresses (0x76 and 0x77)
4. Look for solder bridges between I2C pins

### MQ135 ADC reads 4095 (max) or 0 (min)
1. **4095 always:** MQ135 AOUT not connected to GPIO 34
2. **0 always:** Voltage divider inverted (GPIO pin going to 10kΩ, not junction)
3. **No variation:** Heater not powered (measure 5V across Vcc/GND)

### "Servo not moving"
1. Verify GPIO 13 has 50 Hz PWM (0–2ms pulse width)
2. Check servo ground is common to ESP32 GND
3. Try external 5V supply if USB bus current too low

### Noisy audio after adding GSM
1. Move GSM antenna away from INMP441
2. Add ferrite clamp to UART TX line
3. Use shielded twisted pair for RX/TX if distance >1m

---

## Power Distribution

**Recommended Supply Architecture:**
```
+5V USB / Wall Adapter (minimum 2A)
  ├─→ ESP32-S3 USB (handles 500mA)
  ├─→ INMP441 (10mA)
  ├─→ BME280 (1mA)
  ├─→ GSM Module ──→ 5V, 500mA minimum dedicated supply
  └─→ Servo + 8× LEDs ──→ 5V, separate supply if >500mA total

Common GND across all supplies!
```

**Do NOT use USB alone for GSM module** — voltage sag will cause random disconnects.

---

## References
- INMP441 Datasheet: https://invensense.tdk.com/products/audio/inmp441/
- BME280 Datasheet: https://www.bosch-sensortec.com/products/environmental-sensors/humidity-sensors-bme280/
- MQ135 Datasheet: http://www.zhengdaohai.cn/q/q102/q102.html
- WS2812B Datasheet: https://cdn-shop.adafruit.com/datasheets/ws2812.pdf
- ESP32-S3 Technical Reference: https://docs.espressif.com/projects/esp-idf/en/release-v4.4/esp32s3/

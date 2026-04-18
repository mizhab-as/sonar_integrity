# SONAR-Integrity v2 | Tuning & Calibration Guide

## Overview
SONAR v2 uses **TinyML inference** (trained CNN model) + **VOC anomaly detection** (temperature-compensated MQ135). Compared to v1's rule-based approach, calibration focuses on sensor baselines and confidence thresholds.

---

## 1. Initial Setup (First Power-On)

### BME280 Calibration
- Automatic at startup (reads offset from chip ROM)
- Verify readings: Temperature should match room; humidity 20–70% expected
- If reads consistently off by >2°C, check I2C pull-ups (wire may be too long)

### MQ135 Baseline (Critical!)
- **Duration:** 60 seconds after boot
- **LED Status:** Blue blinking (calibrating)
- **Action:** Keep unit in **clean air** (no sprays, cooking smells, traffic exhaust)
  - If calibrating indoors, open windows momentarily
  - Avoid air freshener / sanitizer within 5m
- **Baseline Value:** Should settle to **1200–1400 ADC counts** (0.98–1.14V after divider)
- **If baseline reads:**
  - **50–200:** Sensor heater not powered (check 5V supply) or divider backwards
  - **3000–4095:** Sensor not connected or AOUT pin floating
  - **Edit:** If in fundamentally dirty environment, accept higher baseline; adjust VOC_DROP_PCT accordingly

### TensorFlow Lite Model Loading
- Serial output should show: `[AI] Loading model...`
- Inference latency should be **3–5ms** per 256-sample window
- If latency >10ms, check for clock conflicts with WiFi/BLE (disable via menuconfig)

---

## 2. Acoustic Model Tuning (MODEL_CONF)

The CNN outputs **3 confidence scores:** NORMAL, PRYING, SOS_KNOCK. Default threshold: **0.85** (85% confidence).

### Adjusting for Your Environment

**In quiet environments (car, office, home):**
- Use **MODEL_CONF = 0.85–0.90** (conservative; fewer false positives)
- Serial output: `[AI] SOS_KNOCK conf=0.89` → triggers alert

**In noisy environments (factory, workshop, street):**
- Reduce to **MODEL_CONF = 0.75–0.80** (responsive; catches weak signals)
- Trade-off: More false positives on acoustic interference

**Tuning Process:**
1. Edit `sonar_integrity.ino` line ~25:
   ```cpp
   #define MODEL_CONF 0.85f // Increase to 0.90 for less sensitivity
   ```
2. Recompile and upload
3. Observe **[AI] class conf=X.XX** lines in Serial Monitor
4. Trigger each threat class manually:
   - **SOS:** Knock 3× rapidly on device surface
   - **PRYING:** Scrape surface with metal tool
   - **NORMAL:** Run servo/beep sounds
5. If alert fires unexpectedly, increase MODEL_CONF; if no alert on threats, decrease

---

## 3. VOC (Gas) Anomaly Tuning (VOC_DROP_PCT)

Detects sudden drops in air quality (e.g., spray attack, chemical exposure).

### Baseline Reminder
- After 60-second calibration, `gasBaseline` is stored in RAM
- **Critical:** Baseline is lost on reboot; always recalibrate in clean air

### Threshold Configuration

**Default:** `VOC_DROP_PCT = 40.0f` (40% drop from baseline triggers alert)

**In sealed/clean rooms (home, office, museum):**
- **40–50%** (baseline setting)
- Air freshener spray easily detected (+300 counts → ~80% drop from 1300 baseline)

**In ventilated spaces (workshop, outdoor kiosk):**
- **50–60%** (higher tolerance for dust/wind contamination)
- Avoids false alerts from traffic exhaust or industrial fumes

**In suspect environments (high-humidity, strong odors):**
- **25–35%** (lower threshold; any unusual change triggers)
- Risk of false positives; recommend pairing with PRYING acoustic signature

### Tuning Procedure

1. Edit `sonar_integrity.ino` line ~30:
   ```cpp
   #define VOC_DROP_PCT 40.0f
   ```

2. Recompile, upload, and **wait for 60-second calibration**

3. Open Serial Monitor (115200 baud); look for:
   ```
   [GAS] raw=1350.0 drop=0.0%   // Baseline set
   ```

4. **Test 1: Normal operation** (leave for 2 minutes)
   - Should see only 0–10% fluctuation
   ```
   [GAS] raw=1340.0 drop=0.7%
   [GAS] raw=1360.0 drop=-0.7%
   ```

5. **Test 2: Spray air freshener nearby** (not directly at sensor)
   ```
   [GAS] raw=300.0 drop=77.7%     // ← Triggers alert if VOC_DROP_PCT=40
   ```

6. **Adjust if needed:**
   - **Fired false alert on Test 1?** → Increase VOC_DROP_PCT to 50–60
   - **Didn't fire on Test 2?** → Decrease VOC_DROP_PCT to 25–35

---

## 4. SMS Alert Cooldown (SMS_COOLDOWN)

**Default:** `60000UL` (60 seconds)

After sending an alert SMS, the device ignores new alerts for 60 seconds. Prevents spam to user's phone.

### Adjustment
- Increase to **120000UL** (2 min) for noisy environments
- Decrease to **30000UL** (30 sec) for high-security deployments
- **Never set to 0** (depletes SIM data + annoys operator)

---

## 5. Knock Accumulation (knockCount Threshold)

The device counts **3 rapid SOS knocks** (within 2 seconds) before sending SMS.

### Current Logic
```cpp
if(cls==2 && top>MODEL_CONF){        // SOS_KNOCK class above threshold
  if(now-lastKnock<2000) knockCount++;
  else knockCount=1;
}
if(knockCount>=3) alertSMS("SOS");    // Alert after 3rd knock
```

### Tuning
To change from 3 to 5 knocks:
```cpp
if(knockCount>=5) alertSMS("SOS");    // Alert on 5th knock
```

---

## 6. Temperature Compensation (MQ135)

The MQ135 sensor output drifts ~+0.5% per °C increase from 25°C baseline.

### Current Compensation
```cpp
float compensatedGas(){
  float raw = analogRead(MQ135_PIN);
  // Linear model: 0.5% per °C
  return raw * (1.0f + 0.005f * (bmeTemp - 25.0f));
}
```

**Example:**
- Baseline at 25°C: raw ADC = 1300
- Room warms to 35°C: raw ADC still 1300, but compensated value = 1300 × 1.05 = 1365
- This artificial increase prevents false alarms due to temperature drift

### If Readings Unstable
1. Check BME280 is reading temperature correctly
2. Verify MQ135 heater is stable (allow 60+ seconds warm-up)
3. If drifting wildly, MQ135 may be defective (replace)

---

## 7. I2C Device Addressing

**BME280 Address Selection:**
- **0x76** (default): CSB pin pulled LOW
- **0x77** (alternate): CSB pin pulled HIGH

If firmware fails to detect BME280:
```
Attempting I2C address 0x76...
Failed @ 0x76, trying 0x77...
OK: BME280 detected
```

The code tries 0x76 first, then falls back to 0x77. If both fail, check:
1. I2C wiring (SDA=GPIO21, SCL=GPIO22)
2. Pull-up resistors (should be built-in, but verify with multimeter)
3. Solder bridges on PCB
4. Chip variant (confirm it's BME280, not BME680)

---

## 8. Validation Checklist

Before deployment, perform this checklist:

- [ ] **MQ135 Baseline:** 1200–1400 counts in clean air (blue LED during 60s calibration)
- [ ] **VOC Sensitivity:** Air freshener spray triggers alert within 30 seconds
- [ ] **SOS Knock:** 3 rapid knocks on device surface trigger SMS
- [ ] **PRYING Alert:** Scraping metal tool on case triggers SMS
- [ ] **Servo Lock:** Immediate rotation to 90° (locked) after VOC anomaly
- [ ] **LED Status:** All 8 LEDs light individually in test (power-on self-check)
- [ ] **GSM Module:** AT+CMGS SMS sends to phone number within 5 seconds
- [ ] **Model Inference:** Serial shows `[AI] NORMAL/PRYING/SOS_KNOCK` every 200ms
- [ ] **No False Alerts:** Leave running for 1 hour in normal operation; zero spurious SMS
- [ ] **Humidity Stability:** BME280 T/H readings drift <2°C/<10% over 10 minutes

---

## 9. Field Troubleshooting

### Symptom: Constant "VOC anomaly" SMS
**Cause:** Baseline set in dirty environment (workshop, kitchen)
**Fix:** Reboot in clean air; wait full 60 seconds for recalibration

### Symptom: No response to air freshener
**Cause:** VOC_DROP_PCT too high OR MQ135 heater not powered
**Fix:** 1) Decrease VOC_DROP_PCT to 30; 2) Verify 5V on MQ135 Vcc pin

### Symptom: Servo locked after boot, won't unlock
**Cause:** Gasoline/fume vapor detected during calibration
**Fix:** Move device away from fumes; power-cycle to recalibrate

### Symptom: "SOS_KNOCK" alerts on every sound
**Cause:** MODEL_CONF too low (oversensitive)
**Fix:** Increase MODEL_CONF to 0.90 in firmware

---

## Parameter Summary Table

| Parameter | Default | Min–Max | Adjust For |
|-----------|---------|---------|-----------|
| MODEL_CONF | 0.85 | 0.70–0.95 | Noise level / sensitivity |
| VOC_DROP_PCT | 40.0 | 25–60 | Air QUALITY baseline |
| SMS_COOLDOWN | 60000 ms | 30k–180k | SMS frequency |
| Knock Count | 3 | 2–5 | Accidental vs. intentional |
| Baseline Duration | 60000 ms | — | (Fixed at boot) |

---

## Advanced: Retraining the Model

If the default 3-class CNN doesn't match your use case (e.g., very specific mechanical signature), retrain:

1. Collect **700+ balanced audio clips** (300 NORMAL, 200 PRYING, 200 SOS_KNOCK) in your environment
2. Use the training pipeline in `/docs/training_pipeline.py`
3. Convert to int8-quantized TFLite model
4. Export as `sonar_model.h` via xxd
5. Recompile firmware; update `sonar_model.h` in sketch folder

See [Edge Impulse Guide](edge_impulse_tinyml.md) for full steps.
- PRY_CONFIRM_WINDOWS: consecutive prying windows required before alert.
- MECH_CONFIRM_WINDOWS: consecutive mechanical windows required before alert.
- TRANSIT_CONFIRM_WINDOWS: consecutive transit windows required before alert.
- SMS_COOLDOWN: minimum milliseconds between SMS alerts.

## Suggested Debug Log Fields
- Frequency and amplitude values from classifySound()
- VOC drop percentage and locked state
- Final event class, confidence, and source (rules or tinyml)

## TinyML Fusion Tuning
- Keep USE_TINYML set to 0 while debugging wiring and thresholds.
- After TinyML integration, increase confidence gate gradually from 0.65 to 0.75.
- Keep rule-based fallback enabled so demo does not fail on model uncertainty.

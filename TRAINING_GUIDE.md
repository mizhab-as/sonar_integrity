# SONAR-Integrity v2 | TensorFlow Lite Training Pipeline

## Overview

This guide explains how to **train a custom 3-class CNN** on your own acoustic data, convert it to TensorFlow Lite (int8 quantized), and deploy to ESP32-S3 firmware.

**Timeline:** 2–4 weeks
- Week 1: Data collection (700+ clips)
- Week 2: Training & validation
- Week 3: Quantization & deployment

---

## Architecture

The model performs **acoustic threat classification** on Mel-Frequency Energy features:

```
Input (256 samples @ 44.1 kHz)
    │
    ├→ Hamming Window
    ├→ FFT
    └→ Mel-scale Filterbank (40 channels)
         │
         └→ Log Energy
              │
              └→ StandardScaler Normalization (zero-mean, unit-variance)
                   │
                   └→ CNN Model:
                        ├─ Conv1D(32, k=3) + ReLU + MaxPool
                        ├─ Conv1D(16, k=3) + ReLU + GlobalAvgPool
                        ├─ Dense(16) + ReLU + Dropout(0.3)
                        └─ Dense(3) + Softmax
                             │
                             └→ Output: [NORMAL, PRYING, SOS_KNOCK] confidence
```

**Expected Performance:**
- Validation accuracy: **>90%**
- Inference latency: **3–5ms** (on ESP32-S3)
- Flash storage: **~18 KB** (int8 quantized)

---

## Prerequisites

### Hardware
- **Data Collection:** ESP32-S3 with INMP441 mic (running smoke test or main firmware)
- **Model Training:** Linux/macOS/Windows laptop with GPU (NVIDIA CUDA recommended, but CPU works)

### Software
```bash
# Install Python 3.9+
python3 --version

# Create virtual environment (recommended)
python3 -m venv sonar_venv
source sonar_venv/bin/activate  # On Windows: sonar_venv\Scripts\activate

# Install dependencies
pip install -r requirements.txt
```

---

## Phase 1: Data Collection (Week 1)

### Step 1A: Prepare Device

**Option 1: Use firmware with audio output** (recommended)
1. Modify `firmware/sonar_integrity/sonar_integrity.ino` to send raw audio over Serial:
   ```cpp
   // In loop(), after I2S read:
   i2s_read(I2S_NUM_0, raw_buffer, SAMPLES*4, &bytes_read, 100);
   Serial.write((uint8_t*)raw_buffer, SAMPLES*4);  // Send raw int32
   ```
2. Upload firmware to ESP32-S3

**Option 2: Use smoke test** (inmp441_test.ino)
1. Modify to output raw samples instead of FFT
2. Upload to ESP32-S3

### Step 1B: Collect Samples

```bash
# Create training directory
mkdir training_data

# Run data collector
python3 collect_data.py \
    --port /dev/ttyUSB0 \
    --baud 115200 \
    --output_dir ./training_data \
    --duration 5 \
    --samples_per_class 300

# Wait for prompt, then:
# 1. Press ENTER when ready
# 2. Perform action (tap, knock, scrape, or silence)
# 3. Choose label (1=NORMAL, 2=PRYING, 3=SOS_KNOCK)
# 4. Repeat until 300 samples per class
```

**Target Distribution:**
- **NORMAL (300 samples):** Silence, ambient noise, normal sounds
  - Quiet room (30 sec baseline)
  - Conversation
  - Background traffic / machinery
  - Tool usage (non-threat)

- **PRYING (200 samples):** Scraping, tapping, lock tampering
  - Metal scraper on metal box
  - Screwdriver on lock
  - Repeated tapping (NOT knocking)
  - Crowbar attempts

- **SOS_KNOCK (200 samples):** 3 rapid knocks on surface
  - Deliberate knock pattern
  - 1 second apart
  - Loud & clear (emergency signal)

**Tips:**
- Collect in your target environment (same room as deployment)
- Vary microphone distance (5cm to 50cm from source)
- Include edge cases (scratches at weird angles, very soft knocks, etc.)
- Use same tools/materials as real threats (if possible)

### Step 1C: Verify Collected Data

```bash
# Check directory structure
ls -la training_data/
# Output:
# NORMAL/      (300 files)
# PRYING/      (200 files)
# SOS_KNOCK/   (200 files)

# Check sample WAV files
sox training_data/NORMAL/20260418_120000.wav -n info
# Output:
# Channels       : 1
# Sample Rate    : 44100
# Precision      : 16-bit
# Duration       : 00:00:05.00
```

---

## Phase 2: Training (Week 2)

### Step 2A: Start Training

```bash
python3 training_pipeline.py \
    --data_dir ./training_data \
    --output_model sonar_model.tflite \
    --output_header sonar_model.h \
    --epochs 50 \
    --batch_size 32 \
    --split_ratio 0.8
```

**Output:**
```
Loading dataset from ./training_data...
  NORMAL: 300 files
  PRYING: 200 files
  SOS_KNOCK: 200 files

Dataset split:
  Training:   400 samples (80%)
  Validation: 100 samples (20%)
  Scaler mean: [-3.214, -3.185, ...] (40 channels)
  Scaler std:  [0.642, 0.615, ...] (40 channels)

Building model...
Model: "sequential"
_________________________________________________________________
 Layer (type)                Output Shape              Param #
=================================================================
 reshape (Reshape)           (None, 40, 1)            0
 conv1d (Conv1D)             (None, 40, 32)           128
 max_pooling1d (MaxPooling1D (None, 20, 32)           0
 conv1d_1 (Conv1D)           (None, 20, 16)           1,552
 global_average_pooling1d... (None, 16)               0
 dense (Dense)               (None, 16)               272
 dropout (Dropout)           (None, 16)               0
 dense_1 (Dense)             (None, 3)                51
=================================================================
Total params: 2,003
...

🚀 Training for max 50 epochs...
Epoch 1/50
13/13 [==============================] - 1s 52ms/step - loss: 0.8934 - accuracy: 0.6725 
      - val_loss: 0.7234 - val_accuracy: 0.7500
Epoch 2/50
13/13 [==============================] - 0s 21ms/step - loss: 0.6821 - accuracy: 0.7450 
      - val_loss: 0.5123 - val_accuracy: 0.8500
...
Epoch 25/50
13/13 [==============================] - 0s 20ms/step - loss: 0.0512 - accuracy: 0.9825 
      - val_loss: 0.1234 - val_accuracy: 0.9200

📊 Final validation accuracy: 92.0%

✅ Training complete!
   Model: sonar_model.tflite (18,234 bytes)
   Header: sonar_model.h
```

### Step 2B: Evaluate Results

Check training history plot:
```bash
open training_history.png  # macOS
eog training_history.png   # Linux
```

**Good signs:**
- Validation accuracy **>85%** (target >90%)
- No major overfitting (training loss ≠ validation loss by >10%)
- Loss converges smoothly (no sudden spikes)

**If accuracy is low (<80%):**
- Collect more samples (aim for 500+ per class)
- Ensure balanced classes (equal distribution)
- Check audio quality (WAV files valid, not corrupted)
- Retrain with default hyperparameters

---

## Phase 3: Export & Deployment (Week 3)

### Step 3A: Verify Generated Files

```bash
ls -la *.tflite *.h
# sonar_model.tflite (18 KC)
# sonar_model.h       (50+ KB as C array)
```

### Step 3B: Update Firmware

1. **Copy model header to firmware:**
   ```bash
   cp sonar_model.h firmware/sonar_integrity/
   ```

2. **Update firmware if needed** (replace existing mel_weights.h and scaler_params.h):
   ```bash
   # The training_pipeline.py generates these in the sonar_model.h file
   # You may need to extract them into separate headers if desired
   ```

3. **Open Arduino IDE:**
   ```
   File → Open → firmware/sonar_integrity/sonar_integrity.ino
   ```

4. **Compile:**
   ```
   Ctrl+R (Verify)
   ```
   - Should show **no errors** ✓
   - File > Preferences > Show verbose output during compilation (for debugging)

5. **Upload to ESP32-S3:**
   ```
   Ctrl+U (Upload)
   ```

### Step 3C: Test Deployment

1. **Boot device in clean air** (wait 60 seconds for VOC calibration)
   ```
   Serial Monitor @ 115200 baud shows:
   [AI] NORMAL N:0.95 P:0.03 S:0.02
   [GAS] raw=1350.0 drop=0.0%
   {
     "cls":"NORMAL",
     "conf":0.95,
     "gas":false,
     ...
   }
   ```

2. **Test each class manually:**
   
   **NORMAL** (silence / background):
   ```
   [AI] NORMAL N:0.92 P:0.06 S:0.02  ✓ Correct
   ```

   **PRYING** (scrape with metal tool):
   ```
   [AI] PRYING N:0.15 P:0.82 S:0.03  ✓ Correct
   → SMS: "SONAR-v2 [INTRUSION] Asset-Box-01"
   ```

   **SOS_KNOCK** (3 rapid knocks):
   ```
   [AI] SOS_KNOCK N:0.01 P:0.02 S:0.97  ✓ Correct
   → SMS: "SONAR-v2 [SOS_DETECTED] Asset-Box-01"
   ```

3. **Run 8-hour idle test:**
   ```bash
   # Leave device running in normal environment
   # Verify: Zero false alerts during 8 hours
   # Check Serial log for unexpected high-confidence detections
   ```

---

## Advanced: Retraining with Custom Data

If you need to retrain after deployment:

1. **Collect fresh samples** in new environment
2. **Rerun pipeline:**
   ```bash
   python3 training_pipeline.py --data_dir ./training_data_v2 --epochs 100
   ```
3. **Compare accuracies** (old model vs new)
4. **Deploy new model** if validation accuracy improves

---

## Troubleshooting

### "ModuleNotFoundError: No module named 'tensorflow'"
```bash
pip install tensorflow
# Or if using GPU:
pip install tensorflow[and-cuda]
```

### "No data files found"
```bash
# Check directory structure
ls training_data/NORMAL/ | wc -l
# Should show 300 files

# If empty, re-run data collector:
python3 collect_data.py --port /dev/ttyUSB0
```

### "Validation accuracy only 65%"
- Collect more samples (aim for 500+)
- Ensure classes are balanced
- Check audio files are valid WAV:
  ```bash
  ffmpeg -i training_data/NORMAL/20260418_120000.wav -f null -
  ```
- Retrain with more epochs:
  ```bash
  python3 training_pipeline.py --epochs 200
  ```

### "Firmware won't compile: sonar_model.h not found"
```bash
# Check file exists:
ls firmware/sonar_integrity/sonar_model.h

# If not, copy it:
cp sonar_model.h firmware/sonar_integrity/
```

### "Inference latency >10ms"
- Model is too large or WiFi/BLE is interfering
- Disable WiFi in firmware:
  ```cpp
  WiFi.mode(WIFI_OFF);
  ```

---

## File Organization

After training, your directory should look like:

```
3lakhs/
├── training_data/
│   ├── NORMAL/        (300 × *.wav)
│   ├── PRYING/        (200 × *.wav)
│   └── SOS_KNOCK/     (200 × *.wav)
├── training_pipeline.py
├── collect_data.py
├── requirements.txt
├── sonar_model.tflite            # Generated
├── sonar_model.h                 # Generated (copy to firmware)
├── training_history.png          # Generated
├── firmware/
│   └── sonar_integrity/
│       ├── sonar_integrity.ino   # (unchanged)
│       ├── sonar_model.h         # ← Copy here
│       ├── mel_weights.h         # (unchanged)
│       └── scaler_params.h       # (unchanged)
└── ...
```

---

## Next Steps

After successful deployment:
1. ✅ Run device for 8 hours in production environment
2. ✅ Verify zero false alerts
3. ✅ Test SMS delivery under poor signal conditions
4. ✅ Brief operators on alert meanings
5. ✅ Set up monitoring dashboardfor long-term deployment

**Success criteria:**
- Validation accuracy >90%
- Inference latency <10ms
- Zero false alerts in 8-hour idle test
- SMS delivery <5 seconds
- All 3 threat classes detected correctly

---

## References

- TensorFlow Lite: https://www.tensorflow.org/lite
- Librosa (audio processing): https://librosa.org/
- SONAR v2 firmware: [firmware/sonar_integrity/sonar_integrity.ino](../firmware/sonar_integrity/sonar_integrity.ino)
- Acoustic feature extraction: https://en.wikipedia.org/wiki/Mel-frequency_cepstrum

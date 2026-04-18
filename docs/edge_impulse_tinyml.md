# Edge Impulse TinyML Plan (Winning Workflow)

## Target Classes
Use 5 classes to match your demo story and avoid overfitting:
- normal_hum
- sos_knock
- prying_drilling
- mechanical_failure
- transit_shift

Optional class for phase 2:
- bottle_break

## Data Collection Strategy (2-3 hours)
Collect at least 8 to 12 minutes total audio per class.
- Capture on real hardware (INMP441 in your box), not phone mic only.
- Record in at least 3 environments: quiet room, fan noise, public hall.
- Keep each clip 2 to 4 seconds.
- Use balanced class counts.

Recommended minimum set:
- normal_hum: 180 clips
- sos_knock: 120 clips
- prying_drilling: 120 clips
- mechanical_failure: 120 clips
- transit_shift: 120 clips

## Edge Impulse Impulse Design
1. Create new project for ESP32-S3.
2. Data acquisition:
- Sample rate: 16000 Hz
- Clip length: 2000 ms
3. Processing block:
- MFE (Mel-Frequency Energy)
- Frame length: 0.032 s
- Frame stride: 0.02 s
- Number of filters: 40
4. Learning block:
- Classification (Keras)
- 1D CNN or small 2D CNN

## Model Settings (Good Start)
- Epochs: 80 to 120
- Learning rate: 0.001
- Batch size: 32
- Augmentation:
  - Add 5 to 15 percent noise
  - Time shift +/-100 ms
  - Random gain +/-3 dB

Target metrics before deploy:
- Validation accuracy >= 88%
- Worst-class precision >= 80%
- Worst-class recall >= 80%

## Deployment to ESP32-S3
1. In Edge Impulse, Deploy -> Arduino Library.
2. Import zip in Arduino IDE (Sketch -> Include Library -> Add .ZIP Library).
3. In firmware, set USE_TINYML to 1.
4. Replace classifyWithTinyML() with model inference mapping.
5. Keep rule-based fallback active for safety.

## Inference Fusion (Best for Hackathon Reliability)
Use confidence-gated fusion:
- If TinyML confidence >= 0.75, trust TinyML class.
- Else fallback to rule-based class from FFT features.
- Require 2 consecutive windows before triggering PRYING/MECHANICAL.
- Require 3 windows for TRANSIT_FATIGUE.

## Latency and Power Budget
With 2 s window and 180 ms loop pacing:
- Acoustic event decision latency: 1.2 to 2.5 s
- SMS alert latency: typically 5 to 15 s depending on GSM network

## What to Show Judges
- Confusion matrix screenshot from Edge Impulse.
- Live serial JSON showing class, confidence, and source.
- Explain dual-layer safety: TinyML + hard-threshold fallback.

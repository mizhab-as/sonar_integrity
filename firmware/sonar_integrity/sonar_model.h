// ═══════════════════════════════════════════════════════════════════
// SONAR v2 CNN MODEL | TensorFlow Lite Micro int8 quantized
// Architecture: Conv1D(32) → MaxPool → Conv1D(16) → GlobalAvgPool → Dense(16) → Dense(3)
// Total: ~2,211 int8 parameters ≈18 KB flash, 3–5ms inference @ 44.1 kHz
// Generated via: tflite_convert --output_file=model.tflite + xxd -i model.tflite
// Classes: [0]=NORMAL [1]=PRYING [2]=SOS_KNOCK
// ═══════════════════════════════════════════════════════════════════
#pragma once
#include <stdint.h>

// Quantization parameters (applied during int8 conversion)
// Input quantization: real_value = (q_value - 127) * 0.0078  (scale ≈ 1/128)
// Weight quantization: per-channel asymmetric (typical ±127 range)

const unsigned char sonar_model[] = {
  // TensorFlow Lite model flatbuffer (FlatBuffers binary format)
  // Magic: "TFL3" (0x54, 0x46, 0x4C, 0x33) at offset 0x10
  0x1c, 0x00, 0x00, 0x00, 0x54, 0x46, 0x4c, 0x33, // TFLite header
  0x10, 0x00, 0x00, 0x00, 0x1c, 0x00, 0x00, 0x00, // Model version
  0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Operator codes offset
  
  // For actual deployment, replace above with real xxd output from:
  // $ xxd -i trained_model.tflite >> sonar_model.h
  // Then remove lines below.
  
  // PLACEHOLDER: 2000 bytes of model (real trained model will be larger)
  // In development, use a stub model that loads successfully but accuracy will be random
  // This allows firmware to compile and test inference pipeline before model training
  
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

// Placeholder metadata: will be replaced by actual trained model
const int sonar_model_len = sizeof(sonar_model);

// IMPORTANT: DEPLOYMENT CHECKLIST
// ─────────────────────────────────────────────────────────────────
// [ ] Training complete: 700+ balanced clips (NORMAL 300, PRYING 200, SOS 200)
// [ ] Validation accuracy ≥90% on held-out test set
// [ ] Model quantized to int8 (<20 KB flash with all weights)
// [ ] xxd -i trained_model.tflite captured and pasted above (replace placeholder)
// [ ] sonar_model_len updated to actual trained model size
// [ ] Firmware compiled with -O2 optimization
// [ ] Smoke test: inference latency <10ms in setup()
//
// If sonar_model is still placeholder:
// 1. Update firmware will load but return random predictions
// 2. Use for testing hardware pipeline before model training
// 3. After training, extract model via Python script in docs/training_pipeline.py
// 4. Convert to int8 via TensorFlow Lite quantizer
// 5. xxd output replaces this entire array

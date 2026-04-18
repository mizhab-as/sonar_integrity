// ═══════════════════════════════════════════════════════════════════
// SONAR-Integrity v2 | AI-Enhanced Asset Sentinel
// Hardware: ESP32-S3, INMP441, BME280, MQ135,
// 8x individual WS2812B LEDs, SG90 servo, 4G LTE
// ═══════════════════════════════════════════════════════════════════
#include <driver/i2s.h>
#include <arduinoFFT.h>
#include <Adafruit_BME280.h>
#include <Adafruit_NeoPixel.h>
#include <ESP32Servo.h>
#include <HardwareSerial.h>
#include <EloquentTinyML.h>
#include <eloquent_tinyml/tensorflow.h>
#include "sonar_model.h" // TFLite int8 model array
#include "mel_weights.h" // 40x128 Mel filterbank weights
#include "scaler_params.h" // per-channel mean[] and std[]

// ── PINS ──────────────────────────────────────────────────────────
#define I2S_SCK 14
#define I2S_WS 15
#define I2S_SD 32
#define MQ135_PIN 34 // ADC pin (after 10k/20k voltage divider)
#define LED_PIN 4 // WS2812B data chain
#define SERVO_PIN 13
#define GSM_RX 16
#define GSM_TX 17

// ── CONFIG ────────────────────────────────────────────────────────
#define NUM_LEDS 8 // 8 individual LEDs
#define SAMPLES 256
#define SAMPLE_RATE 44100
#define MEL_BINS 40
#define YOUR_PHONE "+91XXXXXXXXXX"
#define MODEL_CONF 0.85f
#define SMS_COOLDOWN 60000UL
#define BASELINE_MS 60000UL
#define VOC_DROP_PCT 40.0f

// ── CLASS LABELS (must match training encoding) ────────────────────
// 0=NORMAL 1=PRYING 2=SOS_KNOCK
const char* LABELS[] = {"NORMAL","PRYING","SOS_KNOCK"};

// ── GLOBALS ───────────────────────────────────────────────────────
double vReal[SAMPLES], vImag[SAMPLES];
ArduinoFFT<double> FFT(vReal, vImag, SAMPLES, SAMPLE_RATE);
Adafruit_BME280 bme;
Adafruit_NeoPixel leds(NUM_LEDS, LED_PIN, NEO_GRB+NEO_KHZ800);
Servo lockServo;
HardwareSerial gsm(1);
Eloquent::TinyML::TensorFlow::TensorFlow<MEL_BINS,1,3> model;
float melFeat[MEL_BINS];
float conf[3];
float gasBaseline=0, bmeTemp=25.0f, bmeHumid=50.0f;
bool baselineSet=false, isLocked=false;
int knockCount=0;
unsigned long lastKnock=0, lastSMS=0;

void setupI2S() {
  i2s_config_t cfg = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 4,
    .dma_buf_len = 256
  };

  i2s_pin_config_t pins = {
    .bck_io_num = I2S_SCK,
    .ws_io_num = I2S_WS,
    .data_out_num = -1,
    .data_in_num = I2S_SD
  };

  i2s_driver_install(I2S_NUM_0, &cfg, 0, NULL);
  i2s_set_pin(I2S_NUM_0, &pins);
}

bool captureAndTransformAudio(double &dominantFreq, double &amplitude, double &pryBandRatio, double &mechBandRatio, double &lowBandRatio) {
  int32_t raw[SAMPLES];
  size_t bytesRead;
  i2s_read(I2S_NUM_0, raw, sizeof(raw), &bytesRead, 100);

  if (bytesRead < sizeof(raw)) {
    return false;
  }

  double absSum = 0;

  for (int i = 0; i < SAMPLES; i++) {
    double sample = (double)(raw[i] >> 14);
    vReal[i] = sample;
    vImag[i] = 0;
    absSum += fabs(sample);
  }

  FFT.windowing(FFTWindow::Hamming, FFTDirection::Forward);
  FFT.compute(FFTDirection::Forward);
  FFT.complexToMagnitude();

  dominantFreq = FFT.majorPeak();
  amplitude = absSum / SAMPLES;

  double total = 0;
  double lowBand = 0;
  double pryBand = 0;
  double mechBand = 0;

  for (int i = 2; i < SAMPLES / 2; i++) {
    double freq = ((double)i * SAMPLE_RATE) / SAMPLES;
    double mag = vReal[i];
    total += mag;

    if (freq >= 80.0 && freq <= FREQ_TRANSIT_MAX) {
      lowBand += mag;
    }
    if (freq >= FREQ_PRYING_MIN && freq <= FREQ_PRYING_MAX) {
      pryBand += mag;
    }
    if (freq >= FREQ_MECHANICAL_MIN && freq <= FREQ_MECHANICAL_MAX) {
      mechBand += mag;
    }
  }

  if (total < 1.0) {
    total = 1.0;
  }

  lowBandRatio = lowBand / total;
  pryBandRatio = pryBand / total;
  mechBandRatio = mechBand / total;
  return true;
}

const char *classToString(AcousticClass c) {
  if (c == AC_SOS_KNOCK) return "SOS_KNOCK";
  if (c == AC_PRYING) return "PRYING";
  if (c == AC_MECHANICAL_FAIL) return "MECHANICAL_FAIL";
  if (c == AC_TRANSIT_FATIGUE) return "TRANSIT_FATIGUE";
  return "NORMAL";
}

AcousticClass classifyWithRules(const AcousticMetrics &m) {
  if (m.amplitude < AMP_SILENCE) {
    return AC_NORMAL;
  }

  if (m.dominantFreq < FREQ_SOS_MAX && m.amplitude > AMP_SOS) {
    return AC_SOS_KNOCK;
  }

  if (m.dominantFreq > FREQ_PRYING_MIN &&
      m.dominantFreq < FREQ_PRYING_MAX &&
      m.amplitude > AMP_PRYING &&
      m.pryBandRatio > MIN_PRY_BAND_RATIO) {
    return AC_PRYING;
  }

  if (m.dominantFreq > FREQ_MECHANICAL_MIN &&
      m.dominantFreq < FREQ_MECHANICAL_MAX &&
      m.amplitude > AMP_MECHANICAL_FAIL &&
      m.mechBandRatio > MIN_MECH_BAND_RATIO) {
    return AC_MECHANICAL_FAIL;
  }

  if (m.dominantFreq < FREQ_TRANSIT_MAX &&
      m.amplitude > AMP_TRANSIT_SHIFT &&
      m.lowBandRatio > MIN_TRANSIT_LOW_RATIO) {
    return AC_TRANSIT_FATIGUE;
  }

  return AC_NORMAL;
}

AcousticClass classifyWithTinyML(AcousticMetrics &m) {
#if USE_TINYML
  // TODO: Map Edge Impulse class outputs to AcousticClass values.
  // Keep this fallback until model wiring is complete.
  m.source = "tinyml-fallback";
  m.confidence = 0.60f;
  return classifyWithRules(m);
#else
  m.source = "rules";
  m.confidence = 0.55f;
  return classifyWithRules(m);
#endif
}

AcousticClass classifySound(AcousticMetrics &metrics) {
  bool ok = captureAndTransformAudio(
    metrics.dominantFreq,
    metrics.amplitude,
    metrics.pryBandRatio,
    metrics.mechBandRatio,
    metrics.lowBandRatio
  );

  if (!ok) {
    metrics.dominantFreq = 0;
    metrics.amplitude = 0;
    metrics.pryBandRatio = 0;
    metrics.mechBandRatio = 0;
    metrics.lowBandRatio = 0;
    metrics.confidence = 0.0f;
    metrics.source = "audio-read-fail";
    return AC_NORMAL;
  }

  AcousticClass c = classifyWithTinyML(metrics);

  Serial.print("Freq:");
  Serial.print(metrics.dominantFreq);
  Serial.print(" Amp:");
  Serial.print(metrics.amplitude);
  Serial.print(" pryRatio:");
  Serial.print(metrics.pryBandRatio, 3);
  Serial.print(" mechRatio:");
  Serial.println(metrics.mechBandRatio, 3);

  return c;
}

void checkSOS(AcousticClass c) {
  if (c == AC_SOS_KNOCK) {
    unsigned long now = millis();
    if (now - lastKnock < 2000) {
      knockCount++;
    } else {
      knockCount = 1;
    }
    lastKnock = now;
    if (knockCount >= SOS_KNOCK_COUNT) {
      sosDetected = true;
    }
  }
}

  Serial.print("Freq:");
  Serial.print(freq);
  Serial.print(" Amp:");
  Serial.println(amp);

  if (amp < AMP_SILENCE) {
    return "NORMAL";
  }

  if (freq > FREQ_PRYING_MIN && freq < FREQ_PRYING_MAX && amp > AMP_PRYING) {
    return "PRYING";
  }

  if (freq < FREQ_SOS_MAX && amp > AMP_SOS) {
    return "SOS_KNOCK";
  }

  return "NORMAL";
}

void setRingColor(uint32_t color) {
  for (int i = 0; i < NUM_LEDS; i++) {
    ring.setPixelColor(i, color);
  }
  ring.show();
}

void pulseRing(uint32_t color, int repeats, int onMs, int offMs) {
  for (int i = 0; i < repeats; i++) {
    setRingColor(color);
    delay(onMs);
    setRingColor(ring.Color(0, 0, 0));
    delay(offMs);
  }
}

void calibrateBaseline() {
  setRingColor(ring.Color(0, 0, 30));
  Serial.println("Calibrating VOC baseline for 60 seconds...");

  double sum = 0;
  int count = 0;
  unsigned long start = millis();

  while (millis() - start < 60000) {
    if (bme.performReading()) {
      sum += bme.gas_resistance;
      count++;
    }
    delay(1000);
  }

  baselineVOC = count > 0 ? sum / count : 100000;
  baselineSet = true;

  Serial.print("Baseline VOC: ");
  Serial.println(baselineVOC);
}

bool checkVOC(double &dropPct) {
  if (!baselineSet || !bme.performReading()) {
    dropPct = 0;
    return false;
  }

  dropPct = (baselineVOC - bme.gas_resistance) / baselineVOC * 100.0;
  Serial.print("VOC drop%: ");
  Serial.println(dropPct);

  if (dropPct > VOC_DROP_PCT) {
    vocStreak++;
  } else {
    vocStreak = 0;
  }

  return vocStreak >= VOC_CONFIRM_WINDOWS;
}

void lockBox() {
  lockServo.write(90);
  isLocked = true;
}

void unlockBox() {
  delay(10000);
  lockServo.write(0);
  isLocked = false;
}

void sendSMS(const String &msg) {
  gsm.print("AT+CMGS=\"");
  gsm.print(YOUR_PHONE);
  gsm.println("\"");
  delay(500);

  gsm.print(msg);
  delay(200);
  gsm.write(26);
  delay(3000);

  Serial.println("SMS sent: " + msg);
}

void alertSMS(const String &type) {
  if (millis() - lastSMS < SMS_COOLDOWN) {
    return;
  }

  String msg = "";
  if (type == "SOS") {
    msg = "SONAR ALERT: SOS knock detected. Asset Box-01.";
  }
  if (type == "PRYING") {
    msg = "SONAR ALERT: Intrusion signature. Asset Box-01.";
  }
  if (type == "VOC") {
    msg = "SONAR ALERT: Chemical anomaly. Servo locked. Box-01.";
  }
  if (type == "MECH") {
    msg = "SONAR ALERT: Mechanical failure signature. Box-01.";
  }
  if (type == "TRANSIT") {
    msg = "SONAR ALERT: Transit fatigue anomaly. Integrity check required.";
  }

  if (msg.length() > 0) {
    sendSMS(msg);
    lastSMS = millis();
  }
}

void setup() {
  Serial.begin(115200);

  ring.begin();
  ring.show();
  setRingColor(ring.Color(0, 0, 30));

  setupI2S();

  if (!bme.begin(0x77)) {
    Serial.println("BME680 not found at 0x77. Check wiring or try 0x76.");
  }
  bme.setGasHeater(320, 150);

  lockServo.attach(SERVO_PIN);
  lockServo.write(0);

  gsm.begin(115200, SERIAL_8N1, GSM_RX, GSM_TX);
  delay(3000);
  gsm.println("AT");
  delay(500);
  gsm.println("AT+CMGF=1");
  delay(500);

  calibrateBaseline();
  setRingColor(ring.Color(0, 60, 0));
}

void loop() {
  AcousticMetrics metrics = {};
  AcousticClass detected = classifySound(metrics);
  checkSOS(detected);

  double vocDropPct = 0;
  bool vocAlert = checkVOC(vocDropPct);

  if (detected == AC_PRYING) {
    pryingStreak++;
  } else {
    pryingStreak = 0;
  }

  if (detected == AC_MECHANICAL_FAIL) {
    mechanicalStreak++;
  } else {
    mechanicalStreak = 0;
  }

  if (detected == AC_TRANSIT_FATIGUE) {
    transitStreak++;
  } else {
    transitStreak = 0;
  }

  if (vocAlert && !isLocked) {
    lockBox();
    setRingColor(ring.Color(60, 0, 0));
    alertSMS("VOC");
  }

  if (pryingStreak >= PRY_CONFIRM_WINDOWS) {
    setRingColor(ring.Color(60, 0, 0));
    alertSMS("PRYING");
  } else if (mechanicalStreak >= MECH_CONFIRM_WINDOWS) {
    setRingColor(ring.Color(0, 0, 70));
    alertSMS("MECH");
  } else if (transitStreak >= TRANSIT_CONFIRM_WINDOWS) {
    setRingColor(ring.Color(70, 35, 0));
    alertSMS("TRANSIT");
  } else if (sosDetected) {
    pulseRing(ring.Color(60, 60, 60), 2, 150, 120);
    alertSMS("SOS");
    sosDetected = false; knockCount = 0;
  } else if (!vocAlert) {
    setRingColor(ring.Color(0, 60, 0));
  }

  Serial.print('{');
  Serial.print("\"state\":\"");
  Serial.print(classToString(detected));
  Serial.print("\",");
  Serial.print("\"voc\":");
  Serial.print(vocAlert);
  Serial.print(',');
  Serial.print("\"locked\":");
  Serial.print(isLocked);
  Serial.print(',');
  Serial.print("\"freq\":");
  Serial.print(metrics.dominantFreq, 1);
  Serial.print(',');
  Serial.print("\"amp\":");
  Serial.print(metrics.amplitude, 1);
  Serial.print(',');
  Serial.print("\"voc_drop\":");
  Serial.print(vocDropPct, 1);
  Serial.print(',');
  Serial.print("\"confidence\":");
  Serial.print(metrics.confidence, 2);
  Serial.print(',');
  Serial.print("\"source\":\"");
  Serial.print(metrics.source);
  Serial.print("\"");
  Serial.println('}');

  delay(LOOP_DELAY_MS);
}

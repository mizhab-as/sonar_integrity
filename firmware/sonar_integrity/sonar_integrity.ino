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

// ── LED HELPERS ───────────────────────────────────────────────────
void setAll(uint32_t c){
  for(int i=0;i<NUM_LEDS;i++) leds.setPixelColor(i,c);
  leds.show();
}
void setOne(int idx, uint32_t c){ leds.setPixelColor(idx,c); leds.show(); }
void updateStatusLEDs(int cls, float confidence, bool gas){
  leds.clear();
  // LED 0 — heartbeat green
  leds.setPixelColor(0, leds.Color(0,30,0));
  // LED 1 — audio inference active: blue
  leds.setPixelColor(1, leds.Color(0,0,30));
  // LED 2 — gas sensor active: dim green
  leds.setPixelColor(2, baselineSet ? leds.Color(0,20,0) : leds.Color(0,0,20));
  // LED 3 — knock counter (red per confirmed knock, max 3)
  leds.setPixelColor(3, knockCount>0 ? leds.Color(80,0,0) : 0);
  // LED 4 — primary alert: red on threat, white on SOS, green on normal
  if(gas || cls==1) leds.setPixelColor(4, leds.Color(80,0,0));
  else if(cls==2) leds.setPixelColor(4, leds.Color(80,80,80));
  else leds.setPixelColor(4, leds.Color(0,60,0));
  // LED 5 — confidence meter: brightness = confidence
  uint8_t br = (uint8_t)(confidence*80);
  leds.setPixelColor(5, leds.Color(0,br,0));
  // LED 6 — GSM status: blue after SMS sent
  bool smsActive = (millis()-lastSMS < SMS_COOLDOWN);
  leds.setPixelColor(6, smsActive ? leds.Color(0,0,50) : 0);
  // LED 7 — lock status: red=locked green=unlocked
  leds.setPixelColor(7, isLocked ? leds.Color(60,0,0) : leds.Color(0,40,0));
  leds.show();
}

// ── I2S SETUP ─────────────────────────────────────────────────────
void setupI2S(){
  i2s_config_t cfg={
    .mode=(i2s_mode_t)(I2S_MODE_MASTER|I2S_MODE_RX),
    .sample_rate=SAMPLE_RATE,
    .bits_per_sample=I2S_BITS_PER_SAMPLE_32BIT,
    .channel_format=I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format=I2S_COMM_FORMAT_I2S,
    .intr_alloc_flags=ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count=4,.dma_buf_len=256};
  i2s_pin_config_t pins={.bck_io_num=I2S_SCK,.ws_io_num=I2S_WS,
    .data_out_num=-1,.data_in_num=I2S_SD};
  i2s_driver_install(I2S_NUM_0,&cfg,0,NULL);
  i2s_set_pin(I2S_NUM_0,&pins);
}

// ── MEL FEATURE EXTRACTION ────────────────────────────────────────
void extractMelFeatures(){
  int32_t raw[SAMPLES]; size_t rb;
  i2s_read(I2S_NUM_0,raw,sizeof(raw),&rb,100);
  for(int i=0;i<SAMPLES;i++){vReal[i]=raw[i]>>14; vImag[i]=0;}
  FFT.windowing(FFTWindow::Hamming,FFTDirection::Forward);
  FFT.compute(FFTDirection::Forward);
  FFT.complexToMagnitude();
  for(int m=0;m<MEL_BINS;m++){
    float e=0;
    for(int k=0;k<SAMPLES/2;k++) e+=mel_weights[m][k]*vReal[k]*vReal[k];
    melFeat[m]=logf(e+1e-6f);
  }
  for(int m=0;m<MEL_BINS;m++)
    melFeat[m]=(melFeat[m]-scaler_mean[m])/scaler_std[m];
}

// ── CNN INFERENCE ─────────────────────────────────────────────────
int classify(){
  extractMelFeatures();
  model.predict(melFeat, conf);
  int best=0;
  for(int i=1;i<3;i++) if(conf[i]>conf[best]) best=i;
  Serial.printf("[AI] %s N:%.2f P:%.2f S:%.2f\n",
    LABELS[best],conf[0],conf[1],conf[2]);
  return best;
}

// ── GAS DETECTION ─────────────────────────────────────────────────
float compensatedGas(){
  bmeTemp = bme.readTemperature();
  bmeHumid = bme.readHumidity();
  float raw = analogRead(MQ135_PIN);
  // Linear temperature compensation (~0.5% per °C from 25°C reference)
  return raw*(1.0f+0.005f*(bmeTemp-25.0f));
}

void calibrateBaseline(){
  setAll(leds.Color(0,0,40)); // blue = calibrating
  Serial.println("VOC baseline — 60 s...");
  double sum=0; int n=0;
  unsigned long t0=millis();
  while(millis()-t0<BASELINE_MS){ sum+=compensatedGas(); n++; delay(1000); }
  gasBaseline = n>0 ? sum/n : 300.0f;
  baselineSet = true;
  Serial.printf("Baseline=%.1f\n",gasBaseline);
}

bool gasAnomaly(){
  if(!baselineSet) return false;
  float g=compensatedGas();
  float drop=(gasBaseline-g)/gasBaseline*100.0f;
  Serial.printf("[GAS] raw=%.0f drop=%.1f%%\n",g,drop);
  return drop>VOC_DROP_PCT;
}

// ── SMS ───────────────────────────────────────────────────────────
void sendSMS(const char* msg){
  gsm.printf("AT+CMGS=\"%s\"\r",YOUR_PHONE);
  delay(500);
  gsm.print(msg);
  delay(200);
  gsm.write(26); // Ctrl+Z to send
  delay(3000);
  Serial.printf("SMS: %s\n",msg);
}

void alertSMS(const char* type){
  if(millis()-lastSMS<SMS_COOLDOWN) return;
  char buf[80];
  snprintf(buf,sizeof(buf),"SONAR-v2 [%s] Asset-Box-01",type);
  sendSMS(buf);
  lastSMS=millis();
}

// ── SETUP ─────────────────────────────────────────────────────────
void setup(){
  Serial.begin(115200);
  leds.begin(); leds.show();
  setAll(leds.Color(0,0,40)); // blue while booting
  setupI2S();
  bme.begin(0x76); // try 0x77 if this fails
  lockServo.attach(SERVO_PIN); lockServo.write(0);
  gsm.begin(115200,SERIAL_8N1,GSM_RX,GSM_TX);
  delay(5000);
  gsm.println("AT"); delay(500);
  gsm.println("AT+CMGF=1"); delay(500);
  model.begin(sonar_model);
  calibrateBaseline();
  setAll(leds.Color(0,60,0)); // green = ready
}

// ── MAIN LOOP ─────────────────────────────────────────────────────
void loop(){
  int cls = classify();
  float top = conf[cls];
  bool gas = gasAnomaly();

  // SOS knock accumulation
  if(cls==2 && top>MODEL_CONF){
    unsigned long now=millis();
    if(now-lastKnock<2000) knockCount++;
    else knockCount=1;
    lastKnock=now;
  }

  // Responses
  if(gas && !isLocked){
    lockServo.write(90); isLocked=true;
    alertSMS("VOC_ANOMALY");
  }
  if(cls==1 && top>MODEL_CONF) alertSMS("INTRUSION");
  if(knockCount>=3){
    alertSMS("SOS_DETECTED");
    knockCount=0;
  }

  // Update all 8 LEDs with semantic state
  updateStatusLEDs(cls, top, gas);

  // JSON audit log
  Serial.printf(
    "{\"cls\":\"%s\",\"conf\":%.2f,\"gas\":%d,"
    "\"locked\":%d,\"t\":%.1f,\"h\":%.1f}\n",
    LABELS[cls],top,gas,isLocked,bmeTemp,bmeHumid);

  delay(200);
}

// ═══════════════════════════════════════════════════════════════════
// SMOKE TEST: MQ135 VOC Sensor (Air Quality)
// NEW in v2: Replaces BME680 gas detection
// ⚠️  REQUIRES 10kΩ-20kΩ VOLTAGE DIVIDER (5V→3.3V)
// ═══════════════════════════════════════════════════════════════════
#define MQ135_PIN 34 // ADC pin (GPIO 34 = ADC1_CH6)
#define ADC_MAX 4095 // 12-bit ADC

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n═══════════════════════════════════════");
  Serial.println("MQ135 VOC SENSOR TEST");
  Serial.println("═══════════════════════════════════════");
  Serial.println("Wiring check:");
  Serial.println("  MQ135 Vcc → 5V");
  Serial.println("  MQ135 GND → GND");
  Serial.println("  MQ135 AOUT → [10kΩ]─┬─[20kΩ]→GND");
  Serial.println("                       └→ GPIO 34");
  Serial.println("");
  Serial.println("Expected voltage @ GPIO34: 1.1–1.5V (clean air)");
  Serial.println("Spray air freshener nearby to trigger response\n");

  analogSetAttenuation(ADC_11db); // Full 0–3.3V range
  analogSetWidth(12); // 12-bit resolution
  
  Serial.println("Time(s) | ADC counts | Voltage(V) | Status");
  Serial.println("────────┼────────────┼────────────┼────────");
}

void loop() {
  static unsigned long start = millis();
  float elapsed = (millis() - start) / 1000.0f;
  
  // Average 10 samples for stability
  uint32_t sum = 0;
  for (int i = 0; i < 10; i++) {
    sum += analogRead(MQ135_PIN);
    delayMicroseconds(100);
  }
  int adc = sum / 10;
  float volt = adc * 3.3f / ADC_MAX;
  
  // Sanity check: unconnected pin reads ~4095 (3.3V)
  // Clean air: ~100–400 counts (0.08–1.3V after divider)
  // Air freshener: drops to ~50–150 counts as sensor heats
  bool ok = (adc >= 50 && adc <= 3000);
  
  Serial.printf("%6.1f   | %10d | %10.2f | %s\n",
    elapsed, adc, volt, ok ? "OK" : (adc > 3000 ? "NC" : "LOW"));

  // Run for 1 minute
  if (elapsed > 60.0f) {
    Serial.println("────────┴────────────┴────────────┴────────");
    Serial.println("TEST COMPLETE — Power off and verify soldered connections");
    while(1);
  }

  delay(1000);
}

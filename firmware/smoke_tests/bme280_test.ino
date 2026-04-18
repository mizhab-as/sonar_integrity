// ═══════════════════════════════════════════════════════════════════
// SMOKE TEST: BME280 I2C Sensor (Temperature + Humidity)
// Replaces BME680 in SONAR-Integrity v2
// ═══════════════════════════════════════════════════════════════════
#include <Wire.h>
#include <Adafruit_BME280.h>

Adafruit_BME280 bme;

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n═══════════════════════════════════════");
  Serial.println("BME280 SENSOR TEST (v2)");
  Serial.println("═══════════════════════════════════════");

  Wire.begin(21, 22); // SDA=21, SCL=22 for ESP32-S3
  
  Serial.println("Attempting I2C address 0x76...");
  if (!bme.begin(0x76)) {
    Serial.println("Failed @ 0x76, trying 0x77...");
    if (!bme.begin(0x77)) {
      Serial.println("FAIL: BME280 not found at 0x76 or 0x77");
      Serial.println("Check: I2C wiring, pull-ups, address solder pads");
      while(1);
    }
  }
  Serial.println("OK: BME280 detected");

  // Optional: Check at register level for confidence
  uint8_t chip_id = 0;
  Wire.beginTransmission(0x76);
  Wire.write(0xD9); // CHIP_ID register
  Wire.endTransmission();
  Wire.requestFrom(0x76, 1);
  if (Wire.available()) {
    chip_id = Wire.read();
    Serial.printf("Chip ID (should be 0x60): 0x%02X\n", chip_id);
  }

  Serial.println("\nStarting 30-second stream...\n");
  Serial.println("Time(s) | Temp(°C) | Humid(%) | Status");
  Serial.println("────────┼──────────┼──────────┼────────");
}

void loop() {
  static unsigned long start = millis();
  float t = bme.readTemperature();
  float h = bme.readHumidity();
  float p = bme.readPressure();

  float elapsed = (millis() - start) / 1000.0f;
  
  // Sanity checks
  bool ok = (t > -10 && t < 60) && (h >= 0 && h <= 100) && (p > 80000 && p < 120000);
  
  Serial.printf("%6.1f   | %7.2f  | %7.2f  | %s\n", 
    elapsed, t, h, ok ? "OK" : "WARN");

  // Stop after 30 seconds
  if (elapsed > 30.0f) {
    Serial.println("────────┴──────────┴──────────┴────────");
    Serial.println("TEST COMPLETE");
    Serial.printf("Final: T=%.2f°C H=%.2f%% P=%.0f Pa\n", t, h, p);
    while(1);
  }

  delay(1000);
}

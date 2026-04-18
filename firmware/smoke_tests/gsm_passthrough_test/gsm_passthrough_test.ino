#include <HardwareSerial.h>

HardwareSerial gsm(1);

void setup() {
  Serial.begin(115200);
  gsm.begin(115200, SERIAL_8N1, 16, 17);
  delay(3000);
}

void loop() {
  if (Serial.available()) {
    gsm.write(Serial.read());
  }
  if (gsm.available()) {
    Serial.write(gsm.read());
  }
}

# Environment Setup

## Arduino IDE
1. Install Arduino IDE 2.x.
2. Open Preferences and add board URL:
   https://raw.githubusercontent.com/espressif/arduino-esp32/ghpages/package_esp32_index.json
3. Install board package: Espressif ESP32 version 2.x.
4. Select board: ESP32S3 Dev Module.
5. Select serial port for your board.

## Required Libraries
- arduinoFFT by Enrique Condes
- Adafruit BME280
- Adafruit NeoPixel
- ESP32Servo by Kevin Harrington
- Adafruit Unified Sensor
- EloquentTinyML

## Initial Smoke Sequence
1. BME280 test sketch in firmware/smoke_tests/bme280_test.ino
2. INMP441 test sketch in firmware/smoke_tests/inmp441_test/inmp441_test.ino
3. MQ135 test sketch in firmware/smoke_tests/mq135_test.ino
4. NeoPixel test sketch in firmware/smoke_tests/neopixel_test.ino
5. SG90 servo test sketch in firmware/smoke_tests/servo_test/servo_test.ino
6. GSM passthrough in firmware/smoke_tests/gsm_passthrough_test/gsm_passthrough_test.ino

Only upload full firmware after all component smoke tests pass.

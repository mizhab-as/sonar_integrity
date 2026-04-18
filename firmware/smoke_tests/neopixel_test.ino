// ═══════════════════════════════════════════════════════════════════
// SMOKE TEST: 8x Individual WS2812B LEDs
// Replaces 12-LED ring in v2; tests individual addressability & colors
// ═══════════════════════════════════════════════════════════════════
#include <Adafruit_NeoPixel.h>

#define LED_PIN 4
#define NUM_LEDS 8

Adafruit_NeoPixel leds(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n═══════════════════════════════════════");
  Serial.println("8x WS2812B INDIVIDUAL LED TEST");
  Serial.println("═══════════════════════════════════════");
  Serial.println("Wiring:");
  Serial.println("  LED(0) 5V ──[IN]──[OUT]──");
  Serial.println("  GND ──────────────────────");
  Serial.println("              GPIO 4");
  Serial.println("");
  Serial.println("Testing: Each LED individually");
  Serial.println("  0=Heartbeat  1=Audio    2=Gas     3=Knock");
  Serial.println("  4=Alert      5=Conf     6=GSM     7=Lock\n");

  leds.begin();
  leds.show(); // All off initially
}

enum TestPhase { ALL_OFF, RED, GREEN, BLUE, WHITE, CHASE, BREATHE, DONE };
TestPhase phase = ALL_OFF;
int chase_pos = 0;
unsigned long phase_start = 0;
const unsigned long PHASE_MS = 3000;

void loop() {
  unsigned long now = millis();
  
  // Advance phase every 3 seconds
  if (now - phase_start > PHASE_MS) {
    phase = (TestPhase)((int)phase + 1);
    phase_start = now;
    chase_pos = 0;
  }

  switch(phase) {
    case ALL_OFF:
      Serial.println("Phase 1: All off");
      for(int i=0; i<NUM_LEDS; i++) leds.setPixelColor(i, 0);
      leds.show();
      break;
      
    case RED:
      Serial.println("Phase 2: All red");
      for(int i=0; i<NUM_LEDS; i++) leds.setPixelColor(i, leds.Color(80,0,0));
      leds.show();
      break;
      
    case GREEN:
      Serial.println("Phase 3: All green");
      for(int i=0; i<NUM_LEDS; i++) leds.setPixelColor(i, leds.Color(0,80,0));
      leds.show();
      break;
      
    case BLUE:
      Serial.println("Phase 4: All blue");
      for(int i=0; i<NUM_LEDS; i++) leds.setPixelColor(i, leds.Color(0,0,80));
      leds.show();
      break;
      
    case WHITE:
      Serial.println("Phase 5: All white");
      for(int i=0; i<NUM_LEDS; i++) leds.setPixelColor(i, leds.Color(80,80,80));
      leds.show();
      break;
      
    case CHASE:
      Serial.println("Phase 6: Chase pattern");
      for(int i=0; i<NUM_LEDS; i++) {
        if(i == chase_pos) leds.setPixelColor(i, leds.Color(80,40,0));
        else leds.setPixelColor(i, 0);
      }
      leds.show();
      chase_pos = (chase_pos + 1) % NUM_LEDS;
      delay(200); // Faster chase
      break;
      
    case BREATHE:
      Serial.println("Phase 7: Breathe (individual dims)");
      for(int i=0; i<NUM_LEDS; i++) {
        // Sine-wave brightness per LED at different phases
        float phase_offset = (float)i / NUM_LEDS * 3.14159f;
        uint8_t br = 40 + 40 * sin(now/1000.0f + phase_offset);
        leds.setPixelColor(i, leds.Color(0, br, 0));
      }
      leds.show();
      break;
      
    case DONE:
      Serial.println("TEST COMPLETE — All 8 LEDs functional");
      for(int i=0; i<NUM_LEDS; i++) leds.setPixelColor(i, leds.Color(0,60,0));
      leds.show();
      while(1);
      break;
  }

  delay(500); // Main loop tick (overridden in CHASE)
}

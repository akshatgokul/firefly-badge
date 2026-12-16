#include "LP586x_I2C.h"
#include "Wire.h"
#include <stdint.h>

#define SLAVE_ADDRESS_1 0x10
#define SLAVE_ADDRESS_2 0x11
#define SLAVE_ADDRESS_3 0x12
#define SLAVE_ADDRESS_4 0x13

#define ENABLE_PIN 0x01
#define SYNC_PIN   0x00

#define SDA_PIN    0x05
#define SCL_PIN    0x04

#define BTN_UP     3
#define BTN_DOWN   8
#define BTN_SELECT 9

LP586X_I2C Drivers[] = {
  LP586X_I2C(SLAVE_ADDRESS_1, ENABLE_PIN, SYNC_PIN),
  LP586X_I2C(SLAVE_ADDRESS_2, ENABLE_PIN, SYNC_PIN),
  LP586X_I2C(SLAVE_ADDRESS_3, ENABLE_PIN, SYNC_PIN),
  LP586X_I2C(SLAVE_ADDRESS_4, ENABLE_PIN, SYNC_PIN)
};

const uint32_t COLOR_BLUE  = 0x000040FF;
const uint32_t COLOR_GREEN = 0x0000FF00;

struct BrightnessPreset {
  uint16_t redUs;
  uint16_t gbUs;
  uint16_t offUs;
  uint8_t  blueGain;
  uint8_t  greenGain;
};

const BrightnessPreset BRIGHTNESS_PRESETS[] = {
  { 1600, 4800,    0, 255, 135 },
  { 1040, 4800,  560, 166,  88 },
  {  530, 4800, 1070,  84,  45 },
  {  200, 4800, 1400,  31,  16 },
};
const uint8_t NUM_BRIGHTNESS = sizeof(BRIGHTNESS_PRESETS) / sizeof(BRIGHTNESS_PRESETS[0]);
uint8_t brightnessIdx = 0;

int animationNumber = 0;
const int maxAnimations = 6; // 0: Rainbow, 1..5: Original Demonstration modes

volatile bool flagUp = false, flagDown = false, flagSelect = false;
volatile uint32_t lastUpMs = 0, lastDownMs = 0, lastSelectMs = 0;
const uint32_t BTN_COOLDOWN_MS = 180;

void IRAM_ATTR isrUp()     { uint32_t n = millis(); if (n - lastUpMs > BTN_COOLDOWN_MS)     { lastUpMs = n;     flagUp = true; } }
void IRAM_ATTR isrDown()   { uint32_t n = millis(); if (n - lastDownMs > BTN_COOLDOWN_MS)   { lastDownMs = n;   flagDown = true; } }
void IRAM_ATTR isrSelect() { uint32_t n = millis(); if (n - lastSelectMs > BTN_COOLDOWN_MS) { lastSelectMs = n; flagSelect = true; } }

void clearAll() {
  for (int i = 0; i < 4; i++) {
    Drivers[i].enterOffSubframe();
  }
}

bool pollButtons() {
  if (flagUp) {
    flagUp = false;
    animationNumber = (animationNumber + 1) % maxAnimations;
    clearAll();
    Serial.printf("Mode -> %d\n", animationNumber);
    return true;
  }
  if (flagDown) {
    flagDown = false;
    animationNumber = (animationNumber + maxAnimations - 1) % maxAnimations;
    clearAll();
    Serial.printf("Mode -> %d\n", animationNumber);
    return true;
  }
  if (flagSelect) {
    flagSelect = false;
    brightnessIdx = (brightnessIdx + 1) % NUM_BRIGHTNESS;
    Serial.printf("Brightness level -> %u\n", brightnessIdx);
  }
  return false;
}

bool waitOrAbort(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    if (pollButtons()) return true;
    delay(5);
  }
  return false;
}

void hueToRGB(uint16_t hue, uint8_t& r, uint8_t& g, uint8_t& b) {
  hue %= 1536;
  uint8_t region = hue / 256;
  uint8_t offset = hue % 256;
  switch (region) {
    case 0: r = 255;          g = offset;       b = 0;            break;
    case 1: r = 255 - offset; g = 255;          b = 0;            break;
    case 2: r = 0;            g = 255;          b = offset;       break;
    case 3: r = 0;            g = 255 - offset; b = 255;          break;
    case 4: r = offset;       g = 0;            b = 255;          break;
    default:r = 255;          g = 0;            b = 255 - offset; break;
  }
}

uint8_t frameR[24], frameG[24], frameB[24];
uint16_t rainbowPhase = 0;
uint8_t  nextDriver   = 0;

void stepRainbowTdm() {
  const BrightnessPreset& br = BRIGHTNESS_PRESETS[brightnessIdx];
  for (uint8_t d = 0; d < 4; d++) Drivers[d].enterRedSubframe();
  delayMicroseconds(br.redUs);

  for (uint8_t d = 0; d < 4; d++) Drivers[d].enterGbSubframe(br.blueGain, br.greenGain);
  uint32_t t0 = micros();
  if (nextDriver == 0) {
    rainbowPhase = (rainbowPhase + 14) % 1536;
    for (uint8_t y = 0; y < 24; y++) {
      uint16_t hue = (uint16_t)(1536 - (rainbowPhase % 1536) + y * 64) % 1536;
      hueToRGB(hue, frameR[y], frameG[y], frameB[y]);
    }
  }
  uint8_t base = nextDriver * LP5860_NUM_ROWS;
  Drivers[nextDriver].setRowsRGB(&frameR[base], &frameG[base], &frameB[base]);
  nextDriver = (nextDriver + 1) & 0x03;

  uint32_t elapsed = micros() - t0;
  if (elapsed < br.gbUs) delayMicroseconds(br.gbUs - elapsed);

  if (br.offUs > 0) {
    for (uint8_t d = 0; d < 4; d++) Drivers[d].enterOffSubframe();
    delayMicroseconds(br.offUs);
  }
}

void flashColor(uint8_t r, uint8_t g, uint8_t b) {
  for (int i = 0; i < 4; i++) {
    Drivers[i].setBlockColour(r, g, b);
  }
  if (waitOrAbort(150)) return;
  clearAll();
  waitOrAbort(150);
}

void setup() {
  Serial.begin(115200);
  delay(200);

  pinMode(BTN_UP, INPUT);
  pinMode(BTN_DOWN, INPUT);
  pinMode(BTN_SELECT, INPUT);
  attachInterrupt(digitalPinToInterrupt(BTN_UP),     isrUp,     FALLING);
  attachInterrupt(digitalPinToInterrupt(BTN_DOWN),   isrDown,   FALLING);
  attachInterrupt(digitalPinToInterrupt(BTN_SELECT), isrSelect, FALLING);

  Drivers[0].interfaceInit(SDA_PIN, SCL_PIN);
  for (int i = 0; i < 4; i++) {
    Drivers[i].initFireflyRgbMode();
  }
  // Pre-seed rainbow frame
  for (uint8_t y = 0; y < 24; y++) {
    hueToRGB((y * 64) % 1536, frameR[y], frameG[y], frameB[y]);
  }
  for (uint8_t d = 0; d < 4; d++) {
    Drivers[d].setRowsRGB(&frameR[d * 6], &frameG[d * 6], &frameB[d * 6]);
  }
  Serial.println("Firefly Badge Demonstration Ready (Mode 0: Rainbow)");
}

void loop() {
  pollButtons();

  switch (animationNumber) {
    case 0:
      stepRainbowTdm();
      break;

    case 1:
      // Launch Timer Progress Bar (bottom to top, full-width blue rows)
      for (int d = 0; d < 4; d++) {
        for (int j = 1; j <= 6; j++) {
          Drivers[d].lightNumberOfRows(j, COLOR_BLUE);
          if (waitOrAbort(150)) return;
        }
      }
      if (waitOrAbort(500)) return;
      clearAll();
      waitOrAbort(300);
      break;

    case 2:
      // Launch Intimation (Green flash)
      flashColor(0, 255, 0);
      break;

    case 3:
      // Transition Animation (Red flash — now actually works!)
      flashColor(255, 0, 0);
      break;

    case 4:
      // Injection Timer (3 stacked 6-row blue bars on Drivers 1..3)
      for (int j = 1; j <= 6; j++) {
        Drivers[1].lightNumberOfRows(j, COLOR_BLUE);
        Drivers[2].lightNumberOfRows(j, COLOR_BLUE);
        Drivers[3].lightNumberOfRows(j, COLOR_BLUE);
        if (waitOrAbort(250)) return;
      }
      if (waitOrAbort(400)) return;
      clearAll();
      waitOrAbort(300);
      break;

    case 5:
      // Injection Intimation (sequential green flashes on FF1, FF2, FF3)
      for (int d = 3; d >= 1; d--) {
        for (int k = 0; k < 5; k++) {
          Drivers[d].setBlockColour(0, 255, 0);
          if (waitOrAbort(100)) return;
          Drivers[d].enterOffSubframe();
          if (waitOrAbort(100)) return;
        }
      }
      break;

    default:
      animationNumber = 0;
      break;
  }
}

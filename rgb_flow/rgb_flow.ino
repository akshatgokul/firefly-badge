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

// 4 Full-Spectrum RGB Rainbow Patterns (24 rows):
//   0: Vertical Rainbow Flow (smooth full-spectrum glide upward)
//   1: Reverse Double-Band Rainbow (flowing downward)
//   2: Breathing Full-Badge Rainbow (whole matrix morphs smoothly through all hues)
//   3: Center-Out Rainbow Ripple (symmetric pulse from center of badge)
const uint8_t NUM_PATTERNS = 4;
uint8_t pattern = 0;

// 4 True Brightness Levels with constant ~130 Hz TDM rate and matched R:G:B balance:
//   gbUs stays 4800 us so staggered 1-driver I2C upload (~4.5 ms) always fits inside Phase 2;
//   G & B scale via Group 2/3 hardware PWM while Red scales via redUs + offUs!
struct BrightnessPreset {
  uint16_t redUs;
  uint16_t gbUs;
  uint16_t offUs;
  uint8_t  blueGain;
  uint8_t  greenGain;
  const char* name;
};

const BrightnessPreset BRIGHTNESS_PRESETS[] = {
  { 1600, 4800,    0, 255, 135, "100%" },
  { 1040, 4800,  560, 166,  88, "65%"  },
  {  530, 4800, 1070,  84,  45, "33%"  },
  {  200, 4800, 1400,  31,  16, "12%"  },
};
const uint8_t NUM_BRIGHTNESS = sizeof(BRIGHTNESS_PRESETS) / sizeof(BRIGHTNESS_PRESETS[0]);
uint8_t brightnessIdx = 0;

// Interrupt-driven button flags (hardware already has 5.1k + 1uF RC debouncing on all 3 buttons)
volatile bool flagUp     = false;
volatile bool flagDown   = false;
volatile bool flagSelect = false;
volatile uint32_t lastUpMs     = 0;
volatile uint32_t lastDownMs   = 0;
volatile uint32_t lastSelectMs = 0;
const uint32_t BTN_COOLDOWN_MS = 180;

void IRAM_ATTR isrUp() {
  uint32_t now = millis();
  if (now - lastUpMs > BTN_COOLDOWN_MS) {
    lastUpMs = now;
    flagUp = true;
  }
}

void IRAM_ATTR isrDown() {
  uint32_t now = millis();
  if (now - lastDownMs > BTN_COOLDOWN_MS) {
    lastDownMs = now;
    flagDown = true;
  }
}

void IRAM_ATTR isrSelect() {
  uint32_t now = millis();
  if (now - lastSelectMs > BTN_COOLDOWN_MS) {
    lastSelectMs = now;
    flagSelect = true;
  }
}

// Convert hue (0..1535) to vivid saturated RGB (0..255)
void hueToRGB(uint16_t hue, uint8_t& r, uint8_t& g, uint8_t& b) {
  hue %= 1536;
  uint8_t region = hue / 256;
  uint8_t offset = hue % 256;
  switch (region) {
    case 0: r = 255;          g = offset;       b = 0;            break; // Red -> Yellow
    case 1: r = 255 - offset; g = 255;          b = 0;            break; // Yellow -> Green
    case 2: r = 0;            g = 255;          b = offset;       break; // Green -> Cyan
    case 3: r = 0;            g = 255 - offset; b = 255;          break; // Cyan -> Blue
    case 4: r = offset;       g = 0;            b = 255;          break; // Blue -> Magenta
    default:r = 255;          g = 0;            b = 255 - offset; break; // Magenta -> Red
  }
}

// Framebuffer for all 24 rows (0 = bottom .. 23 = top)
uint8_t frameR[24];
uint8_t frameG[24];
uint8_t frameB[24];

uint16_t phase = 0;
uint8_t  nextDriverToUpload = 0;

void computeRainbowFrame() {
  for (uint8_t y = 0; y < 24; y++) {
    uint16_t hue = 0;
    switch (pattern) {
      case 0: // Smooth Vertical Rainbow Flow (upward)
        hue = (uint16_t)(1536 - (phase % 1536) + y * 64) % 1536;
        break;
      case 1: // Reverse Double-Band Rainbow (downward)
        hue = (uint16_t)(phase + y * 128) % 1536;
        break;
      case 2: // Breathing Full-Badge Rainbow (unison)
        hue = phase % 1536;
        break;
      case 3: { // Center-Out Rainbow Ripple
        int dist = abs((int)y * 2 - 23); // 1..23
        hue = (uint16_t)(1536 - (phase % 1536) + dist * 64) % 1536;
        break;
      }
    }
    hueToRGB(hue, frameR[y], frameG[y], frameB[y]);
  }
}

void uploadDriverFrame(uint8_t d) {
  uint8_t baseRow = d * LP5860_NUM_ROWS;
  Drivers[d].setRowsRGB(&frameR[baseRow], &frameG[baseRow], &frameB[baseRow]);
}

void handleButtons() {
  if (flagUp) {
    flagUp = false;
    pattern = (pattern + 1) % NUM_PATTERNS;
    Serial.printf("Pattern -> %u\n", pattern);
  }
  if (flagDown) {
    flagDown = false;
    pattern = (pattern + NUM_PATTERNS - 1) % NUM_PATTERNS;
    Serial.printf("Pattern -> %u\n", pattern);
  }
  if (flagSelect) {
    flagSelect = false;
    brightnessIdx = (brightnessIdx + 1) % NUM_BRIGHTNESS;
    Serial.printf("Brightness -> %s\n", BRIGHTNESS_PRESETS[brightnessIdx].name);
  }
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

  Serial.println("\n=== Firefly Badge Full-Spectrum RGB Rainbow ===");
  for (int i = 0; i < 4; i++) {
    bool ok = Drivers[i].ping();
    Drivers[i].initFireflyRgbMode();
    uint8_t en   = Drivers[i].readRegister(Chip_Enable_Register);
    uint8_t init = Drivers[i].readRegister(Device_Initial_Register);
    uint8_t cfg1 = Drivers[i].readRegister(Device_Configuration_1_Register);
    Serial.printf("Driver %d (0x%02X): ack=%d EN=0x%02X INIT=0x%02X CFG1=0x%02X\n",
                  i, SLAVE_ADDRESS_1 + i, ok ? 1 : 0, en, init, cfg1);
  }

  // Push initial frame to all 4 drivers
  computeRainbowFrame();
  for (uint8_t d = 0; d < 4; d++) {
    uploadDriverFrame(d);
  }
  Serial.println("Ready! UP/DOWN: pattern | SELECT: brightness (100/65/33/15%)");
}

void loop() {
  handleButtons();

  const BrightnessPreset& br = BRIGHTNESS_PRESETS[brightnessIdx];

  // --- Phase 1: RED subframe (Up_Deghost=GND on drivers that have Red, OFF on others) ---
  for (uint8_t d = 0; d < 4; d++) {
    Drivers[d].enterRedSubframe();
  }
  delayMicroseconds(br.redUs);

  // --- Phase 2: GREEN + BLUE subframe (Up_Deghost=VLED-2V -> zero red leak) ---
  for (uint8_t d = 0; d < 4; d++) {
    Drivers[d].enterGbSubframe(br.blueGain, br.greenGain);
  }

  // While G+B is displaying, stagger-upload 1 driver per TDM cycle so TDM stays ~130 Hz!
  uint32_t tStart = micros();
  if (nextDriverToUpload == 0) {
    phase = (phase + 14) % 1536;
    computeRainbowFrame();
  }
  uploadDriverFrame(nextDriverToUpload);
  nextDriverToUpload = (nextDriverToUpload + 1) & 0x03;

  uint32_t elapsed = micros() - tStart;
  if (elapsed < br.gbUs) {
    delayMicroseconds(br.gbUs - elapsed);
  }

  // --- Phase 3: DARK blanking phase (when brightness < 100%) ---
  if (br.offUs > 0) {
    for (uint8_t d = 0; d < 4; d++) {
      Drivers[d].enterOffSubframe();
    }
    delayMicroseconds(br.offUs);
  }
}

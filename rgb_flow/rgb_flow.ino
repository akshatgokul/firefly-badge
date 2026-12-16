/*
 * rgb_flow.ino - Full-spectrum 24-row RGB rainbow animations for the Pixxel Firefly Badge.
 *
 * Controls:
 *   UP     (GPIO3): Next rainbow pattern
 *   DOWN   (GPIO8): Previous rainbow pattern
 *   SELECT (GPIO9): Cycle brightness (100% / 65% / 33% / 12%)
 */

#include "LP5860.h"

// Firefly Badge ESP32-C3 pinout
constexpr uint8_t PIN_VSYNC  = 0;
constexpr uint8_t PIN_VIO_EN = 1;
constexpr uint8_t PIN_UP     = 3;
constexpr uint8_t PIN_SCL    = 4;
constexpr uint8_t PIN_SDA    = 5;
constexpr uint8_t PIN_DOWN   = 8;
constexpr uint8_t PIN_SELECT = 9;

// 4 LP5860 drivers stacked bottom (0x10) to top (0x13), 6 rows each = 24 rows total
LP5860 Drivers[4] = {
    LP5860(0x10),
    LP5860(0x11),
    LP5860(0x12),
    LP5860(0x13),
};

// Rainbow patterns:
//   0: Vertical Rainbow Flow (smoothly gliding upward)
//   1: Reverse Double-Band Rainbow (flowing downward)
//   2: Breathing Full-Badge Rainbow (entire badge morphs in unison)
//   3: Center-Out Rainbow Ripple (symmetric pulse from center)
constexpr uint8_t NUM_PATTERNS = 4;
uint8_t pattern = 0;

// Constant ~130 Hz TDM brightness presets with matched R:G:B balance.
// gbUs stays at 4800 us so one staggered 198-byte I2C driver upload (~4.5 ms at 400 kHz)
// always completes inside the Green+Blue display window with zero timing jitter.
struct BrightnessPreset {
    uint16_t    redUs;
    uint16_t    gbUs;
    uint16_t    offUs;
    uint8_t     blueGain;
    uint8_t     greenGain;
    const char* label;
};

constexpr BrightnessPreset BRIGHTNESS_PRESETS[] = {
    { 1600, 4800,    0, 255, 135, "100%" },
    { 1040, 4800,  560, 166,  88, "65%"  },
    {  530, 4800, 1070,  84,  45, "33%"  },
    {  200, 4800, 1400,  31,  16, "12%"  },
};
constexpr uint8_t NUM_BRIGHTNESS = sizeof(BRIGHTNESS_PRESETS) / sizeof(BRIGHTNESS_PRESETS[0]);
uint8_t brightnessIdx = 0;

// Interrupt-driven buttons (PCB already provides 5.1k pull-up + 1uF RC debounce on each switch)
volatile bool     flagUp       = false;
volatile bool     flagDown     = false;
volatile bool     flagSelect   = false;
volatile uint32_t lastUpMs     = 0;
volatile uint32_t lastDownMs   = 0;
volatile uint32_t lastSelectMs = 0;
constexpr uint32_t BTN_COOLDOWN_MS = 180;

void IRAM_ATTR onUpPress() {
    uint32_t now = millis();
    if (now - lastUpMs > BTN_COOLDOWN_MS) { lastUpMs = now; flagUp = true; }
}

void IRAM_ATTR onDownPress() {
    uint32_t now = millis();
    if (now - lastDownMs > BTN_COOLDOWN_MS) { lastDownMs = now; flagDown = true; }
}

void IRAM_ATTR onSelectPress() {
    uint32_t now = millis();
    if (now - lastSelectMs > BTN_COOLDOWN_MS) { lastSelectMs = now; flagSelect = true; }
}

// 24-row RGB framebuffer (row 0 = bottom, row 23 = top)
uint8_t  frameR[24];
uint8_t  frameG[24];
uint8_t  frameB[24];
uint16_t phase              = 0;
uint8_t  nextDriverToUpload = 0;

void hueToRGB(uint16_t hue, uint8_t& r, uint8_t& g, uint8_t& b) {
    hue %= 1536;
    uint8_t region = hue / 256;
    uint8_t offset = hue % 256;
    switch (region) {
        case 0:  r = 255;          g = offset;       b = 0;            break; // Red -> Yellow
        case 1:  r = 255 - offset; g = 255;          b = 0;            break; // Yellow -> Green
        case 2:  r = 0;            g = 255;          b = offset;       break; // Green -> Cyan
        case 3:  r = 0;            g = 255 - offset; b = 255;          break; // Cyan -> Blue
        case 4:  r = offset;       g = 0;            b = 255;          break; // Blue -> Magenta
        default: r = 255;          g = 0;            b = 255 - offset; break; // Magenta -> Red
    }
}

void computeRainbowFrame() {
    for (uint8_t y = 0; y < 24; y++) {
        uint16_t hue = 0;
        switch (pattern) {
            case 0: // Vertical Rainbow Flow (upward)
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

void uploadDriver(uint8_t d) {
    uint8_t base = d * lp5860::NUM_ROWS;
    Drivers[d].setRowsRGB(&frameR[base], &frameG[base], &frameB[base]);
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
        Serial.printf("Brightness -> %s\n", BRIGHTNESS_PRESETS[brightnessIdx].label);
    }
}

void setup() {
    Serial.begin(115200);
    delay(200);

    pinMode(PIN_UP,     INPUT);
    pinMode(PIN_DOWN,   INPUT);
    pinMode(PIN_SELECT, INPUT);
    attachInterrupt(digitalPinToInterrupt(PIN_UP),     onUpPress,     FALLING);
    attachInterrupt(digitalPinToInterrupt(PIN_DOWN),   onDownPress,   FALLING);
    attachInterrupt(digitalPinToInterrupt(PIN_SELECT), onSelectPress, FALLING);

    LP5860::initBus(PIN_SDA, PIN_SCL, PIN_VIO_EN, PIN_VSYNC);

    Serial.println("\n=== Firefly Badge RGB Flow ===");
    for (uint8_t d = 0; d < 4; d++) {
        bool ack = Drivers[d].ping();
        Drivers[d].begin();
        Serial.printf("Driver %u (0x%02X): ack=%d EN=0x%02X INIT=0x%02X CFG1=0x%02X\n",
                      d, Drivers[d].address(), ack ? 1 : 0,
                      Drivers[d].readReg(lp5860::REG_CHIP_EN),
                      Drivers[d].readReg(lp5860::REG_DEV_INITIAL),
                      Drivers[d].readReg(lp5860::REG_DEV_CONFIG1));
    }

    computeRainbowFrame();
    for (uint8_t d = 0; d < 4; d++) {
        uploadDriver(d);
    }
    Serial.println("Ready! UP/DOWN: pattern | SELECT: brightness");
}

void loop() {
    handleButtons();

    const BrightnessPreset& br = BRIGHTNESS_PRESETS[brightnessIdx];

    // Phase 1: Red subframe
    for (uint8_t d = 0; d < 4; d++) Drivers[d].enterRedPhase();
    delayMicroseconds(br.redUs);

    // Phase 2: Green + Blue subframe (upload 1 driver per cycle inside the 4.8 ms window)
    for (uint8_t d = 0; d < 4; d++) Drivers[d].enterGbPhase(br.blueGain, br.greenGain);
    uint32_t t0 = micros();
    if (nextDriverToUpload == 0) {
        phase = (phase + 14) % 1536;
        computeRainbowFrame();
    }
    uploadDriver(nextDriverToUpload);
    nextDriverToUpload = (nextDriverToUpload + 1) & 0x03;

    uint32_t elapsed = micros() - t0;
    if (elapsed < br.gbUs) {
        delayMicroseconds(br.gbUs - elapsed);
    }

    // Phase 3: Dark blanking phase (when brightness < 100%)
    if (br.offUs > 0) {
        for (uint8_t d = 0; d < 4; d++) Drivers[d].enterOffPhase();
        delayMicroseconds(br.offUs);
    }
}

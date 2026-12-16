/*
 * LP5860.h - Minimal I2C driver for the TI LP5860 on the Pixxel Firefly Badge.
 *
 * See ../HARDWARE.md for full register map, pinout, and the PCB LED pin-swap
 * that motivates the hardware Group PWM + ~130 Hz TDM RGB architecture.
 */

#ifndef FIREFLY_LP5860_H
#define FIREFLY_LP5860_H

#include <Arduino.h>
#include <Wire.h>
#include <stddef.h>
#include <stdint.h>

namespace lp5860 {

constexpr uint32_t I2C_HZ         = 400000;
constexpr uint8_t  NUM_COLS       = 11; // SW0..SW10
constexpr uint8_t  NUM_ROWS       = 6;  // 6 RGB rows per IC (CS0..CS17)
constexpr uint8_t  BYTES_PER_COL  = NUM_ROWS * 3;
constexpr size_t   PWM_BUF_SIZE   = NUM_COLS * BYTES_PER_COL; // 198 bytes

// 10-bit LP5860 register addresses
constexpr uint16_t REG_CHIP_EN       = 0x000;
constexpr uint16_t REG_DEV_INITIAL   = 0x001;
constexpr uint16_t REG_DEV_CONFIG1   = 0x002;
constexpr uint16_t REG_DEV_CONFIG3   = 0x004;
constexpr uint16_t REG_MASTER_BRI    = 0x005;
constexpr uint16_t REG_GROUP1_BRI    = 0x006;
constexpr uint16_t REG_GROUP2_BRI    = 0x007;
constexpr uint16_t REG_GROUP3_BRI    = 0x008;
constexpr uint16_t REG_CC_GROUP1     = 0x009; // CS 3r+0 (Common Anode / Red shutoff)
constexpr uint16_t REG_CC_GROUP2     = 0x00A; // CS 3r+1 (Blue cathode)
constexpr uint16_t REG_CC_GROUP3     = 0x00B; // CS 3r+2 (Green cathode)
constexpr uint16_t REG_DOT_GRP_SEL   = 0x00C; // 55 bytes: 0x00C..0x042
constexpr uint16_t REG_DOT_CURRENT   = 0x100; // 198 bytes: 0x100..0x1C5
constexpr uint16_t REG_DOT_PWM       = 0x200; // 198 bytes: 0x200..0x2C5 (8-bit mode)
constexpr uint16_t REG_RESET         = 0x0A9;

// Dev_initial (0x001): Max_Line=11 (0xB << 3), Mode_1 (0 << 1), PWM=125kHz (0)
constexpr uint8_t DEV_INITIAL_11L_MODE1 = 0x58;

// Dev_config1 (0x002): SW_BLK=0.5us (1 << 3), Linear PWM, PhaseShift=off, CS_Delay=off
constexpr uint8_t DEV_CONFIG1_SWBLK05   = 0x08;

// Dev_config3 (0x004): [7:6] Down_Deghost, [5:4] Up_Deghost, [3:1] Max_Current, [0] Up_En
constexpr uint8_t DEV_CONFIG3_RED_PHASE = 0xF7; // Down=Strong, Up=GND,     15mA, Up_En=1
constexpr uint8_t DEV_CONFIG3_GB_PHASE  = 0xC7; // Down=Strong, Up=VLED-2V, 15mA, Up_En=1
constexpr uint8_t DEV_CONFIG3_OFF_PHASE = 0x06; // Down=Off,    Up=VLED-2V, 15mA, Up_En=0

} // namespace lp5860

class LP5860 {
  public:
    explicit LP5860(uint8_t addr5bit);

    // Initializes shared I2C bus and hardware-resets all LP5860 chips via VIO_EN.
    static void initBus(uint8_t sdaPin, uint8_t sclPin, uint8_t vioEnPin, uint8_t vsyncPin);

    bool    ping() const;
    uint8_t writeReg(uint16_t reg10bit, uint8_t value) const;
    uint8_t writeRegs(uint16_t startReg10bit, const uint8_t* data, size_t len) const;
    uint8_t readReg(uint16_t reg10bit) const;

    // Resets the IC and configures hardware Group 1/2/3 PWM mapping for TDM RGB.
    void begin();

    // Updates all 6 rows (row 0 = bottom .. row 5 = top) in standard RGB.
    void setRowsRGB(const uint8_t r[lp5860::NUM_ROWS],
                    const uint8_t g[lp5860::NUM_ROWS],
                    const uint8_t b[lp5860::NUM_ROWS]);

    // Single 5-byte I2C burst switches (registers 0x004..0x008) for TDM subframes.
    void enterRedPhase() const;
    void enterGbPhase(uint8_t blueGain = 0xFF, uint8_t greenGain = 0x85) const;
    void enterOffPhase() const;

    uint8_t address() const { return _addr5bit; }
    bool    hasRed()  const { return _hasRed; }

  private:
    uint8_t _addr5bit;
    bool    _hasRed;

    uint8_t slaveAddrFor(uint16_t reg10bit) const {
        return (uint8_t)((_addr5bit << 2) | ((reg10bit >> 8) & 0x03));
    }
};

#endif // FIREFLY_LP5860_H

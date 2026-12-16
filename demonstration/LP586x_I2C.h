/*
 * LP586x_I2C.h - Library for interfacing with LP586x devices using I2C
 * Created by Krishna Swaroop, 12/01/2025
 * Released into the public domain.
 *
 * Firefly Badge Hardware Note (verified on PCB + hardware):
 *   The NH-B2020RGBA-HF LEDs on the Firefly Badge PCB have:
 *     - Pad 1 (Common Anode +)  -> CS(3*row + 0)  [ch0]
 *     - Pad 4 (Blue Cathode -)  -> CS(3*row + 1)  [ch1]
 *     - Pad 2 (Green Cathode -) -> CS(3*row + 2)  [ch2]
 *     - Pad 3 (Red Cathode -)   -> SW(col)
 *
 *   Because Common Anode is on CS(3*row+0), Down_Deghost supplies VLED to each
 *   row's common anode whenever ch0 is OFF:
 *     - Green & Blue light up cleanly per row when Up_Deghost = VLED-2V (0xC7)
 *       and ch0 PWM = 0.
 *     - Red lights up per row when Up_Deghost = GND (0xF7), controlled by
 *       inverted PWM on ch0 (0x00 = full Red, 0xFF = off).
 *   Using LP5860's 3 hardware Group Brightness registers (0x006..0x008), we
 *   time-multiplex Red and Green+Blue subframes at >130 Hz in a single 5-byte
 *   I2C write per driver for smooth, flicker-free full-spectrum RGB!
 */

#ifndef LP586X_I2C_H
#define LP586X_I2C_H

#include <Arduino.h>
#include <Wire.h>
#include <stddef.h>
#include <stdint.h>

#define I2C_FREQUENCY  400000

/***************************************************************************//**
 * Matrix dimensions per LP5860 driver on Firefly Badge
 ******************************************************************************/
#define LP5860_NUM_COLS      11
#define LP5860_NUM_ROWS      6
#define LP5860_BYTES_PER_COL (LP5860_NUM_ROWS * 3)
#define LP5860_PWM_BUF_SIZE  (LP5860_NUM_COLS * LP5860_BYTES_PER_COL) // 198 bytes

/***************************************************************************//**
 * Register Dev_initial Value
 ******************************************************************************/
#define Max_Line_11                        0xB // default
#define Max_Line_10                        0xA
#define Max_Line_9                         0x9
#define Max_Line_8                         0x8
#define Max_Line_7                         0x7
#define Max_Line_6                         0x6
#define Max_Line_5                         0x5
#define Max_Line_4                         0x4
#define Max_Line_3                         0x3
#define Max_Line_2                         0x2
#define Max_Line_1                         0x1

#define Mode_3_1                           0x3 // default (16-bit PWM with VSYNC)
#define Mode_3                             0x2 // 16-bit PWM with VSYNC
#define Mode_2                             0x1 // 8-bit PWM with VSYNC
#define Mode_1                             0x0 // 8-bit PWM immediate update (no VSYNC)

#define PWM_Frequency_62_5k                0x1
#define PWM_Frequency_125k                 0x0 // default

/***************************************************************************//**
 * Register Dev_config1 Value
 ******************************************************************************/
#define SW_BLK_05us                        0x1
#define SW_BLK_1us                         0x0 // default

#define PWM_Scale_Exponential              0x1
#define PWM_Scale_Linear                   0x0 // default

#define PWM_PhaseShift_on                  0x1
#define PWM_PhaseShift_off                 0x0 // default

#define CS_Delay_on                        0x1
#define CS_Delay_off                       0x0 // default

/***************************************************************************//**
 * Register Dev_config2 Value
 ******************************************************************************/
#define Comp_Group3_3clock                 0x3
#define Comp_Group3_2clock                 0x2
#define Comp_Group3_1clock                 0x1
#define Comp_Group3_Off                    0x0 // default

#define Comp_Group2_3clock                 0x3
#define Comp_Group2_2clock                 0x2
#define Comp_Group2_1clock                 0x1
#define Comp_Group2_Off                    0x0 // default

#define Comp_Group1_3clock                 0x3
#define Comp_Group1_2clock                 0x2
#define Comp_Group1_1clock                 0x1
#define Comp_Group1_Off                    0x0 // default

#define LOD_Removal_En                     0x1
#define LOD_Removal_Off                    0x0 // default

#define LSD_Removal_En                     0x1
#define LSD_Removal_Off                    0x0 // default

/***************************************************************************//**
 * Register Dev_config3 Value
 ******************************************************************************/
#define Down_Deghost_Strong                0x3
#define Down_Deghost_Medium                0x2
#define Down_Deghost_Weak                  0x1 // default
#define Down_Deghost_off                   0x0

#define Up_Deghost_GND                     0x3
#define Up_Deghost_3                       0x2
#define Up_Deghost_2_5                     0x1
#define Up_Deghost_2                       0x0 // default

#define Maximum_Current_50                 0x7
#define Maximum_Current_40                 0x6
#define Maximum_Current_30                 0x5
#define Maximum_Current_20                 0x4
#define Maximum_Current_15                 0x3 // default
#define Maximum_Current_10                 0x2
#define Maximum_Current_5                  0x1
#define Maximum_Current_3                  0x0

#define Up_Deghost_En                      0x1 // default
#define Up_Deghost_Off                     0x0

/***************************************************************************//**
 * Group Selection
 ******************************************************************************/
#define Group3                             0x3
#define Group2                             0x2
#define Group1                             0x1
#define Group_None                         0x0 // default

/***************************************************************************//**
 * PWM Values
 ******************************************************************************/
#define PWM_Global_Max                     0xff
#define PWM_Group_Max                      0xff
#define PWM_Dot_Max                        0xff

/***************************************************************************//**
 * Slave Address (5-bit chip address)
 ******************************************************************************/
#define SLAVE_ADDRESS  0x15 // Broadcast
#define SLAVE_ADDRESS1 0x10 // U6 (bottom 6 rows)
#define SLAVE_ADDRESS2 0x11 // U7 (rows 6..11)
#define SLAVE_ADDRESS3 0x12 // U8 (rows 12..17)
#define SLAVE_ADDRESS4 0x13 // U9 (top 6 rows)

/***************************************************************************//**
 * Register Address (10-bit)
 ******************************************************************************/
#define Chip_Enable_Register               0x000
#define Device_Initial_Register            0x001
#define Device_Configuration_1_Register    0x002
#define Device_Configuration_2_Register    0x003
#define Device_Configuration_3_Register    0x004

#define LED_Group_Selection_Register_start 0x00C // 0x00C to 0x042 (55 bytes)
#define LED_Dot_Onoff_Register_start       0x043 // 0x043 to 0x063

/* Hardware channel current groups:
 *   0x009 (CS 3r+0) = Common Anode / Red shutoff sink
 *   0x00A (CS 3r+1) = Blue cathode
 *   0x00B (CS 3r+2) = Green cathode
 */
#define Color_Group_R_Current_Register     0x009
#define Color_Group_B_Current_Register     0x00A
#define Color_Group_G_Current_Register     0x00B
#define LED_Dot_Current_Register_Start     0x100 // 0x100 to 0x1C5

#define Master_Brightness_Register         0x005
#define Group_1_Brightness_Register        0x006
#define Group_2_Brightness_Register        0x007
#define Group_3_Brightness_Register        0x008
#define LED_Dot_Brightness_Register_Start  0x200 // 0x200 to 0x2C5 (8-bit)

#define Fault_State_Register               0x064
#define LED_Dot_LOD_Register_start         0x065 // 0x065 to 0x085
#define LED_Dot_LSD_Register_start         0x086 // 0x086 to 0x0A6

#define LOD_Clear_Register                 0x0A7
#define LSD_Clear_Register                 0x0A8
#define Reset_Register                     0x0A9

/***************************************************************************//**
 * Register Values
 ******************************************************************************/
#define Chip_Disable                       0x00
#define Chip_Enable                        0x01

#define LOD_Clear_En                       0xff
#define LSD_Clear_En                       0xff
#define Reset_En                           0xff


class LP586X_I2C {
    private:
        uint8_t _enablePin;
        uint8_t _syncPin;
        uint8_t _currentSlaveAddr;
        uint8_t _slaveAddr5bit;
        bool    _hasRed;

        uint8_t _slaveAddrForReg(uint16_t regAddr10bit) const;

    public:
        LP586X_I2C() : _enablePin(0), _syncPin(0), _currentSlaveAddr(0), _slaveAddr5bit(0), _hasRed(false) {}

        LP586X_I2C(uint8_t slaveAddress, uint8_t enablePin, uint8_t syncPin);

        void interfaceInit(uint8_t sdaPin, uint8_t sclPin);

        bool ping();
        uint8_t writeRegister(uint16_t regAddr10bit, uint8_t data);
        uint8_t writeRegisters(uint16_t startRegAddr10bit, const uint8_t* data, size_t len);
        uint8_t readRegister(uint16_t regAddr10bit);

        void disableDevice();
        void enableDevice();
        void initializeSync();
        void sendSync();

        void chip_Standby();
        void chip_Normal();
        void softwareReset();

        void setDataRefreshMode(uint8_t Data_Ref_Mode);
        void setDeviceInitialRegister(uint8_t Max_Line, uint8_t Data_Ref_Mode, uint8_t PWM_Frequency);
        void setDeviceConfigReg1(uint8_t SW_BLK, uint8_t PWM_Scale_Mode, uint8_t PWM_Phase_Shift, uint8_t CS_ON_Shift);
        void setDeviceConfigReg2(uint8_t Comp_Group3, uint8_t Comp_Group2, uint8_t Comp_Group1, uint8_t LOD_removal, uint8_t LSD_removal);
        void setDeviceConfigReg3(uint8_t Down_Deghost, uint8_t Up_Deghost, uint8_t Maximum_Current, uint8_t Up_Deghost_enable);

        void setGlobalBrightness(uint8_t PWM_Global);

        void R_current_set(uint8_t current);
        void G_current_set(uint8_t current);
        void B_current_set(uint8_t current);

        /* Configure LP5860 Group 1/2/3 mapping for Firefly Badge TDM RGB:
         *   Group 1 (0x006) = ch0 (Common Anode / inverted Red)
         *   Group 2 (0x007) = ch1 (Blue)
         *   Group 3 (0x008) = ch2 (Green)
         */
        void initFireflyRgbMode();

        /* Set all 6 rows of this driver (row 0 = bottom .. row 5 = top) in standard RGB.
         * Stores (255 - r, b, g) into PWM SRAM for TDM subframe display. */
        void setRowsRGB(const uint8_t r[LP5860_NUM_ROWS],
                        const uint8_t g[LP5860_NUM_ROWS],
                        const uint8_t b[LP5860_NUM_ROWS]);

        /* TDM subframe switches (single 5-byte I2C burst writing 0x004..0x008): */
        void enterRedSubframe();
        void enterGbSubframe(uint8_t blueGain = 0xFF, uint8_t greenGain = 0x80);
        void enterOffSubframe();

        bool hasRed() const { return _hasRed; }

        /* Convenience single-phase helpers (for Green/Blue or Red solid blocks & bars) */
        void setIndLED(uint8_t row, uint8_t col, uint8_t red, uint8_t green, uint8_t blue);
        void setFrame(const uint32_t* pixels);
        void setBlockColour(uint8_t red, uint8_t green, uint8_t blue);
        void lightNumberOfRows(uint8_t numberOfRows, unsigned long colour);
        void writePwmBuffer(const uint8_t buf[LP5860_PWM_BUF_SIZE]);
};

#endif // LP586X_I2C_H

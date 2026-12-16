/*
 * LP586x_I2C.cpp - Library implementation for interfacing with LP586x devices using I2C
 * Created by Krishna Swaroop, 12/01/2025
 * Released into the public domain.
 */

#include "LP586x_I2C.h"

namespace {
bool s_busInitialized = false;
constexpr size_t I2C_BURST_CHUNK = 64; // Fits safely inside ESP32 Wire 128-byte buffer
}

LP586X_I2C::LP586X_I2C(uint8_t slaveAddress, uint8_t enablePin, uint8_t syncPin)
    : _enablePin(enablePin),
      _syncPin(syncPin),
      _currentSlaveAddr(0),
      _slaveAddr5bit(slaveAddress),
      _hasRed(false) {}

uint8_t LP586X_I2C::_slaveAddrForReg(uint16_t regAddr10bit) const {
    return (uint8_t)((_slaveAddr5bit << 2) | ((regAddr10bit >> 8) & 0x03));
}

void LP586X_I2C::interfaceInit(uint8_t sdaPin, uint8_t sclPin) {
    if (!s_busInitialized) {
        Wire.begin(sdaPin, sclPin);
        Wire.setClock(I2C_FREQUENCY);

        pinMode(_enablePin, OUTPUT);
        pinMode(_syncPin, OUTPUT);
        digitalWrite(_syncPin, LOW);
        digitalWrite(_enablePin, LOW);
        delay(10);
        digitalWrite(_enablePin, HIGH);
        delay(10);

        s_busInitialized = true;
    }
}

bool LP586X_I2C::ping() {
    _currentSlaveAddr = _slaveAddrForReg(Chip_Enable_Register);
    Wire.beginTransmission(_currentSlaveAddr);
    return Wire.endTransmission() == 0;
}

uint8_t LP586X_I2C::writeRegister(uint16_t regAddr10bit, uint8_t data) {
    _currentSlaveAddr = _slaveAddrForReg(regAddr10bit);
    uint8_t regAddr8bit = (uint8_t)(regAddr10bit & 0xFF);

    Wire.beginTransmission(_currentSlaveAddr);
    Wire.write(regAddr8bit);
    Wire.write(data);
    return Wire.endTransmission();
}

uint8_t LP586X_I2C::writeRegisters(uint16_t startRegAddr10bit, const uint8_t* data, size_t len) {
    uint8_t lastErr = 0;
    size_t offset = 0;

    while (offset < len) {
        uint16_t reg = (uint16_t)(startRegAddr10bit + offset);
        uint8_t regLow = (uint8_t)(reg & 0xFF);
        // Never cross a 256-byte page boundary in one burst because RA[9:8] is in the I2C address
        size_t pageRemaining = 256u - regLow;
        size_t chunk = len - offset;
        if (chunk > I2C_BURST_CHUNK) chunk = I2C_BURST_CHUNK;
        if (chunk > pageRemaining) chunk = pageRemaining;

        _currentSlaveAddr = _slaveAddrForReg(reg);
        Wire.beginTransmission(_currentSlaveAddr);
        Wire.write(regLow);
        Wire.write(data + offset, chunk);
        uint8_t err = Wire.endTransmission();
        if (err != 0) lastErr = err;

        offset += chunk;
    }

    return lastErr;
}

uint8_t LP586X_I2C::readRegister(uint16_t regAddr10bit) {
    _currentSlaveAddr = _slaveAddrForReg(regAddr10bit);
    uint8_t regAddr8bit = (uint8_t)(regAddr10bit & 0xFF);
    uint8_t value = 0;

    Wire.beginTransmission(_currentSlaveAddr);
    Wire.write(regAddr8bit);
    Wire.endTransmission(false);

    Wire.requestFrom(_currentSlaveAddr, (uint8_t)1);
    if (Wire.available()) {
        value = Wire.read();
    }
    return value;
}

void LP586X_I2C::disableDevice() {
    digitalWrite(_enablePin, LOW);
}

void LP586X_I2C::enableDevice() {
    digitalWrite(_enablePin, HIGH);
}

void LP586X_I2C::initializeSync() {
    digitalWrite(_syncPin, LOW);
}

void LP586X_I2C::sendSync() {
    digitalWrite(_syncPin, HIGH);
    delayMicroseconds(200);
    digitalWrite(_syncPin, LOW);
}

void LP586X_I2C::chip_Standby() {
    writeRegister(Chip_Enable_Register, Chip_Disable);
}

void LP586X_I2C::chip_Normal() {
    writeRegister(Chip_Enable_Register, Chip_Enable);
}

void LP586X_I2C::softwareReset() {
    writeRegister(Reset_Register, Reset_En);
}

void LP586X_I2C::setDataRefreshMode(uint8_t Data_Ref_Mode) {
    uint8_t data = ((Max_Line_11 & 0x0F) << 3) |
                   ((Data_Ref_Mode & 0x03) << 1) |
                   (PWM_Frequency_125k & 0x01);
    writeRegister(Device_Initial_Register, data);
}

void LP586X_I2C::setDeviceInitialRegister(uint8_t Max_Line, uint8_t Data_Ref_Mode, uint8_t PWM_Frequency) {
    uint8_t data = ((Max_Line & 0x0F) << 3) |
                   ((Data_Ref_Mode & 0x03) << 1) |
                   (PWM_Frequency & 0x01);
    writeRegister(Device_Initial_Register, data);
}

void LP586X_I2C::setDeviceConfigReg1(uint8_t SW_BLK, uint8_t PWM_Scale_Mode, uint8_t PWM_Phase_Shift, uint8_t CS_ON_Shift) {
    uint8_t data = ((SW_BLK & 0x01) << 3) |
                   ((PWM_Scale_Mode & 0x01) << 2) |
                   ((PWM_Phase_Shift & 0x01) << 1) |
                   (CS_ON_Shift & 0x01);
    writeRegister(Device_Configuration_1_Register, data);
}

void LP586X_I2C::setDeviceConfigReg2(uint8_t Comp_Group3, uint8_t Comp_Group2, uint8_t Comp_Group1, uint8_t LOD_removal, uint8_t LSD_removal) {
    uint8_t data = ((Comp_Group3 & 0x03) << 6) |
                   ((Comp_Group2 & 0x03) << 4) |
                   ((Comp_Group1 & 0x03) << 2) |
                   ((LOD_removal & 0x01) << 1) |
                   (LSD_removal & 0x01);
    writeRegister(Device_Configuration_2_Register, data);
}

void LP586X_I2C::setDeviceConfigReg3(uint8_t Down_Deghost, uint8_t Up_Deghost, uint8_t Maximum_Current, uint8_t Up_Deghost_enable) {
    uint8_t data = ((Down_Deghost & 0x03) << 6) |
                   ((Up_Deghost & 0x03) << 4) |
                   ((Maximum_Current & 0x07) << 1) |
                   (Up_Deghost_enable & 0x01);
    writeRegister(Device_Configuration_3_Register, data);
}

void LP586X_I2C::setGlobalBrightness(uint8_t PWM_Global) {
    writeRegister(Master_Brightness_Register, PWM_Global);
}

void LP586X_I2C::R_current_set(uint8_t current) {
    writeRegister(Color_Group_R_Current_Register, current);
}

void LP586X_I2C::G_current_set(uint8_t current) {
    writeRegister(Color_Group_G_Current_Register, current);
}

void LP586X_I2C::B_current_set(uint8_t current) {
    writeRegister(Color_Group_B_Current_Register, current);
}

void LP586X_I2C::initFireflyRgbMode() {
    softwareReset();
    delay(2);
    chip_Normal();
    // Mode_1 = 8-bit PWM immediate update (no VSYNC needed), 11 scan lines, 125 kHz
    setDeviceInitialRegister(Max_Line_11, Mode_1, PWM_Frequency_125k);
    // 0.5 us blanking minimizes residual red glow when ch0=255 in Red subframe; linear PWM for clean TDM
    setDeviceConfigReg1(SW_BLK_05us, PWM_Scale_Linear, PWM_PhaseShift_off, CS_Delay_off);
    // Start in clean G+B mode (Down=Strong, Up=VLED-2V -> zero red leak)
    setDeviceConfigReg3(Down_Deghost_Strong, Up_Deghost_2, Maximum_Current_15, Up_Deghost_En);
    setGlobalBrightness(0xFF);

    // Stronger ch0 sink current helps hold common anode low on R=0 rows during Red subframe
    R_current_set(0x7F);
    B_current_set(0x7F);
    G_current_set(0x48);

    // Map every dot across all 11 scan lines to Hardware Groups:
    //   CS(3r+0) -> Group 1 (01b)  [Common Anode / inverted Red]
    //   CS(3r+1) -> Group 2 (10b)  [Blue]
    //   CS(3r+2) -> Group 3 (11b)  [Green]
    uint8_t grpSel[55];
    for (uint8_t line = 0; line < LP5860_NUM_COLS; line++) {
        size_t o = (size_t)line * 5;
        grpSel[o + 0] = 0x79; // CS0=G1, CS1=G2, CS2=G3, CS3=G1
        grpSel[o + 1] = 0x9E; // CS4=G2, CS5=G3, CS6=G1, CS7=G2
        grpSel[o + 2] = 0xE7; // CS8=G3, CS9=G1, CS10=G2, CS11=G3
        grpSel[o + 3] = 0x79; // CS12=G1, CS13=G2, CS14=G3, CS15=G1
        grpSel[o + 4] = 0x0E; // CS16=G2, CS17=G3
    }
    writeRegisters(LED_Group_Selection_Register_start, grpSel, sizeof(grpSel));

    // Set Dot Current high on ch0 (0xFF) so R=0 sinks strongly, default 0x80 on B & G
    uint8_t dc[LP5860_PWM_BUF_SIZE];
    for (size_t i = 0; i < LP5860_PWM_BUF_SIZE; i += 3) {
        dc[i + 0] = 0xFF;
        dc[i + 1] = 0x80;
        dc[i + 2] = 0x80;
    }
    writeRegisters(LED_Dot_Current_Register_Start, dc, sizeof(dc));

    // Clear all PWM registers
    uint8_t zeros[LP5860_PWM_BUF_SIZE] = { 0 };
    writePwmBuffer(zeros);
    _hasRed = false;
    enterOffSubframe();
}

void LP586X_I2C::setRowsRGB(const uint8_t r[LP5860_NUM_ROWS],
                            const uint8_t g[LP5860_NUM_ROWS],
                            const uint8_t b[LP5860_NUM_ROWS]) {
    uint8_t buf[LP5860_PWM_BUF_SIZE];
    bool anyRed = false;
    for (uint8_t row = 0; row < LP5860_NUM_ROWS; row++) {
        if (r[row] > 0) anyRed = true;
        uint8_t c0 = (uint8_t)(255 - r[row]); // Inverted Red PWM on Common Anode pin
        uint8_t c1 = b[row];                  // Blue
        uint8_t c2 = g[row];                  // Green
        for (uint8_t col = 0; col < LP5860_NUM_COLS; col++) {
            size_t idx = (size_t)col * LP5860_BYTES_PER_COL + (size_t)row * 3;
            buf[idx + 0] = c0;
            buf[idx + 1] = c1;
            buf[idx + 2] = c2;
        }
    }
    _hasRed = anyRed;
    writePwmBuffer(buf);
}

void LP586X_I2C::enterRedSubframe() {
    if (!_hasRed) {
        // No Red needed on this driver: keep outputs dark with zero red leak
        enterOffSubframe();
        return;
    }
    // 0x004=Dev_config3 (Down=Strong, Up=GND, 15mA, Up_En=1 -> 0xF7)
    // 0x005=Master=0xFF, 0x006=Grp1(inv-Red)=0xFF, 0x007=Grp2(Blue)=0x00, 0x008=Grp3(Green)=0x00
    const uint8_t regs[5] = { 0xF7, 0xFF, 0xFF, 0x00, 0x00 };
    writeRegisters(Device_Configuration_3_Register, regs, sizeof(regs));
}

void LP586X_I2C::enterGbSubframe(uint8_t blueGain, uint8_t greenGain) {
    // 0x004=Dev_config3 (Down=Strong, Up=VLED-2V, 15mA, Up_En=1 -> 0xC7)
    // 0x005=Master=0xFF, 0x006=Grp1(ch0)=0x00 (common anode stays HIGH), 0x007=Blue, 0x008=Green
    const uint8_t regs[5] = { 0xC7, 0xFF, 0x00, blueGain, greenGain };
    writeRegisters(Device_Configuration_3_Register, regs, sizeof(regs));
}

void LP586X_I2C::enterOffSubframe() {
    // 0x004=Dev_config3 (Down=OFF, Up=OFF -> 0x06): completely pitch black
    const uint8_t regs[5] = { 0x06, 0xFF, 0x00, 0x00, 0x00 };
    writeRegisters(Device_Configuration_3_Register, regs, sizeof(regs));
}

void LP586X_I2C::setIndLED(uint8_t row, uint8_t col, uint8_t red, uint8_t green, uint8_t blue) {
    if (row >= LP5860_NUM_ROWS || col >= LP5860_NUM_COLS) return;
    uint16_t base = (uint16_t)(LED_Dot_Brightness_Register_Start + (col * LP5860_BYTES_PER_COL) + (row * 3));
    uint8_t rbg[3] = { (uint8_t)(255 - red), blue, green };
    writeRegisters(base, rbg, 3);
}

void LP586X_I2C::setFrame(const uint32_t* pixels) {
    uint8_t r[LP5860_NUM_ROWS], g[LP5860_NUM_ROWS], b[LP5860_NUM_ROWS];
    for (uint8_t row = 0; row < LP5860_NUM_ROWS; row++) {
        uint32_t colour = pixels[row * LP5860_NUM_COLS];
        r[row] = (colour >> 16) & 0xFF;
        g[row] = (colour >> 8) & 0xFF;
        b[row] = colour & 0xFF;
    }
    setRowsRGB(r, g, b);
}

void LP586X_I2C::setBlockColour(uint8_t red, uint8_t green, uint8_t blue) {
    uint8_t r[LP5860_NUM_ROWS], g[LP5860_NUM_ROWS], b[LP5860_NUM_ROWS];
    for (uint8_t row = 0; row < LP5860_NUM_ROWS; row++) {
        r[row] = red;
        g[row] = green;
        b[row] = blue;
    }
    setRowsRGB(r, g, b);
    if (red > 0 && green == 0 && blue == 0) {
        enterRedSubframe();
    } else if (green > 0 || blue > 0) {
        enterGbSubframe();
    } else {
        enterOffSubframe();
    }
}

void LP586X_I2C::lightNumberOfRows(uint8_t numberOfRows, unsigned long colour) {
    if (numberOfRows > LP5860_NUM_ROWS) numberOfRows = LP5860_NUM_ROWS;
    uint8_t rv = (colour >> 16) & 0xFF;
    uint8_t gv = (colour >> 8) & 0xFF;
    uint8_t bv = colour & 0xFF;

    uint8_t r[LP5860_NUM_ROWS], g[LP5860_NUM_ROWS], b[LP5860_NUM_ROWS];
    for (uint8_t row = 0; row < LP5860_NUM_ROWS; row++) {
        if (row < numberOfRows) {
            r[row] = rv;
            g[row] = gv;
            b[row] = bv;
        } else {
            r[row] = 0;
            g[row] = 0;
            b[row] = 0;
        }
    }
    setRowsRGB(r, g, b);
    if (numberOfRows == 0 || (rv == 0 && gv == 0 && bv == 0)) {
        enterOffSubframe();
    } else if (rv > 0 && gv == 0 && bv == 0) {
        enterRedSubframe();
    } else {
        enterGbSubframe();
    }
}

void LP586X_I2C::writePwmBuffer(const uint8_t buf[LP5860_PWM_BUF_SIZE]) {
    writeRegisters(LED_Dot_Brightness_Register_Start, buf, LP5860_PWM_BUF_SIZE);
}

#include "LP5860.h"

namespace {
constexpr size_t I2C_BURST_CHUNK = 64; // Safely under ESP32 Wire's 128-byte TX buffer
}

LP5860::LP5860(uint8_t addr5bit) : _addr5bit(addr5bit), _hasRed(false) {}

void LP5860::initBus(uint8_t sdaPin, uint8_t sclPin, uint8_t vioEnPin, uint8_t vsyncPin) {
    Wire.begin(sdaPin, sclPin);
    Wire.setClock(lp5860::I2C_HZ);

    pinMode(vioEnPin, OUTPUT);
    pinMode(vsyncPin, OUTPUT);
    digitalWrite(vsyncPin, LOW);

    // Hardware power-on reset for all 4 LP5860 drivers (shared VIO_EN)
    digitalWrite(vioEnPin, LOW);
    delay(10);
    digitalWrite(vioEnPin, HIGH);
    delay(10);
}

bool LP5860::ping() const {
    Wire.beginTransmission(slaveAddrFor(lp5860::REG_CHIP_EN));
    return Wire.endTransmission() == 0;
}

uint8_t LP5860::writeReg(uint16_t reg10bit, uint8_t value) const {
    Wire.beginTransmission(slaveAddrFor(reg10bit));
    Wire.write((uint8_t)(reg10bit & 0xFF));
    Wire.write(value);
    return Wire.endTransmission();
}

uint8_t LP5860::writeRegs(uint16_t startReg10bit, const uint8_t* data, size_t len) const {
    uint8_t lastErr = 0;
    size_t offset = 0;

    while (offset < len) {
        uint16_t reg = (uint16_t)(startReg10bit + offset);
        uint8_t regLow = (uint8_t)(reg & 0xFF);
        // Stop at 256-byte page boundaries because RA[9:8] is encoded in the I2C address
        size_t pageRemaining = 256u - regLow;
        size_t chunk = len - offset;
        if (chunk > I2C_BURST_CHUNK) chunk = I2C_BURST_CHUNK;
        if (chunk > pageRemaining) chunk = pageRemaining;

        Wire.beginTransmission(slaveAddrFor(reg));
        Wire.write(regLow);
        Wire.write(data + offset, chunk);
        uint8_t err = Wire.endTransmission();
        if (err != 0) lastErr = err;

        offset += chunk;
    }
    return lastErr;
}

uint8_t LP5860::readReg(uint16_t reg10bit) const {
    uint8_t sa = slaveAddrFor(reg10bit);
    Wire.beginTransmission(sa);
    Wire.write((uint8_t)(reg10bit & 0xFF));
    Wire.endTransmission(false);

    Wire.requestFrom(sa, (uint8_t)1);
    return Wire.available() ? Wire.read() : 0;
}

void LP5860::begin() {
    writeReg(lp5860::REG_RESET, 0xFF);
    delay(2);

    writeReg(lp5860::REG_CHIP_EN,     0x01);
    writeReg(lp5860::REG_DEV_INITIAL, lp5860::DEV_INITIAL_11L_MODE1);
    writeReg(lp5860::REG_DEV_CONFIG1, lp5860::DEV_CONFIG1_SWBLK05);
    writeReg(lp5860::REG_MASTER_BRI,  0xFF);

    // Analog color-group current tuning:
    //   Group 1 (CS 3r+0): max sink to hold common anode low on R=0 rows during Red phase
    //   Group 2 (CS 3r+1): Blue at max to match Green's optical efficiency
    //   Group 3 (CS 3r+2): Green dialed back for balanced Cyan/Yellow/White
    writeReg(lp5860::REG_CC_GROUP1, 0x7F);
    writeReg(lp5860::REG_CC_GROUP2, 0x7F);
    writeReg(lp5860::REG_CC_GROUP3, 0x48);

    // Map all 11 scan lines x 18 CS channels into Hardware Groups 1, 2, 3:
    //   CS(3r+0) -> Group 1 (01b), CS(3r+1) -> Group 2 (10b), CS(3r+2) -> Group 3 (11b)
    uint8_t grpSel[55];
    for (uint8_t line = 0; line < lp5860::NUM_COLS; line++) {
        size_t o = (size_t)line * 5;
        grpSel[o + 0] = 0x79; // CS0=G1, CS1=G2, CS2=G3, CS3=G1
        grpSel[o + 1] = 0x9E; // CS4=G2, CS5=G3, CS6=G1, CS7=G2
        grpSel[o + 2] = 0xE7; // CS8=G3, CS9=G1, CS10=G2, CS11=G3
        grpSel[o + 3] = 0x79; // CS12=G1, CS13=G2, CS14=G3, CS15=G1
        grpSel[o + 4] = 0x0E; // CS16=G2, CS17=G3
    }
    writeRegs(lp5860::REG_DOT_GRP_SEL, grpSel, sizeof(grpSel));

    // Max Dot Current on ch0 (strong Red shutoff), default 0x80 on Blue & Green
    uint8_t dc[lp5860::PWM_BUF_SIZE];
    for (size_t i = 0; i < lp5860::PWM_BUF_SIZE; i += 3) {
        dc[i + 0] = 0xFF;
        dc[i + 1] = 0x80;
        dc[i + 2] = 0x80;
    }
    writeRegs(lp5860::REG_DOT_CURRENT, dc, sizeof(dc));

    uint8_t zeros[lp5860::PWM_BUF_SIZE] = { 0 };
    writeRegs(lp5860::REG_DOT_PWM, zeros, sizeof(zeros));

    _hasRed = false;
    enterOffPhase();
}

void LP5860::setRowsRGB(const uint8_t r[lp5860::NUM_ROWS],
                        const uint8_t g[lp5860::NUM_ROWS],
                        const uint8_t b[lp5860::NUM_ROWS]) {
    uint8_t buf[lp5860::PWM_BUF_SIZE];
    bool anyRed = false;

    for (uint8_t row = 0; row < lp5860::NUM_ROWS; row++) {
        if (r[row] > 0) anyRed = true;
        uint8_t c0 = (uint8_t)(255 - r[row]); // Inverted Red PWM on Common Anode pin
        uint8_t c1 = b[row];                  // Blue
        uint8_t c2 = g[row];                  // Green
        for (uint8_t col = 0; col < lp5860::NUM_COLS; col++) {
            size_t idx = (size_t)col * lp5860::BYTES_PER_COL + (size_t)row * 3;
            buf[idx + 0] = c0;
            buf[idx + 1] = c1;
            buf[idx + 2] = c2;
        }
    }

    _hasRed = anyRed;
    writeRegs(lp5860::REG_DOT_PWM, buf, sizeof(buf));
}

void LP5860::enterRedPhase() const {
    if (!_hasRed) {
        enterOffPhase();
        return;
    }
    // Consecutive registers 0x004..0x008: Dev_config3, Master, Grp1(inv-Red), Grp2(Blue), Grp3(Green)
    const uint8_t regs[5] = { lp5860::DEV_CONFIG3_RED_PHASE, 0xFF, 0xFF, 0x00, 0x00 };
    writeRegs(lp5860::REG_DEV_CONFIG3, regs, sizeof(regs));
}

void LP5860::enterGbPhase(uint8_t blueGain, uint8_t greenGain) const {
    const uint8_t regs[5] = { lp5860::DEV_CONFIG3_GB_PHASE, 0xFF, 0x00, blueGain, greenGain };
    writeRegs(lp5860::REG_DEV_CONFIG3, regs, sizeof(regs));
}

void LP5860::enterOffPhase() const {
    const uint8_t regs[5] = { lp5860::DEV_CONFIG3_OFF_PHASE, 0xFF, 0x00, 0x00, 0x00 };
    writeRegs(lp5860::REG_DEV_CONFIG3, regs, sizeof(regs));
}

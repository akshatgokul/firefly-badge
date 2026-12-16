# Firefly Badge Hardware Reference

Complete standalone hardware documentation for the **Pixxel Firefly Launch Badge (Rev 0.1)**, derived from the PCB design ([`hardware/FF1-LP-Badge.pdf`](./hardware/FF1-LP-Badge.pdf)) and verified directly on hardware.

---

## 1. System Overview

| Subsystem | Component | Notes |
| :--- | :--- | :--- |
| **MCU** | `U1` — **ESP32-C3-WROOM-02-N4** | 4 MB flash, RISC-V 160 MHz, Wi-Fi + BLE, native USB Serial/JTAG |
| **LED Drivers** | `U6`, `U7`, `U8`, `U9` — **4× TI LP5860** | 11×18 constant-current LED matrix drivers on shared I2C bus |
| **LEDs** | `D3`–`D266` — **264× NationStar NH-B2020RGBA-HF** | 11 columns × 24 rows (4 stacked 11×6 blocks) |
| **Power** | `U3`, `U5` — 2× **AMS1117-ADJ** + `D1` **MBR1045CS** | Dual-input OR'd via Schottky diode (USB-C 5 V or 9 V battery via `SW5`) |
| **Buttons** | `SW1` (Reset), `SW2` (Down), `SW3` (Up), `SW4` (Select) | Active-low with hardware `5.1 kΩ` pull-up + `1 µF` RC debounce |
| **Expansion (DNP)** | `U2` — **ICM-20602** 6-axis IMU footprint | Unpopulated SPI IMU footprint on the back of the PCB |

---

## 2. ESP32-C3 Pinout (`U1`)

| GPIO | Module Pin | Net | Function |
| :---: | :---: | :--- | :--- |
| **GPIO0** | 18 | `VSYNC` | Shared LP5860 frame sync input (`U6..U9` pin 34) |
| **GPIO1** | 17 | `VIO_EN` | Shared LP5860 logic enable (`U6..U9` pin 39) and `ADDR0`/`ADDR1` high strap |
| **GPIO2** | 16 | `SPI_MISO` | Unpopulated IMU `U2` (ICM-20602 pin 4) |
| **GPIO3** | 15 | `GPIO3` | **UP** button (`SW3`), active-low, `5.1 kΩ` (`R7`) + `1 µF` (`C7`) |
| **GPIO4** | 3 | `SCL` | I2C clock (`U6..U9` pin 35), `5.1 kΩ` pull-up (`R2`) |
| **GPIO5** | 4 | `SDA` | I2C data (`U6..U9` pin 36), `5.1 kΩ` pull-up (`R1`) |
| **GPIO6** | 5 | `SPI_SCLK` | Unpopulated IMU `U2` (ICM-20602 pin 2) |
| **GPIO7** | 6 | `SPI_MOSI` | Unpopulated IMU `U2` (ICM-20602 pin 3) |
| **GPIO8** | 7 | `GPIO8` | **DOWN** button (`SW2`), active-low, `5.1 kΩ` (`R5`) + `1 µF` (`C6`) |
| **GPIO9** | 8 | `GPIO9` | **SELECT** button (`SW4`), active-low, `5.1 kΩ` (`R6`) + `1 µF` (`C9`); also ESP32-C3 `BOOT` strap |
| **GPIO10** | 10 | `SPI_~CS` | Unpopulated IMU `U2` (ICM-20602 pin 5) |
| **GPIO18** | 13 | `USB_D_N` | Native USB-C D− (`J2` via `U4` USBLC6-2SC6 ESD diode) |
| **GPIO19** | 14 | `USB_D_P` | Native USB-C D+ (`J2` via `U4` USBLC6-2SC6 ESD diode) |
| **GPIO20** | 11 | `RX` | UART0 RX (`J1` 3-pin JST header pin 1) |
| **GPIO21** | 12 | `TX` | UART0 TX (`J1` 3-pin JST header pin 3) |
| **EN** | 2 | `/NRST` | **RESET** button (`SW1` to GND) |

> **Bootloader recovery:** Hold **SELECT** (`GPIO9`), tap **RESET** (`SW1`), then release **SELECT** to force the ESP32-C3 into USB download mode.

---

## 3. Power Architecture

- **USB-C (`J2`)** feeds `U3` (AMS1117-ADJ, `R8 = 3.3 kΩ`, `R9 = 5.1 kΩ`).
- **9 V Battery (`BT1` / `J3`)** feeds `U5` (AMS1117-ADJ) through power switch `SW5`.
- Both regulator outputs are diode-OR'd through dual Schottky diode `D1` (`MBR1045CS`) and solder jumper `JP1` into the shared **`+3V3`** rail powering the ESP32-C3 and all four LP5860 `VCC`/`VLED` pins.
- Every LP5860 current-sink output (`CS0`–`CS17`) has a `100 Ω` series resistor (`R17`–`R88`).

---

## 4. LP5860 I2C Addressing & Layout

### Driver Positions (Front View, Bottom → Top)

| Driver | PCB Designator | `ADDR1` (Pin 38) | `ADDR0` (Pin 37) | 5-bit Chip Addr | Page-0 7-bit I2C Addr | Physical Rows |
| :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **0** | `U6` | `GND` | `GND` | `0x10` | `0x40` | Rows `0..5` (bottom) |
| **1** | `U7` | `GND` | `VIO_EN` | `0x11` | `0x44` | Rows `6..11` |
| **2** | `U8` | `VIO_EN` | `GND` | `0x12` | `0x48` | Rows `12..17` |
| **3** | `U9` | `VIO_EN` | `VIO_EN` | `0x13` | `0x4C` | Rows `18..23` (top) |
| *All* | *Broadcast* | — | — | `0x15` | `0x54` | All 4 ICs |

### 10-bit Register Addressing over I2C
The LP5860 packs the top 2 bits of its 10-bit register address (`RA[9:8]`) into the bottom 2 bits of the 7-bit I2C slave address:

```text
7-bit I2C slave address = (addr5bit << 2) | ((reg10bit >> 8) & 0x03)
Register address byte   = reg10bit & 0xFF
```

Because `RA[9:8]` lives in the slave address, auto-increment burst writes must **not** cross a 256-byte page boundary (`0x0FF → 0x100`, `0x1FF → 0x200`).

### Key LP5860 Registers Used

| Address | Name | Description |
| :---: | :--- | :--- |
| `0x000` | `Chip_en` | Bit 0: `1` = Normal, `0` = Standby |
| `0x001` | `Dev_initial` | `[6:3]` `Max_Line_Num` (`0xB` = 11), `[2:1]` `Data_Ref_Mode` (`0` = Mode 1, immediate 8-bit PWM), `[0]` `PWM_Fre` (`0` = 125 kHz) → `0x58` |
| `0x002` | `Dev_config1` | `[3]` `SW_BLK` (`1` = 0.5 µs), `[2]` `PWM_Scale_Mode`, `[1]` `PWM_Phase_Shift`, `[0]` `CS_ON_Shift` → `0x08` |
| `0x004` | `Dev_config3` | `[7:6]` `Down_Deghost`, `[5:4]` `Up_Deghost`, `[3:1]` `Maximum_Current` (`0x3` = 15 mA), `[0]` `Up_Deghost_Enable` |
| `0x005` | `Master_Brightness` | Global 8-bit PWM multiplier (`0x00..0xFF`) |
| `0x006`–`0x008` | `Group_1/2/3_Brightness` | 8-bit PWM multipliers for dots assigned to Groups 1, 2, 3 |
| `0x009`–`0x00B` | `CC_Group1/2/3` | 7-bit analog current gain (`0x00..0x7F`) for `CS(3r+0)`, `CS(3r+1)`, `CS(3r+2)` |
| `0x00C`–`0x042` | `Dot_grp_sel` | 55 bytes (5 bytes × 11 scan lines), 2 bits per dot selecting Group `0..3` |
| `0x100`–`0x1C5` | `Dot_current` | 198 bytes (11 scan lines × 18 CS), 8-bit per-dot analog current |
| `0x200`–`0x2C5` | `Dot_pwm` | 198 bytes (8-bit mode), dot `(col, row, ch)` at `0x200 + col * 18 + row * 3 + ch` |
| `0x0A9` | `Reset` | Write `0xFF` to software-reset all registers to power-on defaults |

---

## 5. PCB LED Pin-Swap & Full-Spectrum TDM RGB Architecture

### The Physical Pin-Swap on Rev 0.1 PCBs
The schematic assumes a standard Common-Anode-on-Pin-3 LED (`Pad 3 = Anode`, `Pad 1 = Red`, `Pad 4 = Green`, `Pad 2 = Blue`), so the PCB wires every LED as:

| Footprint Pad | Wired to LP5860 Net | Assumed by Schematic | **Actual Physical `NH-B2020RGBA-HF` Pin** |
| :---: | :--- | :--- | :--- |
| **Pad 1** | `CS(3r + 0)` (`ch0`) | Red Cathode | **Common Anode (+)** |
| **Pad 4** | `CS(3r + 1)` (`ch1`) | Green Cathode | **Blue Cathode (−)** |
| **Pad 2** | `CS(3r + 2)` (`ch2`) | Blue Cathode | **Green Cathode (−)** |
| **Pad 3** | `SW(col)` | Common Anode (+) | **Red Cathode (−)** |

### Electrical Consequences
1. **Why `Down_Deghost` is required to light anything:** Because Common Anode is wired to `CS(3r+0)` (a low-side current sink, not a high-side switch), the *only* source of `+VLED` for the LEDs is the LP5860's internal `Down_Deghost` pre-charge pull-up on `CS(3r+0)` whenever `ch0` PWM is `0`. Setting `Down_Deghost = Off` (`0x06`) makes the entire matrix pitch black.
2. **Why Green & Blue are row-wide:** For each row `r`, both Common Anode (`CS(3r+0)`) and the Blue/Green cathodes (`CS(3r+1)`, `CS(3r+2)`) are shared horizontally across all 11 LEDs in that row — `SW0..SW10` is not in the Green/Blue current path. All 11 LEDs in a row therefore share the same Green and Blue intensity (24 independently controllable horizontal RGB rows across the badge).
3. **Why Red was dark in the original firmware:** With default `Dev_config3 = 0x47`, inactive `SW` scan lines are clamped to `VLED - 2.0 V` (~1.3 V), leaving too little voltage across the Red die (`Vf ≈ 2.0 V`) between `CS(3r+0)` and `SW`. When `Up_Deghost = GND` (`0xF7`), inactive `SW` lines pull to `0 V` and Red illuminates brightly — controlled **per row** via **inverted PWM on `CS(3r+0)`** (`0x00` = common anode pulled high → full Red; `0xFF` = common anode pulled to GND → Red off). Because Red clamps the common anode down to ~2.0 V, Blue and Green (`Vf ≈ 2.7–2.8 V`) cannot conduct simultaneously with Red.

### How `LP5860` Achieves Full-Spectrum Flicker-Free RGB (~130 Hz TDM)
At startup, `LP5860::begin()` assigns every dot across all 11 scan lines to one of the three hardware Group PWM channels (`0x00C..0x042`):
- **Group 1 (`0x006`)** → all `CS(3r+0)` channels (Common Anode / inverted Red)
- **Group 2 (`0x007`)** → all `CS(3r+1)` channels (Blue)
- **Group 3 (`0x008`)** → all `CS(3r+2)` channels (Green)

Each row stores `(255 - R, B, G)` in PWM SRAM once per animation frame. Because `0x004` (`Dev_config3`), `0x005` (`Master`), and `0x006..0x008` (`Group 1/2/3`) are 5 consecutive registers, switching subframes takes **one single 5-byte I2C burst per driver**:

1. **Phase 1 — Red (`~1.6 ms` at 100%)**: `Dev_config3 = 0xF7` (`Up=GND`), `Grp1 = 0xFF`, `Grp2 = 0x00`, `Grp3 = 0x00`. Any driver whose 6 rows all have `R = 0` stays in `Off` phase (`0x06`) so there is zero residual red glow.
2. **Phase 2 — Green + Blue (`4.8 ms`)**: `Dev_config3 = 0xC7` (`Up=VLED-2V`), `Grp1 = 0x00` (common anode stays high via `Down_Deghost`), `Grp2 = blueGain`, `Grp3 = greenGain`. One driver's 198-byte PWM update (~4.5 ms at 400 kHz) is staggered inside this 4.8 ms window so the TDM cadence stays rock-solid.
3. **Phase 3 — Dark blanking (`0..1.4 ms`)**: `Dev_config3 = 0x06` (`Down_Deghost = Off`), used alongside scaled `redUs`, `blueGain`, and `greenGain` to deliver true color-balanced dimming at a constant ~130 Hz refresh rate.

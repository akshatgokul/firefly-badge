# Firefly Badge

Daily-driving Pixxel Firefly badges!

![Badge_Picture](/assets/IMG_2373.jpg)

These beauties were given to select people during the launch party of the first three Firefly satellites and worked as a REALLY cool indicator for the launch and deployment of the satellites.

The creator of the badges wants to encourage people to learn embedded electronics in a fun way. This standalone repo documents the hardware completely and ships clean, fixed firmware from scratch.

---

## Repository Layout

```text
firefly-badge/
├── README.md                  # Quickstart, controls, and roadmap
├── HARDWARE.md                # Full pinout, LP5860 register map, PCB LED pin-swap & TDM RGB guide
├── hardware/
│   └── FF1-LP-Badge.pdf       # Full PCB schematic (Rev 0.1)
├── assets/
│   └── IMG_2373.jpg
└── rgb_flow/
    ├── rgb_flow.ino           # Full-spectrum 24-row RGB rainbow firmware
    ├── LP5860.h               # Minimal LP5860 I2C driver for Firefly Badge TDM RGB
    └── LP5860.cpp
```

---

## Features & Controls (`rgb_flow`)

Runs full-spectrum 24-row RGB (Red, Orange, Yellow, Green, Cyan, Blue, Indigo, Violet, Magenta) at ~130 Hz using LP5860 hardware Group PWM + time-division multiplexing (see [`HARDWARE.md`](./HARDWARE.md#5-pcb-led-pin-swap--full-spectrum-tdm-rgb-architecture) for why this is needed on Rev 0.1 PCBs).

| Button | GPIO | Action |
| :--- | :---: | :--- |
| **UP** | `GPIO3` | Next pattern (`Vertical Flow` → `Reverse Double-Band` → `Breathing Unison` → `Center-Out Ripple`) |
| **DOWN** | `GPIO8` | Previous pattern |
| **SELECT** | `GPIO9` | Cycle brightness (`100%` → `65%` → `33%` → `12%`) |

All three buttons use falling-edge interrupts (`attachInterrupt`) with a 180 ms cooldown so taps register cleanly.

---

## Build & Flash

Connect the badge over USB-C (ESP32-C3 native USB Serial/JTAG).

### Arduino CLI
```bash
arduino-cli core install esp32:esp32
arduino-cli compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc rgb_flow
arduino-cli upload -p COM5 --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc rgb_flow
```
*(Replace `COM5` with `/dev/ttyACM0` or `/dev/cu.usbmodem*` on Linux/macOS.)*

### Arduino IDE
1. Install the **esp32** board package by Espressif Systems in Boards Manager.
2. Open `rgb_flow/rgb_flow.ino`.
3. Select **Board: ESP32C3 Dev Module**, **USB CDC On Boot: Enabled**, and your badge's port.
4. Click **Upload**.

### Serial Boot Verification (115200 baud)
```text
=== Firefly Badge RGB Flow ===
Driver 0 (0x10): ack=1 EN=0x01 INIT=0x58 CFG1=0x08
Driver 1 (0x11): ack=1 EN=0x01 INIT=0x58 CFG1=0x08
Driver 2 (0x12): ack=1 EN=0x01 INIT=0x58 CFG1=0x08
Driver 3 (0x13): ack=1 EN=0x01 INIT=0x58 CFG1=0x08
Ready! UP/DOWN: pattern | SELECT: brightness
```

---

## Roadmap

- [x] Full-spectrum RGB Flow (`rgb_flow/`)
- [x] Complete standalone hardware documentation (`HARDWARE.md` + `hardware/FF1-LP-Badge.pdf`)
- [ ] Clock (NTP / binary or bar-graph time display)
- [ ] Weather
- [ ] Audio / IMU reactive modes (with `ICM-20602` populated on `U2`)

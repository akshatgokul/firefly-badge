# Firefly Badge

Daily-driving Pixxel Firefly badges!

![Badge_Picture](/assets/IMG_2373.jpg)

These beauties were given to select people during the launch party of the first three Fireflies satellites and worked as a REALLY cool indicator for the launch and the deployment of the satellites. More info [here](https://github.com/poorawsanhsirk/Launch-Party-Badge-Software).

The creator of the badges wants to encourage people to learn embedded electronics in a fun way. This project is a thank you note to him <3

---

## TODO

- [x] RGB Flow ([`rgb_flow/`](./rgb_flow))
- [ ] Clock
- [ ] Weather
- [ ] Pong
- [ ] Tetris

---

## Sketches

- **[`rgb_flow/`](./rgb_flow)** — Full-spectrum RGB rainbow animations across all 24 rows (4 patterns + 4 brightness levels).
- **[`demonstration/`](./demonstration)** — Fixed version of the original Launch Party demonstration firmware (starts with Rainbow Flow, plus all original countdown/intimation modes with working Red, Green, and Blue).

### Controls

| Button | GPIO | `rgb_flow` | `demonstration` |
| :--- | :---: | :--- | :--- |
| **UP** | `GPIO3` | Next rainbow pattern | Next demo mode |
| **DOWN** | `GPIO8` | Previous rainbow pattern | Previous demo mode |
| **SELECT** | `GPIO9` | Cycle brightness (`100%` / `65%` / `33%` / `12%`) | Cycle brightness |

---

## Hardware & Driver Notes

### Pinout (ESP32-C3-WROOM-02)
- **I2C**: `SDA = GPIO5`, `SCL = GPIO4` (400 kHz)
- **LP5860 Control**: `VIO_EN = GPIO1`, `VSYNC = GPIO0`
- **4× LP5860 Drivers** (bottom to top, 6 rows × 11 cols each): `0x10` (`U6`), `0x11` (`U7`), `0x12` (`U8`), `0x13` (`U9`)

### Bugs Fixed from the Original Driver
1. **Operator precedence & register typos in `LP586x_I2C`**: Missing parentheses around `<<` vs `+` corrupted `Dev_initial`, `Dev_config1`, `Dev_config2`, and `Dev_config3` (which also accidentally wrote to `0x003` instead of `0x004`), and `readRegister()` never updated the I2C page address.
2. **`Mode_2` without `VSYNC`**: Switched to `Mode_1` (immediate 8-bit PWM refresh) so displays update reliably without external VSYNC pulses.
3. **PCB LED Pin-Swap (`NH-B2020RGBA-HF`) & Full-Spectrum TDM RGB**:
   - On the badge PCB, the 264 `NH-B2020RGBA-HF` LEDs have **Common Anode** wired to `CS(3r+0)`, **Blue** to `CS(3r+1)`, **Green** to `CS(3r+2)`, and **Red** to `SW(col)`.
   - Consequently, Green and Blue are powered per row through LP5860's `Down_Deghost` pull-up on `CS(3r+0)` when `Up_Deghost = VLED - 2V`, while Red only illuminates when `Up_Deghost = GND` (controlled via inverted PWM on `CS(3r+0)`).
   - `LP586x_I2C` maps the 3 channels to LP5860's hardware Group PWM registers (`0x006`–`0x008`) and time-multiplexes the Red and Green+Blue subframes at ~130 Hz for flicker-free full-spectrum RGB across all 24 rows.
4. **Responsive buttons**: Switched `UP`, `DOWN`, and `SELECT` to falling-edge interrupts (`attachInterrupt`) with cooldown debouncing so quick taps are never dropped.

---

## Build & Upload

### Arduino IDE
1. Open `rgb_flow/rgb_flow.ino` (or `demonstration/demonstration.ino`).
2. Select **ESP32C3 Dev Module** with **USB CDC On Boot: Enabled**.
3. Select the badge's COM port and click **Upload**.

### Arduino CLI
```bash
arduino-cli compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc rgb_flow
arduino-cli upload -p COM5 --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc rgb_flow
```

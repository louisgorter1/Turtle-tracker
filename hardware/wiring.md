# Hardware Wiring

All components run at 3.3 V unless noted. I2C is shared between the GNSS module and the LDC1612 sensor.

---

## Component connections

| Component | Interface | Signal | MCU pin |
|-----------|-----------|--------|---------|
| u-blox MAX-M10S GNSS | I2C | SDA | PB9 |
| u-blox MAX-M10S GNSS | I2C | SCL | PB8 |
| u-blox MAX-M10S GNSS | GPIO | EXTINT (wake) | `UBLOX_EXTINT` (board macro) |
| u-blox MAX-M10S GNSS | RF | Antenna | u.FL |
| TI LDC1612 | I2C | SDA | PB9 (shared) |
| TI LDC1612 | I2C | SCL | PB8 (shared) |
| TI LDC1612 | I2C address | — | `0x2A` (ADDR pin low) |
| TI LDC1612 | GPIO | SD (shutdown) | Pin 2 (`SENSOR_SHUTDOWN_PIN`) |
| LoRa antenna | RF | — | u.FL (on Cicerone board) |
| LiPo battery | Power | — | JST-PH connector on Cicerone board |

---

## I2C addresses

| Device | Address |
|--------|---------|
| u-blox MAX-M10S | `0x42` (default) |
| TI LDC1612 | `0x2A` |

---

## LDC1612 sensor notes

The LDC1612 measures inductance/capacitance change to detect the water surface. The SD pin is driven HIGH to put the chip into shutdown between readings, reducing quiescent current. The sensing coil is a small PCB inductor mounted on the outside of the housing; its resonant frequency shifts when submerged.

The GNSS and LDC1612 share the same I2C bus (`Wire`). Both are re-initialised in the `onLPExit` callback after the MCU wakes from STOP mode.

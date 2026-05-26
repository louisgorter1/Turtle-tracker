# Firmware

Arduino sketch for the turtle tracking tag. Targets the **Move-X Cicerone** evaluation board (STM32WL + LoRa radio) running the Move-X `LibLoRaWAN` stack.

---

## Required hardware

| Component | Notes |
|-----------|-------|
| Move-X Cicerone board | STM32WL-based, includes LoRa radio |
| u-blox MAX-M10S GNSS module | Connected via internal I2C |
| TI LDC1612 | Wet/dry capacitive sensor, external I2C |
| GNSS antenna | u.FL connector |
| LoRa antenna | u.FL connector |
| LiPo battery | JST-PH |

---

## Required libraries

Install via the Arduino Library Manager:

| Library | Author |
|---------|--------|
| `LibLoRaWAN` | Move-X |
| `SparkFun u-blox GNSS Arduino Library` | SparkFun Electronics |

The LDC1612 is driven directly via I2C (no additional library needed).

---

## Setting up credentials

1. Copy `secrets.example.h` to `secrets.h` in the same folder:
   ```
   cp firmware/turtle-tracker/secrets.example.h firmware/turtle-tracker/secrets.h
   ```
2. Open `secrets.h` and fill in the four arrays with the bytes shown in your TTN console under **End devices → [your device] → Overview**:
   - `devEUI` — device EUI (8 bytes, MSB first)
   - `appEUI` — JoinEUI / AppEUI (8 bytes)
   - `appKEY` — AppKey (16 bytes)
   - `nwkKEY` — NwkKey (same as AppKey for TTN v3)
3. **Never commit `secrets.h`** — it is listed in `.gitignore`.

---

## Flashing and joining TTN on land

1. Open `firmware/turtle-tracker/turtle-tracker.ino` in the Arduino IDE.
2. Select **Move-X Cicerone** as the board (install the Move-X board support package first).
3. Open the Serial Monitor at **115200 baud**.
4. Flash the sketch. You should see:
   ```
   Init LoRaWAN
   Init GNSS
   Init Wet/dry Sensor
   Net Joined
   ```
5. The device will remain in `WAITING_TO_SURFACE` state until the LDC1612 reads above the air threshold. For indoor testing, remove the coil from water.

---

## Key constants

| Constant | Default | Purpose |
|----------|---------|---------|
| `MIN_SEND_INTERVAL` | 180 000 ms | Minimum time between LoRaWAN transmissions |
| `FIX_ACQUISITION_WAIT` | 5 000 ms | Time the GNSS is left running to collect measurements |
| `AIR_THRESHOLD` | 99 900 000 | LDC1612 reading above this = air detected |
| `WATER_THRESHOLD` | 99 000 000 | LDC1612 reading below this = water detected |

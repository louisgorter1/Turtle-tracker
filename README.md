# Turtle Tracker — LoRaWAN GNSS Tag

**Low-cost (~£97) LoRaWAN marine wildlife tracking tag using u-blox CloudLocate for cloud-based GNSS positioning.**

Built as a Final Major Project for Year 3 Computer Science. The tag attaches to a sea turtle and transmits raw satellite signal measurements whenever the turtle surfaces. A cloud pipeline resolves the position server-side, keeping the tag's power consumption and on-time to a minimum.

![Node-RED pipeline](docs/flow-overview.png)

> **Full project report:** [docs/final-report.pdf](docs/final-report.pdf)

---

## How it works

```
Turtle surfaces
      │
      ▼
LDC1612 capacitive sensor reads > AIR_THRESHOLD
      │
      ▼
u-blox MAX-M10S collects raw UBX-RXM-MEAS50 measurements (5 s)
      │
      ▼
LoRaWAN (TTN EU868) transmits raw payload  ← ~50 bytes, fits in one frame
      │
      ▼
Node-RED / FlowFuse pipeline
  ├── Reconstructs full UBX-RXM-MEAS50 binary packet
  ├── POSTs to u-blox CloudLocate API
  └── Receives Lat / Lon / Unc68
```

The key design decision is that GPS position resolution is done **server-side** by u-blox CloudLocate rather than on the power-constrained tag. The tag only needs ~5 seconds of GNSS on-time to gather raw measurements — far less than a conventional GPS time-to-first-fix. A 3-minute minimum send interval prevents network flooding during prolonged surfacing events.

---

## Hardware

| Component | Role |
|-----------|------|
| Move-X Cicerone (STM32WL) | Main MCU + LoRa radio, low-power STOP mode |
| u-blox MAX-M10S (I2C) | Raw GNSS measurement collection (UBX-RXM-MEAS50) |
| TI LDC1612 (I2C) | Capacitive wet/dry sensor — detects surfacing |
| LiPo battery (JST-PH) | Power supply |

See [`hardware/wiring.md`](hardware/wiring.md) for pin assignments and I2C addresses.

---

## Firmware state machine

The firmware (`firmware/turtle-tracker.ino`) runs a four-state machine that minimises awake time:

```
WAITING_TO_SURFACE
    │  LDC1612 > AIR_THRESHOLD  AND  ≥3 min since last send
    ▼
ACQUIRING_FIX          (GNSS collects measurements for 5 s)
    │
    ▼
SENDING_POSITION       (poll UBX-RXM-MEAS50 → LoRaWAN transmit)
    │
    ▼
IDLE
    │  LDC1612 < WATER_THRESHOLD
    ▼
WAITING_TO_SURFACE
```

Low-power callbacks (`onLPEnter` / `onLPExit`) shut down the LDC1612 and GNSS when the MCU enters STOP mode, and reinitialise them on wake.

---

## Backend pipeline

The Node-RED pipeline runs on FlowFuse. See [`backend/README.md`](backend/README.md) for full setup instructions.

| Step | File | What it does |
|------|------|-------------|
| Decode | [`backend/functions/decode-payload-build-ubx.js`](backend/functions/decode-payload-build-ubx.js) | Decodes Base64 LoRaWAN payload → full UBX-RXM-MEAS50 binary packet with Fletcher-8 checksum |
| Format | [`backend/functions/format-ublox-cloudlocate.js`](backend/functions/format-ublox-cloudlocate.js) | Wraps UBX packet + timestamp into u-blox CloudLocate API request body |
| Locate | HTTP POST | Sends to u-blox CloudLocate API, receives Lat / Lon / Unc68 |

---

## Setup

### Firmware

1. Install required Arduino libraries — see [`firmware/README.md`](firmware/README.md).
2. Copy `firmware/secrets.example.h` → `firmware/secrets.h` and fill in your TTN credentials.
3. Flash `firmware/turtle-tracker.ino` to the Move-X Cicerone board.

### Backend

1. Import the function node scripts from `backend/functions/` into Node-RED.
2. Configure the MQTT input node with your TTN app credentials.
3. Add your u-blox Thingstream Basic Auth token to the HTTP request node.

Full details: [`backend/README.md`](backend/README.md).

---

## Results

During field testing the pipeline returned GPS coordinates with **~18 m uncertainty (Unc68)**, demonstrating that server-side GNSS resolution is viable for a low-power wildlife tracker.

<!-- Add docs/result.png here once the screenshot is redacted -->

---

## Repository structure

```
firmware/            Arduino sketch + secrets template
backend/functions/   Node-RED function node scripts
hardware/            Wiring reference
docs/                Project report and diagrams
```

---

## Tech stack

`Arduino / C++` · `LoRaWAN / TTN` · `u-blox UBX protocol` · `u-blox CloudLocate API` · `Node-RED / FlowFuse` · `MQTT`

---

## License

MIT © Louis Gorter — see [LICENSE](LICENSE).

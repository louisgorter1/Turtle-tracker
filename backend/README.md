# Backend — Node-RED Pipeline

This folder contains the two function nodes that process LoRaWAN uplinks from The Things Network and resolve a GPS position via the u-blox CloudLocate API.

---

## Pipeline overview

```
TTN (MQTT uplink)
      │
      ▼
[decode-payload-build-ubx.js]
  Decodes the Base64 LoRaWAN payload and reconstructs
  a complete UBX-RXM-MEAS50 binary message with header
  and Fletcher-8 checksum.
      │
      ▼
[format-ublox-cloudlocate.js]
  Wraps the UBX message and uplink timestamp into the
  JSON body expected by the u-blox CloudLocate REST API.
      │
      ▼
HTTP POST → u-blox CloudLocate API
      │
      ▼
Response: { Location: { Lat, Lon, Unc68 } }
```

---

## Importing into Node-RED / FlowFuse

> **TODO:** Export your working flow from Node-RED as `flow.json`
> (Hamburger menu → Export → Download) and place it here as
> `backend/flow.json`. Until then, recreate the flow manually using
> the function node scripts below.

1. Open your Node-RED / FlowFuse editor.
2. Add the following nodes in sequence:
   - **MQTT in** (TTN uplink — see configuration below)
   - **Function** — paste the contents of `functions/decode-payload-build-ubx.js`
   - **Function** — paste the contents of `functions/format-ublox-cloudlocate.js`
   - **HTTP request** (POST — see configuration below)
   - **Debug** (to display the resolved position)
3. Wire them left-to-right and deploy.

---

## Configuring the MQTT input node

| Field | Value |
|-------|-------|
| Server | `eu1.cloud.thethings.network:8883` |
| TLS | enabled |
| Username | `<your-ttn-app-id>@ttn` |
| Password | TTN API key (from TTN console → API keys) |
| Topic | `v3/<your-app-id>@ttn/devices/<device-id>/up` |
| Output | auto-detect (parsed JSON object) |

---

## Configuring the HTTP request node

| Field | Value |
|-------|-------|
| Method | POST |
| URL | *(set dynamically by the function node — leave blank)* |
| Authentication | Basic |
| Username | Your u-blox Thingstream token ID |
| Password | Your u-blox Thingstream token secret |
| Return | a parsed JSON object |

Credentials are obtained from the [u-blox Thingstream portal](https://portal.thingstream.io) under **Location Services → CloudLocate → Tokens**.

---

## Function nodes

### `functions/decode-payload-build-ubx.js`

Reads `msg.payload.uplink_message.frm_payload` (Base64), wraps it with the UBX-RXM-MEAS50 binary header (`B5 62 02 86`), calculates the Fletcher-8 checksum, and stores the result in `msg.decoded_gnss_data.as_base64`.

### `functions/format-ublox-cloudlocate.js`

Reads `msg.decoded_gnss_data.as_base64` and `msg.uplink_received_at`, builds the JSON body `{ GNSSMeasurements: { Payload, DateTime } }`, and sets `msg.url` to the CloudLocate endpoint.

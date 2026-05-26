

// --- CONFIGURATION ---
// API endpoint from the u-blox Thingstream
const UBLOX_LOCATE_API_URL = "https://locationapi.services.u-blox.com/v1/unipos/s2s/location/get";
// --- END CONFIGURATION ---

if (!msg.decoded_gnss_data || msg.decoded_gnss_data.type !== "ubx_rxm_meas50" || !msg.decoded_gnss_data.as_base64) {
    node.warn("Format u-blox Locate Req: No valid decoded UBX-RXM-MEAS50 data found or missing base64 string. Message: " + JSON.stringify(msg));
    return null;
}

let requestPayload = {};
let currentTimestampUTC = "";


if (msg.uplink_received_at) {
    try {
        let d = new Date(msg.uplink_received_at);
        const pad = (num) => (num < 10 ? '0' : '') + num;
        currentTimestampUTC = `${d.getUTCFullYear()}-${pad(d.getUTCMonth() + 1)}-${pad(d.getUTCDate())}T${pad(d.getUTCHours())}:${pad(d.getUTCMinutes())}:${pad(d.getUTCSeconds())}`;
    } catch (e) {
        node.warn("Format u-blox Locate Req: Could not parse TTN uplink_received_at: " + msg.uplink_received_at + ". Using current Node-RED time instead. Error: " + e.message);
        let d = new Date();
        const pad = (num) => (num < 10 ? '0' : '') + num;
        currentTimestampUTC = `${d.getUTCFullYear()}-${pad(d.getUTCMonth() + 1)}-${pad(d.getUTCDate())}T${pad(d.getUTCHours())}:${pad(d.getUTCMinutes())}:${pad(d.getUTCSeconds())}`;
    }
} else {
    node.warn("Format u-blox Locate Req: TTN uplink_received_at not available in message. Using current Node-RED time for DateTime field.");
    // Fallback to current time if TTN time is not available in the message
    let d = new Date();
    const pad = (num) => (num < 10 ? '0' : '') + num;
    currentTimestampUTC = `${d.getUTCFullYear()}-${pad(d.getUTCMonth() + 1)}-${pad(d.getUTCDate())}T${pad(d.getUTCHours())}:${pad(d.getUTCMinutes())}:${pad(d.getUTCSeconds())}`;
}


requestPayload = {
    "GNSSMeasurements": {
        "Payload": msg.decoded_gnss_data.as_base64, // The Base64 encoded UBX-RXM-MEAS50 string
        "DateTime": currentTimestampUTC             // Formatted timestamp in UTC
    }
};



node.log("Format u-blox Locate Req: Prepared request for " + UBLOX_LOCATE_API_URL + ". Body: " + JSON.stringify(requestPayload));

msg.payload = requestPayload; // This will be the body of the HTTP POST request
msg.headers = {
    "Content-Type": "application/json"
};
msg.url = UBLOX_LOCATE_API_URL;

return msg;
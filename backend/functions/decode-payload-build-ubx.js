let uplinkMsg = msg.payload.uplink_message;
if (!uplinkMsg || !uplinkMsg.frm_payload) {
    node.warn("GNSS Payload missing in TTN message.");
    return null;
}

//Decode the raw payload from Base64
let payloadBytes;
try {
    payloadBytes = Buffer.from(uplinkMsg.frm_payload, 'base64');
} catch (e) {
    node.error("Failed to decode frm_payload from Base64", e);
    return null;
}

//Construct full UBX-RXM-MEAS50 message
const UBX_HEADER = Buffer.from([0xB5, 0x62]);
const CLASS = 0x02;
const ID = 0x86;
const LENGTH = payloadBytes.length;
const lengthLE = Buffer.alloc(2);
lengthLE.writeUInt16LE(LENGTH);

//Build body = [CLASS, ID, LENGTH, PAYLOAD]
const body = Buffer.concat([
    Buffer.from([CLASS, ID]),
    lengthLE,
    payloadBytes
]);

//Calculate checksum (Fletcher-8 over body)
let ckA = 0, ckB = 0;
for (let i = 0; i < body.length; i++) {
    ckA = (ckA + body[i]) & 0xFF;
    ckB = (ckB + ckA) & 0xFF;
}
const checksum = Buffer.from([ckA, ckB]);

//Final message = [UBX_HEADER + body + checksum]
const fullUbxMessage = Buffer.concat([UBX_HEADER, body, checksum]);

//Base64 encode the final message
msg.decoded_gnss_data = {
    type: "ubx_rxm_meas50",
    as_base64: fullUbxMessage.toString('base64'),
    as_hex: fullUbxMessage.toString('hex'),
    original_length: payloadBytes.length
};

msg.uplink_received_at = uplinkMsg.received_at || new Date().toISOString();
msg.device_id = msg.payload.end_device_ids?.device_id || "unknown";

return msg;
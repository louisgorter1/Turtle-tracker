#include <LibLoRaWAN.h>
#include <Wire.h>                // Needed for I2C to GNSS & LDC1612
#include <u-blox_GNSS_Library.h>
#include "secrets.h"             // Copy secrets.example.h → secrets.h and fill in your keys
SFE_UBLOX_GNSS myGNSS;

#define MY_MEAS_ID UBX_RXM_MEAS50

bool net_joined = false;
bool joining_in_progress = false;

unsigned long lastSendTime = 0;
const unsigned long MIN_SEND_INTERVAL = 180000; // 3 minutes in ms


void userloop();
void onRx(uint8_t RxPort, uint8_t RxData[], uint8_t RxSize);
void onJoin(uint8_t join_ok);
void send_meas();

#define LDC1612_I2C_ADDRESS 0x2A

// Sensor register definitions
#define LDC1612_CONVERSION_RESULT_REG_START   0x00
#define LDC1612_SET_CONVERSION_TIME_REG_START   0x08
#define LDC1612_SET_CONVERSION_OFFSET_REG_START 0x0C
#define LDC1612_SET_LC_STABILIZE_REG_START      0x10
#define LDC1612_SET_FREQ_REG_START              0x14
#define LDC1612_SENSOR_CONFIG_REG               0x1A
#define LDC1612_MUL_CONFIG_REG                  0x1B
#define LDC1612_SET_DRIVER_CURRENT_REG          0x1E

#define SENSOR_SHUTDOWN_PIN 2

uint8_t customPayload[MAX_PAYLOAD_SIZE];

ubxPacket customPacket = {0, 0, 0, 0, 0, customPayload, 0, 0, SFE_UBLOX_PACKET_VALIDITY_NOT_DEFINED, SFE_UBLOX_PACKET_VALIDITY_NOT_DEFINED};

uint16_t maxWait = 500; // Wait for up to 500ms

struct CapConfig {
  uint16_t rcount;
  uint16_t offset;
  uint16_t settlecount;
  uint16_t clock_dividers;
  uint16_t config;
  uint16_t mux_config;
  uint16_t drive_current;
  uint8_t  channel;
  uint16_t delayMilli;
  uint8_t  i2c_address;
};

// Default configuration values
CapConfig sensorConfig = {
  0x0546,        // rcount
  0,             // offset
  30,            // settlecount
  (1 << 12) | 2, // clock_dividers
  0x3c81,        // config
  0x20d,         // mux_config
  0x5000,        // drive_current
  0,             // channel
  2,             // delayMilli
  LDC1612_I2C_ADDRESS
};
// Write a 16-bit value to a register
void write16bit(uint8_t reg, uint16_t value) {
  Wire.beginTransmission(sensorConfig.i2c_address);
  Wire.write(reg);
  Wire.write((uint8_t)(value >> 8)); // High byte
  Wire.write((uint8_t)(value & 0xFF)); // Low byte
  Wire.endTransmission();
}

// Read a 16-bit value from a register
uint16_t read16bit(uint8_t start_reg) {
  Wire.beginTransmission(sensorConfig.i2c_address);
  Wire.write(start_reg);
  Wire.endTransmission();
  
  Wire.requestFrom(sensorConfig.i2c_address, (uint8_t)2);
  uint16_t value = 0;
  if (Wire.available() >= 2) {
    value = ((uint16_t)Wire.read() << 8) | Wire.read();
  }
  return value;
}

void powerOn() {
  pinMode(SENSOR_SHUTDOWN_PIN, OUTPUT);
  digitalWrite(SENSOR_SHUTDOWN_PIN, LOW); // SD low = normal operation
}

void powerOff() {
  pinMode(SENSOR_SHUTDOWN_PIN, OUTPUT);
  digitalWrite(SENSOR_SHUTDOWN_PIN, HIGH); // SD high = shutdown mode
}

// Configure the sensor registers
void configureSensor() {
  // First, set sensor into sleep mode by setting bit 13 in the config register
  write16bit(LDC1612_SENSOR_CONFIG_REG, sensorConfig.config | (1 << 13));
  delay(1);
  
  write16bit(LDC1612_SET_CONVERSION_TIME_REG_START + sensorConfig.channel, sensorConfig.rcount);
  delay(1);
  
  write16bit(LDC1612_SET_CONVERSION_OFFSET_REG_START + sensorConfig.channel, sensorConfig.offset);
  delay(1);
  
  write16bit(LDC1612_SET_LC_STABILIZE_REG_START + sensorConfig.channel, sensorConfig.settlecount);
  delay(1);
  
  write16bit(LDC1612_SET_FREQ_REG_START + sensorConfig.channel, sensorConfig.clock_dividers);
  delay(1);
  
  write16bit(LDC1612_MUL_CONFIG_REG, sensorConfig.mux_config);
  delay(1);
  
  write16bit(LDC1612_SET_DRIVER_CURRENT_REG + sensorConfig.channel, sensorConfig.drive_current);
  delay(1);
  
  // Disable sleep mode to begin measurements
  write16bit(LDC1612_SENSOR_CONFIG_REG, sensorConfig.config & ~(1 << 13));
  delay(sensorConfig.delayMilli);
}

uint32_t getResult() {
  uint32_t rawValue = 0;
  uint16_t high = read16bit(LDC1612_CONVERSION_RESULT_REG_START + sensorConfig.channel * 2);
  uint16_t low  = read16bit(LDC1612_CONVERSION_RESULT_REG_START + sensorConfig.channel * 2 + 1);
  
  rawValue = ((uint32_t)high << 16) | low;
  uint32_t result = rawValue & 0x0fffffff;
  if(result == 0x0fffffff) {
    return 0;
  }
  return result;
}
#define FIX_ACQUISITION_WAIT 5000
// Thresholds for air and water detection
const uint32_t AIR_THRESHOLD = 99900000;
const uint32_t WATER_THRESHOLD = 99000000;

enum TrackerState {
  WAITING_TO_SURFACE,
  ACQUIRING_FIX,
  SENDING_POSITION,
  IDLE
};

TrackerState state = WAITING_TO_SURFACE;
unsigned long stateStartTime = 0;

void GNSS_wakeUp() {
  digitalWrite(UBLOX_EXTINT, HIGH); delay(100);
  digitalWrite(UBLOX_EXTINT, LOW);
}

void onLPEnter() {
  powerOff();
  Serial.flush();
}

void onLPExit() {
  powerOn();
  delay(2);
  Wire.begin();
  Serial.begin(115200);
  configureSensor();
  Serial.println("Woke from STOP mode");
}
void setup() {
  pinMode(UBLOX_EXTINT, OUTPUT);
  digitalWrite(UBLOX_EXTINT, LOW);
  Serial.begin(115200);
  LoRaWAN.attachLPEnter(onLPEnter);   // Callback on Low Power enter
  LoRaWAN.attachLPExit(onLPExit);     // Callback on Low Power exit
  LoRaWAN.attachLoop(userloop, 1000);
  Serial.println("Init LoRaWAN");
  

  LoRaWAN.attachRx(onRx);
  LoRaWAN.attachJoin(onJoin);
  LoRaWAN.begin(false, &Serial); // Add &Serial as second parameter to enable debug messages on console

  if (LRW_OK != LoRaWAN.setRegion(LRW_REGION_EU868))
    Serial.println("setRegion() error!");

  if (LRW_OK != LoRaWAN.setDevEUI(devEUI))
    Serial.println("setDevEUI() error!");

  if (LRW_OK != LoRaWAN.setJoinEUI(appEUI))
    Serial.println("setJoinEUI() error!");

  if (LRW_OK != LoRaWAN.setAppKey(appKEY))
    Serial.println("setAppKey() error!");

  if (LRW_OK != LoRaWAN.setNwkKey(nwkKEY))
    Serial.println("setNwkKey() error!");

  if (LRW_OK != LoRaWAN.Join(LRW_JOIN_OTAA))
    Serial.println("Join() error!");

  
  Serial.println("Init GNNS");
  Wire.begin();
  myGNSS.enableDebugging();
  if (myGNSS.begin() == false) //Connect to the u-blox module using Wire port
  {
    Serial.println(F("u-blox GNSS not detected at default I2C address. Please check wiring. Freezing."));
    while (1);
  }

  myGNSS.setI2COutput(COM_TYPE_UBX); //Set the I2C port to output UBX only (turn off NMEA noise)
  myGNSS.setPacketCfgPayloadSize(MAX_PAYLOAD_SIZE);
  myGNSS.saveConfigSelective(VAL_CFG_SUBSEC_IOPORT);

  Serial.println("Init Wet/dry Sensor");
  pinMode(SENSOR_SHUTDOWN_PIN, OUTPUT);
  powerOff();
  powerOn();
  delay(10);
  configureSensor();
  
  
}

void loop() {
  LoRaWAN.process();
}

void userloop() {

  if (!net_joined) {
    // Serial.println("Waiting for LoRaWAN network join...");
    return;
  }
  
  powerOn();
  delay(2);
  configureSensor();
  uint32_t sensorReading = getResult();
  powerOff();
  Serial.println(sensorReading);

  switch (state) {
    case WAITING_TO_SURFACE:
      Serial.println(" | State: WAITING_TO_SURFACE");
    if (sensorReading > AIR_THRESHOLD) {
      unsigned long now = millis();
      if (now - lastSendTime >= MIN_SEND_INTERVAL) {
        Serial.println(">>> Air detected! Enough time has passed, sending GNSS data.");
        lastSendTime = now;
        GNSS_wakeUp();
        state = ACQUIRING_FIX;
        stateStartTime = millis();
      } else {
        Serial.println(">>> Air detected! But too soon to send again. Skipping this surfacing.");
        state = IDLE;
      }
    }
      break;

    case ACQUIRING_FIX:
      { // Braces to create a local scope for the 'elapsed' variable
        unsigned long elapsed = millis() - stateStartTime;
        Serial.print(" | State: ACQUIRING_FIX | Waiting for GNSS... ");
        Serial.print(elapsed / 1000);
        Serial.print(" / ");
        Serial.print(FIX_ACQUISITION_WAIT / 1000);
        Serial.println("s");

        // When the timer expires, move to the next state
        if (elapsed >= FIX_ACQUISITION_WAIT /* or (myGNSS.getFixType() > 2) */) {
          Serial.println(">>> Wait finished. Transitioning to SENDING_POSITION.");
          state = SENDING_POSITION;
          stateStartTime = millis();
        }
      }
      break;

    
    case SENDING_POSITION:
      Serial.println(" | State: SENDING_POSITION");
      if (net_joined) {
        Serial.println("Network is joined. Preparing to send GNSS measurements.");
        send_meas(); // Poll GNSS and send data
        Serial.println(">>> Data sent. Transitioning to IDLE.");
        state = IDLE;

      } 
      else {
        Serial.println("!ERROR! Network connection lost. Aborting send.");
        state = IDLE;
      }
      break;

    case IDLE:
      Serial.println(" | State: IDLE");
      if (sensorReading < WATER_THRESHOLD) {
        Serial.println(">>> Water detected! Transitioning to WAITING_TO_SURFACE.");
        if (!myGNSS.powerOffWithInterrupt(0))
          Serial.println("GNSS powerOffWithInterrupt failed");
        state = WAITING_TO_SURFACE;
      }
      
      // No 'else' needed, just stay idle in the air.
      break;
  }
}
  


void send_meas(){
  uint8_t TxPort = 111;
  uint8_t TxSize = 0;
  uint8_t *TxData;

  /******************************************************************/
  customPacket.cls = UBX_CLASS_RXM; // This is the message Class
  customPacket.id = MY_MEAS_ID; // This is the message ID
  customPacket.len = 0; // Setting the len (length) to zero let's us poll the current settings
  customPacket.startingSpot = 0; // Always set the startingSpot to zero (unless you really know what you are doing)

  // Now let's read the current meas50 message. The results will be loaded into customPacket.
  bool ret = (myGNSS.sendCommand(&customPacket, maxWait) == SFE_UBLOX_STATUS_DATA_RECEIVED); // Expecting data and an ACK
  
  if (!ret){
    Serial.println(F("GNSS sendCommand poll failed!"));
    return;
  }

  if (customPacket.len == 0){
    Serial.println("Nothing to send");
    return;
  }

  TxData = customPayload;
  TxSize = customPacket.len & 0xFF;
  /******************************************************************/
  Serial.print("Sending  Message(<Port> <Size> <Data HEX format>): ");
  Serial.print(TxPort);
  Serial.print(" ");
  Serial.print(TxSize);
  Serial.print(" ");
  for (int i = 0; i < TxSize; i++) {
    Serial.printf("%02X ", TxData[i]);
  }
  Serial.println();
  
  if (LRW_OK != LoRaWAN.Send(TxPort, LRW_UNCONFIRMED_MSG, TxData, TxSize))
    Serial.println("Send() error!");
}

void onRx(uint8_t RxPort, uint8_t RxData[], uint8_t RxSize)
{
  Serial.print("Received Message(<Port> <Size> <Data HEX format>): ");
  Serial.print(RxPort);
  Serial.print(" ");
  Serial.print(RxSize);
  Serial.print(" ");
  for (int i = 0; i < RxSize; i++) {
    Serial.printf("%02X ", RxData[i]);
  }
}

void onJoin(uint8_t join_ok){
  net_joined = join_ok;
  joining_in_progress = false;
  if(join_ok){
    Serial.println("Net Joined");
  }else{
    Serial.println("Join failed");
  }
}

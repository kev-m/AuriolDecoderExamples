/**
 * Project: ESP-01S 433 MHz Auriol and TFA temperature / humidity sensor gateway (Rafter433).
 * Version: 1.0
 * Target:  ESP8266 (ESP-01S)
 * * Pinout Allocation:
 * - GPIO0 (IO0) :
 * - GPIO1 (TXD0): Available for standard Serial Debugging (One-way telemetry output to PC)
 * - GPIO2 (IO2) : RF data in
 * - GPIO3 (RXD0): RF chip Power
 */

#include <ESP8266WiFi.h>
#include <WiFiUdp.h>
#include <ArduinoOTA.h>

#include <Rafter433.h>

////////////////////////////////////////////////////////////
// CONFIGURATION
////////////////////////////////////////////////////////////
#define WIFI_HOSTNAME "auriol-gw"

// Pin Configuration
#define RF_DATA_PIN 2  // GPIO2 for the data stream
#define RX_POWER_PIN 3 // GPIO3 enables the receiver transistor

// Common: Wifi, UDP, OTA, etc
// Options: SERIAL_DEBUG, UDP_HEARTBEAT_PORT (requires DEB_VER), LED_PIN
// Requires: void disableRF();
void disableRF();
#define DEB_VER 70
#define UDP_HEARTBEAT_PORT 4242
#include "common.h"

// Instantiations
WiFiClient espClient;
unsigned long last_reconnect_attempt = 0;
unsigned long last_stats_report = 0; // Timer tracking for 5-second UDP dump

void enableRF()
{
    digitalWrite(RX_POWER_PIN, LOW);
}

void disableRF()
{
    digitalWrite(RX_POWER_PIN, HIGH);
}

/////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////
// Sensors of different protocols can share an 8-bit ID. TFA sensors are therefore keyed as
// 0x100 + ID (e.g. 0x15A) in the sensor table, the mappings and the topic names, so they
// never collide with an Auriol sensor. Auriol IDs are unchanged.
static inline uint16_t sensorKey(const Rafter433Reading &r)
{
    return r.sensor_id | (r.protocol == RAFTER433_PROTOCOL_TFA_30_3249 ? 0x100 : 0);
}

// Callback invoked when a sensor reading is decoded
void onReading(const Rafter433Reading &reading)
{
    uint16_t sensor_id = sensorKey(reading);
    uint8_t channel = reading.channel;
    float temperature_c = reading.temperature_c;
    uint8_t humidity_pct = reading.humidity_pct;
    bool battery_ok = reading.battery_ok;
    sendDebug(13);
    char jsonBuffer[1024];
    snprintf(jsonBuffer, sizeof(jsonBuffer),
        "{"
        "\"type\":\"%s\","
        "\"protocol\":\"%s\","
        "\"sensor_id\":\"%04X\","
        "\"channel\":%u,"
        "\"temperature_c\":%.1f,"
        "\"humidity_pct\":%u,"
        "\"battery\":\"%s\""
        "}",
        reading.protocol == RAFTER433_PROTOCOL_TFA_30_3249 ? "TFA" : "Auriol",
        rafter433ProtocolName(reading.protocol),
        sensor_id, 
        (unsigned int)channel, 
        temperature_c, 
        humidity_pct, 
        battery_ok ? "OK" : "Low"
    );

    sendUdp(jsonBuffer);
}
// Useful for reverse engineering a payload (e.g. finding the real battery bit).
void onRawFrame(uint8_t protocol, uint64_t raw_bits, uint8_t bit_count, uint8_t repeat_count) {
  const char *profileName = rafter433ProtocolName(protocol);

    sendDebug(14);
    char jsonBuffer[1024];
    snprintf(jsonBuffer, sizeof(jsonBuffer),
        "{"
        "\"type\":\"Auriol\","
        "\"profile\":\"%4s\","
        "\"raw_bits\":\"0x%016llX\","
        "\"bit_count\":%u,"
        "\"repeat_count\":%u"
        "}",
        profileName, 
        raw_bits, 
        bit_count, 
        repeat_count
    );

    sendUdp(jsonBuffer);
}
/////////////////////////////////////////////////////////////////////////////
void setup()
{
    // 1. Initialize power rails for the 433MHz receiver stage
    pinMode(RX_POWER_PIN, OUTPUT);
    enableRF();

    // 2. Attach the Manchester edge processing ISR
    // Initialize decoder
    rafter433Setup(RF_DATA_PIN, onReading);
    rafter433SetDebugCallback(onRawFrame);  

    // 3. Network initialization
    wifi_enable();

    // Allow hardware crystal and oscillator stages to settle
    delay(100);
}

void loop()
{
    if (wifi_enabled)
    {
        ArduinoOTA.handle();
    }

    // Process RF data - call regularly in main loop
    rafter433Process();

    // Yield execution to protect core ESP8266 Wi-Fi context layers
    yield();
}
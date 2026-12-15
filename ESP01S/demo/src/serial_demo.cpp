#include <Arduino.h>
#include <Rafter433.h>

// Mandatory: Required by the library
#define RF_DATA_PIN 2

// Optional: Project Specific
#define RF_POWER_PIN 3

// Callback invoked when a sensor reading is decoded
void onReading(const Rafter433Reading &r) {
  Serial.printf("%s 0x%02X: Channel: %d, %.1f°C, %d%% Humidity, Battery: %s%s\n",
    rafter433ProtocolName(r.protocol), r.sensor_id, r.channel, r.temperature_c, (int)r.humidity_pct,
    r.battery_ok ? "OK" : "Low", r.manual_send ? " (manual send)" : "");
}

void setup() {
  Serial.begin(115200);
  
  // Initialize RF power control (module-specific)
  pinMode(RF_POWER_PIN, OUTPUT);
  digitalWrite(RF_POWER_PIN, LOW);  // Enable RF module
  
  // Initialize decoder
  rafter433Setup(RF_DATA_PIN, onReading);
}

void loop() {
  // Process RF data - call regularly in main loop
  rafter433Process();
  yield();  // Yield to ESP8266 core tasks
}
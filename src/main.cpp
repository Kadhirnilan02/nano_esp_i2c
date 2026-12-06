#include <Arduino.h>
#include "node_config.h"
#include "protocol/i2c_protocol.h"
#include "protocol/i2c_slave.h"
#include "sensors/contact_sensor.h"
#include "sensors/sensor_manager.h"
#include "sensors/ultrasonic_sensor.h"

namespace {

const char kUsFrontName[]   = "us_front";
const char kBumpLeftName[]  = "bump_left";
const char kBumpRightName[] = "bump_right";

sensors::UltrasonicSensor g_us_front(
    0,
    kUsFrontName,
    node_cfg::kUsFrontTrigPin,
    node_cfg::kUsFrontEchoPin
);

sensors::ContactSensor g_bump_left(
    1,
    kBumpLeftName,
    node_cfg::kBumperLeftPin
);

sensors::ContactSensor g_bump_right(
    2,
    kBumpRightName,
    node_cfg::kBumperRightPin
);

sensors::SensorManager g_sensor_manager;
proto::I2cProtocol     g_protocol(g_sensor_manager);

uint32_t g_last_led_ms  = 0;
bool     g_led_state    = false;

#if defined(ENABLE_SERIAL_DIAG) && (ENABLE_SERIAL_DIAG == 1)
uint32_t g_last_diag_ms = 0;

const char* statusToStr(uint8_t status) {
    switch (status) {
        case proto::STATUS_OK:           return "OK";
        case proto::STATUS_NOT_READY:    return "NOT_READY";
        case proto::STATUS_OUT_OF_RANGE: return "OUT_OF_RANGE";
        case proto::STATUS_TIMEOUT:      return "TIMEOUT";
        case proto::STATUS_FAULT:        return "FAULT";
        case proto::STATUS_DISABLED:     return "DISABLED";
        default:                         return "UNKNOWN";
    }
}

void printDiagnostics(uint32_t now_ms) {
    if ((now_ms - g_last_diag_ms) < node_cfg::kSerialDiagPeriodMs) {
        return;
    }
    g_last_diag_ms = now_ms;

    for (uint8_t i = 0; i < g_sensor_manager.count(); ++i) {
        sensors::SensorDescriptor desc{};
        sensors::SensorSnapshot snap{};
        if (g_sensor_manager.getDescriptor(i, desc) &&
            g_sensor_manager.getSnapshot(i, snap)) {
            Serial.print('[');
            Serial.print(desc.name);
            Serial.print(F("] status="));
            Serial.print(statusToStr(snap.status));
            Serial.print(F(" val="));
            Serial.print(snap.value);
            Serial.print(F(" seq="));
            Serial.print(snap.seq);
            Serial.print(F(" proto_err="));
            Serial.println(g_protocol.lastError());
        }
    }
}
#endif

void tickHeartbeat(uint32_t now_ms) {
    if ((now_ms - g_last_led_ms) >= node_cfg::kHeartbeatHalfPeriodMs) {
        g_last_led_ms = now_ms;
        g_led_state = !g_led_state;
        digitalWrite(node_cfg::kStatusLedPin, g_led_state ? HIGH : LOW);
    }
}

}  // namespace

void setup() {
    pinMode(node_cfg::kStatusLedPin, OUTPUT);
    digitalWrite(node_cfg::kStatusLedPin, LOW);

#if defined(ENABLE_SERIAL_DIAG) && (ENABLE_SERIAL_DIAG == 1)
    Serial.begin(115200);
    Serial.print(F("ESP32 Sensor Node booting (I2C=0x"));
    Serial.print(node_cfg::kI2cAddress, HEX);
    Serial.println(F(")..."));
#endif

    // Register ultrasonics first, followed by contact bumpers (fixed R5 order).
    g_sensor_manager.registerSensor(&g_us_front);
    g_sensor_manager.registerSensor(&g_bump_left);
    g_sensor_manager.registerSensor(&g_bump_right);
    g_sensor_manager.initAll();

    proto::I2cSlave::begin(node_cfg::kI2cAddress,
                           node_cfg::kI2cSdaPin,
                           node_cfg::kI2cSclPin,
                           &g_protocol);
}

void loop() {
    const uint32_t now_ms = millis();

    g_sensor_manager.tick(now_ms);
    tickHeartbeat(now_ms);

#if defined(ENABLE_SERIAL_DIAG) && (ENABLE_SERIAL_DIAG == 1)
    printDiagnostics(now_ms);
#endif
}

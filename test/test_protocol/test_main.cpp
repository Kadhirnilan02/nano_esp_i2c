#include <string.h>
#include <unity.h>

#include "protocol/crc8.h"
#include "protocol/i2c_protocol.h"
#include "sensors/debouncer.h"
#include "sensors/sensor_base.h"
#include "sensors/sensor_manager.h"
#include "sensors/ultrasonic_math.h"

namespace {

class MockSensor : public sensors::ISensor {
public:
    MockSensor(uint8_t id,
               proto::SensorType type,
               proto::DataType dtype,
               proto::SensorUnit unit,
               int8_t scale_exp,
               const char* name,
               bool exclusive)
        : desc_{
              id,
              type,
              dtype,
              unit,
              scale_exp,
              static_cast<uint8_t>(proto::DESC_FLAG_ENABLED | proto::DESC_FLAG_ACTIVE),
              50,
              0,
              4000,
              name,
          },
          exclusive_(exclusive) {}

    void init() override {
        snap_.status = proto::STATUS_NOT_READY;
        snap_.value = 0;
        snap_.seq = 0;
        snap_.timestamp_ms = 0;
        busy_ = false;
    }

    bool tick(uint32_t now_ms, bool allow_trigger) override {
        if (exclusive_ && !allow_trigger && !busy_) {
            return false;
        }
        if (has_pending_) {
            snap_.value = pending_val_;
            snap_.status = pending_status_;
            snap_.timestamp_ms = now_ms;
            snap_.seq = static_cast<uint8_t>(snap_.seq + 1U);
            has_pending_ = false;
            busy_ = false;
            return true;
        }
        return false;
    }

    const sensors::SensorDescriptor& descriptor() const override { return desc_; }
    void readLatest(sensors::SensorSnapshot& out) const override { out = snap_; }
    bool usesExclusiveSlot() const override { return exclusive_; }
    bool isBusy() const override { return busy_; }

    void setNextReading(int32_t val, uint8_t status) {
        pending_val_ = val;
        pending_status_ = status;
        has_pending_ = true;
    }

    void setBusy(bool b) { busy_ = b; }

private:
    sensors::SensorDescriptor desc_;
    sensors::SensorSnapshot   snap_{};
    int32_t                   pending_val_    = 0;
    uint8_t                   pending_status_ = proto::STATUS_OK;
    bool                      has_pending_    = false;
    bool                      exclusive_      = false;
    bool                      busy_           = false;
};

}  // namespace

void setUp(void) {}
void tearDown(void) {}

void test_crc8_known_vector_and_corruption() {
    const uint8_t msg[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    // Standard CRC-8/SMBUS check value for "123456789" is 0xF4.
    TEST_ASSERT_EQUAL_UINT8(0xF4, proto::computeCrc8(msg, sizeof(msg)));

    uint8_t frame[10]{};
    memcpy(frame, msg, 9);
    frame[9] = proto::computeCrc8(frame, 9);
    TEST_ASSERT_TRUE(proto::verifyPacketCrc8(frame, sizeof(frame)));

    frame[4] ^= 0x01;  // Flip 1 bit
    TEST_ASSERT_FALSE(proto::verifyPacketCrc8(frame, sizeof(frame)));
}

void test_device_info_and_discovery() {
    MockSensor us(10, proto::SENSOR_TYPE_ULTRASONIC, proto::DATA_TYPE_INT32,
                  proto::UNIT_MM, 0, "us_front", true);
    MockSensor bump(20, proto::SENSOR_TYPE_CONTACT, proto::DATA_TYPE_BOOL,
                    proto::UNIT_BOOL, 0, "bumper_l", false);

    sensors::SensorManager mgr;
    TEST_ASSERT_TRUE(mgr.registerSensor(&us));
    TEST_ASSERT_TRUE(mgr.registerSensor(&bump));
    mgr.initAll();

    proto::I2cProtocol protocol(mgr);

    // 1. Query REG_DEVICE_INFO
    const uint8_t cmd_info[1] = {proto::REG_DEVICE_INFO};
    protocol.handleCommand(cmd_info, sizeof(cmd_info), 1234UL);
    TEST_ASSERT_EQUAL_UINT8(sizeof(proto::DeviceInfoPacket), protocol.responseLength());
    TEST_ASSERT_TRUE(proto::verifyPacketCrc8(protocol.responseData(), protocol.responseLength()));

    proto::DeviceInfoPacket info{};
    memcpy(&info, protocol.responseData(), sizeof(info));
    TEST_ASSERT_EQUAL_UINT16(proto::kMagicWord, info.magic);
    TEST_ASSERT_EQUAL_UINT8(proto::kProtoMajor, info.proto_major);
    TEST_ASSERT_EQUAL_UINT8(2, info.sensor_count);
    TEST_ASSERT_EQUAL_UINT32(1234UL, info.uptime_ms);

    // 2. Query REG_SENSOR_DESC for index 0 and index 1
    const uint8_t cmd_desc0[2] = {proto::REG_SENSOR_DESC, 0};
    protocol.handleCommand(cmd_desc0, sizeof(cmd_desc0), 1235UL);
    TEST_ASSERT_EQUAL_UINT8(sizeof(proto::SensorDescPacket), protocol.responseLength());
    TEST_ASSERT_TRUE(proto::verifyPacketCrc8(protocol.responseData(), protocol.responseLength()));

    proto::SensorDescPacket desc0{};
    memcpy(&desc0, protocol.responseData(), sizeof(desc0));
    TEST_ASSERT_EQUAL_UINT8(0, desc0.sensor_index);
    TEST_ASSERT_EQUAL_UINT8(10, desc0.sensor_id);
    TEST_ASSERT_EQUAL_UINT8(proto::SENSOR_TYPE_ULTRASONIC, desc0.sensor_type);
    TEST_ASSERT_EQUAL_UINT8(proto::UNIT_MM, desc0.unit);
    TEST_ASSERT_EQUAL_STRING("us_front", desc0.name);

    const uint8_t cmd_desc1[2] = {proto::REG_SENSOR_DESC, 1};
    protocol.handleCommand(cmd_desc1, sizeof(cmd_desc1), 1236UL);
    proto::SensorDescPacket desc1{};
    memcpy(&desc1, protocol.responseData(), sizeof(desc1));
    TEST_ASSERT_EQUAL_UINT8(1, desc1.sensor_index);
    TEST_ASSERT_EQUAL_UINT8(20, desc1.sensor_id);
    TEST_ASSERT_EQUAL_UINT8(proto::SENSOR_TYPE_CONTACT, desc1.sensor_type);
    TEST_ASSERT_EQUAL_UINT8(proto::UNIT_BOOL, desc1.unit);
    TEST_ASSERT_EQUAL_STRING("bumper_l", desc1.name);
}

void test_sensor_reading_and_bulk() {
    MockSensor us(0, proto::SENSOR_TYPE_ULTRASONIC, proto::DATA_TYPE_INT32,
                  proto::UNIT_MM, 0, "us_front", true);
    MockSensor bump(1, proto::SENSOR_TYPE_CONTACT, proto::DATA_TYPE_BOOL,
                    proto::UNIT_BOOL, 0, "bumper_l", false);

    sensors::SensorManager mgr;
    mgr.registerSensor(&us);
    mgr.registerSensor(&bump);
    mgr.initAll();

    us.setNextReading(452, proto::STATUS_OK);
    bump.setNextReading(1, proto::STATUS_OK);
    mgr.tick(1000UL);

    proto::I2cProtocol protocol(mgr);

    // Single reading at t=1050 (age should be 50 ms)
    const uint8_t cmd_read[2] = {proto::REG_SENSOR_READING, 0};
    protocol.handleCommand(cmd_read, sizeof(cmd_read), 1050UL);
    TEST_ASSERT_TRUE(proto::verifyPacketCrc8(protocol.responseData(), protocol.responseLength()));

    proto::SensorReadingPacket r0{};
    memcpy(&r0, protocol.responseData(), sizeof(r0));
    TEST_ASSERT_EQUAL_UINT8(proto::STATUS_OK, r0.status);
    TEST_ASSERT_EQUAL_UINT8(1, r0.seq);
    TEST_ASSERT_EQUAL_UINT16(50, r0.age_ms);
    TEST_ASSERT_EQUAL_INT32(452, r0.value);

    // Bulk reading
    const uint8_t cmd_bulk[2] = {proto::REG_BULK_READINGS, 0};
    protocol.handleCommand(cmd_bulk, sizeof(cmd_bulk), 1055UL);
    TEST_ASSERT_TRUE(proto::verifyPacketCrc8(protocol.responseData(), protocol.responseLength()));

    proto::BulkReadingsPacket bulk{};
    memcpy(&bulk, protocol.responseData(), sizeof(bulk));
    TEST_ASSERT_EQUAL_UINT8(2, bulk.total_sensors);
    TEST_ASSERT_EQUAL_UINT8(2, bulk.entry_count);
    TEST_ASSERT_EQUAL_INT32(452, bulk.entries[0].value);
    TEST_ASSERT_EQUAL_INT32(1, bulk.entries[1].value);
}

void test_invalid_index_and_unknown_cmd() {
    sensors::SensorManager mgr;
    mgr.initAll();
    proto::I2cProtocol protocol(mgr);

    const uint8_t bad_read[2] = {proto::REG_SENSOR_READING, 5};
    protocol.handleCommand(bad_read, sizeof(bad_read), 100UL);
    TEST_ASSERT_TRUE(proto::verifyPacketCrc8(protocol.responseData(), protocol.responseLength()));

    proto::SensorReadingPacket r{};
    memcpy(&r, protocol.responseData(), sizeof(r));
    TEST_ASSERT_EQUAL_UINT8(proto::kInvalidIndex, r.sensor_index);
    TEST_ASSERT_EQUAL_UINT8(proto::STATUS_INVALID_INDEX, r.status);

    const uint8_t bad_cmd[1] = {0x99};
    protocol.handleCommand(bad_cmd, sizeof(bad_cmd), 110UL);
    TEST_ASSERT_TRUE(proto::verifyPacketCrc8(protocol.responseData(), protocol.responseLength()));

    proto::ErrorPacket err{};
    memcpy(&err, protocol.responseData(), sizeof(err));
    TEST_ASSERT_EQUAL_UINT8(0xEE, err.marker);
    TEST_ASSERT_EQUAL_UINT8(proto::ERR_UNKNOWN_CMD, err.error_code);

    // Task 02 (#3): REG_ERROR_STATUS must report the command that failed (0x99), not 0x04.
    const uint8_t get_err[1] = {proto::REG_ERROR_STATUS};
    protocol.handleCommand(get_err, sizeof(get_err), 115UL);
    TEST_ASSERT_TRUE(proto::verifyPacketCrc8(protocol.responseData(), protocol.responseLength()));

    proto::ErrorPacket status_err{};
    memcpy(&status_err, protocol.responseData(), sizeof(status_err));
    TEST_ASSERT_EQUAL_UINT8(0xEE, status_err.marker);
    TEST_ASSERT_EQUAL_UINT8(0x99, status_err.last_cmd);
    TEST_ASSERT_EQUAL_UINT8(proto::ERR_UNKNOWN_CMD, status_err.error_code);

    // Task 03 (#4): Reading REG_ERROR_STATUS clears the error on subsequent reads.
    protocol.handleCommand(get_err, sizeof(get_err), 116UL);
    TEST_ASSERT_TRUE(proto::verifyPacketCrc8(protocol.responseData(), protocol.responseLength()));
    memcpy(&status_err, protocol.responseData(), sizeof(status_err));
    TEST_ASSERT_EQUAL_UINT8(0, status_err.last_cmd);
    TEST_ASSERT_EQUAL_UINT8(proto::ERR_NONE, status_err.error_code);
    TEST_ASSERT_EQUAL_UINT8(proto::ERR_NONE, protocol.lastError());
}

void test_zero_length_probe_keeps_reply_and_no_error() {
    sensors::SensorManager mgr;
    mgr.initAll();
    proto::I2cProtocol protocol(mgr);

    const uint8_t cmd_info[1] = {proto::REG_DEVICE_INFO};
    protocol.handleCommand(cmd_info, sizeof(cmd_info), 500UL);
    const uint8_t prev_len = protocol.responseLength();
    uint8_t prev_bytes[proto::kMaxWirePacket]{};
    memcpy(prev_bytes, protocol.responseData(), prev_len);

    const uint8_t dummy = 0;
    protocol.handleCommand(&dummy, 0, 510UL);
    TEST_ASSERT_EQUAL_UINT8(proto::ERR_NONE, protocol.lastError());
    TEST_ASSERT_EQUAL_UINT8(prev_len, protocol.responseLength());
    TEST_ASSERT_EQUAL_UINT8_ARRAY(prev_bytes, protocol.responseData(), prev_len);

    protocol.handleCommand(nullptr, 0, 515UL);
    TEST_ASSERT_EQUAL_UINT8(proto::ERR_NONE, protocol.lastError());
    TEST_ASSERT_EQUAL_UINT8(prev_len, protocol.responseLength());
    TEST_ASSERT_EQUAL_UINT8_ARRAY(prev_bytes, protocol.responseData(), prev_len);
}

void test_missing_index_reports_bad_arg_len() {
    sensors::SensorManager mgr;
    mgr.initAll();
    proto::I2cProtocol protocol(mgr);

    // 1. REG_SENSOR_DESC without index byte -> ERR_BAD_ARG_LEN
    const uint8_t desc_no_idx[1] = {proto::REG_SENSOR_DESC};
    protocol.handleCommand(desc_no_idx, sizeof(desc_no_idx), 200UL);
    TEST_ASSERT_EQUAL_UINT8(sizeof(proto::SensorDescPacket), protocol.responseLength());
    TEST_ASSERT_TRUE(proto::verifyPacketCrc8(protocol.responseData(), protocol.responseLength()));
    TEST_ASSERT_EQUAL_UINT8(proto::ERR_BAD_ARG_LEN, protocol.lastError());

    proto::SensorDescPacket desc_pkt{};
    memcpy(&desc_pkt, protocol.responseData(), sizeof(desc_pkt));
    TEST_ASSERT_EQUAL_UINT8(proto::kInvalidIndex, desc_pkt.sensor_index);

    const uint8_t get_err[1] = {proto::REG_ERROR_STATUS};
    protocol.handleCommand(get_err, sizeof(get_err), 201UL);
    proto::ErrorPacket err_pkt{};
    memcpy(&err_pkt, protocol.responseData(), sizeof(err_pkt));
    TEST_ASSERT_EQUAL_UINT8(proto::REG_SENSOR_DESC, err_pkt.last_cmd);
    TEST_ASSERT_EQUAL_UINT8(proto::ERR_BAD_ARG_LEN, err_pkt.error_code);

    // 2. REG_SENSOR_READING without index byte -> ERR_BAD_ARG_LEN
    const uint8_t read_no_idx[1] = {proto::REG_SENSOR_READING};
    protocol.handleCommand(read_no_idx, sizeof(read_no_idx), 210UL);
    TEST_ASSERT_EQUAL_UINT8(sizeof(proto::SensorReadingPacket), protocol.responseLength());
    TEST_ASSERT_TRUE(proto::verifyPacketCrc8(protocol.responseData(), protocol.responseLength()));
    TEST_ASSERT_EQUAL_UINT8(proto::ERR_BAD_ARG_LEN, protocol.lastError());

    proto::SensorReadingPacket read_pkt{};
    memcpy(&read_pkt, protocol.responseData(), sizeof(read_pkt));
    TEST_ASSERT_EQUAL_UINT8(proto::kInvalidIndex, read_pkt.sensor_index);
    TEST_ASSERT_EQUAL_UINT8(proto::STATUS_INVALID_INDEX, read_pkt.status);

    protocol.handleCommand(get_err, sizeof(get_err), 211UL);
    memcpy(&err_pkt, protocol.responseData(), sizeof(err_pkt));
    TEST_ASSERT_EQUAL_UINT8(proto::REG_SENSOR_READING, err_pkt.last_cmd);
    TEST_ASSERT_EQUAL_UINT8(proto::ERR_BAD_ARG_LEN, err_pkt.error_code);
}

void test_ultrasonic_pulse_to_mm_conversion() {
    TEST_ASSERT_EQUAL_INT32(0, sensors::pulseUsToMillimeters(0UL));
    TEST_ASSERT_EQUAL_INT32(1000, sensors::pulseUsToMillimeters(5831UL));
    TEST_ASSERT_EQUAL_INT32(4287, sensors::pulseUsToMillimeters(node_cfg::kUsEchoTimeoutUs));
}

void test_debouncer_ignores_glitch_and_accepts_steady_press_release() {
    sensors::Debouncer db(20UL, false);

    // 1. Short 5 ms glitch must not change stable state.
    TEST_ASSERT_FALSE(db.update(true, 100UL));
    TEST_ASSERT_FALSE(db.update(false, 105UL));
    TEST_ASSERT_FALSE(db.update(false, 130UL));

    // 2. Steady press changes state after 20 ms.
    TEST_ASSERT_FALSE(db.update(true, 200UL));
    TEST_ASSERT_FALSE(db.update(true, 219UL));
    TEST_ASSERT_TRUE(db.update(true, 220UL));

    // 3. Steady release changes state back after 20 ms.
    TEST_ASSERT_TRUE(db.update(false, 300UL));
    TEST_ASSERT_TRUE(db.update(false, 319UL));
    TEST_ASSERT_FALSE(db.update(false, 320UL));
}

void test_exclusive_slot_round_robin_prevents_crosstalk() {
    class ExclusiveStub : public sensors::ISensor {
    public:
        ExclusiveStub(uint8_t id, const char* name)
            : desc_{id, proto::SENSOR_TYPE_ULTRASONIC, proto::DATA_TYPE_INT32,
                    proto::UNIT_MM, 0, proto::DESC_FLAG_ENABLED, 60, 20, 4000, name} {}
        void init() override { busy = false; triggers = 0; }
        bool tick(uint32_t, bool allow_trigger) override {
            if (!busy && allow_trigger) {
                busy = true;
                ++triggers;
            }
            return false;
        }
        const sensors::SensorDescriptor& descriptor() const override { return desc_; }
        void readLatest(sensors::SensorSnapshot& out) const override { out = snap; }
        bool usesExclusiveSlot() const override { return true; }
        bool isBusy() const override { return busy; }

        sensors::SensorDescriptor desc_;
        sensors::SensorSnapshot   snap{};
        bool                      busy     = false;
        uint8_t                   triggers = 0;
    };

    ExclusiveStub us0(0, "us0");
    ExclusiveStub us1(1, "us1");

    sensors::SensorManager mgr(30UL);
    TEST_ASSERT_TRUE(mgr.registerSensor(&us0));
    TEST_ASSERT_TRUE(mgr.registerSensor(&us1));
    mgr.initAll();

    // At t=0, only us0 should trigger; us1 must wait.
    mgr.tick(0UL);
    TEST_ASSERT_EQUAL_UINT8(1, us0.triggers);
    TEST_ASSERT_EQUAL_UINT8(0, us1.triggers);

    // While us0 is busy, us1 still must not trigger.
    mgr.tick(10UL);
    TEST_ASSERT_EQUAL_UINT8(0, us1.triggers);

    // us0 finishes at t=15 -> quiet gap (30ms) not elapsed at t=40.
    us0.busy = false;
    mgr.tick(15UL);
    mgr.tick(40UL);
    TEST_ASSERT_EQUAL_UINT8(0, us1.triggers);

    // At t=45 (30ms after completion at t=15), us1 gets its turn.
    mgr.tick(45UL);
    TEST_ASSERT_EQUAL_UINT8(1, us0.triggers);
    TEST_ASSERT_EQUAL_UINT8(1, us1.triggers);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_crc8_known_vector_and_corruption);
    RUN_TEST(test_device_info_and_discovery);
    RUN_TEST(test_sensor_reading_and_bulk);
    RUN_TEST(test_invalid_index_and_unknown_cmd);
    RUN_TEST(test_zero_length_probe_keeps_reply_and_no_error);
    RUN_TEST(test_missing_index_reports_bad_arg_len);
    RUN_TEST(test_ultrasonic_pulse_to_mm_conversion);
    RUN_TEST(test_debouncer_ignores_glitch_and_accepts_steady_press_release);
    RUN_TEST(test_exclusive_slot_round_robin_prevents_crosstalk);
    return UNITY_END();
}

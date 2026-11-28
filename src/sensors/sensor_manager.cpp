#include "sensors/sensor_manager.h"
#include "hal/critical_section.h"

namespace sensors {

SensorManager::SensorManager(uint32_t exclusive_quiet_ms)
    : exclusive_quiet_ms_(exclusive_quiet_ms) {}

bool SensorManager::registerSensor(ISensor* sensor) {
    if (sensor == nullptr || count_ >= node_cfg::kMaxSensors) {
        return false;
    }
    sensors_[count_] = sensor;
    snapshots_[count_] = SensorSnapshot{};
    ++count_;
    return true;
}

void SensorManager::initAll() {
    for (uint8_t i = 0; i < count_; ++i) {
        sensors_[i]->init();
        SensorSnapshot initial{};
        sensors_[i]->readLatest(initial);
        publishSnapshot(i, initial);
    }
    exclusive_cursor_ = 0;
    last_exclusive_done_ms_ = 0;
    was_exclusive_busy_ = false;
    has_exclusive_completed_ = false;
}

void SensorManager::tick(uint32_t now_ms) {
    // 1. Tick all non-exclusive sensors (contact switches, digital/analog inputs).
    for (uint8_t i = 0; i < count_; ++i) {
        if (!sensors_[i]->usesExclusiveSlot()) {
            if (sensors_[i]->tick(now_ms, true)) {
                SensorSnapshot latest{};
                sensors_[i]->readLatest(latest);
                publishSnapshot(i, latest);
            }
        }
    }

    if (count_ == 0) {
        return;
    }

    // 2. Check if any exclusive-medium sensor (e.g., ultrasonic) is active.
    bool any_busy = false;
    for (uint8_t i = 0; i < count_; ++i) {
        if (sensors_[i]->usesExclusiveSlot() && sensors_[i]->isBusy()) {
            any_busy = true;
            break;
        }
    }

    if (was_exclusive_busy_ && !any_busy) {
        last_exclusive_done_ms_ = now_ms;
        has_exclusive_completed_ = true;
    }

    const bool quiet_elapsed = !has_exclusive_completed_ ||
                               ((now_ms - last_exclusive_done_ms_) >= exclusive_quiet_ms_);
    bool grant_available = (!any_busy) && quiet_elapsed;

    // 3. Round-robin exclusive-slot sensors starting at exclusive_cursor_.
    bool now_busy = false;
    for (uint8_t offset = 0; offset < count_; ++offset) {
        const uint8_t idx = static_cast<uint8_t>((exclusive_cursor_ + offset) % count_);
        ISensor* s = sensors_[idx];
        if (!s->usesExclusiveSlot()) {
            continue;
        }

        const bool allow = grant_available;
        if (s->tick(now_ms, allow)) {
            SensorSnapshot latest{};
            s->readLatest(latest);
            publishSnapshot(idx, latest);
        }

        if (s->isBusy()) {
            now_busy = true;
            if (allow) {
                grant_available = false;
                exclusive_cursor_ = static_cast<uint8_t>((idx + 1U) % count_);
            }
        }
    }

    was_exclusive_busy_ = now_busy;
}

bool SensorManager::getDescriptor(uint8_t index, SensorDescriptor& out) const {
    if (index >= count_) {
        return false;
    }
    out = sensors_[index]->descriptor();
    return true;
}

bool SensorManager::getSnapshot(uint8_t index, SensorSnapshot& out) const {
    if (index >= count_) {
        return false;
    }
    hal::CriticalSection lock;
    out = snapshots_[index];
    return true;
}

uint8_t SensorManager::getBulkSnapshots(uint8_t start_index,
                                        uint8_t max_entries,
                                        uint8_t* out_ids,
                                        SensorSnapshot* out_snapshots) const {
    if (start_index >= count_ || out_ids == nullptr || out_snapshots == nullptr) {
        return 0;
    }
    uint8_t copied = 0;
    const uint8_t limit = (max_entries < proto::kBulkMaxEntries)
                              ? max_entries
                              : proto::kBulkMaxEntries;

    hal::CriticalSection lock;
    for (uint8_t i = start_index; i < count_ && copied < limit; ++i) {
        out_ids[copied] = sensors_[i]->descriptor().sensor_id;
        out_snapshots[copied] = snapshots_[i];
        ++copied;
    }
    return copied;
}

void SensorManager::publishSnapshot(uint8_t index, const SensorSnapshot& snap) {
    if (index >= count_) {
        return;
    }
    hal::CriticalSection lock;
    snapshots_[index] = snap;
}

}  // namespace sensors

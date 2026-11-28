#pragma once

#include <stdint.h>
#include "node_config.h"
#include "protocol_defs.h"
#include "sensors/sensor_base.h"

namespace sensors {

/**
 * @brief Owns the static registry of sensors and their ISR-safe snapshots.
 *
 * Responsibilities:
 *  - Register up to node_cfg::kMaxSensors heterogeneous sensors without heap allocation.
 *  - Run non-blocking sensor state machines in loop() via tick().
 *  - Time-multiplex exclusive-medium sensors (e.g. multiple ultrasonics) to avoid crosstalk.
 *  - Provide atomic snapshot reads for the I2C slave ISR.
 */
class SensorManager {
public:
    explicit SensorManager(uint32_t exclusive_quiet_ms = 30UL);

    /**
     * @brief Register a sensor pointer (must outlive SensorManager, typically static).
     * @return true on success, false if registry is full or sensor is nullptr.
     */
    bool registerSensor(ISensor* sensor);

    /** Initialize all registered sensors and reset snapshots. */
    void initAll();

    /** Advance all sensor state machines and atomically publish new readings. */
    void tick(uint32_t now_ms);

    uint8_t count() const { return count_; }

    /**
     * @brief Fetch descriptor metadata for sensor at `index`.
     * @return true if `index < count()`.
     */
    bool getDescriptor(uint8_t index, SensorDescriptor& out) const;

    /**
     * @brief Atomically copy the latest snapshot for sensor at `index`.
     * Safe to call from both main loop and I2C ISR context.
     */
    bool getSnapshot(uint8_t index, SensorSnapshot& out) const;

    /**
     * @brief Atomically copy a contiguous slice of snapshots for bulk I2C reads.
     * @return Number of entries actually copied (0 .. proto::kBulkMaxEntries).
     */
    uint8_t getBulkSnapshots(uint8_t start_index,
                             uint8_t max_entries,
                             uint8_t* out_ids,
                             SensorSnapshot* out_snapshots) const;

private:
    void publishSnapshot(uint8_t index, const SensorSnapshot& snap);

    ISensor*       sensors_[node_cfg::kMaxSensors]{};
    SensorSnapshot snapshots_[node_cfg::kMaxSensors]{};
    uint8_t        count_                   = 0;
    uint8_t        exclusive_cursor_        = 0;
    uint32_t       exclusive_quiet_ms_      = 30UL;
    uint32_t       last_exclusive_done_ms_  = 0;
    bool           was_exclusive_busy_      = false;
    bool           has_exclusive_completed_ = false;
};

}  // namespace sensors

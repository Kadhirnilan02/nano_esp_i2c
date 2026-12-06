#pragma once

#include <stdint.h>

namespace sensors {

/**
 * @brief Hardware-independent switch debouncer.
 *
 * Requires the raw input level to remain unchanged for `debounce_ms`
 * milliseconds before updating the stable output state.
 */
class Debouncer {
public:
    explicit Debouncer(uint32_t debounce_ms = 20UL, bool initial_state = false)
        : debounce_ms_(debounce_ms),
          stable_state_(initial_state),
          last_raw_(initial_state),
          change_start_ms_(0) {}

    void reset(bool initial_state, uint32_t now_ms = 0) {
        stable_state_ = initial_state;
        last_raw_ = initial_state;
        change_start_ms_ = now_ms;
    }

    /** Feed current raw state and timestamp; returns the debounced state. */
    bool update(bool raw_active, uint32_t now_ms) {
        if (raw_active != last_raw_) {
            last_raw_ = raw_active;
            change_start_ms_ = now_ms;
        }
        if ((last_raw_ != stable_state_) &&
            ((now_ms - change_start_ms_) >= debounce_ms_)) {
            stable_state_ = last_raw_;
        }
        return stable_state_;
    }

    bool stableState() const { return stable_state_; }

private:
    uint32_t debounce_ms_;
    bool     stable_state_;
    bool     last_raw_;
    uint32_t change_start_ms_;
};

}  // namespace sensors

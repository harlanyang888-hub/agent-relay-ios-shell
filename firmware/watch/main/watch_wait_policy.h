#pragma once
#include <stdbool.h>
#include <stdint.h>
/* Active timing remains the baseline10ms. Idle uses GPIO/BLE notifications. */
static inline uint32_t watch_wait_ms(bool boot_raw,bool boot_stable,bool power_raw,
                                    bool power_stable,bool pending,bool deferred,bool sync_due) {
    return boot_raw || boot_stable || power_raw || power_stable || pending || deferred || sync_due ? 10 : 1000;
}
/* Next level must oppose the last sample consumed by gesture(), not a newer
 * GPIO read: an intervening edge must assert the interrupt rather than be lost. */
static inline bool watch_next_wake_high(bool active_low,bool sampled_pressed) {
    return active_low ? sampled_pressed : !sampled_pressed;
}

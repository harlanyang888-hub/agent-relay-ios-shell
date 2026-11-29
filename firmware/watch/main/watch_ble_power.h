#pragma once
#include <stdbool.h>
#include <stdint.h>

/* BLE interval units=1.25ms; supervision units=10ms. One optional request
 * per connection, never a prerequisite for forwarding a recording command. */
#define WATCH_BLE_INTERVAL_MIN 24u
#define WATCH_BLE_INTERVAL_MAX 36u
#define WATCH_BLE_LATENCY 1u
#define WATCH_BLE_SUPERVISION 200u
#define WATCH_BLE_SETTLE_MS 30000u
#define WATCH_BLE_QUIET_MS 10000u
_Static_assert(WATCH_BLE_INTERVAL_MIN>=12u,"Apple minimum15ms");
_Static_assert(WATCH_BLE_INTERVAL_MAX>=WATCH_BLE_INTERVAL_MIN+12u,"15ms negotiation range");
_Static_assert(WATCH_BLE_INTERVAL_MAX*1250u*(WATCH_BLE_LATENCY+1u)<=2000000u,"bounded idle attendance");
_Static_assert(WATCH_BLE_INTERVAL_MAX*1250u*(WATCH_BLE_LATENCY+1u)*3u<WATCH_BLE_SUPERVISION*10000u,"supervision margin");
_Static_assert(WATCH_BLE_LATENCY<=30u && WATCH_BLE_SUPERVISION>=200u && WATCH_BLE_SUPERVISION<=600u,"Apple request bounds");

typedef struct {
    uint16_t handle;
    uint64_t connected_ms, busy_ms;
    bool attempted;
} watch_ble_power;
static inline void watch_ble_power_init(watch_ble_power *s) {
    *s=(watch_ble_power){.handle=UINT16_MAX};
}
static inline void watch_ble_power_connected(watch_ble_power *s,uint16_t handle,uint64_t now) {
    *s=(watch_ble_power){.handle=handle,.connected_ms=now,.busy_ms=now};
}
static inline void watch_ble_power_disconnected(watch_ble_power *s,uint16_t handle) {
    if(s->handle==handle) watch_ble_power_init(s);
}
static inline bool watch_ble_power_claim(watch_ble_power *s,uint16_t handle,
                                       bool secure,bool subscribed,bool idle,uint64_t now) {
    if(s->handle==UINT16_MAX || s->handle!=handle) return false;
    if(!secure || !subscribed || !idle) {s->busy_ms=now;return false;}
    if(s->attempted || now<s->connected_ms || now<s->busy_ms ||
       now-s->connected_ms<WATCH_BLE_SETTLE_MS || now-s->busy_ms<WATCH_BLE_QUIET_MS) return false;
    /* Includes API errors/rejection: optional saving must not create a retry
     * storm, terminate the link or change the command state machine. */
    s->attempted=true;
    return true;
}
static inline bool watch_ble_power_matches(uint16_t interval,uint16_t latency,uint16_t timeout) {
    return interval>=WATCH_BLE_INTERVAL_MIN && interval<=WATCH_BLE_INTERVAL_MAX &&
        latency==WATCH_BLE_LATENCY && timeout>=WATCH_BLE_SUPERVISION && timeout<=600u;
}

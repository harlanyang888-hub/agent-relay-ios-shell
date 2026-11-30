#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef bool (*watch_touch_read_fn)(void *,uint8_t,uint8_t *);
typedef bool (*watch_touch_write_fn)(void *,uint8_t,uint8_t);
typedef bool (*watch_touch_health_fn)(void *);
typedef bool (*watch_touch_reset_fn)(void *);
typedef void (*watch_touch_wait_fn)(void *);
typedef enum {
    TOUCH_STANDBY_SKIPPED,TOUCH_STANDBY_ALREADY,TOUCH_STANDBY_LATCHED,
    TOUCH_STANDBY_UNCONFIRMED,TOUCH_STANDBY_NOT_LATCHED,
    TOUCH_STANDBY_WRITE_FAILED,TOUCH_STANDBY_RECOVERED,TOUCH_STANDBY_RECOVERY_FAILED
} watch_touch_result;
watch_touch_result watch_touch_standby(watch_touch_read_fn read,watch_touch_write_fn write,
    watch_touch_health_fn health,watch_touch_reset_fn reset,watch_touch_wait_fn wait,void *ctx,bool reset_before_probe);

#include "watch_sleep_probe.h"
#include <stdio.h>
#include <inttypes.h>
#include "esp_pm.h"
#include "esp_timer.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "driver/usb_serial_jtag.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static portMUX_TYPE probe_lock=portMUX_INITIALIZER_UNLOCKED;
static uint32_t candidates,positive_exits,below30ms;
static uint64_t total_slept_us,max_slept_us;

/* IDF invokes these under its PM lock. Keep callbacks non-blocking, with no
 * logging, heap operations or division. Snapshot lock is released before dumps
 * obtain any IDF PM lock, avoiding inverse lock order. */
static esp_err_t IRAM_ATTR entered(int64_t expected,void *arg) {
    (void)arg;
    portENTER_CRITICAL_SAFE(&probe_lock);
    ++candidates;if(expected<30000) ++below30ms;
    portEXIT_CRITICAL_SAFE(&probe_lock);
    return ESP_OK;
}
static esp_err_t IRAM_ATTR exited(int64_t actual,void *arg) {
    (void)arg;
    portENTER_CRITICAL_SAFE(&probe_lock);
    if(actual>0) {
        ++positive_exits;total_slept_us+=(uint64_t)actual;
        if((uint64_t)actual>max_slept_us) max_slept_us=(uint64_t)actual;
    }
    portEXIT_CRITICAL_SAFE(&probe_lock);
    return ESP_OK;
}
void watch_sleep_probe_init(void) {
    esp_pm_sleep_cbs_register_config_t config={.enter_cb=entered,.exit_cb=exited};
    esp_err_t rc=esp_pm_light_sleep_register_cbs(&config);
    ESP_LOGI("relay-sleep-probe","E11 touch reset/display parking E9 BLE callbacks=%s tick_hz=%d minimum_sleep_ms=%d",
        esp_err_to_name(rc),CONFIG_FREERTOS_HZ,CONFIG_FREERTOS_IDLE_TIME_BEFORE_SLEEP*portTICK_PERIOD_MS);
}
void watch_sleep_probe_dump(void) {
    uint32_t tries,exits,short_windows;uint64_t slept,longest;
    portENTER_CRITICAL(&probe_lock);
    tries=candidates;exits=positive_exits;short_windows=below30ms;
    slept=total_slept_us;longest=max_slept_us;
    portEXIT_CRITICAL(&probe_lock);
    bool usb=usb_serial_jtag_is_connected();
    ESP_LOGI("relay-sleep-probe","uptime_us=%" PRId64 " usb_host=%d candidates=%lu windows_below30ms=%lu positive_exits=%lu slept_us=%" PRIu64 " longest_us=%" PRIu64,
        esp_timer_get_time(),usb,(unsigned long)tries,(unsigned long)short_windows,
        (unsigned long)exits,slept,longest);
    /* Do not dump verbose tables when host is absent. Profiling counters stay
     * in RAM for the next connected dump; there is no extra periodic timer. */
#if CONFIG_PM_PROFILING
    if(usb) esp_pm_dump_locks(stdout);
#endif
}

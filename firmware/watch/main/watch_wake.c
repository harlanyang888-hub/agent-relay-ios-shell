#include "watch_wake.h"
#include "watch_wait_policy.h"
#include "driver/gpio.h"
#include "esp_sleep.h"
#include "esp_pm.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static TaskHandle_t application_task;
static bool ready;
static uint32_t button_interrupts,idle_waits,idle_notifications;

void watch_wake_signal(void) {
    if(application_task) xTaskNotifyGive(application_task);
}
static void button_interrupt(void *arg) {
    gpio_num_t pin=(gpio_num_t)(intptr_t)arg;
    /* A held level must not create an ISR storm. The application re-arms the
     * opposite level after consuming its next gesture sample. */
    gpio_intr_disable(pin);
    __atomic_fetch_add(&button_interrupts,1,__ATOMIC_RELAXED);
    BaseType_t higher_priority=pdFALSE;
    vTaskNotifyGiveFromISR(application_task,&higher_priority);
    if(higher_priority) portYIELD_FROM_ISR();
}
static bool arm(gpio_num_t pin,bool high) {
    gpio_int_type_t type=high ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL;
    return gpio_intr_disable(pin)==ESP_OK && gpio_set_intr_type(pin,type)==ESP_OK &&
        gpio_wakeup_enable(pin,type)==ESP_OK && gpio_intr_enable(pin)==ESP_OK;
}
bool watch_wake_init(void) {
    __atomic_store_n(&ready,false,__ATOMIC_RELAXED);
    application_task=xTaskGetCurrentTaskHandle();
    esp_err_t rc=gpio_install_isr_service(0);
    if(rc!=ESP_OK && rc!=ESP_ERR_INVALID_STATE) goto fail;
    rc=gpio_isr_handler_add(GPIO_NUM_0,button_interrupt,(void*)(intptr_t)GPIO_NUM_0);
    if(rc!=ESP_OK) goto fail;
    rc=gpio_isr_handler_add(GPIO_NUM_10,button_interrupt,(void*)(intptr_t)GPIO_NUM_10);
    if(rc!=ESP_OK) goto fail;
    /* Preserve button pulls, motor output, I2C idle and panel control levels
     * through automatic light sleep. No peripheral-domain power-down enabled. */
    const gpio_num_t pins[]={GPIO_NUM_0,GPIO_NUM_10,GPIO_NUM_18,GPIO_NUM_14,GPIO_NUM_15,GPIO_NUM_8,GPIO_NUM_12};
    for(unsigned i=0;i<sizeof(pins)/sizeof(pins[0]);++i) {
        rc=gpio_sleep_sel_dis(pins[i]);if(rc!=ESP_OK) goto fail;
    }
    rc=esp_sleep_enable_gpio_wakeup();if(rc!=ESP_OK) goto fail;
    __atomic_store_n(&ready,true,__ATOMIC_RELAXED);
    ESP_LOGI("relay-wake","E8 level-triggered button wake ready; active polling10ms idle wait1000ms");
    return true;
fail:
    gpio_intr_disable(GPIO_NUM_0);gpio_intr_disable(GPIO_NUM_10);
    gpio_isr_handler_remove(GPIO_NUM_0);gpio_isr_handler_remove(GPIO_NUM_10);
    ESP_LOGW("relay-wake","wake init failed=%s; retain10ms polling and no automatic light sleep",esp_err_to_name(rc));
    return false;
}
void watch_wake_wait(bool boot_sampled_pressed,bool power_sampled_pressed,uint32_t milliseconds) {
    if(!__atomic_load_n(&ready,__ATOMIC_RELAXED)) {vTaskDelay(pdMS_TO_TICKS(10));return;}
    if(!arm(GPIO_NUM_0,watch_next_wake_high(true,boot_sampled_pressed)) ||
       !arm(GPIO_NUM_10,watch_next_wake_high(false,power_sampled_pressed))) {
        __atomic_store_n(&ready,false,__ATOMIC_RELAXED);
        gpio_intr_disable(GPIO_NUM_0);gpio_intr_disable(GPIO_NUM_10);
        gpio_wakeup_disable(GPIO_NUM_0);gpio_wakeup_disable(GPIO_NUM_10);
        esp_pm_config_t config;
        if(esp_pm_get_configuration(&config)==ESP_OK) {
            config.light_sleep_enable=false;esp_pm_configure(&config);
        }
        ESP_LOGE("relay-wake","wake arm failed; fallback10ms polling, automatic light sleep disabled");
        vTaskDelay(pdMS_TO_TICKS(10));return;
    }
    if(milliseconds>10) __atomic_fetch_add(&idle_waits,1,__ATOMIC_RELAXED);
    uint32_t notifications=ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(milliseconds));
    if(milliseconds>10 && notifications) __atomic_fetch_add(&idle_notifications,1,__ATOMIC_RELAXED);
}
void watch_wake_diagnostics(void) {
    ESP_LOGI("relay-wake","ready=%d button_irqs=%lu idle_waits=%lu idle_notifications=%lu last_wakeup_cause=%d",
        __atomic_load_n(&ready,__ATOMIC_RELAXED),(unsigned long)__atomic_load_n(&button_interrupts,__ATOMIC_RELAXED),
        (unsigned long)__atomic_load_n(&idle_waits,__ATOMIC_RELAXED),
        (unsigned long)__atomic_load_n(&idle_notifications,__ATOMIC_RELAXED),(int)esp_sleep_get_wakeup_cause());
}

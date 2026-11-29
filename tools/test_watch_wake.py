"""Compile the production wake bridge against deterministic GPIO/RTOS mocks."""
from pathlib import Path
import subprocess,tempfile
repo=Path(__file__).resolve().parents[1]
common=r'''
#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef int esp_err_t;
typedef int gpio_num_t;
typedef int gpio_int_type_t;
typedef void *TaskHandle_t;
typedef int BaseType_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_INVALID_STATE 2
#define GPIO_NUM_0 0
#define GPIO_NUM_8 8
#define GPIO_NUM_10 10
#define GPIO_NUM_12 12
#define GPIO_NUM_14 14
#define GPIO_NUM_15 15
#define GPIO_NUM_18 18
#define GPIO_INTR_HIGH_LEVEL 1
#define GPIO_INTR_LOW_LEVEL 2
#define pdFALSE 0
#define pdTRUE 1
#define pdMS_TO_TICKS(x) (x)
#define portYIELD_FROM_ISR() ((void)0)
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGE(...) ((void)0)
typedef struct {int max_freq_mhz,min_freq_mhz;bool light_sleep_enable;} esp_pm_config_t;
esp_err_t gpio_intr_disable(int);
esp_err_t gpio_set_intr_type(int,int);
esp_err_t gpio_wakeup_enable(int,int);
esp_err_t gpio_wakeup_disable(int);
esp_err_t gpio_intr_enable(int);
esp_err_t gpio_install_isr_service(int);
esp_err_t gpio_isr_handler_add(int,void(*)(void*),void*);
esp_err_t gpio_isr_handler_remove(int);
esp_err_t gpio_sleep_sel_dis(int);
esp_err_t esp_sleep_enable_gpio_wakeup(void);
int esp_sleep_get_wakeup_cause(void);
esp_err_t esp_pm_get_configuration(esp_pm_config_t*);
esp_err_t esp_pm_configure(const esp_pm_config_t*);
TaskHandle_t xTaskGetCurrentTaskHandle(void);
void xTaskNotifyGive(TaskHandle_t);
void vTaskNotifyGiveFromISR(TaskHandle_t,BaseType_t*);
void vTaskDelay(unsigned);
uint32_t ulTaskNotifyTake(int,unsigned);
'''
test=r'''
#include "wake_stubs.h"
#include "watch_wake.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int levels[32],types[32],enabled[32],wake[32];
static void (*handlers[32])(void*);
static void *args[32];
static unsigned notifications,last_timeout,last_return,last_delay;
static int inject_step,arm_step,service_error,arm_error;
static bool notify_during_wait,light_sleep;
static void step(void) {if(++arm_step==inject_step) levels[0]=0;}
static void fire(int pin) {
    if(enabled[pin] && handlers[pin] &&
       ((types[pin]==GPIO_INTR_HIGH_LEVEL && levels[pin]) ||
        (types[pin]==GPIO_INTR_LOW_LEVEL && !levels[pin]))) handlers[pin](args[pin]);
}
esp_err_t gpio_intr_disable(int p) {enabled[p]=0;step();return ESP_OK;}
esp_err_t gpio_set_intr_type(int p,int t) {step();if(arm_error) return ESP_FAIL;types[p]=t;return ESP_OK;}
esp_err_t gpio_wakeup_enable(int p,int t) {step();wake[p]=t;return ESP_OK;}
esp_err_t gpio_wakeup_disable(int p) {wake[p]=0;return ESP_OK;}
esp_err_t gpio_intr_enable(int p) {step();enabled[p]=1;fire(p);return ESP_OK;}
esp_err_t gpio_install_isr_service(int flags) {(void)flags;return service_error;}
esp_err_t gpio_isr_handler_add(int p,void(*fn)(void*),void *arg) {handlers[p]=fn;args[p]=arg;return ESP_OK;}
esp_err_t gpio_isr_handler_remove(int p) {handlers[p]=NULL;return ESP_OK;}
esp_err_t gpio_sleep_sel_dis(int p) {(void)p;return ESP_OK;}
esp_err_t esp_sleep_enable_gpio_wakeup(void) {return ESP_OK;}
int esp_sleep_get_wakeup_cause(void) {return 0;}
esp_err_t esp_pm_get_configuration(esp_pm_config_t *p) {p->light_sleep_enable=light_sleep;return ESP_OK;}
esp_err_t esp_pm_configure(const esp_pm_config_t *p) {light_sleep=p->light_sleep_enable;return ESP_OK;}
TaskHandle_t xTaskGetCurrentTaskHandle(void) {return (void*)1;}
void xTaskNotifyGive(TaskHandle_t h) {assert(h==(void*)1);++notifications;}
void vTaskNotifyGiveFromISR(TaskHandle_t h,BaseType_t *higher) {xTaskNotifyGive(h);*higher=pdTRUE;}
void vTaskDelay(unsigned n) {last_delay=n;}
uint32_t ulTaskNotifyTake(int clear,unsigned ticks) {
    assert(clear==pdTRUE);last_timeout=ticks;
    if(notify_during_wait) watch_wake_signal();
    last_return=notifications;notifications=0;return last_return;
}
static void reset(void) {
    memset(enabled,0,sizeof(enabled));memset(wake,0,sizeof(wake));
    levels[0]=1;levels[10]=0;notifications=last_return=last_delay=0;
    inject_step=arm_step=service_error=arm_error=0;notify_during_wait=false;light_sleep=true;
    assert(watch_wake_init());arm_step=0;
}
int main(void) {
    reset();watch_wake_wait(false,false,1000);
    assert(last_timeout==1000 && last_return==0 && enabled[0] && enabled[10]);
    // A press between the last gesture sample and any re-arm operation must wake.
    for(int stage=1;stage<=4;++stage) {
        reset();inject_step=stage;watch_wake_wait(false,false,1000);
        assert(last_return>0 && !enabled[0]); // ISR disables held level: no storm.
    }
    reset();levels[0]=0;watch_wake_wait(false,false,1000);assert(last_return>0);
    watch_wake_wait(true,false,10);assert(last_return==0 && enabled[0] && last_timeout==10);
    levels[0]=1;watch_wake_wait(true,false,10);assert(last_return>0);
    reset();levels[10]=1;watch_wake_wait(false,false,1000);assert(last_return>0);
    watch_wake_wait(false,true,10);assert(last_return==0);
    levels[10]=0;watch_wake_wait(false,true,10);assert(last_return>0);
    reset();watch_wake_signal();watch_wake_wait(false,false,1000);assert(last_return>0);
    reset();notify_during_wait=true;watch_wake_wait(false,false,1000);assert(last_return>0);
    reset();arm_error=1;watch_wake_wait(false,false,1000);
    assert(!light_sleep && last_delay==10 && !enabled[0] && !enabled[10] && !wake[0] && !wake[10]);
    reset();service_error=ESP_FAIL;assert(!watch_wake_init());
    watch_wake_wait(false,false,1000);assert(last_delay==10);
    puts("Production wake bridge: press/release, re-arm races, ISR storm prevention, BLE notifications and fallback passed");
}
'''
with tempfile.TemporaryDirectory() as temp:
    root=Path(temp);(root/'wake_stubs.h').write_text(common)
    for header in ['driver/gpio.h','esp_sleep.h','esp_pm.h','esp_log.h','freertos/FreeRTOS.h','freertos/task.h']:
        p=root/header;p.parent.mkdir(parents=True,exist_ok=True);p.write_text('#include "wake_stubs.h"\n')
    (root/'test.c').write_text(test)
    exe=root/'wake-test'
    subprocess.run(['gcc','-std=c11','-Wall','-Wextra','-Werror',str(repo/'firmware/watch/main/watch_wake.c'),str(root/'test.c'),'-I'+str(root),'-I'+str(repo/'firmware/watch/main'),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)

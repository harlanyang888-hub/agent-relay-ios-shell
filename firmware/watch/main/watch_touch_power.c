#include "watch_touch_power.h"
#include "watch_touch_standby.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
typedef struct {i2c_master_dev_handle_t touch,pmic;} touch_context;
static bool touch_read(void *arg,uint8_t reg,uint8_t *value) {
    touch_context *ctx=arg;*value=0;
    esp_err_t rc=i2c_master_transmit_receive(ctx->touch,&reg,1,value,1,20);
    ESP_LOGI("relay-touch","read reg=%02x value=%02x rc=%s",reg,*value,esp_err_to_name(rc));
    return rc==ESP_OK;
}
static bool touch_write(void *arg,uint8_t reg,uint8_t value) {
    touch_context *ctx=arg;uint8_t packet[]={reg,value};
    esp_err_t rc=i2c_master_transmit(ctx->touch,packet,sizeof(packet),20);
    ESP_LOGI("relay-touch","write reg=%02x requested=%02x rc=%s",reg,value,esp_err_to_name(rc));
    return rc==ESP_OK;
}
static bool pmic_health(void *arg) {
    touch_context *ctx=arg;uint8_t reg=3,id=0,percent=255;
    bool ok=i2c_master_transmit_receive(ctx->pmic,&reg,1,&id,1,20)==ESP_OK && id==0x4a;
    reg=0xa4;
    ok=ok && i2c_master_transmit_receive(ctx->pmic,&reg,1,&percent,1,20)==ESP_OK && percent<=100;
    ESP_LOGI("relay-touch","PMIC health=%d id=%02x percent=%u",ok,id,percent);
    return ok;
}
static void settle(void *arg) {(void)arg;vTaskDelay(pdMS_TO_TICKS(10));}
static bool reset_touch(void *arg) {
    (void)arg;
    /* Board schematic: GPIO9 is exclusively TP_RESET. Short documented reset,
     * not an undocumented indefinite reset-low power saving strategy. */
    gpio_config_t config={.pin_bit_mask=1ULL<<9,.mode=GPIO_MODE_OUTPUT};
    if(gpio_set_level(GPIO_NUM_9,1)!=ESP_OK || gpio_config(&config)!=ESP_OK ||
       gpio_sleep_sel_dis(GPIO_NUM_9)!=ESP_OK || gpio_set_level(GPIO_NUM_9,0)!=ESP_OK) return false;
    /* One extra1ms tick covers the partial first tick in vTaskDelay(). */
    vTaskDelay(pdMS_TO_TICKS(4));
    if(gpio_set_level(GPIO_NUM_9,1)!=ESP_OK) return false;
    vTaskDelay(pdMS_TO_TICKS(71));
    ESP_LOGI("relay-touch","E11 dedicated GPIO9 reset completed; low>=3ms startup>=70ms");
    return true;
}
void watch_touch_power(i2c_master_bus_handle_t bus,i2c_master_dev_handle_t pmic) {
    touch_context ctx={.pmic=pmic};
    i2c_device_config_t config={.dev_addr_length=I2C_ADDR_BIT_LEN_7,.device_address=0x38,.scl_speed_hz=100000};
    esp_err_t rc=i2c_master_bus_add_device(bus,&config,&ctx.touch);
    if(rc!=ESP_OK) {ESP_LOGW("relay-touch","E10 skipped device setup=%s",esp_err_to_name(rc));return;}
    watch_touch_result result=watch_touch_standby(touch_read,touch_write,pmic_health,reset_touch,settle,&ctx,true);
    ESP_LOGI("relay-touch","E11 result=%d (0=skipped 1=already 2=mode-latched 3=request-unconfirmed 4=not-latched 5=write-failed 6=recovered 7=RECOVERY-FAILED); current not measured",result);
    i2c_master_bus_rm_device(ctx.touch);
}

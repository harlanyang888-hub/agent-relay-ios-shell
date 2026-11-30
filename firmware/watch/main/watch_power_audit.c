#include "watch_power_audit.h"
#include "watch_adc_standby.h"
#include "watch_idle_rails.h"
#include "watch_display_sleep.h"
#include "watch_touch_power.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_log.h"

/* Startup diagnostics plus identity-guarded ES7210 software standby.
 * E7 additionally disables only unused PMIC outputs and requests panel sleep. */
static bool snapshot(i2c_master_dev_handle_t device, const char *name,
                     const uint8_t *registers, size_t count) {
    for (size_t i=0; i<count; ++i) {
        uint8_t value=0;
        esp_err_t rc=i2c_master_transmit_receive(device,&registers[i],1,&value,1,20);
        if (rc!=ESP_OK) {
            ESP_LOGW("relay-power-audit","%s read reg=%02x error=%s; stop device",name,registers[i],esp_err_to_name(rc));
            return false;
        }
        ESP_LOGI("relay-power-audit","%s reg=%02x value=%02x",name,registers[i],value);
    }
    return true;
}

static bool adc_read(void *ctx,uint8_t reg,uint8_t *value) {
    *value=0;
    esp_err_t rc=i2c_master_transmit_receive((i2c_master_dev_handle_t)ctx,&reg,1,value,1,20);
    ESP_LOGI("relay-adc","read reg=%02x value=%02x rc=%s",reg,*value,esp_err_to_name(rc));
    return rc==ESP_OK;
}
static bool adc_write(void *ctx,uint8_t reg,uint8_t value) {
    uint8_t data[]={reg,value};
    esp_err_t rc=i2c_master_transmit((i2c_master_dev_handle_t)ctx,data,sizeof(data),20);
    ESP_LOGI("relay-adc","write reg=%02x requested=%02x rc=%s",reg,value,esp_err_to_name(rc));
    return rc==ESP_OK;
}

void watch_power_audit(i2c_master_bus_handle_t bus, i2c_master_dev_handle_t pmic) {
    uint8_t id=0;
    const uint8_t id_register=0x03;
    if (i2c_master_transmit_receive(pmic,&id_register,1,&id,1,20)!=ESP_OK || id!=0x4a) {
        ESP_LOGW("relay-power-audit","PMIC identity unavailable; skip audit");
        return;
    }
    const uint8_t rails[]={0x80,0x81,0x90,0x91};
    if (!snapshot(pmic,"PMIC-before",rails,sizeof(rails))) return;

    i2c_master_dev_handle_t codec=NULL;
    i2c_device_config_t config={.dev_addr_length=I2C_ADDR_BIT_LEN_7,
        .device_address=0x18,.scl_speed_hz=100000};
    esp_err_t rc=i2c_master_bus_add_device(bus,&config,&codec);
    if (rc==ESP_OK) {
        uint8_t hi=0,lo=0;
        const uint8_t high_register=0xfd,low_register=0xfe;
        rc=i2c_master_transmit_receive(codec,&high_register,1,&hi,1,20);
        if (rc==ESP_OK) rc=i2c_master_transmit_receive(codec,&low_register,1,&lo,1,20);
        if (rc==ESP_OK && hi==0x83 && lo==0x11) {
            const uint8_t power[]={0x00,0x01,0x0d,0x0e,0x12,0x13};
            snapshot(codec,"ES8311",power,sizeof(power));
        } else {
            ESP_LOGW("relay-power-audit","address=18 identity=%02x%02x error=%s; skip",hi,lo,esp_err_to_name(rc));
        }
        i2c_master_bus_rm_device(codec);
    } else ESP_LOGW("relay-power-audit","add address=18 error=%s",esp_err_to_name(rc));

    /* ES7210 address from board wiring. Identity is not established by these
     * reads: retain raw values and never infer that a shutdown is safe. */
    config.device_address=0x40;
    codec=NULL;
    rc=i2c_master_bus_add_device(bus,&config,&codec);
    if (rc==ESP_OK) {
        const uint8_t power[]={0x01,0x06,0x08,0x40,0x41,0x42,0x47,0x48,0x49,0x4a,0x4b,0x4c};
        snapshot(codec,"address-40-before",power,sizeof(power));
        watch_adc_result result=watch_adc_standby(adc_read,adc_write,codec);
        ESP_LOGW("relay-adc","E6b standby result=%d (0=applied 1=already 2=skipped 3=rolled-back 4=RESTORE-FAILED)",result);
        snapshot(codec,"address-40-after",power,sizeof(power));
        i2c_master_bus_rm_device(codec);
    } else ESP_LOGW("relay-power-audit","add address=40 error=%s",esp_err_to_name(rc));
    /* Only the two documented QMI8658 strap addresses, no full bus scan. */
    for (unsigned address=0x6a; address<=0x6b; ++address) {
        config.device_address=address;
        codec=NULL;
        rc=i2c_master_bus_add_device(bus,&config,&codec);
        if(rc!=ESP_OK) continue;
        const uint8_t who_register=0x00;
        uint8_t who=0;
        rc=i2c_master_transmit_receive(codec,&who_register,1,&who,1,20);
        if(rc==ESP_OK && who==0x05) {
            ESP_LOGI("relay-power-audit","QMI8658 address=%02x identity=%02x",address,who);
            const uint8_t control[]={0x01,0x02,0x03,0x04,0x08,0x09};
            snapshot(codec,"QMI8658",control,sizeof(control));
        } else ESP_LOGI("relay-power-audit","IMU address=%02x absent or unmatched identity=%02x error=%s",address,who,esp_err_to_name(rc));
        i2c_master_bus_rm_device(codec);
    }
    watch_rail_result result=watch_idle_rails(adc_read,adc_write,pmic);
    ESP_LOGW("relay-power-audit","E7 unused rails result=%d (0=applied 1=already 2=skipped 3=rolled-back 4=RESTORE-FAILED)",result);
    snapshot(pmic,"PMIC-after",rails,sizeof(rails));
    watch_display_sleep();
    watch_touch_power(bus,pmic);
    ESP_LOGI("relay-power-audit","E7 startup power configuration finished; normal battery telemetry continues");
}

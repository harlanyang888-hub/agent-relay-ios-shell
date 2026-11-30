#include "watch_display_sleep.h"
#include "watch_display_park.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* Vendor board pin_config.h and Arduino_CO5300::displayOff():
 * DISP OFF (28), delay, SLEEP IN (10), delay; E10 adds documented
 * DSTBON(4F,01), available in Sleep In (CO5300 datasheet section7.5.37).
 * Exit requires panel RESX; no reset-low hold, panel initialization,
 * reset pulse, framebuffer, supply cut or GPIO shared with buttons/BLE. */
void watch_display_sleep(void) {
    const spi_bus_config_t bus={.mosi_io_num=4,.miso_io_num=5,.sclk_io_num=11,
        .quadwp_io_num=6,.quadhd_io_num=7,.data4_io_num=-1,.data5_io_num=-1,
        .data6_io_num=-1,.data7_io_num=-1,.max_transfer_sz=4};
    esp_err_t rc=spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_DISABLED);
    if(rc!=ESP_OK) {ESP_LOGW("relay-display","sleep skipped: bus error=%s",esp_err_to_name(rc));return;}
    spi_device_handle_t panel=NULL;
    const spi_device_interface_config_t config={.command_bits=8,.address_bits=24,
        .mode=0,.clock_speed_hz=1000000,.spics_io_num=12,
        .queue_size=1,.flags=SPI_DEVICE_HALFDUPLEX};
    rc=spi_bus_add_device(SPI2_HOST,&config,&panel);
    if(rc==ESP_OK) {
        /* Release panel reset without pulsing it. Never drive sleep-out/on. */
        gpio_set_level(GPIO_NUM_8,1);
        gpio_config_t reset={.pin_bit_mask=1ULL<<8,.mode=GPIO_MODE_OUTPUT};
        rc=gpio_config(&reset);
        if(rc==ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(10));
            const uint8_t commands[]={0x28,0x10};
            for(unsigned i=0;i<2;++i) {
                spi_transaction_t transaction={.cmd=0x02,.addr=(uint32_t)commands[i]<<8,
                    .flags=SPI_TRANS_MULTILINE_CMD|SPI_TRANS_MULTILINE_ADDR};
                rc=spi_device_polling_transmit(panel,&transaction);
                ESP_LOGI("relay-display","command=%02x transfer=%s (panel state not read back)",commands[i],esp_err_to_name(rc));
                if(rc!=ESP_OK) break;
                vTaskDelay(pdMS_TO_TICKS(120));
            }
            if(rc==ESP_OK) {
                const uint8_t deep_standby=1;
                spi_transaction_t transaction={.cmd=0x02,.addr=0x4f00,
                    .flags=SPI_TRANS_MULTILINE_CMD|SPI_TRANS_MULTILINE_ADDR,
                    .length=8,.tx_buffer=&deep_standby};
                rc=spi_device_polling_transmit(panel,&transaction);
                ESP_LOGI("relay-display","E10 deep standby command=4f parameter=01 transfer=%s (current/state not attested)",esp_err_to_name(rc));
                vTaskDelay(pdMS_TO_TICKS(10));
            }
        }
        esp_err_t detach=spi_bus_remove_device(panel);
        if(detach!=ESP_OK) {ESP_LOGW("relay-display","device detach failed=%s; do not repurpose owned pins",esp_err_to_name(detach));return;}
    }
    esp_err_t detach=spi_bus_free(SPI2_HOST);
    if(detach!=ESP_OK) {ESP_LOGW("relay-display","bus detach failed=%s; no pin parking",esp_err_to_name(detach));return;}
    bool parked=watch_display_park();
    ESP_LOGI("relay-display","E11 pins parked=%d CS12=high RESET8=high CLK11=low DATA4-7=highZ/weak-down/input-off TE13=input-off; no global hold",parked);
    if(rc!=ESP_OK) ESP_LOGW("relay-display","sleep sequence incomplete=%s",esp_err_to_name(rc));
}

#include "watch_display_park.h"
#include "driver/gpio.h"

static bool output(gpio_num_t pin,int level) {
    const gpio_config_t config={.pin_bit_mask=1ULL<<pin,.mode=GPIO_MODE_OUTPUT,
        .pull_up_en=GPIO_PULLUP_DISABLE,.pull_down_en=GPIO_PULLDOWN_DISABLE};
    return gpio_set_level(pin,level)==ESP_OK && gpio_config(&config)==ESP_OK &&
        gpio_sleep_sel_dis(pin)==ESP_OK;
}
bool watch_display_park(void) {
    /* Deassert selection before changing clock/data. RESET high preserves
     * panel deep standby. Do not hold RESET low or lock all system GPIOs. */
    if(!output(GPIO_NUM_12,1) || !output(GPIO_NUM_8,1) || !output(GPIO_NUM_11,0)) return false;
    /* Data can be bidirectional: disable both MCU buffers, use weak bias
     * rather than actively fight any panel output. No external pull on these
     * board nets is shown in the schematic. Sleep keeps this configuration. */
    const gpio_num_t data[]={GPIO_NUM_4,GPIO_NUM_5,GPIO_NUM_6,GPIO_NUM_7};
    const gpio_config_t config={.pin_bit_mask=(1ULL<<4)|(1ULL<<5)|(1ULL<<6)|(1ULL<<7),
        .mode=GPIO_MODE_DISABLE,.pull_up_en=GPIO_PULLUP_DISABLE,.pull_down_en=GPIO_PULLDOWN_ENABLE};
    if(gpio_config(&config)!=ESP_OK) return false;
    for(unsigned i=0;i<sizeof(data)/sizeof(data[0]);++i)
        if(gpio_sleep_sel_dis(data[i])!=ESP_OK) return false;
    /* TE is driven by the panel; disable MCU input, never drive it. */
    const gpio_config_t te={.pin_bit_mask=1ULL<<13,.mode=GPIO_MODE_DISABLE,
        .pull_up_en=GPIO_PULLUP_DISABLE,.pull_down_en=GPIO_PULLDOWN_DISABLE};
    return gpio_config(&te)==ESP_OK && gpio_sleep_sel_dis(GPIO_NUM_13)==ESP_OK;
}

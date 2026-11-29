#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef bool (*watch_adc_read_fn)(void *,uint8_t,uint8_t *);
typedef bool (*watch_adc_write_fn)(void *,uint8_t,uint8_t);
typedef enum { ADC_STANDBY_APPLIED,ADC_STANDBY_ALREADY,ADC_STANDBY_SKIPPED,
    ADC_STANDBY_ROLLED_BACK,ADC_STANDBY_RESTORE_FAILED } watch_adc_result;
watch_adc_result watch_adc_standby(watch_adc_read_fn read,watch_adc_write_fn write,void *ctx);

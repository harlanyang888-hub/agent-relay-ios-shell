#pragma once
#include <stdbool.h>
#include <stdint.h>
bool watch_wake_init(void);
void watch_wake_signal(void);
void watch_wake_wait(bool boot_sampled_pressed,bool power_sampled_pressed,uint32_t milliseconds);
void watch_wake_diagnostics(void);

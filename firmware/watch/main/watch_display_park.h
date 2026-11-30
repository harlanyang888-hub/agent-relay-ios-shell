#pragma once
#include <stdbool.h>
/* Call only after the owned SPI device/bus have been successfully detached. */
bool watch_display_park(void);

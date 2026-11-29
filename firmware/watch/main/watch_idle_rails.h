#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef bool (*watch_rail_read)(void *,uint8_t,uint8_t *);
typedef bool (*watch_rail_write)(void *,uint8_t,uint8_t);
typedef enum {RAILS_APPLIED,RAILS_ALREADY,RAILS_SKIPPED,RAILS_ROLLED_BACK,RAILS_RESTORE_FAILED} watch_rail_result;
watch_rail_result watch_idle_rails(watch_rail_read read,watch_rail_write write,void *ctx);

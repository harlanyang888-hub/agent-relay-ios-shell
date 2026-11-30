"""Exercise production GPIO parking, including every driver failure boundary."""
from pathlib import Path
import subprocess, tempfile
repo = Path(__file__).resolve().parents[1]
header = r'''
#pragma once
#include <stdint.h>
typedef int gpio_num_t;
typedef struct {uint64_t pin_bit_mask; int mode,pull_up_en,pull_down_en,intr_type;} gpio_config_t;
#define ESP_OK 0
#define GPIO_MODE_OUTPUT 2
#define GPIO_MODE_DISABLE 0
#define GPIO_PULLUP_DISABLE 0
#define GPIO_PULLDOWN_DISABLE 0
#define GPIO_PULLDOWN_ENABLE 1
#define GPIO_NUM_4 4
#define GPIO_NUM_5 5
#define GPIO_NUM_6 6
#define GPIO_NUM_7 7
#define GPIO_NUM_8 8
#define GPIO_NUM_11 11
#define GPIO_NUM_12 12
#define GPIO_NUM_13 13
int gpio_set_level(int,int);
int gpio_config(const gpio_config_t*);
int gpio_sleep_sel_dis(int);
'''
test = r'''
#include "driver/gpio.h"
#include "watch_display_park.h"
#include <assert.h>
#include <stdio.h>
static int calls,fail,selected,clocked;static uint64_t configured,sleep;
static int step(void) {++calls;return calls==fail ? -1:0;}
int gpio_set_level(int pin,int level) {
 if(pin==12) {assert(calls==0 && level==1);selected=1;}
 else {assert(selected);assert((pin==8 && level==1)||(pin==11 && level==0));}
 if(pin==11) clocked=1;
 return step();
}
int gpio_config(const gpio_config_t *c) {
 assert(selected && !c->pull_up_en && !c->intr_type);
 uint64_t data=(1ULL<<4)|(1ULL<<5)|(1ULL<<6)|(1ULL<<7);
 if(c->pin_bit_mask==data) {assert(clocked && c->mode==0 && c->pull_down_en==1);}
 else if(c->pin_bit_mask==(1ULL<<13)) {assert(c->mode==0 && !c->pull_down_en);}
 else {assert(c->pin_bit_mask==(1ULL<<12)||c->pin_bit_mask==(1ULL<<8)||c->pin_bit_mask==(1ULL<<11));assert(c->mode==2 && !c->pull_down_en);}
 configured|=c->pin_bit_mask;return step();
}
int gpio_sleep_sel_dis(int pin) {assert(configured&(1ULL<<pin));sleep|=1ULL<<pin;return step();}
int main(void) {
 assert(watch_display_park());int total=calls;
 uint64_t allowed=(1ULL<<4)|(1ULL<<5)|(1ULL<<6)|(1ULL<<7)|(1ULL<<8)|(1ULL<<11)|(1ULL<<12)|(1ULL<<13);
 assert(configured==allowed && sleep==allowed);
 for(int n=1;n<=total;++n) {calls=selected=clocked=0;configured=sleep=0;fail=n;assert(!watch_display_park());assert(calls==n);assert(!(configured&~allowed));}
 puts("Display parking sequencing, protected pins and all GPIO failure boundaries passed");
}
'''
with tempfile.TemporaryDirectory() as d:
    root=Path(d);(root/'driver').mkdir();(root/'driver/gpio.h').write_text(header)
    (root/'test.c').write_text(test);exe=root/'test'
    subprocess.run(['gcc','-std=c11','-Wall','-Wextra','-Werror',str(repo/'firmware/watch/main/watch_display_park.c'),str(root/'test.c'),'-I'+str(root),'-I'+str(repo/'firmware/watch/main'),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)

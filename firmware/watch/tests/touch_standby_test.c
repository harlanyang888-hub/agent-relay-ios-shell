#include "watch_touch_standby.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {
    uint8_t id,old,after;
    unsigned reads,writes,healths,resets,waits,read_fail,write_fail,health_fail_mask;
    bool reset_fail;
    uint8_t written[3];
} mock;
static bool rd(void *arg,uint8_t reg,uint8_t *value) {
    mock *m=arg;++m->reads;
    if(m->reads==m->read_fail) return false;
    assert(reg==0xa0 || reg==0xa5);
    *value=reg==0xa0 ? m->id : m->reads==2 ? m->old : m->after;
    return true;
}
static bool wr(void *arg,uint8_t reg,uint8_t value) {
    mock *m=arg;assert(reg==0xa5 && m->writes<3);m->written[m->writes++]=value;
    return m->writes!=m->write_fail;
}
static bool healthy(void *arg) {mock *m=arg;return !(m->health_fail_mask&(1u<<m->healths++));}
static bool reset(void *arg) {mock *m=arg;++m->resets;return !m->reset_fail;}
static void wait(void *arg) {++((mock*)arg)->waits;}
static watch_touch_result run(mock *m) {return watch_touch_standby(rd,wr,healthy,reset,wait,m,false);}
static watch_touch_result startup(mock *m) {return watch_touch_standby(rd,wr,healthy,reset,wait,m,true);}
static mock base(void) {return (mock){.id=3,.after=3};}
int main(void) {
    mock m=base();assert(run(&m)==TOUCH_STANDBY_LATCHED);
    assert(m.writes==1 && m.written[0]==3 && m.waits==1 && !m.resets);
    for(unsigned mode=0;mode<3;++mode) {
        m=base();m.old=mode;assert(run(&m)==TOUCH_STANDBY_LATCHED);
    }
    m=base();m.old=3;assert(run(&m)==TOUCH_STANDBY_ALREADY && !m.writes && !m.resets);
    for(unsigned id=0;id<256;++id) {
        if(id==3) continue;
        m=base();m.id=id;assert(run(&m)==TOUCH_STANDBY_SKIPPED && !m.writes && !m.resets);
    }
    m=base();m.old=255;assert(run(&m)==TOUCH_STANDBY_SKIPPED && !m.writes);
    for(unsigned read=1;read<=2;++read) {
        m=base();m.read_fail=read;assert(run(&m)==TOUCH_STANDBY_SKIPPED && !m.writes && !m.resets);
    }
    m=base();m.health_fail_mask=1;assert(run(&m)==TOUCH_STANDBY_SKIPPED && !m.reads && !m.writes);
    m=base();m.read_fail=3;assert(run(&m)==TOUCH_STANDBY_UNCONFIRMED && !m.resets);
    m=base();m.write_fail=1;assert(run(&m)==TOUCH_STANDBY_WRITE_FAILED && m.writes==1);
    m=base();m.after=0;assert(run(&m)==TOUCH_STANDBY_NOT_LATCHED && m.writes==1);
    m=base();m.after=1;assert(run(&m)==TOUCH_STANDBY_NOT_LATCHED && m.writes==2 && m.written[1]==0);
    m=base();m.after=1;m.write_fail=2;assert(run(&m)==TOUCH_STANDBY_RECOVERY_FAILED);
    m=base();m.after=1;m.health_fail_mask=4;assert(run(&m)==TOUCH_STANDBY_RECOVERY_FAILED);
    /* Shared PMIC must remain usable; only bounded touch reset/restore allowed. */
    m=base();m.old=1;m.health_fail_mask=2;assert(run(&m)==TOUCH_STANDBY_RECOVERED);
    assert(m.resets==1 && m.writes==2 && m.written[1]==1);
    m=base();m.health_fail_mask=2;m.reset_fail=true;assert(run(&m)==TOUCH_STANDBY_RECOVERY_FAILED && m.resets==1);
    m=base();m.health_fail_mask=6;assert(run(&m)==TOUCH_STANDBY_RECOVERY_FAILED && m.resets==1);
    m=base();m.health_fail_mask=2;m.read_fail=4;assert(run(&m)==TOUCH_STANDBY_RECOVERY_FAILED);
    m=base();m.health_fail_mask=2;m.write_fail=2;assert(run(&m)==TOUCH_STANDBY_RECOVERY_FAILED);
    m=base();m.health_fail_mask=10;assert(run(&m)==TOUCH_STANDBY_RECOVERY_FAILED);
    m=base();assert(startup(&m)==TOUCH_STANDBY_LATCHED && m.resets==1 && m.writes==1);
    m=base();m.reset_fail=true;assert(startup(&m)==TOUCH_STANDBY_RECOVERY_FAILED && m.resets==1 && !m.reads && !m.writes);
    m=base();m.health_fail_mask=1;assert(startup(&m)==TOUCH_STANDBY_SKIPPED && !m.resets);
    m=base();m.read_fail=1;assert(startup(&m)==TOUCH_STANDBY_SKIPPED && m.resets==1 && !m.writes);
    m=base();m.id=4;assert(startup(&m)==TOUCH_STANDBY_SKIPPED && m.resets==1 && !m.writes);
    m=base();m.read_fail=3;assert(startup(&m)==TOUCH_STANDBY_UNCONFIRMED && m.resets==1);
    m=base();m.health_fail_mask=2;assert(startup(&m)==TOUCH_STANDBY_RECOVERED && m.resets==2);
    puts("Touch standby: identity guard, already asleep, ignored command, sleep NACK, every read/write failure and bounded shared-bus recovery passed");
}

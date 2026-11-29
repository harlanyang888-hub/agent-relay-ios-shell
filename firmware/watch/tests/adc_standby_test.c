#include "watch_adc_standby.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {uint8_t regs[256];int reads,writes,fail_read,fail_write;bool permanent_write_failure;} mock;
static const uint8_t addresses[]={0x47,0x48,0x49,0x4a,0x4b,0x4c,0x40,0x01,0x06};
static void init(mock *m) {
    memset(m,0,sizeof(*m));m->regs[0x41]=m->regs[0x42]=0x71;
    m->regs[0x3d]=0x72;m->regs[0x3e]=0x10;
    m->regs[0x4b]=m->regs[0x4c]=0xff;m->regs[0x40]=0x80;m->regs[1]=0x20;
}
static bool read_reg(void *ctx,uint8_t reg,uint8_t *value) {
    mock *m=ctx;
    if(++m->reads==m->fail_read) return false;
    *value=m->regs[reg];return true;
}
static bool write_reg(void *ctx,uint8_t reg,uint8_t value) {
    mock *m=ctx;bool allowed=false;
    for(unsigned i=0;i<sizeof(addresses);++i) allowed|=reg==addresses[i];
    assert(allowed); // No PMIC or reset register can be written.
    ++m->writes;m->regs[reg]=value; // Simulate failure after device accepted write.
    return m->writes!=m->fail_write && !m->permanent_write_failure;
}
int main(void) {
    mock m,original;init(&original);init(&m);
    assert(watch_adc_standby(read_reg,write_reg,&m)==ADC_STANDBY_APPLIED);
    int successful_reads=m.reads,successful_writes=m.writes;
    assert(successful_writes==7 && m.regs[6]==7 && m.regs[1]==0x7f);
    assert(m.regs[0x47]==0x3f && m.regs[0x48]==0x1f);
    assert(m.regs[0x49]==0x3f && m.regs[0x4a]==0x1f);
    m.reads=m.writes=0;
    assert(watch_adc_standby(read_reg,write_reg,&m)==ADC_STANDBY_ALREADY && m.writes==0);
    for(int i=1;i<=successful_reads;++i) {
        init(&m);m.fail_read=i;
        watch_adc_result r=watch_adc_standby(read_reg,write_reg,&m);
        assert(r==ADC_STANDBY_SKIPPED || r==ADC_STANDBY_ROLLED_BACK);
        assert(memcmp(m.regs,original.regs,sizeof(m.regs))==0);
    }
    for(int i=1;i<=successful_writes;++i) {
        init(&m);m.fail_write=i;
        assert(watch_adc_standby(read_reg,write_reg,&m)==ADC_STANDBY_ROLLED_BACK);
        assert(memcmp(m.regs,original.regs,sizeof(m.regs))==0);
    }
    for(unsigned i=0;i<sizeof(addresses);++i) {
        init(&m);m.regs[addresses[i]]^=1;
        assert(watch_adc_standby(read_reg,write_reg,&m)==ADC_STANDBY_SKIPPED && m.writes==0);
    }
    init(&m);m.permanent_write_failure=true;
    assert(watch_adc_standby(read_reg,write_reg,&m)==ADC_STANDBY_RESTORE_FAILED);
    init(&m);m.regs[0x3d]=0;
    assert(watch_adc_standby(read_reg,write_reg,&m)==ADC_STANDBY_SKIPPED && m.writes==0);
    puts("ADC standby: success, idempotency, unknown state, every read/write failure and restore failure passed");
}

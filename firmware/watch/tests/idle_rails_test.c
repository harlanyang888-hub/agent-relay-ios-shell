#include "watch_idle_rails.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {uint8_t regs[256];int reads,writes,fail_read,fail_write;bool stuck;} mock;
static void init(mock *m) {
    memset(m,0,sizeof(*m));m->regs[3]=0x4a;
    m->regs[0x80]=0x0f;m->regs[0x90]=0xff;m->regs[0x91]=1;
}
static bool read_reg(void *ctx,uint8_t reg,uint8_t *v) {
    mock *m=ctx;if(++m->reads==m->fail_read) return false;
    *v=m->regs[reg];return true;
}
static bool write_reg(void *ctx,uint8_t reg,uint8_t value) {
    mock *m=ctx;
    assert(reg==0x80 || reg==0x90 || reg==0x91);
    uint8_t mask=reg==0x80 ? 0x0e : reg==0x90 ? 0xf8 : 1;
    assert(((m->regs[reg]^value)&(uint8_t)~mask)==0);
    ++m->writes;m->regs[reg]=value;
    return !m->stuck && m->writes!=m->fail_write;
}
int main(void) {
    mock m,original;init(&original);init(&m);
    assert(watch_idle_rails(read_reg,write_reg,&m)==RAILS_APPLIED);
    int reads=m.reads,writes=m.writes;
    assert(m.regs[0x80]==1 && m.regs[0x90]==7 && m.regs[0x91]==0);
    m.reads=m.writes=0;
    assert(watch_idle_rails(read_reg,write_reg,&m)==RAILS_ALREADY && m.writes==0);
    for(int i=1;i<=reads;++i) {
        init(&m);m.fail_read=i;
        watch_rail_result r=watch_idle_rails(read_reg,write_reg,&m);
        assert(r==RAILS_SKIPPED || r==RAILS_ROLLED_BACK);
        assert(memcmp(m.regs,original.regs,sizeof(m.regs))==0);
    }
    for(int i=1;i<=writes;++i) {
        init(&m);m.fail_write=i;
        assert(watch_idle_rails(read_reg,write_reg,&m)==RAILS_ROLLED_BACK);
        assert(memcmp(m.regs,original.regs,sizeof(m.regs))==0);
    }
    const uint8_t regs[]={0x80,0x90,0x91};
    const uint8_t masks[]={0x0e,0xf8,1};
    for(unsigned k=0;k<3;++k) for(unsigned n=0;n<256;++n) {
        init(&m);m.regs[regs[k]]=n;
        watch_rail_result r=watch_idle_rails(read_reg,write_reg,&m);
        if(k==0 && !(n&1)) assert(r==RAILS_SKIPPED && m.writes==0);
        else if(k==1 && (n&7)!=7) assert(r==RAILS_SKIPPED && m.writes==0);
        else {
            assert(r==RAILS_APPLIED);
            assert(m.regs[regs[k]]==(n & (uint8_t)~masks[k]));
        }
    }
    init(&m);m.regs[3]=0;
    assert(watch_idle_rails(read_reg,write_reg,&m)==RAILS_SKIPPED && m.writes==0);
    init(&m);m.stuck=true;
    assert(watch_idle_rails(read_reg,write_reg,&m)==RAILS_RESTORE_FAILED);
    puts("Unused rails: all256 masks, critical supply preservation, every I/O failure, rollback and idempotency passed");
}

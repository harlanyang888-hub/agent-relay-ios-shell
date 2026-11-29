#include "watch_idle_rails.h"
#include <stddef.h>

/* Board schematic v1.0 and bundled XPowersAXP2101 driver:
 * unused DCDC2..4, ALDO4, BLDO1/2, CPUSLDO, DLDO1/2 only.
 * Keep DCDC1 (ESP/BLE/flash), ALDO1 (audio), ALDO2 (display enable),
 * ALDO3 (motor), all voltage settings and RTC/charger configuration intact. */
watch_rail_result watch_idle_rails(watch_rail_read read,watch_rail_write write,void *ctx) {
    static const uint8_t regs[]={0x80,0x90,0x91};
    static const uint8_t clear_masks[]={0x0e,0xf8,0x01};
    uint8_t before[3],target[3],id=0;
    if(!read(ctx,0x03,&id) || id!=0x4a) return RAILS_SKIPPED;
    bool changed=false;
    for(size_t i=0;i<3;++i) {
        if(!read(ctx,regs[i],&before[i])) return RAILS_SKIPPED;
        target[i]=before[i] & (uint8_t)~clear_masks[i];
        changed=changed || target[i]!=before[i];
    }
    if(!(before[0]&1) || (before[1]&7)!=7) return RAILS_SKIPPED;
    if(!changed) return RAILS_ALREADY;
    size_t attempted=0;
    bool ok=true;
    for(size_t i=0;i<3;++i) {
        if(target[i]==before[i]) continue;
        attempted=i+1;
        uint8_t actual=0;
        if(!write(ctx,regs[i],target[i]) || !read(ctx,regs[i],&actual) || actual!=target[i]) {ok=false;break;}
    }
    uint8_t status=0;
    if(ok) ok=read(ctx,0x03,&id) && id==0x4a && read(ctx,0x00,&status);
    if(ok) return RAILS_APPLIED;
    bool restored=true;
    while(attempted) {
        size_t i=--attempted;
        if(target[i]==before[i]) continue;
        uint8_t value=0;
        bool written=write(ctx,regs[i],before[i]);
        bool verified=read(ctx,regs[i],&value);
        restored=written && verified && value==before[i] && restored;
    }
    return restored ? RAILS_ROLLED_BACK : RAILS_RESTORE_FAILED;
}

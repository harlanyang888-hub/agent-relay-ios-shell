#include "watch_adc_standby.h"
#include <stddef.h>

/* ES7210 stop sequence: Espressif esp-adf 118ba17dd1756c9f34bc8f38a6794142afb61266,
 * components/esp_codec_dev/device/es7210/es7210.c, es7210_stop().
 * The baseline fingerprint is board-specific measured state, not a chip ID.
 * No PMIC, reset, bus clock or analog supply is changed. */
watch_adc_result watch_adc_standby(watch_adc_read_fn read,watch_adc_write_fn write,void *ctx) {
    static const uint8_t regs[]={0x47,0x48,0x49,0x4a,0x4b,0x4c,0x40,0x01,0x06};
    static const uint8_t baseline[]={0,0,0,0,0xff,0xff,0x80,0x20,0};
    /* ES7210 DS rev21 pp23-24: 47/49 bits7:6 and 48/4a bits7:5
     * are reserved. Set only documented low-power bits, preserving zeros. */
    static const uint8_t target[]={0x3f,0x1f,0x3f,0x1f,0xff,0xff,0xc0,0x7f,0x07};
    uint8_t before[sizeof(regs)],bias1=0,bias2=0,id1=0,id0=0;
    bool original=true,already=true;
    if(!read(ctx,0x3d,&id1) || !read(ctx,0x3e,&id0) || id1!=0x72 || id0!=0x10)
        return ADC_STANDBY_SKIPPED;
    if(!read(ctx,0x41,&bias1) || !read(ctx,0x42,&bias2) || bias1!=0x71 || bias2!=0x71)
        return ADC_STANDBY_SKIPPED;
    for(size_t i=0;i<sizeof(regs);++i) {
        if(!read(ctx,regs[i],&before[i])) return ADC_STANDBY_SKIPPED;
        original=original && before[i]==baseline[i];
        already=already && before[i]==target[i];
    }
    if(already) return ADC_STANDBY_ALREADY;
    if(!original) return ADC_STANDBY_SKIPPED;
    size_t attempted=0;
    for(size_t i=0;i<sizeof(regs);++i) {
        if(before[i]==target[i]) continue;
        attempted=i+1; // Include a failed write: the target may have received it.
        uint8_t actual=0;
        if(!write(ctx,regs[i],target[i]) || !read(ctx,regs[i],&actual) || actual!=target[i]) {
            bool restored=true;
            while(attempted) {
                size_t j=--attempted;
                if(before[j]==target[j]) continue;
                uint8_t restored_value=0;
                bool ok=write(ctx,regs[j],before[j]);
                bool verified=read(ctx,regs[j],&restored_value);
                restored=ok && verified && restored_value==before[j] && restored;
            }
            return restored ? ADC_STANDBY_ROLLED_BACK : ADC_STANDBY_RESTORE_FAILED;
        }
    }
    return ADC_STANDBY_APPLIED;
}

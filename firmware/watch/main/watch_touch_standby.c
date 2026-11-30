#include "watch_touch_standby.h"

/* Vendor FT3x68 driver identifies FT3168 via A0=03 and exposes A5=03
 * hibernate. E11 permits one initial dedicated reset to establish a known
 * probe window before the panel enters deep standby. Never periodically poll
 * or repeatedly wake a sleeping device merely to put it back to sleep.
 * A NACK after hibernate is permitted but is not proof of reduced current. */
watch_touch_result watch_touch_standby(watch_touch_read_fn read,watch_touch_write_fn write,
    watch_touch_health_fn health,watch_touch_reset_fn reset,watch_touch_wait_fn wait,void *ctx,bool reset_before_probe) {
    uint8_t id=0,old=0,mode=0;
    if(!health(ctx)) return TOUCH_STANDBY_SKIPPED;
    if(reset_before_probe && !reset(ctx)) return TOUCH_STANDBY_RECOVERY_FAILED;
    /* No other I2C slave access between reset and the touch ID/mode reads. */
    if(!read(ctx,0xa0,&id) || id!=0x03 || !read(ctx,0xa5,&old) || old>3)
        return TOUCH_STANDBY_SKIPPED;
    if(old==3) return TOUCH_STANDBY_ALREADY;
    bool sent=write(ctx,0xa5,3);
    wait(ctx);
    bool readable=read(ctx,0xa5,&mode);
    if(!health(ctx)) {
        /* Only touch's own reset GPIO may be used. Never reset the I2C bus,
         * power chip, main rail, display, motor, radio or pairing storage. */
        if(!reset(ctx) || !health(ctx) || !read(ctx,0xa0,&id) || id!=3 ||
           !write(ctx,0xa5,old) || !health(ctx)) return TOUCH_STANDBY_RECOVERY_FAILED;
        return TOUCH_STANDBY_RECOVERED;
    }
    if(!sent) return TOUCH_STANDBY_WRITE_FAILED;
    if(!readable) return TOUCH_STANDBY_UNCONFIRMED;
    if(mode==3) return TOUCH_STANDBY_LATCHED;
    /* Ignored/automatically changed mode is not a successful optimization.
     * Preserve the observed baseline if the attempted write changed it. */
    if(mode!=old) {
        if(!write(ctx,0xa5,old) || !health(ctx)) return TOUCH_STANDBY_RECOVERY_FAILED;
    }
    return TOUCH_STANDBY_NOT_LATCHED;
}

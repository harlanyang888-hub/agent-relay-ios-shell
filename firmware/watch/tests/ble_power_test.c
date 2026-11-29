#include "watch_ble_power.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    watch_ble_power s;watch_ble_power_init(&s);
    assert(!watch_ble_power_claim(&s,1,true,true,true,100000));
    watch_ble_power_connected(&s,1,100);
    assert(!watch_ble_power_claim(&s,1,true,true,true,30099));
    assert(watch_ble_power_claim(&s,1,true,true,true,30100));
    /* Regardless of asynchronous success, rejection or API error, no repeat. */
    for(unsigned i=0;i<1000;++i) assert(!watch_ble_power_claim(&s,1,true,true,true,40000+i*1000));
    for(unsigned mask=0;mask<8;++mask) {
        watch_ble_power_connected(&s,1,0);
        bool ready=mask==7;
        assert(watch_ble_power_claim(&s,1,mask&1,mask&2,mask&4,30000)==ready);
        if(!ready) {
            assert(!watch_ble_power_claim(&s,1,true,true,true,39999));
            assert(watch_ble_power_claim(&s,1,true,true,true,40000));
        }
    }
    /* A gesture/pending ACK near the scheduled request postpones only saving. */
    watch_ble_power_connected(&s,1,0);
    assert(!watch_ble_power_claim(&s,1,true,true,false,29999));
    assert(!watch_ble_power_claim(&s,1,true,true,true,30000));
    assert(watch_ble_power_claim(&s,1,true,true,true,39999));
    /* Stale link events do not clear the new connection's one-shot budget. */
    watch_ble_power_connected(&s,2,50000);
    watch_ble_power_disconnected(&s,1);
    assert(s.handle==2);
    assert(!watch_ble_power_claim(&s,1,true,true,true,80000));
    assert(watch_ble_power_claim(&s,2,true,true,true,80000));
    watch_ble_power_disconnected(&s,2);
    assert(!watch_ble_power_claim(&s,2,true,true,true,100000));
    /* Same handle reused after disconnect gets a fresh settling period. */
    watch_ble_power_connected(&s,2,100000);
    assert(!watch_ble_power_claim(&s,2,true,true,true,129999));
    assert(watch_ble_power_claim(&s,2,true,true,true,130000));
    watch_ble_power_connected(&s,1,UINT64_C(5000000000));
    assert(!watch_ble_power_claim(&s,1,true,true,true,1));
    assert(watch_ble_power_claim(&s,1,true,true,true,UINT64_C(5000030000)));
    assert(watch_ble_power_matches(24,1,200));
    assert(watch_ble_power_matches(36,1,600));
    assert(!watch_ble_power_matches(23,1,200));
    assert(!watch_ble_power_matches(37,1,200));
    assert(!watch_ble_power_matches(24,0,200));
    assert(!watch_ble_power_matches(24,2,200));
    assert(!watch_ble_power_matches(24,1,72));
    assert(!watch_ble_power_matches(24,1,601));
    puts("BLE power: settle/quiet bounds, secure/subscribed/idle gating, one-shot failure budget, stale disconnects and reconnects passed");
}

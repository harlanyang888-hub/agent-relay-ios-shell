#include "watch_wait_policy.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    for(unsigned mask=0;mask<128;++mask) {
        unsigned actual=watch_wait_ms(mask&1,mask&2,mask&4,mask&8,mask&16,mask&32,mask&64);
        assert(actual==(mask ? 10 : 1000));
    }
    assert(!watch_next_wake_high(true,false)); // BOOT idle-high -> press-low.
    assert(watch_next_wake_high(true,true));   // BOOT pressed-low -> release-high.
    assert(watch_next_wake_high(false,false)); // PWR idle-low -> press-high.
    assert(!watch_next_wake_high(false,true)); // PWR pressed-high -> release-low.
    puts("Wait policy: every pending/button/debounce state retains10ms; both press/release wake polarities passed");
}

"""Compile the production rail operation with a simulated I2C boundary."""
from pathlib import Path
import subprocess,tempfile
source=Path('firmware/watch/main/watch_battery.c').read_text(encoding='utf-8')
start=source.index('static bool restore_audio_rail(void)')
end=source.index('\nvoid watch_battery_packet',start)
function=source[start:end].replace('restore_audio_rail','disable_unused_audio_rail')
harness=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
static uint8_t reg90,chip;
static unsigned reads,writes;
static bool read_fail,verify_fail,write_fail;
static bool read_reg(uint8_t reg,uint8_t *out,size_t n) {
 assert(n==1);reads++;
 if(read_fail) return false;
 if(reg==3) {*out=chip;return true;}
 assert(reg==0x90);
 if(verify_fail && writes==1) {verify_fail=false;return false;}
 *out=reg90;return true;
}
static bool write_reg(uint8_t reg,uint8_t value) {
 assert(reg==0x90);writes++;
 if(write_fail && writes==1) return false;
 reg90=value;return true;
}
'''
tests=r'''
static void reset(uint8_t value) {reg90=value;chip=0x4a;reads=writes=0;read_fail=verify_fail=write_fail=false;}
int main(void) {
 for(unsigned i=0;i<256;i++) {
  reset(i);assert(disable_unused_audio_rail());assert(reg90==(i|1));assert(writes==!(i&1));
 }
 reset(255);chip=0;assert(!disable_unused_audio_rail());assert(writes==0);
 reset(255);read_fail=true;assert(!disable_unused_audio_rail());assert(writes==0);
 reset(254);verify_fail=true;assert(!disable_unused_audio_rail());assert(writes==2 && reg90==254);
 reset(254);write_fail=true;assert(!disable_unused_audio_rail());assert(writes==2 && reg90==254);
 return 0;
}
'''
# The log stub must evaluate its arguments to keep the production variable used.
harness=harness.replace('#define ESP_LOGW(...) ((void)0)', '#include <stdio.h>\n#define ESP_LOGW(tag,...) ((void)printf(__VA_ARGS__))')
with tempfile.TemporaryDirectory() as folder:
 root=Path(folder);c=root/'test.c';binary=root/'test';c.write_text(harness+function+tests)
 subprocess.run(['gcc','-std=c11','-Wall','-Wextra','-Werror',str(c),'-o',str(binary)],check=True)
 subprocess.run([str(binary)],check=True)
print('Production ALDO1 operation: all 256 rail masks, no-write guards and rollback passed')

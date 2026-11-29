"""Compile the production GATT callback with only SDK boundaries stubbed.

NimBLE v5.5.1's notify path reads with BLE_HS_CONN_HANDLE_NONE; peer reads
still require encryption. No hardware, firmware flashing or phone is used.
"""
import argparse
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--expect-bug', action='store_true')
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
source = (root / 'firmware/watch/main/main.c').read_text(encoding='utf-8')
start = source.index('static int access_value(')
end = source.index('static const struct ble_gatt_svc_def services[]', start)
callback = source[start:end]
stubs = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define BLE_HS_CONN_HANDLE_NONE UINT16_MAX
#define BLE_ATT_ERR_INSUFFICIENT_ENC 15
#define BLE_ATT_ERR_INSUFFICIENT_RES 17
#define BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN 13
#define BLE_ATT_ERR_UNLIKELY 14
#define BLE_GATT_ACCESS_OP_READ_CHR 0
#define BLE_GATT_ACCESS_OP_WRITE_CHR 1
#define pdTRUE 1
#define portENTER_CRITICAL(p) ((void)(p))
#define portEXIT_CRITICAL(p) ((void)(p))
struct os_mbuf { uint8_t bytes[64]; uint16_t len; };
struct ble_gatt_access_ctxt { int op; struct os_mbuf *om; };
struct ble_gap_conn_desc { struct { bool encrypted; } sec_state; };
static bool peer_encrypted;
static bool queue_accepts=true;
static unsigned wake_signals;
static void watch_wake_signal(void) { ++wake_signals; }
static int packet_lock;
static uint8_t readable_packet[20], identity[16];
static unsigned readable_length;
enum { PHONE_STATE };
typedef struct { int kind; uint16_t handle; uint8_t data[20]; } app_event;
static void *events;
static int ble_gap_conn_find(uint16_t conn, struct ble_gap_conn_desc *desc) {
    if(conn==BLE_HS_CONN_HANDLE_NONE) return -1;
    desc->sec_state.encrypted=peer_encrypted; return 0;
}
static int os_mbuf_append(struct os_mbuf *om, const void *data, unsigned n) {
    if(om->len+n>sizeof(om->bytes)) return -1;
    memcpy(om->bytes+om->len,data,n);om->len+=(uint16_t)n;return 0;
}
#define OS_MBUF_PKTLEN(om) ((om)->len)
static int ble_hs_mbuf_to_flat(struct os_mbuf *om, void *dst, unsigned max, uint16_t *length) {
    if(om->len>max)return -1;
    memcpy(dst,om->bytes,om->len);*length=om->len;return 0;
}
static int xQueueSend(void *queue, const app_event *event, int wait) {
    (void)queue;(void)event;(void)wait;return queue_accepts ? pdTRUE : 0;
}
static void watch_battery_packet(uint8_t *out) { memset(out,0,12);out[0]=1;out[2]=96; }
static bool watch_battery_request(uint16_t token) { return token!=0; }
'''
tests = r'''
int main(void) {
    struct os_mbuf om={0};
    struct ble_gatt_access_ctxt ctx={.op=BLE_GATT_ACCESS_OP_READ_CHR,.om=&om};
    peer_encrypted=true;
    assert(access_value(1,23,&ctx,(void*)4)==0 && om.len==12 && om.bytes[2]==96);
    om.len=0;peer_encrypted=false;
    assert(access_value(1,23,&ctx,(void*)4)==BLE_ATT_ERR_INSUFFICIENT_ENC);
    assert(access_value(1,21,&ctx,(void*)3)==BLE_ATT_ERR_INSUFFICIENT_ENC);
    assert(access_value(1,17,&ctx,(void*)1)==BLE_ATT_ERR_INSUFFICIENT_ENC);
    peer_encrypted=true;om.len=0;
    int rc=access_value(BLE_HS_CONN_HANDLE_NONE,23,&ctx,(void*)4);
    if(EXPECT_BUG) {
        assert(rc==BLE_ATT_ERR_INSUFFICIENT_ENC);
        puts("Reproduced: encrypted peer read succeeds, NimBLE internal battery notification read is rejected");
        return 0;
    }
    assert(rc==0 && om.len==12 && om.bytes[2]==96);
    om.len=0;
    assert(access_value(BLE_HS_CONN_HANDLE_NONE,21,&ctx,(void*)3)==BLE_ATT_ERR_INSUFFICIENT_ENC);
    assert(access_value(BLE_HS_CONN_HANDLE_NONE,17,&ctx,(void*)1)==BLE_ATT_ERR_INSUFFICIENT_ENC);
    ctx.op=BLE_GATT_ACCESS_OP_WRITE_CHR;
    assert(access_value(BLE_HS_CONN_HANDLE_NONE,23,&ctx,(void*)4)==BLE_ATT_ERR_INSUFFICIENT_ENC);
    assert(access_value(BLE_HS_CONN_HANDLE_NONE,19,&ctx,(void*)2)==BLE_ATT_ERR_INSUFFICIENT_ENC);
    peer_encrypted=false;
    assert(access_value(1,23,&ctx,(void*)4)==BLE_ATT_ERR_INSUFFICIENT_ENC);
    om.len=20;
    assert(access_value(1,19,&ctx,(void*)2)==BLE_ATT_ERR_INSUFFICIENT_ENC && wake_signals==0);
    peer_encrypted=true;
    assert(access_value(1,19,&ctx,(void*)2)==0 && wake_signals==1);
    queue_accepts=false;
    assert(access_value(1,19,&ctx,(void*)2)==BLE_ATT_ERR_INSUFFICIENT_RES && wake_signals==1);
    om.len=19;
    assert(access_value(1,19,&ctx,(void*)2)==BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN && wake_signals==1);
    puts("Production callback: local battery notify read succeeds; unencrypted peers, identity, button data and writes remain protected");
}
'''.replace('EXPECT_BUG', '1' if args.expect_bug else '0')
with tempfile.TemporaryDirectory(prefix='relay-battery-access-') as directory:
    path=Path(directory); c=path/'callback.c'; binary=path/'callback-test'
    c.write_text(stubs+callback+tests,encoding='utf-8')
    subprocess.run(['gcc','-std=c11','-Wall','-Wextra','-Werror',str(c),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)

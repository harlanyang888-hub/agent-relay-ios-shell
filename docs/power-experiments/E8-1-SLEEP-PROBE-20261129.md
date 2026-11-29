# E8.1: 3ms sleep gate and residency diagnostics

Base physical E8 404d07b. Keep phone52, protocol, wake bridge, button timings,
BLE parameters and all PMIC/ADC/panel states. Change RTOS tick100-to1000Hz and
retain idle-before-sleep3ticks, as in official IDF5.5.1 NimBLE power_save example.
Effective minimum window30ms-to3ms; millisecond-based application delays remain
10ms active and1000ms idle. Higher tick rate may add active-mode overhead, so
do not assume a runtime gain merely from the setting.

Log connection interval,latency,supervision values at connect/update without
requesting any parameter changes. Enable PM_PROFILING and PM_LIGHT_SLEEP_CALLBACKS.
Callbacks only increment bounded counters and cumulative durations under a short
critical section; no logging, allocation, delay or division. At existing60second
battery diagnostics, snapshot/release that lock, then log and dump IDF power locks
only if a USB host is connected. No new periodic wake source. Monitor actual sleep
success/rejection and high-frequency lock hold times before another discharge run.

USB host locks light sleep, so connected observations alone do not establish sleep
on battery. A short unplug period then reconnect/serial snapshot can retain and
expose cumulative sleep and PM lock counters. The probe adds overhead and is not
a pristine production battery benchmark. Do not present elapsed sleep-call time
as exact residence time if SDK reports rejects.

Validation: original protocol, wake bridge/race/fallback, all wait-policy states,
battery authentication/queue/wake and ADC/rail recovery tests passed. CI46248761886
passed full IDF build/config assertions at10874b11cfd37294ccd3b31c8f541517015320be.
Phone8 core files still match52 baseline. Application609056bytes SHA256
e0fcbd16560ee600489ad150d5d572900189c9bbce99cb7d5f46553db9b6a0bf.
Artifacts D:/ahk脚本/agent-relay-ios-shell-builds/esp32-watch-10874b1.

Physical flash completed overCOM4, all-region hashes passed and NVS retained.
Pre-flash reportbe050ea3-befc-4adc-9b64-816765ee668a showed recording=false.
Current watch now runs E8.1 diagnostic10874b1, with unchanged external supply
state80=01/90=07/91=00, ADC standby, panel command transfersESP_OK. Battery
valid82%,USB charging4206mV, encrypted/bonded/subscribed ready around1.040s,
phone reply0 around1.820s. Boot confirms tick1000Hz,min_sleep3ms,callbacksESP_OK.
USB-connected baseline candidates0,slept_us0,SDK success/reject0/0; USB sleep
lock active, as intended. This connected snapshot is not a failed battery test.

New live BLE descriptor interval24*1.25ms=30ms,latency0,supervision720ms.
This supports the30ms-gate mismatch under current connection conditions: usable
window after radio activity/prewake is shorter than the interval. Historical E8
did not log its connection interval, so do not assert all its historical windows
were identical or that this alone explains the entire measured difference.

Serial: D:/ahk脚本/agent-relay-ios-shell-builds/watch-E8-1-10874b1-boot.log.
Requested only a2minute unplug/replug to inspect retained sleep counters, no
recording/discharge trial. Await that measurement before declaring the cause
confirmed or claiming a larger runtime improvement. Retain E8 binary for rollback;
external power configuration is identical.

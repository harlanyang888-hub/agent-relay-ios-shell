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

Deployment and validation pending. Until a confirmed flash, device remains E8.
Retain E8 binary for rollback; external power configuration is identical.

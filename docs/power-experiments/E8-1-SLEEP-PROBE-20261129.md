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

## Follow-up: bidirectional ACK and missing console

Source audit: PHONE_STATE writes enqueue before notifying the application task.
The single pending request is retried every1000ms; normal commands expire after
8000ms, sync after5000ms. RECEIVED does not complete the request or trigger a
success haptic; only an accepted APPLIED response does. Rejected/timeout paths
give failure feedback. Pending/deferred work retains10ms task waits, but this is
not an explicit NO_LIGHT_SLEEP lock. Do not describe that wait as continuous
awake time or claim battery-powered ACK behavior has been measured already.

Reran production wake mocks, every wait-policy combination, protocol, battery
callback authentication/queue, ADC and unused-rail rollback tests: all passed.
These tests do not emulate radio timing or attest actual haptic delivery.

Remote phone report8a91c675-c573-4649-9f84-a2d115572ea8 received2026-11-29T10:28:30Z
shows phone1.0.52(55), recording=false, and uninterrupted minute battery reports
through10:28:26Z. Both a normal console read and a65second terminal-DTR read
returned no bytes. Therefore no new sleep counter result is available; battery
task/BLE telemetry remains live, so a silent console alone is not a firmware hang.
No new firmware was flashed in this follow-up.

IDF5.5.1 USB Serial/JTAG documentation explicitly describes clock gating during
light sleep and possible host failure to re-enumerate afterward. This is a
plausible console failure mechanism, not confirmed root cause. Requested one
3second computer-end unplug/replug without resetting the watch to test transport
recovery while preserving RAM counters. Do not start another discharge trial yet.
Reference: https://docs.espressif.com/projects/esp-idf/en/v5.5.1/esp32s3/api-guides/usb-serial-jtag-console.html

## Replug result: real automatic light sleep observed

After the user reported reconnected, a65second read without reset recovered
console output at uptime2820765397us. No USB device restart or firmware flash
was performed. Log: D:/ahk脚本/agent-relay-ios-shell-builds/watch-E8-1-replug-check.log.
USB recovery cause is not isolated by this observation.

- Probe candidates7767; all7767 windows below30000us.
- Positive exits7265; cumulative sleep-call elapsed162910206us; longest23357us.
- SDK light_sleep_counts7265; light_sleep_reject_counts0.
- USB NO_LIGHT_SLEEP lock held2606598753us,93%of boot time.
- GPIO wake ready1; button_irqs0; idle_waits2822; idle_notifications2.
- Battery valid100%,USB present,charging0,4106mV.

All observed candidate windows would fail the old30ms duration gate at the
point measured, supporting the concrete threshold mismatch under this run's
conditions. This is not a historical E8 radio trace or an energy measurement.
USB dominates this boot's duration; the cumulative162.9seconds must not be
divided by total uptime and presented as battery-only sleep duty. Subtracting
USB lock time leaves roughly214seconds of potentially unlocked time, but that
estimate spans multiple USB transitions and is not a clean bounded experiment.
Elapsed esp_light_sleep_start call time includes entry/exit overhead, not exact
deep residency. No button press occurred since this boot, so no battery-powered
ACK/haptic validation has yet been established by these counters.

Requested one unplugged test: phone locked,2minute idle,then start/pause/resume/
PWR-long-send,observe haptic/latency,then reconnect. Compare matching request
sequences across phone replies and watch accepted/haptic logs when available.
Do not ask for a10%discharge test or claim net current reduction yet.

## User gesture test and phone evidence

User feedback: "还可以"; treat as no reported obvious experience regression,
not a quantified latency comparison or an exhaustive reliability result.
Archived phone reportaa0c36cc-f992-4fd8-9223-041dce1f4fa8 received11:01:46Z.
Test was battery-powered; phone state2 and protectedData=false during capture.
At10:41:25Z action1 sequence0006 initiated capture;10:41:28Z frames confirmed.
At10:41:36Z action2 sequence0008 paused segment1,9.2725seconds.
At10:41:40Z action2 sequence000a resumed capture;10:41:42Z frames confirmed.
At10:41:49Z action3 sequence000c ended/sent; two segments persisted,total17.6s,
server accepted message0103c1c8-4b6e-4c8b-b90e-2bb08d7fa140 same second.
ACK write callbacks show error=nil. Phone-side ATT completion does not by itself
prove application-level ACK acceptance or physical motor action on the watch.
Historical watch ACK/haptic logs were not streamed while USB was unplugged;
do not present future cumulative sleep snapshots as a per-message haptic trace.
No new firmware changes or added interaction power lock during this test.

At10:59:30Z phone foreground launch/restoration reread old action3 sequence000c;
do not count these same-id replay logs as a new user SEND or duplicate upload.
At11:00:24Z battery94%,4.06V;11:01:24Z USB attached,100%,4.11V. This rapid
percentage jump is gauge/USB-sensitive evidence: avoid using the charge-attached
100%value as an interchangeable energy starting point. Future continuation uses
existing90-to80 and80-to70 windows for comparison, without another firmware change.

Post-test console recovered without reset,logwatch-E8-1-after-gesture-test.log:
uptime4558489034us,button_irqs16,wake_ready1,candidates61647,below30ms58621,
positive_exits56859,elapsed1338786890us,max58832us. SDKsuccess56670,reject189.
Thus positive_exits includes rejected attempts with positive call duration;
use SDKsuccess for actual successful entry count. Reject189of56859attempts is
about0.33%,not evidence of lost ACKs; radio/application reliability needs its
own trace. USB lock cumulative2814972757us makes full-boot SLEEP29% unsuitable
as battery-only duty. Observations support ongoing real sleep plus working
phone workflow,not measured net energy saving or zero historical ACK loss.

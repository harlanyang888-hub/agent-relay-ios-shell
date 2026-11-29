# E8.2: remove detailed power-lock profiling overhead

Preserved baseline tags pushed to origin:
- watch-e8.1-validated ->10874b11cfd37294ccd3b31c8f541517015320be,physical E8.1.
- watch-e8.1-results ->17f4169,E8.1 battery result/history review.
Known rollback artifact esp32-watch-10874b1,app SHA256
e0fcbd16560ee600489ad150d5d572900189c9bbce99cb7d5f46553db9b6a0bf.

Candidate changes only detailed CONFIG_PM_PROFILING from enabled to disabled.
Guard esp_pm_dump_locks by that option; retain lightweight sleep callbacks,
minute battery notifications,1000Hz/3tick gate,80/40DFS,GPIO wake,all protocol
timings,BLE parameters and external rail/standby states. Runtime diagnostic
label E8.2 identifies the candidate; no phone update.

Motivation: live E8.1 lock dump had millions of RTOS CPU_FREQ_MAX acquisitions.
Detailed profiling timestamps/accounting adds work on lock operations. Removing
it eliminates measurement overhead, not a newly discovered functional fault.
Gain is unmeasured, expected to be incremental; no promise of another doubling.
Retained callback positive-exit count includes positive-duration rejected calls;
without SDK profiling success/reject counters, do not label it successful sleeps.
Use saved E8.1 for detailed profiling if further attribution is required.

This does not change idle task1second health timeout or ACK wait behavior.
Build/config assertions and existing recovery tests must pass before flashing.
Then verify a short battery-powered recording sequence before using90→80 and
80→70 comparisons. Do not restart a new discharge trial merely because this
candidate has been prepared. Physical deployment/result recorded separately.

## Physical deployment

CI46274464176 passed protocol/wake/wait/battery/rail/ADC tests,full IDF5.5.1
build and sdkconfig assertions at3b49975fcd006ea1dfae4dd79efab73ab5f56259.
Separate Ubuntu host checks passed; eight phone core files match52 baseline.
App606752bytes,SHA2563891b5abd0fc6e38c093409a13b0e963bfcef7a139fb4ba35ef1a3240b252f4e.
Artifact D:/ahk脚本/agent-relay-ios-shell-builds/esp32-watch-3b49975.
Preflash phone reportdb984a8d-b2eb-428d-8565-47f607758245 received14:46:24Z,
recording=false,capturedSeconds0. USB COM4 available. Factory32MB backup verified;
flash succeeded with all-region hash checks,no NVS erase.

Boot logwatch-E8-2-3b49975-boot.log confirms E8.2 callbacksESP_OK,1000Hz,3ms,
DFS80/40,automatic light sleep enabled,GPIO wake ready. PMIC80=01/90=07/91=00,
ADC already in standby,panel sleep command transfersESP_OK,valid100%4107mV USB.
Encrypted/bonded link connected around1.049s,subscribed ready; BLE interval30ms,
latency0,supervision720ms. Phone snapshot accepted around1.828s,capture0,pending0.
I2C6a absent-address probe NACK is followed by correct6b IMU identity05; not a
new bus failure. No assertion/panic observed in the startup capture.

Requested one unplugged locked-phone start/pause/resume/PWR-long-send sequence,
watch haptic/latency observation; user validation pending. No power gain claimed.
Both baseline tags also imported into Ubuntu workspace. Current physical watch
is E8.2; E8.1 remains the validated rollback tag/artifact and energy comparator.

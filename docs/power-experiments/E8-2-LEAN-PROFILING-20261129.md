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

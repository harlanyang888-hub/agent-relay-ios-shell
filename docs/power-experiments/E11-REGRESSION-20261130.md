# E11 observed discharge regression — suspend benefit claim

Source watch-battery-10.jsonl SHA256
7e6eaea42629dd01456fb6f6d79d39441de449bf41c49afefd1bde91594df4b5.
Compared with E9 watch-battery-7.jsonl (see E9 result).
Post-restoration unplugged segment2026-11-30 05:36:33Z–07:01:17Z:
86 valid battery-only samples,100%/4082mV to70%/3819mV;
max gap60s, no observed uptime rollback. No firmware identity field in
telemetry: E11 attribution follows recorded flash and continuous uptime.

| Window | E9 | E11 | E11 duration change |
|---|---|---|---|
|90→80|109m38s|27m54s|−74.6%|
|80→70|92m42s|26m55s|−71.0%|
|90→70|202m20s|54m49s|−72.9%|
|first<=4000mV to first<=3900mV|124m36s|35m53s|−71.2%|

Percentage endpoints differ in voltage, so the voltage cross-check matters.
Both show substantial regression, not evidence for an E11 gain. These are
observed windows, not whole-battery lifetime or measured average current.
Recording/reconnection workload is not fully controlled by this export.

Compared E9 to E11: main gesture/ACK loop, wake bridge and sdkconfig unchanged.
Changes are FT reset/probe/hibernate, panel4F01, display pin parking and startup
ordering. BLE45ms/latency1 was confirmed after restoration, but not continuously
attested through discharge. Candidates: lost/rejected automatic light sleep,
new external-chip/pin electrical load, connection/workload change. No unique
root cause established. NACK after sleep write remains ambiguous; post-reset
A5=0 does not reveal the pre-reset baseline. Do not assert success from it.

At investigation phone report02f94b23-a35b-4fd0-8510-e9606c17024e shows
recording=false; no USB serial port present. Preserve this boot: reconnect USB
without reset, collect cumulative PM/light-sleep/lock/BLE diagnostics before
any reflash. USB itself blocks subsequent sleep; inspect accumulated preplug
counters, not just instantaneous lock state. Rollback target if needed is
original E9 13196b7 (retain BLE gain), not pre-BLE E8.1. External retained
power state requires explicit restoration/power-cycle assessment.

## Live capture and rollback

USB reattached; read without --reset, with DTR only,65s capture saved to
watch-E11-regression-live-20261130.log. Uptime5743906225us: successful
Light Sleep66353, rejected78; PM SLEEP4642951854us (~80% of boot time),
USB no-sleep lock424523012us (~8%, includes post-test charging); I2C lock
372616us total, inactive. Thus total Light Sleep failure and persistent I2C
lock are not supported. Counters are cumulative, not a precise discharge-only
measurement; no historical BLE timing change log in this short capture.

After preserving evidence, restored original E9 artifact13196b7/CI46279629061,
all flash hashes verified, NVS kept. Phone report92625f78-d8ae-43b1-b423-f64ff1d0970c
recording=false. Boot log watch-E9-restored-after-regression-20261130.log:
encrypted/bonded/subscribed1051ms, phone snapshot1831ms. Full external-chip
power-cycle requested before drawing conclusions about restored power draw.

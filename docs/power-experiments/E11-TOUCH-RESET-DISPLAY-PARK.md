# E11: touch startup reset and display GPIO parking

Based on b50de6f (E10); retain E9 BLE parameters, ACK protocol, gesture timing,
sleep policy and iPhone 1.0.52 baseline. No CPU/core/rail changes.

At boot, check PMIC health, pulse only FT3168 RESET GPIO9 low for at least
3 ms and wait at least 70 ms, then read A0/A5 without another I2C slave
transaction in between. Only identified A0=03 with a valid mode may receive
A5=03. A post-write NACK is unconfirmed, not proof of hibernation. An ignored
write is not success. Recovery is bounded and restricted to touch reset.
Touch probing now precedes panel deep standby. No periodic touch polling.

Keep panel commands 28,10,4F/01. After successful SPI device removal AND bus
release, deassert CS12, keep RESET8 high, CLK11 low; disable MCU input/output
buffers on data4..7 with weak pulldowns, and disable TE13 buffers without
pulls. Keep these active configurations during Light Sleep. Never globally
hold GPIOs or drive the panel TE output. No button, motor or I2C pins parked.
Future screen use must reset/reinitialize the panel. Flash rollback alone
does not necessarily restore an external chip's retained power state.

FT3168 datasheet typical active/monitor/sleep currents are 1.5 mA/30 uA/10 uA;
the benefit depends on its actual initial state and successful sleep entry.
The proposed 0–2 mA is an estimate, not a measurement. GPIO parking gain is
unknown and may be negligible. No runtime or battery-life claim until data.

Validation: compile production touch and GPIO code against failure-injection
mocks, run existing protocol/wake/rail/ADC tests, full IDF build, check all
eight protected phone files. On hardware verify touch reads, PMIC/battery,
bond/subscriptions and retained E9 BLE negotiation before asking for one
combined locked-phone start/pause/resume/PWR-send test.

Sources: https://files.waveshare.com/wiki/common/FT3168.pdf ;
https://files.waveshare.com/wiki/common/CO5300_Datasheet_V0.00.pdf ;
https://files.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.06/ESP32-S3-Touch-AMOLED-2.06.pdf

## Deployment 2026-11-30

Firmware 83ab5f33cf5795e1c07ba633a3df9d30752e16ae, CI 46357036311
passed. App 612080 bytes, SHA256
9befbd771c9b430c225a5bd4192529d0fac1032c58454a3959a18b36949f98c5.
Flashed COM4 MAC44:bd:8d:77:8b:cc with verified backup and flash hashes;
NVS preserved. Preflash phone report8035a7ae-6cf4-4669-8bb2-c9a9bb8d2dd1
recording=false. All host failure-injection tests and protected-phone checks passed.

Boot log: agent-relay-ios-shell-builds/watch-E11-83ab5f3-boot.log.
At455ms dedicated touch reset completed; A0=03 and A5=00 read successfully.
At458ms A5=03 write returned ESP_OK; at469ms read NACK. This is result3
(request-unconfirmed), consistent with but not proof of sleep. Do not report
a measured1.5mA saving. PMIC remained healthy (ID4a/100%).
Panel28/10/4F01 transfers succeeded; pin parking returned true at734ms.
Battery100%/4108mV valid. Encrypted/bonded/subscribed BLE link ready1051ms,
phone snapshot1830ms. At32155ms retained E9 parameters accepted:45ms interval,
latency1,2000ms supervision. USB host blocks Light Sleep during this boot inspection.
User unplugged workflow verification and energy comparison remain pending.

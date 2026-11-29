# E6b: ADC valid-bit writes and identity check

E6's whole-byte 0xff readback requirement was inconsistent with documented
reserved bits. This is an implementation defect, not proof of the physical
failure cause: E6 did not log its exact failing register.

Full manufacturer ES7210 datasheet revision21 (January2023), hosted by Waveshare,
provides the missing definitions:
- 3d/3e chip identity 72/10 (page20).
- 47/49 low-power bits5:0; upper bits reserved (pages23-24).
- 48/4a low-power bits4:0; upper bits reserved (page24).
- 40 analog system; 01 clock gate; 06 DLL and pin pull configuration.

E6b requires chip identity and the measured baseline, writes only the documented
low-power fields (47=3f,48=1f,49=3f,4a=1f), retains 4b/4c=ff, then uses the
documented/Espressif stop settings 40=c0,01=7f,06=07. This avoids setting reserved
bits rather than blindly weakening readback. Every write still requires exact
verification. Per-register reads/writes/errors are logged. Failure restores the
saved baseline. No external power, PMIC or reset changes.

The analogue block is already powered down in baseline 40=80, and microphones
are disabled in 4b/4c=ff. Incremental savings may therefore be small. No current
or runtime improvement is claimed from register state alone.

Build: commit 4595c90add4d60a53e632b0b2733c329158a3fba, CI46222016541 passed
protocol and ADC failure-recovery tests plus the full ESP-IDF build. Eight frozen
phone files still match the 52 baseline. Application 557040 bytes SHA256
bfc0464d57d308304dc1a90cee24ef4519beeebbc96be992ac3b89ef67b48229.

Physical deployment: successfully flashed over COM4 with all flash-region hash
checks passed and NVS retained. The watch now runs E6b 4595c90. Captured boot
after an additional MCU reset confirmed chip ID 72/10 and all target values:
47=3f,48=1f,49=3f,4a=1f,4b=ff,4c=ff,40=c0,01=7f,06=07.
Result=1 (already in target state), consistent with application on the first
post-flash boot; that first application itself was not captured. This confirms
retention/idempotency after reset, not a measured power improvement.
PMIC 80=0f,81=00,90=ff,91=01 unchanged; battery valid100%, USB,4112mV.
BLE encrypted/bonded around1.29seconds, phone reply result=0 around1.87seconds.
Serial: D:/ahk脚本/agent-relay-ios-shell-builds/watch-E6b-4595c90-boot.log.

Short recording validation passed. User reported no observed chain problem.
Archived phone report c1fa38a3-4858-4bcd-b618-12b34bbda820, generated
2026-11-29T03:59:20Z, confirms start 03:57:33Z, pause03:57:42Z,
resume03:57:44Z, pause03:57:54Z, PWR-END action3 at03:57:56Z; two segments
persisted as17.2seconds and server acceptance in the same second, message
ec0b82d6-cc0d-4e0c-9b07-7443ed4f16e2. Runtime recording=false afterward;
battery samples continued at03:58:17Z and03:59:17Z. This establishes the observed
short sequence, not long-idle reliability or a measured battery gain.

Discharge comparison may now proceed using the same80-to-70 interval as the
E4 reference. Prediction: likely a small incremental saving, potentially below
minute-sample resolution; the baseline already disabled analog and mic blocks,
and the app never started I2S master clocks. No defensible numerical current
delta can be calculated from full-operation datasheet power figures. Avoid
claiming a precise percentage or using active-to-standby chip power as the whole
watch saving. Do not interpret one coarse percent run as a precise effect size.

Source: https://files.waveshare.com/wiki/common/ES7210_DS.pdf

## Discharge result: no clear runtime benefit

User export watch-battery-4.jsonl SHA256
0aff6d32c404620cac50ca7011870722a46fb4047c683a7834c3760bc216cd5a,
1331 total historical rows, archived outside the repository as
D:/ahk脚本/agent-relay-ios-shell-builds/watch-battery-export-4-20261129.jsonl.
Current experiment DB48D903-BB11-4F7D-A3B4-D792249E7002 begins
2026-11-29T04:09:17Z; uptime implies boot03:52:17Z, consistent with physical
E6b deployment. Latest full export reaches56% at06:26:12Z. Current phone report
d57fe739-6c91-4f6d-827f-db67d34822b5 continues to55% at06:27:12Z.
141 raw session samples /139 unique uptime samples; maximum gap61seconds,
maximum wall-vs-uptime discrepancy2seconds; no charging or reset in this session.

| Window | E4 retest a789fbf | E6b4595c90 |
| --- | --- | --- |
| 95 to90 |15:00|16:00|
| 90 to80 |31:00|33:55|
| 80 to70 (preselected comparison)|31:00|30:00|
| 90 to70 (secondary aggregate)|62:00|63:55|

Primary window E6b is1minute shorter (-3.23% duration), within the scale of
one-minute threshold sampling and uncontrolled run variability. Secondary
aggregate is1:55 longer (+3.09%). Mixed directions do not establish either a
current reduction or a regression. The complete100-to90 E6b window is30minutes;
do not compare it to E4's99-to89 experiment ledger as an equivalent100-to90 run.

Conclusion: standby configuration is physically verified, but no clear runtime
benefit was demonstrated. Do not score this as a proven power improvement,
claim battery damage, or request repeated discharge trials for this small effect.
Machine-readable output is E6b-result-20261129.json. No firmware was flashed or
changed while analyzing this export. Physical watch remains E6b4595c90.

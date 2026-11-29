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

Recording gesture validation pending. User asked to keep USB connected and test
locked-screen start/pause/resume/PWR-END before any discharge trial. Do not claim
recording stability or battery gain until those checks are completed.

Source: https://files.waveshare.com/wiki/common/ES7210_DS.pdf

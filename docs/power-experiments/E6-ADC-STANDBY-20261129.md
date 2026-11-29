# E6: ES7210 software standby candidate

Base: E4 with one-time diagnostics. This is the only new power optimization:
apply Espressif's ES7210 stop register sequence on the onboard unused microphone
ADC. No supply rail is cut. No phone, button protocol, BLE connection settings,
CPU frequency, sleep policy or haptic timing changes.

Evidence: physical diagnostic 190c562, CI 46220320967, was flashed and read back.
QMI8658 at 6b: identity05 revision7c CTRL1=20 CTRL2=00 CTRL3=00 CTRL7=00
CTRL8=00. Motion sensors are already disabled. QMI all-off-clock optimization
would be small (datasheet default ~50 uA vs power-down ~20 uA), and bundled
driver and datasheet disagree on its disable bit, so no IMU writes are attempted.
The amplifier CTRL has a 10k pull-down in the board schematic, so floating host
GPIO does not establish that it is active. No amplifier change is included.

ES7210 measured configuration does not equal the full stop sequence in Espressif
esp-adf commit 118ba17dd1756c9f34bc8f38a6794142afb61266, file
components/esp_codec_dev/device/es7210/es7210.c, es7210_stop(). E6 follows that
sequence without initializing/resetting the ADC or changing its supplies:
47..4c=ff,40=c0,01=7f,06=07 (unchanged bytes are not rewritten).
Require the complete previously measured configuration and bias fingerprint;
unknown or unreadable state means no writes. This fingerprint is not a unique
chip ID; mapping is supported by the board schematic and multiple register reads.
After each write require exact readback. On failure attempt reverse restoration
of every attempted changed register, including an ambiguously failed write.
Report restoration failure explicitly. Every I2C transaction has a 20 ms timeout.

The stop configuration can survive MCU reset because the external chip remains
powered. Flashing E4 alone is therefore not a verified rollback. To revert a
successful E6, restore the saved baseline registers and read back, or use a true
board power cycle followed by E4 and a confirming audit. Do not silently compare
an E4 binary against retained E6 peripheral settings.

Outcome: WITHDRAWN, no battery trial requested. Commit c04cbc9 passed CI
46220830114 (including every staged read/write failure rollback test and full
ESP-IDF build), and was flashed physically. Application SHA256
1c1faa11bbcb1f4fbe5e7b960a0b4ac5e21b54fa7f62f90ece74002db48346d1.
At boot it returned ADC_STANDBY_ROLLED_BACK (3). Readback of every audited ADC
register matched the measured baseline afterward, and PMIC rails were unchanged.
The exact failing register/value was not logged, so do not claim a particular
chip limitation, reserved-bit behavior, or cause. The host tests establish logic
behavior, not hardware acceptance of the stop sequence.

Physically restored read-only diagnostic 190c562; its audit reconfirmed ADC
baseline registers, valid battery 100% / 4106 mV, and encrypted/bonded BLE link.
Phone replies result=0 were received after reconnect. Source production binding
to standby is removed; the pure helper and tests remain for historical review.
No phone recording code changed. No recording gesture test or discharge test
on E6 was performed. No new runtime gain was achieved.

Logs:
- D:/ahk脚本/agent-relay-ios-shell-builds/watch-E6-c04cbc9-boot.log
- D:/ahk脚本/agent-relay-ios-shell-builds/watch-E6-reverted-190c562.log

Sources:
- https://raw.githubusercontent.com/espressif/esp-adf/118ba17dd1756c9f34bc8f38a6794142afb61266/components/esp_codec_dev/device/es7210/es7210.c
- https://files.waveshare.com/wiki/common/QMI8658C_datasheet_rev_0.9.pdf
- https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.06

IMU audit serial log: D:/ahk脚本/agent-relay-ios-shell-builds/watch-imu-audit-190c562.log

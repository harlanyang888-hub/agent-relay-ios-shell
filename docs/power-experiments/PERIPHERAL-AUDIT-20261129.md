# E4 peripheral read-only diagnostic

This is a diagnostic candidate, not a measured power improvement. Base runtime:
E4 a789fbf (80 MHz, BLE modem sleep, no automatic light sleep). iOS 52 control
files, button protocol, recording state machine and haptic timing are unchanged.

At startup the existing battery task reads PMIC identity and rail enable bytes,
ES8311 identity and selected configuration bytes, then raw ES7210-address
configuration bytes. It checks PMIC rail bytes again afterward. Each read has a
20 ms timeout; the first failed read stops that device snapshot. There are no
register-value writes, resets, rail changes, codec initialization or bus scans.
The address-40 device identity remains unverified. Diagnostics run once, before
normal battery sampling, and may delay the first battery sample.

Purpose: distinguish a powered rail from an actively powered codec before
choosing another controlled optimization. ES8311 reset defaults already disable
several analog blocks; register 0x0d has mixed bit polarity, so blindly writing
an all-ones shutdown value is unsafe. No ES7210 shutdown sequence is authorized
by these raw readings alone. The prior E3 I2C failure cause remains unproven.

Wi-Fi is not initialized by the current firmware. Calling a stop API is therefore
not an established saving. Do not disable shared radio infrastructure used by BLE.
Main 3.3 V and motor supply must remain available. Any later power change needs
its own candidate, recording-chain validation and comparable discharge interval.

Primary references:
- https://files.waveshare.com/wiki/common/ES8311.DS.pdf
- https://files.waveshare.com/wiki/common/ES7210-datasheet.pdf
- https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.06

Validation: firmware commit b1c863429a910537d70af90798fd713b8aaed1be;
GitHub Actions run 46218339286 passed protocol failure recovery, battery access
checks and the full ESP-IDF build, including E4 power configuration assertions.
The eight frozen iOS control files also match the 52 baseline.
Application size 555168 bytes; SHA256
5530be93afaa62a0f88f7bb7d515957a03eb646bc470e6809d0158a4a90b4d68.
Local artifact: `D:/ahk脚本/agent-relay-ios-shell-builds/esp32-watch-b1c8634`.

Deployment: flashed via COM4 after the phone report showed recording=false.
All three written regions passed hash verification; NVS was retained. A serial
reset captured the startup audit in
`D:/ahk脚本/agent-relay-ios-shell-builds/watch-power-audit-b1c8634.log`.
Physical watch now runs the E4-based diagnostic b1c8634, not the unchanged E4 image.

Observed readback:
- PMIC before and after identical: 80=0f,81=00,90=ff,91=01.
- ES8311 identity matched 8311; 00=1f,01=00,0d=fc,0e=6a,12=02,13=40.
  Clock-enable register is zero and analog power settings match reset defaults.
  This does not establish zero current, but contradicts treating it as an active
  recording codec drawing its operating current.
- Address 40 (identity still unverified): 01=20,06=00,08=10,40=80,
  41=71,42=71,47..4a=00,4b=ff,4c=ff. Retain raw values; do not infer a safe
  shutdown sequence or a measured current saving.
- Normal battery sample valid, USB charging, 61%, 4054 mV.
- Encrypted/bonded/subscribed link restored around 1.06 seconds after boot;
  phone reply result=0 followed. This is connection evidence, not a complete
  physical recording-chain validation.

No rail or codec configuration was changed. User subsequently reported the
recording sequence worked. Archived phone report
34abe553-ad93-4c7d-b29b-568a7403dd22 (generated 2026-11-29T03:15:19Z) confirms
resume at 03:13:52Z, capture growth, PWR END action=3 at 03:14:01Z,
two persisted segments totaling 14.8 seconds, server acceptance at 03:14:02Z
(message eea55dbb-847b-44c1-9c64-e1221ceb5469), and conversations=0.
This validates the observed short sequence, not long-idle reliability.
Do not count this as a new battery test or claim a runtime improvement. Further
optimization must use the observed states rather than assuming all powered
peripherals are active.

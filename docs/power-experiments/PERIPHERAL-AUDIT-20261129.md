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

Deployment: pending USB connection and successful firmware build. Physical watch
remains E4 until a confirmed flash is recorded. Do not count this as a new battery
test or claim a runtime improvement.

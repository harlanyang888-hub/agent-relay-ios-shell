# Next power experiment after peripheral audit

The b1c8634 diagnostic completed its purpose and passed the user's short recording
sequence. It has no additional saving and needs no separate discharge trial.

Next investigate the QMI8658 motion sensor and display/touch standby states,
starting with verified identity and read-only configuration. A sensor already
disabled at reset should be skipped, not advertised as a saving. For an active
unused sensor, prefer its documented software standby to cutting the shared
3.3 V rail. Never disable the main rail, motor rail or shared BLE radio.

One effective change per candidate: first confirm a measurable active load or
documented enabled state, implement only that device's documented standby,
read back success, then run start/pause/resume/PWR-END/server-acceptance and
background reconnection checks. Failed configuration must not block buttons,
BLE or telemetry. Only after passing those checks run a discharge comparison.

Use the same 80-to-70 percent interval (not a full-charge starting point) and
archive full minute samples, firmware hash, USB state, uptime and recording
activity. Percent remains a coarse proxy, so do not infer precision or battery
wear from one run. Do not promise a doubling without current measurements.

Wi-Fi has no init/start in the watch app, so no standalone Wi-Fi-stop experiment
is warranted. ES8311 already has clock and multiple analog blocks disabled;
audio power-cut is deferred because E3 disturbed I2C and its cause is unresolved.
Automatic light sleep remains a separate later candidate because it directly
affects the CPU/radio scheduling used by the recording trigger.

Update: motion sensor audit 190c562 confirmed CTRL7=00 and CTRL8=00, so do not
request a motion-sensor discharge trial. The ES7210 standby candidate c04cbc9
was implemented and physically tried, failed readback, automatically rolled back,
and was withdrawn; see E6-ADC-STANDBY-20261129.md. Physical watch now runs the
restored read-only 190c562 image, with ADC baseline state verified.

Later update: E6b corrects reserved-bit writes and requires manufacturer chip ID.
It has been flashed as4595c90 and target standby registers verified across reset;
PMIC and battery telemetry remain healthy. Physical watch now runs E6b.
User recording validation is pending; discharge testing must wait for that.
Display/touch evaluation remains unfinished. No additional runtime saving has
yet been measured. See E6b-ADC-VALID-BITS-20261129.md for full evidence.

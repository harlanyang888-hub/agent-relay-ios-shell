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

Physical candidate and recording validation pending. Until a confirmed flash,
the watch remains read-only diagnostic 190c562.

Source: https://files.waveshare.com/wiki/common/ES7210_DS.pdf

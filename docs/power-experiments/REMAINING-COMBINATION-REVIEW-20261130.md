# Remaining combination review (no new deployment)

User wants higher-value items grouped to avoid repeated long discharge tests;
further BLE latency tuning remains parked. Physical firmware remains E10b50de6f.
This review changes no firmware/parameters and requests no new discharge trial.

## Check actual generated config before proposing switches

Inspected esp32-watch-b50de6f/sdkconfig,not just sdkconfig.defaults:
- PM_POWER_DOWN_CPU_IN_LIGHT_SLEEP=y (already enabled).
- ESP_SLEEP_FLASH_LEAKAGE_WORKAROUND=y (already enabled).
- SPIRAM disabled (no active application PSRAM workload to remove).
- Both NimBLE host/controller pinned core0; FreeRTOS remains dual core.
- Main crystal retained for connected BLE; no validated available external32k
  Bluetooth clock on this board. RTC's own crystal is not automatically an ESP
  Bluetooth sleep clock. Do not substitute inaccurateRC136k for connected BLE.
- PMIC81=00 already selects automaticPWM/PFM,not forcedPWM.
Wi-Fi not started; IMU acquisition disabled; amp has board pulldown; idle rails
and ES7210 standby already addressed. These are not new savings to count again.

## Group worth evaluating

1. Resolve touch identity/low-power state: E10 safely skipped its failedA0read.
   Investigate a bounded dedicated reset/probe before panel deep standby using
   verified GPIO9 and board sequencing; never an indefinite reset-low hold or
   repeated minute polling. Unknown baseline/mode remains unknown,not active.
   FT3168 datasheetactive1.5mA,monitor30uA,sleep10uA are chip figures at specified
   conditions. At hypothetical20mA average board current,removing1.49mA gives
   about8%runtime increase; if alreadymonitor,the remaining20uA gives~0.1%.
   Do not present the first case as an established board saving.
2. Examine ES8311/ES7210 remaining analog/interface states and input biasing.
   Existing clock/analog shutdowns mean residual may be small. Verify legal
   software standby and pin levels before revisiting ALDO1. E3's bus failure
   unresolved; no blind rail cut belongs in the safe combination. At hypothetical
   20mA board draw,an identified1–3mA removable residual would imply5–18%runtime
   gain; no such residual is yet measured/confirmed on this board.
3. Evaluate single-core FreeRTOS as a conditional CPU candidate. Host/controller
   alreadycore0,so no need to move Bluetooth tasks merely to build it. Existing
   per-core idle/light-sleep powerdown makes gains uncertain; could be negligible
   or negative if core0busy time grows. Use0–5%as a conservative planning budget,
   not a manufacturer claim; task priorities/latency and wake cross-core behavior
   need automated/runtime review. Not a presumed large saving.
4. Fold diagnostic/profiling removal and unnecessary idle polling into the same
   candidate if larger items qualify,not separate discharge rounds. Their overlap
   and small expected effect must not be added as independent large gains.
5. Keep E10panelDSTBON request as part of group; transfer success is not current
   proof. Chip/interface state can persist across ESPreset/reflash; genuine
   peripheral powercycle/reset required for any later controlled rollback.

Planning: modest combined gain is more defensible than another50%promise.
Rough5–15%target is conditional on useful residual/scheduling savings being found;
15–30%would require a meaningful previously-active peripheral load. Zero/small
gain remains possible if remaining chips already idle. Do not claim a guaranteed
sum from these estimates or describe them as empirical current breakdowns.

## Exclude from an experience-preserving firmware bundle

- Forced flash/PSRAM rail powerdown: IDF5.5.1 warns about asynchronous wake-up
  during flash power transitions; GPIO wake is essential here,leakage workaround
  alreadyenabled. Latest SDK DPD options must not be assumed present in5.5.1.
- Shared3.3Vundervolting/cutting,or reapplying ALDO1cut without root cause.
- Blind main40MHzclock shutdown; external clock support requires real board wiring.
- Deep sleep/disconnect-on-idle,or reducedTXpower trading away range.
- More BLE latency; user parked this direction for now.

Prefer one source/automatic-test review,one combined workflow check,and one
matched midbattery10%window or naturally accumulated normal-use record. Do not
require another full100→20cycle peritem. Without current measurement,percent
data remains coarse; no need to repeat a long trial for a clearly negligible item.

References:
- https://docs.espressif.com/projects/esp-idf/en/v5.5.1/esp32s3/api-reference/system/sleep_modes.html
- https://raw.githubusercontent.com/espressif/esp-idf/v5.5.1/components/freertos/Kconfig
- https://files.waveshare.com/wiki/common/FT3168.pdf
- https://xonstorage.z8.web.core.windows.net/pdf/xpowers_axp2101_apr22_xonlink.pdf

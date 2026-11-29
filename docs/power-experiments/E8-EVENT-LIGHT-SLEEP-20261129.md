# E8: combined event-driven automatic light sleep candidate

User explicitly cancels E7's separate discharge trial and authorizes a more
aggressive combined candidate with one final experience/discharge trial. E8
retains E7 DFS, unused-output shutdown, ES7210 standby and panel sleep requests.
Phone52 control files and watch_protocol.c remain unchanged. No claim of zero
latency change, long-idle reliability or measured runtime saving before testing.

## Corrected clock compatibility assessment

The previous statement that the current main crystal excludes Bluetooth light
sleep was too broad. IDF5.5.1 supports BT_CTRL_MAIN_XTAL_PU_DURING_LIGHT_SLEEP
with tickless idle. Controller bt.c keeps the crystal powered and does not hold
the incompatible-light-sleep lock when selected. Keep the accurate main XTAL,
not the internal136kHz RC or a nonexistent external32kHz crystal. This consumes
more than a suitable low-speed external crystal but permits core light sleep.

Enable FREERTOS_USE_TICKLESS_IDLE and the above crystal option; use explicit
esp_pm_configure(max80,min40,light_sleep_enable=true) only when GPIO wake setup
succeeds. USJ_NO_AUTO_LS_ON_CONNECTION keeps USB serial debug connected by
preventing automatic sleep while the USB host is connected. Consequently USB
bench logs can verify policy, reconnect and wake logic, but cannot alone prove
battery-mode sleep residency or battery savings. No manual esp_light_sleep_start
or deep sleep is used, so the SDK/BT controller coordinates radio wake scheduling.

## Wake/scheduling changes

- Preserve debounce35ms, long press1200ms, all protocol timeouts/retries, BLE
  parameters, radio power, queue semantics, haptic duration and gesture logic.
- When both buttons are fully released and no protocol/deferred/sync work is
  pending, application blocks on task notification up to1000ms instead of waking
  every10ms. GPIO and BLE events notify immediately;1000ms is a fallback timeout,
  not an intentional button/BLE response delay.
- While button/debounce/request work exists, retain10ms scheduling. Queue writes
  for GAP and phone-state callbacks signal the application only after success.
- GPIO0 active-low and GPIO10 active-high use level interrupt and GPIO sleep wake.
  ISR disables its held-level interrupt to prevent storms, then notifies the task.
  Re-arm the opposite level from the sample already consumed by gesture(), not a
  new GPIO read. This closes the sample-to-rearm race; press/release at any rearm
  point assert the level rather than disappearing as an already-passed edge.
- Preserve GPIO sleep configuration for button pulls, motor18, I2C14/15, panel
  reset8 and CS12; no peripheral-domain power-down. Haptic output must remain
  driven through sleeps during existing delays.
- Initialization failure keeps normal10ms polling and disables automatic sleep;
  runtime rearm failure disables interrupts/wake sources and automatic sleep,
  then retains10ms polling. Unexpected error must not leave a1second poll-only
  path. Counters/readiness/last wake cause are logged with existing battery sample,
  without creating another diagnostic timer. Counters are not sleep-duty metrics.

## Boundaries

Retain continuous BLE identity/connection and system-managed recording trigger.
No deep sleep, BLE connection/advertising interval change, TX power reduction,
ALDO1 audio cut or ALDO2 display-enable cut. These are not judged compatible with
the requested response/range constraints without more engineering. QMI already
has sensors off; unsupported low-power bit changes and FT3168 sleep writes are
not added merely to increase the count of enabled options.

The existing pulse() blocks the application task during haptics as before. E8
does not redesign that behavior. Runtime clocks and retained GPIO levels require
physical final validation, including first press after idle and pending END.

## Validation/deployment

Pending: compile production wake bridge against GPIO/RTOS mocks, inject presses
at every rearm stage, held-level storm protection, both press/release polarities,
messages before/during wait and failure fallback. Original protocol, battery
access, ADC/rail rollback tests and all wait policy states must pass. Full IDF
build asserts tickless/BT crystal/USB lock configs before flash. Preserve NVS.
Device remains E7 until a confirmed flash is recorded. Test only final combined
candidate after automatic checks; E7 no longer needs a separate discharge trial.

Sources (pinned implementation inspected locally):
- https://raw.githubusercontent.com/espressif/esp-idf/v5.5.1/components/bt/controller/esp32c3/Kconfig.in
- https://raw.githubusercontent.com/espressif/esp-idf/v5.5.1/components/bt/controller/esp32c3/bt.c
- https://raw.githubusercontent.com/espressif/esp-idf/v5.5.1/examples/bluetooth/nimble/power_save/main/main.c
- https://docs.espressif.com/projects/esp-idf/en/v5.5.1/esp32s3/api-reference/kconfig-reference.html#config-usj-no-auto-ls-on-connection

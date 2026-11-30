# E10: screen/touch audit and identity-guarded touch hibernate request

User parks further BLE tuning. Keep E9 request30–45ms,latency1,supervision2s,
all protocol,GPIO/haptic timings,power rails,3ms/1000Hz and profiling unchanged.
No new full-discharge trial before checking what actually happened.

Hardware: CO5300 AMOLED already receives display-off28 and sleep-in10 at startup;
no display refresh task exists. SPI transferESP_OK does not attest sleep/current.
Schematic shows panelVCI/VDDIO shareVCC3V3 with essential loads. ALDO2 feeds
DSI_PWR_EN throughR10,not an independently isolated full-panel supply. Do not
cut main3.3V or equateALDO2off with whole-panel poweroff. Retain existing panel
sequence as prerequisite; repeating display-off alone is not a new saving.

CO5300 section7.5.37 documents DSTBON(4Fh),parameterDSTB=1,explicitly available
in Sleep In. The final candidate sends4F/01 only after both existing28/10 transfers succeed.
This requests a deeper panel standby rather than merely repeating display-off.
No full initialization,sleep-out,display-on,reset pulse or supply cut; leave
panelRESX high/CS inactive. Datasheet exit requiresRESX low>3ms; current firmware
does not use the screen,so no wake path is introduced. A future display feature
must explicitly reset/reinitialize. Transfer success is not current/state proof.
Peripheral state can survive an ESP-only reset/reflash. A later E10→E9 controlled
comparison requires a genuine peripheral power cycle or documented separate
panel/touch reset; simply flashing E9 does not prove the external chips left
deep standby/hibernate. Do not confuse source rollback with physical state rollback.

FT3168 atI2C38 sharesSDA15/SCL14; dedicatedTP_RESET=GPIO9,INT=GPIO38.
Vendor Arduino_FT3x68 definesA0deviceID03 forFT3168,A5power modes0/1/2/3,
hibernate3. Datasheet lists typical active1.5mA,monitor30uA,sleep10uA at2.8V/
25C; these are chip figures,not our board's measured current. If already in
monitor,the remaining saving can be tiny. Datasheet warns I2C can stop responding
in monitor/sleep after another slave access. NACK is neither sleep proof nor
automatic reason to repeatedly reset/wake a sleeping touch controller.

Implementation: once in existing startup battery task,checkPMICID/batterydata,
readtouchID/mode without resetting. Only verifiedID03 andmode0..2 getA5=3.
Wait10ms,read mode once,checkPMIC again. Mode3 readback means control latched,
not measured energy saving. NACK after request is explicitly unconfirmed;
readable unchanged mode is not latched. Unknown/absent/already-mode3 skipped.
If readable mode changed unexpectedly,restore original. IfPMIC health fails,
one short3ms GPIO9reset/70mssettle plus original touch-mode restore is allowed;
no bus/power-chip/radio reset,railcut,new timer,unbounded retry or NVS change.
Failure recovery is logged;normal battery/recording tasks remain independent.

Host tests cover identity space,initial health/read failures,already asleep,
post-sleepNACK,write error,ignored command,changed mode restore,and bounded
shared-bus recovery failures. Physical outcome and any gain not established yet.

Primary sources inspected:
- https://files.waveshare.com/wiki/common/FT3168.pdf sections2.2/2.3/3.2/3.4
- https://files.waveshare.com/wiki/common/CO5300_Datasheet_V0.00.pdf section7.5.37
- https://files.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.06/ESP32-S3-Touch-AMOLED-2.06.pdf
- https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.06/blob/main/examples/arduino/libraries/Arduino_DriveBus/src/touch_chip/Arduino_FT3x68.h
- https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.06/blob/main/examples/arduino/libraries/Arduino_DriveBus/src/touch_chip/Arduino_FT3x68.cpp
Vendor sources archived outside repo underpower-sources/vendor-touch-20261130.

## Physical deployment and observed outcome

Final buildCI46352072897 succeeded atb50de6f6645e835f4f2a2a4a8c5a06595e8e80a3,
including touch fault/recovery tests,existing protocol/BLE/wake/rail/ADC tests,
fullIDF5.5.1 build and all E9 configuration assertions. Ubuntu host checks also
passed; eight phone core recording/connection files still match52 baseline.
App611296bytes,SHA2565176167e73e086b0239d10340f1e7cc4930bd70ef5e8be216f724b8d490c0bf7.
Artifact D:/ahk脚本/agent-relay-ios-shell-builds/esp32-watch-b50de6f.
Preflash phone report15a85cdb-23ae-4f95-bf18-6dd58873728f received04:18:09Z,
recording=false,capturedSeconds0. COM4 flash verified factory backup and all
written hashes,NVS retained. Physical watch nowE10; E9 binary remains comparator.

Boot capturewatch-E10-b50de6f-boot.log: existing28/10 and new4F/01 SPI transfers
ESP_OK; do not infer panel state/current solely from this. Touch A0 read failed
withESP_ERR_INVALID_STATE/NACK; its returned byte42 is invalid,not an identity.
Policy returnedSKIPPED with no touch register write or touch reset. PMIC health
passedID4a/percent66; normal sample66%USBcharging4207mV continued. No audio/main/
motor rails changed; PMIC80=01/90=07/91=00 and ADC standby retained.

NACK is compatible with the documented monitor/sleep multi-slave behavior but
does not prove touch is asleep,absent,or powered off by panel deep standby.
It may also reflect an unwoken/reset controller. Touch probe occurs after panel
deep-standby request; this order does not isolate either cause. Do not label
touch hibernate successful or assign it runtime gain. No blindGPIO9reset or
shared-rail cut was attempted to force a response.

BLE encrypted/bonded/subscribed restored around0.976s; phone snapshot1.814s.
Existing E9 parameter request31.817s accepted at32.155s,status0,actual45ms/
latency1/supervision2000ms.3ms/1000Hz,80/40DFS and sleep profiling retained.
No startup panic observed. Requested one unplugged locked-phone record/pause/
resume/PWR-long-send check; user validation pending. No discharge request or
runtime gain claimed. Further touch work requires an informative bounded
diagnostic/recovery design rather than treating the NACK as proof of savings.

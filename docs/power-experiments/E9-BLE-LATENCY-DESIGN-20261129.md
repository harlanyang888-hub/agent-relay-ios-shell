# E9: next-tier BLE power candidate (design, not deployed)

User defers low-risk/low-yield cleanup and prioritizes next-tier runtime.
Do not spend another separate discharge trial on E8.2 profiling removal.
Current physical firmware remains E8.2 3b49975 until an explicit deployment
record says otherwise. Validated reference remains watch-e8.1-validated10874b1.
For E9 comparison, use E8.1 settings (including diagnostic configuration) so
profiling removal is not silently mixed into attribution.

## Selected first candidate

Evaluate modest peripheral latency rather than a large fixed connection interval
or frequent interactive/idle parameter switching. Current observed link:
30ms interval,latency0,supervision720ms. Proposed request: interval30–45ms
(24–36 units1.25ms),peripheral latency1,supervision2000ms(200 units10ms).
Effective permitted idle attendance period is60–90ms,not a guarantee of the
controller actually skipping every other event. Central/iPhone chooses parameters.
Outgoing queued data can be serviced at base connection opportunities; do not
claim guaranteed unchanged GPIO-to-phone latency without controller evidence.

Use the conservative Apple published relationships:
min>=15ms,min+15ms<=max,intervalmax*(latency+1)<=2000ms,
intervalmax*(latency+1)*3<supervision,latency<=30,supervision2000–6000ms.
Proposed45*2=90ms and90*3=270ms<2000ms satisfy these bounds.
The baseline720ms supervision is central-selected; an accessory request with
720ms may be rejected under Apple's published accessory guidance. Therefore
2second supervision is a material tradeoff: abrupt loss detection can be slower
than the observed720ms by about1.28seconds. It is not the normal ACK delay.

## Behavior constraints for implementation

- Keep advertising,identity,bonds,GATT protocol,retry1second,operation timeout8s,
  initial synchronization,GPIO wake,3ms gate and1000Hz unchanged.
- Request at most once per connection,after30seconds and while secure,subscribed,
  synchronized,not recording/starting/finalizing,no pending/deferred gesture,
  and no button press/debounce work. Do not wait for parameter negotiation before
  forwarding a user gesture. Delay optional request until idle,not user input.
- Read existing descriptor first; if already in the target envelope,do not
  negotiate again. A reconnect creates a new policy generation; stale disconnect
  events must not reset the active connection policy.
- Nonzero API return or central rejection leaves the working link in place;
  no forced disconnect,bond deletion,rapid retry or repeated parameter cycling.
- Log request/result and actual interval/latency/supervision; a successful API
  return means procedure initiated,not parameters accepted or energy saved.
- Do not force a low-latency profile on every press: parameter negotiation itself
  is asynchronous and could add complexity/traffic. First candidate's radio
  attendance bound is only60–90ms; interactive ACK safety is still verified.

## Expected value and limits

If radio/event-related energy is30–60% of average board consumption and useful
idle event attendance halves,idealized total power drops15–30%,giving18–43%
runtime increase. This is an explicit conditional model,not a measured board
energy breakdown or a guaranteed20–40%gain. Planning target: current~10hour
order to~12–14hours if this mechanism is effective and iPhone accepts it.
No additional separate gain is assigned to interval and latency; they overlap.

First validation is negotiation acceptance and bounded interactive behavior,
then one combined90→70 comparison. Include locked-phone first gesture,ACK/haptic,
pause/resume/PWR-send and out-of-range reconnection. No per-small-item battery
trials. If the2second loss-detection tradeoff violates user experience,do not
claim this scheme satisfies unchanged speed; reconsider before deployment.

References inspected:
- https://developer.apple.com/library/archive/qa/qa1931/index.html
- https://mynewt.apache.org/master/network/ble_hs/ble_gap.html

## Implementation prepared

watch_ble_power.h contains a pure per-connection one-shot policy and compile-time
parameter-bound checks. Main loop invokes it after gesture forwarding/retries,
only with existing wait policy idle,known idle/paused capture,no pairing conflict,
secure/subscribed link and confirmed state. Requires30second connection settling
and10seconds continuously eligible idle; busy cycles postpone only negotiation.
Current descriptor matching target avoids negotiation. Failure/central rejection
does not terminate the connection or schedule an application retry. Actual GAP
update logs include completion status and descriptor parameters,not just API rc.

Restore PM_PROFILING=y to E8.1 comparison settings; keep all other E8.1 power
settings,protocol and application wait policy. E8.2 small-yield cleanup is deferred.
New host test covers all secure/subscribed/idle combinations,deadline boundaries,
busy interruption,one-shot outcomes,stale disconnect,handle reuse,large uptime
and descriptor envelope. Full build/physical deployment still pending here.

## Physical E9 deployment and parameter acceptance

CI46279629061 passed all tests,full IDF5.5.1 build and configuration assertions
at13196b7e80a5aae1e82ca005ca92a8890d7fbbe7. Independent Ubuntu host checks
passed including new BLE power policy; phone8core files still match52 baseline.
App609904bytes,SHA2561effef2cfef5df2c22997c41b081de5972c975390d876421fd9a86bc07a36ade.
Artifact D:/ahk脚本/agent-relay-ios-shell-builds/esp32-watch-13196b7.
Preflash phone report0f9358fe-c041-44a2-be0b-59856dac5a35 received15:41:33Z
showed recording=false,capturedSeconds0,USB attached. Factory backup verified;
COM4 flash passed all hashes,NVS retained. Physical watch now runs E9,not E8.2.

Boot/negotiation logwatch-E9-13196b7-negotiation.log confirms80/40DFS,1000Hz,
3ms sleep gate,PM_PROFILING restored,GPIO wake ready,unchangedPMIC80=01/90=07/
91=00,ADC standby,panel command transfersESP_OK,valid100%USB4105mV. BLE initial
30ms/latency0/720ms at0.868s,encrypted/bonded1.315s,phone snapshot1.856s.
Optional request initiated31.858s,APIrc0. At32.155s GAPcompletionstatus0 and
actual descriptor interval36*1.25ms=45ms,latency1,supervision200*10ms=2000ms.
Thus iPhone accepted this candidate on this connection. No forced disconnect,
pairing reset or repeated application request observed in the50second capture.

The permitted idle attendance interval is now90ms versus baseline30ms,which
provides opportunity to skip connection events; the controller is not guaranteed
to skip every allowed event. This is not a measured current/runtime improvement.
USB held sleep lock during boot capture,so it cannot establish battery sleep duty.

Requested locked-phone battery-powered2minute idle followed by start/pause/resume/
PWR-long-send,haptic and latency observation,then USB reconnect. User validation
pending. No discharge request yet; next energy comparison only after workflow
check. Continue to preserve E8.1 tag/artifact as rollback and comparator.

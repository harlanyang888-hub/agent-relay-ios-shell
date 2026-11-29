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

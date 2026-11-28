import Foundation

func packet(_ flags: UInt8, _ percent: UInt8, _ mv: UInt16 = 0) -> Data {
    Data([1, flags, percent, 0, UInt8(mv & 255), UInt8(mv >> 8), 0, 0, 0, 0, 0, 0])
}
let id = UUID(), other = UUID()
let store = WatchBatteryStore.shared
assert(WatchBatterySample(packet: Data()) == nil)
assert(WatchBatterySample(packet: packet(0, 0)) == nil)
store.attach(id)
store.receive(packet(3 | 16, 73, 3950), from: id, error: nil)
assert(store.sample?.percent == 73 && store.sample?.millivolts == 3950)
store.receive(packet(3, 255), from: id, error: nil)
assert(store.sample?.percent == nil && store.sample?.millivolts == nil)
store.receive(packet(1 | 4, 100), from: id, error: nil)
assert(store.sample?.present == false && store.sample?.percent == nil)
store.receive(packet(3 | 4 | 8, 0), from: id, error: nil)
assert(store.sample?.percent == 0 && store.sample?.charging == true)
store.disconnected(id)
store.receive(packet(3, 99), from: id, error: nil)
assert(store.sample?.percent == 0 && !store.connected)
store.attach(other)
assert(store.sample == nil)
store.receive(packet(3, 99), from: id, error: nil)
assert(store.sample == nil)
store.receive(packet(3, 55), from: other, error: nil)
store.receive(nil, from: other, error: NSError(domain: "test", code: 1))
assert(store.sample == nil && store.title == "电量未知")
print("Battery unknown, charging, reconnect, stale-device and decode checks passed")
store.attach(id)
let token = store.beginRefresh(id)!
assert(store.isRefreshing && store.beginRefresh(id) == nil)
store.receive(packet(3, 60), from: id, error: nil)
assert(store.isRefreshing) // A cached read / periodic report cannot confirm a new sample.
var reply = packet(3, 61)
reply[10] = UInt8(token & 255); reply[11] = UInt8(token >> 8)
store.receive(reply, from: other, error: nil)
assert(store.isRefreshing)
store.receive(reply, from: id, error: nil)
assert(!store.isRefreshing && store.sample?.percent == 61 && store.refreshError == nil)
let next = store.beginRefresh(id)!
assert(next != token)
store.receive(reply, from: id, error: nil)
assert(store.isRefreshing) // A late reply to the prior refresh is not success.
store.disconnected(id)
assert(!store.isRefreshing && store.beginRefresh(id) == nil)
print("Manual battery refresh requires a fresh matching token; old/device-mismatched replies ignored")

// Real measurement controller, isolated persistence and a deterministic clock.
let root = FileManager.default.temporaryDirectory.appendingPathComponent("battery-experiments-" + UUID().uuidString)
defer { try? FileManager.default.removeItem(at: root) }
let ledger = root.appendingPathComponent("runs.json")
let origin = Date(timeIntervalSince1970: 1_700_000_000)
func reading(_ percent: UInt8, _ seconds: Int, flags: UInt8 = 3, uptime: UInt32? = nil) -> WatchBatterySample {
    var data = packet(flags, percent, 4000)
    let time = uptime ?? UInt32(100 + seconds)
    for i in 0..<4 { data[6 + i] = UInt8(truncatingIfNeeded: time >> (8 * i)) }
    return WatchBatterySample(packet: data, now: origin.addingTimeInterval(Double(seconds)))!
}
var experiment = WatchBatteryExperiment(fileURL: ledger)
assert(experiment.start(label: "B0", firmware: "baseline", device: id, afterUptime: 100, at: origin))
assert(!experiment.start(label: "double start", firmware: "baseline", device: id, at: origin))
experiment.receive(reading(100, 0, flags: 7), device: id)
assert(experiment.current?.status == "armed")
experiment.receive(reading(100, 10, uptime: 100), device: id)
assert(experiment.current?.status == "armed") // Cached read cannot start the run.
experiment.receive(reading(100, 60), device: id)
experiment.receive(reading(100, 70, uptime: 160), device: id)
assert(experiment.current?.samples == 1 && experiment.current?.startedAt == origin.addingTimeInterval(60))
experiment = WatchBatteryExperiment(fileURL: ledger) // Phone process restart preserves progress.
for i in 1...10 { experiment.receive(reading(UInt8(100 - i), 60 + i * 60), device: id) }
let baseline = experiment.current!
assert(baseline.qualified && baseline.samples == 11 && baseline.duration == 600)
assert(baseline.startPercent == 100 && baseline.endPercent == 90 && baseline.maxGap == 60)
experiment.receive(reading(89, 720), device: id)
assert(experiment.current?.endPercent == 90) // Stop exactly once, no automatic second run.
assert(experiment.comparison(for: baseline) == nil)
assert(experiment.start(label: "E1", firmware: "candidate", device: id, at: origin.addingTimeInterval(2000)))
experiment.receive(reading(100, 2000), device: id)
for i in 1...10 { experiment.receive(reading(UInt8(100 - i), 2000 + i * 120), device: id) }
let candidate = experiment.current!
let comparison = experiment.comparison(for: candidate)!
assert(candidate.qualified && comparison.baseline.id == baseline.id && comparison.gain == 100 && comparison.extraSeconds == 600)
experiment = WatchBatteryExperiment(fileURL: ledger)
assert(experiment.current?.id == candidate.id && experiment.comparison(for: experiment.current!)?.gain == 100)

func fresh(_ name: String) -> WatchBatteryExperiment {
    let value = WatchBatteryExperiment(fileURL: root.appendingPathComponent(name + ".json"))
    assert(value.start(label: name, firmware: "test", device: id, at: origin))
    return value
}
let charging = fresh("charging")
charging.receive(reading(100, 0), device: id)
charging.receive(reading(99, 60, flags: 7), device: id)
assert(charging.current?.status == "interrupted" && charging.current?.qualified == false)
let gap = fresh("gap")
gap.receive(reading(100, 0), device: id)
gap.disconnected(id)
gap.receive(reading(90, 600), device: id)
assert(gap.current?.status == "completed" && gap.current?.qualified == false && gap.current?.disconnects == 1)
assert(gap.current?.maxGap == 600) // Never pretend missing reports were minute samples.
let reboot = fresh("reboot")
reboot.receive(reading(100, 0), device: id)
reboot.receive(reading(99, 60, uptime: 1), device: id)
assert(reboot.current?.status == "interrupted" && reboot.current?.issues.contains("手表重启") == true)
let changedDevice = fresh("device")
changedDevice.receive(reading(100, 0), device: id)
changedDevice.receive(reading(99, 60), device: other)
assert(changedDevice.current?.status == "interrupted")
let rebound = fresh("rebound")
rebound.receive(reading(100, 0), device: id)
rebound.receive(reading(99, 60), device: id)
rebound.receive(reading(100, 120), device: id)
assert(rebound.current?.issues.contains("放电期间电量回升") == true)
let jump = fresh("overshoot")
jump.receive(reading(100, 0), device: id)
jump.receive(reading(89, 60), device: id)
assert(jump.current?.status == "completed" && jump.current?.qualified == false)
let manual = fresh("manual")
manual.receive(reading(100, 0), device: id)
var manualData = packet(3, 99, 4000)
manualData[6] = 160; manualData[10] = 1
manual.receive(WatchBatterySample(packet: manualData, now: origin.addingTimeInterval(60))!, device: id)
assert(manual.current?.issues.contains("测试期间手动刷新电量") == true)
let clock = fresh("clock")
clock.receive(reading(100, 60), device: id)
clock.receive(reading(99, 30, uptime: 200), device: id)
assert(clock.current?.status == "interrupted")
let cancelled = fresh("cancelled")
cancelled.cancel(at: origin.addingTimeInterval(20))
cancelled.receive(reading(100, 60), device: id)
assert(cancelled.current?.status == "cancelled" && cancelled.current?.samples == 0)
assert(experiment.start(label: "wrong window", firmware: "candidate", device: id, at: origin.addingTimeInterval(4000)))
experiment.receive(reading(99, 4000), device: id)
for i in 1...10 { experiment.receive(reading(UInt8(99 - i), 4000 + i * 60), device: id) }
assert(experiment.current!.qualified && experiment.comparison(for: experiment.current!) == nil)
let corruptURL = root.appendingPathComponent("corrupt.json")
try! Data("keep original".utf8).write(to: corruptURL)
let corrupt = WatchBatteryExperiment(fileURL: corruptURL)
assert(!corrupt.start(label: "bad", firmware: "test", device: id, at: origin))
corrupt.receive(reading(100, 0), device: id)
assert(try! String(contentsOf: corruptURL, encoding: .utf8) == "keep original")
print("10% experiment: charging gate, fresh samples, 60s data, restart persistence, completion/comparison, missing data, reboot, device change, clock, rebound, cancellation and corrupt-file preservation passed")

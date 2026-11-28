import Foundation

struct WatchBatterySample {
    let receivedAt: Date
    let present: Bool
    let usb: Bool
    let charging: Bool
    let percent: Int?
    let millivolts: Int?
    let watchUptime: UInt32
    let refreshToken: UInt16

    init?(packet: Data, now: Date = Date()) {
        let b = Array(packet)
        guard b.count == 12, b[0] == 1, b[1] & 1 != 0 else { return nil }
        receivedAt = now
        watchUptime = (0..<4).reduce(UInt32(0)) { $0 | UInt32(b[6 + $1]) << UInt32($1 * 8) }
        refreshToken = UInt16(b[10]) | UInt16(b[11]) << 8
        present = b[1] & 2 != 0
        usb = b[1] & 4 != 0
        charging = present && b[1] & 8 != 0
        percent = present && b[2] <= 100 ? Int(b[2]) : nil
        let mv = Int(b[4]) | Int(b[5]) << 8
        millivolts = present && b[1] & 16 != 0 && (2000...5000).contains(mv) ? mv : nil
    }
}

// Telemetry has no authority over capture, connections, or command receipts.
final class WatchBatteryStore {
    static let shared = WatchBatteryStore()
    static let changed = Notification.Name("RelayWatchBatteryChanged")
    private(set) var sample: WatchBatterySample?
    private(set) var connected = false
    private(set) var deviceID: UUID?
    private(set) var available = false
    private(set) var pendingRefreshToken: UInt16?
    private(set) var refreshError: String?
    private var refreshTimeout: DispatchWorkItem?
    private var refreshSequence = UInt16.random(in: 1...UInt16.max)
    private var lastReplyToken: UInt16 = 0
    var isRefreshing: Bool { pendingRefreshToken != nil }

    func beginRefresh(_ id: UUID) -> UInt16? {
        guard connected, deviceID == id, pendingRefreshToken == nil else { return nil }
        repeat { refreshSequence &+= 1 } while refreshSequence == 0 || refreshSequence == lastReplyToken
        let token = refreshSequence
        pendingRefreshToken = token; refreshError = nil
        let timeout = DispatchWorkItem { [weak self] in
            guard let self = self, self.deviceID == id, self.pendingRefreshToken == token else { return }
            self.failRefresh("刷新超时")
        }
        refreshTimeout = timeout
        DispatchQueue.main.asyncAfter(deadline: .now() + 8, execute: timeout)
        notify(); return token
    }
    func failRefresh(_ message: String) {
        refreshTimeout?.cancel(); refreshTimeout = nil; pendingRefreshToken = nil
        refreshError = message; notify()
    }

    func attach(_ id: UUID) {
        refreshTimeout?.cancel(); refreshTimeout = nil; pendingRefreshToken = nil; refreshError = nil
        if deviceID != id { sample = nil }
        deviceID = id; connected = true; available = false
        notify()
    }
    func disconnected(_ id: UUID) {
        guard deviceID == id, connected else { return }
        refreshTimeout?.cancel(); refreshTimeout = nil; pendingRefreshToken = nil
        connected = false; notify()
        WatchBatteryExperiment.shared.disconnected(id)
    }
    func receive(_ data: Data?, from id: UUID, error: Error?) {
        guard deviceID == id, connected else { return }
        available = true
        sample = error == nil ? data.flatMap { WatchBatterySample(packet: $0) } : nil
        if error == nil, let data = data, data.count == 12, data.first == 1 {
            let bytes = Array(data)
            let token = UInt16(bytes[10]) | UInt16(bytes[11]) << 8
            lastReplyToken = token
            if let pending = pendingRefreshToken, token == pending {
                refreshTimeout?.cancel(); refreshTimeout = nil; pendingRefreshToken = nil
                refreshError = sample == nil ? "暂时无法读取电量" : nil
            } else if pendingRefreshToken == nil, sample != nil { refreshError = nil }
        }
        recordSample()
        if let sample = sample { WatchBatteryExperiment.shared.receive(sample, device: id) }
        notify()
    }
    var historyURL: URL? {
        guard let root = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask).first else { return nil }
        return root.appendingPathComponent("watch-battery.jsonl")
    }
    private func recordSample() {
        guard let url = historyURL else { return }
        var row: [String: Any] = ["at": ISO8601DateFormatter().string(from: Date()),
            "valid": sample != nil, "device": deviceID?.uuidString ?? "unknown",
            "version": Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "unknown"]
        if let sample = sample {
            row["batteryPresent"] = sample.present; row["usb"] = sample.usb; row["charging"] = sample.charging
            row["percent"] = sample.percent; row["millivolts"] = sample.millivolts
            row["watchUptime"] = sample.watchUptime
        }
        if let run = WatchBatteryExperiment.shared.current, run.active { row["experimentId"] = run.id }
        do {
            try FileManager.default.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
            var data = try JSONSerialization.data(withJSONObject: row, options: [.sortedKeys]); data.append(10)
            let size = (try? url.resourceValues(forKeys: [.fileSizeKey]).fileSize) ?? 0
            if size > 1_000_000 {
                // A bounded telemetry log; this never touches recordings or journals.
                let old = try String(contentsOf: url, encoding: .utf8).split(separator: "\n").suffix(1500).joined(separator: "\n") + "\n"
                try Data(old.utf8).write(to: url, options: .atomic)
            }
            let existed = FileManager.default.fileExists(atPath: url.path)
            #if canImport(UIKit)
            if !existed {
                try data.write(to: url, options: .completeFileProtectionUntilFirstUserAuthentication)
            }
            try FileManager.default.setAttributes([.protectionKey: FileProtectionType.completeUntilFirstUserAuthentication], ofItemAtPath: url.path)
            #else
            if !existed { try data.write(to: url) }
            #endif
            if existed {
                let handle = try FileHandle(forWritingTo: url); defer { try? handle.close() }
                try handle.seekToEnd(); try handle.write(contentsOf: data)
            }
        } catch { /* Telemetry persistence must not affect the recording path. */ }
    }
    var title: String {
        guard let sample = sample else { return "电量未知" }
        guard sample.present else { return "未检测到电池" }
        guard let percent = sample.percent else { return "电量未知" }
        return "\(percent)%"
    }
    var detail: String {
        if isRefreshing { return "刷新中" }
        if let error = refreshError { return error }
        guard let sample = sample else { return available ? "暂时无法读取电池数据" : "等待手表电量数据" }
        let age = max(0, Int(Date().timeIntervalSince(sample.receivedAt)))
        let freshness = !connected ? "已断开" : age > 180 ? "读数已过期" : age < 60 ? "刚刚更新" : "\(age / 60)分钟前"
        let power = sample.charging ? "充电中" : sample.usb ? "USB 已连接" : "电池供电"
        let voltage = sample.millivolts.map { " · \(String(format: "%.2f", Double($0) / 1000))V" } ?? ""
        return "\(power)\(voltage) · \(freshness)"
    }
    private func notify() { NotificationCenter.default.post(name: Self.changed, object: self) }
}

// Passive measurement only. Uses the firmware's existing 60-second reports;
// never schedules BLE reads, reconnects, recording actions, or a keep-alive.
final class WatchBatteryExperiment {
    static let changed = Notification.Name("RelayBatteryExperimentChanged")
    static let shared = WatchBatteryExperiment()
    struct Run: Codable {
        var id = UUID().uuidString
        var label: String
        var firmware: String // Operator-declared identifier, not a BLE firmware read.
        var device: UUID
        var phoneVersion: String
        var osVersion = ProcessInfo.processInfo.operatingSystemVersionString
        var scenario = "连接待机"
        var status = "armed"
        var armedAt: Date
        var startedAt: Date?
        var endedAt: Date?
        var lastAt: Date?
        var previousAt: Date?
        var startPercent: Int?
        var endPercent: Int?
        var lastUptime: UInt32?
        var samples = 0
        var disconnects = 0
        var maxGap: TimeInterval = 0
        var issues: [String] = []
        var active: Bool { status == "armed" || status == "running" }
        var qualified: Bool { status == "completed" && issues.isEmpty && samples >= 2 }
        var duration: TimeInterval? {
            guard let start = startedAt, let end = endedAt else { return nil }
            return end.timeIntervalSince(start)
        }
    }
    let fileURL: URL
    private(set) var runs: [Run] = []
    private(set) var storageError: String?
    var current: Run? { runs.last }

    init(fileURL: URL? = nil) {
        self.fileURL = fileURL ?? FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("watch-battery-experiments.json")
        load()
    }
    private func load() {
        do {
            if FileManager.default.fileExists(atPath: self.fileURL.path) {
                let decoder = JSONDecoder(); decoder.dateDecodingStrategy = .iso8601
                runs = try decoder.decode([Run].self, from: Data(contentsOf: self.fileURL))
            }
            storageError = nil
        } catch { storageError = "测试记录读取失败，原文件保留" }
    }
    @discardableResult func start(label: String, firmware: String, device: UUID, scenario: String = "连接待机",
                                 afterUptime: UInt32? = nil, at date: Date = Date()) -> Bool {
        guard storageError == nil, current?.active != true,
              !label.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty,
              !firmware.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty,
              !scenario.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty else { return false }
        let version = Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "unknown"
        let build = Bundle.main.object(forInfoDictionaryKey: "CFBundleVersion") as? String ?? "unknown"
        runs.append(Run(label: String(label.prefix(80)), firmware: String(firmware.prefix(80)), device: device,
                        phoneVersion: "\(version) (\(build))", armedAt: date))
        runs[runs.count - 1].scenario = String(scenario.prefix(120))
        runs[runs.count - 1].lastUptime = afterUptime
        persist(); return storageError == nil
    }
    func cancel(at date: Date = Date()) {
        guard var run = runs.last, run.active else { return }
        run.status = "cancelled"; run.endedAt = date
        runs[runs.count - 1] = run; persist()
    }
    func disconnected(_ device: UUID) {
        guard var run = runs.last, run.active, run.device == device else { return }
        run.disconnects += 1; runs[runs.count - 1] = run; persist()
    }
    func receive(_ sample: WatchBatterySample, device: UUID) {
        if storageError != nil { load() }
        guard storageError == nil else { return }
        guard var run = runs.last, run.active else { return }
        func issue(_ text: String) { if !run.issues.contains(text) { run.issues.append(text) } }
        let date = sample.receivedAt
        if run.device != device {
            issue("更换设备"); run.status = "interrupted"; run.endedAt = date
        } else if sample.usb || sample.charging {
            // Charging while armed is expected. Only the first fresh battery-
            // powered sample starts the clock; never reuse a cached UI reading.
            if run.status == "armed" { return }
            issue("中途连接 USB 或充电"); run.status = "interrupted"; run.endedAt = date
        } else if !sample.present || sample.percent == nil {
            return // Missing readings are exposed by the next sample's time gap.
        } else if date < run.armedAt {
            return
        } else if let uptime = run.lastUptime, sample.watchUptime < uptime {
            issue("手表重启"); run.status = "interrupted"; run.endedAt = date
        } else if run.lastUptime == sample.watchUptime {
            return // Cached reads / duplicate notifications are not new samples.
        } else {
            let percent = sample.percent!
            if sample.refreshToken != 0 { issue("测试期间手动刷新电量") }
            if let previous = run.lastAt {
                let gap = date.timeIntervalSince(previous)
                if gap <= 0 { issue("手机时间发生变化"); run.status = "interrupted"; run.endedAt = date }
                else {
                    run.maxGap = max(run.maxGap, gap)
                    if gap > 150 { issue("采样缺口超过150秒") }
                    if let last = run.endPercent, percent > last { issue("放电期间电量回升") }
                }
            }
            if run.status != "interrupted" {
                if run.startedAt == nil {
                    guard percent >= 10 else { return }
                    run.startedAt = date; run.startPercent = percent; run.status = "running"
                }
                run.previousAt = run.lastAt; run.lastAt = date
                run.lastUptime = sample.watchUptime; run.endPercent = percent; run.samples += 1
                if run.startPercent! - percent >= 10 {
                    run.status = "completed"; run.endedAt = date
                    if run.startPercent! - percent != 10 { issue("跨过10%阈值，不能作为精确同区间对照") }
                }
            }
        }
        runs[runs.count - 1] = run
        persist()
        #if canImport(UIKit)
        let elapsed = run.startedAt.map { Int(date.timeIntervalSince($0)) } ?? 0
        let start = run.startedAt.map { ISO8601DateFormatter().string(from: $0) } ?? "unknown"
        DeviceDiagnostics.shared.log("BATTERY TEST id=\(run.id) label=\(run.label) firmware=\(run.firmware) status=\(run.status) startedAt=\(start) start=\(run.startPercent ?? -1) current=\(run.endPercent ?? -1) elapsed=\(elapsed)s samples=\(run.samples) maxGap=\(Int(run.maxGap))s issues=\(run.issues.joined(separator: ";"))")
        #endif
    }
    func comparison(for run: Run) -> (baseline: Run, gain: Double, extraSeconds: Double)? {
        guard storageError == nil, run.qualified, let duration = run.duration,
              let baseline = runs.first(where: {
                  $0.id != run.id && $0.qualified && $0.armedAt < run.armedAt && $0.device == run.device &&
                  $0.phoneVersion == run.phoneVersion && $0.osVersion == run.osVersion && $0.scenario == run.scenario &&
                  $0.startPercent == run.startPercent && $0.endPercent == run.endPercent
              }), let baseDuration = baseline.duration, baseDuration > 0 else { return nil }
        return (baseline, (duration / baseDuration - 1) * 100, duration - baseDuration)
    }
    private func persist() {
        do {
            try FileManager.default.createDirectory(at: fileURL.deletingLastPathComponent(), withIntermediateDirectories: true)
            let encoder = JSONEncoder(); encoder.dateEncodingStrategy = .iso8601; encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
            let data = try encoder.encode(runs)
            #if canImport(UIKit)
            try data.write(to: fileURL, options: [.atomic, .completeFileProtectionUntilFirstUserAuthentication])
            #else
            try data.write(to: fileURL, options: .atomic)
            #endif
        } catch { storageError = "测试记录保存失败" }
        NotificationCenter.default.post(name: Self.changed, object: self)
    }
}

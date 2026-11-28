import UIKit

private struct BatteryHistoryPoint {
    let date: Date
    let percent: Int
    let charging: Bool
    let usb: Bool
    let device: String
}

// Presentation of recorded telemetry only; never estimates missing samples.
final class BatteryHistoryController: UIViewController {
    private let range = UISegmentedControl(items: ["6 小时", "24 小时", "7 天"])
    private let chart = BatteryHistoryChart()
    private let summary = UILabel()
    private let selection = UILabel()
    private let experimentSummary = UILabel()
    private let experimentButton = UIButton(type: .system)
    private var points: [BatteryHistoryPoint] = []
    private var loadGeneration = 0
    private let device = WatchBatteryStore.shared.deviceID?.uuidString

    override func viewDidLoad() {
        super.viewDidLoad()
        title = "电量记录"
        overrideUserInterfaceStyle = .dark
        view.backgroundColor = UIColor(red: 10/255, green: 11/255, blue: 13/255, alpha: 1)
        navigationItem.rightBarButtonItems = [
            UIBarButtonItem(image: UIImage(systemName: "square.and.arrow.up"), style: .plain, target: self, action: #selector(export)),
            UIBarButtonItem(barButtonSystemItem: .refresh, target: self, action: #selector(loadHistory))
        ]
        range.selectedSegmentIndex = 1
        range.addTarget(self, action: #selector(render), for: .valueChanged)
        summary.text = "正在读取记录…"
        let legend = UILabel()
        legend.text = "蓝色 · 电池供电　绿色 · USB / 充电"
        let note = UILabel()
        note.isHidden = true
        for label in [summary, selection, legend, note] {
            label.numberOfLines = 0
            label.font = .preferredFont(forTextStyle: .subheadline)
            label.adjustsFontForContentSizeCategory = true
            label.textColor = .secondaryLabel
        }
        summary.textColor = .label
        experimentSummary.numberOfLines = 0
        experimentSummary.font = .preferredFont(forTextStyle: .subheadline)
        experimentSummary.adjustsFontForContentSizeCategory = true
        experimentSummary.textColor = .label
        experimentButton.titleLabel?.font = .preferredFont(forTextStyle: .headline)
        experimentButton.addTarget(self, action: #selector(toggleExperiment), for: .touchUpInside)
        let stack = UIStackView(arrangedSubviews: [experimentSummary, experimentButton, range, summary, chart, selection, legend, note])
        stack.axis = .vertical; stack.spacing = 20
        let scroll = UIScrollView(); scroll.translatesAutoresizingMaskIntoConstraints = false
        stack.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(scroll); scroll.addSubview(stack)
        NSLayoutConstraint.activate([
            scroll.topAnchor.constraint(equalTo: view.safeAreaLayoutGuide.topAnchor),
            scroll.bottomAnchor.constraint(equalTo: view.safeAreaLayoutGuide.bottomAnchor),
            scroll.leadingAnchor.constraint(equalTo: view.leadingAnchor), scroll.trailingAnchor.constraint(equalTo: view.trailingAnchor),
            stack.topAnchor.constraint(equalTo: scroll.contentLayoutGuide.topAnchor, constant: 20),
            stack.bottomAnchor.constraint(equalTo: scroll.contentLayoutGuide.bottomAnchor, constant: -24),
            stack.leadingAnchor.constraint(equalTo: scroll.contentLayoutGuide.leadingAnchor, constant: 20),
            stack.trailingAnchor.constraint(equalTo: scroll.contentLayoutGuide.trailingAnchor, constant: -20),
            stack.widthAnchor.constraint(equalTo: scroll.frameLayoutGuide.widthAnchor, constant: -40),
            chart.heightAnchor.constraint(equalToConstant: 280)
        ])
        chart.onSelect = { [weak self] point in
            let format = DateFormatter(); format.dateFormat = "MM-dd HH:mm:ss"
            self?.selection.text = "\(format.string(from: point.date)) · \(point.percent)% · \(point.charging ? "充电中" : point.usb ? "USB 已连接" : "电池供电")"
        }
        loadHistory()
        NotificationCenter.default.addObserver(self, selector: #selector(renderExperiment), name: WatchBatteryExperiment.changed, object: nil)
        NotificationCenter.default.addObserver(self, selector: #selector(renderExperiment), name: WatchBatteryStore.changed, object: nil)
        renderExperiment()
    }

    deinit { NotificationCenter.default.removeObserver(self) }

    private func durationText(_ seconds: TimeInterval) -> String {
        let minutes = max(0, Int(seconds / 60))
        return minutes >= 60 ? "\(minutes / 60)小时\(minutes % 60)分" : "\(minutes)分钟"
    }
    @objc private func renderExperiment() {
        let experiment = WatchBatteryExperiment.shared
        experimentButton.setTitle(experiment.current?.active == true ? "停止测试" : "开始 10% 测试", for: .normal)
        experimentButton.isEnabled = experiment.current?.active == true ||
            (WatchBatteryStore.shared.connected && WatchBatteryStore.shared.sample?.percent != nil && experiment.storageError == nil)
        guard let run = experiment.current else {
            experimentSummary.text = experiment.storageError ?? "10% 放电测试 · 未开始"
            return
        }
        var lines = ["\(run.label) · \(run.firmware)"]
        switch run.status {
        case "armed": lines.append("等待拔线后的新电量读数")
        case "running":
            lines.append("\(run.startPercent ?? 0)% → \(run.endPercent ?? 0)% · 目标 \((run.startPercent ?? 10) - 10)%")
            if let start = run.startedAt, let last = run.lastAt {
                lines.append("已记录 \(durationText(last.timeIntervalSince(start))) · \(run.samples) 条")
                if Date().timeIntervalSince(last) > 150 { lines.append("电量数据已过期，等待新采样") }
            }
        case "completed":
            lines.append("\(run.startPercent ?? 0)% → \(run.endPercent ?? 0)% · \(durationText(run.duration ?? 0))")
            if let previous = run.previousAt, let end = run.endedAt {
                lines.append("终点采样间隔 \(Int(end.timeIntervalSince(previous)))秒")
            }
            if run.qualified {
                lines.append("采样完整 · 链路待验证")
                if let comparison = experiment.comparison(for: run) {
                    lines.append("对比 \(comparison.baseline.label)：\(String(format: "%+.1f", comparison.extraSeconds / 60))分钟 / \(String(format: "%+.1f", comparison.gain))%")
                }
            }
        case "cancelled": lines.append("测试已停止")
        default: lines.append("测试已中断")
        }
        if !run.issues.isEmpty { lines.append("需复测：" + run.issues.joined(separator: "；")) }
        if let error = experiment.storageError { lines.append(error) }
        experimentSummary.text = lines.joined(separator: "\n")
    }
    @objc private func toggleExperiment() {
        let experiment = WatchBatteryExperiment.shared
        if experiment.current?.active == true {
            let alert = UIAlertController(title: "停止本次测试？", message: nil, preferredStyle: .alert)
            alert.addAction(UIAlertAction(title: "继续测试", style: .cancel))
            alert.addAction(UIAlertAction(title: "停止", style: .destructive) { _ in experiment.cancel() })
            present(alert, animated: true); return
        }
        guard let id = WatchBatteryStore.shared.deviceID, WatchBatteryStore.shared.connected else { return }
        let alert = UIAlertController(title: "10% 放电测试", message: "充满后拔线，首条新电量读数开始计时。", preferredStyle: .alert)
        alert.addTextField { field in field.placeholder = "测试名称"; field.text = experiment.runs.isEmpty ? "基线 B0" : "实验 E\(experiment.runs.count)" }
        alert.addTextField { field in field.placeholder = "手表固件版本/提交"; if experiment.runs.isEmpty { field.text = "4cfc235" } }
        alert.addTextField { field in field.placeholder = "场景/固定操作方案"; field.text = "连接待机" }
        alert.addAction(UIAlertAction(title: "取消", style: .cancel))
        alert.addAction(UIAlertAction(title: "开始", style: .default) { [weak self] _ in
            let label = alert.textFields?[0].text ?? ""
            let firmware = alert.textFields?[1].text ?? ""
            let scenario = alert.textFields?[2].text ?? ""
            if !experiment.start(label: label, firmware: firmware, device: id, scenario: scenario,
                                 afterUptime: WatchBatteryStore.shared.sample?.watchUptime) {
                let error = UIAlertController(title: "无法开始测试", message: experiment.storageError ?? "请填写测试名称和固件版本，确认没有其他测试正在进行。", preferredStyle: .alert)
                error.addAction(UIAlertAction(title: "知道了", style: .default))
                self?.present(error, animated: true)
            }
        })
        present(alert, animated: true)
    }

    @objc private func loadHistory() {
        guard let url = WatchBatteryStore.shared.historyURL else { return }
        loadGeneration += 1
        let generation = loadGeneration
        DispatchQueue.global(qos: .utility).async { [weak self] in
            let format = ISO8601DateFormatter()
            var loaded: [BatteryHistoryPoint] = []
            var failure: String?
            do {
                if FileManager.default.fileExists(atPath: url.path) {
                    let text = try String(contentsOf: url, encoding: .utf8)
                    for line in text.split(separator: "\n") {
                        guard let object = try? JSONSerialization.jsonObject(with: Data(line.utf8)) as? [String: Any],
                              object["valid"] as? Bool == true, object["batteryPresent"] as? Bool == true,
                              let at = object["at"] as? String, let date = format.date(from: at),
                              let percent = object["percent"] as? Int, (0...100).contains(percent),
                              let device = object["device"] as? String else { continue }
                        loaded.append(BatteryHistoryPoint(date: date, percent: percent,
                            charging: object["charging"] as? Bool ?? false, usb: object["usb"] as? Bool ?? false, device: device))
                    }
                }
            } catch { failure = "读取失败" }
            let result = loaded.sorted { $0.date < $1.date }
            DispatchQueue.main.async { [weak self] in
                guard let self = self, generation == self.loadGeneration else { return }
                self.points = result
                self.render()
                if let failure = failure { self.summary.text = failure }
            }
        }
    }
    @objc private func render() {
        let hours = [6.0, 24.0, 168.0][range.selectedSegmentIndex]
        let end = Date(), start = end.addingTimeInterval(-hours * 3600)
        // Never join telemetry from different devices into one curve.
        let selectedDevice = device ?? points.last?.device
        let visible = points.filter { $0.date >= start && $0.date <= end && $0.device == selectedDevice }
        // Fit the available history so a new installation's few minutes of
        // readings do not collapse into a single pixel on a 24-hour axis.
        let plotStart = visible.first.map { max(start, $0.date.addingTimeInterval(-60)) } ?? start
        chart.update(visible, start: plotStart, end: end)
        selection.text = nil
        if let last = visible.last {
            summary.text = "\(visible.count) 条记录"
            let format = DateFormatter(); format.dateFormat = "MM-dd HH:mm"
            selection.text = "\(format.string(from: last.date)) · \(last.percent)% · \(last.charging ? "充电中" : last.usb ? "USB 已连接" : "电池供电")"
        } else { summary.text = nil }
    }
    @objc private func export() {
        let files = [WatchBatteryStore.shared.historyURL, WatchBatteryExperiment.shared.fileURL]
            .compactMap { $0 }.filter { FileManager.default.fileExists(atPath: $0.path) }
        guard !files.isEmpty else { return }
        let controller = UIActivityViewController(activityItems: files, applicationActivities: nil)
        controller.popoverPresentationController?.barButtonItem = navigationItem.rightBarButtonItems?.first
        present(controller, animated: true)
    }
}

private final class BatteryHistoryChart: UIView {
    private var points: [BatteryHistoryPoint] = []
    private var start = Date(), end = Date()
    private var selected: Int?
    var onSelect: ((BatteryHistoryPoint) -> Void)?
    override init(frame: CGRect) {
        super.init(frame: frame)
        backgroundColor = UIColor(red: 18/255, green: 20/255, blue: 24/255, alpha: 1)
        layer.cornerRadius = 18
        isAccessibilityElement = true
        addGestureRecognizer(UITapGestureRecognizer(target: self, action: #selector(selectPoint(_:))))
    }
    required init?(coder: NSCoder) { fatalError("init(coder:) has not been implemented") }
    func update(_ points: [BatteryHistoryPoint], start: Date, end: Date) {
        self.points = points; self.start = start; self.end = end; selected = nil
        accessibilityLabel = "电量曲线，\(points.count) 条记录"
        accessibilityValue = points.last.map { "最新电量 \($0.percent)%" } ?? "暂无数据"
        setNeedsDisplay()
    }
    private var plot: CGRect { CGRect(x: 40, y: 24, width: max(1, bounds.width - 56), height: max(1, bounds.height - 66)) }
    private func position(_ point: BatteryHistoryPoint) -> CGPoint {
        CGPoint(x: plot.minX + CGFloat(point.date.timeIntervalSince(start) / max(1, end.timeIntervalSince(start))) * plot.width,
                y: plot.maxY - CGFloat(point.percent) / 100 * plot.height)
    }
    private func label(_ text: String, at point: CGPoint) {
        (text as NSString).draw(at: point, withAttributes: [.font: UIFont.systemFont(ofSize: 11), .foregroundColor: UIColor.secondaryLabel])
    }
    override func draw(_ rect: CGRect) {
        for level in [0, 50, 100] {
            let y = plot.maxY - CGFloat(level) / 100 * plot.height
            let line = UIBezierPath(); line.move(to: CGPoint(x: plot.minX, y: y)); line.addLine(to: CGPoint(x: plot.maxX, y: y))
            UIColor.white.withAlphaComponent(0.08).setStroke(); line.stroke()
            label("\(level)%", at: CGPoint(x: 5, y: y - 7))
        }
        let format = DateFormatter(); format.dateFormat = end.timeIntervalSince(start) > 86400 ? "MM-dd" : "HH:mm"
        label(format.string(from: start), at: CGPoint(x: plot.minX, y: plot.maxY + 14))
        label(format.string(from: end), at: CGPoint(x: plot.maxX - 34, y: plot.maxY + 14))
        guard !points.isEmpty else {
            label("暂无电量数据", at: CGPoint(x: plot.midX - 36, y: plot.midY)); return
        }
        for (index, point) in points.enumerated() {
            let color: UIColor = point.usb || point.charging ? .systemGreen : .systemCyan
            color.setStroke(); color.setFill()
            let p = position(point)
            if index > 0 {
                let previous = points[index - 1]
                // Gaps remain visible; no fabricated readings or smooth interpolation.
                if point.date.timeIntervalSince(previous.date) <= 300 {
                    let line = UIBezierPath(); line.lineWidth = 2
                    line.move(to: position(previous)); line.addLine(to: p); line.stroke()
                }
            }
            UIBezierPath(ovalIn: CGRect(x: p.x - 2, y: p.y - 2, width: 4, height: 4)).fill()
        }
        if let index = selected, points.indices.contains(index) {
            let p = position(points[index]); UIColor.white.setStroke()
            let ring = UIBezierPath(ovalIn: CGRect(x: p.x - 5, y: p.y - 5, width: 10, height: 10)); ring.lineWidth = 2; ring.stroke()
        }
    }
    @objc private func selectPoint(_ gesture: UITapGestureRecognizer) {
        let x = gesture.location(in: self).x
        guard let index = points.indices.min(by: { abs(position(points[$0]).x - x) < abs(position(points[$1]).x - x) }) else { return }
        selected = index; onSelect?(points[index]); setNeedsDisplay()
    }
}

import Foundation
import FoundationNetworking

final class UploadProtocol: URLProtocol {
    static var mode = "timeout"
    static var posts = 0
    static var ids: [String] = []
    static var legacy: [Bool] = []
    static var receiptID = ""
    static var receiptReads = 0
    override class func canInit(with request: URLRequest) -> Bool { request.url?.host == "voice-upload.test" }
    override class func canonicalRequest(for request: URLRequest) -> URLRequest { request }
    override func startLoading() {
        let path = request.url!.path
        var response: [String: Any] = [:]
        if path == "/api/bootstrap" { response = ["ok": true] }
        else if path.hasSuffix("voice-capabilities") {
            response = ["version": 1, "idempotentUploads": true, "legacyReconciliation": true]
        } else if path.contains("/voice-receipts/") {
            Self.receiptReads += 1
            response = ["requestId": Self.receiptID, "state": "complete", "receipt": [
                "ok": true, "idempotentUpload": true, "requestId": Self.receiptID,
                "messageId": Self.receiptID, "conversationId": "accepted-conversation"]]
        } else if path == "/api/shortcuts/voice" {
            Self.posts += 1
            let id = request.value(forHTTPHeaderField: "Idempotency-Key")!
            Self.ids.append(id)
            Self.receiptID = id
            let body = request.httpBody.flatMap { try? JSONSerialization.jsonObject(with: $0) as? [String: Any] }
            Self.legacy.append(body?["recoverLegacyUpload"] as? Bool == true)
            if Self.mode == "timeout" {
                client?.urlProtocol(self, didFailWithError: URLError(.timedOut)); return
            }
            response = ["ok": true, "idempotentUpload": true, "requestId": id,
                "messageId": Self.mode == "legacy" ? "previous-message" : id, "conversationId": "accepted-conversation"]
            if Self.mode == "legacy" { response["recoveredLegacyUpload"] = true }
        }
        let http = HTTPURLResponse(url: request.url!, statusCode: 200, httpVersion: nil, headerFields: nil)!
        client?.urlProtocol(self, didReceive: http, cacheStoragePolicy: .notAllowed)
        if !(Self.mode == "empty-response" && path == "/api/shortcuts/voice") {
            client?.urlProtocol(self, didLoad: try! JSONSerialization.data(withJSONObject: response))
        }
        client?.urlProtocolDidFinishLoading(self)
    }
    override func stopLoading() {}
}

@main struct DeliveryChecks {
    @MainActor static func main() async throws {
        URLProtocol.registerClass(UploadProtocol.self)
        let root = FileManager.default.temporaryDirectory.appendingPathComponent("watch-delivery-" + UUID().uuidString)
        try FileManager.default.createDirectory(at: root.appendingPathComponent("WatchVoice"), withIntermediateDirectories: true)
        try FileManager.default.createDirectory(at: root.appendingPathComponent("Recordings"), withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: root) }
        let id = UUID().uuidString
        let filename = "watch_message_" + id + ".m4a"
        try Data(repeating: 1, count: 3 * 1024 * 1024).write(to: root.appendingPathComponent("Recordings/" + filename))
        let journalURL = root.appendingPathComponent("WatchVoice/journal.json")
        func writeJournal(state: String, idempotent: Bool) throws {
            let delivery: [String: Any] = ["id": id, "session": UUID().uuidString, "file": filename,
                "duration": 731.8, "endpoint": "http://voice-upload.test", "destination": [:], "state": state, "idempotent": idempotent]
            try JSONSerialization.data(withJSONObject: ["conversations": [:], "deliveries": [delivery], "unverifiedFiles": []]).write(to: journalURL)
        }
        func state() throws -> String? {
            let saved = try JSONSerialization.jsonObject(with: Data(contentsOf: journalURL)) as! [String: Any]
            return (saved["deliveries"] as! [[String: Any]]).first?["state"] as? String
        }
        func waitFor(_ condition: () throws -> Bool) async throws {
            for _ in 0..<100 {
                if try condition() { return }
                try await Task.sleep(nanoseconds: 50_000_000)
            }
            fatalError("Delivery did not reach expected state")
        }
        WearableService.shared.gatewayBaseURL = "http://voice-upload.test"
        WearableService.shared.authCookie = "test-only"
        try writeJournal(state: "pending", idempotent: true)
        let watch = WatchVoiceSession(storageRoot: root)
        watch.flushDeliveries()
        try await waitFor {
            guard UploadProtocol.posts == 1 else { return false }
            return try state() == "pending"
        }
        precondition(UploadProtocol.ids == [id], "Timeout changed the message identity")
        UploadProtocol.mode = "success"
        watch.retryPendingDeliveries()
        try await waitFor { try state() == nil }
        precondition(UploadProtocol.ids == [id, id], "Retry did not retain original ID")
        precondition(FileManager.default.fileExists(atPath: root.appendingPathComponent("Recordings/" + filename).path))

        // The old uncertain row must really retry, but only with reconciliation.
        WearableService.shared.authCookie = nil
        try writeJournal(state: "uncertain", idempotent: false)
        let legacy = WatchVoiceSession(storageRoot: root)
        UploadProtocol.mode = "legacy"
        WearableService.shared.authCookie = "test-only"
        legacy.retryPendingDeliveries(id)
        try await waitFor { try state() == nil }
        precondition(UploadProtocol.legacy.last == true)
        precondition(legacy.pendingDeliveryCount == 0)
        // A completed background transfer can lack a usable response body. The
        // durable receipt must clear the outbox without sending the audio twice.
        WearableService.shared.authCookie = nil
        try writeJournal(state: "pending", idempotent: true)
        let missingBody = WatchVoiceSession(storageRoot: root)
        UploadProtocol.mode = "empty-response"
        let before = UploadProtocol.posts
        WearableService.shared.authCookie = "test-only"
        missingBody.flushDeliveries()
        try await waitFor { try state() == nil }
        precondition(UploadProtocol.posts == before + 1)
        precondition(UploadProtocol.receiptReads == 1)
        // Existing uncertain rows from build 56 reconcile on app activation.
        WearableService.shared.authCookie = nil
        try writeJournal(state: "uncertain", idempotent: true)
        let restored = WatchVoiceSession(storageRoot: root)
        WearableService.shared.authCookie = "test-only"
        restored.flushDeliveries()
        try await waitFor { try state() == nil }
        precondition(UploadProtocol.posts == before + 1)
        precondition(UploadProtocol.receiptReads == 2)
        print("Passed: 3 MB timeout retains file; retry preserves ID; legacy uncertain upload reconciles and clears")
    }
}

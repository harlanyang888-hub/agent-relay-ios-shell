# Long recording delivery repair — 1.0.54 (56)

The 1.0.52 (55) phone recorded 731.8 seconds on December 1. Its upload began at
07:21:46 UTC; the gateway reported an aborted request / ECONNRESET at 07:22:20.
The phone used a 30-second request timeout. The gateway capability endpoint was
404, so the phone used the legacy POST without a persistent request ID. It then
marked the delivery uncertain, which the retry button did not actually resend.
The original local file remains preserved.

## Changes

- Upload JSON is written to protected Application Support storage and submitted
  using a background URLSession file upload. Request inactivity timeout is 120
  seconds; the resource transfer may wait for connectivity up to 24 hours.
- Reconnect to system tasks on launch before retrying journal entries. Suspended
  apps and system termination use background session completion events. A user
  force quit can cancel tasks; the saved journal retries on the next launch with
  the same ID. This is not a promise of delivery while an app is force quit.
- New uploads require the persistent gateway deduplication capability. Lost
  replies and network failures retry the same message ID. The gateway stores
  receipts and logical session mappings, including across gateway restarts.
- Manual retry now includes old uncertain files. The gateway reconciles the
  unique original filename, exact audio bytes and destination against accepted
  messages before forwarding. A match returns the original message receipt;
  conflicts or missing evidence remain retained for review. Legacy servers had
  no atomic receipt, so a historical crash between forwarding and recording an
  accepted event cannot be fully reconstructed.
- Diagnostics record request ID, audio/body byte counts, HTTP status and network
  error domain/code. Cookies and audio contents are not logged.

No changes to BLE, microphone routing, recording commands, ACK/haptics or watch
firmware. The original power baseline remains recorded; the baseline guard pins
the three reviewed upload/UI/application-delegate revisions explicitly rather
than claiming their full contents still match 1.0.52.

## Validation

Gateway integration coverage: 3 MB interrupted transfer and retry, lost response
deduplication, persistent receipt lookup after restart, legacy reconciliation,
changed-content conflict, offline/online recovery, and authenticated access.
Phone harness: retained 3 MB file after timeout, retry with unchanged ID and
legacy uncertain recovery. Existing recording lifecycle checks remain required.
iOS background-session execution requires a signed-device smoke check after
install; headless tests cannot validate iOS scheduling.

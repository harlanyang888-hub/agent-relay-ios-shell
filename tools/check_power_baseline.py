"""Guard the phone recording/connection baseline during power experiments."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
manifest = root / 'docs/power-experiments/control-baseline.json'
paths = [f'AgentRelay/{name}.swift' for name in (
    'AppDelegate', 'BLERecoveryLab', 'DeviceDiagnostics', 'VoiceConversationProbe',
    'WearableService', 'WatchVoiceSession', 'WatchWire', 'WebViewController')]
parser = argparse.ArgumentParser()
parser.add_argument('--capture', help='Explicit baseline Git revision; not used by CI')
args = parser.parse_args()
def digest(data):
    return hashlib.sha256(data.replace(b'\r\n', b'\n')).hexdigest()
if args.capture:
    revision = subprocess.check_output(['git', 'rev-parse', args.capture], cwd=root, text=True).strip()
    files = {path: digest(subprocess.check_output(['git', 'show', f'{revision}:{path}'], cwd=root)) for path in paths}
    manifest.write_text(json.dumps({'baselineCommit': revision, 'phoneBehavior': '1.0.52 (53)', 'sha256LF': files}, indent=2) + '\n', encoding='utf-8')
expected = json.loads(manifest.read_text(encoding='utf-8'))
approved_delivery_fix = expected.get('deliveryFixSha256LF', {})
changed = [path for path, value in expected['sha256LF'].items() if digest((root / path).read_bytes()) != approved_delivery_fix.get(path, value)]
if changed:
    raise SystemExit('Phone control baseline changed: ' + ', '.join(changed))
print(f"Verified phone control baseline; {len(approved_delivery_fix)} explicitly pinned upload-recovery file revisions")

"""Analyze one observed discharge session without extending experiment IDs past 90%."""
import argparse,json,hashlib
from pathlib import Path
from datetime import datetime,timedelta
parser=argparse.ArgumentParser()
parser.add_argument('history',type=Path)
parser.add_argument('--output',required=True,type=Path)
parser.add_argument('--experiment-id',default='676212F0-81C9-4EF9-8635-26E96179F0A7')
parser.add_argument('--firmware',default='E5 4953b1d')
args=parser.parse_args()
raw=args.history.read_bytes()
rows=[json.loads(x) for x in raw.decode('utf-8-sig').splitlines() if x.strip()]
run_id=args.experiment_id
tagged=sorted([r for r in rows if r.get('experimentId')==run_id],key=lambda r:r['at'])
assert tagged
start=tagged[0]
session=[]
for r in rows:
 if r['at']<start['at']:continue
 if r.get('device')!=start['device']:continue
 if r.get('usb') or r.get('charging') or not r.get('valid'):break
 assert r.get('watchUptime',0)>=start['watchUptime'],'Unexpected reset'
 session.append(r)
assert session
def delta(a,b):return int((datetime.fromisoformat(b['at'])-datetime.fromisoformat(a['at'])).total_seconds())
first={}
for r in session:first.setdefault(r['percent'],r)
windows={}
for a,b in [(100,90),(95,90),(90,80),(80,70),(70,60),(60,50),(50,40),(40,30),(30,20),(20,12),(100,12)]:
 if a in first and b in first:windows[f'{a}->{b}']=delta(first[a],first[b])
gaps=[delta(a,b) for a,b in zip(session,session[1:])]
boot=datetime.fromisoformat(start['at'])-timedelta(seconds=start['watchUptime'])
result={'sourceSha256':hashlib.sha256(raw).hexdigest(),'sourceRows':len(rows),'experimentId':run_id,
 'firmwareAttribution':args.firmware+' per physical flash records; file version is phone version, not firmware attestation',
 'bootTimeInferredFromUptime':boot.isoformat(),'first':start,'last':session[-1],
 'observedDurationSeconds':delta(start,session[-1]),'maxSampleGapSeconds':max(gaps),
 'maxWallUptimeDifferenceSeconds':max(abs(delta(start,r)-(r['watchUptime']-start['watchUptime'])) for r in session),
 'rawSessionSamples':len(session),'uniqueUptimeSamples':len({r['watchUptime'] for r in session}),
 'windowsSeconds':windows,'firstObserved':{str(p):{k:r.get(k) for k in ['at','percent','millivolts','watchUptime']} for p,r in first.items()},
 'limitations':['Firmware mapping requires physical flash records; source-only rollback is distinct.',
 'Percentages are observed PMIC estimates; unequal interval times do not prove unequal firmware current or battery degradation.',
 'A 10-percent experiment completes once; subsequent untagged history belongs to extended observation, not an ongoing experiment.',
 'No total-life or isolated DFS gain conclusion from this file alone.',
 'After last valid battery sample, missing data does not establish poweroff time or cause.']}
args.output.write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k not in ['firstObserved','limitations']},ensure_ascii=False,indent=2))

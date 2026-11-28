"""Compare observed percentage crossings from exported phone battery history."""
import argparse,hashlib,json
from datetime import datetime
from pathlib import Path

parser=argparse.ArgumentParser()
parser.add_argument('history',type=Path)
parser.add_argument('--output',type=Path)
args=parser.parse_args()
data=args.history.read_bytes()
rows=[json.loads(line) for line in data.decode('utf-8-sig').splitlines() if line.strip()]
ids={'E4':'6DE9A1B7-0D92-42BE-BF81-65F5E7E9E9EF','E5':'9F42CCDA-E53D-47EE-9142-8742B7FB7F13'}
def seconds(a,b):return int((datetime.fromisoformat(b['at'])-datetime.fromisoformat(a['at'])).total_seconds())
result={'sourceSha256':hashlib.sha256(data).hexdigest(),'sourceRows':len(rows),'runs':{}}
for name,run_id in ids.items():
 selected=sorted((r for r in rows if r.get('experimentId')==run_id),key=lambda r:r['at'])
 assert selected, 'Missing '+name
 assert all(r.get('valid') and not r.get('usb') and not r.get('charging') for r in selected),'Invalid/powered sample'
 assert len({r['device'] for r in selected})==1,'Device changed'
 first={}
 for r in selected:
  p=r['percent']
  if 90<=p<=100 and p not in first:first[p]=r
 assert set(first)==set(range(90,101)), 'Missing percentage crossings'
 intervals=[seconds(a,b) for a,b in zip(selected,selected[1:])]
 run={'id':run_id,'rawSampleCount':len(selected),'uniqueWatchUptimeCount':len({r.get('watchUptime',r['at']) for r in selected}),'maxGapSeconds':max(intervals),'device':selected[0]['device'],
      'firstObserved':{str(p):{'at':r['at'],'millivolts':r.get('millivolts'),'elapsedSeconds':seconds(first[100],r)} for p,r in sorted(first.items(),reverse=True)},
      'stepsSeconds':{f'{p}->{p-1}':seconds(first[p],first[p-1]) for p in range(100,90,-1)},
      'windowsSeconds':{f'{p}->90':seconds(first[p],first[90]) for p in [100,99,98,95,92,91]}}
 result['runs'][name]=run
 print(name,json.dumps(run,ensure_ascii=False))
for p in [100,99,98,95,92,91]:
 a=result['runs']['E4']['windowsSeconds'][f'{p}->90'];b=result['runs']['E5']['windowsSeconds'][f'{p}->90']
 print('WINDOW',p,'E4',a,'E5',b,'difference',b-a,'percent',round(100*(b/a-1),2))
if args.output:
 args.output.write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')

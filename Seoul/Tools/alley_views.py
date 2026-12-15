from pathlib import Path
import json
root=Path(__file__).resolve().parents[1]
sites=json.loads((root/'Reference/Metro/AlleyViews.json').read_text())
assert len(set(a['district'] for a in sites))==len(sites)==25
with (root/'Source/Seoul/Private/MetroAlleyViews.inl').open('w') as f:
 for s in sites:
  name=s['district'].split('-')[0]+'  /  '+s['street']
  print('  {TEXT('+json.dumps(name,ensure_ascii=False)+'),-1,'+','.join(map(str,[*s['at'],s['yaw'],s['pitch'],s['height'],s['fov']]))+'},',file=f)

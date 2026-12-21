"""Replace candidate routes with validated ones from the game's -CurbProbe log."""
from pathlib import Path
import re,sys,json
root=Path(__file__).resolve().parents[1]
r=Path(sys.argv[1]).read_text(errors='replace')
routes=re.findall(r'RIDE_BEST (\d+) (\d+) (\d+) ([\d.]+) (\d+) ([\d.]+) ([\d.]+)',r)
assert 'RIDE_PROBE_END 26' in r and len(routes)==26
names=[v['label'] for v in json.loads((root/'Reference/Cafes/Places.json').read_text())]+['무신사 개러지']
lines=[]
for i,(index,hits,a,s,b,t,length) in enumerate(routes):
 assert int(index)==i and int(hits)==0 and 145<float(length)<750
 lines.append(' {%s, %s, %s, %s, %s}, // %02d %s\n'%(a,s,b,t,length,i+1,names[i]))
(root/'Source/Seoul/Private/CurbRoutes.inl').write_text(''.join(lines))
print('Directed street metres',sum(float(t[-1]) for t in routes))

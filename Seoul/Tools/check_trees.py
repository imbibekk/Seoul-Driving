"""Count surveyed trunks screened out by the runtime road test, without editing the survey."""
from pathlib import Path
import numpy as np, json,zlib
from crosswalks import tile
root=Path(__file__).resolve().parents[1]
dst=root/'Content/Metro'
total=skip=0
for f in sorted(dst.glob('*[0-9]_*[0-9].bin')):
 trees=tile(f)[3]
 if not len(trees):continue
 total+=len(trees)
 x,y=(np.floor(trees).astype(int)+12-1000*np.array(list(map(int,f.stem.split('_'))))).T
 road=np.frombuffer(zlib.decompress((dst/'Ground'/f.name).read_bytes()[4:]),np.uint8).reshape(1024,1024,4)[:,:,3]
 ok=(x>=1)&(x<1023)&(y>=1)&(y<1023)
 x=x[ok];y=y[ok]
 skip+=int(((road[y,x]|road[y,x+1]|road[y,x-1]|road[y-1,x]|road[y+1,x])==0).sum())
report=dict(survey_records=total,inside_road_mask=skip,retained=total-skip)
print(report)
(root/'Reference/Metro/TreeClearance.json').write_text(json.dumps(report,indent=2)+'\n')

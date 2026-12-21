"""Draw a separate unlabeled cartographic base for the public transport browser."""
import json,sys
from pathlib import Path
from PIL import Image,ImageDraw
from field_base import ref,digest
base,atlas=map(Path,sys.argv[1:3])
layers=json.loads(base.read_bytes())
side=4096
xy=lambda p:((p[0]+20000)*side/40000,(p[1]+19000)*side/40000)
canvas=Image.new('RGB',(side,side),'#0b1a28')
draw=ImageDraw.Draw(canvas)
for reg in layers['districts']:draw.polygon([xy(p) for p in reg['ring']],'#193145')
for area in layers['areas']:
    if area['kind']!='water':draw.polygon([xy(p) for p in area['ring']],'#174043')
roads=[[],[],[],[]]
for v in atlas.open():
    key,i,way,w,n,limit,flag,kind,name,points=json.loads(v)
    if flag&1:continue
    klass=3 if flag&2 else 2 if kind in ('motorway','trunk','primary') else 1 if w>8 else 0
    roads[klass].append([xy(p) for p in points])
for lines,color,pen in zip(roads,('#263d50','#30485b','#476073'),(1,1,2)):
    for line in lines:draw.line(line,color,pen)
for area in layers['areas']:
    if area['kind']=='water':draw.polygon([xy(p) for p in area['ring']],'#0d627a')
for line in roads[3]:draw.line(line,'#53748a',2)
for reg in layers['districts']:draw.line([xy(p) for p in reg['ring']],'#486577',2)
draw.line([xy(p) for p in layers['boundary'][0]],'#7093a0',3)
f=ref/'Field/TransportBase.png'
canvas.save(f)
(ref/'Field/TransportBase.json').write_text(json.dumps(dict(files=digest([base,atlas,f]),roads=list(map(len,roads)),
    areas=len(layers['areas']),side=side,bounds=[-20000,-19000,20000,21000]))+'\n')

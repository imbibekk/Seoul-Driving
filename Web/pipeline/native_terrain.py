"""Takes the ground heights of the Unreal tiles (10 m grid, smoothed there from the same Mapzen/SRTM samples) into the browser's terrain grid.
Usage: python3 pipeline/native_terrain.py ../Seoul [step=50] [out=public/data/seoul/terrain.json] [source=pipeline/terrain-source.json.gz]
Points outside the Unreal tiles keep the source value, interpolated."""
import gzip,json,re,struct,sys,zlib
from pathlib import Path
import numpy as np
seoul=Path(sys.argv[1]);step=int(sys.argv[2]) if len(sys.argv)>2 else 50
out=Path(sys.argv[3] if len(sys.argv)>3 else 'public/data/seoul/terrain.json');source=Path(sys.argv[4] if len(sys.argv)>4 else 'pipeline/terrain-source.json.gz')
d=json.loads(gzip.decompress(source.read_bytes()));assert d['step']%step==0
f=d['step']//step;old=np.array(d['values'],float).reshape(d['rows'],d['cols'])
rows,cols=(d['rows']-1)*f+1,(d['cols']-1)*f+1
r,c=np.arange(rows)/f,np.arange(cols)/f;j=np.minimum(r.astype(int),d['rows']-2);i=np.minimum(c.astype(int),d['cols']-2);v=(r-j)[:,None];u=(c-i)[None,:]
J,I=np.ix_(j,i);a,b,e,g=old[J,I],old[J,I+1],old[J+1,I],old[J+1,I+1]
grid=np.where(u+v<=1,a+(b-a)*u+(e-a)*v,g+(e-g)*(1-u)+(b-g)*(1-v))
survey=grid.copy()
total=np.zeros_like(grid);count=np.zeros_like(grid);tiles=0
for file in (seoul/'Content/Metro').glob('*.bin'):
    m=re.fullmatch(r'(-?\d+)_(-?\d+)\.bin',file.name)
    if not m:continue
    x,z=int(m[1]),int(m[2]);raw=zlib.decompress(file.read_bytes()[4:]);assert struct.unpack_from('<ii',raw,4)==(x,z)
    native=np.frombuffer(raw,'<f4',101*101,12).reshape(101,101).astype(float)
    at=np.arange(0,1001,step)/10;k=np.minimum(at.astype(int),99);w=at-k
    rowsN=native[k]*(1-w)[:,None]+native[k+1]*w[:,None];s=rowsN[:,k]*(1-w)+rowsN[:,k+1]*w
    c0,r0=(x*1000-d['x0'])//step,(z*1000-d['z0'])//step;n=len(at)
    total[r0:r0+n,c0:c0+n]+=s;count[r0:r0+n,c0:c0+n]+=1;tiles+=1
native=count>0;grid[native]=total[native]/count[native]+d['baseline']
# The centre is blended to level ground by src/terrain.ts, which needs the unblended value there.
X=d['x0']+np.arange(cols)*step;Z=d['z0']+np.arange(rows)*step
near=np.clip(np.maximum((np.abs(X)[None,:]-700)/300,(np.abs(Z)[:,None]-900)/300),0,1);k=near*near*(3-2*near)
part=native&(k<1)&(k>.05);grid[part]=(grid[part]-d['baseline'])/k[part]+d['baseline'];flat=native&(k<=.05);grid[flat]=d['baseline']
# Preserve survey-calibrated summits from the original terrain. Native
# road smoothing also rounds off nearby hilltops. Blend back only the upper
# slopes of the recorded peaks, tapering to zero below the top 50 metres.
for lat,lon in [(37.5933,126.9735),(37.5847,126.9578),(37.5512,126.9882),
                (37.6588,126.9779),(37.4447,126.9638),(37.6997,127.0157),
                (37.6983,127.0817),(37.5803,127.0074),(37.5513,127.0315)]:
    x=(lon-126.977)*111320*np.cos(np.radians(37.574));z=(37.574-lat)*111320
    area=np.ix_(np.abs(Z-z)<=600,np.abs(X-x)<=600)
    top=survey[area];a,b=np.unravel_index(top.argmax(),top.shape)
    radius=np.hypot(*np.ogrid[-a:top.shape[0]-a,-b:top.shape[1]-b])*step
    weight=np.clip(1-(top.max()-top)/50,0,1)*np.clip((400-radius)/200,0,1)
    grid[area]+=(top-grid[area])*weight**2*(3-2*weight)
values=[int(q) if q==int(q) else float(q) for q in np.round(np.round(grid*20)/20,2).ravel()]
out.write_text(json.dumps({**d,'step':step,'cols':cols,'rows':rows,'values':values,'source':d['source']+'; smoothed on a 10 m grid by the Unreal project with original summit elevations'},separators=(',',':')))
print(tiles,'tiles,',int(native.sum()),'of',native.size,'points from Unreal')

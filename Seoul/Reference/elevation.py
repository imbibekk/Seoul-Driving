"""Extract a local grid from Mapzen Skadi. Distances and elevations in meters."""
from pathlib import Path
import gzip, struct, math, json, hashlib
source=Path("N37E126.hgt.gz")
raw=gzip.decompress(source.read_bytes())
assert len(raw)==3601**2*2
def sample(i,j):return struct.unpack_from('>h',raw,2*(j*3601+i))[0]
xc,zc=(126.9235-126)*3600,(38-37.5555)*3600
dx,dz=88355/3600,110990/3600
# Keep the raw local samples so offline source builds remain reproducible.
left,top=round(xc)-85,round(zc)-69
grid=[[sample(left+i,top+j) for i in range(171)] for j in range(139)]
assert all(-30<h<500 for row in grid for h in row)
data=dict(source='https://s3.amazonaws.com/elevation-tiles-prod/skadi/N37/N37E126.hgt.gz',sha256=hashlib.sha256(raw).hexdigest(),cx=xc-left,cz=zc-top,dx=dx,dz=dz,grid=grid)
Path('terrain.json').write_text(json.dumps(data,separators=(',',':')))

"""Audit the packaged profile inputs and the exact C++ layout calculation."""
from pathlib import Path
from collections import Counter
from PIL import Image
import hashlib,struct,subprocess,tempfile,json,sys,zlib
root=Path(__file__).resolve().parents[1]
db=root/'Content/Metro'
ref=Path(sys.argv[1])
data=json.loads((root/'Reference/Metro/Facades.json').read_text())
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
assert digest(ref/data['source'].split('/',1)[1])==data['source_sha256']
field=root/'Content/Seoul/Data/CitySilhouette.png'
assert digest(field)==data['roof_field_sha256']
with Image.open(field) as im:
 assert im.mode=='L' and im.size==(8192,8192) and im.getextrema()[1]>210
names=['curtain','stone-office','civic','retail','brick','residential']
files=sorted((db/'Facades').glob('*.bin'))
assert len(files)==762
src=hashlib.sha256();city=hashlib.sha256();allrecords=bytearray();stats=Counter();marked=0
for f in files:
 src.update((ref/'public/data/seoul'/f.with_suffix('.json').name).read_bytes())
 raw=f.read_bytes();city.update(raw)
 magic,n=struct.unpack_from('<II',raw)
 assert magic==0x46524e54 and len(raw)==8+12*n
 assert n==struct.unpack_from('<I',zlib.decompress((db/f.name).read_bytes()[4:]),50816)[0]
 for k,b,w,t,seed,brick,anchor,r,g,blue,apt in struct.iter_unpack('<BBBBHBB4B',raw[8:]):
  assert (b,w,t)==[(27,88,38),(35,52,36),(44,40,41),(43,69,34),(32,50,32),(37,64,30)][k]
  stats[names[k]]+=1;marked+=anchor
 allrecords.extend(raw[8:])
assert stats==data['families'] and marked==len(data['anchors'])
assert src.hexdigest()==data['tiles_sha256'] and city.hexdigest()==data['profiles_sha256']
with tempfile.TemporaryDirectory() as d:
 exe=Path(d)/'facade'
 subprocess.run(['clang++','-std=c++20','-O2','-I',root/'Source/Seoul/Public',root/'Tests/facades.cpp','-o',exe],check=True)
 subprocess.run([exe],input=allrecords,check=True)
print(len(files),'tiles',marked,'named landmarks',stats)

"""Limit sharp rises and drops in the game's bridge profiles. Use original
coincident vertices to propagate the grade constraint across tile boundaries."""
from pathlib import Path
import zlib,struct,math,collections,heapq,json
root=Path(__file__).resolve().parents[1];d=root/'Content/Metro'
graph=collections.defaultdict(list);ground={};height={};land=set();samples=collections.defaultdict(list)
def key(x,y):return round(x*10),round(y*10)
for file in sorted(d.glob('*[0-9]_*[0-9].bin')):
 raw=zlib.decompress(file.read_bytes()[4:])
 _,ix,iy=struct.unpack_from('<Iii',raw);grid=struct.unpack_from('<10201f',raw,12)
 pos=50816
 def get(fmt):
  global pos
  row=struct.unpack_from('<'+fmt,raw,pos);pos+=struct.calcsize('<'+fmt);return row
 for _ in range(get('i')[0]):
  _,_,n,v,t=get('fiiii');pos+=n*4+v*8+t*4
 for _ in range(get('i')[0]):
  w,flags,lanes,n=get('fiii')
  if flags&1:pos+=12*n;continue
  prev=None
  for _ in range(n):
   x,y,z=get('fff');k=key(x,y)
   if not flags&2:
    land.add(k);continue
   a=min(99.9999,max(0.,x*.1-ix*100));b=min(99.9999,max(0.,y*.1-iy*100))
   j=int(b)*101+int(a);a-=int(a);b-=int(b)
   g=(1-b)*((1-a)*grid[j]+a*grid[j+1])+b*((1-a)*grid[j+101]+a*grid[j+102])
   ground[k]=g
   height[k]=min(height.get(k,1e9),max(g,z)) if z>-999 else g
   samples[file].append((pos-4,k,z,g))
   if prev and k!=prev:
    delta=math.dist(k,prev)*.1
    graph[prev].append((k,delta));graph[k].append((prev,delta))
   prev=k
for k in height:
 if k in land or len(graph[k])<2:height[k]=ground[k]
queue=[(h,k) for k,h in height.items()];heapq.heapify(queue)
while queue:
 h,k=heapq.heappop(queue)
 if h>height[k]:continue
 for q,length in graph[k]:
  value=max(ground[q],h+.097*length)
  if value<height[q]:
   height[q]=value;heapq.heappush(queue,(value,q))
stats=collections.Counter()
for file,items in samples.items():
 raw=bytearray(zlib.decompress(file.read_bytes()[4:]))
 for pos,k,z,g in items:
  if z<-999:continue
  stats['samples']+=1
  stats['changed_over_10cm']+=int(abs(max(g,z)-height[k])>.1)
  struct.pack_into('<f',raw,pos,height[k])
 file.write_bytes(struct.pack('<I',len(raw))+zlib.compress(raw,2))
stats['tie_points']=len(land.intersection(height))
print(dict(stats),flush=True)
(root/'Reference/Metro/BridgeGrade.json').write_text(json.dumps(dict(stats),indent=2)+'\n')

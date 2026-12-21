"""Extract elevated footways and their stair endpoints from the local PBF."""
import math, json, sys, osmium
M = 111320.
X = M * math.cos(math.radians(37.574))
class Spans(osmium.SimpleHandler):
    def way(self,w):
        t = w.tags
        k = t.get('highway')
        if k not in ('footway','path','cycleway','pedestrian','steps'):return
        if k != 'steps' and t.get('bridge','no') in ('no','false','0'):return
        if t.get('area')=='yes' or len(w.nodes)<2 or any(not n.location.valid() for n in w.nodes):return
        points = [[round((n.lon-126.977)*X,2),round((37.574-n.lat)*M,2)] for n in w.nodes]
        print(json.dumps([w.id,k,t.get('layer'),w.nodes[0].ref,w.nodes[-1].ref,points,t.get('name',''), t.get('access','')], ensure_ascii=False,separators=(',',':')))
Spans().apply_file(sys.argv[1], locations=True)

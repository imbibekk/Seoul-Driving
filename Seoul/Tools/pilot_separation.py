"""Fit a depressed road profile under a mapped bridge.

A top road must be an explicitly raised OSM bridge. The bottom road is
already in the graph and has no junction at that crossing. Preserve all
horizontal locations, shared nodes, vehicle permissions and lane counts.
The grade and thickness are in-game assumptions, not surveyed headroom.
"""
from collections import defaultdict, Counter
import csv
import json

import numpy as np
import shapely as g

from connection_build import OPEN, PLAZA, land, length, packed_roads, smooth, unit, right
from pilot_rules import digest


def key(a,b):
    return np.array([a,b],dtype='<f4').tobytes()


def insu_profile(at,ground,portals,check):
    check(abs(at[-1]-209.69)<.08 and abs(portals[1]-portals[0]-27.)<.01, 'Insu dimensions')
    # Preserve both street ties. Interpolate the approach under
    # the old terrain. Vertical geometry is a model, not a field
    # measurement. Keep every stop, shared end and walk outside.
    # Ease the slope change over 34 metres on the north exit.
    grade=.127
    begin,end=140.,174.
    change=(end+begin)*.5
    tail=(ground[0]-ground[-1]-grade*change)/(at[-1]-change)
    d=np.clip(at-begin,0.,end-begin)
    z=(ground[0]-grade*at+(grade-tail)*(.5*d*d/(end-begin)+np.maximum(at-end,0.)))
    roof=(at>=portals[0]-.001)&(at<=portals[1]+.001)
    check(np.min(ground[roof]-z[roof])>5.54,'Insu roof belt')
    return z,roof


class Crossings:
    def __init__(self,roads,atlas,require):
        self.roads=roads
        self.require=require
        self.A=A=roads.A
        folder=A.cache/'BoreInput'
        self.stats=json.loads((folder/'Decks.json').read_bytes())
        self.data=list(csv.DictReader((folder/'Decks.csv').open(encoding='utf-8-sig')))
        if digest(folder/'Decks.csv')!=self.stats['crossings_sha256']:
            raise ValueError('Unexpected bridge model')
        self.before=[float(r['modeled_m']) for r in self.data]
        self.withheld=[]
        self.fitted=[]
        self.seen=set()
        self.extend_names=False
        self.tiles=defaultdict(list)
        targets={int(r['lower_way']) for r in self.data if float(r['modeled_m'])<5.75}
        # Some one-way arterial streets split into several OSM ways
        # under the same bridge. Consider adjacent names when gathering
        # tile bindings. The continuation and grade are checked below.
        self.labels={}
        for way,t in A.tags.items():
            if (t.get('name') and t.get('bridge','no')=='no' and t.get('tunnel','no')=='no'
                    and t.get('layer','0')=='0' and t.get('highway')in ('primary','secondary','tertiary','trunk')):
                self.labels[way]=(t['name'],t['highway'])
        names={self.labels[k] for k in targets if k in self.labels}
        targets.update(k for k,w in self.labels.items()if w in names)
        # The ITS road changes from six to four lanes just east of
        # Sinnae 1 Bridge. The two mapped ways meet without a turn.
        if 1209304202 in targets:
            targets.add(183272547)
        groups={}
        for line in atlas.open():
            tile,j,way,width,lanes,limit,flags,*_=json.loads(line)
            if way not in targets or flags&3:
                continue
            if tile not in groups:
                groups[tile]=packed_roads(tile)
            pts=groups[tile][j]
            for i,(a,b) in enumerate(zip(pts,pts[1:]),1):
                record=(*map(int,tile.split('_')),j,i,i,*a,*b,way)
                self.tiles[way,key(a,b)].append(record)
                self.tiles[way,key(b,a)].append(record)

    def groups(self,k,local):
        A=self.A
        e=A.arcs
        check=self.require
        main=e[k]
        one=bool(main['flags']&8)
        insu=int(main['way'])==1137552050
        def part(i):
            r=e[i]
            same=(r['way']==main['way'] or
                  (self.extend_names and one and int(main['way']) in self.labels and
                   self.labels[int(main['way'])]==self.labels.get(int(r['way'])) and
                   abs(r['speed']-main['speed'])<.01))
            sinnae=(int(main['way'])==1209304202 and int(r['way'])==183272547 and
                    int(main['lanes'])==6 and int(r['lanes'])==4 and
                    abs(main['width']-20.2)<.01 and abs(r['width']-13.8)<.01 and
                    abs(main['speed']-r['speed'])<.01 and not one)
            # Keep the last, unaltered hillside segment into the junction.
            if insu and i in (443698,446282):
                return False
            return ((sinnae or (same and r['lanes']==main['lanes'] and abs(r['width']-main['width'])<.01))
                    and bool(r['flags']&8)==one and not r['flags']&(2|32|64|128) and i not in self.roads.replaced)
        def extend(start,back):
            found=[]
            seen={start}
            head=start
            total=0.
            while total<95. and len(found)<36:
                j=e[head]['a' if back else 'b']
                # Bukaksan-ro crosses itself on a hairpin. The western
                # hillside rises more than 12 percent before this point.
                # Start at the existing node 40 m before the overpass.
                if back and int(main['way'])==37400956 and np.linalg.norm(
                        A.pts[j]-[-617.60,-2543.66])<.05:
                    break
                if A.nodes[j]['signal']>=0 or j in self.roads.reserved or j in self.roads.regraded:
                    break
                if len(A.inc[j])!=1+int(not one) or len(A.out[j])!=1+int(not one):
                    break
                candidates=[i for i in (A.inc if back else A.out)[j] if
                            e[i]['a' if back else 'b']!=e[head]['b' if back else 'a']]
                if len(candidates)!=1:
                    break
                nxt=candidates[0]
                if not part(nxt) or nxt in seen:
                    break
                def heading(h):
                    return unit(A.pts[e['b'][h]]-A.pts[e['a'][h]])
                # Different IDs can only be joined within the same
                # direction and with near-tangent pavement at the seam.
                required=.98 if e[head]['way']!=e[nxt]['way'] else .88
                if heading(head)@heading(nxt)<required:
                    break
                total+=self.roads.lines[nxt].length
                head=nxt
                found.append(head)
                seen.add(head)
            return found
        check(part(k),'replaced or restricted')
        arc=[k] if local else extend(k,True)[::-1]+[k]+extend(k,False)
        segments=[]
        original=[]
        for h in arc:
            a,b=e[h]['a'],e[h]['b']
            choices=self.tiles[int(e[h]['way']),key(A.pts[a],A.pts[b])]
            check(len(choices)==1,'unbound lower mesh')
            original.extend(choices)
            active=[h]
            if not one:
                back=[j for j in A.out[b] if e[j]['b']==a and part(j)]
                check(len(back)==1,'missing opposing direction')
                active+=back
            segments.append(active)
        return segments,original

    def fit(self,k,local=False):
        roads=self.roads
        A=self.A
        arcs=A.arcs
        check=self.require
        record=arcs[k]
        lanes=int(record['lanes'])
        width=float(record['width'])
        # The existing map has single-lane service drives, including the
        # Nodeul Island access road, drawn as 3.84 m. Keep that exact width.
        single_drive=lanes==1 and abs(width-3.84)<.001
        check(1<=lanes<=8 and width>=3.15 and (2.80<width/lanes<3.8 or single_drive),'road width')
        pieces,replacements=self.groups(k,local)
        ids={h for pair in pieces for h in pair}
        check(local or not ids.intersection(self.seen),'repeated span')
        self.seen.update(ids)
        insu=int(record['way'])==1137552050
        sinnae=any(int(arcs[h]['way'])==183272547 for h in ids) and int(record['way'])==1209304202
        verts=[int(arcs[pair[0]]['a']) for pair in pieces]+[int(arcs[pieces[-1][0]]['b'])]
        check(len(verts)==len(set(verts)),'loop')
        check(not any(j in roads.regraded or j in roads.reserved for j in verts),'other profile')
        check(not any(t[:4] in roads.removed for t in replacements),'already replaced tile')
        samples=A.pts[verts]
        guide=smooth(samples)
        check(guide[-1]<4400,'extent')
        # Evaluate the actual 3 m model stations on the whole cross section.
        road=g.LineString(samples)
        q=g.get_coordinates(g.segmentize(road,3.))
        if insu:
            # The engineering schedule places a 27 m concrete box within
            # a 220 m approach. Project the two survey portals to the road
            # and centre that box on the mean of the stations (140.18 m).
            check(not local and abs(guide[-1]-209.69)<.08 and
                  np.linalg.norm(samples[0]-[3119.76,-5725.19])<.1,'Insu approach changed')
            at=smooth(q)
            stop=at[np.argmin(abs(at-153.68))]
            check(abs(stop-153.68)<.01 and np.min(abs(at-stop+27.))>.12,'Insu portal seam')
            portals=stop+np.array([-27.,0.])
            q=g.get_coordinates(g.line_interpolate_point(road,np.sort(np.r_[at,stop-27.])))
        at=smooth(q)
        check(np.min(np.diff(at))>.108 and len(q)<1900,'station spacing')
        direction=unit(np.diff(q,axis=0))
        normals=right(unit(np.vstack([direction[0],direction[1:]+direction[:-1],direction[-1]])))
        ground=land(q)
        ground[0],ground[-1]=A.nodes['z'][verts[0]],A.nodes['z'][verts[-1]]
        width_outer=.5*width+.27
        targets=[]
        for j,row in enumerate(self.data):
            if int(row['lower']) not in ids:
                continue
            pos=np.array([float(row['east']),float(row['south'])])
            station=float(road.project(g.Point(pos)))
            if station<2. or at[-1]-station<2.:
                continue
            high=int(row['upper'])
            crossing=arcs[high]
            u0,u1=A.pts[[crossing['a'],crossing['b']]]
            v=unit(u1-u0)
            here=direction[min(len(direction)-1,int(np.searchsorted(at,station)))]
            sine=abs(v[0]*here[1]-v[1]*here[0])
            reach=min(35.,float(crossing['width'])*.5/max(.35,sine)+2.)
            targets.append((j,station,reach))
        check(bool(targets),'junction too close')
        # Span end planes are fixed at the original elevations. Never cut
        # an intersecting surface lane, a bus stop, or a crossing stripe.
        fixed=np.zeros(len(at),bool)
        fixed[0]=fixed[-1]=True
        halo=road.buffer(width_outer+1.8)
        keepout=[]
        for link in roads.near.query(halo,predicate='intersects'):
            if link in ids or arcs[link]['flags']&(2|32|64):
                continue
            # Insu ties into its own contiguous approach on both ends.
            # Hold the end points exactly, without a 2nd level tie several
            # metres down the hill. guard() still checks the resulting cut
            # against these original segments and every nearby street.
            if insu and int(link) in (443625,446271,443698,446282) and int(arcs[link]['way'])==1137552050:
                continue
            keepout.append(roads.lines[link].intersection(halo))
        # On Hyoryeong-ro and Sagajeong-ro the end of the bridge
        # meets its own approach just beyond the edge of the lower
        # street. Do not mistake that upper tie for a surface junction.
        # The wall, the 27 cm shoulder and the 36 cm gap stay outside
        # the centreline of every approach. Retain the wider transit
        # and pedestrian guards and verify each polygon again below.
        upper_pairs={(913556675,218870947),(416753718,871062303),(519313931,1137552050)}
        landing=any((int(self.data[j]['bridge_way']), int(record['way'])) in upper_pairs
                    for j,_,_ in targets)
        def reserve(items,margin):
            if items:
                tree=g.STRtree(items)
                ix,_=tree.query(g.points(q),predicate='dwithin',distance=width_outer+margin)
                fixed[ix]=True
        reserve(keepout,.36 if landing else 1.38)
        keepout=[]
        for layer in (roads.walks,roads.stops):
            for idx in layer.query(halo,predicate='intersects'):
                obj=layer.geometries[idx]
                moved=roads.verified_stops.get(idx) if layer is roads.stops else None
                if moved and moved[0]==int(record['way']):
                    reserve([obj],moved[1])
                else:
                    keepout.append(obj)
        reserve(keepout,1.38)
        # A steep uninterrupted road outside the crossing can prevent a
        # fit on the long approach. In that case restrict the work to
        # this original link, maintaining both original end elevations.
        hill=int(record['way']) in (37400956,516643238)
        hill=hill or sinnae
        step=(.108 if local or hill else .093)*at
        def envelope(profile):
            z=np.minimum.accumulate(profile-step)+step
            return np.minimum.accumulate((z+step)[::-1])[::-1]-step
        floor=-envelope(np.where(fixed,-ground,np.inf))
        # A conservative deck allowance extends to both edges, including
        # an oblique crossing. Use the lowest level reachable at that span.
        cap=ground.copy()
        for j,station,reach in targets:
            need=min(6.22,max(0.,6.14-self.before[j]))
            mask=np.abs(at-station)<reach
            cap[mask]=np.minimum(cap[mask],ground[mask]-need)
        z=np.maximum(envelope(cap),floor)
        if insu:
            z,roof=insu_profile(at,ground,portals,check)
        check(np.max(z-ground)<.065 and np.max(np.abs(z[fixed]-ground[fixed]))<.009,'steep surface tie')
        check(np.max(ground-z)>.36 and np.max(ground-z)<7.,'insufficient depth')
        check(np.max(np.abs(np.diff(z)/np.diff(at)))<=(.128 if insu else .109),'steep grade')
        result=[]
        for j,station,reach in targets:
            final=self.before[j]+float(np.interp(station,at,ground-z))
            if final>self.before[j]+.015:
                result.append((j,final))
        check(result and min(v for _,v in result)>3.10 and
              min(self.before[j]+float(np.interp(s,at,ground-z)) for j,s,_ in targets)>3.1,'insufficient run')
        # Trim cuts at surface ties. A long approach can continue at the
        # original height after the last wall, across its public junction.
        used=np.flatnonzero(ground-z>.012)
        breaks=np.flatnonzero(np.diff(used)>1)+1
        cuts=[]
        strip=dict(kind=OPEN,q=q,z=z,normal=normals,d=at,one=bool(record['flags']&8),
                   way=int(record['way']),width=width,edge=width_outer,facility='',
                   lanes=lanes,limit=max(13,min(75,round(float(record['speed'])*3.6))))
        if insu:
            check(np.array_equal(used,np.arange(1,len(at)-1)),'Insu ties')
            entry,exit_=np.flatnonzero(roof)[[0,-1]]
            # No terrain cut across the box. Match the ceiling portals
            # to the exact endpoints of the graded approaches.
            spans=[np.arange(1,entry),np.arange(exit_+1,len(at)-1)]
        else:
            spans=np.split(used,breaks)
        for stations in spans:
            if len(stations)<2:
                continue
            s=slice(max(0,int(stations[0])-1),int(stations[-1])+2)
            cut=dict(strip)
            for h in ('q','normal','d','z'):
                cut[h]=cut[h][s]
            shape=roads.guard(cut,ids)
            check(not any(t.intersection(shape).area>.1 for t in roads.bores),'cut reaches tunnel')
            cuts.append((cut,shape))
        check(cuts,'no openings')
        height=np.interp(guide,at,z)
        patches=[]
        for i,group in enumerate(pieces):
            mask=(at>guide[i]+.04)&(at<guide[i+1]-.04)
            samples=list(zip((at[mask]-guide[i])/(guide[i+1]-guide[i]),z[mask]))
            for h in group:
                a,b=int(arcs[h]['a']),int(arcs[h]['b'])
                ha,hb=height[i],height[i+1]
                if h!=group[0]:
                    ha,hb=hb,ha
                    samples=[(1.-s,y) for s,y in samples[::-1]]
                patches.append((h,a,b,int(arcs[h]['way']),ha,hb,float(arcs[h]['width']),
                                int(arcs[h]['lanes']),samples))
        # Fit one continuous grade, but emit each original way separately.
        # Shared end points have identical position, height and normal.
        fragments=[]
        start=0
        main=int(arcs[pieces[0][0]]['way'])
        for j in range(1,len(pieces)+1):
            following=int(arcs[pieces[j][0]]['way']) if j<len(pieces) else None
            if following==main:
                continue
            end=int(np.argmin(abs(at-guide[j])))
            check(abs(at[end]-guide[j])<.001 and end>start,'mismatched way endpoint')
            # Keep the wider excavation through the taper. The spare
            # pavement becomes shoulder, with original lane widths and
            # counts individually retained on both sides of the seam.
            source=arcs[pieces[j-1][0]]
            segment=dict(strip,way=main,width=float(source['width']),lanes=int(source['lanes']))
            for h in ('q','normal','d','z'):
                segment[h]=strip[h][start:end+1]
            segment['d']=segment['d']-segment['d'][0]
            fragments.append(segment)
            start=end
            main=following
        if insu:
            fragments=[]
            for lo,hi,kind in ((0,entry,OPEN),(entry,exit_,PLAZA),(exit_,len(at)-1,OPEN)):
                part=dict(strip,kind=kind)
                if kind==PLAZA:
                    part.update(edge=5.575,facility='인수봉로 지하차도')
                for name in ('q','normal','d','z'):
                    part[name]=strip[name][lo:hi+1]
                part['d']=part['d']-part['d'][0]
                fragments.append(part)
        roads.ranges.extend(replacements)
        roads.removed.update(t[:4] for t in replacements)
        roads.replaced.update(ids)
        roads.reserved.update([verts[0],verts[-1]])
        roads.regraded.update(zip(verts[1:-1],height[1:-1]))
        roads.patches.extend(patches)
        roads.strips.extend(fragments)
        for cut,mask in cuts:
            roads.cuts.append(cut)
            roads.used.append(mask)
        for j,height in result:
            r=self.data[j]
            r['modeled_m']=round(height,3)
            r['status']='separated' if height>=5.75 else 'partial'
        self.fitted.append(dict(way=strip['way'],ways=[r['way'] for r in fragments],links=sorted(ids),slope=round(float(np.max(np.abs(np.diff(z)/np.diff(at)))),4),
                         crossings=len(result),max_cut_m=round(float(np.max(ground-z)),3)))

    def apply(self,folder,unresolved):
        for j,r in enumerate(self.data):
            k=int(r['lower'])
            if self.before[j]>=5.75 or k in self.seen:
                continue
            try:
                self.fit(k)
            except unresolved as e:
                reason=str(e)
                if reason=='steep surface tie' and self.roads.lines[k].length>65.:
                    try:
                        self.fit(k,True)
                        continue
                    except unresolved as short:
                        reason=str(short)
                self.withheld.append(dict(edge=k,reason=reason))
        # A longer profile is a fallback. Keep every ordinary fit first.
        # Never extend a lower road through an already accepted grade.
        self.extend_names=True
        self.seen=set()
        prior=self.withheld
        self.withheld=[]
        for r in prior:
            k=r['edge']
            road=int(self.A.arcs[k]['way'])
            if k in self.roads.replaced:
                continue
            if k in self.seen or road not in self.labels:
                self.withheld.append(r)
                continue
            try:
                self.fit(k)
            except unresolved as err:
                self.withheld.append(dict(r,extension=str(err)))
        path=folder/'Decks.csv'
        with path.open('w',encoding='utf-8-sig',newline='') as f:
            writer=csv.DictWriter(f,fieldnames=[*self.data[0],'before_cut_m'])
            writer.writeheader()
            for r,before in zip(self.data,self.before):
                writer.writerow(dict(r,before_cut_m=before))
        stats=dict(self.stats,crossings_sha256=digest(path),status=dict(Counter(r['status'] for r in self.data)),
                   open_grade='Source bridge geometry plus depression on the already separate road below. Surface gaps are modeled at crossing centres.',
                   adjustments=self.fitted,withheld=self.withheld)
        (folder/'Decks.json').write_text(json.dumps(stats,ensure_ascii=False,indent=1)+'\n')
        print('Adjusted',len(self.fitted),'lower spans.',stats['status'],Counter(v['reason'] for v in self.withheld))


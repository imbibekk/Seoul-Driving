"""Check the rails emitted by a packaged build against accepted street movements.
An XY intersection without a road junction and matched surface height is insufficient.
"""
from pathlib import Path
from collections import defaultdict,Counter
import csv,json,argparse,math
import numpy as np
import shapely as s
from pilot_visitor_lanes import coords,digest

def point_id(x):
    return '_'.join(str(int(k)) for k in x)

def load_rails(base):
    a=np.fromfile(base/'Parapets.bin','<f4').reshape(-1,14).astype(float)
    if not len(a) or not np.isfinite(a).all() or np.min(a[:,7]-a[:,6])<.00001:
        raise ValueError('Invalid parapet export')
    # Upper rails cover an entire segment. The wall below it consists of
    # multiple pieces. Merge contiguous pieces before constructing an index.
    upper=(a[:,4]>0)
    lower=a[~upper].reshape(-1,14)
    order=np.lexsort(lower[:,[6,5,3,2,1,0]].T)
    z=lower[order]
    cuts=np.r_[0,1+np.flatnonzero(np.any(z[1:,:6]!=z[:-1,:6],axis=1)|(np.abs(z[1:,6]-z[:-1,7])>.002)),len(z)]
    ends=cuts[1:]-1
    low=z[cuts[:-1]].copy()
    low[:,[7,11,12,13]]=z[ends][:,[7,11,12,13]]
    bars=np.concatenate((a[upper],low))
    slabs=np.memmap(base/'Carriageways.bin',dtype='<f4',mode='r').reshape(-1,19)
    return a,bars,slabs

def read_turns(file):
    out={}
    for v in np.loadtxt(file,delimiter=','):
        a,b,rev=map(int,v[[0,12,16]])
        if rev:a,b=b,a
        z=v[[8,11,19]]if not rev else v[[19,8,11]]
        main,branch=map(int,v[[3,13]])
        av,bv=(branch,main)if rev else(main,branch)
        p=v[21:].reshape((6,2))
        k=int(v[1]if rev else v[2])
        x,y=v[6:8]if rev else v[9:11]
        out[a,b]=dict(ways=(av,bv),node=k,x=x,y=y,p=p,z=z,
                      span=(v[15],v[5])if rev else(v[5],v[15]),
                      angle=math.degrees(math.acos(min(1.,max(-1.,v[20])))))
    return out

def collisions(bars,turns):
    lines=s.linestrings(bars[:,[8,9,11,12]].reshape(-1,2,2))
    tree=s.STRtree(lines)
    results=defaultdict(list)
    for pair,p in turns.items():
        values=p['p']
        way=s.LineString(values)
        for r in tree.query(way,predicate='intersects'):
            bar=bars[r]
            cross=lines[r].intersection(way)
            if cross.geom_type!='Point':continue
            loc=np.array(cross.coords[0])
            gap=np.linalg.norm(loc-[p['x'],p['y']])
            if gap>64:continue
            u=lines[r].project(cross,normalized=True)
            at=way.project(cross)
            lo=np.linalg.norm(values[0]-values[2])
            hi=lo+np.linalg.norm(values[2]-values[3])
            h=np.interp(at,[0.,lo,hi,way.length],p['z'][[0,1,1,2]])
            dz=(1-u)*bar[10]+u*bar[13]-h
            if abs(dz)>1.15:continue
            station=(1-u)*bar[6]+u*bar[7]
            results[pair].append((int(r),station,float(dz),gap,loc))
    return results

def leg_axes(slabs):
    first=np.r_[0,1+np.flatnonzero(np.any(slabs[1:,:4]!=slabs[:-1,:4],axis=1))]
    last=np.r_[first[1:]-1,len(slabs)-1]
    f=slabs[first].astype(float)
    g=slabs[last].astype(float)
    begin=.5*(f[:,7:10]+f[:,16:19])
    end=.5*(g[:,10:13]+g[:,13:16])
    keys={tuple(map(int,r)):k for k,r in enumerate(f[:,:4])}
    return first,last,begin,end,keys

def attach_xyz(rows,turns):
    incident={}
    for v in rows:
        a,b,r=map(int,v[[0,12,16]])
        if r:a,b=b,a
        p=turns[a,b]
        xyz=v[[6,7,8,9,10,11,17,18,19]].reshape(3,3)
        if r:xyz=xyz[[2,0,1]]
        p["ax"]=xyz
        if p['node'] not in incident:incident[p['node']]=dict()
        for k,point in zip((a,b),xyz[[0,2]]):
            incident[p['node']][k]=point
    return incident

def neighbourhoods(turns,inc,A,B):
    # Join the exported leg to both endpoints of the actual graph
    # arc. Include only single-height matches at this junction.
    end=s.points(np.r_[A[:,:2],B[:,:2]])
    tree=s.STRtree(end)
    mouths={}
    mismatch=Counter()
    for p in turns.values():
        node=p['node']
        if node in mouths:continue
        m=p['ax'][1]
        group={}
        for c in tree.query(s.Point(m[:2]),predicate='dwithin',distance=.024):
            k=int(c%len(A))
            a,b=(A[k],B[k]) if c<len(A) else (B[k],A[k])
            if abs(a[2]-m[2])>.32:continue
            for edge,n in inc[node].items():
                if np.linalg.norm(n[:2]-b[:2])<.026:
                    if abs(b[2]-n[2])<.42:group.setdefault(k,[]).append(edge)
                    else:mismatch['height']+=1
        mouths[node]=group
        mismatch[len(group)]+=1
    return mouths,mismatch

def intervals(rows,eps=.004):
    keep=[]
    for x,y in sorted(rows):
        if y-x<.0001:continue
        if keep and keep[-1][1]+eps>=x:
            keep[-1]=(keep[-1][0],max(y,keep[-1][1]))
        else:
            keep.append((x,y))
    return keep

def between(rail,other,left,right,distance=.65):
    # True interval on a pavement triangle. Parameterize the rail by
    # station. Barycentric coordinates AND height difference are affine.
    # Clip one line by five scalar inequalities. No buffering of adjacent
    # streets and no cutting on proximity to a rail below/above a road.
    a,b=rail
    u,v,w=other
    e=v-u;f=w-u
    det=e[0]*f[1]-e[1]*f[0]
    if abs(det)<1.e-8:return None
    def planes(p):
        d=p-u
        i=(d[0]*f[1]-d[1]*f[0])/det
        j=(d[1]*e[0]-d[0]*e[1])/det
        h=d[2]-i*e[2]-j*f[2]
        return (i,j,1-i-j,distance+h,distance-h)
    start=0.;stop=1.
    for x,y in zip(planes(a),planes(b)):
        if x>=0 and y>=0:continue
        if x<0 and y<0:return None
        f0=x/(x-y)
        if x<0:start=max(start,f0)
        else:stop=min(stop,f0)
        if stop<=start:return None
    return left+(right-left)*start,left+(right-left)*stop

def overlap(slabs,first,last,k,side,q,limit=.65):
    # The rails follow the exterior of the deck. Read both side profiles
    # directly from the mesh builder, including the true crossfall.
    if k==q:return []
    ra=slabs[first[k]:last[k]+1].astype(float)
    rb=slabs[first[q]:last[q]+1].astype(float)
    u=ra[:,7:].reshape(-1,4,3)[:,[0,1]if side<0 else[3,2]]
    v=rb[:,7:].reshape(-1,4,3)
    lo=u.min(axis=1)[:,:2]
    hi=u.max(axis=1)[:,:2]
    lo2=v.min(axis=1)[:,:2]
    hi2=v.max(axis=1)[:,:2]
    possible=np.all((hi[:,None]>=lo2)&(lo[:,None]<=hi2),axis=2)
    out=[]
    for i,j in np.transpose(np.nonzero(possible)):
        for face in ([0,1,2],[0,2,3]):
            w=between(u[i],v[j,face],*ra[i,5:7],limit)
            if w is not None:out.append(w)
    return intervals(out)
    
def filter_windows(raw,bars,slabs,first,last,keys):
    built=defaultdict(list)
    for row in bars:
        leg=keys.get(tuple(row[:4]))
        if leg is not None:built[leg,int(row[5])].append(tuple(row[6:8]))
    out={}
    for (k,side),windows in raw.items():
        start=slabs[first[k],5];stop=slabs[last[k],6]
        # Do not introduce cuts smaller than the wall thickness unless
        # they meet an existing open edge. Never cut beyond a contact.
        fitted=[]
        for a,b in intervals(windows):
            if b-a<.13:continue
            for u,v in intervals(built[k,side]):
                left=float(max(start,a,u));right=float(min(stop,b,v))
                if right-left>.025:fitted.append((left,right))
        if fitted:out[k,side]=intervals(fitted)
    return out


def tally(bad,cuts,keys,bars):
    undone=defaultdict(list)
    touches=0
    for pair,hits in bad.items():
        for row in hits:
            b=bars[row[0]]
            k=keys.get(tuple(b[:4]))
            if not any(a-1.e-3<=row[1]<=c+1.e-3 for a,c in cuts.get((k,int(b[5])),())):
                undone[pair].append(row)
            else:touches+=1
    n=sum(map(len,cuts.values()))
    length=sum(right-left for q in cuts.values()for left,right in q)
    return undone,n,length,touches

def attachments(turns,by_arc,mouths,A,B):
    # Continue along a deck only through movements the actual graph allows.
    # For each pair of lanes, record a shared turn at a junction or a shared
    # predecessor/successor. A neighbouring carriageway alone is not a join.
    straight=defaultdict(set)
    forward=defaultdict(set)
    reverse=defaultdict(set)
    forks=set()
    for (i,j),p in turns.items():
        k=by_arc.get(i);q=by_arc.get(j);n=p['node']
        if k is None or q is None or k==q:continue
        # Slabs can have the same XY but be at different elevations.
        if k not in mouths[n]or q not in mouths[n]:continue
        forward[n,q].add(k)
        reverse[n,k].add(q)
        if p['angle']<36.:
            straight[n,k].add(q);straight[n,q].add(k)
        # A straight continuation can also change width at the node.
        forks.add((n,min(k,q),max(k,q)))
    for table in (forward,reverse):
        for (n,m),legs in table.items():
            for k in legs:
                for q in legs:
                    if k<q:forks.add((n,k,q))
    return straight,forks

def deck_contacts(A,B,elevated):
    """Find short chains of raised *mesh* spans at a real pavement junction.

    Some tapers have no legal turn of their own, so they have no entry
    in the directed movement list. Crossing their bounding box, or being
    near a parallel carriageway, is insufficient. Follow coincident 3D
    endpoints only. Bound both subdivision count and walk length.
    """
    ids=np.flatnonzero(elevated)
    ends=np.vstack([A[ids],B[ids]])
    tree=s.STRtree(s.points(ends[:,:2]))
    adjacent={}
    def neighbours(k):
        if k not in adjacent:
            links=set()
            for p in (A[k],B[k]):
                for i in tree.query(s.Point(p[:2]),predicate='dwithin',distance=.026):
                    q=int(ids[i%len(ids)])
                    if q!=k and abs(ends[i,2]-p[2])<=.14:links.add(q)
            adjacent[k]=sorted(links)
        return adjacent[k]
    def connected(k,q):
        if k==q or not elevated[k] or not elevated[q]:return False
        frontier={k:0.}
        seen={}
        for _ in range(8):
            following={}
            for span,distance in frontier.items():
                for nb in neighbours(span):
                    if nb==q:return True
                    total=distance+np.linalg.norm(A[nb]-B[nb])
                    if total<=70. and total<seen.get(nb,1e10):
                        seen[nb]=following[nb]=total
            if not following:break
            frontier=following
        return False
    return connected

def openings(turns,bad,bars,slabs,first,last,A,B,keys,mouths,joints,by_arc,limit=.65):
    straight,forks=attachments(turns,by_arc,mouths,A,B)
    lengths=np.linalg.norm(A[:,:2]-B[:,:2],axis=1)
    # k at node n. Walk away from this junction without switching ribbons
    # at an unrelated crossing. Branches remain separate even when the
    # angles differ by less than 36 degrees.
    memory={}
    def reach(k):
        if k not in memory:
            queue=[(0.,k,n,())for n in sorted(joints[k])]
            item={}
            for dist,m,n,hist in queue:
                if (n,m)in item and item[n,m][0]<=dist:continue
                item[n,m]=(dist,hist+(m,))
                if len(hist)>21:continue
                for q in sorted(straight[n,m]):
                    if q in hist or dist+lengths[q]>112.:continue
                    for v in sorted(joints[q]-{n}):
                        queue.append((dist+lengths[q],q,v,hist+(m,)))
            memory[k]=item
        return memory[k]
    witness=defaultdict(set)
    reasons=defaultdict(set)
    pair_witness=defaultdict(set)
    audits=Counter()
    def pair_at(k,q,n,pair):
        if k==q:return
        witness[k,q].add(n)
        witness[q,k].add(n)
        pair_witness[k,q].add(pair);pair_witness[q,k].add(pair)
    pins={}
    for pair,hits in sorted(bad.items()):
        for r,sta,dz,gap,loc in hits:
            k=keys[tuple(bars[r,:4])]
            options=[]
            for e in pair:
                q=by_arc.get(e)
                if q is None or q==k:continue
                # Locate the actual point of impact on the receiving lane.
                delta=B[q,:2]-A[q,:2]
                u=(loc-A[q,:2])@delta/(delta@delta)
                diff=np.linalg.norm(A[q,:2]+np.clip(u,0.,1.)*delta-loc)
                width=np.linalg.norm(slabs[first[q],7:9]-slabs[first[q],16:18])
                if diff>.5*width+1.45 and not(joints[k]&joints[q]):continue
                r1=reach(k);r2=reach(q)
                for (n,m),(a,v) in r1.items():
                    for t in mouths[n]:
                        if (n,t)not in r2 or (n,min(m,t),max(m,t))not in forks:continue
                        b,w=r2[n,t]
                        if set(v)&set(w):continue
                        direct=min(np.linalg.norm(A[m,:2]-loc),np.linalg.norm(B[m,:2]-loc))
                        if a+b>185. or direct>114.:continue
                        options.append((a+b+1.6*diff,n,v,w))
            if not options:
                audits['unlinked']+=1;continue
            score,n,v,w=min(options)
            audits['join' if len(v)+len(w)==2 else 'bend']+=1
            reasons[n].add(pair)
            pins[pair,r]=(int(n),int(k))
            # Expand through short mesh subdivisions. The interval test
            # below must still find real same-level pavement on BOTH sides.
            for m in v:
                for t in w:pair_at(m,t,n,pair)
            # Several incoming or outgoing branches may occupy the same
            # junction. All must be connected on the source graph.
            if k in mouths[turns[pair]['node']]:
                reasons[turns[pair]['node']].add(pair)
    for n,rows in reasons.items():
        pair=min(rows)
        for k in mouths[n]:
            for q in mouths[n]:
                if k>=q:continue
                if (n,k,q)not in forks and len(mouths[n])==2:continue
                pair_at(k,q,n,pair)
                # Do not let a segment boundary leave a post in the turn.
                for a,m in ((k,q),(q,k)):
                    length=lengths[a]
                    queue=[(a,n,length)]
                    visited={a}
                    for edge,prev,distance in queue:
                        if distance>13.:continue
                        for far in joints[edge]-{prev}:
                            for j in straight[far,edge]:
                                if j in visited or j==m:continue
                                visited.add(j)
                                pair_at(j,m,n,pair)
                                queue.append((j,far,distance+lengths[j]))
    candidate=defaultdict(list)
    proof=defaultdict(list)
    for k,q in sorted(witness):
        if not slabs[first[k],4]:continue
        for side in (-1,1):
            spans=overlap(slabs,first,last,k,side,q,limit)
            for left,right in spans:
                candidate[k,side].append((left,right))
                proof[k,side].append((left,right,q,min(witness[k,q])))
    # Catch an interior rail on an adjacent taper omitted by the routing
    # graph. It must actually intersect a permitted path *and* lie over
    # that exact path's raised pavement. Do not open up a road on the
    # basis of proximity, nor infer new driving permissions.
    connected=deck_contacts(A,B,slabs[first,4]!=0)
    tested={}
    extra=set()
    for pair,hits in sorted(bad.items()):
        for r,station,dz,_,_ in hits:
            if abs(dz)>limit:continue
            k=keys[tuple(bars[r,:4])]
            side=int(bars[r,5])
            if any(u<=station<=v for u,v in candidate.get((k,side),())):continue
            for arc in pair:
                q=by_arc.get(arc)
                if q is None or q==k:continue
                token=k,side,q
                if token not in tested:
                    tested[token]=overlap(slabs,first,last,k,side,q,limit) if connected(k,q) else []
                for u,v in tested[token]:
                    if not u<=station<=v or (token,u,v) in extra:continue
                    candidate[k,side].append((u,v))
                    proof[k,side].append((u,v,q,turns[pair]['node']))
                    extra.add((token,u,v))
    audits['connected_taper']=len(extra)
    cuts=filter_windows(candidate,bars,slabs,first,last,keys)
    return cuts,proof,pins,audits

def trajectories(path):
    # Binary uint32 ids and point count, followed by the actual game's
    # x,y,z meshed pilot trace for every two-link trajectory.
    raw=np.fromfile(path,'<u4')
    xp=raw.view('<f4')
    a=0;d={}
    while a<len(raw):
        u,v,n=map(int,raw[a:a+3]);a+=3
        coords=xp[a:a+n*3].reshape(n,3).astype(float)
        if n<2 or not np.isfinite(coords).all()or (u,v)in d:raise ValueError('Invalid trace')
        d[u,v]=coords
        a+=n*3
    if a!=len(raw):raise ValueError('Truncated traces')
    return d

def conflicts(bars,turns,curves):
    lines=s.linestrings(bars[:,[8,9,11,12]].reshape(-1,2,2))
    tree=s.STRtree(lines)
    results=defaultdict(list)
    for pair,p in turns.items():
        xyz=curves[pair];xy=xyz[:,:2]
        line=s.LineString(xy)
        for j in tree.query(line,predicate='intersects'):
            b=bars[j]
            cross=lines[j].intersection(line)
            for hit in s.get_parts(cross):
                if hit.geom_type!='Point':continue
                loc=np.array(hit.coords[0])
                gap=np.linalg.norm(loc-[p['x'],p['y']])
                extent=np.r_[0.,np.cumsum(np.linalg.norm(np.diff(xy,axis=0),axis=1))]
                h=float(np.interp(line.project(hit),extent,xyz[:,2]))
                w=lines[j].project(hit,normalized=True)
                dz=(1-w)*b[10]+w*b[13]-h
                if abs(dz)>1.15:continue
                station=(1-w)*b[6]+w*b[7]
                results[pair].append((int(j),station,float(dz),gap,loc))
    return results

def combined(path,turns,bars):
    curves=trajectories(path)
    if turns.keys()!=curves.keys():raise ValueError('Trace and lane ID sets differ')
    bad=collisions(bars,turns)
    pbad=conflicts(bars,turns,curves)
    total=defaultdict(list)
    for table in [bad,pbad]:
        for pair,items in table.items():total[pair].extend(items)
    return curves,bad,pbad,total

def scene(base,folder):
    raw,bars,slabs=load_rails(base)
    table=folder/'Deck links.csv'
    turns=read_turns(table)
    inc=attach_xyz(np.loadtxt(table,delimiter=','),turns)
    curves,lane,trace,bad=combined(folder/'Drive turns.bin',turns,bars)
    first,last,A,B,keys=leg_axes(slabs)
    if len(first)!=len(keys):raise ValueError('Duplicate leg')
    mouths,match=neighbourhoods(turns,inc,A,B)
    joints=defaultdict(set)
    by_arc={}
    for node,legs in mouths.items():
        for leg,arcs in legs.items():
            joints[leg].add(node)
            for arc in arcs:
                if by_arc.setdefault(arc,leg)!=leg:raise ValueError('Ambiguous leg')
    return raw,bars,slabs,turns,lane,trace,bad,first,last,A,B,keys,mouths,joints,by_arc

def table(path,rows,cols):
    with path.open('w',encoding='utf-8-sig',newline='')as f:
        z=csv.writer(f)
        z.writerow(cols.split())
        z.writerows(rows)

def plan(base,folder,target):
    raw,bars,slabs,turns,lane,trace,bad,first,last,A,B,keys,mouths,joints,by_arc=scene(base,folder)
    cuts,proof,pins,audits=openings(turns,bad,bars,slabs,first,last,A,B,keys,mouths,joints,by_arc)
    info={p['node']:p for p in turns.values()}
    before={};expected={}
    rows=[];check=[];nodes=set()
    districts=json.loads((Path(__file__).resolve().parents[1]/'Reference/Cafes/Districts.json').read_text())['districts']
    areas=[(d['name'],s.Polygon(d['ring']))for d in districts]
    by_name=Counter();outside=0
    for name,d in [('raw',lane),('trace',trace),('either',bad)]:
        left,n,length,touches=tally(d,cuts,keys,bars)
        before[name]=len(d);expected[name]=len(left)
    for (k,side),gaps in cuts.items():
        key=tuple(map(int,slabs[first[k],:4]))
        extent=float(slabs[last[k],6])
        if not slabs[first[k],4] or abs(extent-np.linalg.norm(A[k,:2]-B[k,:2]))>.07:
            raise ValueError(('Changing deck axis',key))
        for a,b in gaps:
            support=[]
            for u,v,q,n in proof[k,side]:
                x=max(u,a);y=min(v,b)
                if x>=y:continue
                p=info[n];nodes.add(n)
                support.append((x,y))
                other=tuple(map(int,slabs[first[q],:4]))
                check.append((*key,side,round(x,5),round(y,5),*other,n,round(p['x'],4),round(p['y'],4)))
            if intervals(support)!=[(a,b)]:raise ValueError(('Unsupported opening',key,a,b,intervals(support)))
            rows.append((*key,side,a,b,extent,*A[k,:2],*B[k,:2]))
    out=target/'MetroDeckOpeningsData.inl'
    with out.open('w')as f:
        f.write('// Generated by Tools/pilot_deck_turns.py. Stations in metres.\n')
        f.write('inline constexpr Cut clips[]={\n')
        for row in sorted(rows):
            f.write(' {'+','.join(map(str,row[:5]))+','+','.join('%.5f'%q for q in row[5:])+'},\n')
        f.write('};\n')
    table(target/'Deck openings.csv',sorted(check),'x y mesh leg side start end across_x across_y across_mesh across_leg junction east south')
    places=[]
    for n in sorted(nodes):
        p=info[n];site=s.Point(p['x'],p['y'])
        gu=next((name for name,poly in areas if poly.covers(site)),None)
        if gu:by_name[gu]+=1
        else:outside+=1
        xy=coords(p['x'],p['y'])
        places.append((gu or 'Outside boundary',n,*xy,round(p['x'],3),round(p['y'],3)))
    table(target/'Deck junctions.csv',places,'district node lat lon east south')
    report=dict(movements=len(turns),before=before,projected=expected,intervals=len(rows),
                unique_sides=len(cuts),horizontal_metres=round(length,3),junctions=len(nodes),
                districts=dict(sorted(by_name.items())),outside=outside,script=Path(__file__).name,
                axis_tolerance_m=.026,contact_z_m=.65,candidate_z_m=1.15,
                connected_taper_candidates=audits['connected_taper'],
                sources={f.name:digest(f) for f in [folder/'Deck links.csv',folder/'Drive turns.bin',
                    base/'Parapets.bin',base/'Carriageways.bin',out]})
    (target/'Deck coverage.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items()if k!='sources'},ensure_ascii=False))

def review(before,after,folder,target):
    import re
    a,prior,slabs=load_rails(before)
    b,updated,faces=load_rails(after)
    if len(slabs)!=len(faces)or not np.array_equal(slabs,faces):
        raise ValueError('Street faces changed. Regenerate both inventories from this build.')
    claims=json.loads((target/'Deck coverage.json').read_text())
    src=target/'MetroDeckOpeningsData.inl'
    for p in [folder/'Deck links.csv',folder/'Drive turns.bin',before/'Parapets.bin',before/'Carriageways.bin',src]:
        if digest(p)!=claims['sources'][p.name]:raise ValueError('Changed input '+str(p))
    cuts=defaultdict(list)
    for raw in re.findall(r'^\s*\{([0-9.,-]+)\},$',src.read_text(),re.M):
        row=list(map(float,raw.split(',')))
        cuts[tuple(row[:5])].append(tuple(row[5:7]))
    if len(cuts)!=claims['unique_sides']:raise ValueError('Opening count')
    def channels(data):
        out=defaultdict(list)
        for row in data:
            out[tuple(row[:6])].append(tuple(row[6:8]))
        return {k:intervals(v,.002)for k,v in out.items()}
    source=channels(prior);current=channels(updated)
    if not current.keys()<=source.keys():raise ValueError('New rail appeared')
    touched=Counter()
    seen=set()
    for k,spans in source.items():
        series=k[:4]+(k[5],)
        proposed=cuts.get(series,())
        if not proposed:
            if spans!=current.get(k):raise ValueError(('Other rail changed',k))
            continue
        seen.add(series)
        wanted=[]
        eps=.0081 if k[4] else .00012
        for x,y in spans:
            pos=x
            for u,v in proposed:
                if y<=u or pos>=v:continue
                if u-pos>eps:wanted.append((pos,u))
                pos=v
                if pos>=y:break
            if pos<y-eps:wanted.append((pos,y))
        actual=current.get(k,[])
        if len(wanted)!=len(actual) or any(abs(t-v)>.003 for e,j in zip(wanted,actual)for t,v in zip(e,j)):
            raise ValueError(('Execution differs from plan',k,spans,proposed,wanted,actual))
        touched['upper' if k[4]else 'wall']+=1
    if set(cuts)-seen:raise ValueError('Unused gaps')
    axes=read_turns(folder/'Deck links.csv')
    curves,raw,trace,both=combined(folder/'Drive turns.bin',axes,b)
    _,original,initial,all_hits=combined(folder/'Drive turns.bin',axes,a)
    for changed,base in ((raw,original),(trace,initial),(both,all_hits)):
        if set(changed)-set(base):raise ValueError('New candidate. Inspect the raw records.')
    issues=[]
    for pair,items in sorted(both.items()):
        for j,sta,dz,dist,p in items:
            source=b[j]
            issues.append((*pair,int(axes[pair]['node']),int(pair in raw),int(pair in trace),
                           *map(int,source[:6]),round(sta,3),round(dz,3),*coords(*p)))
    table(target/'Deck review.csv',sorted(set(issues)),'approach exit node axis rounded x y mesh leg upper side station gap_z latitude longitude')
    report={'movements':len(axes),'source':claims['before'],'observed':dict(raw=len(raw),trace=len(trace),either=len(both)),
            'expected':claims['projected'],'unchanged_slab_count':len(slabs),'matched_regions':dict(touched),
            'raw_prior':len(a),'raw_current':len(b),'unmodified_channels':len(current.keys()-set(k for k in current if k[:4]+(k[5],)in seen)),
            'new_candidates':0,'covered_junctions':claims['junctions'],'sample_paths':sum(map(len,curves.values())),
            'after_sha256':digest(after/'Parapets.bin')}
    for pair in [(230898,230899),(230898,230900),(124917,155835),(155834,155835)]:
        if pair not in initial or pair in both:raise ValueError(('Priority turn',pair))
    (target/'Deck execution.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report))

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('baseline',type=Path,help='Saved folder from StreetLevelReview with -BridgeRailInventory -PriorDeckOpenings')
    ap.add_argument('catalog',type=Path,help='DeckMovement output folder')
    ap.add_argument('target',type=Path)
    ap.add_argument('--after',type=Path,help='Check actual game exports against the original and the generated data')
    args=ap.parse_args()
    args.target.mkdir(parents=True,exist_ok=True)
    if args.after:review(args.baseline,args.after,args.catalog,args.target)
    else:plan(args.baseline,args.catalog,args.target)

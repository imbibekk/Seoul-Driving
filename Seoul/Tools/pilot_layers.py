"""Review and separate vertically stacked bridges in the current game graph.

Use the exported graph after --passages and the original OSM tag match.
No links, directions, access rules or horizontal geometry are changed.
Heights are a constrained reconstruction, not observed engineering data.
Only the offline builder uses scipy. The result does not need it.
"""
from __future__ import annotations
import argparse
from collections import defaultdict,Counter
import csv,json,struct
from pathlib import Path
import numpy as np
from pilot_bank import shelf
import shapely as g
from scipy.optimize import linprog
from scipy.sparse import coo_matrix
from connection_build import land
from pilot_rules import OUTPUT,METRO,graph,digest
from pilot_decks import level,GOAL,BASE,tile_spans

TARGET = GOAL
LIMIT = .080
MIN = 5.75

BANK_WAYS = (228476234,228476242,1384129336)


def surface(xy):return shelf(xy,land(xy))

class Profiles:
    def __init__(self,cache,original):
        n,e=graph(original)
        tags={int(k):row for k,row in json.loads((cache/'matched.json').read_bytes()).items()}
        self.tags=tags
        self.n,self.e=n,e
        self.z=n['z'].copy()
        self.a=a=n['p'][e['a']]
        self.b=b=n['p'][e['b']]
        self.L=lengths=np.linalg.norm(a-b,axis=1)
        f=e['flags']
        self.bridge=deck=((f&2)!=0)&((f&(32|64|128))==0)
        self.single=single=(e['a']<e['b'])|((f&8)>0)
        self.layers=levels={k:level(v)for k,v in tags.items() if v.get('bridge','no')!='no' and level(v)>0}
        self.valid=ok=deck&np.isin(e['way'],list(levels))
        self.layers_by_link=np.zeros(len(e),'i4')
        group=np.flatnonzero(ok)
        self.layers_by_link[group]=np.array([levels[k] for k in e['way'][group]])
        high=np.flatnonzero(deck&single)
        self.lines=ls=g.linestrings(np.stack([a[high],b[high]],axis=1))
        i,j=g.STRtree(ls).query(ls,predicate='crosses')
        one,two=high[i],high[j]
        take=(self.layers_by_link[one]>self.layers_by_link[two])&ok[two]
        self.u=u=one[take]
        self.v=v=two[take]
        self.pts=pts=g.get_coordinates(g.intersection(ls[i[take]],ls[j[take]]))
        self.w0=np.linalg.norm(pts-a[u],axis=1)/lengths[u]
        self.w1=np.linalg.norm(pts-a[v],axis=1)/lengths[v]
        self.gap=self.gaps(self.z)
        self.dot=np.abs(np.sum((b[u]-a[u])*(b[v]-a[v]),axis=1)/(lengths[u]*lengths[v]))
        self.lock=set()
        # Preserve unlabeled or equal-layer stacks. Set their tie points
        # exactly as in the previous model. A later inspection can promote them.
        unclear=(~ok[one])|(~ok[two])|(self.layers_by_link[one]==self.layers_by_link[two])
        for key in ['a','b']:self.lock.update(e[one[unclear]][key].tolist())
        # Seoul records a 38 m bridge linking Beotkkot-ro to Saemal-ro
        # over Guro station's underpass. Use uninterrupted one-way ties
        # to join the top slab smoothly. No lane or right of way is added.
        self.wings=arms=np.isin(e['way'],[252928021,440022721,1512794710,1512794711]) & ((f&234)==8)
        arms &= np.minimum(np.linalg.norm(a-[-8430.,8076.],axis=1),
                           np.linalg.norm(b-[-8430.,8076.],axis=1))<96.
        self.high=high
        self.targets=(self.gap<MIN)&(self.dot<.96)

        self.squares=self.deck_squares()

    def gaps(self,heights):
        def height(links,w):
            return heights[self.e['a'][links]]*(1.-w)+heights[self.e['b'][links]]*w
        return height(self.u,self.w0)-height(self.v,self.w1)

    def deck_squares(self):
        # Sample independent intersections across the overlapping paved
        # width. Adjacent links on the same deck carry each offset. Ignore
        # a different ramp or fork even if closer in plan view.
        e=self.e
        high=np.flatnonzero(self.valid&self.single)
        geom=g.linestrings(np.stack([self.a[high],self.b[high]],axis=1))
        tree=g.STRtree(geom)
        def plane(k,point):
            h=high[tree.query(g.Point(point),predicate='dwithin',distance=26.)]
            same=(e['way'][h]==e[k]['way'])
            return h[same]
        def section(link,offset,pt):
            tracks=[]
            for k in link:
                a=self.a[k];b=self.b[k];d=(b-a)/self.L[k]
                side=np.array([-d[1],d[0]])
                shift=offset*max(.0,e['width'][k]*.5-.75)
                start=a+side*shift;end=b+side*shift
                tracks.append((k,start,d))
            return tracks
        records=[]
        for c in np.flatnonzero(self.targets):
            x,y=self.u[c],self.v[c]
            a=plane(x,self.pts[c]);b=plane(y,self.pts[c])
            for s in [-1.,-.5,0.,.5,1.]:
                for t in [-1.,-.5,0.,.5,1.]:
                    if not s and not t:continue
                    best=None
                    for i,p,d in section(a,s,self.pts[c]):
                        for j,q,h in section(b,t,self.pts[c]):
                            det=d[0]*h[1]-d[1]*h[0]
                            if abs(det)<.27:continue
                            r=q-p
                            fi=(r[0]*h[1]-r[1]*h[0])/det
                            fj=(r[0]*d[1]-r[1]*d[0])/det
                            if not (-.5<=fi<=self.L[i]+.5 and -.5<=fj<=self.L[j]+.5):continue
                            at=p+d*fi;err=np.linalg.norm(at-self.pts[c])
                            if best is not None and best[0]<err:continue
                            best=(err,c,i,j,max(0.,min(1.,fi/self.L[i])),max(0.,min(1.,fj/self.L[j])),at)
                    if best is not None:records.append(best[1:])
        return records

    def estimated(self,results):
        def height(i,t,at,h):
            a,b=self.e['a'][i],self.e['b'][i]
            z=results[a]*(1.-t)+results[b]*t
            run=min(23.,.96*self.L[i])
            def blend(node,f):
                if abs(results[node]-self.soil[node])>=.035:return 1.
                s=min(1.,f*self.L[i]/run)
                return s*s*(3.-2.*s)
            return h+max(0.,z-h)*blend(a,t)*blend(b,1.-t)
        self.soil=surface(self.n['p'])
        rows=[]
        for c,i,j,x,y,at in self.squares:
            soil=surface(at[None,:])[0]
            rows.append((c,i,j,height(i,x,at,soil)-height(j,y,at,soil)))
        return rows

    def fit(self,forbid=(), slope=LIMIT):
        n,e=self.n,self.e
        m=len(e)
        near=np.zeros(len(n),dtype=bool)
        for point in self.pts[self.targets]:
            near|=((n['p'][:,0]-point[0])**2+(n['p'][:,1]-point[1])**2<328.**2)
        permitted=self.valid|self.wings
        freeze=(n['signal']>=0)|~near
        freeze[list(self.lock)]=True
        for key in ['a','b']:
            freeze[e[key][~permitted]]=True
            if len(forbid):freeze[e[key][list(forbid)]]=True
        movable=np.flatnonzero(~freeze)
        movable.sort()
        index={int(q):i for i,q in enumerate(movable)}
        links=np.flatnonzero(~freeze[e['a']]|~freeze[e['b']])
        count=len(movable)
        bounds=[];cost=[]
        terrain=surface(n['p'][movable])
        def variable(low,high,price):
            ix=len(cost)
            cost.append(price)
            bounds.append((low,high))
            return ix
        def elbow(arc,fraction):
            return [(int(e['a'][arc]),1.-fraction),(int(e['b'][arc]),fraction)]
        def mix(forms):
            return [(index[k],a*w) for a,q,f in forms for k,w in elbow(q,f) if k in index]
        ri=[];ci=[];values=[];rhs=[]
        def rule(coeffs,limit):
            if not coeffs and limit>=0.:return
            for col,val in coeffs:
                ri.append(len(rhs));ci.append(col);values.append(val)
            rhs.append(limit)
        egress=terrain<land(n['p'][movable])-.01
        wings=np.flatnonzero(self.wings)
        approach=set(e['a'][wings]) | set(e['b'][wings])
        other=np.flatnonzero(~np.isin(e['way'],BANK_WAYS))
        elsewhere=set(e['a'][other]) | set(e['b'][other])
        for j,k in enumerate(movable):
            # A landing at ground level stays there. Elsewhere keep at
            # least the inherited clearance or one slab above terrain.
            air=float(self.z[k]-terrain[j])
            if air<.015 or k in approach:variable(0.,7.,0.)
            else:variable(max(-19.0 if egress[j] and k not in elsewhere else -12.,min(0.,1.6-air)),9.,0.)
        for j in range(count):
            q=variable(0.,None,1.4)
            rule([(j,1),(q,-1)],0.)
            rule([(j,-1),(q,-1)],0.)
            excess=variable(0.,None,3.6)
            rule([(q,1),(excess,-1.)],5.6)
        incident=defaultdict(set)
        for k in links:
            if not self.single[k]:continue
            a=int(e[k]['a']);b=int(e[k]['b'])
            delta=self.z[b]-self.z[a];length=self.L[k]
            incident[a].add((b,k));incident[b].add((a,k))
            cap=max(abs(delta),slope*length)
            # Minimise steep approaches even if the hard slope cap allows.
            q=variable(0.,None,3.4)
            for d in (1.,-1.):
                terms=mix([(d,k,1.),(-d,k,0.)])
                rule(terms,cap-d*delta)
                rule(terms+[(q,-1.)],max(.042*length,abs(delta))-d*delta)
            L=max(1,int(np.ceil(length/6.)))
            samples=np.linspace(0.,1.,L+1)
            at=surface(self.a[k]+samples[:,None]*(self.b[k]-self.a[k]))
            for t,ground in zip(samples,at):
                room=self.z[a]+t*delta-ground
                rule(mix([(-1.,k,t)]),max(0.,room-1.55))
        for k,pairs in incident.items():
            if len(pairs)!=2:continue
            (a,i),(b,j)=sorted(pairs)
            la,lb=max(self.L[i],1.),max(self.L[j],1.)
            if (n['p'][a]-n['p'][k])@(n['p'][b]-n['p'][k])>-.78*la*lb:continue
            factor=2.*la*lb/(la+lb)
            terms=[(a,factor/la),(b,factor/lb),(k,-2.)]
            c=sum(self.z[h]*w for h,w in terms)
            q=variable(0.,None,9.)
            for d in (1.,-1.):
                rule([(index[h],w*d) for h,w in terms if h in index]+[(q,-1.)],abs(c)-c*d)
        # Protect earlier bridge-over-road and tunnel fits, including
        # approaches with no bridge tag on the lower side of a crossing.
        ground=np.flatnonzero(self.single&~self.bridge)
        other=g.linestrings(np.stack([self.a[ground],self.b[ground]],axis=1))
        active=np.asarray([k for k in links if self.single[k]],dtype=int)
        decks=g.linestrings(np.stack([self.a[active],self.b[active]],axis=1))
        s,t=g.STRtree(other).query(decks,predicate='crosses')
        points=g.get_coordinates(g.intersection(decks[s],other[t]))
        for i,j,xy in zip(active[s],ground[t],points):
            w=np.linalg.norm(xy-self.a[i])/self.L[i]
            # Keep the original level at these ground crossings or raise it.
            current=(1.-w)*self.z[e['a'][i]]+w*self.z[e['b'][i]]
            h=surface(xy.reshape(1,2))[0]
            rule(mix([(-1.,i,w)]),max(0.,current-h-6.5))
        loss=[]
        for c,(x,y) in enumerate(zip(self.u,self.v)):
            gap=self.gap[c]
            top,under=self.w0[c],self.w1[c]
            shift=mix([(-1.,x,top),(1.,y,under)])
            rule(shift,max(0.,gap-TARGET))
            if not self.targets[c] or not shift:continue
            below=variable(0.,None,5.e4)
            zero=variable(0.,None,1.e4)
            loss.append(below)
            rule(shift+[(below,-1.)],gap-TARGET)
            rule(shift+[(zero,-1.)],gap-3.6)
        for c,x,y,top,under,at in self.squares:
            # Preserve clearance across lateral traffic lanes as well.
            delta=0.
            for t,k,w in [(1.,x,top),(-1.,y,under)]:
                delta+=t*((1.-w)*self.z[e['a'][k]]+w*self.z[e['b'][k]])
            shift=mix([(-1.,x,top),(1.,y,under)])
            if not shift:continue
            short=variable(0.,None,250.)
            rule(shift+[(short,-1.)],delta-5.9)
        matrix=coo_matrix((values,(ri,ci)),shape=(len(rhs),len(cost))).tocsr()
        fit=linprog(cost,A_ub=matrix,b_ub=rhs,bounds=bounds,method='highs')
        if not fit.success:raise ValueError(fit.message)
        result=self.z.copy()
        delta=fit.x[:count]
        delta[abs(delta)<.001]=0.
        result[movable]+=delta
        self.movable=movable
        return result


def engine_profile(P,fitted):
    # Classify an endpoint as changed only if the value actually written
    # to the engine differs. Retain original precision at untouched nodes.
    e=P.e
    result=P.z.copy()
    adjusted=np.flatnonzero(P.z!=fitted)
    result[adjusted]=fitted[adjusted].astype('<f4')
    moved=result!=P.z
    P.affected=np.flatnonzero(moved[e['a']]|moved[e['b']])
    return np.flatnonzero(moved),result


def check_for_engine(P,changed,result,spans):
    """Mirror the engine's exact binary ranges and materialized float32 values."""
    n,e=P.n,P.e
    affected=P.affected
    if (not 0<len(changed)<=15000 or not 0<len(affected)<=30000 or
        not 0<len(spans)<=60000 or not 0<sum(P.targets)<=3000):
        raise ValueError('Bridge overlay outside engine capacity')
    shift=result-P.z
    if (not np.isfinite(result[changed]).all() or np.any(n['signal'][changed]>=0) or
        np.any(shift[changed]<=-19.01) or np.any(shift[changed]>=9.01) or np.any(shift[changed]==0)):
        raise ValueError('Invalid crossing vertex')
    actual=np.flatnonzero((shift[e['a']]!=0)|(shift[e['b']]!=0))
    if not np.array_equal(affected,actual):
        raise ValueError('Missing incident edge')
    for k in affected:
        edge=e[k]
        if not (P.valid[k] or P.wings[k]) or edge['flags']&(32|64|128):
            raise ValueError('Unverified bridge connection')
        for node in (edge['a'],edge['b']):
            if shift[node]<-12.01 and edge['way'] not in BANK_WAYS:
                raise ValueError('Outside abutment')
            if not (edge['flags']&2) and not -.001<=shift[node]<=7.01:
                raise ValueError('Guro approach height')
    keys=set()
    assigned=set()
    for x,y,i,j,k in spans:
        if (not -60<=x<=60 or not -60<=y<=60 or not 0<=i<20000 or
                not 1<=j<100000 or (x,y,i,j) in keys or not -len(e)<=k<len(e)):
            raise ValueError('Invalid deck renderer binding')
        keys.add((x,y,i,j))
        assigned.add(k if k>=0 else -k-1)
    if assigned!=set(affected):
        raise ValueError('Incomplete rendering directions')
    for c in np.flatnonzero(P.targets):
        i=int(P.u[c])
        j=int(P.v[c])
        t,s=struct.unpack('<2f',struct.pack('<2f',P.w0[c],P.w1[c]))
        def at(k,q):
            a,b=e[k]['a'],e[k]['b']
            return (result[a]*(1.-q)+result[b]*q,n['p'][a]*(1.-q)+n['p'][b]*q)
        top,p=at(i,t)
        lower,q=at(j,s)
        if (not 0<t<1 or not 0<s<1 or not (i in assigned or j in assigned) or
            not top-lower>=6.096 or np.linalg.norm(p-q)>.04):
            raise ValueError(f'Rounded deck separation fails at crossing {i},{j}')


def build(cache,original,atlas,out=None):
    P=Profiles(cache,original)
    n,e=P.n,P.e
    if not np.any(P.targets):raise ValueError('No stacked bridge pairs to reconstruct')
    changed,result=engine_profile(P,P.fit())
    spans,missing=tile_spans(atlas,n,e,P.affected)
    if missing:raise ValueError(f'Missing renderer bindings {sorted(missing)[:6]}')
    lo=e['a'][P.affected];hi=e['b'][P.affected]
    cap=np.maximum(P.L[P.affected]*LIMIT,abs(P.z[lo]-P.z[hi]))
    if np.any(abs(result[lo]-result[hi])>cap+.002):raise ValueError('Steep transition')
    check_for_engine(P,changed,result,spans)
    gaps=P.gaps(result)
    if np.any(gaps<np.minimum(P.gap,TARGET)-.003) or np.any(gaps[P.targets]<TARGET-.003):
        raise ValueError('Unresolved crossing')
    width=P.estimated(result)
    if {c for c,i,j,s in width}!=set(np.flatnonzero(P.targets)):
        raise ValueError('A bridge target has no usable lateral samples')
    if min(s for c,i,j,s in width)<MIN:raise ValueError('Check grade at edge of lane')
    # Confirm the ground fit meets only the five mapped elevated ways.
    affected=set()
    for j in np.flatnonzero((np.minimum(P.a[:,0],P.b[:,0])<=-1650)&
            (np.maximum(P.a[:,0],P.b[:,0])>=-1990)&(np.minimum(P.a[:,1],P.b[:,1])<=6760)&
            (np.maximum(P.a[:,1],P.b[:,1])>=6530)):
        step=P.b[j]-P.a[j]
        side=np.array([-step[1],step[0]])/P.L[j]
        u=np.linspace(0.,1.,int(P.L[j])+2)
        width_m=e[j]['width']
        at=P.a[j]+u[:,None]*step
        xy=(at[:,None,:]+np.linspace(-.5,.5,11)[None,:,None]*width_m*side).reshape(-1,2)
        if np.min(surface(xy)-land(xy))<-.002:affected.add(int(e[j]['way']))
    if affected!={65370689,65370729,228476234,1384129336,228476242}:
        raise ValueError('Recheck riverbank coverage')
    # Final differences for already documented deck-over-ground sites.
    prior=[]
    for r in csv.DictReader((OUTPUT/'Decks.csv').open(encoding='utf-8-sig')):
        k=int(r['upper'])
        xy=np.array([float(r['east']),float(r['south'])])
        t=float(np.clip(np.linalg.norm(P.a[k]-xy)/P.L[k],0.,1.))
        delta=sum((result[j]-P.z[j])*f for j,f in ((e[k]['a'],1.-t),(e[k]['b'],t)))
        if abs(delta)<.001:continue
        old=float(r['modeled_m'])
        if old+delta<min(old,MIN)-.003:raise ValueError('Narrowed ground crossing')
        prior.append(dict(upper=k,lower=int(r['lower']),before_m=old,model_m=round(old+delta,3)))
    layers=bytearray(struct.pack('<7I',0x31594c50,len(n),len(e),len(changed),len(P.affected),len(spans),int(sum(P.targets))))
    for j in changed:layers.extend(struct.pack('<i4f',j,*n['p'][j],P.z[j],result[j]))
    for k in P.affected:
        link=e[k]
        layers.extend(struct.pack('<iiiQ',k,link['a'],link['b'],link['way']))
    for row in spans:layers.extend(struct.pack('<5i',*row))
    # Record an opposite arc only when way id and both end vertices
    # match, so an adjacent deck never inherits this crossing.
    directed=defaultdict(list)
    for k in np.flatnonzero(P.valid):
        ii=e[k]
        directed[(int(ii['way']),int(ii['a']),int(ii['b']))].append(int(k))
    pairs=[]
    for c,(upper,lower) in enumerate(zip(P.u,P.v)):
        a,b=int(e[upper]['way']),int(e[lower]['way'])
        record=dict(upper=int(upper),lower=int(lower),upper_way=a,lower_way=b,
            upper_name=P.tags[a].get('name',''),lower_name=P.tags[b].get('name',''),
            high=P.layers[a],low=P.layers[b],east=round(P.pts[c][0],3),south=round(P.pts[c][1],3),
            before_m=round(float(P.gap[c]),3),model_m=round(float(gaps[c]),3),reviewed=bool(P.targets[c]))
        for key,k in (('upper',upper),('lower',lower)):
            link=e[k]
            record[key+'_edges']=sorted({int(k),*directed[(int(link['way']),int(link['b']),int(link['a']))]})
        if P.targets[c]:
            samples=[s for j,i,k,s in width if j==c]
            record.update(samples=len(samples),min_sample_m=round(float(min(samples)),3))
            layers.extend(struct.pack('<ii2fii',upper,lower,P.w0[c],P.w1[c],P.layers[a],P.layers[b]))
        pairs.append(record)
    area=out or OUTPUT
    area.mkdir(exist_ok=True,parents=True)
    from pilot_publish import staged
    from pilot_layer_records import verify
    # Even scratch output is validated against the real surface ledger.
    if out:
        from contextlib import nullcontext
        output=nullcontext((out,out))
    else:
        output=staged(area,METRO,['BridgePairs.json'],['PilotLayers.bin'],['Decks.csv'])
    with output as (data,where):
        payload=where/'PilotLayers.bin'
        payload.write_bytes(layers)
        import scipy
        meta=dict(method='Positive bridge levels on both intersecting OSM ways. Surface heights are modeled. Layer numbers describe order only. Keep the existing surface ties. No inferred transport access.',
            source='https://www.openstreetmap.org/copyright',aerial='https://www.vworld.kr/',guro='https://news.seoul.go.kr/citybuild/archives/201587',
            bridges='https://news.seoul.go.kr/safe/archives/29950',model='LP on vertex elevations with pinned ground, grade and deck crossing constraints. Local DEM bank fit under Olympic-daero beside Hangang Bridge. Width checks use offset paths on the same pair of ways.',
            upstream_graph=digest(original/'graph.bin'),tags=digest(cache/'matched.json'),atlas=digest(atlas),
            binary=digest(payload),surface=digest(OUTPUT/'Decks.csv'),optimizer='scipy '+scipy.__version__,
            ground=sorted(affected),max_grade=LIMIT,vertices=len(changed),edges=len(P.affected),bindings=len(spans),
            ends=len(np.intersect1d(np.flatnonzero(P.wings),P.affected)),target_m=TARGET,
            tested=len(pairs),reviewed=int(sum(P.targets)),samples=len(width),minimum_m=round(float(min(s for c,i,j,s in width)),3),
            prior=prior,pairs=pairs)
        (data/'BridgePairs.json').write_text(json.dumps(meta,indent=1,ensure_ascii=False)+'\n')
        verify(data,binary=payload,surface=OUTPUT/'Decks.csv')
    print(len(pairs),'pairs,',meta['reviewed'],'corrected,',len(width),'lateral checks, minimum',meta['minimum_m'],'m. Links',meta['edges'])

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('cache',type=Path)
    p.add_argument('original',type=Path,help='directory of --passages graph before lane widths')
    p.add_argument('atlas',type=Path,help='roads.jsonl')
    p.add_argument('--scratch',type=Path)
    args=p.parse_args()
    build(args.cache,args.original,args.atlas,args.scratch)


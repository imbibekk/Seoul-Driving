"""Verify paired line measurements and replay the street edits byte-for-byte."""
import hashlib
import struct
from pilot_records import rows,load,sha

BASIS='Seoul paired margins, centre line and VWorld visual check'


MERGE=dict(tile='-5_3',index=117,first=1,last=2,way=620357094,old=1,target=3,flags=28,
           width_m=3.2,estimated_width_m=9.6,road='서강로',osm_lanes=None,
           basis='ITS 1130010400 through lanes beside 1130042400, VWorld visual check',
           arcs=[[190754,93716,94151],[191447,94151,93276]],edges=[190754,191447])


DONGNAM_PAIRS=((370546,370548),(370549,370550),(370551,370553),(370554,370555),(370556,370557),
               (370558,370559),(370560,370561),(370562,370563),(370564,370565),(370566,370567),
               (370568,370570),(370571,370450),(370451,370439))
DONGNAM_NODES=(*range(184594,184606),184501,184491)
DONGNAM_ARCS=[[k,a,b] for (i,j),v,w in zip(DONGNAM_PAIRS,DONGNAM_NODES[:-1],DONGNAM_NODES[1:],strict=True)
              for k,a,b in ((i,v,w),(j,w,v))]
DONGNAM=dict(tile='15_0',index=32,first=1,last=13,way=901451823,old=2,target=4,flags=20,
             width_m=6.4,estimated_width_m=13.8,road='동남로',osm_lanes=None,
             basis='Dongnam-ro through lanes at Godeok. MOCT_LINK approaches, VWorld and adjoining tile',
             arcs=DONGNAM_ARCS,edges=[r[0] for r in DONGNAM_ARCS])


def dongnam_bytes():
    return section_bytes(dict(DONGNAM,observations=[dict(arcs=DONGNAM_ARCS)]))


def before_dongnam(book,raw):
    review=book.get('dongnam')
    if not review:
        return raw,book
    if (not book.get('parallel',{}).get('national') or not book.get('selected') or
        book['selected'][-1]!=DONGNAM or not raw.endswith(dongnam_bytes()) or
        len(review['comparisons'])!=6 or review['source']!=book['parallel']['national'] or
        {r['id'] for r in review['comparisons']}!={'1240231700','1240231701','1240232300','1240232400','1240232401','1240231800'} or
        any(r['lanes']!=2 or r['name']!='-' or r['limit']!=40 for r in review['comparisons']) or
        set(review['crossings'])!={'06-0000055883','06-0000055884','06-0000055885'} or
        not 406.5<review['length_m']<406.7 or not review['imagery']):
        raise ValueError('Invalid Dongnam-ro lane evidence')
    old=bytearray(raw[:-len(dongnam_bytes())])
    prior=dict(book,links=book['links']-26,sections=book['sections']-1,selected=book['selected'][:-1])
    struct.pack_into('<2I',old,8,prior['sections'],prior['links'])
    if hashlib.sha256(old).hexdigest()!=review['previous']:
        raise ValueError('Merge data replaced while measuring Dongnam-ro')
    return old,prior


def merge_bytes():
    section=dict(MERGE,observations=[dict(arcs=MERGE['arcs'])])
    return section_bytes(section)


def original_widths(book,raw,review):
    audit=book.get('parallel')
    if audit is None:
        return raw
    sites=audit['cases']
    decisions=[s for s in sites if s['decision']=='restore']
    check=audit['surveyed']
    if (audit['checked']!=105 or len(sites)!=7 or sum(s['used'] for s in sites)!=audit['scoped'] or
        len(decisions)!=1 or decisions[0]['way']!=620357094 or decisions[0]['initial']!=['1130042400'] or
        check['links']!={'1130010400':3,'1130042400':1,'1130044500':4} or
        len(check['main_m'])!=9 or max(check['main_m'])>1.8 or min(check['ramp_m'][:4])<4. or
        abs(check['length_m']-48.8)>.05 or book['selected'][-1]!=MERGE or
        not raw.endswith(merge_bytes()) or audit['previous']!=review['binary']):
        raise ValueError('Unverified bridge merge')
    prior=bytearray(raw[:-len(merge_bytes())])
    struct.pack_into('<2I',prior,8,book['sections']-1,book['links']-2)
    if hashlib.sha256(prior).hexdigest()!=audit['previous']:
        raise ValueError('Overwritten road sections at merge')
    return prior


def section_bytes(r):
    x,y=map(int,r['tile'].split('_'))
    arcs=[arc for obs in r['observations'] for arc in obs['arcs']]
    b=bytearray(struct.pack('<iiiiiQiiiffi',x,y,r['index'],r['first'],r['last'],r['way'],
                            r['old'],r['target'],int(bool(r['flags']&8)),r['width_m'],
                            r['estimated_width_m'],len(arcs)))
    for arc in arcs:b.extend(struct.pack('<3i',*arc))
    return b


def verify(data):
    path=data/'NarrowStreets.json'
    book=load(data/'Restriping.json')
    folder=data.parents[1]/'Content/Metro'
    binary=folder/'PilotLanes.bin'
    report=load(path)
    if (book['width_review']!=sha(path) or book['after_sha']!=sha(binary) or
            report['lines']!=sha(data/'CurrentLines.csv') or
            report['archive']!=book['atlas']):
        raise ValueError('Stale lane measurements')
    chosen=[r for r in book['selected'] if r['basis']==BASIS]
    if not chosen or len(chosen)!=len(report['sections']):
        raise ValueError('Missing through lane checks')
    raw=binary.read_bytes()
    tag,links,count,arcs=struct.unpack_from('<4I',raw)
    if tag!=0x324e4c50 or count!=book['sections'] or arcs!=book['links']:
        raise ValueError('Wrong lane table')
    from pilot_uicheon_records import previous
    book,raw=previous(data,book,raw)
    raw,prior_book=before_dongnam(book,raw)
    raw=original_widths(prior_book,raw,report)
    if hashlib.sha256(raw).hexdigest()!=report['binary']:
        raise ValueError('Mismatched measured road sections')
    tag,links,count,arcs=struct.unpack_from('<4I',raw)
    touched={}
    marks={}
    suffix=bytearray()
    for old,r in zip(chosen,report['sections'],strict=True):
        if (any(old[key]!=r[key]for key in old) or r['old'] not in (3,4) or r['target']!=2 or
                r['flags']&11 or not r['images'] or not r['note'] or r['osm_lanes'] not in (None,'2') or
                r['estimated_width_m']!=6.4 or r['width_m']<9. or
                len(r['observations'])!=r['last']-r['first']+1 or not r['observations']):
            raise ValueError('Unexpected lane evidence')
        paired,total,extra=0,0,0
        edges=[]
        last=None
        for j,obs in enumerate(r['observations'],r['first']):
            num=obs['cells']
            if (obs['segment']!=j or num<1 or not -0.00011<num*1.5-obs['length_m']<1.50011 or
                    len(obs['arcs'])!=2):
                raise ValueError('Invalid through lane interval')
            (k,a,b),(q,d,c)=obs['arcs']
            if (min(a,b,k,q)<0 or k==q or a==b or (a,b)!=(c,d) or
                    k in touched or q in touched or last is not None and a!=last):
                raise ValueError('Invalid opposing directions')
            last=b
            edges.extend([k,q])
            touched[k]=touched[q]=r
            extra+=len(obs['separators'])
            if not set(obs['separators'])<=set(range(num)):
                raise ValueError('Unknown extra strip')
            total+=num
            seen=set()
            for pos,cut in obs['paired']:
                if pos in seen or not 0<=pos<num or len(cut)!=3:
                    raise ValueError('Duplicate or missing measurement')
                seen.add(pos)
                mid,left,right=cut
                m=mid[0]
                if (mid[1]!=1 or abs(m)>4.851 or left[1] not in (7,9,10) or right[1] not in (7,9,10) or
                        not 2.499<m-left[0]<4.951 or not 2.499<right[0]-m<4.951 or
                        abs(left[0]+right[0]-2*m)>.861 or len({v[3] for v in cut})!=3):
                    raise ValueError('Unverified cross section')
                for _,kind,style,shape in cut:
                    if marks.setdefault(shape,kind)!=kind:
                        raise ValueError('Incompatible marking references')
                paired+=1
        if edges!=r['edges'] or paired<5 or paired<.28*total or extra>.33*total:
            raise ValueError('Insufficient bilateral evidence on '+r['road'])
        suffix.extend(section_bytes(r))
    if not raw.endswith(suffix):
        raise ValueError('Lane geometry differs from paired markings')
    prior=bytearray(raw[:-len(suffix)])
    struct.pack_into('<2I',prior,8,count-len(chosen),arcs-len(touched))
    if hashlib.sha256(prior).hexdigest()!=report['previous']:
        raise ValueError('Previous lane changes overwritten')
    for m in rows(data/'CurrentLines.csv'):
        x=marks.pop(int(m['shape']),None)
        if x is not None and (int(m['kind'])!=x or m['status'] not in ('consistent','length_check')):
            raise ValueError('Invalid municipal margin')
    if marks:raise ValueError('Missing municipal lines')
    return touched


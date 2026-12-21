"""Replay the measured Uicheon-ro lane and tile changes without GIS dependencies."""
import hashlib
import math
import statistics
import struct

from pilot_records import sha

WAY=519597813
ARCS=[[491610,244008,244009],[491611,244009,244008],
      [491612,244009,244010],[491613,244010,244009],
      [491614,244010,243172],[489535,243172,244010]]
WIDTH=12.16
CURRENT=dict(tile='4_-8',index=296,first=17,last=19,way=WAY,old=2,target=4,flags=20,
             width_m=6.4,estimated_width_m=WIDTH,road='우이천로',osm_lanes='4',
             basis='Uicheon-ro approach. Opposing national links, A058_L and OSM',
             arcs=ARCS,edges=[a[0] for a in ARCS])
MOVES=((244008,.72),(244009,2.20),(244010,1.15))
SHAPES=(101768,101769,101607)
REGISTER=('11-0000307744','11-0000307745','11-0000307743')
FILE='PilotUicheon.bin'


def lane_bytes():
    from pilot_width_records import section_bytes
    return section_bytes(dict(CURRENT,observations=[dict(arcs=ARCS)]))


def alignment(entries):
    # Exact offsets point to the same original vertices in the road tile
    # and navigation graph. The common loader also verifies original bytes.
    mesh,network=[],[]
    def change(dest,pos,old,new):
        if not abs(old-new)<2.5 or old==new:
            raise ValueError('Invalid centreline displacement')
        dest.append(struct.pack('<iff',pos,old,new))
    for i,((k,shift),row) in enumerate(zip(MOVES,entries,strict=True)):
        before,after=row['before'],row['after']
        if (row['node']!=k or row['mesh']!=[[WAY,'4_-8',296,16+i,430628+12*i]] or
                not abs(math.dist(before,after)-shift)<.001 or len(before)!=2 or len(after)!=2 or
                after[0]<=before[0] or after[1]>=before[1] or len(row['building_clearance_m'])!=2 or
                any(min(v)<20 for v in row['building_clearance_m']) or not abs(row['new_z']-row['old_z'])<.04):
            raise ValueError('Invalid paired road and tile correction')
        for a in range(2):
            change(mesh,430628+12*i+4*a,before[a],after[a])
            change(network,16+20*k+4*a,before[a],after[a])
        change(network,24+20*k,row['old_z'],row['new_z'])
    return (struct.pack('<3i',0x31474c41,2,len(mesh)+len(network))+
            struct.pack('<32si',b'4_-8.bin',len(mesh))+b''.join(mesh)+
            struct.pack('<32si',b'lanes.bin',len(network))+b''.join(network))


def check(data,book,metro):
    r=book['uicheon']
    path=metro/FILE
    if (r['national']!=book['parallel']['national'] or r['register']!=sha(data/'CurrentLines.csv') or
            list(REGISTER)!=r['codes'] or list(SHAPES)!=r['shapes'] or r['aerial_tile']!='19/447147/202891' or
            not 77.84<r['original_m']<77.89 or r['binary']!=sha(path) or
            path.read_bytes()!=alignment(r['updates'])):
        raise ValueError('Missing Uicheon-ro alignment evidence')
    widths=[]
    for segment,(record,edge,cells,matched,marked) in enumerate(zip(
            r['links'],(491610,491612,491614),(17,24,18),(17,24,17),(16,6,0),strict=True)):
        pairs=record['pairs']
        marks=record['paint']
        if (record['edge']!=edge or record['cells']!=cells or len(pairs)!=matched or
                [c[0] for c in pairs]!=list(range(matched)) or len(marks)!=marked or
                len({v[0] for v in marks})!=marked):
            raise ValueError('Wrong span of paired ITS observations')
        for q,a,n,h,b,m,l in pairs:
            if (a!='1090001004' or b!='1090000904' or n!=2 or m!=2 or
                    not 11.85<h-l<12.25 or not 2.20<(h+l)*.5<3.05):
                raise ValueError('Inconsistent opposing national directions')
        for j,left,centre,right in marks:
            if (not 0<=j<matched or not 5.9<centre-left<6.4 or not 5.9<right-centre<6.4 or
                    not abs(centre-(pairs[j][3]+pairs[j][6])*.5)<.24):
                raise ValueError('Paint and national directions disagree on the divider')
            widths.append(right-left)
    if abs(statistics.median(widths)-WIDTH)>.03:
        raise ValueError('Recheck the width of Uicheon-ro')
    return r


def previous(data,book,raw):
    if 'uicheon' not in book:
        return book,raw
    review=check(data,book,data.parents[1]/'Content/Metro')
    suffix=lane_bytes()
    if book['selected'][-1]!=CURRENT or not raw.endswith(suffix):
        raise ValueError('Invalid paired width change')
    old=bytearray(raw[:-len(suffix)])
    prior=dict(book,sections=book['sections']-1,links=book['links']-6,selected=book['selected'][:-1])
    prior['bases']=dict(book['bases'])
    if prior['bases'].pop(CURRENT['basis'],None)!=1:
        raise ValueError('Missing Uicheon-ro width basis')
    del prior['uicheon']
    prior['after_sha']=review['previous']
    struct.pack_into('<2I',old,8,prior['sections'],prior['links'])
    if hashlib.sha256(old).hexdigest()!=review['previous']:
        raise ValueError('Uicheon-ro needs the post-Dongnam graph')
    return prior,old


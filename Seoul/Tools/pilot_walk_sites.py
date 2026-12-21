"""Verify and bind the older sidewalk database to Seoul's signalized crossings."""
from pathlib import Path
import math
import struct
import re

from pilot_publish import staged

from pilot_records import rows


def decisions(data):
    records=list(rows(data.parent/'Footways/CrossingDecisions.csv'))
    schema=(data.parents[1]/'Source/Seoul/Public/CityConnections.inl').read_text()
    limit=re.search(r'constexpr int crossingRecordCount\s*=\s*(\d+);',schema)
    if not limit or len(records)!=int(limit[1]):
        raise ValueError('Crossing register does not match the game build')
    return records


def eligible(data):
    city=data.parents[1]/'Content/Metro'
    bank=(city/'Footways/Banks.bin').read_bytes()
    raw=(city/'crossings.bin').read_bytes()
    magic,n=struct.unpack_from('<II',raw)
    if magic!=0x53435731 or len(raw)!=8+n*36 or struct.unpack_from('<2I',bank)!=(0x46424B31,n):
        raise ValueError('Crossing database changed')
    directory=data.parent/'Footways'
    choices=decisions(data)
    assignments=list(rows(directory/'CrossingAssignments.csv'))
    by_id={int(r['id']):r for r in assignments}
    source={(r['tile'],r['pin'],r['register']):i for i,r in enumerate(choices)}
    if len(source)!=len(choices) or len(by_id)!=len(assignments):
        raise ValueError('Incomplete or ambiguous crossing assignments')
    for j in range(n):
        enabled=struct.unpack_from('<i',bank,12+12*j)[0]
        x,y,nx,ny,h,d,_,_,light=struct.unpack_from('<9f',raw,8+36*j)
        if enabled not in (0,1) or not math.isfinite(light):
            raise ValueError('Invalid crossing state')
        if not enabled or light<=1.5:
            continue
        if j not in by_id:
            raise ValueError(f'Missing assignment for active legacy crossing {j}')
        a=by_id[j]
        index=source[a['tile'],a['pin'],a['register']]
        ref=choices[index]
        # A projected pin locates the crossing, not its painted width.
        # Require corroboration and the same crossing at the packed position.
        if (ref['match']!='both' or ref['signal']!='2' or ref['source'] not in
                ('district pin','city pin','registered','A004_A') or
                math.hypot(float(ref['east'])-x,float(ref['south'])-y)>.02 or
                abs(float(ref['length'])-2*h)>.02 or
                abs(nx*float(ref['dx'])+ny*float(ref['dy']))>.004):
            continue
        width=float(ref['width'])
        if (not all(math.isfinite(q) for q in (x,y,nx,ny,h,d,width)) or
            abs(nx*nx+ny*ny-1)>.001 or not 2.4<=h<d<=13 or
            abs(width-3.12)>=.001 or
            not all(math.isfinite(float(ref[q])) for q in ('east','south','dx','dy','length'))):
            raise ValueError(f'Unsupported legacy crossing dimensions at {j}')
        yield j,index,x,y,nx,ny,h,width


def packed(data):
    records=list(eligible(data))
    if not records or len({r[1] for r in records})!=len(records):
        raise ValueError('No unique walk references')
    raw=bytearray(struct.pack('<II',0x31575150,len(records)))
    for row in records:
        raw.extend(struct.pack('<ii6f',*row))
    return raw


def paired(data):
    """Link a surveyed zebra to an estimated vehicle hold from the exact same record."""
    from pilot_crossbar_records import verify
    bank=(data.parents[1]/'Content/Metro/Footways/Banks.bin').read_bytes()
    magic,prior,count=struct.unpack_from('<III',bank)
    if magic!=0x46424B31 or len(bank)!=12+12*prior+40*count:
        raise ValueError('Crossing database changed')
    directory=data.parent/'Footways'
    pins=decisions(data)
    key=lambda r:(r['tile'],r['pin'],r['register'])
    index={}
    for row in rows(directory/'CrossingAssignments.csv'):
        if key(row) in index:
            raise ValueError('Duplicate crosswalk assignment')
        index[key(row)]=int(row['id'])
    old=(data.parents[1]/'Content/Metro/crossings.bin').read_bytes()
    if struct.unpack_from('<II',old)!=(0x53435731,prior) or len(old)!=8+36*prior:
        raise ValueError('Original road crossings changed')
    result={}
    for edge,hold in verify(data).items():
        record=hold['record']
        ref=pins[record]
        site=index.get(key(ref),-1)
        if (not 0<=site<prior+count or ref['source'] not in ('A004_A','registered') or
            ref['signal']!='2' or ref['match']!='both'):
            continue
        if site<prior:
            # The older bank clips a crossing to its simulated curbs.
            # Only pair its timer when the two registers name this
            # exact crossing, the approach has the identical hold, and
            # the line people walk lies within the registered paint.
            x,y,nx,ny,h,depth,_,_,light=struct.unpack_from('<9f',old,8+36*site)
            active=struct.unpack_from('<i',bank,12+12*site)[0]
            if active!=1 or light<=1.5:
                continue
            dx,dy=float(ref['dx']),float(ref['dy'])
            ex,ey=x-float(ref['east']),y-float(ref['south'])
            across=abs(ex*dy-ey*dx)+h*abs(nx*dx+ny*dy)
            along=abs(ex*dx+ey*dy)
            length,paint=float(ref['length']),float(ref['width'])
            if (not all(map(math.isfinite,(x,y,nx,ny,h,depth,light,dx,dy,ex,ey,length,paint))) or
                abs(nx*nx+ny*ny-1)>.001 or abs(dx*dx+dy*dy-1)>.001 or
                not 2.4<=h<depth<=13 or not 2.4<=paint<=11.5 or not 4.8<=length<=54 or
                abs(nx*dx+ny*dy)>.12 or along>length*.5 or across+.35>paint*.5 or
                math.hypot(ex,ey)>4. or site in result):
                raise ValueError(f'Review displaced registered crossing {site}')
            result[site]=(record,edge,hold['signal'],x,y,nx,ny,h,struct.unpack('<f',struct.pack('<f',3.12))[0])
            continue
        x,y,nx,ny,h,_,_,_,light,width=struct.unpack_from('<10f',bank,12+12*prior+40*(site-prior))
        if light<=1.5:
            continue
        if (not all(math.isfinite(q) for q in (x,y,nx,ny,h,light,width)) or
            not all(math.isfinite(float(ref[q])) for q in ('east','south','dx','dy','length','width')) or
            abs(nx*nx+ny*ny-1)>.001 or not 2.4<=h<=26 or not 3.1<=width<=11.5 or
            math.hypot(x-float(ref['east']),y-float(ref['south']))>.005 or
            abs(nx*float(ref['dx'])+ny*float(ref['dy']))>.003 or
            abs(2*h-float(ref['length']))>.002 or abs(width-float(ref['width']))>.002 or
            site in result):
            raise ValueError('Walk assignment is stale or duplicated')
        result[site]=(record,edge,hold['signal'],x,y,nx,ny,h,width)
    return result


def links(records):
    if not records or len({r[0] for r in records.values()})!=len(records):
        raise ValueError('Missing or ambiguous crossing records')
    out=bytearray(struct.pack('<II',0x314c5750,len(records)))
    for site,row in sorted(records.items()):
        out.extend(struct.pack('<4i6f',site,*row))
    return out


def validate_graph(data,cache,records):
    """Prove every linked approach against the build graph before writing.
    In this revision activeLink excludes only superseded bridge links.
    All bridges are excluded below, as in WalkAssignment::bind.
    """
    from pilot_rules import graph,digest
    from pilot_records import load
    city=data.parents[1]/'Content/Metro'
    if digest(cache/'graph.bin')!=load(data/'Rules.json')['graph_sha256']:
        raise ValueError('Mismatched graph for crossing assignments')
    nodes,edges=graph(cache)
    holds={}
    for r in struct.iter_unpack('<iiiQfii',(city/'PilotCrossbars.bin').read_bytes()[16:]):
        if r[0] in holds:
            raise ValueError(f'Multiple holds at edge {r[0]}')
        holds[r[0]]=r
    for site,(record,k,group,*_) in records.items():
        if k not in holds or not 0<=k<len(edges):
            raise ValueError(f'Missing crosswalk hold at site {site}')
        _,signal,node,way,_,source,_=holds[k]
        e=edges[k]
        if (node!=e['b'] or way!=e['way'] or source!=record or signal!=group or group<0 or
                e['flags']&(2|32|64) or not 0<=node<len(nodes) or nodes['signal'][node]!=group):
            raise ValueError(f'Stale or grade-separated approach at site {site}')


if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cache',type=Path,nargs='?',default=Path('cache'),help='Current graph directory')
    cache=parser.parse_args().cache
    data=Path(__file__).resolve().parents[1]/'Reference/Pilot'
    raw=packed(data)
    fields=list(struct.iter_unpack('<ii6f',raw[8:]))
    assert [row[1] for row in fields if row[0]==600]==[2088]
    print('Legacy sites',len(fields),'width range',min(q[-1] for q in fields),max(q[-1] for q in fields))
    pairs=paired(data)
    validate_graph(data,cache,pairs)
    extra=links(pairs)
    print('Exact same-record matches',len(pairs))
    with staged(data,data.parents[1]/'Content/Metro',[],['PilotWalkSites.bin','PilotWalkLinks.bin']) as (_,metro):
        (metro/'PilotWalkSites.bin').write_bytes(raw)
        (metro/'PilotWalkLinks.bin').write_bytes(extra)


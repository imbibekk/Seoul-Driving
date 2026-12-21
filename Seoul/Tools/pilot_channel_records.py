"""Strict, dependency-free check of the mapped turn channels used by the car."""
from pathlib import Path
import struct

from pilot_records import load,sha


def encode_channels(data,graph,osm,count,access):
    proof=load(data/'Channels.json')
    expected=load(data.parent/'Field/Junctions.json')['sources']
    required={'TData-%s.csv'%k:expected['Crossroads.csv' if k==10144 else 'TData-%s.csv'%k] for k in range(10144,10148)}
    rows=proof['turns']
    if (proof['graph_sha256']!=graph or proof['osm_sha256']!=osm or
            proof['access_sha256']!=access or proof['sources']!=required or
            len(rows)>4096 or proof['method']!=1):
        raise ValueError('Stale right-turn evidence')
    seen=set()
    used=set()
    encoded=bytearray(struct.pack('<I',len(rows)))
    for row in rows:
        a,b=row['corner']
        direct,via=row['channel'],row['via']
        if (type(row['branched'])!=bool or (row['branched'] and not row['connections']) or
                not 0<len(direct)<=48 or not 1<len(via)<=29 or
                len(set(direct+via))!=len(direct)+len(via) or
                min(direct+via)<0 or max(direct+via)>=count or
                (a,b) not in zip(via,via[1:]) or (a,b) in seen or
                via[0] in used or not 13<=row['direct_m']<=150 or
                not row['direct_m']+4<=row['central_m']<=201 or
                not 5<=row['offset_m']<=66 or not 0<=row['distance']<=48 or
                not 36.8<=row['angle']<=119 or not row['ways'] or
                len(row['ways'])!=len(row['classes']) or
                any(h not in ('trunk_link','primary_link','secondary_link','tertiary_link') for h in row['classes'])):
            raise ValueError('Invalid right-turn evidence')
        seen.add((a,b))
        used.add(via[0])
        for q in row['connections']:
            if (len(q['offsets'])!=2 or not all(0<=v<=6.5 for v in q['offsets']) or
                    q['entry']==q['exit'] or min(q['entry'],q['exit'])<0):
                raise ValueError('Invalid lane match')
        record=[len(direct),len(via),*direct,*via]
        encoded.extend(struct.pack('<%dI'%len(record),*record))
    return encoded,rows


def validate_channels(data,rules,blob):
    import hashlib
    end=20+rules['edges']+rules['prohibited']*8
    encoded,rows=encode_channels(data,rules['graph_sha256'],rules['osm_sha256'],rules['edges'],
                                 hashlib.sha256(blob[20:end]).hexdigest())
    if (len(rows)!=rules['channels'] or sha(data/'Channels.json')!=rules['channels_sha256'] or
            list(struct.unpack_from('<II',blob,4))!=[rules['edges'],rules['prohibited']]):
        raise ValueError('Turn evidence differs from packaged rules')
    return encoded


def encode_left(data,graph,osm,count,access):
    from pilot_records import rows
    proof=load(data/'LeftTurns.json')
    expected=load(data.parent/'Field/Junctions.json')['sources']
    required={'TData-%s.csv'%k:expected['Crossroads.csv' if k==10144 else 'TData-%s.csv'%k] for k in range(10144,10148)}
    required.update({f:sha(data/f)for f in ('Markings.csv','Signs.csv')})
    from pilot_openings import OPENINGS
    turns=proof['turns']
    published=[{k:v for k,v in r.items() if k!='withheld'}for r in proof['openings']]
    if published!=list(OPENINGS.values()) or any(t['site'] in OPENINGS for t in turns):
        raise ValueError('Outdated turn advice at a reopened intersection')
    if (proof['graph']!=graph or proof['osm_sha256']!=osm or proof['access_sha256']!=access or
            len(turns)>4096 or required!=proof['sources']):
        raise ValueError('Stale inbound lane evidence')
    signs={r['id']for r in rows(data/'Signs.csv') if r['code']=='214'}
    arrows={r['id']for r in rows(data/'Markings.csv')if
            (int(r['signed_mask'])>0 and int(r['signed_mask'])&1 and not int(r['signed_mask'])&10)
            or (int(r['signed_mask'])<0 and -int(r['signed_mask'])&2)}
    encoded=bytearray(struct.pack('<I',len(turns)))
    prior=(-1,-1)
    for row in turns:
        a,b=row['edges']
        lanes=row['incoming']
        inks,near=row['arrows'],row['nearby_signs']
        if (not (0<=a<count and 0<=b<count and a!=b and prior<(a,b)) or len(row['ways'])!=2 or
                len(lanes)<2 or sorted(set(lanes))!=lanes or set(row['links'])!=set(map(str,lanes)) or
                not row['exits'] or set(lanes)&set(row['exits']) or not 0<=row['metres']<=36. or
                not set(inks)<=arrows or not set(near)<=signs or (not near and len(set(inks))<2) or
                not all(r and set(r)<={'right','straight'} for r in row['links'].values()) or
                not any('straight' in r for r in row['links'].values())):
            raise ValueError('Unsupported left-turn preference')
        prior=a,b
        encoded.extend(struct.pack('<II',a,b))
    return encoded,turns


def validate_left(data,rules,blob):
    import hashlib
    end=20+rules['edges']+rules['prohibited']*8
    encoded,turns=encode_left(data,rules['graph_sha256'],rules['osm_sha256'],rules['edges'],
                              hashlib.sha256(blob[20:end]).hexdigest())
    if len(turns)!=rules['left_preferences'] or sha(data/'LeftTurns.json')!=rules['left_sha256']:
        raise ValueError('Changed left-turn advice')
    return encoded

"""Check modeled clearances and the layer order carried by the game."""
import struct
from pilot_records import load,sha


def verify(data,inputs=None,*,binary=None,surface=None):
    review=data/'BridgePairs.json'
    record=load(review)
    binary=binary or data.parents[1]/'Content'/'Metro'/'PilotLayers.bin'
    packet=binary.read_bytes()
    magic,n,m,vertices,edges,tiles,count=struct.unpack_from('<7I',packet)
    pairs=record['pairs']
    if (magic!=0x31594c50 or record['binary']!=sha(binary) or record['surface']!=sha(surface or data/'Decks.csv')
        or len(packet)!=28+20*(vertices+edges+tiles)+24*count or n<vertices or m<edges
        or [record[k] for k in ['vertices','edges','bindings','reviewed','tested']]!=
           [vertices,edges,tiles,count,len(pairs)] or not 0<count<=len(pairs)
        or (inputs and (inputs.get('Content/Metro/PilotLayers.bin')!=record['binary'] or
                 inputs.get('Reference/Pilot/BridgePairs.json')!=sha(review)))):
        raise ValueError('Stale stacked bridge report')
    if inputs and inputs.get('Reference/Pilot/NationalBridges.json')!=sha(data/'NationalBridges.json'):
        raise ValueError('Mismatched national bridge inventory')
    if inputs and inputs.get('Reference/Pilot/DeckDirections.csv')!=sha(data/'DeckDirections.csv'):
        raise ValueError('Stale bridge direction table')
    seen=set()
    cursor=28+20*(vertices+edges+tiles)
    checked=[]
    for row in pairs:
        key=(row['upper'],row['lower'])
        if key in seen or not all(0<=k<m for k in key) or not 0<row['low']<row['high']<=12 or \
             not row['model_m']+.004>=min(row['before_m'],6.1):
            raise ValueError('Uncorroborated bridge pair')
        high,low=row['upper_edges'],row['lower_edges']
        if (row['lower'] not in low or row['upper'] not in high or set(low)&set(high)
            or any(r!=sorted(set(r)) or not all(type(k)==int and 0<=k<m for k in r) for r in (low,high))):
            raise ValueError('Invalid deck direction')
        seen.add(key)
        if not row['reviewed']:continue
        a,b,x,y,top,base=struct.unpack_from('<ii2fii',packet,cursor)
        cursor+=24
        if (key!=(a,b) or (top,base)!=(row['high'],row['low']) or not 0<x<1 or not 0<y<1 or
             not row['model_m']>=6.096 or not 0<row['samples']<=24 or not row['min_sample_m']>=5.75):
            raise ValueError('Inconsistent reconstructed bridge pair')
        checked.append(row)
    if (len(checked)!=count or sum(r['samples']for r in checked)!=record['samples']
            or min(r['min_sample_m']for r in checked)!=record['minimum_m']
            or any(not p['model_m']+.004>=min(p['before_m'],5.75) for p in record['prior'])):
        raise ValueError('Incomplete width or earlier road check')
    return record

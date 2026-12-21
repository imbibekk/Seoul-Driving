"""Match the game's approaches with Seoul's C-ITS lane map and permissive movement table."""
from collections import defaultdict
from bisect import bisect_right
from field_base import *

# Group names in T-Data's 10000 direction guide, clockwise in an east/south frame.
CODES=(10,50,20,60,30,70,40,80)
BOUNDARIES=(27.5,62.5,117.5,152.5,207.5,242.5,297.5,332.5)

def sector(v):
    return bisect_right(BOUNDARIES,math.degrees(math.atan2(v[0],-v[1]))%360)%8

def approaches(src):
    lane=src/'TData-10145.csv'
    link=src/'TData-10146.csv'
    node=src/'TData-10147.csv'
    guide=src/'TData-10000.pdf'
    def rows(file):
        with file.open(encoding='utf-8-sig',newline='') as f:
            it=csv.reader(f)
            next(it)
            for r in it:
                yield (int(r[0]),int(float(r[1]))),r
    directed={key:r[2] for key,r in rows(lane) if r[3]=='0' and r[2] in ('0','1')}
    through=defaultdict(set)
    for (site,a),r in rows(link):
        b=int(float(r[2]))
        if r[3]!='maneuverStraightAllowed' or not r[4].isdigit() or int(r[4]) not in CODES:continue
        if directed.get((site,a))!='0' or directed.get((site,b))!='1':continue
        through[site,a].add(CODES.index(int(r[4])))
    # Node zero is the lane end. Average the next three *incremental* offsets
    # to estimate the incoming tangent. Positive X is east and positive Y north.
    pieces=defaultdict(dict)
    for key,r in rows(node):
        if key not in through or not 0<=float(r[2])<=3:continue
        pieces[key][int(float(r[2]))]=(float(r[3]),-float(r[4]))
    modes=defaultdict(lambda:defaultdict(list))
    for (site,laneid),data in sorted(pieces.items()):
        ids=through[site,laneid]
        if len(ids)!=1 or 1 not in data:continue
        group=next(iter(ids))
        # An edge inside a wide junction can point towards a stop line even
        # where the inbound lane curves away farther upstream. Retain both
        # measurements only where they agree with the assigned signal sector.
        for role,vector in (('tangent',np.sum([v for k,v in data.items() if k>0],axis=0)),
                            ('mouth',np.array(data.get(0,(0,0))))):
            length=np.linalg.norm(vector)
            if length<100 or (role=='mouth' and not 650<=length<=7000):continue
            direction=vector/length
            if sector(direction)!=group:continue
            modes[site][group].append([laneid,role,*direction.round(6).tolist()])
    return modes,[lane,link,node,guide]

def same_leg(approach,heading):
    # The heading points towards the junction. A group is named for its origin.
    return any(-heading@row[2:]>.946 for row in approach.get(sector(-heading),()))


"""Publish only screenshots taken by the local Unreal build, with camera and file checks."""
import argparse, datetime, json, re, shutil, struct
from pathlib import Path
from pilot_reference import BASE, marker
from pilot_city_model import ROOT, P, read, sha

# Order follows the player's Y camera tour. Coordinates come from the game's pins.
TOUR=[
 ('Gate','연세대학교 정문','Two stone piers frame the tree-lined approach. The opening between them stays clear.'),
 ('EastPier','연세대학교 교명석','The entrance wall carries raised Korean and English lettering and a book relief.'),
 ('Gate','연세대학교 정문 광장','Granite courses follow the ground around the gate and the two pedestrian openings.'),
 ('EaglePoint','독수리상','A stepped base and a tapering stone column carry the bronze eagle.'),
 ('Underwood','언더우드관','The central tower, stone window surrounds and pitched roof replace the flat campus block.'),
 ('Underwood','언더우드관 앞뜰','Stimson and Appenzeller halls flank the lawn in front of Underwood Hall.'),
 ('Engineering','연세공학원','A distinct entrance and window rhythm mark the engineering building.'),
 ('Church','창천교회','Separate volumes distinguish the sanctuary, its towers and the lower east wing.'),
 ('Uplex','현대백화점 유플렉스 신촌점','The glazed corner and glass bays follow the edge of the plaza.'),
 ('Periscope','신촌 빨간 잠망경','The curved red sculpture stands on the paved forecourt facing the shops.'),
 ('HyundaiStore','현대백화점 신촌점','Stone cladding, a high sign and a recessed entrance mark the department store.'),
 ('Books','홍익문고','A dark blue fascia shelters the book displays and double doors.'),
 ('Museum','대한민국역사박물관','Vertical glass fins, Korean lettering and a transparent ground floor face the avenue.'),
 ('WestTower','KT 광화문 West','The office tower has its own window spacing and entrance treatment.'),
 (20,'서울월드컵경기장','An open roof ring surrounds the stands and the pitch at Sangam.'),
 (20,'서울월드컵경기장 남측 관중석','Look across the pitch from the south stand toward the tiers and roof supports.'),
 (19,'중랑스포츠클라이밍경기장','The climbing wall occupies its own footprint. The surrounding park stays open.'),
 (13,'한강버스 서울숲선착장','A low floating landing meets the promenade via its mapped access path.'),
 (7,'한강버스 옥수선착장','The landing, railings and covered waiting area sit at river level.'),
 (22,'한강버스 여의도선착장','Stacked decks and the shore connection replace a tall rectangular building.'),
 (11,'구일역','The elevated hall leaves the road open underneath.'),
]


def camera_log(folder):
    text=(folder/'Unreal.log').read_text(errors='replace')
    assert 'PHOTO_DONE 21' in text and 'PHOTO_BAD' not in text
    return re.findall(r'PHOTO_AT (\d+) x ([\d.\-]+) y ([\d.\-]+) yaw ([\d.\-]+)',text)


def folder(base):
    return Path((base/'Folder').read_text().strip()).resolve(strict=True)


def publish(source,output):
    models=read(P/'Landmarks.json')
    venues=read(P/'TerrainEvidence.json')['checks']
    locations={r['key']:r['map'] for r in models['buildings']}
    data={'landmarks':[],'districts':[],'seasons':[]}
    images=output/'Scenes'
    images.mkdir(exist_ok=True,parents=True)
    digests={}
    def capture(src,filename):
        assert src.is_file() and src.stat().st_size>16000
        with src.open('rb') as f:
            b=f.read(24)
        assert b[:8]==b'\x89PNG\r\n\x1a\n' and struct.unpack('>II',b[16:24])==(1440,900)
        dst=images/(filename+'.png')
        shutil.copyfile(src,dst)
        digest=sha(src)
        assert sha(dst)==digest and digest not in digests.values()
        digests[dst.name]=digest
        return 'Scenes/'+dst.name
    updated=source/'PackPlaces2'
    plain=source/'SimplePlaces'
    actual=camera_log(updated)
    assert len(actual)==21 and actual==camera_log(plain)
    private=ROOT/'Source/Seoul/Private'
    stops=re.findall(r'\{TEXT\("([^"]+)  /  ([^"]+)"\),-1,',(private/'MetroPhoto.inl').read_text())
    for i,(anchor,name,detail) in enumerate(TOUR):
        assert int(actual[i][0])==i
        zone,title=stops[i]
        if isinstance(anchor,int):
            url=venues[anchor]['link']
            assert venues[anchor]['label'] in name
        elif anchor in locations:url=locations[anchor]
        else:
            line=models['anchors'][anchor]['xy']
            url=BASE+'map/'+marker(name,line[len(line)//2])
        fn=f'View_{i:02d}_0.png'
        now=capture(folder(updated)/fn,f'view-{i+1:02d}')
        old=capture(folder(plain)/fn,f'base-{i+1:02d}')
        data['landmarks'].append(dict(zone=zone,title=title,detail=detail,name=name,now=now,other=old,url=url))
    civ=folder(source/'PackCivic2')
    assert 'PHOTO_DONE 25' in (source/'PackCivic2/Unreal.log').read_text(errors='replace')
    for i,entry in enumerate(models['districts']):
        a,b=[capture(civ/f'View_{i:02d}_{j}.png',f'district-{i+1:02d}-{j}') for j in range(2)]
        data['districts'].append(dict(zone=entry['district'],title=entry['name'],detail=entry['check'],
                                      name=entry['district'],now=a,other=b,url=entry['map']))
    season=folder(source/'PackSeason2')
    assert 'SEASON_OK' in (source/'PackSeason2/Unreal.log').read_text(errors='replace')
    outings=re.findall(r'\{(\d+),TEXT\("([^"]+)"\),TEXT\("([^"]+)"\),TEXT\("([^"]+)"\),P\(([^,]+),([^)]+)\)',(private/'MetroVisits.inl').read_text())
    for i,(hour,title,road,zone,x,y) in enumerate(outings):
        stamp=datetime.datetime(2024,1,1)+datetime.timedelta(hours=int(hour))
        data['seasons'].append(dict(zone=zone,title=title,detail=stamp.strftime('Weather replay from %d %B %Y at %H:%M KST. Leaf colour and bloom are simulated.'),
                        name=road,now=capture(season/f'Season_{i:02d}.png',f'season-{i+1:02d}'),url=BASE+'map/'+marker(road,(x,y))))
    assert list(map(len,data.values()))==[21,25,8] and len(digests)==100
    assert all(row['url'].startswith(BASE) for group in data.values() for row in group)
    manifest=json.dumps(data,ensure_ascii=False,separators=(',',':')).replace('<',r'\u003c')
    page=(ROOT/'Tools/city_view/visits.html').read_text()
    assert page.count('{{GALLERY}}')==1
    (output/'Seoul Gallery.html').write_text(page.replace('{{GALLERY}}',manifest))
    (images/'Files.json').write_text(json.dumps(digests,indent=2)+'\n')
    print('Verified 100 original 1440 x 900 Unreal captures, 21 camera comparisons and 25 street/roof pairs')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    publish(args.source,args.output)

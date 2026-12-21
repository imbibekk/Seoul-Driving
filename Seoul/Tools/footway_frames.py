"""Refresh the field slideshow and add a third, offline street view to the tour.

Usage: python3 Tools/footway_frames.py ../Field Field-FieldReview.log Field-DistrictTourReview.log
Keep the two archived field observations associated with their own captures.
"""
from pathlib import Path
import hashlib
import json
import re
import shutil
import struct
import sys

from field_guide import base, read, render, samples


def captures(log, mode):
    text=log.read_text(errors='replace')
    reference=base/'Reference/Footways'
    graph=json.loads((reference/'Network.json').read_bytes())
    banks=json.loads((reference/'Banks.json').read_bytes())
    assert 'CROWD_NET {routes} {vertices}'.format(**graph) in text
    assert 'FOOTWAY_CROSSINGS {active} active, {additions} registered additions'.format(**banks) in text
    assert not re.search(r'(FIELD|TOUR)_ERR|CITY_DATA_ERROR|Fatal error:|TOUR_SITE_MISMATCH',text,re.I)
    if mode=='TOUR':
        assert 'TOUR_END 25 sites' in text
    else:
        assert 'FIELD_END' in text and text.count('FIELD_GAME ')==20
    path=Path(re.search(mode+r'_END .*?  (/.+)',text).group(1).strip())
    assert path.is_dir()
    return path


def build(dest,field,tour):
    html=(dest/'index.html').read_text()
    data=json.loads(re.search(r'^const \{sites,towns,shots,hasReports\}=(.*);$',html,re.M).group(1))
    assert len(data['towns'])==25 and len(data['sites'])==1698
    recorded=captures(field,'FIELD')
    corners=captures(tour,'TOUR')
    locations=read('Districts')['visits']
    assert [row['site'] for row in locations]==[row['site'] for row in data['towns']]
    visits=samples(tour,locations)
    assert all(not visit[0] and not any(visit[2:]) for visit in visits), 'Use an offline DistrictTourReview'
    files={}
    for i in range(1,26):
        files[f'Current_{i:02d}.png']=corners/f'District_{i:02d}.png'
    for item in data['shots']:
        i=item[0]
        if i==16: # Optional historical train sample, unavailable offline.
            item[3]='An earlier build shows station reports from a recorded sample. The timetable uses its own replay date.'
            continue
        files[f'{i:02d}.png']=recorded/f'Crossing_{i:02d}.png'
    digests={}
    for name,path in files.items():
        raw=path.read_bytes()
        assert len(raw)>50000 and raw[:8]==b'\x89PNG\r\n\x1a\n' and struct.unpack_from('>II',raw,16)==(1440,810)
        digests[name]=hashlib.sha256(raw).hexdigest()
    for name,path in files.items():
        shutil.copyfile(path,dest/name)
    manifest=dict(junctions=[item['site'] for item in data['towns']],source='Offline game',sha256=digests)
    (dest/'Current.json').write_text(json.dumps(manifest,indent=2)+'\n')
    render(dest,data)
    print('Updated',len(files),'replay views, including 25 district junctions')


if __name__=='__main__':
    build(*map(Path,sys.argv[1:]))

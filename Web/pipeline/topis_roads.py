"""Join the public TOPIS road directory to the native directed speed profiles.
Run from Web. No live readings or credentials are saved.
"""
from pathlib import Path
import collections,gzip,json,sys,time,urllib.parse,urllib.request

def fetch():
    names={}
    for i in range(1,100):
        data=urllib.parse.urlencode(dict(pageIndex=i,pageSize=5,searchRoadDivGrpCd='01',searchAxisName=''))
        req=urllib.request.Request('https://topis.seoul.go.kr/map/trafficMap/selectRoadList.do',
            data.encode(),{'Referer':'https://topis.seoul.go.kr/map/openTrafficMap.do','X-Requested-With':'XMLHttpRequest'})
        with urllib.request.urlopen(req,timeout=12) as r:rows=json.load(r)['rows']
        if not rows:break
        count=len(names)
        for row in rows:names[row['axisCd']]=row['axisName']
        if count==len(names):raise RuntimeError('Repeated directory page')
        time.sleep(1)
    return names

names=json.load(open(sys.argv[1])) if len(sys.argv)>1 else fetch()
counts=collections.Counter(names.values())
profiles=json.load(open('../Seoul/Reference/Field/Speeds.json'))['profiles']
ids=set(json.load(gzip.open('public/data/municipal/traffic.bin'))['ids'])
assert ids=={int(p[0]) for p in profiles}
roads=[]
for code,name in names.items():
    if not code.isdecimal() or counts[name]!=1:continue
    links=[int(p[0]) for p in profiles if p[1]==name]
    if links:roads.append([int(code),name,links])
links={i for _,_,row in roads for i in row}
districts={p[2] for p in profiles if int(p[0]) in links}
assert len(districts)==25
print(len(roads),'roads',len(links),'candidate links in',len(districts),'districts')
Path('pipeline/topis-roads.json').write_text(json.dumps(roads,ensure_ascii=False,separators=(',',':'))+'\n')

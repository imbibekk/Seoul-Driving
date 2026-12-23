"""Public TOPIS bus map. Keep only route IDs, categories and operating windows."""
import json,sys,subprocess,datetime
from pathlib import Path
def page(n):
    if len(sys.argv)>1:return json.loads(Path(sys.argv[n]).read_bytes())
    return json.loads(subprocess.check_output(['curl','-q','-fsS','--max-time','30','-e','https://topis.seoul.go.kr/map/openBusMap.do',
        '--data',f'pageIndex={n}&recordPerPage=1000&routName=','https://topis.seoul.go.kr/map/busMap/selectBusList.do']))
def minute(value):
    v=str(value or '').strip()
    if not v.isdigit() or len(v)>4:return -1
    h,m=divmod(int(v),100)
    return h*60+m if h<30 and m<60 else -1
d=page(1)
rows=d['rows']
for n in range(2,d['paginationInfo']['totalPageCount']+1):rows.extend(page(n)['rows'])
base=Path(__file__).resolve().parents[1]
lines={row[0] for row in json.loads((base.parent/'Seoul/Reference/Field/Bus.json').read_bytes())['lines'] if not row[1].startswith('한강버스')}
times={}
for r in rows:
    rid=int(r['routId'])
    if rid not in lines:continue
    timing=[]
    for prefix,term in [('time','norTerms'),('satTime','satTerms'),('holTime','holTerms')]:
        a,b=minute(r[prefix+'First']),minute(r[prefix+'Last'])
        gap=str(r[term] or '').strip()
        timing.append([a,b,int(gap) if gap.isdigit() else 0])
    times[rid]=[r['routType'],*timing]
assert len(times)>650
(base/'pipeline/bus-hours.json').write_text(json.dumps(dict(asOf=str(datetime.date.today()),routes=times),ensure_ascii=False,separators=(',',':')))
print(len(times),'matched',sum(a>=0 and b>=0 and a!=b for row in times.values() for a,b,_ in row[1:]),'operating windows')

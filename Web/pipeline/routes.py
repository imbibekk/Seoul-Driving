from pathlib import Path
import sys,subprocess,json,csv
s=Path(sys.argv[1]).resolve()
base=Path(__file__).resolve().parents[1]
source=(s/'Tests/VisitorChoices.cpp').read_text().split(" auto without=rules;")[0]
source+=r"""
 Destination live(net,rules);
 for(int t=0;t<11;++t){
  auto goal=cat.points.at(places[t].index).road;
  LANE_CHECK(live.plan(goal));
  for(int i=0;i<26;++i){
   auto start=cat.points.at(origins[i].index).road;
   auto path=live.route(start);
   LANE_CHECK(!path.empty());
   auto line=rules.trace(net,path,start.s,goal.s);
   std::ofstream out(std::string(argv[1])+"/"+std::to_string(i)+"-"+std::to_string(t+1)+".json");
   out<<std::fixed<<std::setprecision(3)<<"{\"from\":\""<<origins[i].label<<"\",\"to\":\""<<places[t].label<<"\",\"length\":"<<line.length()<<",\"hash\":\""<<itineraryKey(path)<<"\",\"points\":[";
   int n=0;
   for(auto& q:line.track){
    const auto& e=net.links[q.id];
    if(n++)out<<",";
    out<<"["<<q.p.x<<","<<q.p.y<<","<<q.s<<","<<e.speed<<","<<q.z<<","<<e.width<<"]";
   }
   out<<"],\"lights\":[";n=0;
   for(auto& a:line.stops){if(n++)out<<",";out<<"["<<a.s<<","<<a.group<<","<<a.phase<<"]";}
   out<<"],\"turns\":[";n=0;
   for(auto& a:line.cues){if(n++)out<<",";out<<"["<<a.s<<","<<a.angle<<"]";}
   out<<"]}";
  }
 }
}
"""
src=base/'pipeline/trips.cpp'
src.write_text(source)
exe=base/'pipeline/trips'
subprocess.run(['clang++','-std=c++20','-O2','-ISource/Seoul/Public','-ISource/Seoul/Private','-ITests',src,'-lz','-o',exe],cwd=s,check=True)
out=base/'public/trips'
out.mkdir(exist_ok=True,parents=True)
subprocess.run([exe,out],cwd=s,check=True)
catalog={'starts':{},'ends':{},'metres':{}}
for r in csv.DictReader((s/'Reference/Pilot/Junctions/Visitor choices.csv').open()):
 i,t=r['from_no'],r['to_no']
 k=f'{i}-{t}'
 data=json.loads((out/(k+'.json')).read_bytes())
 assert data['hash']==r['hash'] and data['length']==float(r['game_m']),k
 catalog['starts'][i]=data['from'];catalog['ends'][t]=data['to'];catalog['metres'][k]=round(data['length'])
(out/'index.json').write_text(json.dumps(catalog))
print('Verified',len(catalog['metres']),'visitor trips')

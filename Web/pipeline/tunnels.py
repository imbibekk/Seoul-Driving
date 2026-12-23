"""Exports the tunnels of the native project: python3 pipeline/tunnels.py ../Seoul (needs a C++20 compiler; reads the native project, writes only here)."""
from pathlib import Path
import sys,subprocess,json,tempfile
s=Path(sys.argv[1]).resolve()
base=Path(__file__).resolve().parents[1]
source=(s/'Tests/VisitorChoices.cpp').read_text().split(" auto without=rules;")[0]
source+=r"""
 std::ofstream out(argv[1]);out<<std::fixed<<std::setprecision(2)<<"[";int n=0;
 for(const auto& t:levels.strips){
  if(n++)out<<",\n";
  out<<"{\"way\":"<<t.way<<",\"kind\":"<<t.kind<<",\"lanes\":"<<t.lanes<<",\"limit\":"<<t.limit<<",\"oneway\":"<<(t.one?"true":"false")<<",\"half\":"<<t.half<<",\"room\":"<<t.headroom()<<",\"open\":["<<t.onGradeStart<<","<<t.onGradeEnd<<"],\"points\":[";
  int m=0;for(const auto& q:t.samples){if(m++)out<<",";out<<"["<<q.p.x<<","<<q.p.y<<","<<q.z<<"]";}
  out<<"]}";
 }
 out<<"]";
}
"""
with tempfile.TemporaryDirectory() as d:
 src=Path(d)/'tunnels.cpp';src.write_text(source)
 subprocess.run(['clang++','-std=c++20','-O2','-ISource/Seoul/Public','-ISource/Seoul/Private','-ITests',src,'-lz','-o',Path(d)/'tunnels'],cwd=s,check=True)
 subprocess.run([Path(d)/'tunnels',Path(d)/'out.json'],cwd=s,check=True)
 strips=json.loads((Path(d)/'out.json').read_text())
(base/'public/data/seoul/tunnels.json').write_text(json.dumps(strips,separators=(',',':')))
print(len(strips),'grade-separated strips')

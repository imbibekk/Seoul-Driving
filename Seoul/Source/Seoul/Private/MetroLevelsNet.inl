// Keep grade-separated roads on distinct surfaces. XY, permissions,
// lanes and intersection topology remain those of the imported graph.
#pragma once
namespace SeoulLevels {
using SeoulRoads::Network;
using SeoulRoads::XY;
struct NodeShift{int id;double x,y,z,amount;};
struct MeshTie{int x,y,mesh,part,link;};
struct GroundBand{int link,a,b;uint64_t way;};
struct Underpass{int link;double lo,hi,maxRise;};
#include "MetroLevelData.inl"
inline double lift(int id){
 const auto* p=std::lower_bound(std::begin(shifts),std::end(shifts),id,
   [](const NodeShift& a,int k){return a.id<k;});
 return p!=std::end(shifts)&&p->id==id?p->amount:0.;
}
inline bool apply(Network& net){
 int last=-1;
 for(const auto& item:shifts){
  if(item.id<=last||item.id>=int(net.nodes.size())||item.amount<=0.||item.amount>8.)return false;
  const auto& node=net.nodes[item.id];
  if((node.p-XY{item.x,item.y}).size2()>.0001||std::abs(node.z-item.z)>.002)return false;
  last=item.id;
 }
 for(const auto& key:ties){
  int i=key.link>=0?key.link:-key.link-1;
  if(i>=int(net.links.size())||!(net.links[i].flags&2)||!net.activeLink(i)||
     net.modelDecks.count(net.deckKey(key.x,key.y,key.mesh,key.part)))return false;
 }
 for(const auto& ramp:ramps){
  if(ramp.link<0||ramp.link>=int(net.links.size())||!net.activeLink(ramp.link))return false;
  const auto& e=net.links[ramp.link];
  if(e.way!=ramp.way||e.a!=ramp.a||e.b!=ramp.b||(e.flags&(2|Network::gradedFlag)))return false;
 }
 for(const auto& row:openings){
  if(row.link<0||row.link>=int(net.links.size())||!net.activeLink(row.link)||
     row.lo<0.||row.hi<row.lo||row.maxRise<0.)return false;
 }
 for(const auto& item:shifts)net.nodes[item.id].z+=item.amount;
 for(const auto& key:ties)net.modelDecks.emplace(net.deckKey(key.x,key.y,key.mesh,key.part),key.link);
 return true;
}

// Bake a small smooth bank at each landing. A lower road protects
// its own footprint regardless of the height of the road above it.
// In particularly narrow cuts the remaining approach sits on a slab.
class Ground {
 struct Run{XY a,u;double length,start,change;};
 struct Cell{double grid[6][6]{};std::vector<Run> runs;};
 std::unordered_map<int,Cell> cells;
 // Roads meeting on a raised bank share a sheet of pavement throughout
 // the junction, including the portion a car crosses before straightening.
 // Index the sheet by exact incident graph endpoints. Nearby flyovers
 // at unrelated levels never inherit this junction.
 struct Apron{XY centre,slope;double height,radius,fade;};
 struct Binding{XY p;double z;int apron;};
 std::vector<Apron> aprons;
 std::unordered_map<int,std::vector<Binding>> anchors;
 std::vector<uint8_t> raised;
 bool tiles[128*128]{};
 static int bucket(int x,int y){return (x+8192)*16384+y+8192;}
 static int tile(double x,double y){
  const int a=64+int(std::floor(x/1000.)),b=64+int(std::floor(y/1000.));
  return a<0||b<0||a>=128||b>=128?-1:a*128+b;
 }
 const Cell* rows(double x,double y)const{
  const auto key=tile(x,y);
  if(key<0||!tiles[key])return nullptr;
  const auto location=cells.find(bucket(int(std::floor(x/10.)),int(std::floor(y/10.))));
  return location==cells.end()?nullptr:&location->second;
 }
 static constexpr double grade=.095;
 void relief(XY a,XY b,double half,double start,double finish,bool lower){
  // Combine Lipschitz envelopes. Blending only the nearest road would
  // introduce a discontinuity between adjacent carriageways.
  const double extent=half+2.+(lower?8.:std::max(start,finish))/grade;
  const XY u=(b-a).unit();
  const double length=(b-a).length();
  const int minX=int(std::floor((std::min(a.x,b.x)-extent)/10.));
  const int minY=int(std::floor((std::min(a.y,b.y)-extent)/10.));
  const int maxX=int(std::floor((std::max(a.x,b.x)+extent)/10.));
  const int maxY=int(std::floor((std::max(a.y,b.y)+extent)/10.));
  for(int x=minX;x<=maxX;x++)for(int y=minY;y<=maxY;y++){
   const XY c{x*10.+5.,y*10.+5.},d=c-a;
   const int address=bucket(x,y),area=tile(c.x,c.y);
   if(area<0||(lower&&(!tiles[area]||!cells.count(address))))continue;
   if((d-u*std::clamp(d.dot(u),0.,length)).length()>extent+7.1)continue;
   auto& patch=cells[address];
   tiles[area]=true;
   for(int i=0;i<=5;i++)for(int j=0;j<=5;j++){
    const XY r=XY{x*10.+i*2.,y*10.+j*2.}-a;
    double& h=patch.grid[i][j];
    if(lower){
     if(h<=0.)continue;
     const double distance=(r-u*std::clamp(r.dot(u),0.,length)).length();
     h=std::min(h,start+grade*std::max(0.,distance-half));
    }else{
     const double ha=start-grade*std::max(0.,r.length()-half);
     const double hb=finish-grade*std::max(0.,(r+a-b).length()-half);
     h=std::max(h,std::max(ha,hb));
    }
   }
  }
 }
 void intersections(const Network& net){
  struct Arm{int to;double width;};
  aprons.clear();anchors.clear();
  std::unordered_map<int,std::vector<Arm>> spokes;
  for(const auto& s:shifts)spokes.emplace(s.id,std::vector<Arm>{});
  auto attach=[&](int a,int b,double w){
   auto it=spokes.find(a);if(it==spokes.end())return;
   for(auto& e:it->second)if(e.to==b){e.width=std::max(e.width,w);return;}
   it->second.push_back({b,w});
  };
  for(int id=0;id<int(net.links.size());++id){
   const auto& e=net.links[id];
   if((e.flags&Network::gradedFlag)||e.len<.05||!net.activeLink(id))continue;
   attach(e.a,e.b,e.width);attach(e.b,e.a,e.width);
  }
  for(const auto& s:shifts){
   const auto& arms=spokes.at(s.id);
   if(arms.size()<2)continue;
   // Limit crossfall changes to measured seams. On flatter junctions
   // the unbanked approaches already agree. Regrading a sound junction
   // can encroach on the headroom of another road underneath it.
   // JointReview before fitting. The shorter taper fits minor seams at
   // the kerb without spilling into the clearance of another crossing.
   static constexpr int joints[]={3787,88061,109529,109534,140612,146600,147535,
    183541,183569,217564,269587,278222,278224,319895,321215,327980,334978};
   static constexpr int kerbs[]={4074,88254,107767,109825,115810,129719,
    139496,146759,192804,269581,278221,279161,350971};
   const bool small=std::binary_search(std::begin(kerbs),std::end(kerbs),s.id);
   if(!small&&!std::binary_search(std::begin(joints),std::end(joints),s.id))continue;
   const auto& n=net.nodes[s.id];
   // Fit a plane to the along-road slopes, with a slight preference for
   // level intersections. Wider arms have more weight. Preserve node Z.
   double xx=.74,xy=0.,yy=.74,dx=0.,dy=0.,radius=4.;
   for(auto arm:arms){
    const auto& end=net.nodes[arm.to];
    const auto d=end.p-n.p,u=d.unit();
    const double weight=std::clamp(arm.width/6.4,.5,2.);
    const double gz=(end.z-n.z)/std::max(.05,d.length());
    xx+=u.x*u.x*weight;xy+=u.x*u.y*weight;yy+=u.y*u.y*weight;
    dx+=u.x*gz*weight;dy+=u.y*gz*weight;
    radius=std::max(radius,arm.width*.5+1.1);
   }
   XY slope{(dx*yy-dy*xy)/(xx*yy-xy*xy),(dy*xx-dx*xy)/(xx*yy-xy*xy)};
   if(slope.length()>.062)slope=slope.unit()*.062;
   // The eight-lane approach in Yeouido crosses the outer turn
   // 15.2 m from the centre. Let that arm clear before tapering.
   radius=small?4.4:radius>13.8?15.3:std::min(9.8,radius);
   // On Gukhoe-daero the short inside fillet overlaps the eastern
   // plane. Ease the slope along the wider approach so the wheels do
   // not switch levels as its influence tails off. Keep the 4.4 m
   // core clear of the lower traffic at the west end.
   const double fade=small&&s.id!=109825?5.2:radius>14.?17.:12.5;
   const int index=int(aprons.size());
   aprons.push_back({n.p,slope,n.z,radius,fade});
   // Short subdivisions and tile boundaries can fall in the middle of
   // a junction. Carry the fit across them on the same graph only.
   std::vector<int> todo{s.id};
   for(size_t j=0;j<todo.size();j++){
    const auto& q=net.nodes[todo[j]];
    const int x=int(std::floor(q.p.x/10.)),y=int(std::floor(q.p.y/10.));
    anchors[bucket(x,y)].push_back({q.p,q.z,index});
    for(const auto& other:spokes.at(todo[j])){
     if(!spokes.count(other.to)||(net.nodes[other.to].p-n.p).length()>radius+fade)continue;
     if(std::find(todo.begin(),todo.end(),other.to)==todo.end())todo.push_back(other.to);
    }
   }
  }
 }
 // Base tiles use the original polyline. Connector ends are sometimes
 // resampled at shorter intervals. Require the centre as well as
 // each selected endpoint to lie on the same local direction.
 bool projection(XY p,XY axis,double& height,double tolerance)const{
  const auto* data=rows(p.x,p.y);if(!data)return false;
  bool found=false;double best=tolerance*tolerance;
  for(const auto& run:data->runs){
   const double dot=std::abs(run.u.dot(axis));
   if(dot<.957)continue;
   const XY v=p-run.a;
   double along=std::clamp(run.u.dot(v),0.,run.length);
   const double score=(v-run.u*along).size2()+.4*(1.-dot);
   if(score>=best)continue;
   best=score;found=true;
   height=run.start+run.change*(along/run.length);
  }
  return found;
 }
public:
 void build(const Network& net){
  cells.clear();
  intersections(net);
  raised.assign(net.links.size(),0);
  std::fill(std::begin(tiles),std::end(tiles),false);
  for(const auto& ramp:ramps){
   const auto& link=net.links[ramp.link];
   const XY a=net.nodes[link.a].p,b=net.nodes[link.b].p;
   const double start=lift(link.a),finish=lift(link.b);
   relief(a,b,link.width*.5+.75,start,finish,false);
   raised[ramp.link]=1;
   if(!(link.flags&8))net.outgoing(link.b,[&](int index){
    const auto& other=net.links[index];
    if(other.b==link.a&&other.way==link.way)raised[index]=1;
   });
   const XY dir=(b-a).unit();const double length=(b-a).length();
   const double ha=net.nodes[link.a].z,hb=net.nodes[link.b].z;
   for(int x=int(std::floor((std::min(a.x,b.x)-2.)/10.));x<=int(std::floor((std::max(a.x,b.x)+2.)/10.));x++)
    for(int y=int(std::floor((std::min(a.y,b.y)-2.)/10.));y<=int(std::floor((std::max(a.y,b.y)+2.)/10.));y++){
     XY d=XY{x*10.+5.,y*10.+5.}-a;
     if((d-dir*std::clamp(d.dot(dir),0.,length)).length()<=9.2)
      cells[bucket(x,y)].runs.push_back({a,dir,length,ha,hb-ha});
    }
  }
  for(const auto& row:openings){
   const auto& link=net.links[row.link];
   const auto a=net.nodes[link.a].p,u=net.dir(row.link);
   relief(a+u*row.lo,a+u*row.hi,link.width*.5+2.35,row.maxRise,row.maxRise,true);
  }
  // A bank is supporting scenery. Keep the surveyed elevation of every
  // unmodified approach or service street passing through its footprint.
  for(int id=0;id<int(net.links.size());id++){
   const auto& e=net.links[id];
   if(raised[id]||(e.flags&(2|Network::gradedFlag))||!net.activeLink(id))continue;
   const auto a=net.nodes[e.a].p,b=net.nodes[e.b].p;
   if(!intersects(a,b))continue;
   relief(a,b,e.width*.5+2.35,0.,0.,true);
  }
 }
 double join(XY a,XY b,double za,double zb,XY p,double raw)const{
  if(anchors.empty())return raw;
  const auto find=[&](XY q){
   return anchors.find(bucket(int(std::floor(q.x/10.)),int(std::floor(q.y/10.))));
  };
  double coverage=0.,weight=0.,total=0.;
  auto applyPlane=[&](const Binding& ref){
   const auto& pad=aprons[ref.apron];
   auto delta=p-pad.centre;
   const double d=delta.length();
   if(d>=pad.radius+pad.fade)return;
   double f=std::clamp((d-pad.radius)/pad.fade,0.,1.);
   double amount=1.-f*f*(3.-2.*f);
   coverage=std::max(coverage,amount);
   double influence=amount/(1.+delta.size2()*.024);
   total+=influence*(pad.height+pad.slope.dot(delta));weight+=influence;
  };
  const auto first=find(a),last=find(b);
  if(first!=anchors.end())for(const auto& item:first->second){
   if((item.p-a).size2()<.003&&std::abs(item.z-za)<.04)applyPlane(item);
  }
  if(last!=anchors.end())for(const auto& item:last->second){
   if((item.p-b).size2()>=.003||std::abs(item.z-zb)>=.04)continue;
   bool repeated=false;
   if(first!=anchors.end())for(const auto& other:first->second)
    if(other.apron==item.apron&&(other.p-a).size2()<.003&&std::abs(other.z-za)<.04){repeated=true;break;}
   if(!repeated)applyPlane(item);
  }
  return weight>1.e-10?raw+coverage*std::clamp(total/weight-raw,-1.65,1.65):raw;
 }
 bool approach(int id)const{return id>=0&&id<int(raised.size())&&raised[id];}
 bool surface(XY a,XY b,double& ha,double& hb)const{
  if(!covered(a.x,a.y)&&!covered(b.x,b.y))return false;
  const auto u=(b-a).unit();double z=0.,lo=0.,hi=0.;
  if(!projection((a+b)*.5,u,z,.9)||!projection(a,u,lo,1.75)||!projection(b,u,hi,1.75))return false;
  ha=lo;hb=hi;
  return true;
 }
 bool covered(double x,double y)const{return rows(x,y)!=nullptr;}
 bool intersects(XY a,XY b)const{
  if(covered(a.x,a.y)||covered(b.x,b.y))return true;
  const int x=tile(a.x,a.y),y=tile(b.x,b.y);
  if(x==y&&(x<0||!tiles[x]))return false;
  const int n=int((b-a).length()/7.)+1;
  for(int i=1;i<n;i++){
   auto p=a+(b-a)*(double(i)/n);
   if(covered(p.x,p.y))return true;
  }
  return false;
 }
 double at(double x,double y)const{
  const auto* data=rows(x,y);if(!data)return 0.;
  const double a=(x-10.*std::floor(x/10.))*.5,b=(y-10.*std::floor(y/10.))*.5;
  const int i=std::clamp(int(a),0,4),j=std::clamp(int(b),0,4);
  const double f=a-i,g=b-j;
  const auto& z=data->grid;
  return (1.-g)*((1.-f)*z[i][j]+f*z[i+1][j])+g*((1.-f)*z[i][j+1]+f*z[i+1][j+1]);
 }
};
}

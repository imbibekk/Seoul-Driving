#pragma once
#include "CityRoutes.h"
namespace SeoulTrail {
// Timber ramps and their downhill rails are inferred from slope, never
// evidence of a crossing above traffic. Intersect both complete strips in
// plan. A real bridge or depressed road can pass at a different elevation.
template<class Height>
bool overlapsSurface(const SeoulRoads::Network& net,SeoulRoads::XY a,SeoulRoads::XY end,
                     double half,Height terrain){
 using SeoulRoads::XY;
 double length=(end-a).length();
 if(length<.01)return false;
 XY mid=(a+end)*.5,axis=(end-a)*(1./length);
 bool conflict=false;
 net.around(mid,.5*length+half+24.,[&](int id){
  if(conflict)return;
  const auto& road=net.links[id];
  if(road.len<.01)return;
  XY c=net.nodes[road.a].p,u=net.dir(id),delta=(c+net.nodes[road.b].p)*.5-mid;
  // Projection half lengths of the two rectangles on their four edge normals.
  double width=road.width*.5;
  for(XY n:{axis,axis.right(),u,u.right()}){
   double span=.5*length*std::abs(axis.dot(n))+half*std::abs(axis.det(n))
              +.5*road.len*std::abs(u.dot(n))+width*std::abs(u.det(n));
   if(std::abs(delta.dot(n))>span+.18)return; // post and coping clearance
  }
  if(road.flags&(2|SeoulRoads::Network::gradedFlag)){
   // Find the interval of the road alongside the trail. Compare actual
   // deck profiles at the overlap, not at a distant bridge abutment.
   double lo=0.,hi=road.len;
   for(XY n:{axis,axis.right()}){
    double limit=(std::abs(n.dot(axis))>.5?.5*length:half)+width*std::abs(u.det(n))+.18;
    double offset=(c-mid).dot(n),rate=u.dot(n);
    if(std::abs(rate)<1.e-10){if(std::abs(offset)>limit)return;continue;}
    double s=(-limit-offset)/rate,t=(limit-offset)/rate;
    lo=std::max(lo,std::min(s,t));hi=std::min(hi,std::max(s,t));
   }
   if(lo>hi)return;
   int steps=std::max(1,int(std::ceil((hi-lo)/1.5)));
   for(int i=0;i<=steps;++i){
    double s=lo+(hi-lo)*i/steps;
    XY q=c+u*s,p=a+axis*std::clamp((q-a).dot(axis),0.,length);
    double clearance=net.zAt(id,s)-terrain(p);
    if(clearance>-2.45&&clearance<3.6){conflict=true;break;}
   }
  }else conflict=true;
 });
 return conflict;
}
}

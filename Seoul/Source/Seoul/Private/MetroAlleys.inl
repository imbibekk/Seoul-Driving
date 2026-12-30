// Legacy Metro used round(width / 3.35) for unknown lane counts. A default
// 5.76 m residential street therefore got two parallel streams including
// the parking margins. Only change the audited OSM IDs and mesh pieces.
// Retain both edges, the posted speed and all access and turn properties.
#pragma once
namespace SeoulAlleys {
struct Fit {int id;uint64_t way;double lo,hi,delta;};
#include "MetroAlleyData.inl"
inline bool candidate(int flags,int lanes,double width){
 return (flags&~16)==8&&lanes==2&&std::abs(width-5.76)<.005;
}
inline bool selected(const SeoulRoads::Link& e){
 return candidate(e.flags,e.lanes,e.width)&&std::binary_search(std::begin(ways),std::end(ways),e.way);
}
inline bool converted(const SeoulRoads::Link& e){
 return e.lanes==1&&candidate(e.flags,2,e.width)&&std::binary_search(std::begin(ways),std::end(ways),e.way);
}
inline bool surface(int x,int y,int i){
 if(x < -32||x>=32||y < -32||y>=32||i<0||i>=32768)return false;
 const uint32_t key=uint32_t(((x+32)*64+y+32)*32768+i);
 return std::binary_search(std::begin(pieces),std::end(pieces),key);
}
// Corrections measured between lane tangents with -AlleyTurns. Both OSM
// IDs have to match. Zero cancels a shift relative to a retired lane.
// 214019 ends on the tile seam <1 m before the change of heading.
struct Corner {int a,b;uint64_t from,to;double entry,exit;};
inline constexpr Corner turns[]={
 {18937,18940,465750902ULL,1209015196ULL,1.20,1.00},
 {18940,18629,1209015196ULL,250375637ULL,0.40,2.00},
 {79960,79962,347895586ULL,619137631ULL,-0.20,-0.20},
 {79965,79967,347895587ULL,363982558ULL,0.20,1.80},
 {79970,79972,347895588ULL,619137630ULL,0.00,0.00},
 {214019,214021,228815416ULL,228815416ULL,1.80,-1.20},
 {278037,278125,276919185ULL,276918285ULL,1.80,0.40},
 {324082,324086,59097297ULL,536956278ULL,-1.20,-1.00},
 {324140,324704,536956278ULL,536956280ULL,-1.00,-1.20},
 {325229,325245,536950598ULL,536950598ULL,-0.40,-0.20},
 {338191,338153,1255914957ULL,256283270ULL,-1.60,-1.00},
 {345944,345947,169802381ULL,1587476399ULL,0.20,-0.40},
 {368712,368672,452209530ULL,1081297428ULL,-1.80,-0.20},
 {493155,493018,795569284ULL,381668695ULL,0.40,1.20},
 {522634,522898,416464828ULL,379553700ULL,1.60,0.20},
 {677415,677396,175320417ULL,175320396ULL,1.80,-0.20},
 {679328,679329,85960674ULL,85960681ULL,0.00,-2.00},
};
inline bool apply(SeoulRoads::Network& net,SeoulPilot::Rules& rules,bool fitTurns=true){
 for(const auto& t:turns){
  if(t.a<0||t.b<0||t.a>=int(net.links.size())||t.b>=int(net.links.size()))return false;
  const auto& a=net.links[t.a];const auto& b=net.links[t.b];
  if(a.b!=b.a||a.way!=t.from||b.way!=t.to||!rules.turn(net,t.a,t.b)||
   !(selected(a)||selected(b)||converted(a)||converted(b)))return false;
 }
 // Validate all measurements before altering a single road.
 for(const auto& f:fits){
  if(f.id<0||f.id>=int(net.links.size()))return false;
  const auto& e=net.links[f.id];
  if(!selected(e)||e.way!=f.way||f.lo<0.||f.hi<=f.lo||f.hi>e.len+.005||
     std::abs(f.delta)+.92>e.width*.5)return false;
 }
 for(int i=0;i<int(net.links.size());++i){
  auto& e=net.links[i];
  if(!selected(e))continue;
  e.lanes=1;
  // Old avoidance was measured relative to the right-hand pseudo-lane.
  // A new axle line gets its own fit against the same collision geometry.
  rules.bands.erase(i);
 }
 for(const auto& f:fits)rules.bands[f.id]={{f.lo,f.hi,f.delta}};
 if(fitTurns)for(const auto& t:turns){
  const auto key=SeoulPilot::pairId(t.a,t.b);
  rules.cornerShift.erase(key);rules.cornerLead.erase(key);rules.cornerFit.erase(key);
  if(t.entry!=0.||t.exit!=0.)rules.cornerFit[key]={t.entry,t.exit};
 }
 return true;
}
}

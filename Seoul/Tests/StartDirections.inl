// Part of Plan. Pins identify stops and landmarks, not the side of the
// road where a car must start. Avoid driving into a cul-de-sac and back
// when the opposite direction of the *same undivided link* is reachable.
// Keep actual bus-side alignment unless there is a mapped crossing nearby.
struct Landing{
 XY p,along;
 double half,depth;
 int site;
};
std::vector<Landing> landings;
void readLandings(){
 Reader z{file("crossings.bin")},banks{file("Footways/Banks.bin")};
 LANE_CHECK(z.i()==0x53435731&&banks.i()==0x46424B31);
 int count=z.i(),repeat=banks.i(),extra=banks.i();
 LANE_CHECK(count==repeat&&count>0&&extra>0&&count+extra<90000);
 for(int i=0;i<count+extra;i++){
  auto& r=i<count?z:banks;
  Landing entry{{r.f(),r.f()},{r.f(),r.f()},r.f(),r.f(),i};
  r.f();r.f();r.f();
  if(i<count){
   bool active=banks.i()==1;banks.f();banks.f();
   if(!active)continue;
  }else banks.f();
  landings.push_back(entry);
 }
 LANE_CHECK(banks.cursor==banks.data.size()&&z.cursor==z.data.size());
}
// A station pin can fall on the middle of an intersection just beyond
// the fork. Look a short distance upstream on the *same* carriageway.
// Keep the original source pin, side, access rules and departure checks.
template<class Filter>
Fix beforeJunction(Fix prior,const Row& row,Filter permit)const{
 if(prior.id<0||row.outside)return prior;
 auto found=rules.channels.find(prior.id);
 if(found==rules.channels.end())return prior;
 const auto& turn=found->second;
 auto follows=[&](const std::vector<int>& path){
  for(size_t k=1;k<path.size();k++)if(city.following[path[k-1]]!=path[k])return false;
  return true;
 };
 if(!follows(turn.via)||!follows(turn.direct)||
    city.following[turn.via.back()]!=city.following[turn.direct.back()])return prior;
 double gap=(rules.position(net,prior.id,prior.s)-row.pin).length();
 const auto& e=net.links[prior.id];
 const auto axis=net.dir(prior.id);
 auto pickup=city.departure(row.pin,std::min(50.,gap+27.),[&](int k){
  const auto& m=net.links[k];
  if(m.b!=e.a||!permit(k)||city.following[k]!=turn.direct.front()||
     (m.flags&(2|32|64|128))||(m.flags&8)!=(e.flags&8)||net.dir(k).dot(axis)<.975)return false;
  // Do not move a pin from one bank of a divided street to the other.
  return m.way==e.way||std::abs(m.width-e.width)<.4;
 });
 if(pickup.id<0)return prior;
 double step=net.links[pickup.id].len-pickup.s+prior.s;
 if(step>42.||pickup.s<1.)return prior;
 return pickup;
}
template<class Filter>
Fix towardCampus(Fix chosen,const Row& row,Filter permit,int& site,double& walk,double& saved)const{
 if(chosen.id<0||row.outside)return chosen;
 auto& e=net.links[chosen.id];
 // Reject grade separations, divided one-way pairs and restricted approaches.
 if(e.flags&(Network::gradedFlag|Network::coveredFlag|Network::busOnlyFlag|2|8))return chosen;
 double length=e.len-chosen.s;
 int reverse=city.following[chosen.id];
 for(int i=0;i<160&&reverse>=0&&length<1450.;i++){
  auto& r=net.links[reverse];
  if(r.a==e.b&&r.b==e.a&&r.way==e.way)break;
  length+=r.len;reverse=city.following[reverse];
 }
 if(reverse<0||!permit(reverse))return chosen;
 auto& back=net.links[reverse];
 if(back.a!=e.b||back.b!=e.a||back.way!=e.way)return chosen;
 Fix other=city.departure(row.pin,45.,[&](int k){return k==reverse;});
 if(other.id<0)return chosen;
 XY pick=rules.position(net,reverse,other.s),old=rules.position(net,chosen.id,chosen.s);
 double gap=(pick-row.pin).length(),previous=(old-row.pin).length();
 if(gap>previous+13.8||gap>32.||previous>43.)return chosen;
 double detour=length+other.s;
 if(detour<90.)return chosen;
 XY axis=net.dir(chosen.id);
 double effort=1.e6;
 int found=-1;
 // The two pins must be covered by the same transverse section.
 // A short nearby antiparallel line across only a service road cannot
 // stand in for a crossing that spans the player's carriageway.
 for(const auto& l:landings){
  if((l.p-row.pin).size2()>62.*62.||std::abs(axis.dot(l.along))<.935)continue;
  if(l.half+.94<e.width*.5)continue;
  double a=l.along.det(old-l.p),b=l.along.det(pick-l.p);
  if(std::max(std::abs(a),std::abs(b))>l.half-.2||a*b>.15)continue;
  double reach=std::abs(l.along.dot(l.p-row.pin));
  if(reach>46.)continue;
  double hike=2.*reach+2.*l.depth;
  if(hike<effort){effort=hike;found=l.site;}
 }
 // Same single shared lane, or closer to the arrival side already.
 // This small displacement does not imply a pedestrian itinerary.
 if((old-pick).length()<1.25||gap<=previous-.5){
  found=-1;effort=std::abs(gap-previous);
 }else if(found<0)return chosen;
 if(detour<4.8*effort+65.)return chosen;
 site=found;walk=effort;saved=detour;
 return other;
}

// Compare each planned drive with and without surveyed lane guidance.
// This verifies the guide's path. The separate survey measures the car.
void compareGuidance(){
 std::ofstream details(folder/"guidance.csv"),cases(folder/"guided-origins.txt");
 details<<"index,entry,exit,old_in,old_out,new_in,new_out,station\n"<<std::fixed<<std::setprecision(3);
 Rules control=rules;control.guidance.clear();
 int affected=0,used=0;
 std::unordered_set<uint64_t> unique;
 for(int row=0;row<int(rows.size());++row){
  auto start=rows[row].start;
  auto ids=city.route(start);
  std::vector<std::pair<int,Rules::JunctionGuide>> tested;
  for(size_t j=0;j<ids.size();j++){
   auto it=rules.guidance.find(ids[j]);
   if(it==rules.guidance.end())continue;
   for(auto& hint:it->second){
    if(std::find(ids.begin()+j+1,ids.end(),hint.out)!=ids.end())tested.emplace_back(ids[j],hint);
   }
  }
  if(tested.empty())continue;
  auto before=control.trace(net,ids,start.s,city.end.s),after=rules.trace(net,ids,start.s,city.end.s);
  LANE_CHECK(before.stops.size()==after.stops.size());
  LANE_CHECK(before.cues.size()==after.cues.size());
  for(size_t i=0;i<before.stops.size();++i){
   const auto& a=before.stops[i];const auto& b=after.stops[i];
   LANE_CHECK(a.mark==b.mark&&a.group==b.group&&a.phase==b.phase);
  }
  LANE_CHECK((after.at(0.).p-before.at(0.).p).length()<.01);
  LANE_CHECK((after.at(after.length()).p-before.at(before.length()).p).length()<.01);
  bool changed=std::abs(before.length()-after.length())>.0001;
  for(auto& entry:tested){
   auto k=entry.first;auto& hint=entry.second;
   auto a=before.nearest(hint.approach),b=before.nearest(hint.exit);
   auto c=after.nearest(hint.approach),d=after.nearest(hint.exit);
   if(std::max(std::abs(c.score-a.score),std::abs(d.score-b.score))<.05)continue;
   details<<row<<','<<k<<','<<hint.out<<','<<std::sqrt(a.score)<<','<<std::sqrt(b.score)<<','
          <<std::sqrt(c.score)<<','<<std::sqrt(d.score)<<','<<c.s<<'\n';
   ++used;unique.emplace(pairId(k,hint.out));changed=true;
  }
  if(changed){cases<<row<<' ';++affected;}
 }
 LANE_CHECK(details.good()&&cases.good());
 std::cout<<affected<<" changed drives, "<<unique.size()<<" lane pairs at "<<used<<" junction passages\n";
}

// Report where a surveyed alternative actually changes the steering path.
// A short, sharply turning or partly traversed street may never use the hint.
void compareThrough(){
 Rules control=rules;
 control.throughLane.clear();
 std::ofstream out(folder/"through.csv");
 out<<"index,edge,east,south,along_m,shift_m,near_m\n"<<std::fixed<<std::setprecision(3);
 std::unordered_set<int> used;
 int count=0,tests=0,hits=0;
 for(int i=0;i<int(rows.size());++i){
  const auto start=rows[i].start;
  auto ids=city.route(start);
  if(std::none_of(ids.begin(),ids.end(),[&](int k){return rules.throughLane.count(k)>0;}))continue;
  ++tests;
  auto before=control.trace(net,ids,start.s,city.end.s),after=rules.trace(net,ids,start.s,city.end.s);
  bool changed=false;
  for(int id:ids){
   auto it=rules.throughLane.find(id);
   if(it==rules.throughLane.end())continue;
   auto [a,b]=it->second;
   XY origin=net.nodes[net.links[id].a].p,u=net.dir(id);
   double best=.25,near=0.,along=0.;
   XY where{};
   for(auto point:after.track)if(point.id==id){
    double s=(point.p-origin).dot(u);
    if(s<a-.55||s>b+.55)continue;
    double t=u.det(point.p-origin);
    if(std::abs(net.lateral(id)-t)<best)continue;
    auto base=before.nearest(point.p);
    double distance=std::sqrt(base.score);
    if(distance<=best)continue;
    best=distance;
    near=t;
    along=s;
    where=point.p;
   }
   if(best<=.25)continue;
   out<<i<<','<<id<<','<<where.x<<','<<where.y<<','<<along<<','<<best<<','<<near<<'\n';
   used.insert(id);++hits;changed=true;
  }
  if(changed)++count;
 }
 LANE_CHECK(out.good());
 std::cout<<"Through alternatives encountered on "<<tests<<" drives, changed "<<count<<" drives at "<<used.size()<<" sections on "<<hits<<" visits.\n";
}

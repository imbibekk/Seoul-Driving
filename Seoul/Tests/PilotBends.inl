// Inside Plan. Compare steering lines around a measured corner without
// changing any map data. A candidate still has to pass the Unreal sweep.
void compareCorners(const fs::path& input,const fs::path& output){
 std::ifstream src(input);std::ofstream dest(output);
 LANE_CHECK(src.good()&&dest.good());
 dest<<"index,before,after,offset_m,outside_m,mean_m,peak_tracking_m,frames\n"<<std::fixed<<std::setprecision(4);
 int j,before,after;
 while(src>>j>>before>>after){
  LANE_CHECK(j>=0&&j<int(rows.size()));
  auto start=rows[j].start;
  auto sequence=city.route(start);
  auto it=std::find(sequence.begin(),sequence.end(),before);
  LANE_CHECK(it!=sequence.end()&&it+1!=sequence.end()&&*(it+1)==after);
  auto pivot=net.nodes[net.links[before].b].p;
  auto key=pairId(before,after);
  double initial=rules.cornerShift.count(key)?rules.cornerShift.at(key):0.;
  // Restrict the distance check to consecutive links on this approach.
  int ix=int(it-sequence.begin()),lo=ix,hi=ix+1;
  for(double distance=net.links[before].len;lo>0&&distance<64.;)distance+=net.links[sequence[--lo]].len;
  for(double distance=net.links[after].len;hi+1<int(sequence.size())&&distance<64.;)distance+=net.links[sequence[++hi]].len;
  auto outside=[&](XY p){
   double result=1.e6;
   for(int k=lo;k<=hi;k++){
    auto& e=net.links[sequence[k]];
    XY d=p-net.nodes[e.a].p,f=net.dir(sequence[k]);
    double metres=std::clamp(d.dot(f),0.,e.len);
    result=std::min(result,(d-f*metres).length()-.5*e.width);
   }
   return std::max(0.,result);
  };
  double sign=net.dir(before).det(net.dir(after))>0.?-1.:1.;
  for(double offset:{initial,sign*.45,sign*.82,sign*1.14,sign*1.42,sign*1.68,sign*1.94,sign*2.09}){
   if(offset!=0.)rules.cornerShift[key]=offset;else rules.cornerShift.erase(key);
   auto path=rules.trace(net,sequence,start.s,city.end.s);
   XY p=rules.position(net,start.id,start.s),u=net.dir(start.id);
   auto a=std::find_if(path.track.begin(),path.track.end(),[&](const auto& q){return q.id==after;});
   if(a==path.track.end())continue;
   Hongdae::Motion car;car.metropolitan=true;car.x=p.x;car.y=p.y;car.heading=std::atan2(u.y,u.x);
   Controller driver;driver.begin(net,path);
   double worst=0.,sum=0.,peak=0.;int total=0;
   constexpr double dt=.08;
   while(driver.s<a->s+34.&&driver.duration<80.+path.length()*.52){
    auto keys=driver.command(car,path,{},dt);
    if(driver.arrived||driver.offPath)break;
    car.Step(dt,keys,[](double,double){return true;});
    if(driver.s<a->s-35.)continue;
    p={car.x,car.y};
    if((p-pivot).size2()>17.*17.)continue;
    double deviation=outside(p);
    peak=std::max(peak,driver.errorM);
    worst=std::max(worst,deviation);sum+=deviation;total++;
   }
   if(total&&!driver.offPath&&(driver.arrived||driver.s>=a->s+33.))
    dest<<j<<','<<before<<','<<after<<','<<offset<<','<<worst<<','<<sum/total<<','<<peak<<','<<total<<'\n';
  }
  if(initial!=0.)rules.cornerShift[key]=initial;else rules.cornerShift.erase(key);
 }
 LANE_CHECK(dest.good());
}

// Record the actual three clearance probes around a corner for each trial.
// These are offline fits. Re-measure every candidate with Unreal collisions.
void sweepCorners(const fs::path& input,const fs::path& output){
 std::ifstream src(input);std::ofstream dest(output);
 LANE_CHECK(src.good()&&dest.good());
 dest<<"index,entry,exit,offset,frames,edge,x,y,heading,error\n"<<std::fixed<<std::setprecision(5);
 int j,before,after;
 while(src>>j>>before>>after){
  LANE_CHECK(j>=0&&j<int(rows.size()));
  auto start=rows[j].start;
  auto sequence=city.route(start);
  auto it=std::find(sequence.begin(),sequence.end(),before);
  LANE_CHECK(it!=sequence.end()&&it+1!=sequence.end()&&*(it+1)==after);
  auto pivot=net.nodes[net.links[before].b].p;
  auto key=pairId(before,after);
  double initial=rules.cornerShift.count(key)?rules.cornerShift.at(key):0.;
  for(int variant=-20;variant<=20;variant++){
   double offset=.1*variant;
   if(variant)rules.cornerShift[key]=offset;else rules.cornerShift.erase(key);
   auto path=rules.trace(net,sequence,start.s,city.end.s);
   auto a=std::find_if(path.track.begin(),path.track.end(),[&](const auto& q){return q.id==after;});
   if(a==path.track.end())continue;
   auto u=net.dir(start.id),p=rules.position(net,start.id,start.s);
   Hongdae::Motion car;car.metropolitan=true;car.x=p.x;car.y=p.y;car.heading=std::atan2(u.y,u.x);
   Controller driver;driver.begin(net,path);
   constexpr double dt=.08;
   int steps=0;
   while(driver.s<a->s+35.&&driver.duration<80.+path.length()*.52){
    auto keys=driver.command(car,path,{},dt);
    if(driver.arrived||driver.offPath)break;
    car.Step(dt,keys,[](double,double){return true;});
    if(driver.s<a->s-34.)continue;
    p={car.x,car.y};
    if((p-pivot).size2()>19.*19.)continue;
    dest<<j<<','<<before<<','<<after<<','<<offset<<','<<++steps<<','<<driver.edge<<','
        <<p.x<<','<<p.y<<','<<car.heading<<','<<driver.errorM<<'\n';
   }
  }
  if(initial!=0.)rules.cornerShift[key]=initial;else rules.cornerShift.erase(key);
 }
 LANE_CHECK(dest.good());
}

// Stress both the unobstructed approach and four slower entries after a queue.
void swingCases(const fs::path& input,const fs::path& output){
 std::ifstream src(input);std::ofstream dest(output);
 LANE_CHECK(src.good()&&dest.good());
 dest<<"index,lead,pace,offset,frames,edge,x,y,heading,error\n"<<std::fixed<<std::setprecision(5);
 int j,before,after;
 while(src>>j>>before>>after){
  LANE_CHECK(j>=0&&j<int(rows.size()));
  auto start=rows[j].start;
  auto sequence=city.route(start);
  auto it=std::find(sequence.begin(),sequence.end(),before);
  LANE_CHECK(it!=sequence.end()&&it+1!=sequence.end()&&*(it+1)==after);
  auto pivot=net.nodes[net.links[before].b].p;
  auto key=pairId(before,after);
  double initial=rules.cornerShift.count(key)?rules.cornerShift.at(key):0.;
  double prior=rules.cornerLead.count(key)?rules.cornerLead.at(key):0.;
  for(int lead=0;lead<=10;++lead)for(int speed=0;speed<6;++speed)for(int variant=-21;variant<=21;variant++){
   if(lead&&(net.links[before].len>8.||std::abs(variant)>14))continue;
   if(lead)rules.cornerLead[key]=double(lead);else rules.cornerLead.erase(key);
   double offset=.1*variant;
   if(variant)rules.cornerShift[key]=offset;else rules.cornerShift.erase(key);
   auto path=rules.trace(net,sequence,start.s,city.end.s);
   auto a=std::find_if(path.track.begin(),path.track.end(),[&](const auto& q){return q.id==after;});
   if(a==path.track.end())continue;
   auto u=net.dir(start.id),p=rules.position(net,start.id,start.s);
   Hongdae::Motion car;car.metropolitan=true;car.x=p.x;car.y=p.y;car.heading=std::atan2(u.y,u.x);
   Controller driver;driver.begin(net,path);
   const double dt=speed==0?.08:.075;
   int steps=0;
   while(driver.s<a->s+35.&&driver.duration<80.+path.length()*.52){
    Sensors limits;
    if(speed>=2&&driver.s>a->s-18.)limits.ceiling=1.18+(speed-2);
    auto keys=driver.command(car,path,limits,dt);
    if(driver.arrived||driver.offPath)break;
    car.Step(dt,keys,[](double,double){return true;});
    if(driver.s<a->s-34.)continue;
    p={car.x,car.y};
    if((p-pivot).size2()>14.*14.)continue;
    dest<<j<<','<<lead<<','<<speed<<','<<offset<<','<<++steps<<','<<driver.edge<<','
        <<p.x<<','<<p.y<<','<<car.heading<<','<<driver.errorM<<'\n';
   }
  }
  if(prior>0.)rules.cornerLead[key]=prior;else rules.cornerLead.erase(key);
  if(initial!=0.)rules.cornerShift[key]=initial;else rules.cornerShift.erase(key);
 }
 LANE_CHECK(dest.good());
}
// Sweep two independently fitted tangent shifts. Retest full paths in Unreal.
void sweepFits(const fs::path& input,const fs::path& output){
 std::ifstream src(input);std::ofstream dest(output);
 LANE_CHECK(src.good()&&dest.good());
 dest<<"index,entry_m,pace,exit_m,frames,edge,x,y,heading,error\n"<<std::fixed<<std::setprecision(5);
 int j,before,after;
 while(src>>j>>before>>after){
  LANE_CHECK(j>=0&&j<int(rows.size()));
  auto start=rows[j].start;
  auto sequence=city.route(start);
  auto it=std::find(sequence.begin(),sequence.end(),before);
  LANE_CHECK(it!=sequence.end()&&it+1!=sequence.end()&&*(it+1)==after);
  auto pivot=net.nodes[net.links[before].b].p;
  auto key=pairId(before,after);
  auto priorFit=rules.cornerFit.extract(key);
  double tail=0.;
  auto end=it+1;
  while(end!=sequence.end()&&tail<140.)tail+=net.links[*end++].len;
  bool clipped=end!=sequence.end();
  sequence.erase(end,sequence.end());
  for(int first=-8;first<=8;first++)for(int last=-8;last<=8;last++){
   if(first*first+last*last>97)continue;
   for(int speed=0;speed<4;speed++){
    rules.cornerFit[key]={first*.2,last*.2};
    auto path=rules.trace(net,sequence,start.s,clipped?net.links[sequence.back()].len:city.end.s);
   auto a=std::find_if(path.track.begin(),path.track.end(),[&](const auto& q){return q.id==after;});
   if(a==path.track.end())continue;
   auto u=net.dir(start.id),p=rules.position(net,start.id,start.s);
   Hongdae::Motion car;car.metropolitan=true;car.x=p.x;car.y=p.y;car.heading=std::atan2(u.y,u.x);
   Controller driver;driver.begin(net,path);
   const double dt=speed==0?.08:.075;
   int steps=0;
   while(driver.s<a->s+35.&&driver.duration<80.+path.length()*.52){
    Sensors limits;
    if(speed>=2&&driver.s>a->s-18.)limits.ceiling=1.18+2.65*(speed-2);
    auto keys=driver.command(car,path,limits,dt);
    if(driver.arrived||driver.offPath)break;
    car.Step(dt,keys,[](double,double){return true;});
    if(driver.s<a->s-34.)continue;
    p={car.x,car.y};
    if((p-pivot).size2()>14.*14.)continue;
    dest<<j<<','<<first*.2<<','<<speed<<','<<last*.2<<','<<++steps<<','<<driver.edge<<','
        <<p.x<<','<<p.y<<','<<car.heading<<','<<driver.errorM<<'\n';
   }
  }
  }
  rules.cornerFit.erase(key);
  if(priorFit)rules.cornerFit.insert(std::move(priorFit));
 }
 LANE_CHECK(dest.good());
}

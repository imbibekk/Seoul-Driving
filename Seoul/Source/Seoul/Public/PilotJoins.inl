// One-way ramp prefixes. The tile and the route must agree on shape,
// direction, lane count and the exact two graph tie points before use.
 struct JoinedRamp { int flags,points,lanes;uint64_t way;XY begin,end; };
 std::unordered_map<uint64_t,JoinedRamp> rampTiles;
 // Spatial index for the verified missing prefixes, including both sides
 // of each tile cut. It is shared by verges, lane paint, and signal posts.
 std::unordered_map<int,std::vector<int>> joinIndex;
 bool atJoin(XY p,double elevation,double pad=.0)const{
  if(joinIndex.empty())return false;
  auto it=joinIndex.find(key(cell(p.x),cell(p.y)));
  if(it==joinIndex.end())return false;
  for(int j:it->second){
   const auto& edge=links[j];
   XY a=nodes[edge.a].p,d=nodes[edge.b].p-a;
   double u=std::clamp((p-a).dot(d)/d.size2(),0.,1.);
   double reach=edge.width*.5+pad;
   if((p-a-d*u).size2()<=reach*reach&&std::abs(zAt(j,u*edge.len)-elevation)<1.55)return true;
  }
  return false;
 }
 bool nearJoin(XY p,double pad)const{
  if(joinIndex.empty())return false;
  auto it=joinIndex.find(key(cell(p.x),cell(p.y)));
  if(it==joinIndex.end())return false;
  for(int j:it->second){
   auto& edge=links[j];
   XY a=nodes[edge.a].p,d=nodes[edge.b].p-a;
   double u=std::clamp((p-a).dot(d)/d.size2(),0.,1.);
   if((p-a-d*u).size2()<pad*pad)return true;
  }
  return false;
 }
 const JoinedRamp* rampAt(int x,int y,int road)const{
  if(rampTiles.empty())return nullptr;
  auto it=rampTiles.find(deckKey(x,y,road,0));
  return it==rampTiles.end()?nullptr:&it->second;
 }
 bool loadJoins(const uint8_t* net,size_t bytes,const uint8_t* model,size_t len){
  if(!rampTiles.empty()||!model||len<8||!net||bytes<20)return false;
  size_t p=0;
  auto read=[&]<class T>(T& v){std::memcpy(&v,model+p,sizeof(v));p+=sizeof(v);};
  auto integer=[&](){int32_t i;read(i);return int(i);};
  auto number=[&](){float x;read(x);return double(x);};
  if(integer()!=0x314a5250)return false;
  int count=integer();
  if(count<=0||count>1024||len!=8+48u*count)return false;
  decltype(rampTiles) next;
  std::unordered_map<uint64_t,uint64_t> addresses;
  for(int j=0;j<count;j++){
   int x=integer(),y=integer(),i=integer(),bits=integer(),points=integer(),lanes=integer();
   uint64_t way;read(way);
   XY a{number(),number()},b{number(),number()};
   if(x< -60||x>60||y< -60||y>60||i<0||i>=100000||!way||
      points<2||points>100000||lanes<1||lanes>3||bits<0||(bits&11)!=8||
      !(a.length()<40000.&&b.length()<40000.&&(a-b).length()>1.))return false;
   auto key=deckKey(x,y,i,0);
   if(modelSections.count(key)||!addresses.emplace(way,key).second||
      !next.emplace(key,JoinedRamp{bits,points,lanes,way,a,b}).second)return false;
  }
  int32_t h[5];std::memcpy(h,net,20);
  const int n=h[1],m=h[2],v=h[3],e=h[4];
  if(h[0]!=0x3158504c||n!=int(nodes.size())||m!=int(links.size())||
     v<count||v>60000||e!=v+count||bytes!=20+12u*v+32u*e)return false;
  struct Step{int to;uint64_t way;};
  std::unordered_map<int,Step> exits;
  std::unordered_map<uint64_t,int> sources;
  for(int j=0;j<e;j++){
   auto data=net+20+12u*v+32u*j;
   int32_t from,to,bits,lanes;float width;uint64_t way;
   std::memcpy(&from,data,4);std::memcpy(&to,data+4,4);std::memcpy(&width,data+8,4);
   std::memcpy(&bits,data+16,4);std::memcpy(&lanes,data+20,4);std::memcpy(&way,data+24,8);
   auto it=addresses.find(way);
   if(it==addresses.end()||from<0||from>=n+v||to<0||to>=n+v||
      lanes!=next.at(it->second).lanes||!(std::abs(width-3.2*lanes)<.005)||
      (bits!=8&&bits!=24)||!exits.emplace(from,Step{to,way}).second)return false;
   if(from<n&&!sources.emplace(way,from).second)return false;
  }
  if(int(sources.size())!=count)return false;
  for(const auto& pair:sources){
   const auto& r=next.at(addresses.at(pair.first));
   int a=pair.second,used=0;
   if((nodes[a].p-r.begin).length()>.032)return false;
   for(;;){
    auto step=exits.find(a);
    if(step==exits.end()||step->second.way!=r.way)return false;
    a=step->second.to;exits.erase(step);++used;
    if(a<n)break;
   }
   if(used<2||(nodes[a].p-r.end).length()>.032)return false;
   bool through=false;
   outgoing(a,[&](int k){if(links[k].way==r.way&&(links[k].flags&8))through=true;});
   if(!through)return false;
  }
  if(!exits.empty()||!loadFeeders(net,bytes))return false;
  rampTiles.swap(next);
  for(int j=m;j<m+e;j++){
   const auto& link=links[j];
   auto a=nodes[link.a].p,b=nodes[link.b].p;
   for(int x=cell(std::min(a.x,b.x)-26.);x<=cell(std::max(a.x,b.x)+26.);++x)
    for(int y=cell(std::min(a.y,b.y)-26.);y<=cell(std::max(a.y,b.y)+26.);++y)
     joinIndex[key(x,y)].push_back(j);
  }

  return true;
 }


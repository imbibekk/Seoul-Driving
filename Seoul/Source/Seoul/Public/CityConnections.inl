// Included inside SeoulRoads::Network. Existing link numbers are part of the
// signal, bus and speed data. Append new links without renumbering those IDs.
private:
 struct Extension {
  int first=0;
  std::vector<std::pair<double,double>> easing;
  std::unordered_map<int,std::vector<int>> exits;
  std::vector<std::pair<int,int>> prohibited;
  std::unordered_map<int,int> arrivalKeys;
  // Preserve link IDs used by speed, signal and origin tables. A
  // coarse bridge trace may be superseded by a vertical road profile.
  std::vector<int> superseded;
  // Corrected one-way streets. Stable traffic IDs and geometry are also
  // read by other layers, so never erase a numbered link from the atlas.
  std::vector<int> closed;
 } extra;
 void indexLink(int id){
  const auto& e=links[id];
  XY a=nodes[e.a].p,d=nodes[e.b].p-a;
  int count=int(std::ceil(e.len/36.)),last=std::numeric_limits<int>::min();
  for(int k=0;k<=count;k++){
   XY p=a+d*(double(k)/count);
   int h=key(cell(p.x),cell(p.y));
   if(h!=last)bins[h].push_back(id);
   last=h;
  }
 }
 // Keep a separate A* arrival state only when the next legal movement
 // depends on the incoming link. This avoids discarding a legal detour.
 int arrival(int link)const{
  if(extra.arrivalKeys.empty())return links[link].b;
  auto it=extra.arrivalKeys.find(link);
  return it==extra.arrivalKeys.end()?links[link].b:it->second;
 }
public:
 static constexpr int coveredFlag=32,gradedFlag=64,busOnlyFlag=128;
 // A short two-way lane with room for one vehicle at a time.
 static constexpr int sharedFlag=256;
 void refitLinks(const std::vector<int>& ids){
  // Rebuild length and the same spatial bins used by snap(). Leave
  // unrelated entries and link numbers untouched.
  for(int k:ids){
   auto& q=links[k];
   q.len=(nodes[q.b].p-nodes[q.a].p).length();
  }
  if(ids.empty())return;
  const auto first=std::minmax_element(ids.begin(),ids.end());
  for(auto& bucket:bins){
   auto& rows=bucket.second;
   rows.erase(std::remove_if(rows.begin(),rows.end(),[&](int id){
    return id>=*first.first&&id<=*first.second&&std::find(ids.begin(),ids.end(),id)!=ids.end();
   }),rows.end());
  }
  for(int k:ids)indexLink(k);
 }
 void closeDirection(int k){
  auto i=std::lower_bound(extra.closed.begin(),extra.closed.end(),k);
  if(i==extra.closed.end()||*i!=k)extra.closed.insert(i,k);
 }
 bool directionOpen(int k)const{
  return extra.closed.empty()||k<extra.closed.front()||k>extra.closed.back()||
         !std::binary_search(extra.closed.begin(),extra.closed.end(),k);
 }
 bool activeLink(int k)const{
  if(!directionOpen(k))return false;
  return extra.superseded.empty()||k<extra.superseded.front()||
         !std::binary_search(extra.superseded.begin(),extra.superseded.end(),k);
 }
 size_t hiddenTraces()const{return extra.superseded.size();}
 bool profiledBridge(int id)const{
  const auto& sample=links[id];
  if(!(sample.flags&2)||(sample.flags&gradedFlag))return false;
  XY u=dir(id);
  int probes=std::max(2,int(std::ceil(sample.len/3.)));
  for(int j=0;j<=probes;j++){
   XY p=nodes[sample.a].p+u*(sample.len*j/probes);
   bool found=false;
   around(p,1.,[&](int k){
    auto& ref=links[k];
    if(found||ref.way!=sample.way||(ref.flags&(2|gradedFlag))!=(2|gradedFlag)||
       (ref.flags&busOnlyFlag)||dir(k).dot(u)<.94)return;
    XY d=p-nodes[ref.a].p,v=dir(k);
    found=(d-v*std::clamp(d.dot(v),0.,ref.len)).size2()<.85*.85;
   });
   if(!found)return false;
  }
  return true;
 }
 bool movement(int a,int b)const{
  if(!activeLink(a)||!activeLink(b))return false;
  if(((links[a].flags|links[b].flags)&coveredFlag)&&dir(a).dot(dir(b))<-.9)return false;
  return links[a].b==links[b].a&&std::find(extra.prohibited.begin(),extra.prohibited.end(),std::pair{a,b})==extra.prohibited.end();
 }
 template<class Func> void outgoing(int a,Func visit)const{
  const Node& n=nodes[a];
  for(int j=0;j<n.n;j++)visit(n.start+j);
  if(!extra.exits.empty()&&a<int(nodes.size())){
   auto it=extra.exits.find(a);
   if(it!=extra.exits.end())for(int id:it->second)visit(id);
  }
 }
 bool loadConnections(const uint8_t* bytes,size_t size){
  if(extra.first||size<36||!bytes)return false;
  size_t pos=0;
  auto take=[&]<class T>(T& value){std::memcpy(&value,bytes+pos,sizeof(T));pos+=sizeof(T);};
  auto i=[&](){int32_t value;take(value);return int(value);};
  auto f=[&](){float value;take(value);return double(value);};
  int sig=i(),n=i(),m=i(),added=i(),count=i(),levels=i(),ramps=i(),turns=i(),reserved=i();
  if(sig!=0x43524732||n!=int(nodes.size())||m!=int(links.size())||m<=0||
     added<=0||added>150000||count<=0||count>300000||levels<0||levels>1024||
     ramps<0||ramps>4096||turns<0||turns>256||
     reserved<0||reserved>m||size!=36u+4u*reserved+12u*added+8u*levels+16u*ramps+8u*turns+40u*count)return false;
  std::vector<int> lanesForBuses;
  for(int r=0;r<reserved;r++){
   int j=i();if(j<0||j>=m||(!lanesForBuses.empty()&&j<=lanesForBuses.back()))return false;
   lanesForBuses.push_back(j);
  }
  std::vector<Node> next;
  std::vector<Link> arcs;
  std::vector<std::pair<int,double>> changed;
  struct Ramp{int index;double width,speed;int lanes;};
  std::vector<Ramp> upgraded;
  Extension batch;
  batch.first=m;
  next.reserve(added);arcs.reserve(count);batch.easing.reserve(count);
  for(int j=0;j<added;j++){
   Node v{{f(),f()},f(),0,0,-1};
   if(!std::isfinite(v.p.size2()+v.z)||v.p.length()>40000||std::abs(v.z)>900.)return false;
   next.push_back(v);
  }
  for(int j=0;j<levels;j++){
   int k=i();double z=f();
   if(k<0||k>=n||!std::isfinite(z)||std::abs(z-nodes[k].z)>30.)return false;
   changed.emplace_back(k,z);
  }
  for(int j=0;j<ramps;j++){
   Ramp r{i(),f(),f(),i()};
   if(r.index<0||r.index>=m||!(r.width>=3.15&&r.width<=36&&r.speed>=3.49&&r.speed<=21.01)
       ||r.lanes<1||r.lanes>8)return false;
   upgraded.push_back(r);
  }
  for(int j=0;j<turns;j++){
   int a=i(),b=i();
   if(a<0||b<0||a>=m||b>=m||links[a].b!=links[b].a)return false;
   batch.prohibited.emplace_back(a,b);
  }
  auto point=[&](int k){return k>=n?next[k-n].p:nodes[k].p;};
  for(int j=0;j<count;j++){
   int a=i(),b=i();double width=f(),speed=f();int flags=i(),lanes=i();uint64_t way;take(way);
   double start=f(),end=f();
   if(a<0||b<0||a>=n+added||b>=n+added||a==b||!way||lanes<1||lanes>8||
      !(flags&gradedFlag)||(flags&~126)||((flags&coveredFlag)&&(flags&2))||
      !(start>=0.&&start<=1.&&end>=0.&&end<=1.&&width>=((lanes==1&&!(flags&42))?2.57:3.15)&&width<=36.&&speed>=3.49&&speed<=21.01))return false;
   double len=(point(a)-point(b)).length();
   if(!(len>=.09&&len<25.))return false;
   arcs.push_back({a,b,width,speed,len,flags,lanes,way});
   batch.easing.emplace_back(start,end);
   if(a<n)batch.exits[a].push_back(m+j);
   else{
    Node& v=next[a-n];
    if(!v.n)v.start=m+j;
    if(v.start+v.n!=m+j||v.n>=32)return false;
    v.n++;
   }
  }
  if(pos!=size||std::any_of(next.begin(),next.end(),[](const Node& v){return v.n==0;}))return false;
  // Both directions can reach the same station in an undivided tunnel.
  // A legal return from beyond the portal must not be pruned by an earlier
  // visit from the other direction. Keep the original node IDs for geometry.
  auto distinguish=[&](int id){batch.arrivalKeys.emplace(id,n+added+int(batch.arrivalKeys.size()));};
  for(auto turn:batch.prohibited)distinguish(turn.first);
  for(int j=0;j<count;j++)if((arcs[j].flags&coveredFlag)&&!(arcs[j].flags&8))distinguish(m+j);
  // Commit only after validating the entire file.
  for(int j:lanesForBuses)links[j].flags|=busOnlyFlag;
  for(auto [k,z]:changed)nodes[k].z=z;
  for(const Ramp& r:upgraded){
   auto& e=links[r.index];e.width=r.width;e.lanes=r.lanes;e.speed=r.speed;if(r.lanes==2)e.flags|=gradedFlag;
  }
  nodes.insert(nodes.end(),next.begin(),next.end());
  links.insert(links.end(),arcs.begin(),arcs.end());
  extra=std::move(batch);
  for(int k=m;k<m+count;k++)indexLink(k);
  return true;
 }

// Map-tile approach roads whose return direction leaves the municipal boundary.
// The old reciprocal-component filter removed them. Keep original IDs stable.
 bool loadFeeders(const uint8_t* bytes,size_t size,bool passages=false){
  if(!extra.first||!bytes||size<20)return false;
  size_t offset=0;
  auto read=[&]<class T>(T& v){std::memcpy(&v,bytes+offset,sizeof(v));offset+=sizeof(v);};
  auto i32=[&](){int32_t v;read(v);return int(v);};
  auto real=[&](){float v;read(v);return double(v);};
  int sig=i32(),n=i32(),m=i32(),v=i32(),e=i32();
  const bool appended=passages&&sig==0x3258504c;
  if((sig!=0x3158504c&&!appended)||n!=int(nodes.size())||m!=int(links.size())||v<=0||v>60000||e<=0||e>120000||
    size!=(appended?28u:20u)+12u*v+32u*e)return false;
  // Existing supplementary graph IDs are used in independent lane surveys.
  // Validate the two sorted generations separately before editing the graph.
  const int earlierNodes=appended?i32():v;
  const int earlierLinks=appended?i32():e;
  if(appended&&(earlierNodes<=0||earlierNodes>=v||earlierLinks<=0||earlierLinks>=e))return false;
  std::vector<Node> add;std::vector<Link> arcs;
  for(int j=0;j<v;j++){
   Node a{{real(),real()},real(),0,0,-1};
   if(!(a.p.length()<40000.&&std::abs(a.z)<900))return false;
   add.push_back(a);
  }
  auto at=[&](int id){return id<n?nodes[id]:add[id-n];};
  int prev=-1;
  for(int j=0;j<e;j++){
   int a=i32(),b=i32();double w=real(),speed=real();int flags=i32(),lanes=i32();uint64_t way=0;read(way);
   if(j==earlierLinks)prev=-1;
   const int base=j<earlierLinks?n:n+earlierNodes;
   const int stop=j<earlierLinks?n+earlierNodes:n+v;
   // New links may join the base at either end. Do not give an already
   // indexed supplementary node a non-contiguous range of exits.
   if((a>=n&&a<base)||(b>=n&&b<base))return false;
   if(a<0||a>=stop||b<0||b>=stop||a<prev||(a<n&&b<n)||a==b||!way||(flags&~126)||
      ((flags&coveredFlag)&&(!(flags&gradedFlag)||(flags&2)))||lanes<1||lanes>8||
      !(w>=3.149&&w<=36.&&speed>=3.49&&speed<=21.01))return false;
   Node u=at(a),t=at(b);double len=(u.p-t.p).length();
   if(!(len>=.09&&len<=1500.&&std::abs(t.z-u.z)<=std::max(1.46,len*.321)))return false;
   if(a>=n){auto& h=add[a-n];if(!h.n)h.start=m+j;++h.n;}
   arcs.push_back({a,b,w,speed,len,flags,lanes,way});prev=a;
  }
  if(std::any_of(add.begin(),add.end(),[](const Node& a){return !a.n||a.n>128;}))return false;
  for(auto& kv:extra.arrivalKeys)kv.second+=v;
  for(int j=0;j<e;j++)if(arcs[j].a<n)extra.exits[arcs[j].a].push_back(m+j);
  nodes.insert(nodes.end(),add.begin(),add.end());links.insert(links.end(),arcs.begin(),arcs.end());
  extra.easing.resize(links.size()-extra.first,{1.,1.});
  // Index every possible replacement before querying for displaced
  // traces. A graded replacement may occur later in the same input.
  for(int j=0;j<e;j++)if(links[j+m].flags&gradedFlag)indexLink(j+m);
  for(int j=0;j<e;j++)if(!(links[j+m].flags&gradedFlag)){
   if(profiledBridge(j+m))extra.superseded.push_back(j+m);
   else indexLink(j+m);
  }
  return true;
 }
 #include "PilotPassages.inl"
 // Sparse bridge elevation adjustments on the same OSM vertices as the
 // rendered tile segments. No XY changes or new graph connections.
 std::unordered_map<uint64_t,int> modelDecks;
 static uint64_t deckKey(int x,int y,int road,int segment){
  return (uint64_t((x+128)*256+y+128)<<40)|(uint64_t(road)<<20)|uint64_t(segment);
 }
 #include "PilotAlignment.inl"
 #include "PilotSections.inl"
 #include "PilotJoins.inl"
 #include "PilotLayers.inl"
 #include "PilotPockets.inl"
 bool deckAt(int x,int y,int road,int segment,XY a,XY b,double& low,double& high)const{
  if(modelDecks.empty())return false;
  auto it=modelDecks.find(deckKey(x,y,road,segment));
  if(it==modelDecks.end())return false;
  int k=it->second;
  const auto& link=links[k<0?-(k+1):k];
  const auto& u=nodes[k<0?link.b:link.a];const auto& v=nodes[k<0?link.a:link.b];
  if((a-u.p).size2()>.0016||(b-v.p).size2()>.0016)return false;
  low=u.z;high=v.z;return true;
 }
 bool loadDecks(const uint8_t* bytes,size_t size){
  if(!bytes||size<24||!modelDecks.empty())return false;
  size_t at=0;
  auto read=[&]<class T>(T& value){std::memcpy(&value,bytes+at,sizeof(T));at+=sizeof(T);};
  auto i32=[&](){int v;read(v);return v;};
  auto number=[&](){float v;read(v);return double(v);};
  int magic=i32(),n=i32(),m=i32(),changes=i32(),affected=i32(),counts=i32();
  if(magic!=0x314b4450||n!=int(nodes.size())||m!=int(links.size())||
     changes<=0||changes>30000||affected<=0||affected>60000||counts<=0||counts>60000||
     size!=24u+20u*(changes+affected+counts))return false;
  std::unordered_map<int,double> revised;
  for(int i=0;i<changes;i++){
   int node=i32();XY xy{number(),number()};double prior=number(),z=number();
   if(node<0||node>=n||!((nodes[node].p-xy).size2()<.0016)||
      !(std::abs(nodes[node].z-prior)<.03&&z>prior-4.11&&z!=prior&&z-prior<6.36)||
      !revised.emplace(node,z).second)return false;
  }
  std::vector<uint8_t> altered(m);
  for(int i=0;i<affected;i++){
   int k=i32(),a=i32(),b=i32();uint64_t way;read(way);
   if(k<0||k>=m||altered[k])return false;
   const auto& e=links[k];
   if(e.a!=a||e.b!=b||e.way!=way||(e.flags&(gradedFlag|coveredFlag|busOnlyFlag)))return false;
   altered[k]=1;
  }
  auto elev=[&](int j){return revised.count(j)?revised.at(j):nodes[j].z;};
  for(int k=0;k<m;k++){
   const auto& e=links[k];
   if(bool(altered[k])!=(revised.count(e.a)||revised.count(e.b)))return false;
   // Only the independently checked Omok bridge arms may descend below
   // their imported triangular approach profile. Neither has a crossing.
   if((elev(e.a)<nodes[e.a].z||elev(e.b)<nodes[e.b].z)&&
      (!(e.flags&2)||(e.way!=276658985ULL&&e.way!=276658986ULL)))return false;
   if(altered[k]&&std::abs(elev(e.a)-elev(e.b))>
      std::max(((e.way==470803539||e.way==379568696||e.way==379738968)?.109:.094)*e.len,
               std::abs(nodes[e.a].z-nodes[e.b].z))+.004)return false;
  }
  std::unordered_map<uint64_t,int> spans;
  for(int i=0;i<counts;i++){
   int x=i32(),y=i32(),road=i32(),seg=i32(),k=i32();
   if(x< -60||x>60||y< -60||y>60||road<0||road>=20000||seg<1||seg>=100000||
      k< -m||k>=m||!altered[k<0?-(k+1):k]||!spans.emplace(deckKey(x,y,road,seg),k).second)return false;
  }
  for(auto [j,h]:revised)nodes[j].z=h;
  for(int k=0;k<m;k++)if(altered[k])links[k].flags|=2;
  modelDecks=std::move(spans);
  return true;
 }
 // The paint location is separate from the lamp location and its phase.
 // Match only an approach with the original road, endpoint and signal.
 // Calibrated to the largest retained painted or lane-end setback.
 static constexpr double maxHoldMetres=42.;
 struct PaintedBar{double setback;int mark,upstream;};
 std::unordered_map<int,PaintedBar> stopBars;
 bool loadBars(const uint8_t* bytes,size_t size){
  if(!bytes||size<12||!stopBars.empty())return false;
  size_t at=0;
  auto read=[&]<class T>(T& v){std::memcpy(&v,bytes+at,sizeof(v));at+=sizeof(v);};
  auto integer=[&](){int v;read(v);return v;};
  int magic=integer(),n=integer(),count=integer();
  if((magic!=0x31534250&&magic!=0x32534250)||n!=int(links.size())||count<=0||count>n||size!=12+size_t(count)*32)return false;
  decltype(stopBars) matched;
  for(int i=0;i<count;i++){
   int k=integer(),group=integer(),node=integer();
   uint64_t way;read(way);float distance;read(distance);
   int mark=integer(),prior=integer();
   if(k<0||k>=n||group<0||links[k].b!=node||nodes[node].signal!=group||links[k].way!=way||
      prior<0||prior>=n||!(distance>=2.749&&distance<=(magic==0x31534250?34.:maxHoldMetres)+.001)||
      (mark<0&&(magic!=0x32534250||mark>=-2||mark< -1000001||distance<basicBar(k)+2.498))||
      (links[k].flags&(2|gradedFlag|coveredFlag|busOnlyFlag))||
      !matched.emplace(k,PaintedBar{distance,mark,prior}).second)return false;
  }
  stopBars=std::move(matched);
  controlledApproaches.clear();
  for(const auto& [edge,line]:stopBars)controlledApproaches[nodes[links[edge].b].signal].push_back(edge);
  return true;
 }
 // Dedicated negative range separates inferred walk clearances from
 // lane ends, physical paint IDs and fallback signal geometry.
 // Number of rows in this release of CrossingDecisions.csv. The
 // packing tools compare the snapshot to the actual register.
 static constexpr int crossingRecordCount=40281;
 static constexpr int firstCrossbar=-1000002;
 static bool crossingEstimate(int mark){return mark<=firstCrossbar;}
 // Arirang-ro 18-gil changes bearing just before the marked walk.
 // Its stop estimate must use one continuous arm. A sibling at the
 // same junction or an unrelated upstream curve cannot inherit it.
 bool reviewedApproach(int k,int prior,int record,double distance)const{
  if(k!=436995||prior!=439042||record!=26391||std::abs(distance-33.987)>.002||
     links[k].way!=379537218ULL||nodes[links[k].b].signal!=132)return false;
  double metres=links[k].len;
  for(int j:{436997,436999,439042}){
   if(j>=int(links.size())||links[j].b!=links[k].a||links[k].way!=links[j].way||
      nodes[links[j].a].signal>=0||(links[j].flags&(2|32|64|128))||
      dir(k).dot(dir(j))<.80)return false;
   k=j;
   if(j!=prior)metres+=links[j].len;
  }
  return metres<distance&&distance<metres+links[prior].len;
 }
 bool loadCrossbars(const uint8_t* bytes,size_t size){
  if(!bytes||size<16||stopBars.empty())return false;
  size_t at=0;
  auto read=[&]<class T>(T& v){std::memcpy(&v,bytes+at,sizeof(T));at+=sizeof(T);};
  auto integer=[&](){int32_t v;read(v);return int(v);};
  int n=int(links.size());
  if(integer()!=0x31425A50||integer()!=n||integer()!=int(stopBars.size()))return false;
  int count=integer();
  if(count<1||count>crossingRecordCount||size!=16u+32u*count)return false;
  std::vector<std::pair<int,PaintedBar>> pending;
  std::vector<bool> seen(crossingRecordCount);
  for(int i=0;i<count;i++){
   int k=integer(),group=integer(),node=integer();
   uint64_t way;read(way);float distance;read(distance);
   int record=integer(),prior=integer();
   if(k<0||k>=n||group<0||node!=links[k].b||nodes[node].signal!=group||nodes[links[k].a].signal==group||
      !way||links[k].way!=way||stopBars.count(k)||(i&&pending.back().first>=k)||
      !(distance>=basicBar(k)+2.498&&distance<=maxHoldMetres+.001)||
      record<0||record>=int(seen.size())||seen[record]||prior<0||prior>=n||
      links[prior].way!=way||((links[k].flags|links[prior].flags)&(2|32|64|128))||
      (k==436995?!reviewedApproach(k,prior,record,distance):dir(k).dot(dir(prior))<.953))return false;
   // The offset may run across several tiny graph edges. A navigated
   // route must actually include the recorded approach to use the hold.
   seen[record]=true;
   pending.push_back({k,{distance,firstCrossbar-record,prior}});
  }
  for(const auto& [edge,line]:pending){
   stopBars.emplace(edge,line);
   controlledApproaches[nodes[links[edge].b].signal].push_back(edge);
  }
  return true;
 }
 // Stops imported with bus legs identify a junction, not a stopping
 // line. Project an independently matched hold onto the actual bus path
 // only when the same signal, carriageway, direction and lane agree.
 // mark >= 0 is painted, -1 is the original pole, <= -2 an estimate.
 std::unordered_map<int,std::vector<int>> controlledApproaches;
 static double coachFront(const Stop& stop){return stop.mark==-1?8.4:6.15;}
 void matchCoachBars(Path& path,double origin,double arrival)const{
  for(size_t i=0;i<path.stops.size();++i){
   auto& pole=path.stops[i];
   auto found=controlledApproaches.find(pole.group);
   if(found==controlledApproaches.end()||pole.mark!=-1||pole.s<=origin+6.||
      pole.s>arrival+6.||pole.s>path.length())continue;
   int selected=-1;
   double along=0.;
   for(int k:found->second){
    auto& e=links[k];auto& bar=stopBars.at(k);
    XY axis=dir(k),pivot=nodes[e.b].p;
    auto right=XY{-axis.y,axis.x};
    const double width=e.width*((e.flags&8)?.5:.25);
    const double middle=(e.flags&8)?0.:width;
    XY centre=pivot-axis*bar.setback+right*middle;
    const auto check=path.nearest(centre,std::max(0.,pole.s-49.),pole.s);
    if(check.id<0||check.score>(width+.6)*(width+.6)||check.s<origin+6.65||
       check.s>arrival||pole.s-check.s<2.5||pole.s-check.s>45.||
       path.heading(check.s).dot(axis)<.947)continue;
    // A turn inside the junction can pull the coach away from the
    // inbound heading. Check the last section BEFORE the stopping line.
    auto delta=path.at(check.s).p-centre;
    if(std::abs(delta.dot(axis))>1.35||path.heading(check.s-5.).dot(axis)<.926||
       std::abs((path.at(pole.s).p-pivot).dot(axis))>13.)continue;
    if(selected>=0){selected=-1;break;}
    selected=k;along=check.s;
   }
   if(selected<0||(i&&path.stops[i-1].s+6.5>=along))continue;
   pole.s=along;pole.mark=stopBars.at(selected).mark;
  }
 }

 double basicBar(int k)const{return std::clamp(links[k].width*.51+3.,7.,13.);}
 // A narrow approach can join a much wider cross street. In that
 // case its own width misses the near traffic lanes. Require two
 // close-to-opposite, at-grade, two-way arms with consistent width.
 // This is a collision envelope only, never a measured stop stripe.
 struct CrossSection{
  int right=-1,left=-1;
  double limit=0.,stop=0.;
 };
 CrossSection acrossStreet(int k)const{
  const auto& e=links[k];
  constexpr int excluded=2|8|coveredFlag|gradedFlag|busOnlyFlag;
  // A single inbound carriageway can also feed a broad two-way
  // street (Yeongdong-daero into Bongeunsa-ro). Its outermost lane
  // can fall on either side of the reference axis.
  bool singleDirection=(e.flags&8)!=0;
  if(!e.way||(e.flags&(excluded&~8))||e.width<5.2||e.width>13.85||e.len<14.||
     nodes[e.a].signal>=0||nodes[e.b].signal<0||!activeLink(k))return {};
  if(singleDirection&&(e.lanes<2||e.lanes>4||e.width/e.lanes<2.8||e.width/e.lanes>3.8))return {};
  auto branch=[&](int j){
   const auto& leg=links[j];
   if(leg.b==e.a||!leg.way||(leg.flags&excluded)||leg.width<10.||
      leg.width<e.width+3.||leg.lanes<3||!activeLink(j))return false;
   if(leg.len>=4.)return true;
   // A kilometre tile seam can divide a long boulevard a few metres
   // from a signal. Require the very same axis, lanes and width to
   // continue beyond a non-junction split. Never extend an actual stub.
   const auto& split=nodes[leg.b];
   if(leg.len<.7||split.signal>=0||
      (std::abs(std::remainder(split.p.x,1000.))>.012&&
       std::abs(std::remainder(split.p.y,1000.))>.012))return false;
   int exits=0;bool straight=false;
   outgoing(leg.b,[&](int next){
    const auto& more=links[next];
    if(!activeLink(next)||more.b==leg.a)return;
    ++exits;
    straight=more.way==leg.way&&more.flags==leg.flags&&more.lanes==leg.lanes&&
             std::abs(more.width-leg.width)<.02&&more.len+leg.len>=12.&&
             dir(j).dot(dir(next))>.999;
   });
   return exits==1&&straight;
  };
  auto u=dir(k);
  CrossSection hit;
  int pairs=0;
  outgoing(e.b,[&](int j){
   if(!branch(j))return;
   auto v=dir(j);
   if(u.det(v)<.80)return;
   outgoing(e.b,[&](int a){
    if(a==j||!branch(a)||std::abs(links[a].width-links[j].width)>1.25)return;
    auto w=dir(a);
    if(v.dot(w)>-.966||u.det(w)>-.80)return;
    // Intersect the outer edge with each possible inbound lane.
    // Reverse the second axis to put both in the same frame.
    auto nearSide=[&](int road,XY axis){
     double sine=u.det(axis),cosine=u.dot(axis);
     double side=singleDirection?-std::abs(cosine)*(e.width*.5-1.4):
                    std::min(1.45*cosine,(e.width*.5-1.45)*cosine);
     return (links[road].width*.5-side)/sine;
    };
    double edge=std::max(nearSide(j,v),nearSide(a,w*(-1.)));
    // Keep the car centre on this approach. Very short arms still
    // need the light on the preceding link and are left for review.
    hit={j,a,edge,std::min(edge+2.8,double(e.len)-5.)};
    ++pairs;
   });
  });
  if(pairs!=1||hit.stop<basicBar(k)+1.5||hit.stop>23.9||hit.stop<hit.limit+2.5)return {};
  return hit;
 }
 // Where a narrow side street and a one-way fork meet at an acute
 // angle, the outer traffic lanes overlap well before the shared node.
 // Leave the turning envelope clear. This is only an estimate for
 // unmarked approaches. Registered stop lines always take precedence.
 double queueBar(int k)const{
  const auto& e=links[k];
  double hold=basicBar(k);
  if(stopBars.count(k))return hold;
  auto section=acrossStreet(k);
  if(section.right>=0)return section.stop;
  if(!e.way||(e.flags&(2|8|32|64|128))||e.width<=5.3||e.width>7.||e.len<18.||
     e.speed>8.34||nodes[e.a].signal>=0||nodes[e.b].signal<0)return hold;
  const auto u=dir(k);
  outgoing(e.b,[&](int j){
   const auto& branch=links[j];
   if((branch.flags&(2|8|32|64|128))!=8||branch.lanes!=2||branch.width<5.6||
      branch.width>7.4||branch.b==e.a||!activeLink(j))return;
   const auto v=dir(j);
   double cosine=u.dot(v),sine=u.det(v);
   if(cosine>-.865||sine<=.19||sine>=.5)return;
   // 3.42 m reserves two half-widths plus the projected overhang.
   // Require the entire queue position to lie on this approach.
   double separation=(lateral(j)-cosine*lateral(k)+3.42)/sine;
   if(separation>14.5&&separation<std::min({e.len-2.,branch.len-1.,29.}))
    hold=std::max(hold,separation-SeoulRoads::MotorStop);
  });
  return hold;
 }
 double barDistance(int k)const{
  auto found=stopBars.find(k);
  return found==stopBars.end()?queueBar(k):found->second.setback;
 }
 bool loadSpeeds(const uint8_t* bytes,size_t size){
  if(!bytes||size<12||size>12+8*links.size())return false;
  auto word=[&](size_t slot){int32_t v=0;std::memcpy(&v,bytes+slot*4,4);return v;};
  int n=word(2);
  if(word(0)!=0x31435053||word(1)!=int(links.size())||n<0||size!=12+8*size_t(n))return false;
  int prior=-1;
  for(int i=0;i<n;i++){
   int k=word(3+i*2),speed=word(4+i*2);
   if(k<=prior||k>=int(links.size())||speed<10||speed>90||speed>links[k].speed*3.6+.01)return false;
   prior=k;
  }
  for(int i=0;i<n;i++){
   auto& e=links[word(3+i*2)];e.speed=std::min(e.speed,word(4+i*2)/3.6);
  }
  return true;
 }

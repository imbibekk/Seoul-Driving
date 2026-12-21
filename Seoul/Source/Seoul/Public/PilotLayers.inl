// Overlay on the existing graph. A deck pair has two different positive
// OSM layers. Only its modeled height changes. All other topology, pavement
// and the sloped ties in the earlier bridge patch must still agree.
 bool separatedDecks=false;
 bool loadStacks(const uint8_t* data,size_t size){
  if(!data||size<28||separatedDecks||modelDecks.empty())return false;
  size_t pos=0;
  auto copy=[&]<class T>(T& v){std::memcpy(&v,data+pos,sizeof(T));pos+=sizeof(T);};
  auto integer=[&](){int32_t v;copy(v);return int(v);};
  auto number=[&](){float v;copy(v);return double(v);};
  int tag=integer(),n=integer(),m=integer(),vertices=integer(),changed=integer(),tiles=integer(),pairs=integer();
  if(tag!=0x31594c50||n!=int(nodes.size())||m!=int(links.size())||
     vertices<1||vertices>15000||changed<1||changed>30000||tiles<1||tiles>60000||
     pairs<1||pairs>3000||size!=28u+20u*(vertices+changed+tiles)+24u*pairs)return false;
  std::unordered_map<int,double> updates;
  for(int j=0;j<vertices;j++){
   int i=integer();XY p{number(),number()};double was=number(),now=number();
   if(i<0||i>=n||nodes[i].signal>=0||!((nodes[i].p-p).size2()<.0016&&
      std::abs(nodes[i].z-was)<.001&&now>was-19.01&&now<was+9.01&&was!=now)||
      !updates.emplace(i,now).second)return false;
  }
  auto height=[&](int i){auto it=updates.find(i);return it==updates.end()?nodes[i].z:it->second;};
  std::vector<uint8_t> flags(m);
  std::vector<int> altered;
  for(int j=0;j<changed;j++){
   int k=integer(),a=integer(),b=integer();uint64_t way;copy(way);
   if(k<0||k>=m||flags[k])return false;
   const auto& e=links[k];
   if(e.a!=a||e.b!=b||e.way!=way||(e.flags&(gradedFlag|coveredFlag|busOnlyFlag)))return false;
   // Uninterrupted one-way approaches to the short Guro station bridge.
   if(!(e.flags&2)&&(!(e.flags&8)||(way!=252928021ULL&&way!=440022721ULL&&
      way!=1512794710ULL&&way!=1512794711ULL)))return false;
   for(auto node:{a,b}){
    const double delta=height(node)-nodes[node].z;
    if(delta< -12.01&&(way!=228476234ULL&&way!=228476242ULL&&way!=1384129336ULL))return false;
    if(!(e.flags&2)&&(delta<-.001||delta>7.01))return false;
   }
   if(std::abs(height(a)-height(b))>std::max(.080*e.len,std::abs(nodes[a].z-nodes[b].z))+.003)return false;
   flags[k]=1;altered.push_back(k);
  }
  for(int k=0;k<m;k++){
   const auto& e=links[k];
   if(bool(flags[k])!=(updates.count(e.a)||updates.count(e.b)))return false;
  }
  decltype(modelDecks) spans;
  for(int j=0;j<tiles;j++){
   int x=integer(),y=integer(),road=integer(),segment=integer(),k=integer();
   if(x< -60||x>60||y< -60||y>60||road<0||road>=20000||segment<1||segment>=100000||
      k< -m||k>=m)return false;
   int edge=k<0?-(k+1):k;
   auto key=deckKey(x,y,road,segment);
   if(!flags[edge]||!spans.emplace(key,k).second)return false;
   auto prior=modelDecks.find(key);
   if(prior!=modelDecks.end()&&prior->second!=k)return false;
   flags[edge]=2;
  }
  for(int k:altered)if(flags[k]!=2)return false;
  std::unordered_map<uint64_t,bool> seen;
  for(int j=0;j<pairs;j++){
   int i=integer(),k=integer();double t=number(),s=number();int hi=integer(),lo=integer();
   if(i<0||i>=m||k<0||k>=m||i==k||(!flags[i]&&!flags[k])||
      !(links[i].flags&2)||!(links[k].flags&2)||hi<=lo||lo<=0||hi>12||
      !(t>0.&&t<1.&&s>0.&&s<1.)||!seen.emplace((uint64_t(i)<<32)|uint32_t(k),true).second)return false;
   auto& a=links[i];auto& b=links[k];
   XY u=nodes[a.a].p*(1.-t)+nodes[a.b].p*t;
   XY v=nodes[b.a].p*(1.-s)+nodes[b.b].p*s;
   double top=height(a.a)*(1.-t)+height(a.b)*t;
   double bottom=height(b.a)*(1.-s)+height(b.b)*s;
   if((u-v).size2()>.0016||top-bottom<6.096)return false;
  }
  for(auto [j,z]:updates)nodes[j].z=z;
  for(int k:altered)links[k].flags|=2;
  modelDecks.insert(spans.begin(),spans.end());
  separatedDecks=true;
  return true;
 }

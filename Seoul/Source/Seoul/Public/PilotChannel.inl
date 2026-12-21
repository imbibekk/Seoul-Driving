// Absence from the lane registry is evidence about typical movements,
// never a legal ban. The preference applies only to this directed turn.
std::unordered_set<uint64_t> advisoryLeft;
template<class Read> bool loadLeft(const Network& net,size_t size,size_t& pos,Read u32){
 if(size-pos<4)return false;
 auto count=u32();
 if(count>4096||size-pos!=8u*count)return false;
 uint64_t last=0;
 for(uint32_t k=0;k<count;k++){
  auto a=u32(),b=u32();
  if(a>=net.links.size()||b>=net.links.size()||!accepts(net,int(a))||!accepts(net,int(b))||
     !turn(net,int(a),int(b))||net.dir(int(a)).det(net.dir(int(b)))>-.759||
     ((net.links[a].flags|net.links[b].flags)&(2|32|64|128))||
     std::min(net.links[a].width,net.links[b].width)<5.39||
     (k&&pairId(int(a),int(b))<=last))return false;
  last=pairId(int(a),int(b));
  advisoryLeft.insert(last);
 }
 return true;
}

// A channel is a mapped one-way bypass of a surface right turn. Its two
// paths have the same endpoints. Access is still decided by the street
// graph, clearance, OSM turn relations and the car's turning envelope.
struct Channel {std::vector<int> direct,via;};
std::unordered_map<int,Channel> channels;
std::unordered_set<int> channelLinks;

template<class Read> bool loadChannels(const Network& net,size_t size,size_t& pos,Read u32){
 if(size-pos<4)return false;
 uint32_t count=u32();
 if(count>4096)return false;
 for(uint32_t i=0;i<count;i++){
  if(size-pos<8)return false;
  auto d=u32(),c=u32();
  if(!d||d>48||c<2||c>29||size-pos<4*(d+c))return false;
  Channel entry;
  std::unordered_set<int> seen;
  auto read=[&](std::vector<int>& path,unsigned length,bool direct){
   for(unsigned j=0;j<length;j++){
    auto id=u32();
    if(id>=net.links.size()||!accepts(net,int(id))||!seen.insert(int(id)).second)return false;
    const auto& link=net.links[id];
    if((link.flags&(2|32|64|128))||link.width<(direct?3.09:5.39))return false;
    if(direct&&(!(link.flags&8)||!(properties[id]&NoStart)))return false;
    if(j&&!turn(net,path.back(),int(id)))return false;
    path.push_back(int(id));
   }
   return true;
  };
  if(!read(entry.direct,d,true)||!read(entry.via,c,false))return false;
  int first=entry.via.front();
  if(net.links[first].a!=net.links[entry.direct.front()].a||
     net.links[entry.via.back()].b!=net.links[entry.direct.back()].b||
     net.dir(first).det(net.dir(entry.via.back()))<.59)return false;
  double mainLength=0.,turnLength=0.;
  for(int k:entry.via)mainLength+=net.links[k].len;
  for(int k:entry.direct){turnLength+=net.links[k].len;channelLinks.insert(k);}
  if(turnLength<12.9||turnLength>150.1||mainLength<turnLength+3.9||mainLength>201.1||
     !channels.emplace(first,std::move(entry)).second)return false;
 }
 return true;
}

// This costs a crossing only on the complete main-road path. A driver
// going straight, coming from the side or leaving early sees no cost.
template<class Next> double channelCost(const Network& net,int approach,int b,Next next)const{
 auto found=channels.find(b);
 if(found==channels.end())return 0.;
 const auto& c=found->second;
 for(size_t k=1;k<c.via.size();k++)if(next(c.via[k-1])!=c.via[k])return 0.;
 int out=next(c.via.back());
 // A destination partway along the main road lies before the merge.
 if(out<0||!turn(net,approach,c.direct.front())||!turn(net,c.direct.back(),out))return 0.;
 return 8.;
}

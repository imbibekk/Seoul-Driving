// The centred two-lane graph is retained for compatibility. Two surveyed
// approaches have a second incoming lane and a single opposing lane.
// Each cross section binds to both the simulated directions and its mesh.
struct Pocket{
 int approach,reverse,orientation;
 uint64_t part;
 double low,middle,separator,high,bar,length;
 // Explicit widths are independent of the number of usable car lanes.
 // Measured streets require a changing centre and edges on a link.
 struct Section{double low,middle,high;};
 int nominalLanes=0;
 std::vector<Section> survey;
 bool split=false;
 static double mergeGain(const Section& s){
  // One lane lies between the divider and the negative road edge.
  // Begin merging before there is insufficient room to travel abreast.
  double t=std::clamp((6.0-(s.middle-s.low))/2.15,0.,1.);
  return t*t*(3.-2.*t);
 }
 bool threeLanes(double along)const{
  return split&&mergeGain(at(orientation>0?along:length-along))>.50;
 }
 bool measured()const{return !survey.empty();}
 double half()const{return nominalLanes==4?6.9:3.2;}
 Section at(double along)const{
  const double u=std::clamp(along/length,0.,1.)*(survey.size()-1);
  const auto index=std::min(size_t(u),survey.size()-2);
  const double f=u-index;
  auto x=survey[index],y=survey[index+1];
  return {x.low+f*(y.low-x.low),x.middle+f*(y.middle-x.middle),x.high+f*(y.high-x.high)};
 }
 // Positive position is to the right in the reference direction.
 double line(double along,double q,bool driving)const{
  const auto sample=at(along);
  if(q<=-half())return sample.low+q+half();
  if(q>=half())return sample.high+q-half();
  if(driving&&split&&q<0.){
   // Both numbered lane variants converge onto the same real track.
   // The pavement itself still runs all the way to the measured edge.
   double deviation=(-q/half()-.5)*(1.-mergeGain(sample));
   return sample.middle-(sample.middle-sample.low)*(.5+deviation);
  }
  if(driving&&nominalLanes==2)return sample.middle+q; // Do not drive on an uncertain shoulder.
  return sample.middle+q*(q>=0.?sample.high-sample.middle:sample.middle-sample.low)/half();
 }
 double gain(double along)const{
  double v=std::clamp(along/std::min(13.,bar-.5),0.,1.);
  return v*v*(3.-2.*v);
 }
 // Convert a two-lane mesh's normal coordinate to physical metres. Extend
 // curbs and lamp posts with the new outer edge, without scaling them.
 double across(double along,double lateral)const{
  if(measured())return orientation*line(orientation>0?along:length-along,orientation*lateral,false);
  const double ref=3.2;
  double q=orientation*lateral;
  double target;
  if(q<=-ref)target=low+q+ref;
  else if(q<=0.)target=middle+(middle-low)*q/ref;
  else if(q<=ref*.5)target=middle+(separator-middle)*q/(.5*ref);
  else if(q<ref)target=separator+(high-separator)*(q/(.5*ref)-1.);
  else target=high+q-ref;
  return lateral+orientation*(target-q)*gain(orientation>0?along:length-along);
 }
};
std::vector<Pocket> pockets;
const Pocket* turnPocket(int x,int y,int road,int segment)const{
 if(pockets.empty()&&measuredProfiles.empty())return nullptr;
 const auto key=deckKey(x,y,road,segment);
 for(const auto& item:pockets)if(item.part==key)return &item;
 const auto found=profileMesh.find(key);
 return found==profileMesh.end()?nullptr:&measuredProfiles[found->second];
}
bool loadPockets(const uint8_t* bytes,size_t size){
 if(!bytes||size<8||!pockets.empty())return false;
 size_t pos=0;
 auto read=[&]<class T>(T& out){std::memcpy(&out,bytes+pos,sizeof(T));pos+=sizeof(T);};
 auto integer=[&](){int32_t v;read(v);return int(v);};
 auto num=[&](){float v;read(v);return double(v);};
 if(integer()!=0x314b5053)return false;
 int count=integer();
 if(count<1||count>1000||size!=8u+68u*count)return false;
 std::vector<Pocket> pending;
 for(int j=0;j<count;j++){
  int k=integer(),rev=integer(),a=integer(),b=integer();
  int x=integer(),y=integer(),road=integer(),segment=integer(),sign=integer();
  uint64_t way;read(way);
  if(k<0||k>=int(links.size())||rev<0||rev>=int(links.size())||k==rev||
     x< -60||x>60||y< -60||y>60||road<0||road>=100000||
     segment<1||segment>100000||(sign!=1&&sign!=-1))return false;
  const auto& v=links[k];const auto& w=links[rev];
  if(v.a!=a||v.b!=b||w.a!=b||w.b!=a||!way||v.way!=way||w.way!=way||
     (v.flags|w.flags)&(2|8|32|64|128)||v.lanes!=2||w.lanes!=2||
     !(std::abs(v.width-6.4)<.01&&std::abs(w.width-6.4)<.01))return false;
  Pocket row{k,rev,sign,deckKey(x,y,road,segment),num(),num(),num(),num(),num(),num(),0,{}};
  auto lane=[](double d){return d>=2.56&&d<=4.1;};
  if(!(row.low>=-6.&&row.low< -3.2&&row.middle> -1.4&&row.middle<.1&&
       row.high>4.45&&row.high<5.85&&lane(row.middle-row.low)&&lane(row.separator-row.middle)&&
       lane(row.high-row.separator)&&row.bar>13.&&row.bar<row.length-8.&&std::abs(row.length-v.len)<.015))return false;
  for(const auto& prior:pending)if(prior.approach==k||prior.approach==rev||prior.reverse==k||
       prior.reverse==rev||prior.part==row.part)return false;
  pending.push_back(row);
 }
 pockets.swap(pending);
 return pos==size;
}

// SRV1. Equal-distance samples from the verified divider records.
// Cross-check the reverse edge, mesh key, widths, endpoints and slope
// before installation. A bad payload leaves the other pockets untouched.
std::vector<Pocket> measuredProfiles;
// Store indices so copied graphs cannot retain pointers to the old graph.
std::vector<uint8_t> profileIndex;
std::unordered_map<uint64_t,size_t> profileMesh;
const Pocket* profileFor(int id)const{
 if(id<0||size_t(id)>=profileIndex.size()||!profileIndex[id])return nullptr;
 return &measuredProfiles[profileIndex[id]-1];
}
bool loadProfiles(const uint8_t* bytes,size_t size){
 if(!bytes||size<8||!measuredProfiles.empty()||pockets.empty())return false;
 size_t pos=0;
 auto read=[&]<class T>(T& out){std::memcpy(&out,bytes+pos,sizeof(T));pos+=sizeof(T);};
 auto integer=[&](){int32_t v;read(v);return int(v);};
 auto num=[&](){float v;read(v);return double(v);};
 if(integer()!=0x31565253)return false;
 const int count=integer();
 if(count<1||count>50)return false;
 std::vector<Pocket> pending;
 for(int ix=0;ix<count;ix++){
  if(size-pos<56)return false;
  int k=integer(),rev=integer(),a=integer(),b=integer();
  int x=integer(),y=integer(),road=integer(),segment=integer(),sign=integer();
  uint64_t way;read(way);
  int lanes=integer(),cuts=integer();
  const double length=num();
  if(k<0||k>=int(links.size())||rev< -1||rev>=int(links.size())||k==rev||
     x< -60||x>60||y< -60||y>60||road<0||road>99999||segment<1||segment>99999||
     (sign!=1&&sign!=-1)||(lanes!=2&&lanes!=4)||!(length>=70.&&length<=220.)||
     cuts<40||cuts>512||cuts!=int(std::ceil(length))+1||size-pos<12u*cuts)return false;
  const auto& v=links[k];
  const double width=lanes==4?13.8:6.4;
  if(v.a!=a||v.b!=b||!way||v.way!=way||v.lanes!=lanes||
     !(std::abs(v.width-width)<.01&&std::abs(length-v.len)<.01))return false;
  if(rev<0){
   if((v.flags&(2|8|32|64|128))!=8||lanes!=2||sign!=1)return false;
  }else{
   const auto& w=links[rev];
   if(w.a!=b||w.b!=a||w.way!=way||(v.flags|w.flags)&(2|8|32|64|128)||
      w.lanes!=lanes||!(std::abs(w.width-width)<.01))return false;
  }
  Pocket p{};p.approach=k;p.reverse=rev;p.part=deckKey(x,y,road,segment);
  p.orientation=sign;p.length=length;p.nominalLanes=lanes;
  for(int j=0;j<cuts;j++){
   const double low=num(),middle=num(),high=num();
   auto half=[](double d){return d>3.1&&d<7.1;};
   if(!half(middle-low)||!half(high-middle)||!(std::abs(middle)<8.5))return false;
   if((j==0||j==cuts-1)&&(std::abs(low+p.half())>.001||std::abs(high-p.half())>.001||std::abs(middle)>.001))return false;
   if(j>0){
    auto prior=p.survey.back();
    if(std::abs(prior.low-low)>.90||std::abs(prior.high-high)>.90||
       std::abs(prior.middle-middle)>.61)return false;
   }
   p.survey.push_back({low,middle,high});
  }
  auto conflicts=[&](const Pocket& r){
   return r.approach==k||r.approach==rev||r.reverse==k||(rev>=0&&r.reverse==rev)||r.part==p.part;
  };
  if(std::any_of(pockets.begin(),pockets.end(),conflicts)||std::any_of(pending.begin(),pending.end(),conflicts))return false;
  pending.push_back(std::move(p));
 }
 if(pos!=size)return false;
 measuredProfiles.swap(pending);
 profileIndex.assign(links.size(),0);
 for(size_t j=0;j<measuredProfiles.size();++j){
  const auto& p=measuredProfiles[j];
  profileIndex[p.approach]=uint8_t(j+1);
  if(p.reverse>=0)profileIndex[p.reverse]=uint8_t(j+1);
  profileMesh.emplace(p.part,j);
 }
 return true;
}

// SPL1. A through section bounded by the original four-lane approaches.
// Each row is joined to its predecessor, including across the mesh seam.
// The first/last cuts must exactly recover the unchanged street. Validate
// the entire chain before publishing any edge index or renderer binding.
bool loadSplits(const uint8_t* data,size_t size){
 if(!data||size<16||profileIndex.size()!=links.size()||measuredProfiles.empty())return false;
 size_t cursor=0;
 auto read=[&]<class T>(T& out){std::memcpy(&out,data+cursor,sizeof(T));cursor+=sizeof(T);};
 auto integer=[&](){int32_t v;read(v);return int(v);};
 auto number=[&](){float v;read(v);return double(v);};
 if(integer()!=0x314c5053||integer()!=int(links.size()))return false;
 int n=integer(),total=integer();
 if(n<1||n>120||size_t(n)+measuredProfiles.size()>255||total<2*n||total>512*n||
    size!=16u+52u*n+12u*total)return false;
 std::vector<Pocket> proposed;
 int node=-1;
 Pocket::Section previous{-6.9,0.,6.9};
 int single=0;
 for(int i=0;i<n;i++){
  if(size-cursor<52)return false;
  int k=integer(),r=integer(),a=integer(),b=integer(),x=integer(),y=integer();
  int index=integer(),segment=integer(),orientation=integer();
  uint64_t way;read(way);
  int cuts=integer();double length=number();
  if(k<0||r<0||k==r||k>=int(links.size())||r>=int(links.size())||profileIndex[k]||profileIndex[r]||
     x< -60||x>60||y< -60||y>60||index<0||index>99999||segment<1||segment>99999||
     (orientation!=1&&orientation!=-1)||!way||a==b||(i&&a!=node)||
     !(length>=8.&&length<=110.)||cuts!=int(std::ceil(length))+1||size-cursor<12u*cuts)return false;
  const auto& v=links[k];const auto& w=links[r];
  if(v.a!=a||v.b!=b||w.a!=b||w.b!=a||v.way!=way||w.way!=way||v.lanes!=4||w.lanes!=4||
     ((v.flags|w.flags)&(2|8|32|64|128))||!(std::abs(v.len-length)<.01&&
       std::abs(v.width-13.8)<.01&&std::abs(w.width-13.8)<.01))return false;
  Pocket p{};p.approach=k;p.reverse=r;p.part=deckKey(x,y,index,segment);
  p.orientation=orientation;p.length=length;p.nominalLanes=4;p.split=true;
  auto conflicts=[&](const Pocket& q){
   return q.approach==k||q.approach==r||q.reverse==k||q.reverse==r||q.part==p.part;
  };
  if(profileMesh.count(p.part)||std::any_of(pockets.begin(),pockets.end(),conflicts)||
     std::any_of(proposed.begin(),proposed.end(),conflicts))return false;
  for(int j=0;j<cuts;j++){
   double lo=number(),mid=number(),hi=number();
   if(!(lo>=-8.01&&hi<=8.01&&std::abs(mid)<=1.501&&mid-lo>=2.759&&mid-lo<=7.351&&
        hi-mid>=5.649&&hi-mid<=7.501))return false;
   double maxStep=j?.421:.001;
   if(std::abs(lo-previous.low)>maxStep||std::abs(mid-previous.middle)>maxStep||
      std::abs(hi-previous.high)>maxStep)return false;
   if(mid-lo<=3.85)++single;
   previous={lo,mid,hi};
   p.survey.push_back(previous);
  }
  total-=cuts;node=b;proposed.push_back(std::move(p));
 }
 if(total||cursor!=size||single<30||std::abs(previous.low+6.9)>.001||
    std::abs(previous.middle)>.001||std::abs(previous.high-6.9)>.001)return false;
 for(auto& p:proposed){
  size_t index=measuredProfiles.size();
  profileIndex[p.approach]=profileIndex[p.reverse]=uint8_t(index+1);
  profileMesh.emplace(p.part,index);
  measuredProfiles.push_back(std::move(p));
 }
 return true;
}

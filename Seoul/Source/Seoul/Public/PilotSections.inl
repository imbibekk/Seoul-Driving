// Consistent lane sections for routing and rendered tiles. Binary keys are
// (tile, road index) plus every directed edge's original way and endpoints.
private:
 struct Section{double before,after;int oldLanes,newLanes,first,last;bool one;};
 std::unordered_map<uint64_t,Section> modelSections;
public:
 bool bindSection(int x,int y,int road,int segment,bool one,double& width,int& lanes)const{
  if(modelSections.empty())return true;
  auto it=modelSections.find(deckKey(x,y,road,0));
  if(it==modelSections.end())return true;
  const auto& s=it->second;
  if(s.first&&(segment<s.first||segment>s.last))return true;
  if(one!=s.one||lanes!=s.oldLanes||!(std::abs(width-s.before)<.02))return false;
  width=s.after;lanes=s.newLanes;return true;
 }
 bool loadSections(const uint8_t* data,size_t size){
  if(!data||size<16||!modelSections.empty())return false;
  size_t pos=0;
  auto copy=[&]<class T>(T& out){std::memcpy(&out,data+pos,sizeof(T));pos+=sizeof(T);};
  auto integer=[&](){int value;copy(value);return value;};
  auto number=[&](){float value;copy(value);return double(value);};
  int tag=integer(),m=integer(),sections=integer(),arcs=integer();
  if(tag!=0x324e4c50||m!=int(links.size())||sections<1||sections>10000||
     arcs<sections||arcs>m||size!=16+52u*sections+12u*arcs)return false;
  decltype(modelSections) pending;
  std::unordered_map<int,uint64_t> byLink;
  for(int i=0;i<sections;i++){
   if(size-pos<52)return false;
   int x=integer(),y=integer(),road=integer(),first=integer(),last=integer();uint64_t way;copy(way);
   int old=integer(),lanes=integer(),one=integer();
   double from=number(),to=number();int count=integer();
   if(x< -60||x>60||y< -60||y>60||road<0||road>=1048576||!way||
      first<0||last<first||last>100000||(first==0&&last!=0)||
      one<0||one>1||(first&&count!=(last-first+1)*(one?1:2))||old<1||old>8||lanes<1||lanes>10||old==lanes||(!one&&lanes%2)||
      !(from>=3.14&&from<=36.&&to/lanes>=2.75&&to/lanes<=3.9&&to<=36.)||
      count<1||count>arcs||size-pos<12u*count)return false;
   // Widening is restricted to the verified Olympic-daero seam
   // and the northbound three-lane main road beside the Seogang ramp.
   const bool olympic=way==525738552ULL&&old==1&&lanes==4&&one&&std::abs(to-12.8)<.01;
   const bool seogang=way==620357094ULL&&x==-5&&y==3&&road==117&&first==1&&last==2&&
     old==1&&lanes==3&&one&&count==2&&std::abs(from-3.2)<.01&&std::abs(to-9.6)<.01;
   // The two-way Godeok section is corroborated by paired national
   // approach links, three city crossings and the adjoining tile.
   const bool dongnam=way==901451823ULL&&x==15&&y==0&&road==32&&first==1&&last==13&&
     old==2&&lanes==4&&!one&&count==26&&std::abs(from-6.4)<.01&&std::abs(to-13.8)<.01;
   // Uicheon-ro. Paired ITS links 1090001004 and 1090000904 meet
   // at the end of this approach. Both carry two lanes. The next
   // segment upstream loses one, so do not expand the entire way.
   const bool uicheon=way==519597813ULL&&x==4&&y==-8&&road==296&&first==17&&last==19&&
     old==2&&lanes==4&&!one&&count==6&&std::abs(from-6.4)<.01&&std::abs(to-12.16)<.01;
   if(to>from+.01&&!olympic&&!seogang&&!dongnam&&!uicheon)return false;
   auto key=deckKey(x,y,road,0);
   if(!pending.emplace(key,Section{from,to,old,lanes,first,last,bool(one)}).second)return false;
   for(int j=0;j<count;j++){
    int k=integer(),a=integer(),b=integer();
    if(k<0||k>=m||!byLink.emplace(k,key).second)return false;
    if(seogang&&k!=(j==0?190754:191447))return false;
    if(uicheon){
     static constexpr int ids[]={491610,491611,491612,491613,491614,489535};
     if(k!=ids[j])return false;
    }
    if(dongnam){
     static constexpr int pair[]={370546,370548,370549,370550,370551,370553,370554,370555,
       370556,370557,370558,370559,370560,370561,370562,370563,370564,370565,370566,370567,
       370568,370570,370571,370450,370451,370439};
     if(k!=pair[j])return false;
    }
    const auto& e=links[k];
    if(e.a!=a||e.b!=b||e.way!=way||e.lanes!=old||bool(e.flags&8)!=bool(one)||
       (e.flags&(gradedFlag|coveredFlag|busOnlyFlag))||!(std::abs(e.width-from)<.02))return false;
   }
  }
  if(int(byLink.size())!=arcs||pos!=size)return false;
  modelSections.swap(pending);
  for(auto& pair:byLink){
   auto& e=links[pair.first];const auto& patch=modelSections.at(pair.second);
   e.lanes=patch.newLanes;e.width=patch.after;
  }
  return true;
 }

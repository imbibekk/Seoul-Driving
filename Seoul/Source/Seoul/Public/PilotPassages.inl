// Additional directed tunnel ways and the exact surface approach segments
// they replace. Original link ordinals are stable for signal and bus indices.
private:
 struct GradeSample{double t,z;};
 using GradeTable=std::unordered_map<int,std::vector<GradeSample>>;
 GradeTable approachGrades;
 int firstSurfaceGrade=std::numeric_limits<int>::max();
 double profileAt(const std::vector<GradeSample>& row,double at)const{
  auto it=std::lower_bound(row.begin()+1,row.end(),at,[](const auto& a,double station){return a.t<station;});
  if(it==row.end())return row.back().z;
  const auto& a=*(it-1);
  return a.z+(it->z-a.z)*((at-a.t)/(it->t-a.t));
 }
public:
 // Retain original road IDs, turn permissions and surface classification.
 // Only ungraded, one-way feeders explicitly sampled by the compiler qualify.
 bool registerSurfaceGrade(int id,uint64_t way,int intervals,const double* values){
  if(id<0||id>=int(links.size())||intervals<2||!values||approachGrades.count(id))return false;
  const auto& e=links[id];
  if(e.flags!=24||e.way!=way||e.len/intervals>2.51||e.len<1.)return false;
  const auto z0=nodes[e.a].z,z1=nodes[e.b].z;
  if(std::abs(values[0]-z0)>.002||std::abs(values[intervals]-z1)>.002)return false;
  std::vector<GradeSample> row;
  for(int i=0;i<=intervals;i++){
   double z=i==0?z0:(i==intervals?z1:values[i]);
   if(!std::isfinite(z)||(i&&std::abs(z-row.back().z)*intervals>e.len*.18))return false;
   row.push_back({double(i)/intervals,z});
  }
  approachGrades.emplace(id,std::move(row));
  firstSurfaceGrade=std::min(firstSurfaceGrade,id);
  return true;
 }
 template<class Height> int registerLandings(Height ground){
  int fitted=0;
  for(size_t k=0;k<links.size();k++){
   const auto& road=links[k];
   if((road.flags&(2|gradedFlag))!=2||road.len<=245.)continue;
   auto a=nodes[road.a],b=nodes[road.b];
   if(!longLanding(a.p,b.p))continue;
   auto& row=approachGrades[int(k)];row.clear();
   int n=int(std::ceil(road.len/1.5));
   double ha=a.z-ground(a.p),hb=b.z-ground(b.p);
   for(int j=0;j<=n;j++){
    double t=double(j)/n;
    row.push_back({t,expressHeight(ground(a.p+(b.p-a.p)*t),ha,hb,t*road.len,road.len)});
   }
   ++fitted;
  }
  return fitted;
 }
 bool loadPassages(const uint8_t* data,size_t size,const uint8_t* added,size_t count,bool shared=false){
  // Apply the two-way tunnels after the original one-way graph and
  // lane surveys. A later packet cannot change an earlier profile.
  if(!data||!added||size<16||count<20||shared!=(!approachGrades.empty()))return false;
  size_t pos=0;
  auto copy=[&]<class T>(T& out){std::memcpy(&out,data+pos,sizeof(T));pos+=sizeof(T);};
  auto integer=[&](){int value;copy(value);return value;};
  auto number=[&](){float value;copy(value);return double(value);};
  int tag=integer(),n=integer(),m=integer(),patches=integer();
  if(tag!=0x31525750||n!=int(nodes.size())||m!=int(links.size())||patches<1||patches>12000)return false;
  std::unordered_map<int,double> adjusted;
  GradeTable tables;
  struct Plate{int id,lanes;double width;};
  std::vector<Plate> widths;
  auto remember=[&](int k,double h){
   if(!(std::abs(nodes[k].z-h)<17.))return false;
   return std::abs(adjusted.emplace(k,h).first->second-h)<.003;
  };
  for(int i=0;i<patches;i++){
   if(size-pos<40)return false;
   int k=integer(),a=integer(),b=integer();
   uint64_t way;copy(way);
   double za=number(),zb=number(),width=number();int lanes=integer(),length=integer();
   if(k<0||k>=m||approachGrades.count(k)||(!widths.empty()&&k<=widths.back().id))return false;
   // A deck crossing may regrade an existing narrow service road.
   // Preserve its original width and number of lanes exactly.
   bool narrow=lanes==1&&links[k].lanes==1&&std::abs(width-3.84)<.001&&
               std::abs(links[k].width-width)<.001;
   if(lanes<1||lanes>8||!(width>=3.14&&width/lanes>2.79&&(width/lanes<3.81||narrow))||
      length<0||length>2000||size-pos<8u*length)return false;
   auto& e=links[k];
   if(a!=e.a||b!=e.b||way!=e.way||(e.flags&(2|gradedFlag|coveredFlag|busOnlyFlag))!=0||
      !remember(a,za)||!remember(b,zb))return false;
   auto& samples=tables[k];
   samples.reserve(length+2);
   samples.push_back({0.,za});
   for(int j=0;j<=length;j++){
    double station=j==length?1.:number(),level=j==length?zb:number();
    auto& prev=samples.back();
    double run=(station-prev.t)*e.len;
    if(!(station<=1.&&run>.075&&run<5.&&std::abs(level-prev.z)<(way==1137552050ULL?.130:.122)*run+.01))return false;
    samples.push_back({station,level});
   }
   widths.push_back({k,lanes,width});
  }
  if(pos!=size)return false;
  // A heading change at an existing junction must remain level with the
  // unchanged lane. Never pull an independent street down into a trench.
  std::vector<uint8_t> lowered(n);
  for(auto [j,h]:adjusted)if(std::abs(nodes[j].z-h)>.032){
   if(nodes[j].signal>=0)return false;
   lowered[j]=1;
  }
  for(int k=0;k<m;k++)if((lowered[links[k].a]||lowered[links[k].b])&&!tables.count(k))return false;
  // loadFeeders validates heights at the new portals against the amended
  // profile. Restore them if any part of the supplemental graph is bad.
  for(auto& item:adjusted)std::swap(nodes[item.first].z,item.second);
  if(!loadFeeders(added,count,true)){
   for(auto& item:adjusted)std::swap(nodes[item.first].z,item.second);
   return false;
  }
  for(auto [id,lanes,width]:widths){
   auto& e=links[id];
   e.flags|=gradedFlag;e.lanes=lanes;e.width=width;
  }
  approachGrades.merge(tables);
  return true;
 }

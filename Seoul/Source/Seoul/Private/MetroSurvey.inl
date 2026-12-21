// Apply source-checked fields to the original buffers before they are parsed.
// Every change is guarded by an exact check against the expected original bytes.
bool priorSurvey=false,surveyReview=false;
struct FieldEdit{int offset,length;uint32 oldBits,newBits;};
TMap<FString,TArray<FieldEdit>> revised;
struct PlazaTree{P p;int species;double size;};
struct PlazaSeat{P p,u,extent;};
TArray<PlazaTree> plazaTrees;
TArray<PlazaSeat> plazaSeats;
TArray<uint8> plazaFloor;
bool readSurvey(){
 if(priorSurvey)return true;
 Bytes fields;
 if(!fields.load(TEXT("Survey/Corrections.bin"))||fields.i()!=0x53565231)return false;
 int additions=fields.i(),files=fields.i(),total=0;
 if(additions<0||additions>20000||files<1||files>6000)return false;
 for(int i=0;i<additions;i++){
  P at=fields.point();DistantTower tower{at,0.,fields.f(),fields.f(),fields.f()};
  towers.FindOrAdd(cell(at)).Add(tower);
 }
 for(int i=0;i<files;i++){
  if(fields.n+36>fields.b.Num())return false;
  ANSICHAR fileName[33]={};FMemory::Memcpy(fileName,fields.b.GetData()+fields.n,32);fields.n+=32;
  const FString label(UTF8_TO_TCHAR(fileName));int rows=fields.i();
  if(rows<=0||rows>100000||revised.Contains(label))return false;
  auto& list=revised.Add(label);
  for(int j=0;j<rows;j++){
   FieldEdit row{fields.i(),fields.i(),fields.get<uint32>(),fields.get<uint32>()};
   if(row.offset<0||(row.length!=1&&row.length!=4))return false;
   list.Add(row);
  }
  total+=rows;
 }
 if(!FParse::Param(FCommandLine::Get(),TEXT("OriginalLinks"))){
  for(const TCHAR* sourceFile:{TEXT("PilotAlignment.bin"),TEXT("PilotApproaches.bin"),TEXT("PilotMeasured.bin"),TEXT("PilotCurves.bin"),TEXT("PilotUicheon.bin")}){
  Bytes coordinates;
  std::vector<SeoulRoads::Network::PointEdit> patches;
  if(!coordinates.load(sourceFile)||
     !SeoulRoads::Network::readAlignment(coordinates.b.GetData(),coordinates.b.Num(),patches,FCString::Strcmp(sourceFile,TEXT("PilotMeasured.bin"))==0))return false;
  for(const auto& patch:patches){
   auto& list=revised.FindOrAdd(FString(UTF8_TO_TCHAR(patch.name)));
   list.Add(FieldEdit{patch.offset,4,patch.from,patch.to});
  }
  UE_LOG(LogTemp,Display,TEXT("PILOT_ALIGNMENT %d coordinate fields"),int(patches.size()));
  }
 }
 UE_LOG(LogTemp,Display,TEXT("SURVEY_LOADED edits %d files %d towers %d"),total,files,additions);
 return fields.n==fields.b.Num()&&FFileHelper::LoadFileToArray(plazaFloor,*path(TEXT("Survey/Levels.bin")))&&plazaFloor.Num()==280*2160;
}
bool corrected(Bytes& input,const FString& fileName,bool compressed=false)const{
 if(!input.load(fileName,compressed))return false;
 if(auto* patch=revised.Find(fileName))for(const FieldEdit& row:*patch){
  if(row.offset>input.b.Num()-row.length||FMemory::Memcmp(&row.oldBits,input.b.GetData()+row.offset,row.length)){
   UE_LOG(LogTemp,Error,TEXT("SURVEY_MISMATCH %s @%d"),*fileName,row.offset);
   return false;
  }
  FMemory::Memcpy(input.b.GetData()+row.offset,&row.newBits,row.length);
 }
 return true;
}
double plazaRise(P p)const{
 if(priorSurvey||p.X< -60.||p.X>=10.||p.Y< -130.||p.Y>=410.)return 0.;
 return .001*plazaFloor[int((p.X+60.)*4)+280*int((p.Y+130.)*4)];
}
bool plazaBlocked(P p,double radius)const{
 if(priorSurvey||p.X< -61.||p.X>10.||p.Y< -130.||p.Y>411.)return false;
 if(radius>.65&&plazaRise(p)>0.)return true;
 for(const auto& seat:plazaSeats){
  P d=p-seat.p;
  if(FMath::Abs(d|seat.u)<seat.extent.X+radius&&FMath::Abs(cross(d,seat.u))<seat.extent.Y+radius)return true;
 }
 return false;
}
bool buildSquare(Builder& b){
 Bytes file;if(!file.load(TEXT("Survey/Plaza.bin"))||file.i()!=0x47574831)return false;
 int count=file.i(),nt=file.i(),ns=file.i();
 if(count<0||count>200000||nt<0||nt>400||ns<0||ns>2000||file.b.Num()!=16+40*count+16*nt+24*ns)return false;
 for(int i=0;i<count;i++){
  b.ink(file.i());auto vertex=[&](){P a=file.point();return pos(a,file.f());};
  V a=vertex(),d=vertex(),e=vertex();bool slab=FMath::Max3(a.Z,d.Z,e.Z)<.6&&FMath::Max(FMath::Abs(a.Z-d.Z),FMath::Abs(a.Z-e.Z))<.027
   &&FMath::Abs(int(b.color.R)-int(b.color.B))<42&&((d-a)^(e-a)).SizeSquared()>.28;
  b.face(slab?CivicStone:Heritage,a,d,e,e,P(0,0),P(1,1),true,slab);
 }
 for(int i=0;i<nt;i++){
  PlazaTree item{file.point(),file.i(),file.f()};
  if(item.species<0||item.species>10)return false;
  plazaTrees.Add(item);
 }
 for(int i=0;i<ns;i++)plazaSeats.Add(PlazaSeat{file.point(),file.point(),file.point()});
 // Instrument plinths are part of the map mesh. Fit the bronze instruments to their centres.
 auto ring=[&](P site,double z,V u,V v,double r,double thick){
  V mid=pos(site,z);b.ink(0xab8646);
  for(int i=0;i<36;i++){
   auto at=[&](int j){return u*cos(j*PI/18.)+v*sin(j*PI/18.);};
   V a=at(i),d=at(i+1),side=(u^v)*thick*.47;
   b.face(MetalTint,mid+a*r+side,mid+d*r+side,mid+d*r-side,mid+a*r-side);
   for(double sign:{1.,-1.})b.face(MetalTint,mid+a*r+side*sign,mid+d*r+side*sign,mid+d*(r-thick)+side*sign,mid+a*(r-thick)+side*sign);
  }
 };
 V xx(1,0,0),yy(0,1,0),zz(0,0,1);
 P globe(-7.596,151.195);
 for(int i=0;i<4;i++)ring(globe,1.82,xx*cos(i*PI*.25)+yy*sin(i*PI*.25),zz,.588+i*.024,.032);
 ring(globe,1.82,xx,yy,.718,.048);ring(globe,1.82,xx,yy*.71+zz*.704,.688,.046);
 for(int i=0;i<2;i++)b.box(MetalTint,globe+P(i?.49:-.49,0),1.12,.064,.074,.72);
 P gauge(-7.641,147.287);
 for(int j=0;j<3;j++)ring(gauge,1.18+.24*j,xx,yy,.201,.039);
 b.ink(0x625043);
 for(int i=0;i<24;i++){auto p=[&](int j){return gauge+P(cos(j*PI/12),sin(j*PI/12))*.18;};b.face(MetalTint,pos(p(i),1.12),pos(p(i+1),1.12),pos(p(i+1),1.66),pos(p(i),1.66));}
 P dial(-7.799,143.068);
 for(int i=0;i<11;i++)ring(dial,1.2+.023*i,xx,yy,.215+i*.026,.047);
 b.box(MetalTint,dial,1.12,.048,.048,.55);
 auto type=[&](int id,P p,P u,double width,double h,double z,double u0,double u1){
  b.color=FColor::White;P a=p-u*width*.5,d=p+u*width*.5;
  b.face(GwangText,pos(a,z),pos(d,z),pos(d,z+h),pos(a,z+h),P(u0,(id+.996)/8.),P(u1,(id+.004)/8.));
 };
 type(0,P(-7.72,123.135),P(1,0),4.61,1.32,1.16,.23,.77);
 type(1,P(-4.37,339.866),P(1,0),3.82,1.04,5.4,.21,.79);
 type(3,P(-39.,103.4),P(1,0),4.2,.94,.29,.16,.84);
 b.ink(0x383938);b.box(Heritage,P(-39.,103.321),.192,4.31,.148,1.12);
 type(5,P(-5.1,300.164),P(-1,0),2.36,.672,2.61,.3,.7);
 type(5,P(-5.1,300.418),P(1,0),2.36,.672,2.61,.3,.7);
 // The KT West LED screens wrap the two street corners. The centre section is left clear.
 auto display=[&](P a,P d,P e,P f){
  P pathPts[]={a,d,e,f};double along=0.;
  for(int j=0;j<3;j++){
   P start=pathPts[j],end=pathPts[j+1],u=(end-start).GetSafeNormal(),outward(-u.Y,u.X);
   double len=(end-start).Size();
   b.ink(0x282c31);b.beam(Heritage,(start+end)*.5,u,12.03,len+.15,.26,19.64);
   b.ink(0xb1b9bc);b.beam(MetalTint,(start+end)*.5,u,31.81,len+.17,1.1,.29);
   start+=outward*.158-u*.07;end+=outward*.158+u*.07;
   b.color=FColor::White;
   b.face(GwangSky,pos(start,12.25),pos(end,12.25),pos(end,31.45),pos(start,31.45),P(along/46.1,1),P((along+len)/46.1,0));
   along+=len;
  }
 };
 auto wrap=[&](P start,P corner,P side,P finish){
  double faceLen=46.1-(corner-side).Size()-11.;
  display(corner+(start-corner).GetSafeNormal()*faceLen,corner,side,side+(finish-side).GetSafeNormal()*11.);
 };
 wrap(P(58.,210.),P(59.28,247.43),P(64.31,251.27),P(92.,250.76));
 // Reverse the northern corner so both faces have outward normals.
 P nose(57.79,163.93),edge(62.35,160.43);
 display(edge+P(10.998,-.195),edge,nose,nose+P(.01745,.999848)*(35.1-(edge-nose).Size()));
 b.ink(0x343b40);b.beam(Heritage,P(59.04,7.9),P(.0126,.99992),23.,37.,.36,4.7);
 type(4,P(58.71,7.9),P(.0126,.99992),36.4,4.43,23.14,.014,.986);
 b.ink(0x373839);b.beam(Heritage,P(-59.32,158.07),P(.01159,.99993),10.08,21.9,.49,3.67);
 type(6,P(-59.042,158.07),P(-.01159,-.99993),21.7,3.59,10.12,.16,.84);
 // The contemporary history museum uses narrow translucent channels on its west face.
 for(int i=0;i<181;i++){
  double y=-20.85+i*.326;
  P p(58.965+.01256*(y+21.23),y);
  b.ink(i%5==1?0x9daeb3:i%3?0xb9c5c7:0xa7b8ba);
  if(i<48||i>90)b.beam(Heritage,p,P(.01256,.99992),5.4,.311,.13,14.58);
  b.beam(Heritage,p,P(.01256,.99992),20.1,.311,.13,12.51);
 }
 for(int j=0;j<9;j++){
  b.ink(0x989b99);b.box(Heritage,P(57.3,6.5*j-18),.09,.51,.53,5.37);
 }
 b.ink(0xc6cbc6);b.beam(Heritage,P(57.3,8.3),P(.01256,.99992),5.13,59.7,4.2,.49);
 // Vertical glazing fins on the public face of KT West flank the two screens.
 for(int k=0;k<=58;k++){
  double y=164.12+83.08*k/58.;P point(58.21+(y-164.12)*.01745-.164,y);
  bool centreZone=y>194.&&y<217.;
  b.ink(centreZone?0x78888e:k%4==1?0xbec8ca:0x9aa3a6);
  b.box(MetalTint,point,centreZone?1.:32.1,centreZone?.19:.39,k%4==1?.19:.092,centreZone?68.8:37.7);
  if(!centreZone)b.box(MetalTint,point,.14,.19,.093,11.87);
 }
 for(int k=0;k<4;k++){
  b.ink(0x93a5ab);b.box(MetalTint,P(58.11,205.72),4.6+.18*k,3.95-.55*k,17.4,.177);
 }
 UE_LOG(LogTemp,Display,TEXT("PLAZA_MESH faces %d trees %d fixtures %d"),count,nt,ns);
 return file.n==file.b.Num();
}

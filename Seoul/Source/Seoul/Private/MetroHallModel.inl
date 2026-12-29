// Schematic interior at the selected entrance. A common, local floor
// plan keeps every line walkable without purporting to survey a station.
void fitHall(){
 const auto& site=platforms[hallIndex];
 const uint32 band=SeoulHall::stripes[site.line];
 // Atlas IDs for 호선, 타는 곳, 나가는 곳, 교통카드 충전 and 승차권.
 // Tests/station_halls.py verifies these against the shipped glyph order.
 const auto cue=[](std::initializer_list<uint16> ids){
  Sign s;for(auto glyph:ids)s.ids.Add(glyph);return s;
 };
 const Sign lineName=cue({uint16(5+site.line),1741,902});
 const Sign platformSign=cue({1547,344,129}),streetSign=cue({260,70,344,129});
 const Sign recharge=cue({144,1588,1458,439,1436,1256}),ticket=cue({987,1374,155});
 const double extent=SeoulHall::end,side=SeoulHall::side,bar=SeoulHall::bar;
 const P along=hallAxis,across(-along.Y,along.X);
 auto at=[&](double x,double y){return hallOrigin+along*x+across*y;};
 auto pt3=[&](double x,double y,double z){return pos(at(x,y),hallZ+z);};
 Builder b(pt3(0.,0.,0.));
 auto plate=[&](uint32 c,double x,double y,double z,double w,double d,double h,int material=Heritage){
  b.ink(c);b.beam(material,at(x,y),along,hallZ+z,w,d,h);
 };
 auto lineBar=[&](uint32 c,V a,V d,double w,double depth){
  b.ink(c);railBeam(b,MetalTint,a,d,w,depth);
 };
 // Polished masonry, a stainless perimeter and a scored ceiling.
 plate(0xaba79f,extent*.5,0,-.15,extent,side*2.,.15,CivicStone);
 plate(0x2f3537,extent*.5,0,3.884,extent+.2,side*2.+.24,.14);
 for(int i=0;i<56;++i){
  double x=(i+.5)*extent/56.;
  plate(0xabaea8,x,0.,3.841,extent/56.-.014,side*2.,.053,MetalTint);
 }
 for(double y:{-4.82,-1.74,1.74,4.82}){
  plate(0x454f55,extent*.5,y,3.764,extent,.42,.092,MetalTint);
  for(int i=0;i<11;i++){
   double x=1.15+i*2.31;
   plate(0xa5afaf,x,y,3.741,2.16,.286,.034,MetalTint);
   for(double tube:{-.077,.077})
    plate(0xdfe2db,x,y+tube,3.734,2.10,.054,.039,Light);
   for(double edge:{-.157,.157})
    plate(0xd4d5cf,x,y+edge,3.732,2.22,.025,.057,MetalTint);
  }
 }
 for(int i=0;i<5;i++){
  double x=2.3+5.1*i;
  plate(0x333d44,x,0.,3.785,1.362,.61,.064);
  for(int j=-4;j<=4;j++)
   plate(0xbfc3bd,x,j*.062,3.772,1.31,.021,.025,MetalTint);
 }
 for(int dir:{-1,1}){
  const double s=dir;
  plate(0x666662,extent*.5,s*(side+.083),0.,extent+.26,.16,3.97);
  for(int i=0;i<33;i++)for(int row=0;row<3;row++){
   const double size=extent/33.;
   uint32 tone=0xd9d7d0-((i*5+row*7)%4)*0x030302;
   plate(tone,(i+.5)*size,s*(side+.014),.16+row*1.2,size-.009,.045,1.19);
  }
  plate(0x555c5e,extent*.5,s*side,0.,extent,.095,.192,MetalTint);
  plate(band,extent*.5,s*(side-.014),1.69,extent,.061,.299);
  plate(band,extent*.5,s*(side-.014),2.065,extent,.061,.032);
  for(int k=0;k<2;k++){
   const double offset=k?21.85:3.3;
   plate(0xf1eee6,offset,s*(side-.094),1.37,3.41,.092,1.08);
   words(b,site.korean,at(offset,s*(side-.149)),along*s,hallZ+1.639,2.83,.497,0x172d36);
   plate(0x20303a,offset,s*(side-.17),1.383,3.41,.054,.219);
   words(b,lineName,at(offset,s*(side-.204)),along*s,hallZ+1.41,1.,.165,0xe8efeb);
  }
  // Cash and transit-card terminals. The shared collision boxes include
  // the overhanging bezels and the seat ends.
  const auto kiosk=SeoulHall::kiosk(dir);
  plate(0x20303a,kiosk.x,s*(side-.127),2.061,3.19,.16,.464);
  words(b,recharge,at(kiosk.x-s*.57,s*(side-.216)),along*s,hallZ+2.17,1.65,.247,0xf1f3f2);
  words(b,ticket,at(kiosk.x+s*.982,s*(side-.216)),along*s,hallZ+2.17,.93,.247,0xe6ce82);
  for(int i=-1;i<=1;i++){
   const double x=kiosk.x+i*.988,y=s*(side-.798);
   plate(0x6c7375,x,kiosk.y,.01,.974,.769,1.89,MetalTint);
   plate(0xd0d1ca,x,y-s*.01,.152,.944,.058,1.73,MetalTint);
   plate(0x24303b,x,y-s*.05,.925,.72,.059,.718);
   plate(0x42607a,x,y-s*.085,1.081,.57,.044,.404);
   plate(0xafdcde,x,y-s*.108,1.36,.477,.016,.067,Light);
   for(int row=0;row<3;row++)for(int col=-1;col<=1;col++)
    plate(row==2?0x487377:0xb3cacc,x+col*.15,y-s*.11,1.138+row*.063,.131,.016,.045);
   plate(0x17212a,x-.183,y-s*.063,.618,.32,.079,.139);
   plate(0x373d42,x+.265,y-s*.062,.63,.151,.078,.295);
   plate(band,x,y-s*.043,1.695,.924,.081,.124);
  }
  const auto seat=SeoulHall::bench(dir);
  for(double dx:{-1.16,1.16})plate(0x54595d,seat.x+dx,seat.y,0.,.11,.57,.45,MetalTint);
  for(int i=0;i<5;i++){
   double x=seat.x+(i-2)*.61;
   plate(0x9d7755,x,seat.y-s*.099,.411,.586,.54,.091);
   plate(0x996743,x,seat.y+s*.166,.494,.586,.063,.47);
   plate(0x5c6267,x-.287,seat.y,.491,.043,.528,.163,MetalTint);
  }
 }
 // Keep the floor connected to the actual approach without implying
 // an exit number or cardinal direction that the source does not supply.
 for(int dir:{-1,1}){
  const double x=dir<0?-.061:extent+.061;
  plate(0xb9bdb6,x,0.,0.,.142,side*2.,3.9);
  plate(band,x-dir*.076,0.,1.72,.057,side*2.,.237);
  for(double y:{-4.06,4.06}){
   plate(0x424c52,x-dir*.089,y,.0,.12,2.31,2.611,MetalTint);
   for(double dy:{-.534,.534}){
    plate(0x283f48,x-dir*.156,y+dy,.11,.068,1.018,2.401);
    plate(0xb4bfc4,x-dir*.224,y+dy,.86,.14,.057,.63,MetalTint);
   }
  }
 }
 // Ribs of a tactile wayfinding strip. The profile is less than 1 cm
 // high and the full wheelchair-width central lane stays open.
 for(double y:{-.123,-.041,.041,.123})
  plate(0xe1a734,12.,y,.002,23.72,.053,.008);
 for(double x:{1.23,bar-1.44,bar+1.44,22.78})for(int i=-4;i<=4;i++)for(int j=-4;j<=4;j++)
  plate(0xecac2c,x+i*.067,j*.067,.008,.043,.043,.008);
 for(int k=0;k<4;k++){
  const auto column=SeoulHall::post(k);
  plate(0xb6bab7,column.x,column.y,0.,column.w,column.d,3.82,MetalTint);
  plate(0x454c51,column.x,column.y,0.,.74,.74,.126,MetalTint);
  plate(band,column.x,column.y,1.74,.712,.712,.357);
  for(double z:{.72,1.42,2.12,2.82,3.52})
   plate(0x7c8382,column.x,column.y,z,.703,.703,.018,MetalTint);
 }
 for(int k=0;k<=SeoulHall::ways;k++){
  const auto gate=SeoulHall::gate(k);
  plate(0x364045,gate.x,gate.y,.021,gate.w,gate.d,.14);
  plate(0x9ba4a9,gate.x,gate.y,.154,gate.w-.026,gate.d,.813,MetalTint);
  plate(0x34444b,gate.x,gate.y,.943,gate.w,gate.d,.109,MetalTint);
  for(double dx:{-.66,.66}){
   plate(0x222b35,gate.x+dx,gate.y,1.034,.379,.254,.054);
   plate(0x308b88,gate.x+dx,gate.y,1.088,.251,.202,.012);
   plate(0xdbe9ea,gate.x+dx,gate.y,1.102,.124,.084,.007);
  }
  for(double dx:{-1.,1.}){
   plate(0x102d2d,bar+.961*dx,gate.y,.613,.045,.222,.214);
   plate(0x44ba91,bar+.994*dx,gate.y,.697,.042,.164,.041,GreenLight);
  }
 }
 for(int dir:{-1,1}){
  auto edge=SeoulHall::fence(dir);
  for(double h:{.113,.939})plate(0xb0b6b8,edge.x,edge.y,h,.11,edge.d,.091,MetalTint);
  for(int i=0;i<10;i++)
   plate(0x999ea3,edge.x,edge.y+edge.d*((i+.5)/10.-.5),.11,.07,.046,.87,MetalTint);
 }
 // Suspended destination boards. Use only service neighbours that are
 // linked by actual non-transfer edges of the selected line.
 auto board=[&](double x,double z,double span,int dir){
  for(double dy:{-.41,.41})plate(0x374144,x,span*dy,z+.727,.046,.065,3.83-z-.727,MetalTint);
  plate(0x213341,x,0.,z,.176,span,.757);
  plate(band,x,0.,z+.018,.203,span,.087);
  const double signFace=x-.107*dir;
  const uint32 ink=dir>0?0xe9efee:0xf9d372;
  plate(band,x-.095*dir,-1.616*dir,z+.194,.034,1.025,.424);
  words(b,lineName,at(x-.12*dir,-1.616*dir),across*(-dir),hallZ+z+.25,.935,.305,0xf0efee);
  words(b,dir>0?platformSign:streetSign,at(signFace,.46*dir),across*(-dir),hallZ+z+.181,
        2.59,.462,ink);
  for(double s:{-1.,1.}){
   const double y=s*(span*.5-.48);
   const double tip=x-.123*dir;
   V top=pt3(tip,y,z+.586);
   lineBar(0xf2f0e8,top,pt3(tip,y,z+.213),.047,.052);
   for(double dx:{-.154,.154})lineBar(0xf2f0e8,top,pt3(tip,y+dx,z+.433),.052,.059);
  }
 };
 board(bar-.61,2.37,6.46,1);board(bar+.61,2.37,6.46,-1);
 board(1.02,2.49,5.87,-1);
 plate(0x4d585c,extent-.281,0.,.23,.664,6.66,2.89);
 plate(0xf1f1ed,extent-.633,0.,.52,.111,6.37,2.44);
 plate(band,extent-.71,0.,1.48,.065,6.29,.14);
 words(b,site.korean,at(extent-.737,0.),-across,hallZ+1.822,3.453,.584,0x253442);
 int printed=0;
 for(int link:site.next){
  const auto& serviceLeg=cityLegs[link];
  if(!serviceLeg.source||platforms[serviceLeg.b].line!=site.line||printed>=2)continue;
  const double y=printed++?2.06:-2.06;
  plate(0xeff0ea,extent-.756,y,1.417,.056,.275,.275);
  plate(band,extent-.785,y,1.47,.028,.164,.164);
  words(b,platforms[serviceLeg.b].korean,at(extent-.795,y),-across,hallZ+1.043,1.982,.277,0x203341);
 }
 const auto desk=SeoulHall::routeDesk();
 plate(0x37474f,desk.x,desk.y,0.,desk.w,desk.d,.843,MetalTint);
 plate(0x939893,desk.x-.05,desk.y,.836,desk.w+.16,desk.d+.133,.098,CivicStone);
 plate(0x44535b,desk.x,0.,.909,.281,1.031,.258);
 plate(0x203337,desk.x-.148,0.,.959,.052,.88,.174);
 words(b,lineName,at(desk.x-.182,0.),-across,hallZ+.973,.762,.15,0xebeee9);
 for(double y:{-1.52,1.52}){
  plate(0x1b2f36,desk.x,y,.934,.294,.47,.031);
  plate(band,desk.x-.022,y,.965,.174,.353,.009);
  plate(0xe2e4de,desk.x-.026,y,.974,.124,.218,.004);
  for(int k=-2;k<=2;k++)plate(0x515552,desk.x-.035,y+.039*k,.978,.076,.011,.003);
 }
 hallMesh=b.finish(owner,false);
 for(int i=0;i<8;i++){
  auto* light=NewObject<UPointLightComponent>(owner);
  light->SetMobility(EComponentMobility::Movable);light->SetCastShadows(false);
  light->SetIntensityUnits(ELightUnits::Candelas);light->SetIntensity(56.f);
  light->SetLightColor(i%4<2?FLinearColor(.95,.982,1.):FLinearColor(1.,.914,.822));
  light->SetAttenuationRadius(733.f);light->SetSourceRadius(68.f);
  light->SetWorldLocation(pt3(3.19+(i/2)*6.3,i%2?2.54:-2.54,3.27)*100.);
  light->RegisterComponent();hallLights.Add(light);
 }
}

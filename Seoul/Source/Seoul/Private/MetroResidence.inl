// Match a sparse residence record to a specific compiled building, never to the nearest tower.
struct Residence {
 struct Shaft {P mid,along;double w,d;};
 int serial=-1,numbers=0,letters=0,roofCount=0,edges[2]={-1,-1};
 uint32 scheme=0;
 uint16 codes[18]{};
 Shaft plant[4]{};
 bool read(Bytes& input,int n){
  edges[0]=edges[1]=-1;
  serial=input.i();scheme=input.get<uint32>();
  int faces=input.get<uint8>();roofCount=input.get<uint8>();
  numbers=input.get<uint8>();letters=input.get<uint8>();
  if(serial<0||serial>=n||faces>2||roofCount>4||numbers>4||letters>14)return false;
  for(int j=0;j<faces;j++)edges[j]=input.i();
  for(int j=0;j<roofCount;j++){
   auto& unit=plant[j];unit.mid=input.point();unit.along=input.point();unit.w=input.f();unit.d=input.f();
   if(unit.mid.ContainsNaN()||unit.along.ContainsNaN()||FMath::Abs(unit.along.SizeSquared()-1)>.001||!(unit.w>=2.6&&unit.w<7&&unit.d>2&&unit.d<6))return false;
  }
  for(int j=0;j<numbers+letters;j++){codes[j]=input.get<uint16>();if(codes[j]>=4095)return false;}
  return input.n<=input.b.Num();
 }
 uint32 baseTone()const{
  constexpr uint32 tones[]={0xd8d3c9,0xc7cdca,0xe1dcd2,0xceccc1,0xd1d5d6,0xc9c4b8,0xe2e1d8};
  return tones[scheme%7];
 }
 uint32 stripe()const{
  constexpr uint32 colours[]={0x6b858e,0x896a5b,0x687273,0x525f71,0x52807b,0x896f64,0x798894,0xa48362};
  return colours[(scheme/23)%8];
 }
 void roof(Builder& b,const Block& block)const{
  const double z=block.top;
  bool tall=z-block.datum>=24.;
  for(int i=0;i<roofCount;i++){
   auto& s=plant[i];P u=s.along,v(u.Y,-u.X);
   double h=tall?3.01+.172*(scheme%6):2.24;
   auto beam=[&](uint32 paint,double x,double y,double up,double w,double d,double thick,int mat=Heritage){
    b.ink(paint);b.beam(mat,s.mid+u*x+v*y,u,z+up,w,d,thick);
   };
   // Access stair or lift overrun, shadow line and projecting metal coping.
   beam(baseTone(),0,0,-.045,s.w,s.d,h+.045);
   beam(stripe(),0,0,h-.34,s.w+.11,s.d+.11,.26);
   beam(0xb8bfc1,0,0,h-.08,s.w+.34,s.d+.34,.16);
   beam(0x504f4d,-s.w*.22,s.d*.5,.038,1.03,.077,2.056);
   if(!tall)continue;
   double w=s.w*.44;
   for(double sign:{-1.,1.}){
    beam(0x465155,s.w*.184,sign*s.d*.5,h*.42,w,.113,.73);
    for(int j=0;j<3;j++)beam(0x929897,s.w*.184,sign*s.d*.5,h*.42+.169+j*.205,w+.04,.137,.052,MetalTint);
   }
   if(scheme%3==0){
    beam(0x8d9697,0,0,h+.08,s.w*.64,s.d*.72,.37);
    beam(0x374343,0,0,h+.455,s.w*.60,s.d*.68,.035);
    for(int j=1;j<5;j++)beam(0x687978,s.w*.12*(j-2.5),0,h+.49,.041,s.d*.69,.026);
   }else{
    beam(0x686e6e,-s.w*.27,s.d*.23,h+.08,.32,.32,.32);
    beam(0x8b9291,-s.w*.27,s.d*.23,h+.40,.068,.068,1.68,MetalTint);
   }
  }
  b.color=FColor::White;
 }
 void address(Builder& b,P a,P d,double floorZ,double top,double wallBase)const{
  double w=(d-a).Size(),h=top-floorZ;
  P u=(d-a)/w,v(u.Y,-u.X),mid=(a+d)*.5;
  bool tower=h>21&&w<=21.4;
  auto strip=[&](uint32 paint,double shift,double offset,double bottom,double span,double high){
   P left=mid+u*(shift-.5*span)+v*offset,right=left+u*span;
   b.ink(paint);b.face(Gable,pos(left,bottom),pos(right,bottom),pos(right,bottom+high),pos(left,bottom+high),P(0,high),P(span,0));
  };
  double cap=FMath::Min(h*.177,8.2);
  double centre=tower?top-cap:top-1.22;
  if(tower){
   double up=top-wallBase;
   strip(baseTone(),0,0,wallBase,w,up);
   double side=(scheme%2?1.:-1.);
   strip(stripe(),side*w*.417,.027,wallBase,w*.135,up);
   strip(0xaaa89e,-side*w*.482,.027,wallBase,.035*w,up);
   strip(0x898f8e,0,.034,wallBase,w,FMath::Min(up*.24,4.8));
   strip(0x707a7b,0,.035,top-.41,w,.38);
   if(scheme%3==1)strip(stripe(),0,.035,top-1.18,w,.61);
   b.ink(0x848d8d);b.beam(Heritage,mid,u,top-.06,w+.12,.37,.46);
  }else{
   strip(baseTone(),0,.125,centre-.91,w*.885,1.82);
   strip(stripe(),0,.144,centre-.93,w*.885,.117);
  }
  auto word=[&](int index,int length,bool suffix,double z,double em,uint32 dye){
   if(!length)return;
   double pitch=em*(suffix?.693:.94);
   double extent=pitch*(length+(suffix?.83:0.));
   double ratio=FMath::Min(1.,w*(tower?.572:.77)/extent);
   pitch*=ratio;em*=ratio;
   double startX=-extent*ratio*.5;
   for(int i=0;i<length+int(suffix);i++){
    bool small=i==length;
    int id=small?4095:codes[index+i];
    double size=em*(small?.526:1.);
    double x=startX+pitch*(i+(small?.396:.5));
    double low=z-em*.5;
    auto base=mid-u*x+v*(tower?.069:.174);
    P l=base-u*(size*.5),r=base+u*(size*.5);
    double du=id%64,dv=id/64;
    b.ink(dye);
    b.face(BlockPaint,pos(l,low),pos(r,low),pos(r,low+size),pos(l,low+size),P(du+.985,dv+.985)/64.,P(du+.015,dv+.015)/64.);
   }
  };
  double size=tower?FMath::Min(cap*.53,w*.293):.99;
  word(0,numbers,true,centre+(tower?0.:letters?.254:0.),size,0x26353d);
  word(numbers,letters,false,centre-(numbers?(tower?size*.91:.488):0.),tower?FMath::Min(size*.54,w*.177):numbers?.472:.93,0x31444a);
  b.color=FColor::White;
 }
};

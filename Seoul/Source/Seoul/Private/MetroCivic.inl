// Reviewed district buildings. The outerPitch footprint, level count and height
// belong to the city layer. Shape treatments on top of it are interpretations
// of the observations in Landmarks.json. They do not imply public roof access.
static constexpr uint32 civicPalette[25]={
 0x547966,0x6c7374,0x9ba3a0,0x636b69,0x697777,0x93a79e,0xc4c7c0,0xa1adab,
 0xa8afac,0x678982,0x607575,0x838c8a,0x454b4d,0xa3a8a1,0x9caba2,0x8d999a,
 0xb4bebd,0xc7cccb,0x687172,0x498173,0x718783,0x7aa697,0x9da7a4,0x9caaaa,0x527e69
};
bool publicRoof(Builder& b,Block& block,FIntPoint key,int k){
 int i=block.districtModel;
 if(i<0||i>=25)return false;
 const auto& r=SeoulCivic::sites[i];
 RoofPad pad;pad.p=P(r.x,r.y);pad.u=P(r.ux,r.uy);
 if(r.tx!=key.X||r.ty!=key.Y||r.id!=k||block.poly.Num()!=r.n||block.hip||
    FMath::Abs(block.top-block.datum-r.top)>.08||!block.hit(pad.p,0.)||r.d<3.9||r.w<r.d)return false;
 RoofWorks cap(b,pad,block.top);
 const double w=r.w,d=r.d;
 for(double x:{-.5,.5})for(double y:{-.5,.5})if(!block.hit(cap.q(w*x,d*y),0.))return false;
 cap.lip(block,i==13||i==14?.683:.398);
 auto slab=[&](int tint,double x,double y,double z,double wide,double longSide,double depth,int mat=PalaceStone){
  if(wide>.008&&longSide>.008&&depth>.002)cap.block(tint,x,y,z,wide,longSide,depth,mat);
 };
 auto lightwell=[&](double x,double y,double span,double width,int rows,int bays){
  slab(0x374143,x,y,.012,span+.26,width+.26,.26);
  const double dx=span/bays,dy=width/rows;
  for(int n=0;n<bays;n++)for(int j=0;j<rows;j++){
   int tint=(j*3+n)%4==0?0x748d94:0x526b76;
   slab(tint,x+(n+.5-bays*.5)*dx,y+(j+.5-rows*.5)*dy,.277,dx-.058,dy-.066,.14,KyoboRibbon);
  }
  for(int n=0;n<=bays;n++)
   slab(0xbcc3c3,x+(n-bays*.5)*dx,y,.351,.072,width+.064,.11,MetalTint);
  for(int j=0;j<=rows;j++)
   slab(0xc1cbcb,x,y+(j-rows*.5)*dy,.351,span,.071,.12,MetalTint);
 };
 // Dark rooftop panels on low risers. Split into finite banks with walk gaps.
 auto array=[&](double x,double y,double a,double h,double offset,bool split){
  int nx=FMath::Clamp(FMath::FloorToInt(a/1.116),2,32);
  int ny=FMath::Clamp(FMath::FloorToInt(h/2.08),1,13);
  double sx=a/nx,sy=h/ny;
  for(int j=0;j<ny;j++){
   double line=y+(j+.5-ny*.5)*sy;
   for(int n=0;n<nx;n++){
    if(split&&((n+j/2)%8==4))continue;
    double c=x+(n+.5-nx*.5)*sx,l=c-sx*.5+.031,t=c+sx*.5-.031;
    double rise=FMath::Min(.655,sy*.237);
    auto at=[&](double u,double v,double extra){
     return cap.at(u,line+(v-.5)*sy*.84,offset+.175+rise*v+extra);
    };
    slab(0x5a625f,c,line,offset-.01,sx*.91,sy*.72,.164,MetalTint);
    slab(0x868d90,c,line+sy*.337,offset+.13,.131,.12,rise*.846,MetalTint);
    auto surface=[&](int tint,double lo,double hi,double y0,double y1,double extra){
     b.ink(tint);b.face(MetalTint,at(lo,y0,extra),at(hi,y0,extra),at(hi,y1,extra),at(lo,y1,extra),P(0,0),P(1,1),false,true);
    };
    surface(0xacb4b5,l,t,0,1,0.);
    surface((j+3*n)%4?0x293a52:0x263348,l+.028,t-.028,.018,.982,.012);
    surface(0x677688,l+.026,t-.026,.495,.505,.02);
    surface(0x68768a,c-.012,c+.012,.018,.982,.023);
   }
  }
 };
 auto planting=[&](double x,double y,double a,double h){
  slab(0x99988d,x,y,.012,a,h,.271);
  slab(0x4f5a42,x,y,.27,a-.26,h-.26,.042);
  int n=FMath::Clamp(FMath::FloorToInt(a/1.7),3,24),ny=FMath::Clamp(FMath::FloorToInt(h/1.8),2,16);
  for(int kx=0;kx<n;kx++)for(int ky=0;ky<ny;ky++){
   constexpr int leaves[]={0x5f7043,0x455c39,0x788246,0x697e4b,0x606b40};
   int id=(kx*3+ky*7+kx*ky)%5;
   double sx=(a-.37)/n,sy=(h-.37)/ny;
   slab(leaves[id],x+(kx+.5-n*.5)*sx,y+(ky+.5-ny*.5)*sy,.30,sx-.046,sy-.057,.124+.027*id);
  }
 };
 auto seamRoof=[&](double x,double y,double a,double h,int shade,double rise){
  slab(shade,x,y,.002,a,h,rise);
  int seams=FMath::Max(2,FMath::RoundToInt(a/.88));
  for(int j=0;j<=seams;j++)slab(0xa4adad,x+a*(double(j)/seams-.5),y,rise,.049,h+.02,.083,MetalTint);
 };
 auto equipmentHouse=[&](double x,double y,double a,double h){
  // Louvered equipment enclosures stay inside the prepared pad.
  slab(0x676e6b,x,y,.017,a+.153,h+.154,.166);
  slab(0xb1b1a6,x,y,.18,a,h,1.48);
  for(int n=0;n<9;n++)
   slab(0x575f62,x,y+h*.5,.368+.108*n,a*.82,.124,.082,MetalTint);
  slab(0x555c59,x,y,1.66,a+.18,h+.19,.087);
  slab(0xa3aaa5,x,y,1.743,a+.08,h+.08,.081);
  for(int n=0;n<2;n++){
   cap.disc(0x656a68,x+(n-.5)*a*.47,y,1.818,.483,.111,16);
   cap.disc(0x343b3e,x+(n-.5)*a*.47,y,1.914,.41,.038,16);
  }
 };
 // Individual treatments follow the notes in district order. Retain the
 // exact unmodified outer ring, including courtyards and projecting wings.
 switch(i){
 case 0:
  for(double side:{-1.,1.}){
   slab(0x48715d,side*w*.242,0,.01,w*.461,d*.95,.26);
   array(side*w*.242,0,w*.38,d*.56,.275,false);
  }
  break;
 case 1:{
  double a=w*.49,h=d*.482,top=.79;
  slab(0x717774,0,0,.004,a*1.34,h*1.34,top);
  for(double side:{-1.,1.}){
   b.ink(0x727878);
   auto outerPitch=[&](double x,double y){return cap.at(x*a,y*h,.016);};
   auto inner=[&](double x,double y){return cap.at(x*a*.67,y*h*.67,top+.004);};
   b.face(PalaceStone,outerPitch(-1.,side),outerPitch(1.,side),inner(1.,side),inner(-1.,side),P(0,0),P(1,1),false,true);
   b.face(PalaceStone,outerPitch(side,-1.),outerPitch(side,1.),inner(side,1.),inner(side,-1.),P(0,0),P(1,1),false,true);
  }
  array(0,0,w*.59,d*.515,top,false);break;
 }
 case 2:seamRoof(-w*.135,0,w*.692,d*.95,0xadb7b4,.428);equipmentHouse(.331*w,0,5.,2.8);break;
 case 3:lightwell(-w*.24,0,5.21,2.19,2,4);equipmentHouse(.29*w,0,4.84,3.14);break;
 case 4:seamRoof(-w*.071,0,w*.812,d*.954,0xc2c5bf,.78);slab(0x576567,w*.425,0,.003,w*.123,d*.917,.44);break;
 case 5:equipmentHouse(-.22*w,.19*d,4.,3.5);lightwell(.21*w,-.22*d,4.,2.4,2,3);break;
 case 6:
  slab(0xb0b3ab,0,0,.011,w*.84,d*.724,.213);
  slab(0xc7cbc4,0,0,.219,w*.69,d*.57,.196);
  equipmentHouse(.198*w,.127*d,5.38,3.47);break;
 case 7:
  slab(0x606c68,0,0,.013,w*.46,d*.42,.04);
  planting(0,0,w*.347,d*.319);
  for(double s:{-1.,1.})lightwell(w*.27*s,0,1.61,d*.44,6,2);break;
 case 8:seamRoof(0,-.09*d,w*.944,d*.729,0xc6cbc7,.671);equipmentHouse(-.33*w,d*.37,6.,3.);break;
 case 9:array(0,0,w*.588,d*.67,0.,false);break;
 case 10:{
  double radius=d*.331,x=w*.192;
  cap.disc(0x908775,x,0,.012,radius,.42,40);cap.disc(0xd4d1c3,x,0,.43,radius*.954,.19,40);
  cap.disc(0x57757d,x,0,.62,radius*.817,.15,40);cap.disc(0x98b3b5,x,0,.77,radius*.18,.11,20);
  for(int j=0;j<16;j++){
   double a=j*UE_DOUBLE_PI/8.;P axis=pad.u*FMath::Cos(a)+cap.v*FMath::Sin(a);
   b.ink(0xb7c0bb);b.beam(MetalTint,cap.q(x,0)+axis*radius*.511,axis,block.top+.762,radius*.687,.086,.109);
  }
  equipmentHouse(-w*.29,0,5.74,3.51);break;
 }
 case 11:{
  P target=tours[i].target-pad.p;
  bool longFace=FMath::Abs(target|cap.v)>FMath::Abs(target|pad.u);
  if(longFace)lightwell(0.,(target|cap.v)>0?d*.307:-d*.307,w*.81,d*.275,7,21);
  else lightwell((target|cap.u)>0?w*.333:-w*.333,0,w*.237,d*.815,16,7);
  equipmentHouse(0,0,7.11,4.48);break;
 }
 case 12:slab(0x394041,0,0,.025,w*.78,d*.705,.21);lightwell(0,.134*d,w*.45,2.17,2,6);break;
 case 13:array(0,-.32*d,w*.71,d*.21,0.,false);planting(.06*w,d*.19,w*.586,d*.306);break;
 case 14:planting(-.136*w,0,w*.647,d*.735);equipmentHouse(.32*w,0,6.32,3.88);break;
 case 15:equipmentHouse(.268*w,.26*d,6.62,4.74);lightwell(-.17*w,0,3.81,d*.593,16,3);break;
 case 16:slab(0xbdbfba,-.253*w,0,.01,d*.93,d*.94,.445);equipmentHouse(w*.28,.24*d,5.52,2.97);break;
 case 17:array(w*.2,0,w*.522,d*.882,0.,true);equipmentHouse(-.32*w,.176*d,7.12,4.96);break;
 case 18:for(int j=-2;j<=2;j++)seamRoof(j*w*.193,0,w*.182,d*.92,j%2?0x545c5e:0x474f53,j%2?.41:.513);break;
 case 19:slab(0x48756b,0,0,.013,w*.923,d*.814,.165);equipmentHouse(-w*.33,0,5.37,3.26);break;
 case 20:
  slab(0x999e95,-.196*w,0,.014,w*.537,d*.721,.066);
  for(int n=0;n<9;n++)slab(0x747672,-w*(.438-.061*n),0,.078,.026,d*.718,.014);
  equipmentHouse(.27*w,-.215*d,5.94,3.17);equipmentHouse(.27*w,.21*d,5.94,3.17);break;
 case 21:slab(0x537575,w*.361,0,.01,w*.218,d*.92,.165);equipmentHouse(w*.35,.138*d,5.3,3.86);break;
 case 22:lightwell(-.21*w,.056*d,w*.397,d*.42,6,7);equipmentHouse(.26*w,-.22*d,5.76,3.03);break;
 case 23:array(0,0,w*.815,d*.762,0.,false);break;
 case 24:slab(0x4c7761,0,0,.011,w*.884,d*.81,.127);equipmentHouse(-w*.244,-d*.217,6.31,4.1);break;
 default:return false;
 }
 block.plantFitted=true;block.civicCap=true;b.color=FColor::White;
 return true;
}


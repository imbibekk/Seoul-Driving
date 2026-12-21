// The stone halls use the existing registered outline and total height.
// Fit the pitched roof and the central tower *inside* that envelope.
static bool college(const Block& block){
 return block.place==SeoulPlaces::Underwood||block.place==SeoulPlaces::Stimson||block.place==SeoulPlaces::Appenzeller;
}
static double hallEaves(const Block& block){
 return block.top-(block.place==SeoulPlaces::Underwood?4.62:(block.top-block.datum)*.221);
}
void hallRoof(Builder& b,const Block& block){
 if(!college(block))return;
 P u=(block.poly[1]-block.poly[0]).GetSafeNormal();
 const int n=block.ends[0];
 for(int j=0,k=n-1;j<n;k=j++){
  P edge=block.poly[j]-block.poly[k];
  if(edge.SizeSquared()>22.*22.){u=edge.GetSafeNormal();break;}
 }
 P v(-u.Y,u.X);
 double lo=1.e6,hi=-1.e6,beg=1.e6,end=-1.e6;
 for(auto p:block.poly){
  lo=FMath::Min(lo,u|p);hi=FMath::Max(hi,u|p);
  beg=FMath::Min(beg,v|p);end=FMath::Max(end,v|p);
 }
 double h=hallEaves(block),pitch=block.top-h;
 double ridge=h+pitch*(block.place==SeoulPlaces::Underwood?.72:.94);
 P c=u*((lo+hi)*.5)+v*((beg+end)*.5);
 double length=hi-lo+.47,depth=end-beg+.35;
 P a=c-u*(length*.5),d=c+u*(length*.5);
 for(double side:{-1.,1.}){
  P edge=v*(depth*.5*side);
  b.ink(side<0?0x6f5041:0x754d3c);
  b.face(Heritage,pos(a+edge,h),pos(d+edge,h),pos(d,ridge),pos(a,ridge),P(0,0),P(1,1),false,true);
  for(double q=0;q<length;q+=.62){
   P p=a+q*u;
   b.ink(0x523b32);
   b.face(Heritage,pos(p+edge,h+.022),pos(p+edge+u*.039,h+.022),pos(p+u*.039,ridge+.022),pos(p,ridge+.022),P(0,0),P(1,1),false,true);
  }
  for(int q=1;q<10;q++){
   double s=q*.1;
   b.beam(Heritage,c+edge*s,u,FMath::Lerp(ridge,h,s)-.018,length,.064,.05);
  }
  P endAt=side<0?a:d;
  b.ink(0x8e8778);
  auto top=pos(endAt,ridge+.01);
  b.face(Heritage,pos(endAt+edge,h-.12),pos(endAt-edge,h-.12),top,top,P(0,0),P(1,1),true);
  b.ink(0x574d40);b.beam(Heritage,c+edge,u,h-.12,length+.12,.24,.24);
 }
 b.ink(0x4e3e37);b.beam(Heritage,c,u,ridge-.07,length+.08,.232,.126);
 b.color=FColor::White;
}
void hallWall(Builder& b,const Block& block,P a,P d,double az,double dz){
 double height=hallEaves(block),len=(d-a).Size();
 const bool main=block.place==SeoulPlaces::Underwood;
 P p=(a+d)*.5,u=(d-a)/len,v(u.Y,-u.X);
 bool front=main&&(v.Y>.75)&&len>30.;
 double floor=block.datum,full=height-floor;
 int rows=main?3:2;
 auto part=[&](int shade,double x,double out,double z,double w,double depth,double h,int mat=Heritage){
  if(h<=.005||w<=.004)return;
  b.ink(shade);b.beam(mat,p+u*x+v*out,u,z,w,depth,h);
 };
 auto plane=[&](int tint,double x0,double x1,double low,double high,double out){
  auto place=[&](double x,double z){return pos(p+u*x+v*out,z);};
  b.ink(tint);b.face(PalaceStone,place(x0,low),place(x1,low),place(x1,high),place(x0,high));
 };
 b.ink(0x776f5e);
 b.face(Heritage,pos(a,az-.19),pos(d,dz-.19),pos(d,height),pos(a,height));
 if(len<1.44){b.color=FColor::White;return;}
 // Staggered ashlar. These are flat faces behind the projected surrounds.
 const int palette[]={0x80786a,0x998d7b,0x7a7469,0x8b8679,0x89806e,0x9a9589,0x7d7669,0x736c60,0x979080,0x958a7c};
 int courses=main?34:23;
 double bottom=FMath::Min3(az,dz,floor),dy=(height-bottom)/courses;
 int cols=FMath::Max(1,FMath::RoundToInt(len/.748));double dx=len/cols;
 for(int row=0;row<courses;row++){
  double offset=dx*(row%2?.5:0.);
  for(int i=0;i<=cols;i++){
   const double edge0=FMath::Max(0.,dx*i-offset),x1=FMath::Min(len,dx*(i+1)-offset);
   if(x1-edge0<.04)continue;
   int tint=palette[(row*21+i*7+(i*row)%17)%10];
   plane(tint,edge0-.5*len+.011,x1-.5*len-.01,bottom+row*dy+.013,bottom+(row+1)*dy-.011,.012);
  }
 }
 int count=FMath::Max(1,FMath::RoundToInt(len/3.26));if(front&&!(count%2))count++;
 double pitch=full/rows,bay=len/count;
 for(int row=0;row<rows;row++){
  double low=floor+pitch*row;
  part(0xc3bca7,0,.087,low+.186,len+.055,.265,.12);
  for(int j=0;j<count;j++){
   double x=(j-(count-1)*.5)*bay;
   if(front&&FMath::Abs(x)<4.)continue;
   double w=FMath::Min(2.09,bay*.655),h=pitch*.6,sill=low+pitch*.245;
   plane(0x2e3638,x-w*.5,x+w*.5,sill,sill+h,.047);
   for(double s:{-1.,1.}){
    part(0xb9b09a,x+s*(w*.5+.056),.098,sill-.08,.148,.19,h+.21);
    part(0x91a29d,x+s*w*.229,.065,sill+.043,w*.387,.029,h-.11,AtriumPane);
   }
   part(0xc3b69c,x,.156,sill-.104,w+.43,.335,.163);
   part(0xbaa98a,x,.094,sill+h,w+.345,.209,.169);
   for(double f:{-.5,-.25,0.,.25,.5})part(0xddd8be,x+f*w,.124,sill,f==0?.087:.03,.084,h);
   for(double f:{.33,.682})part(0xccc6b3,x,.117,sill+f*h,w,.096,.043);
  }
 }
 for(double s:{-1.,1.}){
  for(int j=0;j<rows*5;j++){
   double w=j%2?.36:.59;
   part(0xc5bba4,s*(len-w)*.5,.061,floor+full*j/(rows*5),w,.21,full/(rows*5)-.025);
  }
 }
 if(front){
  // Central castellated entrance faces the quadrangle.
  const double peak=block.top;
  part(0x857c69,0,.232,floor-.32,8.21,.62,peak-floor-.27);
  for(int k=0;k<34;k++){
   double at=floor+(peak-floor-.67)*k/34.;
   part(palette[(k*7+2)%10],0,.545,at,8.14,.055,(peak-floor-.67)/34.-.023);
  }
  for(double side:{-1.,1.}){
   for(double w:{1.62,3.72}){
    double x=side*w;
    part(0x9c907b,x,.67,floor-.12,.662,.72,peak-floor-.112);
    for(int k=1;k<6;k++)part(0xcac0a9,x,.733,floor+(peak-floor)*k/6.,.736,.738,.193);
    part(0xd3c9ad,x,.67,peak-.27,.8,.85,.246);
   }
  }
  for(int j=0;j<3;j++){
   double z=floor+4.14+j*3.21;
   for(int k=-1;k<=1;k++){
    double x=1.008*k;
    part(0x2a363a,x,.617,z,.794,.065,2.32);
    part(0xd5cbb7,x,.685,z,.073,.082,2.38);
    for(double y:{.58,1.19,1.8})part(0xc9bfaa,x,.691,z+y,.821,.082,.052);
   }
   part(0xd9ceb0,0,.703,z-.135,3.49,.31,.17);
  }
  for(int j=-5;j<=5;j++)part(0xaa9e89,j*.671,.48,peak-.75,.42,.77,.74);
  part(0xd7c8a9,0,.602,peak-1.15,8.34,.34,.193);
  double ground=terrain(p)+.075;
  part(0x362d27,0,.613,ground,2.51,.092,2.92);
  for(int k=0;k<11;k++){
   double x=(k-5)*.211;
   part(0x60402d,x,.685,ground+.01,.191,.087,2.27);
  }
  for(int k=0;k<20;k++){
   auto arc=[&](int j,double r){double t=UE_DOUBLE_PI*j/20.;return pos(p+u*(r*FMath::Cos(t))+v*.784,ground+2.25+r*FMath::Sin(t));};
   b.ink(k%3?0xc3af92:0xb7a68b);
   b.face(Heritage,arc(k,1.08),arc(k,1.4),arc(k+1,1.4),arc(k+1,1.08));
  }
  for(double x:{-2.53,2.53}){
   part(0x6b5949,x,.738,ground+1.36,1.12,.14,.606);
   if(x>0)caption(b,SeoulPlaces::HallLabel,p+u*x+v*.82,-u,ground+1.56,.978,.21,0xe3d5b0);
  }
 }
 b.color=FColor::White;
}
// Local facade details follow each edge, in metres. Anchor repeated
// elements to storey heights instead of the tessellation of the wall.
void placeWall(Builder& b,const Block& block,P a,P d,double az,double dz){
 using namespace SeoulPlaces;
 if(college(block)){hallWall(b,block,a,d,az,dz);return;}
 double len=(d-a).Size();
 P u=(d-a)/len,normal(u.Y,-u.X),p=(a+d)*.5;
 const double bottom=block.datum,base=terrain(p),top=block.top,h=top-bottom;
 const bool museum=block.place==Museum,company=block.place==WestTower;
 const bool mall=block.place==Uplex,store=block.place==HyundaiStore;
 const bool church=block.place==ChurchAnnex,books=block.place==Books;
 const bool school=block.place==Engineering;
 const bool west=normal.X<-.83;
 const bool south=normal.Y>.72,north=normal.Y<-.72;
 auto part=[&](int ink,double x,double out,double z,double w,double depth,double high,int mat=Heritage){
  if(high<=.001||w<=.001)return;
  b.ink(ink);b.beam(mat,p+u*x+normal*out,u,z,w,depth,high);
 };
 auto flat=[&](int mat,int ink,double l,double r,double low,double high,double out){
  b.ink(ink);
  auto face=[&](double x,double z){return pos(p+u*x+normal*out,z);};
  b.face(mat,face(l,low),face(r,low),face(r,high),face(l,high),P(0,1),P(1,0));
 };
 auto name=[&](SeoulPlaces::Caption id,double x,double projection,double z,double w,double height,int rgb){
  caption(b,id,p+normal*projection+u*x,-u,z,w,height,rgb);
 };
 const int levelsHere=FMath::Max(1,block.reported);
 const double pitch=h/levelsHere;
 const int bays=FMath::Max(1,FMath::RoundToInt(len/(company?1.74:museum?1.25:mall?2.05:store?2.47:3.36)));
 const double bay=len/bays;
 int shade=company?0x293b46:museum?0xaab3b3:mall?0x35444e:store?0xb1a99a:school?0xb4ac9a:church?0x804233:0xbeb9aa;
 b.ink(shade);
 b.face(Heritage,pos(a,az-.21),pos(d,dz-.21),pos(d,top),pos(a,top));
 if(len<1.41){b.color=FColor::White;return;}
 const bool shop=books||mall||store||company;
 const double lobby=FMath::Clamp(base+(company?5.52:shop?4.12:3.4),bottom+2.8,top-1.);
 if(mall||company||museum){
  // Angular glazed corners, mullions, and opaque floor zones.
  for(int k=0;k<bays;k++){
   double x=(k-bays*.5)*bay;
   if(museum){
    constexpr int frost[]={0xc3caca,0xd4d8d5,0xb9c4c2,0xd8dbd6,0xcbd0ce};
    for(int j=1;j<levelsHere;j++){
     double low=bottom+pitch*j+.076;
     flat(Heritage,frost[(k+2*j+7*j*k)%5],x+.006,x+bay-.006,low,low+pitch-.124,.061);
    }
    part(0x909d9d,x,.118,lobby,.04,.167,top-lobby,MetalTint);
   }else{
    flat(KyoboRibbon,(k%3?0x344a5a:0x3b5262),x,x+bay,lobby,top-.35,.054);
    flat(AtriumPane,0x879aab,x,x+bay,lobby,top-.35,.067);
    part(company?0x516374:0xb7bcb6,x,.129,lobby,company?.072:.116,.194,top-lobby,MetalTint);
    if(company&&k%4==0)part(0x80939d,x,.205,lobby,.115,.35,top-lobby-.23,MetalTint);
   }
  }
  for(int j=1;j<=levelsHere;j++){
   double z=bottom+j*pitch;
   const double dh=museum?.108:company?.71:1.02;
   part(museum?0x929b9c:company?0x455967:0x677376,0,.076,z-dh,len+.025,.125,dh,company||mall?MetalTint:Heritage);
   part(museum?0xe4e4db:company?0x8b989e:0x9ca4a1,0,.154,z-.063,len+.11,.262,.073,MetalTint);
   if(museum&&j>1)part(0xf0f0eb,0,.148,z-pitch*.51,len,.13,.045);
  }
 }else if(store){
  for(int i=0;i<bays;i++){
   double x=(i+.5-bays*.5)*bay;
   part(i%2?0xb4a998:0xb9b0a1,x,.082,lobby,bay-.024,.168,top-lobby);
  }
  for(int i=1;i<levelsHere;i++){
   double z=bottom+i*pitch;
   part(0x787367,0,.186,z,len,.06,.067);
   if(i==7||i==10){
    flat(AtriumPane,0xffffff,-len*.5,len*.5,z+.26,z+pitch*.52,.21);
    for(int k=0;k<=bays;k++)part(0x6e665d,(k-bays*.5)*bay,.256,z+.22,.079,.102,pitch*.51);
   }
  }
 }else{
  for(int j=1;j<levelsHere;j++){
   double lo=bottom+j*pitch;
   for(int k=0;k<bays;k++){
    double x=(k+.5-bays*.5)*bay,w=bay*(church?.56:school?.81:.7);
    const double sill=lo+pitch*.18,head=lo+pitch*.86;
    flat(KyoboRibbon,church?0x333942:0x394b57,x-w*.5,x+w*.5,sill,head,.055);
    if((j*5+k*13)%8<3&&!church){
     double down=(2.+(j*3+k)%5)*pitch*.073;
     flat(PalaceStone,(k+j)%2?0xb8b2a4:0x969c92,x-w*.48,x+w*.48,head-down,head-.073,.064);
     part(0x827d71,x,.079,head-down,w*.962,.028,.042);
    }
    if(church){
     for(int m=0;m<5;m++){
      constexpr int glass[]={0x49617a,0x976053,0x506b7b,0x605e76,0xb78048};
      double xx=x+w*.18*(m-2);
      flat(MetalTint,glass[(j+k+m*3)%5],xx-w*.08,xx+w*.08,sill+.081,head-.081,.061);
     }
    }
    flat(AtriumPane,0x8696a2,x-w*.5,x+w*.5,sill,head,.089);
    for(double s:{-.5,0.,.5})part(church?0xcbb597:0x6b7375,x+w*s,.119,lo+pitch*.18,.066,.106,pitch*.68,MetalTint);
    part(0xada797,x,.152,lo+pitch*.18-.134,w+.26,.24,.129);
   }
   part(0xd2c9b6,0,.087,lo-.213,len+.025,.25,.218);
  }
 }
 // Recessed podium glazing follows the slope street by street.
 const int lowerBays=FMath::Max(1,FMath::RoundToInt(len/2.78));
 double each=len/lowerBays;
 for(int j=0;j<lowerBays;j++){
  double x=(j-lowerBays*.5)*each;
  double z=terrain(p+u*(x+each*.5));
  const bool doors=len>6.&&(j==lowerBays/2||j==(lowerBays-1)/2);
  double head=books?FMath::Min(base+2.919,lobby-.025):lobby-.086;
  if((mall||store||books)&&each>1.16){
   auto pane=[&](double offset,double vz){return pos(p+u*offset+normal*.065,vz);};
   b.axis(u,(j*3+int(block.place))%10);
   b.color.B=uint8(FMath::RoundToInt((books?0:(j%2?3:1))*25.5));
   b.face(Displays,pane(x+.013,z+.082),pane(x+each-.013,z+.082),pane(x+each-.013,head),pane(x+.013,head),P(0,1),P(1,0));
  }else flat(KyoboRibbon,doors?0x334447:0x354651,x+.013,x+each-.013,z-.11,head,.052);
  flat(AtriumPane,0x9baaad,x+.013,x+each-.013,z-.11,head,.128);
  if(doors&&head-z>2.24){
   double mid=x+each*.5;
   part(0x3c4747,mid,.143,z,.064,.078,head-z,MetalTint);
   for(int sign:{-1,1})part(0xc0baad,mid+sign*.134,.193,z+.681,.031,.063,.96,MetalTint);
   part(0x394345,mid,.16,z+2.204,each,.135,.088,MetalTint);
  }
  part(0x475052,x,.215,z-.24,.12,.228,lobby-z+.31,MetalTint);
  if(!doors)part(shop?0x979285:0xa2a7a5,x+each*.5,.202,z-.23,each-.04,.236,.52);
  part(shop?0x434d52:0xb5b8b1,x+each*.5,.194,lobby-.846,each-.02,.122,.061,MetalTint);
  if(company||school||store)part(company?0x737f87:0xb7afa0,x,.361,z-.13,.41,.72,lobby-z+.21);
 }
 part(museum?0xefece0:0x555b5a,0,.21,top-.265,len+.095,.506,.279,MetalTint);
 if(len>6.5)part(company?0x8fa1a8:0x8d908d,0,.3,lobby-.21,len+.09,.62,.254);
 bool approach=(company&&west&&len>52.)||(museum&&west&&len>30.)||
               (mall&&north&&len>7.8&&p.X< -3558.)||(store&&south&&len>17.&&p.X< -3640.)||
               (school&&south&&len>39.&&p.X> -3668.)||(books&&west);
 if(approach){
  const double canopy=FMath::Min(len-.26,company?25.:14.);
  if(!books){
   part(0x36434c,0,.98,lobby-.46,canopy,1.92,.231,MetalTint);
   part(0xbec1b7,0,1.942,lobby-.344,canopy+.121,.134,.177,MetalTint);
   part(0xebddc9,0,1.564,lobby-.509,canopy-.21,.068,.055,Acrylic);
  }
  if(mall){
   part(0x333e47,0,.369,lobby+.12,len*.825,.32,3.13);
   name(UplexLabel,0,.554,lobby+.643,FMath::Min(len*.741,14.53),2.06,0xfff9ee);

  }else if(store){
   name(StoreLabel,0,.298,top-6.86,FMath::Min(17.5,len*.836),2.12,0x31413a);
   part(0x3f453c,0,.473,lobby+.06,canopy+.22,.417,1.768);
   name(StoreLabel,0,.714,lobby+.421,7.71,1.04,0xf4eddf);
   // Recessed double doors and slender planted strips at the main entry.
   for(int k=-2;k<=2;k++){
    double x=k*2.351;
    part(0x2b3538,x,.41,base-.054,2.34,.38,lobby-base-.396);
    for(double side:{-.5,.5}){
     part(0x465b5b,x+side*1.103,.613,base+.043,1.015,.046,lobby-base-.617,KyoboRibbon);
     part(0xe4dbbf,x+side*.22,.669,base+.782,.051,.076,.894,MetalTint);
    }
   }
   for(double side:{-.5,.5}){
    double x=side*(canopy+.624);
    part(0x364635,x,.528,base-.203,1.28,1.,5.64);
    for(int n=0;n<12;n++)for(int j=0;j<4;j++){
     constexpr int vine[]={0x467043,0x35482a,0x576c41,0x758956};
     part(vine[(n*7+j*n+j)%4],x+(j-1.5)*.288,1.024+.049*(j%2),base+.426*n,.315,.154+.053*(n%3),.466);
    }
   }
  }else if(museum&&priorSurvey){
   // Survey mode has its own west channel glazing, name and columns.
   part(0xe3e1db,0,.236,lobby+.076,25.4,.291,2.8);
   name(History,0,.399,lobby+.75,20.43,1.21,0x2a3339);
   part(0x304552,0,.202,bottom+10.12,len*.78,.151,.873);
  }else if(company){
   name(TowerLabel,len*.39,.479,top-6.5,6.51,3.61,0xf5f5f3);
   // The field survey already wraps media displays round both corners.
   if(priorSurvey)for(double f:{-.33,.33}){
    double x=len*f,low=lobby+2.03;
    part(0x142735,x,.46,low,18.09,.24,11.3,MetalTint);
    for(int k=0;k<25;k++){
     double height=2.95+2.12*FMath::Sin(k*.4+f*1.53)+.165*k;
     part(k%3?0x3e8190:0x76aeb1,x+(k-12)*.687,.599,low+.23,.669,.055,height);
    }
    part(0xefa96b,x+4.4,.626,low+8.41,4.71,.052,.166);
   }
  }else if(school)name(Science,0,.324,lobby+.61,5.11,1.03,0x52473c);
  else if(books){
   part(0x192e64,0,.771,base+2.81,len+.12,1.43,1.262);
   part(0x3f4786,0,1.507,base+2.85,len+.129,.095,.068);
   for(int n=0;n<9;n++){
    if(n>=3&&n<=5)continue;
    double x=(n-4)*len/9.;
    part(0x75573c,x,.305,base+.21,len/9.-.039,.267,.847);
    for(int k=0;k<6;k++){
     constexpr int booksColor[]={0x62666e,0x9c6f5c,0xd5d0bc,0xa1a8a2,0xdaaa68,0x395b71};
     part(booksColor[(n*5+k)%6],x+(k-2.5)*len/62.,.353,base+1.059,len/63.,.158,.22+.021*((n*3+k)%4));
    }
   }
   name(BookName,0,1.519,base+3.127,len*.579,.579,0xf5edcf);
  }
 }
 b.color=FColor::White;
}

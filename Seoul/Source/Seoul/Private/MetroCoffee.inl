// Rooms are actual cutouts in the registered building footprint, with no scene transition.
const CoffeeSite* nearCoffee(P p,double margin=.0)const{
 for(const auto& site:coffeeSites){
  if((site.origin()-p).GetAbsMax()>9.+margin)continue;
  P q=site.local(p);
  if(FMath::Abs(q.X)<=3.63+margin&&q.Y>=-.18-margin&&q.Y<6.55+margin)return &site;
 }
 return nullptr;
}
double coffeeLevel(const CoffeeSite& site)const{return terrain(site.origin())+.239;}
void coffeeShell(Builder& b,const Block& block,P a,P d,double az,double dz){
 const auto& site=*block.coffee;
 const double ledge=coffeeLevel(site)+3.04;
 P l=site.at(3.62,0),r=site.at(-3.62,0);
 if((l-a).Size()>.03)shell(b,block,a,l,az,az);
 if((d-r).Size()>.03)shell(b,block,r,d,dz,dz);
 panel(b,block,l,r,ledge,ledge,block.top,3,FMath::Max(2.7,(block.top-ledge)/FMath::Max(1.,FMath::RoundToDouble((block.top-ledge)/3.3))),false,false);
 b.beam(Concrete,site.origin(),site.axis(),FMath::Min(az,dz)-.4,7.25,.12,coffeeLevel(site)-FMath::Min(az,dz)+.4);
}
void coffeeRoom(Builder& b,const CoffeeSite& site,const Sign& s){
 const uint32 trims[]={0x245143,0x853b2d,0x244255,0x504339,0xb4642f,0x324940};
 const uint32 boards[]={0xa27046,0x79472e,0xcc9f70,0x93613f,0x995b30,0x624738};
 const uint32 wallPaint[]={0xe4dbc1,0xeee3cd,0xcac9bb,0xe6d6ba,0xd7c5b6,0xd9d6bf};
 uint32 accent=trims[site.id%6],oak=boards[site.id%6],ivory=wallPaint[site.id%6];
 constexpr uint32 steel=0x262829,brass=0xc19859,cream=0xffedd0;
 const double base=coffeeLevel(site);
 const P u=site.axis(),in=site.inward();
 auto loc=[&](double x,double y,double z){return pos(site.at(x,y),base+z);};
 auto& verts=b.parts[CoffeeRoom].ProcVertexBuffer;
 auto skin=[&](int firstIndex,int mode){
  for(int i=firstIndex;i<verts.Num();i++){
   auto& e=verts[i];V w=e.Position*.01+b.base;
   P xy=site.local(P(w.X,w.Y)),n(e.Normal.X,e.Normal.Y);
   e.UV0=xy;e.UV1=P(w.Z-base,mode);
   e.UV2=P(-(n|u),n|in);e.UV3=P(e.Normal.Z,0);
  }
 };
 auto piece=[&](uint32 rgb,int mode,double x,double y,double z,double wide,double deep,double tall){
  int start=verts.Num();b.ink(rgb);b.beam(CoffeeRoom,site.at(x,y),u,base+z,wide,deep,tall);skin(start,mode);
 };
 auto vessel=[&](uint32 rgb,int mode,double x,double y,double z,double low,double high,double tall,int sides=16){
  int start=verts.Num();b.ink(rgb);
  auto point=[&](int j,double radius,double height){double angle=2.*PI*j/sides;return loc(x+cos(angle)*radius,y-sin(angle)*radius,z+height);};
  for(int j=0;j<sides;j++){
   V a=point(j,low,0.),d=point(j+1,low,0.),c=point(j+1,high,tall),e=point(j,high,tall);
   b.face(CoffeeRoom,a,d,c,e);
   b.face(CoffeeRoom,e,c,loc(x,y,z+tall),loc(x,y,z+tall),P(),P(),true);
   b.face(CoffeeRoom,d,a,loc(x,y,z),loc(x,y,z),P(),P(),true);
  }
  skin(start,mode);
 };
 struct TextRow{int n;int code[16];};
 static constexpr TextRow lexicon[]={
  #include "CoffeeLetters.inl"
 };
 auto textAt=[&](int id,double x,double y,double z,double size,uint32 color){
  const auto& phrase=lexicon[id];
  b.ink(color);
  for(int i=0;i<phrase.n;i++)letter(b,site.at(x+(i-.5*(phrase.n-1))*size,y),u,base+z,size,size,phrase.code[i]);
 };
 auto cup=[&](double x,double y,double z,uint32 glaze){
  vessel(cream,5,x,y,z,.061,.083,.014);
  vessel(glaze,5,x,y,z+.014,.034,.047,.072);
  vessel(0x60361b,5,x,y,z+.086,.041,.041,.0016);
  vessel(0xe6be83,5,x-.004,y,z+.088,.026,.024,.001);
  piece(glaze,5,x+.055,y,z+.048,.027,.014,.012);
  piece(glaze,5,x+.065,y,z+.025,.011,.014,.029);
  piece(glaze,5,x+.05,y,z+.022,.036,.014,.009);
 };
 // Shell, tongue-and-groove boards and dark reveal at the ceiling.
 piece(site.id%4==2?0xb4ab9b:oak,site.id%4==2?2:10,0,3.19,-.212,7.26,6.71,.212);
 piece(0x272525,0,0,3.25,3.02,7.29,6.58,.075);
 piece(ivory,0,0,3.25,2.983,7.03,6.32,.04);
 piece(accent,site.id%3==1?1:3,0,6.52,0,7.3,.105,3.04);
 for(int side:{-1,1}){
  piece(ivory,0,3.654*side,3.24,0,.137,6.51,3.07);
  piece(oak,1,3.56*side,3.27,.01,.069,6.49,.86);
  piece(steel,8,3.54*side,3.24,.0,.098,6.51,.103);
  piece(brass,4,3.52*side,3.24,.87,.11,6.51,.024);
  // Slotted air outlets and a return grille under the ceiling, aligned to each storefront.
  piece(ivory,0,3.53*side,3.31,2.71,.087,1.08,.192);
  for(int j=0;j<6;j++)piece(steel,8,3.481*side,3.31,2.733+.024*j,.013,1.,.009);
  piece(brass,4,3.47*side,3.31,2.699,.02,1.09,.012);
  for(int j=0;j<33;j++)piece(oak,1,3.52*side,.09+j*.136,.11,.036,.034,.75);
  for(double y:{1.43,3.39}){
   double x=2.24*side;
   // A pair of bentwood chairs around each stone-topped pedestal.
   vessel(steel,8,x,y,.001,.248,.223,.038);
   vessel(brass,4,x,y,.038,.047,.038,.66);
   vessel(oak,1,x,y,.696,.34,.383,.038,32);
   if(site.id%2)vessel(0xe0d4bf,2,x,y,.734,.384,.384,.028,32);
   else piece(oak,1,x,y,.732,.705,.705,.030);
   for(int facing:{-1,1}){
    double cx=x+.674*facing;
    for(int ax:{-1,1})for(int ay:{-1,1})vessel(oak,1,cx+.166*ax,y+.161*ay,.003,.016,.023,.414,8);
    vessel(oak,1,cx,y,.405,.219,.232,.042,20);
    vessel(accent,7,cx,y,.445,.214,.206,.046,20);
    for(int endSign:{-1,1})piece(oak,1,cx+.161*facing,y+.16*endSign,.439,.036,.028,.411);
    piece(oak,1,cx+.181*facing,y,.738,.048,.417,.122);
    piece(brass,4,cx+.206*facing,y,.821,.004,.368,.005);
   }
   cup(x-.164,y+.037,.763,site.id%2?ivory:accent);
   piece(cream,7,x+.121,y-.094,.764,.138,.204,.015);
   piece(accent,7,x+.121,y-.094,.779,.145,.209,.003);
   piece(brass,4,x+.121,y-.143,.783,.085,.008,.002);
   vessel(0x827454,5,x+.071,y+.167,.762,.053,.058,.124);
   for(int j=0;j<8;j++){
    double angle=j*2.4;
    V root=loc(x+.071,y+.167,.846),tip=loc(x+.071+.119*cos(angle),y+.167+.119*sin(angle),.956+j*.012);
    V wing(u*.022,.017);int start=verts.Num();b.ink(j%2?0x55833a:0x345434);
    b.face(CoffeeRoom,root,(tip+root)*.5+wing,tip,(tip+root)*.5-wing);
    b.face(CoffeeRoom,root,(tip+root)*.5-wing,tip,(tip+root)*.5+wing);skin(start,7);
   }
  }
 }
 #include "MetroCoffeeArt.inl"
 // Service counter, recessed toe kick and illuminated ribs.
 piece(steel,8,0,4.79,0,4.68,.64,.121);
 piece(oak,1,0,4.79,.121,4.82,.766,.798);
 for(int i=-44;i<=44;i++)piece(oak,1,i*.054,4.389,.156,.037,.049,.727);
 piece(0xffb86c,6,0,4.361,.887,4.81,.014,.012);
 piece(cream,2,0,4.772,.918,4.94,.843,.074);
 piece(accent,3,0,6.138,.045,6.95,.57,.852);
 piece(0xb8afa4,2,0,6.112,.897,7.08,.67,.073);
 for(int j=-5;j<=5;j++)piece(brass,4,j*.58,5.84,.665,.017,.04,.136);
 for(int side:{-1,1}){
  piece(oak,1,side*3.,4.59,0,1.14,.119,.835);
  for(int j=0;j<2;j++){
   double high=1.51+.628*j;
   piece(oak,1,side*2.49,6.285,high,1.89,.352,.047);
   piece(0xffca89,6,side*2.49,6.138,high-.02,1.81,.025,.019);
   for(int k=0;k<9;k++){
    double x=side*(1.69+.205*k);
    if((k+site.id+j)%3==0){
     for(int m=0;m<3;m++)vessel(cream,5,x,6.27,high+.048+.078*m,.049,.068,.083);
    }else{
     double tall=.245+(k%4)*.022;
     piece(k%3?accent:0x984929,7,x,6.284,high+.048,.156,.12,tall);
     piece(cream,7,x,6.221,high+.117,.088,.01,.12);
     piece(steel,8,x,6.213,high+.183,.061,.008,.014);
     piece(brass,4,x,6.266,high+tall+.042,.16,.095,.017);
    }
   }
  }
 }
 // Dark metal espresso machine, group heads, two grinders and saucer stacks.
 piece(steel,8,-1.413,4.779,.992,1.104,.58,.117);
 piece(0xafb5ac,4,-1.413,4.916,1.109,1.05,.261,.365);
 piece(site.id%2?accent:0xb2a48e,4,-1.413,4.753,1.322,1.131,.582,.205);
 for(int j=-1;j<=1;j++){
  double x=-1.413+j*.332;
  vessel(steel,4,x,4.602,1.249,.063,.085,.084);
  piece(steel,8,x+.065,4.56,1.268,.226,.034,.032);
  piece(0xffce89,6,x,4.458,1.426,.141,.01,.019);
  for(int i=0;i<2;i++)vessel(cream,5,x,4.743,1.527+.071*i,.044,.058,.077);
 }
 for(double x:{-2.22,-.63}){
  vessel(steel,8,x,4.815,.992,.12,.107,.267);
  vessel(0x4b2b1d,5,x,4.815,1.259,.067,.127,.232);
  vessel(steel,8,x,4.815,1.491,.131,.131,.026);
 }
 for(int k=0;k<3;k++)for(int j=0;j<5+k;j++)vessel(0xe2c39e,7,-.46+.112*k,4.98,1.+j*.022,.037,.047,.094,10);
 // Pastry case with trays and individually modelled rolls.
 for(int j=0;j<2;j++){
  double high=.994+.257*j;
  piece(steel,8,1.58,4.75,high,1.43,.57,.032);
  piece(0xffcd88,6,1.58,4.47,high+.032,1.39,.021,.011);
  for(int k=0;k<4;k++){
   double x=1.081+k*.334;
   piece(oak,1,x,4.75,high+.035,.307,.483,.014);
   for(double y:{4.637,4.849}){
    if(k%2==0){
     vessel(0xb36226,9,x,y,high+.05,.073,.098,.05);
     vessel(0xe9a643,9,x,y,high+.1,.102,.079,.03);
     vessel(0xe5a238,9,x,y,high+.13,.078,.034,.017);
     vessel(0x78411d,9,x,y,high+.147,.025,.021,.003);
    }else{
     piece(cream,7,x,y,high+.05,.151,.157,.085);
     piece(0x844227,9,x,y,high+.081,.152,.158,.013);
     vessel(0xd9442a,5,x,y,high+.135,.036,.018,.054);
    }
   }
  }
 }
 for(int side:{-1,1})piece(brass,4,1.58+side*.696,4.479,.997,.023,.021,.507);
 piece(steel,8,1.58,4.75,1.504,1.433,.57,.029);
 b.color=FColor::White;b.beam(PanelGlass,site.at(1.58,4.5),u,base+1.,1.38,.006,.51);
 piece(steel,8,.501,4.726,.994,.134,.146,.207);
 piece(steel,8,.501,4.64,1.14,.347,.041,.213);
 piece(0x724637,6,.501,4.615,1.154,.315,.01,.182);
 textAt(20,.501,4.604,1.221,.046,cream);
 // Printed Hangul, in-game prices, and the name from the mapped sign.
 piece(oak,1,0,6.402,1.371,2.982,.087,1.318);
 piece(0x202622,0,0,6.35,1.396,2.927,.021,1.26);
 for(int j=0;j<6;j++){
  double x=j/3? .706:-.706,z=2.086-.209*(j%3);
  textAt(j+1,x-.26,6.333,z,.105,cream);textAt(13+j%5,x+.383,6.332,z,.073,cream);
 }
 piece(brass,4,0,6.332,2.31,2.6,.009,.009);
 textAt(9,0,6.328,2.37,.168,0xffce76);
 // Round shades with spun brass rims, sockets, cables and glowing diffusers.
 for(int i=0;i<7;i++){
  double x=i<4?(i%2?2.24:-2.24):(i-5)*1.53,y=i<4?(i>1?3.39:1.43):4.74;
  double z=i<4?2.03:2.28;
  vessel(steel,8,x,y,z+.142,.007,.007,2.986-z-.142,8);
  vessel(brass,4,x,y,z+.126,.038,.021,.082);
  if(site.id%3==1){
   vessel(0xe1ae77,7,x,y,z,.209,.184,.221,24);
   vessel(steel,8,x,y,z+.221,.184,.182,.007,24);
  }else if(site.id%3==2){
   vessel(cream,5,x,y,z,.209,.221,.087,24);
   vessel(cream,5,x,y,z+.087,.221,.152,.101,24);
   vessel(brass,4,x,y,z+.188,.152,.047,.063,24);
  }else vessel(i<4?accent:steel,8,x,y,z,.208,.066,.144,24);
  vessel(brass,4,x,y,z-.013,.21,.209,.014,24);
  vessel(0xffda9f,6,x,y,z-.028,.148,.201,.016,24);
 }
 // Outside face. Centre is an open 1.78 m entrance all the way to the pavement.
 for(int side:{-1,1}){
  piece(accent,1,side*3.652,.00,-.24,.18,.32,3.28);
  piece(steel,8,side*2.246,.052,-.19,2.73,.163,.38);
  b.color=FColor::White;b.beam(PanelGlass,site.at(side*2.246,.031),u,base+.181,2.65,.012,2.12);
  for(double dx:{.92,2.28,3.58})piece(steel,8,side*dx,.037,.04,.066,.143,2.322);
  piece(brass,4,side*2.24,-.042,1.06,2.64,.031,.025);
  textAt(9,side*1.611,-.049,1.352,.124,cream);
  textAt(12,side*1.611,-.05,1.229,.072,cream);
 }
 piece(steel,8,0,.02,2.31,7.36,.153,.18);
 piece(accent,1,0,-.084,2.433,site.width,.301,.749);
 piece(brass,4,0,-.239,2.49,site.width,.027,.023);
 piece(steel,8,0,-.065,3.173,site.width+.056,.399,.042);
 words(b,s,site.at(0.,-.247),u,base+2.557,5.72,.505,cream);
 textAt(9,2.96,-.249,2.686,.135,cream);
 textAt(18,-2.929,-.249,2.667,.205,cream);
 for(int i=-3;i<=3;i++){
  double x=i*1.044;
  piece(steel,8,x,-.319,2.365,1.043,.858,.064);
  piece(0xffd499,6,x,-.746,2.332,1.041,.026,.019);
 }
 b.color=FColor::White;
}

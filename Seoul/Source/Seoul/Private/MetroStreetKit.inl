// Near-field trim, designed from the existing shop category and its registered frontage.
// Keep all large display items in the thickness of the shop window.
int litShops=0,streetHardware=0,redStones=0;
void shopKit(Builder& b,const Sign& s,P eye){
 if(s.level!=1||s.width<1.87||s.coffee||s.fit.ceiling-s.fit.sill<3.33)return;
 P p=s.p,u=s.axis,n(u.Y,-u.X);
 double z=s.fit.sill,w=s.width,d=(eye-p).Size();
 if(d>90.)return;
 ++litShops;
 int seed=FMath::Abs(FMath::RoundToInt(p.X*31.+p.Y*77.));
 auto bar=[&](int mat,uint32 rgb,double x,double depth,double h,double width,double thick,double high){
  b.ink(rgb);b.beam(mat,p+u*x+n*depth,u,z+h,width,thick,high);
 };
 bool meal=s.type==0||s.type==1||s.type==13,market=s.type==3||s.type==14;
 uint32 frameColor=meal?0x594134:market?0x314f45:0x31363a;
 if(!s.coffee){
  for(int side:{-1,1}){
   double x=side*(w*.5-.075);
   bar(MetalTint,frameColor,x,.176,.081,.108,.087,2.613);
   bar(MetalTint,0xbcc1b8,x,.223,.18,.018,.013,2.42);
   for(int j=0;j<3;j++)bar(MetalTint,0x25292c,x,.228,.4+.9*j,.052,.015,.058);
  }
  if(meal||market||seed%4==0){
   bar(Heritage,0x25221e,0,.22,2.526,w*.937,.163,.086);
   bar(Light,0xffe7b9,0,.28,2.512,w*.922,.029,.018);
  }
  // Sealed counter displays, ceramic cups, price cards, a metal kickplate and weather strips.
  if(d<68.&&w>2.9&&(meal||market||s.type==4||s.type==2)){
   double cx=(seed%2?1.:-1.)*w*.182;
   bar(Heritage,0x2a2926,cx,.181,.265,1.223,.078,.58);
   for(int row=0;row<2;row++){
    double low=.342+.284*row;
    bar(MetalTint,0xb3aa96,cx,.246,low,1.23,.097,.026);
    for(int k=0;k<6;k++){
     double x=cx-.496+.198*k;
     uint32 tones[]={0x97624a,0x38645a,0xd8c8a4,0xbb4435,0x495b76};
     bar(Heritage,tones[(k+row+seed)%5],x,.239,low+.026,.127,.071,.145);
     bar(Heritage,0xe6ded1,x,.278,low+.066,.121,.008,.057);
     bar(MetalTint,0x28221e,x,.241,low+.171,.13,.076,.019);
    }
   }
   bar(Heritage,0xdbccb0,cx,.247,.91,1.25,.16,.047);
  }
  if(d<73.&&w>3.2){
   double x=w*.5-.458;
   bar(Heritage,0x161c20,x,.242,1.275,.54,.025,.726);
   bar(Heritage,meal?0x813b25:0x39506a,x,.26,1.301,.493,.013,.67);
   Sign name;name.ids={1122,1097,1300};
   words(b,name,p+u*x+n*.275,u,z+1.75,.44,.135,0xfff4dd);
   for(int j=0;j<5;j++)bar(Heritage,0xe2d7b9,x,.272,1.393+.061*j,.31+.03*(j%3),.008,.011);
  }
 }
 if(s.coffee||s.top<z+5.96||w<3.1||seed%3!=0){b.color=FColor::White;return;}
 // Upper-floor drain and feeder, clips and hose turns in the facade reveal.
 double x=.5*w-.08;
 bar(MetalTint,0x838483,x,.238,3.55,.065,.086,2.265);
 for(int k=0;k<3;k++)bar(MetalTint,0x3a3735,x,.244,3.76+.74*k,.105,.096,.048);
 bar(Heritage,0x414246,x-.224,.23,3.62,.393,.102,.475);
 for(int k=0;k<4;k++)bar(MetalTint,0xb1aba3,x-.22,.29,3.68+.055*k,.302,.038,.025);
 b.color=FColor::White;
}
void placeHardware(Tile& t,Builder& b){
 for(auto q:streetPoints){
  P p(q.x,q.y),offset=p-t.origin;
  if(offset.X<0||offset.X>=1000||offset.Y<0||offset.Y>=1000||t.type(p)==2)continue;
  int k=q.code;double r=k==4?.129:k==1?.244:k==5?.145:.46;
  if(nearCoffee(p,3.)||!pulseClear(t,p,r+.09)||courtClearing(p))continue;
  P u(1,0);double best=45.;bool blocked=false;
  for(const auto& road:t.roads){
   if(road.bridge)continue;
   P delta=road.b-road.a,ray=road.a+delta*project(p,road.a,delta)-p;
   double distance=ray.Size();
   if(distance<(road.foot?.67:road.w)+r+.06){blocked=true;break;}
   if(distance<best){best=distance;u=delta.GetSafeNormal();if((ray|P(u.Y,-u.X))<0)u=-u;}
  }
  for(P post:t.posts)if((p-post).Size()<r+.73){blocked=true;break;}
  if(blocked)continue;
  P v(u.Y,-u.X);double z=terrain(p)+.088;
  auto piece=[&](int mat,uint32 c,double x,double y,double h,double w,double depth,double high){
   b.ink(c);b.beam(mat,p+u*x+v*y,u,z+h,w,depth,high);
  };
  if(k==4||k==5){
   double high=k==4?5.26:2.83;
   piece(MetalTint,0x414644,0,0,-.254,.185,.185,.71);
   piece(MetalTint,0x656b71,0,0,.44,.098,.098,high-.44);
   piece(MetalTint,0xa8a295,0,0,.79,.115,.115,.047);
   if(k==4){
    piece(MetalTint,0x454c4d,0,.41,high,.1,.921,.079);
    piece(MetalTint,0x434948,0,.923,high-.064,.367,.692,.105);
    piece(Light,0xffedce,0,.941,high-.088,.286,.57,.028);
   }else{
    piece(Heritage,0x232823,0,0,high,.74,.167,.74);
    piece(Heritage,0xeae9dd,0,.092,high+.048,.65,.024,.645);
    piece(MetalTint,0x353a33,0,.11,high+.37,.033,.018,.255);
    piece(MetalTint,0x353a33,-.095,.11,high+.37,.215,.018,.033);
   }
  }else if(k==0||k==3){
   for(int side:{-1,1}){
    piece(PanelGlass,0x7599a9,.411*side,0,0,.047,.748,2.06);
    for(double y:{-.36,.36})piece(MetalTint,0x4c6269,.412*side,y,-.16,.061,.06,2.34);
   }
   piece(Heritage,0x384754,0,-.351,-.12,.81,.061,2.18);
   piece(MetalTint,0x233543,0,-.199,.794,.518,.247,.638);
   piece(Acrylic,0x225e9e,0,0,2.04,.953,.908,.233);
   piece(Light,0xffdfad,0,.12,2.02,.52,.26,.023);
  }else{
   double width=k==1?.415:.76,h=k==1?1.19:k==6?1.09:1.79;
   piece(Heritage,0x424746,0,0,-.18,width,.51,.32);
   piece(MetalTint,k==1?0xbc362a:k==6?0x376556:0x768185,0,0,.137,width,.498,h-.137);
   piece(MetalTint,0x252e33,0,.251,h*.77,width*.74,.052,.113);
   piece(Heritage,0xeee7d4,0,.26,h*.49,width*.51,.038,.19);
   if(k==2||k==9||k==10)for(int j=0;j<4;j++)piece(Acrylic,0x78aeae,0,.279,h*.294+j*.068,width*.63,.017,.021);
   piece(MetalTint,0x3c4144,0,0,h,width+.028,.53,.058);
  }
  t.posts.Add(p);t.publicFixtures.Emplace(p.X,p.Y,r);++streetHardware;
 }
 b.color=FColor::White;
}
bool redPlaza(P p)const{
 if(p.X< -5070||p.X> -4840||p.Y<2400||p.Y>3000)return false;
 auto test=[&](auto& ring){
  bool in=false;int n=UE_ARRAY_COUNT(ring);
  for(int i=0,j=n-1;i<n;j=i++){
   P a=ring[i],d=ring[j];
   if((a.Y>p.Y)!=(d.Y>p.Y)&&p.X<a.X+(p.Y-a.Y)*(d.X-a.X)/(d.Y-a.Y))in=!in;
  }return in;
 };
 return test(redPatch0)||test(redPatch1)||test(redPatch2)||test(redPatch3)||test(redPatch4);
}
void redPaving(Builder& b,V a,V c,V d){
 // Granite with a consistent oxide pigment. The shared stone material provides seams,
 // local wear and wet roughness, independent of the triangulation of each plaza.
 b.ink(0xae463b);b.tri(CivicStone,a,c,d);++redStones;
}

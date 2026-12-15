// The compiler fits a rectangle, including a 15 cm margin, inside one exterior ring.
// Coordinates and lengths are projected metres. Heights are relative to the building cap.
struct RoofPad{
 int id=-1,tier=0,seed=0,paint=0;
 P p=P::ZeroVector,u=P(1,0);
 double plant=0.;
 bool read(Bytes& f,int n){
  id=f.i();p=f.point();u=f.point();tier=f.i();seed=f.i();paint=f.i();plant=f.f();
  return id>=0&&id<n&&tier>=0&&tier<=4&&seed>=0&&plant>=0&&plant<=4&&FMath::Abs(u.SizeSquared()-1.)<.0001&&!p.ContainsNaN()&&f.n<=f.b.Num();
 }
};
struct RoofWorks{
 Builder& b;const RoofPad& r;
 P u,v;double z;
 RoofWorks(Builder& target,const RoofPad& pad,double h):b(target),r(pad),u(pad.u),v(-u.Y,u.X),z(h){}
 P q(double x,double y)const{return r.p+u*x+v*y;}
 V at(double x,double y,double h)const{return pos(q(x,y),z+h);}
 void panel(uint32 c,V a,V e,V d,V f,int mat=Heritage){
  b.ink(c);b.face(mat,a,e,d,f);
 }
 void block(uint32 c,double x,double y,double h,double w,double d,double rise,int mat=Heritage){
  P a=q(x-w*.5,y-d*.5),e=a+u*w,f=a+v*d,g=e+v*d;
  b.ink(c);double low=z+h,high=low+rise;
  auto wall=[&](P l,P t){b.face(mat,pos(l,low),pos(t,low),pos(t,high),pos(l,high));};
  wall(a,e);wall(e,g);wall(g,f);wall(f,a);
  b.face(mat,pos(a,high),pos(e,high),pos(g,high),pos(f,high));
 }
 void disc(uint32 c,double x,double y,double h,double radius,double rise,int count=12,double flare=1.){
  auto ring=[&](int i,double scale,double off){
   double a=2*PI*i/count;return at(x+cos(a)*radius*scale,y+sin(a)*radius*scale,h+off);
  };
  b.ink(c);
  for(int i=0;i<count;i++){
   V a=ring(i,1.,0.),d=ring(i+1,1.,0.),e=ring(i+1,flare,rise),f=ring(i,flare,rise);
   b.face(Heritage,a,d,e,f);b.tri(Heritage,at(x,y,h+rise),f,e);
  }
 }
 void lip(const Block& site,double rise){
  if(site.ends.Num()!=1||site.poly.Num()>44)return;
  double area=0.;
  for(int j=0,k=site.poly.Num()-1;j<site.poly.Num();k=j++)area+=cross(site.poly[k],site.poly[j]);
  for(int j=0,k=site.poly.Num()-1;j<site.poly.Num();k=j++){
   P a=site.poly[k],d=site.poly[j],along=d-a;
   if(along.SizeSquared()<.09)continue;
   P off=P(-along.Y,along.X).GetSafeNormal()*(area>0?.126:-.126);
   double top=z+rise;
   panel(0x9d9c94,pos(a,z),pos(d,z),pos(d,top),pos(a,top));
   panel(0x676963,pos(d+off,z-.01),pos(a+off,z-.01),pos(a+off,top),pos(d+off,top));
   panel(0xbfc2b8,pos(a,top),pos(d,top),pos(d+off,top),pos(a+off,top));
  }
 }
 void services(const Block& site){
  const int s=r.seed;
  const uint32 sides[]={0xb8b4a8,0xc9c6ba,0xbac2bf,0x989e9f,0xb0a097,0x9faeb0};
  uint32 wall=r.paint?r.paint:sides[(s/17)%6];
  if(!r.tier){
   block(0x737978,0,0,.004,3.55,2.54,.18);
   block(wall,0,0,.18,3.29,2.33,1.98);
   block(0x53655e,0,0,2.16,3.51,2.54,.15);
   return;
  }
  if(r.tier==1){
   double x=s%2?-1.84:1.84;
   block(wall,x,0,-.01,3.55,2.97,2.38);
   block(0x626d72,x,0,2.37,3.76,3.22,.12);
   if(s%4==0){
    block(0x42525a,-x,0,0.,2.95,2.,.23);
    panel(0x25455a,at(-x-1.53,-1.06,.24),at(-x+1.53,-1.06,1.01),at(-x+1.53,1.06,1.01),at(-x-1.53,1.06,.24));
   }else{
    block(0x737572,-x,0,0.,1.95,2.33,.26);
    block(s%3?0xc6cac3:0x5685aa,-x,0,.26,1.67,2.07,s%3?1.05:1.51);
   }
   return;
  }
  if(r.tier>=3||s%2==0)lip(site,site.usage==2?.72:.43);
  double x=r.tier>=3?-3.55:-2.81,h=r.plant?r.plant:2.3+.26*(s%6);
  double w=r.tier>=3?7.8:5.24,d=r.tier>=3?5.97:4.4;
  block(0x646d6c,x,0,.01,w+.65,d+.7,.19);
  block(wall,x,0,.20,w,d,h-.2);
  block(0x494e4d,x,0,h-.09,w+.11,d+.11,.11);
  block(0xc1c3b9,x,0,h+.02,w+.44,d+.44,.12);
  block(0x4c5b59,x+w*.5+.034,-.64,.18,.09,1.03,FMath::Min(2.02,h-.25));
  if(r.tier>=3||r.plant>0){
   for(int k:{-1,1}){
    disc(0x5d6568,x+k*w*.24,0,h+.14,.92,.38,8);
    disc(0x303b3f,x+k*w*.24,0,h+.52,.78,.035,8);
    if(r.plant>0)for(int t=-3;t<=3;t++)block(0x98a3a4,x+k*w*.24,t*.19,h+.56,1.44,.04,.04);
    for(double j=.42;j<h-.28;j+=.42)block(0x545b5c,x,k*(d*.5+.031),j,w-.2,.082,.11);
   }
  }
  if(s%4==1&&!r.paint){
   for(int j=0;j<(r.tier==3?3:2);j++){
    double y=(j-(r.tier==3?1.:.5))*2.57;
    block(0x555e63,3.6,y,0.,4.91,2.27,.22);
    block(0x60696f,5.89,y,.2,.13,2.21,1.31);
    for(int m=0;m<4;m++){
     double a=1.+m*1.31,t=.255+m*.333;
     panel(0x1d3b56,at(a,y-1.14,t),at(a+1.26,y-1.14,t+.32),at(a+1.26,y+1.14,t+.32),at(a,y+1.14,t));
    }
   }
  }else{
   block(0x5e6e72,3.7,0,.01,4.52,5.4,.21);
   for(int j:{-1,1}){
    double y=j*1.26;
    block(0xacb5b6,3.7,y,.22,3.91,2.07,1.39);
    block(0x39444b,3.7,y,1.61,3.62,1.72,.05);
    if(r.tier>=3)for(int k:{-1,1})disc(0x788588,3.7+k*.89,y,1.66,.736,.08,8);
   }
  }
  if(site.top-site.datum>57)block(0x9a9892,x-1.32,d*.39,h+.12,.104,.104,4.21);
 }
 #include "MetroSkyGarden.inl"
};

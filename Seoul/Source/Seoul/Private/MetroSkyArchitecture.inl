// Projected metres, local y points towards the Han. Derived from OSM way 64989671.
static P towerXY(){return P(-3242.255,6028.14);}
static P along63(){return P(.621,.784).GetSafeNormal();}
static P river63(){auto u=along63();return P(u.Y,-u.X);}
static P landing63(double x,double y){return towerXY()+along63()*x+river63()*y;}
static P local63(P p){P v=p-towerXY();return P(v|along63(),v|river63());}
double base63=0.;
UProceduralMeshComponent* liftCab=nullptr;
UProceduralMeshComponent* entryGlass[2]{};
UProceduralMeshComponent* liftGlass[2]{};
int curtainCount=0;
void towerModel(Builder& b){
 base63=terrain(landing63(0,45))+.20;
 for(int i=-13;i<=13;i+=2)for(int j=29;j<=45;j+=2)base63=FMath::Max(base63,terrain(landing63(i,j))+.36);
 // A graded threshold connects the flat lobby to the local height field.
 for(int i=-7;i<7;i++){
  auto paving=[&](double x,double y){
   P p=landing63(x,y);return pos(p,FMath::Lerp(base63+.009,terrain(p)+.117,(y-44.)/5.));
  };
  b.ink(i%2?0xb8aa92:0xb3a58f);
  b.face(Heritage,paving(i,44.),paving(i+1,44.),paving(i+1,49.),paving(i,49.),P(0,0),P(1,1),false,true);
 }

 auto at=[&](double x,double y,double z){return pos(landing63(x,y),base63+z);};
 auto piece=[&](int m,uint32 rgb,double x,double y,double z,double w,double deep,double h){
  b.ink(rgb);b.beam(m,landing63(x,y),along63(),base63+z,w,deep,h);
 };
 auto brass=[&](double x,double y,double z,double w,double deep,double h){
  piece(MetalTint,0xb68b51,x,y,z,w,deep,h);
 };
 // Render each pane with its own vertices and a stable sub-degree normal error.
 // The real footprint fixes the axes and extents. Rounded shoulders and setbacks are fitted.
 auto ring=[&](int edge,double s,double z){
  double alpha=FMath::Clamp(z/249.6,0.,1.);
  double a=21.95-4.4*(1.-pow(1.-alpha,3.)),v=29.95;
  double x=edge==0?a*s:edge==1?a:edge==2?-a*s:-a;
  double y=edge==0?v:edge==1?-s*v:edge==2?-v:v*s;
  return at(x,y,z);
 };
 int offset=0;
 for(int edge=0;edge<4;edge++){
  int bays=edge%2?65:47;
  for(int row=0;row<60;row++){
   double low=row?row*4.10:-4.,high=row==59?249.6:(row+1)*4.10;
   for(int j=0;j<bays;++j){
    double l=2.*j/bays-1.,r=2.*(j+1)/bays-1.;
    V a=ring(edge,l,low),c=ring(edge,r,low),d=ring(edge,r,high),e=ring(edge,l,high);
    bool upper=row==59;
    b.ink(upper?0xb5a694:0xb9a16d);
    int m=upper?DeckGlass:TowerGlass;
    auto& vs=b.parts[m].ProcVertexBuffer;int start=vs.Num();
    if(upper&&edge==0&&abs(j-23)<=1)continue;
    b.face(m,a,c,d,e);
    if(vs.Num()!=start+4)continue;
    double phi=(j+offset)*17.37+row*42.381;
    for(int k=0;k<4;k++){
     auto& pt=vs[start+k];
     pt.Normal=(pt.Normal+(c-a).GetSafeNormal()*(.0024*sin(phi))+V::UpVector*(.0034*cos(phi*1.271))).GetSafeNormal();
     pt.UV0=P(offset+j+(k==1||k==2?1.:0.),row+(k>=2?1.:0.));
    }
    ++curtainCount;
    if(upper&&j%2==0){
     P p(a.X,a.Y);b.ink(0x52442d);b.beam(MetalTint,p,along63(),a.Z,.077,.078,high-low);
    }
   }
  }
  offset+=bays;
 }
 for(int row=1;row<=60;++row){
  double level=row==60?249.46:row*4.10;
  for(int side:{-1,1}){
   double a=local63(P(ring(1,0,level).X,ring(1,0,level).Y)).X;
   brass(0.,30.*side,level-.081,2.*a+.13,.113,.178);
   brass(side*a,0.,level-.081,.111,60.,.178);
  }
 }
 // Lower lobby, upper floor, open roof, continuous exterior lift spine.
 piece(Heritage,0x5e5549,0,0,241.65,35.3,59.98,.25);
 for(int i=-14;i<=14;i++)for(int j=-15;j<15;j++){
  piece(Heritage,((i-j)%4?0xb39a83:0xb09984),i*1.21,j*2.+1.,241.891,1.202,1.993,.017);
 }
 for(int i=-3;i<=3;i++){
  piece(MetalTint,0xcfa369,4.8*i,26.,241.899,.021,6.7,.014);
  if(i)piece(FestivalPoint,0xffc17d,4.8*i,29.71,242.018,4.78,.041,.024);
 }
 piece(Heritage,0xc8bdae,0,0,249.34,35.32,60,.26);
 for(int k=0;k<60;++k){
  piece(Heritage,k%2?0x92775c:0x87745b,0,k-29.5,249.6,35.27,.988,.032);
  if(k%3==0)for(int s:{-1,1})brass(17.45*s,k-29.,249.6,.075,.083,1.43);
 }
 for(int s:{-1,1}){
  piece(DeckGlass,0xc6dddc,17.52*s,0,249.62,.04,59.91,1.36);brass(17.52*s,0,250.99,.085,60,.085);
  if(s>0){for(int wing:{-1,1}){piece(DeckGlass,0xc6dddc,wing*9.4,29.91,249.62,16.2,.044,1.36);brass(wing*9.4,29.91,250.97,16.2,.08,.084);}}
  else{piece(DeckGlass,0xc6dddc,0,s*29.91,249.62,35.,.044,1.36);brass(0,s*29.91,250.97,35.,.08,.084);}
  for(int i=0;i<11;++i)if(i!=5||s<0)brass(-16.+3.2*i,s*29.9,249.62,.069,.073,1.42);
  piece(Heritage,0x39352e,s*1.98,32.,0,.21,4.,252.95);
  brass(s*1.84,34.08,0,.108,.19,253.);
  for(int i=0;i<61;i++)brass(s*1.94,32.,i*4.11,.25,4.28,.125);
 }
 piece(Heritage,0x5b5343,0,32.,252.86,4.35,4.4,.32);
 // 60F lift landing and roof landing lead through the centre of the north-east wall.
 for(double level:{241.9,249.65}){
  piece(Heritage,0xb6a488,0,32.,level-.23,4.16,4.31,.23);
  for(double s:{-1.,1.})brass(s*1.18,29.79,level,.132,.45,2.74);
  brass(0,29.79,level+2.67,2.49,.45,.143);
 }
 for(int i=-3;i<=3;i++){
  piece(Heritage,0x484139,i*3.65,32.,-2.,3.63,24.,2.);
  for(int y=0;y<14;y++)for(int j=-1;j<=1;j++)
   piece(Heritage,((i+y+j)%3?0xcfc4b6:0xc7baaa),i*3.65+j*1.2166,30.5+y,-.031,1.211,.996,.036);
  brass(i*3.65+1.823,37.,-.007,.013,14.,.017);
  piece(Heritage,0xa99e8e,i*3.65,37.,5.63,3.65,14.43,.265);
  for(int j=0;j<3;++j)piece(FestivalPoint,0xffc471,i*3.65,35.8+3.3*j,5.61,2.87,.063,.04);
  for(int j=0;j<9;++j)brass(i*3.65+j*.393-1.6,30.145,0,.084,.16,5.75);
 }
 for(double s:{-1.,1.}){
  piece(DeckGlass,0xe2c687,s*7.13,44.,0.,11.2,.076,5.72);
  piece(DeckGlass,0xe2c687,s*12.72,37.,0.,.07,14.,5.7);
  for(int j=0;j<6;++j)brass(s*(1.52+j*2.221),44.,0.,.124,.14,5.7);
  piece(Heritage,0x453428,s*8.,36.96,0.,5.7,1.12,1.04);
  piece(Heritage,0xeee6de,s*8.,36.96,1.04,5.84,1.29,.077);
  for(int j=0;j<3;j++){
   piece(MetalTint,0x312f2c,s*(6.2+j*1.76),37.,1.11,.46,.18,.365);
   piece(FestivalPoint,0x4e879a,s*(6.2+j*1.76),37.1,1.19,.405,.015,.228);
  }
  for(double q:{241.9,249.65}){
   for(int j=0;j<4;j++){
    piece(Heritage,0x473c30,12.*s,4.+j*5.,q,1.54,3.41,.402);
    piece(Heritage,q>245?0x597741:0xf2ddbe,12.*s,4.+j*5.,q+.402,1.48,3.35,.084);
    if(q>245)for(int k=0;k<28;k++)piece(Heritage,k%3?0x48613e:0x637d43,12.*s+.54*sin(9.*k),2.5+j*5.+k*.104,q+.462,.18,.14,.21+.18*sin(k*.74));
   }
  }
  piece(Heritage,0x585041,s*8.7,8.,241.9,.53,.64,7.49);
  piece(FestivalPoint,0xffba69,s*8.7,8.34,241.9,.053,.029,7.4);
 }
 // Slats and luminous rings above the viewing gallery.
 for(int i=-8;i<=8;i++){
  piece(Heritage,0x8f6d45,1.88*i,16.,249.17,.174,25.8,.184);
  piece(FestivalPoint,0xffb268,1.88*i,16.,249.153,.049,25.45,.017);
 }
 piece(Heritage,0x494139,0,-7.,241.9,14.,18.,7.41);
 piece(Heritage,0x655f57,0,-7.,249.63,14.,18.,3.86);
 for(int k=0;k<2;k++){
  Builder door(V::ZeroVector);
  door.ink(0x98c7d3);door.beam(DeckGlass,P(0,0),along63(),0,1.49,.061,3.41);
  door.ink(0xeac986);door.beam(MetalTint,along63()*(k?-.71:.71),along63(),0,.063,.088,3.41);
  door.beam(MetalTint,P(0,0),along63(),1.,1.49,.094,.067);
  entryGlass[k]=door.finish(owner,false);
  entryGlass[k]->SetWorldLocation(at(k?.75:-.75,44.,0.)*100.);
 }
 Builder cab(V::ZeroVector);
 auto interior=[&](int m,uint32 col,double x,double y,double z,double w,double deep,double h){
  cab.ink(col);cab.beam(m,along63()*x+river63()*y,along63(),z,w,deep,h);
 };
 interior(Heritage,0x60493b,0,0,-.22,3.77,3.85,.22);
 interior(Heritage,0x393329,0,0,2.96,3.82,3.85,.19);
 for(double side:{-1.,1.}){
  interior(MetalTint,0xb59569,side*1.78,1.79,0,.098,.124,3.);
  interior(MetalTint,0xc69e65,side*1.77,0,1.,.074,3.67,.067);
  interior(DeckGlass,0xbfd9dc,side*1.81,0.,0,.039,3.67,3.);
  interior(FestivalPoint,0xfed6a1,side*1.17,0.,2.94,.104,3.42,.034);
 }
 interior(DeckGlass,0xb4d8e4,0.,1.86,0.,3.61,.036,3.);
 interior(MetalTint,0xc6a177,0.,1.78,1.02,3.55,.082,.068);
 interior(MetalTint,0x3f3834,1.48,1.73,1.13,.34,.12,.68);
 for(int i=0;i<3;i++)interior(FestivalPoint,0xfaba68,1.48,1.66,1.27+.18*i,.07,.03,.071);
 liftCab=cab.finish(owner);liftCab->SetWorldLocation(at(0,32.,0.)*100.);
 for(int k=0;k<2;k++){
  Builder door(V::ZeroVector);door.ink(0xb59666);
  door.beam(MetalTint,P(0,0),along63(),0.,.96,.088,2.95);
  liftGlass[k]=door.finish(owner);
  liftGlass[k]->SetWorldLocation(at(k?1.57:-1.57,34.,0.)*100.);
 }
 b.color=FColor::White;
}

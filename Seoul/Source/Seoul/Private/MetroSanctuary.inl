// Changchun Methodist Church. The western footprint is the long sanctuary,
// the separately registered eastern footprint is a lower annex. Heights
// and walls use AL_D010 and the local footprint. Ornament is an estimate.
void sanctuary(Builder& b,const Block& site){
 P edge=site.poly[2]-site.poly[3];
 P u=edge.GetSafeNormal(),v=outward(u),origin=(site.poly[2]+site.poly[3])*.5;
 double w=edge.Size(),d=(site.poly[0]-site.poly[3]).Size(),z=site.datum,peak=site.top-z;
 auto loc=[&](double x,double distance){return origin+u*x+v*distance;};
 auto at=[&](double x,double dist,double high){return pos(loc(x,dist),z+high);};
 auto box=[&](int c,double x,double depth,double low,double width,double leg,double rise,int mat=PalaceStone){
  if(width>.002&&leg>.002&&rise>.002){b.ink(c);b.beam(mat,loc(x,depth),u,z+low,width,leg,rise);}
 };
 auto stone=[&](int c,double x,double depth,double high,double width,double length){
  box(c,x,depth,high,width,length,.156);
 };
 auto arch=[&](P p,P right,double bottom,double width,double h,int panes){
  const double r=width*.5,shoulder=bottom+h-r*1.48;
  const P front=outward(right);
  auto q=[&](double a,double lift,double stepOut){return pos(p+right*a+front*stepOut,z+lift);};
  auto bar=[&](int c,double a,double base,double size,double howHigh,double projection,double thick,int material=PalaceStone){
   b.ink(c);b.beam(material,p+right*a+front*projection,right,z+base,size,thick,howHigh);
  };
  bar(0x26343c,0,bottom,width,shoulder-bottom,.052,.066);
  bar(0xc9b098,0,bottom-.097,width+.36,.112,.125,.274);
  for(double side:{-1.,1.}){
   bar(0xbfa68a,side*(r+.083),bottom,.154,shoulder-bottom+.047,.098,.192);
   bar(0x644936,side*(r-.039),bottom,.081,shoulder-bottom+.035,.123,.083);
   auto curve=[&](int n,double out){
    double t=n*.1;
    return q(side*(r+out)*(1.-t*t),shoulder+t*(r+out)*1.48,.127);
   };
   for(int i=0;i<10;i++){
    V a=curve(i,0.),f=curve(i+1,0.),g=curve(i+1,.155),k=curve(i,.155);
    b.ink(i%2?0xb79e86:0xd3b796);
    if(side<0)b.face(PalaceStone,a,f,g,k);else b.face(PalaceStone,k,g,f,a);
    V l=q(0,shoulder-.031,.114);b.ink((i/2)%2?0x3e5162:0x546673);
    if(side<0)b.face(KyoboRibbon,f,a,l,l,P(0,0),P(1,1),true);
    else b.face(KyoboRibbon,a,f,l,l,P(0,0),P(1,1),true);
   }
  }
  for(int j=0;j<panes;j++){
   double x=width*((j+.5)/panes-.5),cw=width/panes;
   for(int n=0;n<6;n++){
    constexpr int tint[]={0x4c6371,0x354352,0x52646c,0x714b41,0x876f52,0x375672};
    bar(tint[(j*7+n*3+j*n)%6],x,bottom+(shoulder-bottom)*n/6.,cw-.046,(shoulder-bottom)/6.-.035,.089,.04,KyoboRibbon);
   }
   if(j>0)bar(0x373a38,x-cw*.5,bottom,.045,shoulder-bottom+.028,.141,.077,MetalTint);
  }
 };
 double bottom=-1.;
 for(auto a:site.poly)bottom=FMath::Min(bottom,terrain(a)-z-.64);
 // Brick nave. The roof ridge runs east-west behind the two west spires.
 const double soffit=14.67,crest=19.85;
 box(0x8a4b3b,0,-d*.5,bottom,w,d,soffit-bottom);
 box(0x9d8e77,0,-d*.5,bottom,w+.178,d+.108,1.22-bottom);
 for(double side:{-1.,1.}){
  double x=w*.5*side;
  b.ink(0x666954);
  b.face(PalaceStone,at(x*1.022,.014,soffit),at(x*1.022,-d,soffit),at(0,-d,crest),at(0,.014,crest),P(0,0),P(1,1),false,true);
  for(int i=0;i<70;i++){
   double a=-d*i/70.;b.ink(0x41483c);
   b.face(MetalTint,at(x*1.022,a,soffit+.031),at(x*1.022,a-.044,soffit+.031),at(0,a-.044,crest+.031),at(0,a,crest+.031),P(0,0),P(1,1),false,true);
  }
  double depth=side>0?0:-d;
  b.ink(0x944e3b);
  b.face(PalaceStone,at(-x,depth,soffit-.04),at(x,depth,soffit-.04),at(0,depth,crest),at(0,depth,crest),P(0,0),P(1,1),true);
  for(int j=0;j<8;j++){
   double y=-7.56-(j+.5)*(d-7.65)/8.;
   arch(loc(x,y),-v*side,4.31,2.08,8.91,3);
   box(0x615248,x+side*.069,y,1.57,.197,1.88,1.76,KyoboRibbon);
   box(0x9c5d44,x,y-1.817,.95,.438,.424,13.36);
  }
 }
 stone(0xc4ac93,0,-d*.5,soffit-.14,w+.538,d+.327);
 box(0x606152,0,-d*.5,crest-.073,.24,d+.36,.216,MetalTint);
 for(int j=-1;j<=1;j++){
  arch(loc(j*3.17,.004),u,4.71,2.07,6.42,4);
  box(0x413023,j*3.17,.067,.083,2.62,.167,3.13);
  for(int k:{-1,1}){
   box(0x6b4b33,j*3.17+k*.636,.167,.157,1.19,.06,2.83);
   box(0x31434b,j*3.17+k*.636,.221,1.171,.904,.054,1.573,KyoboRibbon);
  }
 }
 stone(0xc8b39a,0,.573,3.34,10.2,1.145);
 caption(b,SeoulPlaces::ChurchName,loc(0,.273),u,z+3.662,5.04,.684,0xf4deb6);
 // Rose window tracery. Concentric tracery and the coloured segments
 // are modelled as a shallow recess on the central gable.
 auto rose=[&](int i,double r,double projectOut){
  double t=i*(UE_DOUBLE_PI/20.);
  return at(r*FMath::Cos(t),projectOut,13.813+r*FMath::Sin(t));
 };
 for(int j=0;j<40;j++){
  constexpr int glass[]={0x314450,0x435277,0x905b50,0x3a5961,0x918160};
  b.ink(glass[(j/2)%5]);
  b.face(KyoboRibbon,rose(j+1,1.789,.079),rose(j,1.789,.079),rose(0,0,.079),rose(0,0,.079),P(0,0),P(1,1),true);
  for(double radius:{.44,.97,1.73,1.866}){
   b.ink(radius>1.?0xcab396:0xb4a089);
   double ow=radius>1.?.134:.056;
   b.face(PalaceStone,rose(j,radius,.156),rose(j+1,radius,.156),rose(j+1,radius+ow,.156),rose(j,radius+ow,.156));
  }
  if(j%2==0){
   b.ink(0xc4ae92);b.face(PalaceStone,rose(j,.44,.146),rose(j+1,.44,.146),rose(j+1,1.74,.146),rose(j,1.74,.146));
  }
 }
 for(double side:{-1.,1.}){
  double x=side*(w*.5-2.738);
  box(0x854534,x,-2.84,bottom,5.415,5.71,19.94-bottom);
  for(double f:{-1.,1.}){
   box(0x995742,x+f*2.52,-2.79,.18,.481,5.936,20.13);
   for(int n=1;n<=8;n++)stone(0xb58e73,x+f*2.52,-2.79,n*2.485,.541,6.026);
  }
  for(double h:{.79,4.2,12.24,19.72,20.06})stone(0xc7ae92,x,-2.84,h,5.71,6.);
  for(int j=-1;j<=1;j++){
   arch(loc(x+j*1.31,.052),u,13.26,.904,5.53,2);
   arch(loc(x+side*2.72,-2.84+j*1.31),-v*side,13.26,.904,5.53,2);
  }
  arch(loc(x,.054),u,5.,2.1,6.41,3);
  const P c=loc(x,-2.84);
  roundBase(b,c,z+20.189,.352,2.831,2.747,0x4f665e,MetalTint,8);
  roundBase(b,c,z+20.53,peak-22.09,2.747,.164,0x49615c,MetalTint,8);
  box(0xddc093,x,-2.84,peak-1.59,.077,.115,1.59,MetalTint);
  box(0xddc093,x,-2.84,peak-.511,.86,.119,.101,MetalTint);
 }
 b.color=FColor::White;
}


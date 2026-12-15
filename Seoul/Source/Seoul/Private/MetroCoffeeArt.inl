// Framed prints in room space. The left drawing traces the same polygon
// as the game's district picker. The brass square marks this actual address.
const auto& outline=regions[site.id];
P lowPt(1.e7,1.e7),highPt=-lowPt;
for(P pt:outline){
 lowPt.X=FMath::Min(lowPt.X,pt.X);lowPt.Y=FMath::Min(lowPt.Y,pt.Y);
 highPt.X=FMath::Max(highPt.X,pt.X);highPt.Y=FMath::Max(highPt.Y,pt.Y);
}
const P middle=(lowPt+highPt)*.5;
const double shrink=.957/FMath::Max(1.,(highPt-lowPt).GetAbsMax());
for(int side:{-1,1}){
 double depth=side<0?2.395:2.5;
 bool mural=side<0;
 auto framePart=[&](double y,double z,double width,double height,uint32 paper,int mode=0){
  piece(oak,1,side*3.527,y,z,.101,width,height);
  piece(brass,4,side*3.473,y,z+.021,.012,width-.041,height-.042);
  piece(paper,mode,side*3.464,y,z+.029,.012,width-.06,height-.058);
 };
 if(mural){
  framePart(depth,1.094,1.418,1.33,0xfff1d4,7);
  auto paperPoint=[&](P pt){P q=(pt-middle)*shrink;return P(depth+q.X,1.75-q.Y);};
  auto inkLine=[&](P a,P d,double width,uint32 paint,double offset){
   P e=(d-a).GetSafeNormal();P wing(-e.Y*width*.5,e.X*width*.5);
   a-=e*.003;d+=e*.003;auto mark=[&](P pt){return loc(side*offset,pt.X,pt.Y);};
   V p0=mark(a-wing),p1=mark(a+wing),p2=mark(d+wing),p3=mark(d-wing);
   int start=verts.Num();b.ink(paint);b.face(CoffeeRoom,p0,p1,p2,p3);b.face(CoffeeRoom,p3,p2,p1,p0);skin(start,7);
  };
  for(int j=-3;j<=3;j++){
   double shift=j*.154;
   inkLine(P(depth-.554,1.75+shift),P(depth+.554,1.75+shift),.002,0xbea880,3.452);
   inkLine(P(depth+shift,1.235),P(depth+shift,2.265),.002,0xbea880,3.452);
  }
  for(int j=0;j<outline.Num();j++){
   P p1=paperPoint(outline[j]),p2=paperPoint(outline[(j+1)%outline.Num()]);
   if((p2-p1).SizeSquared()>1.e-10)inkLine(p1,p2,.013,accent,3.448);
  }
  P pinPt=paperPoint(site.origin());
  piece(0xce3a15,0,-3.439,pinPt.X,pinPt.Y-.032,.015,.064,.064);
  piece(0xffefcd,0,-3.427,pinPt.X,pinPt.Y-.009,.008,.018,.018);
 }else{
  // Three small reliefs with layered ridgelines from the local height field.
  for(int j=-1;j<=1;j++){
   const double y=depth+j*1.045,z=1.157+.078*((j+site.id+1)%3);
   framePart(y,z,.882,1.138,j?0xf2dec2:0xd6d6c5,7);
   auto printPt=[&](int sampleIndex,int hill){
    const double frac=double(sampleIndex)/38.;
    P q=site.origin()+P((frac-.5)*4100+j*211.,hill*349.-345.);
    double high=.41+.25*FMath::Clamp((terrain(q)-base)/110.,-.38,1.18)+.117*cos(frac*6.6+hill+site.id)-hill*.106;
    return loc(3.445-hill*.008,y-.353+.706*frac,z+.117+FMath::Max(.048,high));
   };
   for(int k=0;k<3;k++)for(int jx=0;jx<38;jx++){
    int start=verts.Num();b.ink(k==0?0xc28761:k==1?accent:0x283737);
    V a0=printPt(jx,k),a1=printPt(jx+1,k),d0=a0,d1=a1;d0.Z=d1.Z=base+z+.117;
    b.face(CoffeeRoom,d0,a0,a1,d1);b.face(CoffeeRoom,d1,a1,a0,d0);skin(start,0);
   }
   for(int k=0;k<28;k++){
    int start=verts.Num();b.ink(0xd77139);
    auto sun=[&](int n){return loc(3.451,y-.081+.124*cos(PI*n/14.),z+.84+.124*sin(PI*n/14.));};
    V centre=loc(3.451,y-.081,z+.84);
    b.face(CoffeeRoom,centre,sun(k),sun(k+1),centre,P(),P(),true);
    b.face(CoffeeRoom,centre,sun(k+1),sun(k),centre,P(),P(),true);skin(start,0);
   }
  }
 }
}
for(int side:{-1,1}){
 const double x=side*3.246,y=site.id%2?.436:4.078;
 vessel(0xb8ab92,2,x,y,.001,.153,.221,.437,22);
 vessel(0x302119,0,x,y,.439,.205,.205,.018);
 for(int j=0;j<27;j++){
  double a=j*2.39996+site.id*.42;
  double reach=.195+.142*(j%4)/4.,height=.85+.62*(j%7)/7.;
  V origin=loc(x,y,.452),tip=loc(x+reach*cos(a),y+reach*sin(a),height);
  V rib=loc(x+.51*reach*cos(a),y+.51*reach*sin(a),height+.013);
  V wing=(-V(u,0.)*sin(a)-V(in,0.)*cos(a))*.069;
  int start=verts.Num();
  b.ink(j%2?0x3c6038:0x718448);
  for(int rev:{-1,1}){
   V bend=rib+wing*rev-V(0,0,.052);
   b.face(CoffeeRoom,origin,bend,tip,rib);b.face(CoffeeRoom,rib,tip,bend,origin);
  }
  skin(start,7);
 }
}

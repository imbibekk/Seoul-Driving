void viaduct(RailSpan& span){
 auto& r=tracks[span.line];Builder b(r.at(span.a));
 auto box=[&](double a,double end,double y,double z,double w,double h,uint32 rgb,int mat=Heritage){
  b.ink(rgb);
  V l=r.point(a,y-w*.5,z),m=r.point(end,y-w*.5,z),n=r.point(end,y+w*.5,z),o=r.point(a,y+w*.5,z);
  V dz(0,0,h);
  b.face(mat,l,m,m+dz,l+dz);b.face(mat,n,o,o+dz,n+dz);b.face(mat,l+dz,m+dz,n+dz,o+dz);b.face(mat,m,l,o,n);
  if(a<=0||a>=r.arc.Last()-.01||end>=r.arc.Last()-.01||end-a<3){
   b.face(mat,o,l,l+dz,o+dz);b.face(mat,m,n,n+dz,m+dz);
  }
 };
 auto local=[&](double s,double y,double z,double l,double w,double h,uint32 paint,int mat=Heritage){
  auto v=r.point(s,y,z),a=r.dir(s);
  b.ink(paint);b.beam(mat,P(v.X,v.Y),P(a.X,a.Y).GetSafeNormal(),v.Z,l,w,h);
 };
 for(double a=span.a;a<span.b;a+=6){
  double d=FMath::Min(a+6.,span.b);
  box(a,d,0,-1.74,8.34,1.31,0x848783);
  box(a,d,0,-.48,10.28,.47,0xb9bab4);
  for(int side:{-1,1}){
   double y=side*ElevatedRail::lateral;
   box(a,d,y,0.,3.55,.09,0x666563);
   for(double dx:{-.75,.75}){
    box(a,d,y+dx,.19,.084,.13,0xb7b9bc,MetalTint);
   }
   box(a,d,side*4.96,-.37,.27,.99,0xb8bab8);
   box(a,d,side*5.103,.32,.04,.16,0x3d5157);
   box(a,d,side*4.91,1.09,.075,.064,0x91a0a3,MetalTint);
   box(a,d,y,5.38,.035,.038,0x50473a);
   box(a,d,y,5.78,.027,.031,0x574b38);
   local(a,side*4.92,.58,.09,.08,.57,0x606d76);
   local(a,y,5.38,.022,.023,.41,0x534939);
  }
 }
 for(double s=span.a;s<span.b;s+=.75){
  for(int side:{-1,1})local(s,side*ElevatedRail::lateral,.088,.235,2.48,.112,0xa3a09a);
 }
 for(double s=span.a+10.;s<span.b;s+=30.){
  local(s,0,0,.19,.19,6.45,0x59636b);
  local(s,0,6.13,.13,5.74,.13,0x556670);
  for(int side:{-1,1}){
   local(s,side*2.33,5.42,.08,.085,.75,0x505660);
   for(int i=0;i<4;i++)local(s,side*2.33,5.79+i*.07,.16,.18,.03,0x9daba6);
   local(s+4,4.85*side,1.07,.11,.11,.16,0xe0bc68,Acrylic);
  }
 }
 for(auto q:r.supports)if(q.X>=span.a&&q.X<span.b){
  double s=q.X;V v=r.at(s);
  bool arch=q.Z!=q.Y;
  local(s,arch?(q.Y+q.Z)*.5:q.Y*.5,-2.89,2.27,arch?q.Z-q.Y+2.02:8.96+FMath::Abs(q.Y),1.2,0xb1b1aa);
  for(double y:{q.Y,q.Z}){
   V foot=r.point(s,y,0);double deep=v.Z-riverFloor(P(foot.X,foot.Y),terrain(P(foot.X,foot.Y)))+4.2;
   local(s,y,-deep,1.62,1.59,FMath::Max(1.,deep-2.8),0xaaa9a1);
   local(s,y,-3.36,1.97,2.14,.48,0x919590);
   local(s,y,-deep+3.94,1.72,1.66,.66,0x777d77);
   if(!arch)break;
  }
 }
 // Over wide clear spans use a tied arch above the structure to keep the roads below open.
 for(int i=1;i<r.supports.Num();i++){
  double a=r.supports[i-1].X,d=r.supports[i].X;
  if(d-a<100||a<span.a||a>=span.b)continue;
  for(int side:{-1,1}){
   auto vertex=[&](int j,double dy,double h){
    double t=j/40.;
    return r.point(a+(d-a)*t,5.41*side+dy,-1.26+h+4.*t*(1.-t)*29.);
   };
   box(a,d,side*5.4,-1.43,.75,1.57,0x385764);
   for(int j=0;j<40;j++){
    b.ink(0x477889);
    for(double y:{-.32,.32})b.face(Heritage,vertex(j,y,0),vertex(j+1,y,0),vertex(j+1,y,1.16),vertex(j,y,1.16));
    for(double z:{0.,1.16})b.face(Heritage,vertex(j,-.32,z),vertex(j+1,-.32,z),vertex(j+1,.32,z),vertex(j,.32,z));
    double t=j/40.,s=a+(d-a)*t,h=-1.26+4*t*(1.-t)*29.;
    if(j>0)local(s,side*5.41,-.34,.091,.09,h+.46,0x627278,MetalTint);
   }
  }
 }
 for(auto& stop:r.stations)if(stop.s>=span.a&&stop.s<span.b){
  double centre=stop.s;
  for(int side:{-1,1}){
   for(int k=-12;k<12;k++){
    double a=centre+k*6,d=a+6;
    box(a,d,side*6.46,-.69,4.74,2.16,0xd4cfbf);
    for(double fx:{.2,1.2,2.2,3.2,4.2,5.2}){
     local(a+fx,side*6.46,1.468,.016,4.74,.009,0x948d85);
     for(double dy:{4.26,4.48})for(double tx:{.042,.31,.55,.783})local(a+fx-.12+tx,dy*side,1.502,.073,.072,.012,0xe0a21c);
    }
    for(double off:{5.4,6.57,7.74})box(a,d,side*off,1.468,.014,.007,0x948d85);
    box(a,d,side*4.38,1.47,.44,.032,0xffc439,Acrylic);
    box(a,d,side*7.02,6.64,5.92,.3,0x697e8b);
    box(a,d,side*7.13,6.54,5.24,.1,0xe7eeee);
    box(a,d,side*8.73,1.47,.14,1.18,0x52616c);
    box(a,d,side*9.73,5.57,.22,1.24,0xb9c2c3);
    box(a,d,side*9.86,5.73,.045,.44,r.color(),Acrylic);
    box(a,d,side*8.85,-.69,.19,2.2,0x667981);
    box(a,d,side*8.95,.42,.08,.73,0xb7c6ca);
    box(a,d,side*6.04,6.467,.18,.08,0xfffceb,Light);
    local(a,side*8.53,1.48,.19,.19,5.16,0x556575);
    local(a,side*6.8,6.08,.16,5.3,.36,0x5f7182);
    b.ink(0x567e88);
    b.face(AtriumPane,r.point(a,side*8.71,2.61),r.point(d,side*8.71,2.61),r.point(d,side*8.71,6.52),r.point(a,side*8.71,6.52));
    if(k%4==2||k%4==-2){
     local(a,side*7.89,1.47,.71,.58,1.13,0x6e797e,MetalTint);
     local(a,side*7.89,2.46,.74,.62,.17,0x24353d);
     local(a,side*7.89,2.68,.77,.63,.1,0xaab5b6);
    }
    if(k%3==0){
     local(a,side*7.9,1.85,3.36,.52,.12,0x416683);
     local(a,side*8.12,1.96,3.36,.092,.49,0x6189a1);
     for(double off:{-1.32,1.32})local(a+off,side*7.9,1.47,.12,.4,.39,0x555860);
    }
   }
   for(int j=-1;j<=1;j++){
    double s=centre+44*j;auto a=r.dir(s);
    for(int out:{-1,1}){
     double y=side*(out<0?7.82:9.1);double z=out<0?3.05:1.51;
     local(s,y,z,9.1,.24,1.29,0x192f3d);local(s,y,z-.18,9.1,.25,.17,r.color(),Acrylic);
     V origin=r.point(s,y+.133*side*out,z+.09);
     words(b,stop.name,P(origin.X,origin.Y),P(a.X,a.Y)*(-side*out),origin.Z,8.1,1.12,0xfff9ef);
    }
   }
  }
 }
 span.part=b.finish(owner);
}
void railGeometry(P p){
 for(auto& span:spans){
  double d=(p-span.middle).Size();
  if(d<1850.&&!span.part)viaduct(span);
  if(d>1980.&&span.part){span.part->DestroyComponent();span.part=nullptr;}
 }
}

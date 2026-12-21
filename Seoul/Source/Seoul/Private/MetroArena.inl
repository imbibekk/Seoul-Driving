// Seoul World Cup Stadium. The game survey supplies the outer profile
// and pitch axes, the facilities operator supplies the overall height.
// Seating, terracing, luminaires and the membrane sections are renderings.
void sportField(Builder& b,double z,int band){
 const P p=mapPin(SeoulVenues::centre),u=mapPin(SeoulVenues::axis),v=outward(u);
 auto mark=[&](double x,double y,double w,double h){
  b.ink(0xe5e7cf);b.beam(Heritage,p+u*x+v*y,u,z+.021,w,h,.036);
 };
 b.ink(0x49625f);b.beam(Heritage,p,u,z-5.3,86.,128.,5.285);
 b.ink(0x4a8046);b.beam(Heritage,p,u,z-.042,78.,117.,.039);
 for(int k=-6;k<6;++k){
  b.ink((k&1)?0x498044:0x538848);
  b.beam(Heritage,p+v*((k+.5)*8.75),u,z-.029,78.,8.75,.043);
 }
 for(int s:{-1,1}){
  mark(34*s,0,.16,105.12);mark(0,52.5*s,68.12,.16);
  for(int j=0;j<2;j++){
   double width=j?18.32:40.32,depth=j?5.5:16.5;
   mark(0,(52.5-depth)*s,width,.16);
   for(int t:{-1,1})mark(width*t*.5,(52.5-depth*.5)*s,.16,depth);
  }
  mark(0,41.5*s,.28,.28);
  if(band)continue;
  // Curves of the two penalty arcs and corner flags.
  for(int k=-11;k<11;k++){
   auto arc=[&](int n){double a=.9273*n/11.;return pos(p+u*(9.15*sin(a))+v*(s*(41.5-9.15*cos(a))),z+.052);};
   rod3(b,arc(k),arc(k+1),.074,0xeaf0e7,4,Heritage);
  }
  for(int t:{-1,1}){
   auto flag=pos(p+u*(34.*t)+v*(s*52.5),z+.05);
   rod3(b,flag,flag+V(0,0,1.54),.028,0xe9e7da);
   b.ink(0xf29c29);
   b.face(Heritage,flag+V(0,0,1.54),flag+pos(u*.38,1.4),flag+V(0,0,1.26),flag,P(0,0),P(1,1),true);
   auto a=pos(p+u*(t*3.66)+v*(52.5*s),z+.05);
   rod3(b,a,a+V(0,0,2.44),.074,0xf3ede3);
   rod3(b,a+V(0,0,2.44),a+pos(v*(1.92*s),1.86),.041,0xc2c5bb);
  }
  for(int t=-10;t<=10;t++){
   auto a=pos(p+u*(t*.366)+v*(52.5*s),z+2.49);
   auto d=a+pos(v*(1.92*s),-.58);
   rod3(b,a,d,.016,0xd9d7d4,3);rod3(b,d,d-V(0,0,1.87),.016,0xd9d7d4,3);
  }
  rod3(b,pos(p-u*3.66+v*(52.5*s),z+2.49),pos(p+u*3.66+v*(52.5*s),z+2.49),.074,0xf3ede3);
 }
 mark(0,0,68.,.16);mark(0,0,.32,.32);
 for(int j=0;j<48;++j){
  double a=j*2*UE_DOUBLE_PI/48.;
  P w=u*cos(a)+v*sin(a);
  b.ink(0xe5e7cf);b.beam(Heritage,p+w*9.15,w,z+.02,.165,1.21,.036);
 }
}
void arena(Builder& b,double z,int band){
 const P centre=mapPin(SeoulVenues::centre),u=mapPin(SeoulVenues::axis),v=outward(u);
 const int slices=128,arcStep=band==2?4:band==1?2:1;
 auto outside=[&](int i){return mapPin(SeoulVenues::lip[i%slices]);};
 auto rounded=[&](int i,double rx,double ry,double power){
  P w=outside(i)-centre;
  double l=FMath::Pow(FMath::Pow(FMath::Abs((w|u))/rx,power)+FMath::Pow(FMath::Abs((w|v))/ry,power),-1./power);
  return centre+w*l;
 };
 auto frontRing=[&](int i){return rounded(i,43.,66.,6.5);};
 auto last=[&](int i){return centre+(outside(i)-centre)*.812;};
 auto sail=[&](int i,double f){
  const double a=i*(2.*UE_DOUBLE_PI/slices);
  P p=FMath::Lerp(rounded(i,54.,78.,4.1),outside(i),f);
  double height=35.1+f*2.1+3.7*FMath::Cos(2*a)+.96*FMath::Cos(16*a)-4.76*f*(1-f);
  return pos(p,z+height);
 };
 auto skin=[&](V a,V d,V c,V e,int rgb,int mat=Heritage){
  b.ink(rgb);b.face(mat,a,d,c,e,P(0,0),P(1,1),false,true);
 };
 if(band!=2)sportField(b,z,band);
 for(int i=0;i<slices;i+=arcStep){
  int j=i+arcStep;
  auto a=outside(i),d=outside(j),l=last(i),r=last(j),x=frontRing(i),y=frontRing(j);
  auto side=[&](P p,double f){return centre+(p-centre)*f;};
  // Six levels of circulation behind the terraced stands.
  int floors=band==2?1:6;
  P a1=side(a,.905),d1=side(d,.905);
  for(int k=0;k<floors;k++){
   double h=z+24.*k/floors,top=z+24.*(k+1)/floors;
   double h0=k?h:FMath::Min3(z-2.,publicLevel(a1)-1.,publicLevel(d1)-1.);
   b.ink(band==2?0x727f84:k==0?0x4f585b:k==4?0x4a6876:0x768385);
   b.face(Heritage,pos(a1,h0),pos(d1,h0),pos(d1,top),pos(a1,top));
   if(!band){
    P n=(d1-a1).GetSafeNormal();
    b.ink(k==0?0xb6b7ae:0xc6c6bf);b.beam(Heritage,(a1+d1)*.5,n,top-.84,(a1-d1).Size()+.3,1.25,.9);
    b.ink(0x969b98);b.beam(Heritage,a1,n,h0,.68,1.21,top-h0);
    if(k==0&&i%4==1)b.beam(Light,(a1+d1)*.5+outward(n)*-.52,n,top-1.11,3.88,.11,.093);
   }
  }
  skin(pos(a1,z+24.),pos(d1,z+24.),pos(r,z+29.5),pos(l,z+29.5),0x8b9497);
  skin(pos(a,z+26.2),pos(d,z+26.2),pos(d1,z+24.),pos(a1,z+24.),0xaeb4b7);
  if(band!=2){
   int rows=band?2:58;
   for(int k=0;k<rows;k++){
    double f=double(k)/rows,g=double(k+1)/rows;
    double h=z+.85+28.65*f,top=z+.85+28.65*g;
    auto row=[&](P s,P e,double t){return FMath::Lerp(s,e,t);};
    P h0=row(x,l,f),h1=row(y,r,f),t0=row(x,l,g),t1=row(y,r,g);
    bool stairs=i%8==0,club=k==26||k==27||k==28;
    bool exitBay=i%8==1&&((k>=12&&k<=15)||(k>=39&&k<=42));
    int ink=stairs||k==10||k==37?0xb8afa0:club?0x636763:exitBay?0x34393a:k>=29?0x8f9296:k<8?0x7b8388:0x949b9f;
    if(band)skin(pos(h0,h),pos(h1,h),pos(t1,top),pos(t0,top),ink);
    else{
     skin(pos(h0,top),pos(h1,top),pos(t1,top),pos(t0,top),ink);
     if(!exitBay&&!stairs&&!club){
      // Stagger the three-seat modules over their supporting tread.
      double shade=(((i*31+k*17)%13)-6)*.008;
      auto forward=[&](P seat){return FMath::Lerp(seat,centre,.003);};
      P s0=forward(h0),s1=forward(h1);
      b.ink((shade<0?0x717a81:0x828b91)+(k%3)*0x040404);
      b.face(Heritage,pos(s1,top+.025),pos(s0,top+.025),pos(s0,top+.341),pos(s1,top+.341));
      if(k%2==0)for(int seat=1;seat<4;seat++){
       P at=FMath::Lerp(s0,s1,seat*.25);
       P pad=(s1-s0).GetSafeNormal()*.031;
       b.ink(0x454d54);b.face(Heritage,pos(at+pad,top),pos(at-pad,top),pos(at-pad,top+.362),pos(at+pad,top+.362));
      }
     }
     if(stairs&&k%3==0){
      auto m=pos((h0+h1)*.5,top);
      rod3(b,m,m+V(0,0,1.01),.047,0xbdc3c1,4);
     }
     b.ink(stairs?0x928876:club||exitBay?0x303a43:0x56636d);
     b.face(Heritage,pos(h1,h),pos(h0,h),pos(h0,top),pos(h1,top));
    }
   }
   b.ink(i%8<2?0x31475b:0x29475b);b.face(Heritage,pos(y,z-.44),pos(x,z-.44),pos(x,z+.85),pos(y,z+.85));
   if(!band){
    if(i%8==0)rod3(b,pos((x+y)*.5,z+2.),pos((l+r)*.5,z+30.72),.058,0xb8c1bf,4);
    double deckLevel=z+14.1;
    auto railA=FMath::Lerp(x,l,.446),railB=FMath::Lerp(y,r,.446);
    b.ink(0x3e5762);b.face(MetalTint,pos(railB,deckLevel-.63),pos(railA,deckLevel-.63),pos(railA,deckLevel+1.01),pos(railB,deckLevel+1.01));
    rod3(b,pos(railA,deckLevel+1.03),pos(railB,deckLevel+1.03),.138,0xb5b6aa,4);
   }
   // Fill the spaces beyond the rectangular field, following the lower seats.
   b.tri(Heritage,pos(centre,z-.036),pos(x,z-.036),pos(y,z-.036));
  }
  int n=band?2:6;
  for(int k=0;k<n;k++){
   double f=double(k)/n,g=double(k+1)/n;
   auto A=sail(i,f),B=sail(j,f),C=sail(j,g),D=sail(i,g);
   int ink=(i%8==0||i%8==7)?0xbfc3c5:k==0?0xc9cecf:((i+k)%3==0)?0xe4e1da:0xdcdcd8;
   b.ink(ink);b.tri(Heritage,A,B,C);b.tri(Heritage,C,D,A);
   if(!band){
    V dz(0,0,.195);
    b.ink(0xadaea9);b.face(Heritage,D-dz,C-dz,B-dz,A-dz);
    if(!(i%2)){
     rod3(b,A,D,.131,0xadb4b6,4);
     auto dip=[](double t){return V(0,0,1.79+5.16*t*(1.-t));};
     rod3(b,A-dip(f),D-dip(g),.188,0x969d9d,5);
     rod3(b,A-dip(f),D-dz,.097,0xbcc1c0,4);
     rod3(b,A-dz,D-dip(g),.083,0x8a949a,4);
    }
    if(k%2==0)rod3(b,D-dz,C-dz,.127,0x999e9e,4);
   }
  }
  V low(0,0,1.94);
  for(int f=0;f<2;f++){
   V A=sail(i,f),B=sail(j,f);
   b.ink(f?0xafb6b7:0x818b91);
   if(f)b.face(MetalTint,A-low,B-low,B,A);
   else b.face(MetalTint,B-low,A-low,A,B);
   if(!band&&f==0&&!(i%2))rod3(b,A-low,B-low,.17,0xe8e5d2,5,Light);
  }
  if(i%8==0){
   P anchor=side(a,.957);
   double peak=49.4-2.3*(1.-FMath::Cos(4.*UE_DOUBLE_PI*i/slices));
   auto cap=pos(anchor,z+peak);
   rod3(b,pos(a1,z+2.),cap,.57,0xd8d9d4,7);
   rod3(b,cap,sail(i,.02),.26,0x8c9494);
   rod3(b,cap,pos(a,z+26.2),.19,0xacb1b3);
   if(!band)for(int t:{-1,1}){
    auto e=pos(side(outside((i+t*2+slices)%slices),.906),z+18.);
    rod3(b,e,sail(i,.83),.53,0xbec0be);
    rod3(b,cap,sail((i+t*3+slices)%slices,.43),.13,0xa7adb2);
   }
  }else if(!band&&i%2==0)rod3(b,pos(a1,z+24.),sail(i,.78),.24,0xc2c7c7,4);
 }
 if(!band){
  for(int j:{32,96}){
   P axis=(outside(j+1)-outside(j-1)).GetSafeNormal(),normal=-outward(axis);
   auto board=rounded(j,71.,99.,4.3);
   double low=z+23.35;
   b.ink(0x263444);b.beam(MetalTint,board,axis,low,21.2,.98,8.92);
   b.ink(0x1c313f);b.beam(Heritage,board-normal*.512,axis,low+.424,20.5,.097,8.06);
   caption(b,SeoulPlaces::WorldCup,board-normal*.62,-axis,low+3.41,17.4,1.94,0xe7f0ee);
   for(int side:{-1,1}){
    P tower=board+axis*(9.*side);
    rod3(b,pos(tower,z+19.),pos(tower,z+33.2),.34,0x545e66);
    rod3(b,pos(tower,z+31.75),sail(j+side*2,.41),.17,0xabb2b1);
   }
   P sign=centre+(outside(j)-centre)*.93+normal*2.1;
   b.ink(0x354857);b.beam(MetalTint,sign,axis,z+19.,43.,1.34,4.91);
   caption(b,SeoulPlaces::WorldCup,sign+normal*.72,axis,z+19.97,32.,2.94,0xf3f0e5);
  }
 }
}

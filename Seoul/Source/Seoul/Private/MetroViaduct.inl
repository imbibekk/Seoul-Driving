#include "MetroRailBarrier.inl"
#include "MetroPlatforms.inl"
void viaduct(RailSpan& span){
 auto& r=tracks[span.line];Builder b(r.at(span.a));
 auto box=[&](double a,double end,double y,double z,double w,double h,uint32 rgb,int mat=Heritage){
  b.ink(rgb);
  V l=r.point(a,y-w*.5,z),m=r.point(end,y-w*.5,z),n=r.point(end,y+w*.5,z),o=r.point(a,y+w*.5,z);
  V dz(0,0,h);
  b.face(mat,l,m,m+dz,l+dz);b.face(mat,n,o,o+dz,n+dz);b.face(mat,l+dz,m+dz,n+dz,o+dz);b.face(mat,m,l,o,n);
  if(a<=r.arc[0]+.01||a>=r.arc.Last()-.01||end>=r.arc.Last()-.01||end-a<3){
   b.face(mat,o,l,l+dz,o+dz);b.face(mat,m,n,n+dz,m+dz);
  }
 };
 auto local=[&](double s,double y,double z,double l,double w,double h,uint32 paint,int mat=Heritage){
  auto v=r.point(s,y,z),a=r.dir(s);
  b.ink(paint);b.beam(mat,P(v.X,v.Y),P(a.X,a.Y).GetSafeNormal(),v.Z,l,w,h);
 };
 for(double a=span.a;a<span.b;a+=6){
  double d=FMath::Min(a+6.,span.b);
  const bool boarding=r.through&&r.platformAt(.5*(a+d),3.);
  if(!boarding&&r.outside(.5*(a+d)))trackEdge(r,span.line,a,d,box,local);
  const bool split=samilActive&&span.line==0&&a>=5982.&&a<6102.;
  if(split){
   for(int side:{-1,1}){
    const double mid=side*2.707;
    box(a,d,mid,-.48,4.806,.47,0xd1d0c6);
    box(a,d,mid,-.71,3.36,.25,0x939594);
    for(double offset:{-1.28,1.28}){
     box(a,d,mid+offset,-1.63,.38,.95,0x646e70);
     box(a,d,mid+offset,-1.74,.77,.139,0x858e8a);
     box(a,d,mid+offset,-.93,.73,.23,0x808987);
    }
    local(a+1.74,mid,-1.46,.163,2.68,.762,0x999f9c);
   }
  }else{
   box(a,d,0,-1.74,8.34,1.31,0x848783);
   box(a,d,0,-.48,10.28,.47,0xb9bab4);
  }
  for(int side:{-1,1}){
   double y=side*ElevatedRail::lateral;
   box(a,d,y,0.,3.55,.09,0x666563);
   for(double dx:{-.75,.75}){
    box(a,d,y+dx,.19,.084,.13,0xb7b9bc,MetalTint);
   }
   if(!boarding){
    box(a,d,side*4.96,-.37,.27,.99,0xb8bab8);
    box(a,d,side*5.103,.32,.04,.16,0x3d5157);
    box(a,d,side*4.91,1.09,.075,.064,0x91a0a3,MetalTint);
    local(a,side*4.92,.58,.09,.08,.57,0x606d76);
   }
   box(a,d,y,5.38,.035,.038,0x50473a);
   box(a,d,y,5.78,.027,.031,0x574b38);
   local(a,y,5.38,.022,.023,.41,0x534939);
  }
 }
 for(double s=span.a;s<span.b;s+=.75){
  for(int side:{-1,1})local(s,side*ElevatedRail::lateral,.088,.235,2.48,.112,0xa3a09a);
 }
 for(double s=span.a+10.;s<span.b;s+=30.){
  if(samilActive&&span.line==0&&s>=5982.&&s<6102.)local(s,0,-.19,.61,1.41,.21,0x81898d);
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
  if(span.line==1&&r.through&&q.Y==-5.47&&q.Z==5.47){
   local(s,0.,-5.29,1.24,17.63,.75,0x9b9991);
   for(double y:{q.Y,q.Z}){
    const V base=r.point(s,y,0.);
    const double bed=terrain(P(base.X,base.Y))-v.Z;
    local(s,y,bed-3.42,1.29,1.16,-5.26-bed+3.42,0xaaa699);
    local(s,y,-5.71,1.57,1.46,.48,0x898780);
    local(s,y,bed-.28,1.64,1.57,.79,0x878781);
    local(s,y,bed+.51,1.43,1.33,.175,0x6a6d65);
    for(double dir:{-1.,1.}){
     local(s+.617*dir,y,-6.79,.092,.35,.835,0xe8bb46);
     local(s+.64*dir,y,-6.42,.062,.36,.185,0x343433);
    }
   }
   continue;
  }
  bool arch=q.Z!=q.Y;
  local(s,arch?(q.Y+q.Z)*.5:q.Y*.5,-2.89,2.27,arch?q.Z-q.Y+2.02:8.96+FMath::Abs(q.Y),1.2,0xb1b1aa);
  for(double y:{q.Y,q.Z}){
   V foot=r.point(s,y,0);double deep=v.Z-riverFloor(P(foot.X,foot.Y),terrain(P(foot.X,foot.Y)))+4.2;
   local(s,y,-deep,1.62,1.59,FMath::Max(1.,deep-2.8),0xaaa9a1);
   local(s,y,-3.36,1.97,2.14,.48,0x919590);
   local(s,y,-deep+3.94,1.72,1.66,.66,0x777d77);
   if(samilActive&&span.line==0&&s>=5986.&&s<=6096.&&!arch){
    const double baseZ=terrain(P(foot.X,foot.Y))-v.Z;
    local(s,y,baseZ-.25,1.739,1.686,2.60,0x252828);
    local(s,y,baseZ+2.32,1.78,1.721,.084,0x555954);
    local(s,y,baseZ-.25,1.895,1.804,.55,0x868888);
    const V axis=V(r.dir(s).X,r.dir(s).Y,0.).GetSafeNormal(),lateral(-axis.Y,axis.X,0.);
    for(double side:{-1.,1.}){
     // Clip each contrasting strip at the top and bottom of the sleeve.
     for(int plane=0;plane<2;plane++){
      V norm=(plane?lateral:axis)*side,crossDir(-norm.Y,norm.X,0.);
      const double half=plane?.868:.842;
      const V centre=foot+norm*(plane?.849:.875)+V(0,0,baseZ);
      auto pt=[&](double x,double h){return centre+crossDir*x+V(0.,0.,FMath::Clamp(h,.32,2.304));};
      b.ink(0xffc225);
      for(double bias=-1.;bias<3.5;bias+=.679){
       TArray<double,TInlineAllocator<6>> cuts={-half,half};
       for(double tt:{.32,2.304})for(double dy:{0.,.30}){
        double x=(tt-bias-dy)/.82;
        if(x>-half&&x<half)cuts.Add(x);
       }
       cuts.Sort();
       for(int k=1;k<cuts.Num();k++){
        const double x=cuts[k-1],xx=cuts[k],h=bias+.82*x,hh=bias+.82*xx;
        V bl=pt(x,h),br=pt(xx,hh),tr=pt(xx,hh+.30),tl=pt(x,h+.30);
        if(hh+.30<.32||h>2.304)continue;
        if((tr-br).SizeSquared()<1.e-10)b.face(Heritage,bl,br,tl,tl,P(0,0),P(1,1),true);
        else b.face(Heritage,bl,br,tr,tl,P(0,0),P(1,1),(tl-bl).SizeSquared()<1.e-10);
       }
      }
     }
     b.ink(0xbbbdb8);
     auto wing=[&](double end,double off,double rise){return foot+axis*end+lateral*(off*side)+V(0,0,rise);};
     for(double end:{-1.035,1.035}){
      V v1=wing(end,.76,-4.58),v2=wing(end,3.89,-2.867),v3=wing(end,.76,-2.867);
      if(end*side<0.)Swap(v1,v2);
      b.face(Heritage,v1,v2,v3,v3,P(0,0),P(1,1),true);
     }
     b.face(Heritage,wing(-side*1.035,.76,-4.58),wing(-side*1.035,3.89,-2.867),wing(side*1.035,3.89,-2.867),wing(side*1.035,.76,-4.58));
     for(double off:{1.49,3.97})local(s,side*off,-1.795,.93,.68,.081,0x494f51);
    }
   }
   if(!arch)break;
  }
 }
 // Legacy playback only. The current channels have repeated concrete piers.
 if(!r.through)for(int i=1;i<r.supports.Num();i++){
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
  const int ordinal=(span.line==0?0:span.line==1?7:10)+int(&stop-r.stations.GetData());
  const int bays=FMath::Max(12,FMath::RoundToInt(stop.half/6.));
  const double bayLength=stop.half/bays;
  for(int side:{-1,1}){
   for(int k=-bays;k<bays;k++){
    double a=centre+k*bayLength,d=a+bayLength;
    if(r.through&&side<0)stationBay(stop,ordinal,a,d,k+bays,box,local);
    box(a,d,side*6.46,-.69,4.74,2.16,0xd4cfbf);
    for(int tile=0;tile<6;++tile){
     const double fx=(tile+.2)*bayLength/6.;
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
     double y=side*(out<0?7.82:r.through&&ordinal!=6?9.991:9.1);double z=out<0?3.05:1.51;
     local(s,y,z,9.1,.24,1.29,0x192f3d);local(s,y,z-.18,9.1,.25,.17,r.color(),Acrylic);
     V origin=r.point(s,y+.133*side*out,z+.09);
     words(b,stop.name,P(origin.X,origin.Y),P(a.X,a.Y)*(-side*out),origin.Z,8.1,1.12,0xfff9ef);
    }
   }
  }
 }
 if(samilActive&&span.line==0&&span.a<=5987.&&span.b>=6096.)seongsuFence(b);
 span.part=b.finish(owner);
}
void railGeometry(P p){
 for(auto& span:spans){
  double d=(p-span.middle).Size();
  if(d<1850.&&!span.part)viaduct(span);
  if(d>1980.&&span.part){span.part->DestroyComponent();span.part=nullptr;}
 }
}

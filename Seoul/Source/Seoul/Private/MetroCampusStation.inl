// Station 209. Keep the exact mapped envelope for the roof and the
// exterior walls. The earlier automatic building filled the platforms.
// The platform elevations, cladding, windows and equipment are estimates.
bool campusStation(Builder& b,Block& site,Bytes& file,int ni){
 if(site.ends.Num()!=1||site.poly.Num()!=16||ni<3||ni%3||
    (site.lo-P(5860.87,1931.31)).GetAbsMax()>.022||
    (site.hi-P(5902.37,2137.71)).GetAbsMax()>.022||
    tracks[0].stations.Num()!=7)return false;
 const auto& r=tracks[0];
 const auto& stop=r.stations.Last();
 const auto centre=r.at(stop.s);
 const double rail=centre.Z,topZ=rail+7.63;
 site.top=topZ+.265;
 const FColor saved=b.color;
 b.ink(0x737e80);
 for(int ix=0;ix<ni;ix+=3){
  const int a=file.i(),d=file.i(),e=file.i();
  if(!site.poly.IsValidIndex(a)||!site.poly.IsValidIndex(d)||!site.poly.IsValidIndex(e))return false;
  b.tri(Heritage,pos(site.poly[a],topZ),pos(site.poly[d],topZ),pos(site.poly[e],topZ));
  b.tri(Concrete,pos(site.poly[e],topZ-.26),pos(site.poly[d],topZ-.26),pos(site.poly[a],topZ-.26));
 }
 auto rib=[&](P p,P u,double at,double along,double depth,double height,uint32 rgb,int mat=Heritage){
  b.ink(rgb);b.beam(mat,p,u,rail+at,along,depth,height);
 };
 const double bottom=-15.;
 for(int i=0;i<16;i++){
  const P p=site.poly[i],d=site.poly[(i+1)%16]-p;
  const double len=d.Size();if(len<.1)return false;
  const P u=d/len,out(u.Y,-u.X),c=p+d*.5;
  // The entire southern opening is clear, including both tracks and
  // the catenary. Seal the opposite end inside the covered way.
  const bool open=i==7||i==8;
  rib(c,u,7.13,len+.021,.32,.77,0x697376);
  rib(c,u,6.71,len+.02,.34,.43,0xbfbeb0);
  if(open){
   rib(c,u,bottom,len,.3,-.21-bottom,0xaaa99d);
   continue;
  }
  rib(c,u,bottom,len+.01,.27,3.12-bottom,0xb8b6ae);
  const int count=FMath::Max(1,FMath::RoundToInt(len/3.34));
  const double width=len/count;
  for(int j=0;j<count;j++){
   const P column=p+u*(width*j),mid=column+u*(width*.5);
   const bool pane=width>1.62&&j%11<8&&len>6.;
   rib(mid,u,3.12,width+.01,.23,3.597,pane?0x37454a:0xbdbeb8);
   rib(column+out*.158,u,1.63,.044,.047,5.21,0x6b716e,MetalTint);
   if(pane){
    for(int side:{1,-1}){
     const P glass=mid+out*(side*.136);
     rib(glass,u,3.26,width-.18,.018,1.45,0x4c666d,AtriumPane);
     rib(glass,u,4.78,width-.18,.018,1.72,0x688389,AtriumPane);
     rib(glass,u,4.72,width-.11,.054,.07,0x979d9a);
     rib(glass,u,3.17,.058,.048,3.48,0x9fa39f);
    }
   }
  }
  for(double h:{.24,1.78,3.06,6.58})
   rib(c+out*.158,u,h,len,.05,.063,0x6e7272,MetalTint);
  if(len>30.){
   rib(c+out*.185,u,6.42,len,.068,.144,0x008a56);
   for(double s=3.;s<len-4.;s+=11.5){
    auto col=p+u*s+out*.22;
    rib(col,u,bottom,.24,.34,2.91-bottom,0x9a9892);
    rib(col,u,2.89,.23,.36,.09,0xefefde,Light);
   }
  }
  if(len>45.){
   auto signAt=c+out*.296;
   rib(signAt,u,1.5,9.21,.216,1.5,0x17323b);
   rib(signAt,u,1.46,9.23,.248,.186,0x008955);
   words(b,stop.name,signAt+out*.126,u,rail+1.78,6.16,.996,0xf7fffe);
  }
 }
 // The wall beyond the stopping position leads into a dark bore.
 auto dir=r.dir(stop.s+79.);
 const P axis=P(dir.X,dir.Y).GetSafeNormal();
 rib(r.groundAt(stop.s+80.),axis,-.12,.2,10.83,7.47,0x11171b);
 for(double offset:{-1.,1.}){
  for(double delta:{-59.,-37.,-10.,23.,48.,64.}){
   const P p=r.groundAt(stop.s+delta)+P(-axis.Y,axis.X)*offset*3.91;
   rib(p,axis,7.631,4.92,1.81,.44,0x858a86);
   rib(p,axis,8.064,5.19,1.98,.1,0xd6d6cf);
   for(int j=-5;j<=5;j++)rib(p+axis*(j*.383),axis,8.165,.18,1.61,.03,0x555f60);
  }
 }
 b.color=saved;
 return true;
}

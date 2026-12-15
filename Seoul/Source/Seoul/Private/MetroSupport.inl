// Dry-land road structures. Water crossings and rail viaducts have their own fitted piers.
int dryLocations=0,shiftedLocations=0,clearSpans=0;
void streetSupport(Builder& b,Tile& tile,const Bytes& grid,P anchor,P side,double width,double capZ){
 ++dryLocations;
 auto fit=UrbanSpan::place(width,capZ-terrain(anchor),[&](double y){
  P column=anchor+side*y,q=column-tile.origin;
  if(!UrbanSpan::clear(grid.b.GetData(),q.X,q.Y))return false;
  if(capZ-terrain(column)<3.65||channelGap(column))return false;
  for(P p:tile.streetPiers)if((p-column).SizeSquared()<3.4*3.4)return false;
  return true;
 });
 if(!fit.count){++clearSpans;return;}
 if(fit.offsets[0]!=0.)++shiftedLocations;
 double l=-.419*width,r=-l;
 for(int k=0;k<fit.count;k++){
  double y=fit.offsets[k];
  P foot=anchor+side*y;
  tile.streetPiers.Add(foot);
  l=FMath::Min(l,y-1.14);r=FMath::Max(r,y+1.14);
  double base=terrain(foot)-.34;
  auto box=[&](uint32 rgb,double z,double w,double d,double height,int mat=Heritage){
   b.ink(rgb);b.beam(mat,foot,side,z,w,d,height);
  };
  box(0xa69f94,base,1.414,1.57,capZ-base-1.);
  box(0x666960,base,1.66,1.85,.832);
  box(0x83847f,base+.824,1.562,1.713,.14);
  box(0x80827d,capZ-1.48,1.636,1.79,.18);
  box(0x96968e,capZ-1.33,1.892,1.93,.367);
  for(double z=base+2.8;z<capZ-1.8;z+=2.24)box(0x757873,z,1.427,1.581,.023);
  if(y!=0.){
   for(double sign:{-1.,1.}){
    b.ink(0x363739);b.beam(Heritage,foot+side*(sign*.573),side,base+.98,.158,1.59,.88);
    b.ink(0xe4af50);
    for(int i=0;i<3;i++)b.beam(Heritage,foot+side*(sign*.573),side,base+1.036+i*.296,.158,1.612,.151);
   }
  }
 }
 P centre=anchor+side*((l+r)*.5);
 b.ink(0x616764);b.beam(Heritage,centre,side,capZ-1.093,r-l,1.875,.211);
 b.ink(0xadb0a8);b.beam(Heritage,centre,side,capZ-.92,r-l+.103,2.015,.713);
 b.ink(0x363a3b);
 for(double sign:{-1.,1.})b.beam(MetalTint,anchor+side*width*.327*sign,side,capZ-.268,.86,1.3,.248);
 b.color=FColor::White;
}

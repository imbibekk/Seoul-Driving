// A projecting, glazed veranda stops one floor above the pavement. Keep the mapped ground plan.
int verandas=0,compressors=0;
void gallery(Builder& b,const Block& block,P a,P d,P eye){
 const double w=(d-a).Size(),h=block.top-block.datum;
 if(olderHomes||previousFront||block.usage!=3||w<15.8||h<21.1||block.skin.endWall(w,h,(block.hi-block.lo).Size())||verandas>=410)return;
 auto l=Front::fit(block.skin,w,h,block.reported,false);
 if(l.levels<6||l.bay<1.94)return;
 P u=(d-a)/w,v(u.Y,-u.X);double z=block.top;
 int pitch=block.variant%3==1?4:3;
 int n=FMath::Max(1,l.count/pitch);
 int count=FMath::Min(2,l.count-2);
 if(count<1)return;
 int inset=(l.count-((n-1)*pitch+count))/2;
 double low=block.datum+l.storey,depth=.72+.14*(block.variant%4);
 uint32 pale=block.variant%2?0xd7d6cc:0xc4c6c2;
 for(int k=0;k<n;k++){
  int start=inset+k*pitch;
  if(start<0||start+count>l.count)continue;
  double width=count*l.bay-.19;
  P mid=a+u*((start+count*.5)*l.bay);
  if((mid-eye).SizeSquared()>137.*137.)continue;
  P centre=mid+v*depth,left=centre-u*(.5*width),right=centre+u*(.5*width);
  auto& verts=b.parts[SeoulFront].ProcVertexBuffer;
  int before=verts.Num();
  panel(b,block,left,right,low,low,z,count,l.storey,false,false);
  if(verts.Num()!=before+4)continue;
  for(int j=before;j<before+4;j++)verts[j].UV3.Y+=128.;
  verandas++;
  auto beam=[&](uint32 colour,double x,double y,double level,double span,double reach,double high,int m=Heritage){
   b.ink(colour);b.beam(m,mid+u*x+v*y,u,level,span,reach,high);
  };
  for(double sign:{-1.,1.}){
   beam(pale,sign*(width*.5+.036),depth*.5,low,.173,depth+.195,z-low+.24);
   beam(0x707a80,sign*(width*.5-.09),depth+.072,low,.047,.052,z-low,MetalTint);
  }
  beam(0x9da6a4,0,depth*.5,z,width+.4,depth+.48,.34);
  beam(0x505c61,0,depth*.5,z+.34,width+.45,depth+.49,.07);
  beam(0x8a908d,0,depth*.5,low-.16,width+.32,depth+.21,.16);
  beam(pale,0,depth+.055,low,.107,.16,z-low);
  for(int row=1;row<l.levels;row++){
   double sill=block.datum+row*l.storey;
   beam(pale,0,depth+.034,sill-.085,width+.18,.21,.204);
   uint32 loc=(block.skin.seed*35291u+row*59471u+k*4363u);
   loc=(loc^(loc>>8))*0x7feb352du;
   if(loc%7>2||compressors>=1350)continue;
   double ds=(loc&32u)?1.:-1.;
   double x=ds*(width*.5-.69);
   beam(0x5d6463,x,depth+.18,sill+.065,1.06,.58,.088,MetalTint);
   beam(loc&64u?0xc1c6c6:0xd3d2c5,x,depth+.245,sill+.155,.91,.406,.604);
   beam(0x464f52,x-.101,depth+.46,sill+.212,.604,.032,.488);
   for(int j=0;j<5;j++)beam(0x959e9e,x-.101,depth+.485,sill+.25+j*.093,.617,.027,.025,MetalTint);
   beam(0x587794,x+.297,depth+.457,sill+.60,.142,.04,.083);
   compressors++;
  }
 }
 b.color=FColor::White;
}

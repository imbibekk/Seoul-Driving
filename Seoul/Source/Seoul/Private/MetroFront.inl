// Keep the grid anchored at the roof. Downhill edges simply extend the last wall into the grade.
bool previousFront=false;
int newFacades=0,detailsDrawn=0;
void panel(Builder& b,const Block& block,P a,P d,double az,double dz,double top,int bays,double pitch,bool lobby,bool blank){
 if(top<=FMath::Min(az,dz)||pitch<.1)return;
 const auto& profile=block.skin;
 auto& vertices=b.parts[SeoulFront].ProcVertexBuffer;
 int begin=vertices.Num();
 P direction=(d-a).GetSafeNormal();
 b.ink((uint32(profile.r)<<16)|(uint32(profile.g)<<8)|profile.b);
 // Split footprints can have many single-bay edges. Key the first room of each edge by location.
 uint32 edge=uint32(FMath::RoundToInt(a.X*10.))*73856093u^uint32(FMath::RoundToInt(a.Y*10.))*19349663u;
 double edgeScale=1.+double((edge^(edge>>13))&255u)/128.;
 b.face(SeoulFront,pos(a,az),pos(d,dz),pos(d,top),pos(a,top));
 b.color=FColor::White;
 if(vertices.Num()-begin!=4)return;
 for(int corner=0;corner<4;corner++){
  auto& vert=vertices[begin+corner];
  vert.Color.A=profile.glassByte(); // 40..90 percent for the same bays as Front::fit.
  vert.UV0=P((corner==1||corner==2)?bays:0,corner<2?(top-(corner?dz:az))/pitch:0.);
  vert.UV1=direction*edgeScale;
  vert.UV2=P((d-a).Size()/bays,pitch);
  vert.UV3=P(1+profile.seed%1009,profile.pattern(lobby,blank));
 }
 newFacades++;
}
void shell(Builder& b,const Block& block,P a,P d,double az,double dz){
 double length=(d-a).Size(),height=block.top-block.datum;
 auto& skin=block.skin;
 bool trade=block.usage==1||block.usage==2;
 auto l=Front::fit(skin,length,height,block.reported,trade);
 bool blank=skin.endWall(length,height,(block.hi-block.lo).Size());
 if(l.lobby){
  double split=block.datum+l.origin;
  panel(b,block,a,d,az,dz,split,FMath::Max(1,FMath::RoundToInt(length/4.9)),l.origin,true,false);
  az=dz=split;
 }
 panel(b,block,a,d,az,dz,block.top,l.count,l.storey,trade&&!l.lobby&&height<5.6,blank);
}
// Only near the player. Narrow projecting pieces are built from visible faces.
// Wall contacts, the backs of rails and the underside of sills stay closed.
void mouldings(Builder& b,const Block& block,P a,P d,P eye){
 if(previousFront||detailsDrawn>49000)return;
 double w=(d-a).Size();if(w<2.)return;
 P u=(d-a)/w,v(u.Y,-u.X);
 double z=block.datum,h=block.top-z;
 const auto& skin=block.skin;
 if(h<3.||skin.endWall(w,h,(block.hi-block.lo).Size()))return;
 double normal=(eye-a)|v,along=(eye-a)|u;
 if(normal< -40.||normal>113.||along< -98.||along>w+98.)return;
 bool trade=block.usage==1||block.usage==2;
 auto l=Front::fit(skin,w,h,block.reported,trade);
 const bool office=skin.family<=2;
 const bool curtain=skin.family==0;
 const bool apt=skin.apartments;
 uint32 accent=curtain?(skin.seed%2?0x65727a:0x36434b):skin.brick?(skin.seed%3?0xbbb6ac:0x5c5a5b):skin.family==2?0xd4cab6:0xbdbcb7;
 uint32 metal=skin.seed%3==0?0x373f44:skin.seed%3==1?0x636c6f:0x9e9e94;
 const auto fabric=Front::finish(block.yearStamp,block.structure);
 if(fabric.wood||fabric.brick)accent=fabric.edge;
 if(fabric.steel||fabric.newer)metal=fabric.steel?0x4d585f:0x90999d;
 auto strip=[&](uint32 paint,double x,double nearY,double bottom,double width,double depth,double high,bool full=false){
  if(width<.012||high<.008)return;
  P s=a+u*(x-width*.5)+v*nearY,t=s+u*width,f=s+v*depth,g=t+v*depth;
  b.ink(paint);double top=bottom+high;
  int mat=paint==metal?MetalTint:Heritage;
  b.face(mat,pos(f,bottom),pos(g,bottom),pos(g,top),pos(f,top));
  b.face(mat,pos(f,top),pos(g,top),pos(t,top),pos(s,top));
  b.face(mat,pos(s,bottom),pos(t,bottom),pos(g,bottom),pos(f,bottom));
  if(full){
   b.face(mat,pos(t,bottom),pos(s,bottom),pos(s,top),pos(t,top));
   b.face(mat,pos(g,bottom),pos(t,bottom),pos(t,top),pos(g,top));
   b.face(mat,pos(s,bottom),pos(f,bottom),pos(f,top),pos(s,top));
  }
  detailsDrawn+=full?6:3;
 };
 if(l.lobby){
  strip(accent,w*.5,-.035,z+l.origin-.093,w+.025,.272,.174);
  for(int j=1,n=FMath::Max(1,FMath::RoundToInt(w/4.9));j<n;j++)strip(metal,w*j/n,-.012,z+.09,.098,.134,l.origin-.14,true);
 }
 if(!trade&&w>3.4&&normal>=-5.&&normal<79.){
  // Follow the actual paved grade. Do not run the moisture skirt as a
  // horizontal floating beam across a sloped frontage.
  int skirtParts=FMath::Clamp(FMath::CeilToInt(w/2.),2,64);
  for(int k=0;k<skirtParts&&detailsDrawn<49000;k++){
   P root=a+u*(w*k/skirtParts)+v*.072,end=a+u*(w*(k+1)/skirtParts)+v*.072;
   double h0=publicLevel(root),h1=publicLevel(end);
   if(FMath::Max(h0,h1)+.42>block.top)continue;
   double high=fabric.brick?.415:fabric.wood?.317:fabric.early?.366:.292;
   b.ink(fabric.plinth);
   b.face(Heritage,pos(root,h0-.125),pos(end,h1-.125),pos(end,h1+high),pos(root,h0+high));
   b.ink(fabric.edge);
   b.face(Heritage,pos(root,h0+high),pos(end,h1+high),pos(end-v*.10,h1+high+.022),pos(root-v*.10,h0+high+.022));
   detailsDrawn+=2;
  }
 }
 if(fabric.brick&&w>2.85&&h>3.6&&normal>-3.&&normal<74.){
  strip(fabric.edge,w*.5,-.012,block.top-.29,w+.04,.192,.136);
  strip(metal,w*.5,-.016,block.top-.131,w+.04,.209,.047);
 }
 if(h<5.6&&trade)return;
 double low=z+l.origin;
 if(office&&w>3.5){
  double thick=curtain?.061:skin.family==2?.365:.175;
  for(int j=0;j<=l.count;j++){
   double x=FMath::Clamp(j*l.bay,thick*.5,w-thick*.5);
   if(FMath::Abs(x-along)>88.)continue;
   strip(curtain?metal:accent,x,-.03,low+.02,thick,curtain?.14:skin.family==2?.46:.23,h-l.origin-.08,true);
  }
 }
 for(int row=0;row<l.levels&&row<18;row++){
  double base=low+row*l.storey;
  if(base-z>48||detailsDrawn>49000)break;
  if(row&&((office&&(!curtain||row%3==0))||apt||(!skin.brick&&skin.seed%3==1))){
   strip(curtain?metal:accent,w*.5,-.046,base-.065,w+.02,curtain?.127:apt?.244:.177,apt?.175:.124);
  }
  if(curtain||l.bay<1.8||l.storey<2.1)continue;
  for(int j=0;j<l.count;j++){
   double x=(j+.5)*l.bay;
   double dist=FMath::Square(x-along)+normal*normal+FMath::Square(base-z);
   if(dist>83.*83.||detailsDrawn>49000)continue;
   if(!trade&&row==0&&FMath::Abs(x-w*.5)<1.79)continue;
   double width=l.pane;
   strip(accent,x,-.021,base+l.sill-.094,width+.145,.197,.102,true);
   if(dist<48.*48.&&row<6&&(fabric.brick||fabric.wood||fabric.steel||fabric.early||fabric.newer)){
    // Reveal the lintel and window jambs within the existing pane module.
    double reveal=fabric.wood?.088:fabric.steel?.044:fabric.brick?.104:.055;
    uint32 edge=fabric.wood?0x664c39:fabric.brick?0x9e8b7b:metal;
    double above=base+l.storey-l.sill;
    if(above+.13<block.top){
     if(fabric.brick||fabric.early)strip(accent,x,-.004,above+.029,width+.263,.132,.14,true);
     for(int side:{-1,1})strip(edge,x+side*(width*.5+.006),-.023,base+l.sill,reveal,.082,l.storey-2*l.sill);
     if((fabric.early||fabric.wood)&&width>1.44)strip(edge,x,-.021,base+l.sill,.044,.085,l.storey-2*l.sill);
    }
   }
   if(dist>76.*76.)continue;
   strip(metal,x,-.01,base+l.storey-l.sill-.018,width+.1,.086,.047);
   if(!office&&row>0&&(apt||skin.family==5||skin.brick)&&width>1.2&&dist<71.*71.&&row<8){
    // Exterior Juliet guard: powder-coated head rail, bottom rail and vertical pickets.
    double bottom=base+l.sill+.035;
    double height=FMath::Min(1.06,1.29-l.sill);
    double y=apt?.304:.217;
    strip(metal,x,-.015,base+l.sill-.09,width+.23,y+.13,.097,true);
    strip(metal,x,y,bottom,width+.05,.053,.036,true);
    strip(metal,x,y-.017,bottom+height,width+.072,.079,.055,true);
    int pins=FMath::Clamp(FMath::CeilToInt(width/.162),7,19);
    for(int k=0;k<=pins;k++){
     double dx=x-width*.5+width*k/pins;
     if(k==0||k==pins)strip(metal,dx,-.019,bottom,.046,y+.078,height+.016,true);
     else{
      P at=a+u*dx+v*(y+.031);
      b.ink(metal);
      b.face(MetalTint,pos(at-u*.013,bottom),pos(at+u*.013,bottom),pos(at+u*.013,bottom+height),pos(at-u*.013,bottom+height));
      detailsDrawn++;
     }
    }
   }
  }
 }
 b.color=FColor::White;
}

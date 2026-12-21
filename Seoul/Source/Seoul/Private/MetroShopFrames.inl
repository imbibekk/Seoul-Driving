// Keep projecting signs and awnings within the space outside the lot.
// Parked-vehicle boxes are excluded here since this is permanent geometry.
bool canProject(const Tile& home,const Sign& s,double offset,double width,double depth,double z0,double z1)const{
 P u=s.axis,v(u.Y,-u.X);
 for(int j=0,n=FMath::Max(1,FMath::CeilToInt(width/.8));j<=n;j++){
  P q=s.p+u*(offset+width*(double(j)/n-.5))+v*depth;
  if(z0-publicLevel(q)<2.06)return false;
  for(const auto& pair:tiles){
   const auto& tile=pair.Value;
   if((q-tile.origin-P(500.,500.)).GetAbsMax()>529.)continue;
   if(const auto* boxes=tile.boundsIndex.Find(tile.bin(q)))for(int id:*boxes){
    if(&tile==&home&&id==s.parcel)continue;
    const auto& block=tile.blocks[id];
    if(block.top+.12>z0&&block.datum-1.<z1&&block.hit(q,.26))return false;
   }
   if(const auto* lanes=tile.vehicleBins.Find(tile.bin(q)))for(int id:*lanes){
    auto& line=tile.roads[id];if(line.foot)continue;
    P edge=line.b-line.a;double t=project(q,line.a,edge);
    double road=FMath::Lerp(line.za,line.zb,t);
    if((q-line.a-edge*t).SizeSquared()<FMath::Square(line.w+.3)&&z0<road+4.27&&z1>road-.21)return false;
   }
  }
 }
 return true;
}
void boxLetters(Builder& b,const Sign& s,P u,P normal,double head,double height,uint32 fg,const Front::Finish& finish){
 auto p=s.p;const double w=s.width;
 auto bar=[&](uint32 ink,double x,double reach,double z,double wide,double depth,double rise,int mat=MetalTint){
  b.ink(ink);b.beam(mat,p+u*x+normal*reach,u,z,wide,depth,rise);
 };
 // Returns, edge gasket, a lip shading the face and an unprinted border.
 uint32 rim=finish.early?0x55534f:finish.wood?0x756253:0x44494c;
 bar(rim,0,.151,head-.036,w+.026,.27,.043);
 for(int side:{-1,1}){
  double x=side*(w*.5-.012);
  bar(rim,x,.131,head,.037,.248,height);
  if(w>1.57)for(double thick:{.066,height-.079})
    bar(0xc9c5b9,x-side*.045,.251,head+thick,.019,.012,.019);
 }
 if(s.level==1&&w>3.4&&height>.54){
  bar(finish.edge,0,.17,head+height-.018,w+.052,.337,.045);
  if(s.type==0||s.type==1||s.type==4||s.type==6)
   bar(fg,0,.288,head+height-.044,w*.89,.031,.014,Light);
 }
}
void awningEdges(Builder& b,P p,P u,P v,double width,double head,uint32 tone){
 const double reach=1.037;
 for(int side:{-1,1}){
  P edge=p+u*(side*(width*.5-.032));
  V a=pos(edge+v*.185,head-.411),d=pos(edge+v*reach,head-.411),c=pos(edge+v*reach,head-.268),e=pos(edge+v*.185,head);
  b.ink(tone);
  if(side==1)b.face(Heritage,a,d,c,e);else b.face(Heritage,d,a,e,c);
  rod3(b,a,d,.024,0x474744,4);
  rod3(b,a-V(0.,0.,.195),c,.027,0x545559,4);
 }
 b.ink(0x746953);
 V x=pos(p-u*.5*width+v*.18,head-.033),y=pos(p+u*.5*width+v*.18,head-.033);
 V offset=pos(v*.86,-.28);
 b.face(Heritage,x,y,y+offset,x+offset);
}

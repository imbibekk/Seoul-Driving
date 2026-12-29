// Close-up details only. Use measured materials, age and the actual
// glazing grid to pick eligible walls. Fittings are illustrative.
int meterBoxes=0,intakes=0;
void wallMeter(Builder& b,const Block& block,P mid,P u,P v,double w,double z,double h,int edge){
 if(meterBoxes>=28||block.coffee||block.mappedDoor||block.painted(edge))return;
 const auto grid=Front::fit(block.skin,w,block.top-block.datum,block.reported,false);
 const auto pier=Front::servicePier(block.skin,grid,h,block.yearStamp,block.structure,false);
 if(pier.width<=0.)return;
 const P base=mid+u*pier.x;
 if(!approachClear(base+v*.43,u,.22,false))return;
 const double grade=publicLevel(base);
 if(FMath::Abs(grade-z)>.56||grade+2.8>block.top)return;
 const auto finish=Front::finish(block.yearStamp,block.structure);
 const double width=pier.width;
 const uint32 caseColor=finish.early?0x989386:finish.brick?0xaea99c:0xadb6b2;
 auto plate=[&](uint32 c,double x,double y,double bottom,double breadth,double depth,double tall,int mat=MetalTint){
  b.ink(c);b.beam(mat,base+u*x+v*y,u,grade+bottom,breadth,depth,tall);
 };
 // A hood over a recessed, glazed gauge and the lower access panel.
 plate(0x393939,0,.046,1.07,width+.037,.092,.59,Heritage);
 plate(caseColor,0,.095,1.10,width,.122,.54);
 plate(0x55585a,0,.157,1.345,width*.76,.008,.225,Heritage);
 plate(0x213639,0,.163,1.373,width*.63,.009,.17);
 plate(0xe4e1ce,0,.169,1.466,width*.4,.009,.031,Heritage);
 plate(0x353f44,0,.162,1.302,width*.89,.015,.012);
 plate(0xadb1b1,width*.35,.179,1.16,.024,.046,.088);
 plate(caseColor,0,.105,1.65,width+.052,.207,.039);
 // Conduit between the enclosure, ground and wall entry. Cover
 // fixings are flush and no part projects into the clear path.
 for(int k:{-1,1}){
  const double x=k*.079;
  plate(finish.edge,x,.058,-.08,.034,.043,1.16);
  for(double bottom:{.29,.95})plate(0x565351,x,.048,bottom,.071,.101,.033);
 }
 plate(caseColor,0.,.073,1.68,.042,.05,.868);
 plate(0x525451,0.,.052,2.495,.086,.107,.069);
 b.color=FColor::White;++meterBoxes;
}
void condenser(Builder& b,P mid,P u,P v,double x,double z){
 ++intakes;
 auto point=[&](double along,double normal,double up){return pos(mid+u*(x+along)+v*normal,z+up);};
 // A shallow circular intake beneath the original steel grille.
 V axis=point(-.086,.455,.31);
 auto rim=[&](int n,double radius,double depth){
  const double angle=n*UE_TWO_PI/16.;
  return axis+V(u.X*FMath::Cos(angle)*radius+v.X*depth,u.Y*FMath::Cos(angle)*radius+v.Y*depth,FMath::Sin(angle)*radius);
 };
 for(int k=0;k<16;k++){
  b.ink(0x202b30);
  b.face(Heritage,axis,rim(k,.224,0),rim(k+1,.224,0),axis,P(0,0),P(1,1),true);
  b.ink(0xbdbeb5);
  b.face(MetalTint,rim(k,.22,.005),rim(k,.242,.005),rim(k+1,.242,.005),rim(k+1,.22,.005));
  if(k%4==0){
   b.ink(0x5d6160);
   b.face(MetalTint,rim(k,.042,.002),rim(k+1,.2,.002),rim(k+3,.205,.002),rim(k+1,.067,.002));
  }
 }
 b.ink(0x616363);
 b.beam(MetalTint,mid+u*(x-.086)+v*.459,u,z+.255,.107,.018,.11);
 for(double side:{-.35,.35}){
  b.ink(0x696e71);
  railBeam(b,MetalTint,point(side,.036,-.466),point(side,.43,-.074),.045,.042);
  railBeam(b,MetalTint,point(side,.036,-.493),point(side,.036,0.),.053,.051);
 }
 b.ink(0xc4baa6);
 railBeam(b,Heritage,point(.471,.205,.142),point(.531,.205,.142),.043,.043);
 railBeam(b,Heritage,point(.531,.205,.142),point(.531,.205,.842),.043,.043);
 railBeam(b,Heritage,point(.531,.205,.842),point(.531,0.,.842),.043,.043);
 b.color=FColor::White;
}

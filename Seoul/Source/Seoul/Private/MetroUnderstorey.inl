// Fine ground cover for the near camera. Seed it from the same accepted
// vegetation cells as the fern layer. These are seasonal illustrations,
// not survey points for individual blades of grass or fallen leaves.
static constexpr int groundLimit=116;
int groundTufts=0,groundLeaves=0,groundStage=-1;
double worstRoot=0.;
int growthStage()const{
 return blanket>.34?3:bareTrees>.52?2:turning>.25?1:0;
}
void understorey(Builder& b,P eye){
 struct Candidate {double dist;P p;uint32 seed;};
 TArray<Candidate,TInlineAllocator<128>> found;
 groundTufts=groundLeaves=0;worstRoot=0.;groundStage=growthStage();
 for(const auto& item:tiles){
  const Tile& t=item.Value;
  if((t.origin+P(500.,500.)-eye).GetAbsMax()>575.)continue;
  for(auto sample:t.greenCells){
   const P centre(t.origin.X+double(sample%1000)+.5,t.origin.Y+double(sample/1000)+.5);
   if((centre-eye).SizeSquared()>72.*72.)continue;
   uint32 seed=uint32(FMath::FloorToInt(centre.X))*0x85ebca6bU^uint32(FMath::FloorToInt(centre.Y))*0x9e3779b9U;
   seed=(seed^(seed>>16))*0x7feb352dU;seed^=seed>>15;
   // Preserve the central fern. Find a smaller group in its lee.
   const double a=(seed%360)*UE_DOUBLE_PI/180.;
   P q=centre+P(cos(a),sin(a))*(.69+.006*((seed>>13)&127));
   if(cell(q)!=item.Key||t.type(q)!=1)continue;
   bool green=true;
   for(auto delta:{P(.36,.36),P(-.36,.36),P(-.36,-.36),P(.36,-.36)}){
    if(cell(q+delta)!=item.Key||t.type(q+delta)!=1){green=false;break;}
   }
   if(green)found.Add({(q-eye).SizeSquared(),q,seed});
  }
 }
 found.Sort([](const Candidate& a,const Candidate& v){return a.dist<v.dist;});
 const uint32 young[]={0x465f27,0x71843f,0x5c7337,0x819744,0x475f37};
 const uint32 dry[]={0xb19555,0x89783e,0x776236,0x705f37,0xab8042};
 const uint32 straw[]={0x84714f,0xa79772,0x836541,0x594a38,0xb59c71};
 const uint32 snow[]={0x898476,0xb4b7b5,0xcacdcc,0x8f8a7d,0x8d795a};
 auto colours=groundStage==3?snow:groundStage==2?straw:groundStage==1?dry:young;
 for(const auto& group:found){
  if(groundTufts>=groundLimit)break;
  const P p=group.p;
  if(!approachClear(p,P::ZeroVector,.43,false))continue;
  auto* t=tiles.Find(cell(p));
  if(!t||insidePaving(*t,p,.48)||districtClear(p)||courtClearing(p))continue;
  const double z=publicLevel(p);
  if(levels.clipsBore({p.X,p.Y},z,.56,.72))continue;
  uint32 seed=group.seed;
  auto random=[&](){seed=seed*1664525u+1013904223u;return double(seed>>8)/16777216.;};
  const double scale=(.69+.48*random())*(groundStage==3?.37:groundStage==2?.52:1.);
  const int blades=group.dist<36.*36.?16:9;
  for(int k=0;k<blades;k++){
   const double angle=2.39996323*k+.37*random();
   const P u(cos(angle),sin(angle)),v(-u.Y,u.X);
   const double high=(.117+.237*random())*scale,len=(.055+.117*random())*scale;
   const double width=.009+.018*random();
   const P root=p+u*(.115*random());
   // Conform the base of each blade to the game's actual triangulation
   // even on paths flanked by a steep bank.
   const double base=publicLevel(root);
   worstRoot=FMath::Max(worstRoot,FMath::Abs(base-z));
   const V l=pos(root-v*width,base-.023),r=pos(root+v*width,base-.023);
   const P centre=root+u*(len*.36);
   const V a=pos(centre-v*(width*.65),base+high*.63);
   const V c=pos(centre+v*(width*.65),base+high*.63);
   const V tip=pos(root+u*len,base+high);
   b.ink(groundStage==0?0x384f21:groundStage==3?0x777264:0x685535);
   b.face(Heritage,l,r,c,a);b.face(Heritage,r,l,a,c);
   b.ink(colours[(seed>>14)%5]);
   b.face(Heritage,a,c,tip,tip,P(0,0),P(1,1),true);
   b.face(Heritage,c,a,tip,tip,P(0,0),P(1,1),true);
  }
  ++groundTufts;
  if(groundStage!=1||group.dist>38.*38.)continue;
  for(int k=0;k<5;k++){
   const double theta=UE_TWO_PI*random();
   const P u(cos(theta),sin(theta)),v(-u.Y,u.X);
   const P start=p+u*(.063+.147*random());
   auto vertex=[&](P point,double lift){return pos(point,publicLevel(point)+lift);};
   const V l=vertex(start,.018),r=vertex(start+u*.126,.018);
   const V vein=vertex(start+u*.064,.031);
   for(double side:{-1.,1.}){
    const V tooth=vertex(start+u*.048+v*(side*.045),.022);
    b.ink(dry[(k+(side>0))%5]);b.tri(Heritage,l,tooth,vein);b.tri(Heritage,vein,tooth,r);
   }
   ++groundLeaves;
  }
 }
 b.color=FColor::White;
}

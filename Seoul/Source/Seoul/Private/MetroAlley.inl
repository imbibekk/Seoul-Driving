// Side-street dressing streamed with the tiles. Distances and heights in metres.
bool plainAlleys=false;
 #include "MetroUtilityCheck.inl"
int localPoles=0,localSpans=0,localDrops=0,localLamps=0;
bool readAlleys(Tile& tile,FIntPoint key){
 if(plainAlleys)return true;
 Bytes f;
 if(!f.load(FString::Printf(TEXT("Alleys/%d_%d.bin"),key.X,key.Y))||f.i()!=0x414c5931)return false;
 int count=f.i();if(count<0||count>3000)return false;
 auto head=[&](AlleyHead& h){
  h.at=f.point();h.n=f.point();h.h=f.f();
  return h.h>=10.&&h.h<12.5&&FMath::Abs(h.n.SizeSquared()-1.)<.001;
 };
 for(int i=0;i<count;++i){
  AlleyPole a{};
  if(!head(a)||cell(a.at)!=key)return false;
  a.seed=f.i();a.runs=f.i();a.taps=f.i();
  if(a.runs<0||a.runs>2||a.taps<0||a.taps>3||a.seed<0||a.seed>9972)return false;
  for(int j=0;j<a.runs;j++)if(!head(a.ends[j])||(a.ends[j].at-a.at).Size()>42.1)return false;
  for(int j=0;j<a.taps;j++){
   P xy=f.point();double h=f.f();
   if(h<4.8||h>7.|| (xy-a.at).Size()>21.)return false;
   a.wall[j]=pos(xy,terrain(xy)+h);
  }
  const int skip=utilityLookup(a.at);
  if((skip>=0&&a.seed==SeoulUtility::excluded[skip].seed)||cornerSeed(a.at)==a.seed)continue;
  int kept=0;
  for(int j=0;j<a.runs;j++)if(utilityLookup(a.ends[j].at)<0&&cornerSeed(a.ends[j].at)<0)a.ends[kept++]=a.ends[j];
  a.runs=kept;
  if(a.seed%3)tile.alleyLight.Add(pos(a.at-a.n*1.34,terrain(a.at)+5.54));
  tile.alleyIndex.FindOrAdd(tile.bin(a.at)).Add(tile.alley.Num());
  tile.alley.Add(MoveTemp(a));
 }
 return f.n==f.b.Num();
}
// Crossed strips make a narrow line readable both at street level and from a roof.
static void strand(Builder& b,V from,V to,double sag,double thick,int steps){
 V chord=to-from;
 V wing=V(chord.Y,-chord.X,0).GetSafeNormal()*thick;
 V height=V(0,0,thick),a=from;
 b.ink(0x232429);
 for(int i=1;i<=steps;i++){
  double t=double(i)/steps;
  V d=from+chord*t-V(0,0,4.*t*(1.-t)*sag);
  b.face(Heritage,a-height,d-height,d+height,a+height);
  b.face(Heritage,a+height,d+height,d-height,a-height);
  b.face(Heritage,a-wing,d-wing,d+wing,a+wing);
  b.face(Heritage,a+wing,d+wing,d-wing,a-wing);
  a=d;
 }
}
void alleyDetail(Builder& b,const AlleyPole& a,P eye){
 double dist=(a.at-eye).Size();
 if(dist>233.)return;
 ++localPoles;
 P p=a.at,v=a.n,u(-v.Y,v.X);
 double z=terrain(p),h=a.h;
 bool nearEye=dist<82.;
 auto unit=[&](uint32 rgb,P c,double baseZ,double w,double d,double ht,int mat=Heritage){
  b.ink(rgb);b.beam(mat,c,v,z+baseZ,w,d,ht);
 };
 auto roundPart=[&](uint32 rgb,P c,double baseZ,double rb,double rt,double ht,int slices=8){
  b.ink(rgb);
  for(int i=0;i<slices;i++){
   auto radial=[&](int k,double offset){double w=2.*PI*k/slices+offset;return P(cos(w),sin(w));};
   P l=radial(i,0),r=radial(i+1,0);
   V lowL=pos(c+l*rb,z+baseZ),lowR=pos(c+r*rb,z+baseZ);
   V topL=pos(c+radial(i,0)*rt,z+baseZ+ht),topR=pos(c+radial(i+1,0)*rt,z+baseZ+ht);
   b.ink((i%3||rgb!=0xaea99c)?rgb:0xa39f94);
   b.face(Heritage,lowL,lowR,topR,topL);
   if(nearEye)b.tri(Heritage,topL,topR,pos(c,z+baseZ+ht));
  }
 };
 roundPart(0xaea99c,p,-.43,.189,.103,h+.53,nearEye?12:6);
 roundPart(0x6f706c,p,-.23,.241,.223,.56);
 roundPart(0x292728,p,.34,.184,.182,1.13);
 // Twisted warning bands are short connected strips, so the diamonds do not cut into the post.
 if(nearEye){
  for(int k=0;k<24;k++){
   for(int j=0;j<8;j++){
    auto wrap=[&](int slice,int turn){
     double angle=PI*slice/4.+turn*PI/18.;
     return pos(p+P(cos(angle),sin(angle))*.211,z+.355+.046*turn);
    };
    b.ink(j%2?0xf9b526:0x232227);
    b.face(Heritage,wrap(j,k),wrap(j+1,k),wrap(j+1,k+1),wrap(j,k+1));
   }
  }
 }else roundPart(0xcc9632,p,.38,.201,.2,1.04,6);
 if(nearEye&&a.seed%5<2){
  P basket=p+v*.489;
  double groundLevel=terrain(basket)-z+.016;
  if(a.seed%5==0){
   // A small pavement garden. Leaves fold along the spine.
   uint32 pot=a.seed%2?0xab5337:0x52574f;
   roundPart(pot,basket,groundLevel-.08,.174,.236,.528,12);
   roundPart(pot,basket,groundLevel+.389,.248,.252,.083,12);
   roundPart(0x34261b,basket,groundLevel+.473,.224,.224,.009,12);
   double rootZ=z+groundLevel+.49;
   for(int j=0;j<52;j++){
    double angle=j*2.39996+a.seed;
    P ray(cos(angle),sin(angle)),off(-ray.Y,ray.X);
    P leaf=basket+ray*(.044+.011*(j%18));
    double up=.18+(j*17%37)*.012;
    V stem=pos(basket+ray*.047,rootZ),rib=pos(leaf,rootZ+up*.76);
    V tip=pos(leaf+ray*(.112+.017*(j%6)),rootZ+up*.86);
    V left=rib+V(off*.046,.058),right=rib-V(off*.046,-.058);
    b.ink(j%3==1?0x436528:j%3?0x698138:0x345637);
    b.tri(Heritage,stem,left,rib);b.tri(Heritage,stem,rib,right);
    b.tri(Heritage,rib,left,tip);b.tri(Heritage,rib,tip,right);
    if(a.seed%7<3&&j%6==1){
     b.ink(a.seed%2?0xdc857c:0xfbd998);
     for(int k=0;k<5;k++){
      V radial(.041*cos(k*PI*.4),.041*sin(k*PI*.4),.02);
      V across(-radial.Y*.62,radial.X*.62,0.);
      b.tri(Heritage,tip,tip+radial+across,tip+radial-across);
     }
    }
   }
  }else{
   // Stacked cartons, a tape seam and a shipping label.
   for(int j=0;j<1+a.seed%3;j++){
    double w=.435-.049*j,d=.52-.064*j,bottom=groundLevel+j*.239;
    P at=basket+u*(j%2?.04:-.031);
    unit(j%2?0xa1784e:0xb59061,at,bottom,w,d,.237);
    unit(0xc5a879,at,bottom-.001,.064,d+.006,.241);
    unit(0xded7cb,at+v*.09,bottom+.238,.088,.14,.005);
    for(int k=0;k<4;k++)unit(0x454242,at+v*.09+u*(k*.012-.04),bottom+.244,.061,.006,.002);
   }
  }
 }
 unit(0x646d72,p,h-.39,2.05,.135,.111,MetalTint);
 unit(0x646d72,p,h-3.35,1.25,.135,.145,MetalTint);
 for(double y:{-.84,0.,.84}){
  P c=p+v*y;
  roundPart(0x99a69d,c,h-.3,.059,.055,.277,5);
  if(nearEye)for(int k=0;k<3;k++)roundPart(0xc8d6c9,c,h-.255+k*.086,.092,.074,.044,6);
 }
 if(a.seed%3){
  ++localLamps;
  unit(0x656863,p-v*.61,5.74,1.43,.073,.09,MetalTint);
  unit(0x454948,p-v*1.34,5.61,.76,.316,.171,MetalTint);
  unit(0xebe1cc,p-v*1.34,5.54,.673,.254,.077,Light);
  if(nearEye){
   strand(b,pos(p,z+6.18),pos(p-v,z+5.77),0,.023,1);
   for(int k=-2;k<=2;k++)unit(0x828784,p-v*(1.34+.124*k),5.78,.042,.31,.048,MetalTint);
  }
 }
 if(a.seed%4==0){
  unit(0x565c5e,p,h-2.78,.395,1.865,.155,MetalTint);
  for(double s:{-1.,1.}){
   P c=p+u*(s*.565);
   roundPart(0x727e7c,c,h-2.63,.304,.304,1.02);
   roundPart(0xa2aaa9,c,h-1.63,.336,.302,.112);
   roundPart(0x434845,c,h-1.52,.082,.057,.221,6);
   if(nearEye){
    for(int k=0;k<6;k++)roundPart(0x909d9b,c,h-2.52+.145*k,.32,.32,.046,9);
    strand(b,pos(c,z+h-1.31),pos(p+v*s*.84,z+h-.08),.58,.018,7);
   }
  }
 }
 if(nearEye){
  unit(0x626965,p+v*.178,1.9,.245,.361,.55,MetalTint);
  unit(0xd9d9ca,p+v*.303,1.933,.036,.324,.458);
  unit(0x325e68,p-v*.169,1.77,.043,.259,.329);
  for(int k=0;k<4;k++)unit(0xdddacb,p-v*.194,1.813+k*.066,.012,k%2?.201:.14,.021);
  for(double k:{1.49,2.52,3.92,5.71,6.11,7.32})roundPart(0x535b5e,p,k,.199-k*.006,.199-k*.006,.058,10);
  for(int k=0;k<10;k++)unit(0x4f5351,p+u*(k%2?.167:-.167),2.83+.348*k,.062,.293,.046,MetalTint);
  P c=p+u*.29;
  for(int j=0;j<2;j++){
   auto loop=[&](int i){double w=2.*PI*i/16;return pos(c+v*(.304*cos(w))+u*(.06*j),z+h-3.68+.406*sin(w));};
   for(int i=0;i<16;i++)strand(b,loop(i),loop(i+1),0,.027,1);
  }
  unit(0x3c4246,p-u*.238,h-3.55,.64,.216,.31);
  unit(0xbabdbb,p-u*.355,h-3.47,.18,.029,.121);
 }
 for(int j=0;j<a.runs;j++){
  const auto& end=a.ends[j];++localSpans;
  P right=(end.n|v)<0?-end.n:end.n;
  double peak=terrain(end.at)+end.h;
  double scale=FMath::Clamp((end.at-p).Size()/30.,.52,1.31);
  auto run=[&](double w,double drop,double sag,double size){
   strand(b,pos(p+v*w,z+h-drop),pos(end.at+right*w,peak-drop),sag*scale,size,nearEye?10:5);
  };
  for(double w:{-.84,0.,.84})run(w,.036,.48,.016);
  run(-.42,3.22,.72,.044);
  run(.32,3.22,1.03,.033);
  if(dist<149.){
   run(.075,3.27,.55,.024);run(-.22,3.31,1.19,.021);run(.48,3.32,.88,.016);
   run(-.34,3.35,.77,.017);
  }
 }
 for(int j=0;j<a.taps&&dist<160.;j++){
  V d=a.wall[j];++localDrops;
  double offset=(j-1)*.33;
  strand(b,pos(p+v*offset,z+h-3.29),d,.39+.11*j,.019,7);
  if(nearEye){
   P c(d.X,d.Y);
   unit(0x525254,c,d.Z-z-.131,.28,.28,.268);
   strand(b,pos(p+v*offset,z+h-3.42),d-V(0,0,.11),.51+.09*j,.011,7);
  }
 }
 b.color=FColor::White;
}

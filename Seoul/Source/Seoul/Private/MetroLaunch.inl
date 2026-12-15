// A small open launch. All coordinates local to the design waterline.
Local skipper;
UProceduralMeshComponent *launchBody=nullptr,*foamTrail=nullptr;
void modelLaunch(){
 if(launchBody)return;
 Builder b(V::ZeroVector);
 auto plank=[&](int m,uint32 col,V a,V d,double r){
  b.ink(col);V f=(d-a).GetSafeNormal(),l=(f^(FMath::Abs(f.Z)<.9?V::UpVector:V::ForwardVector)).GetSafeNormal(),u=f^l;
  auto ring=[&](int i){return r*(l*cos(i*PI/4.)+u*sin(i*PI/4.));};
  for(int i=0;i<8;i++)b.face(m,a+ring(i),a+ring(i+1),d+ring(i+1),d+ring(i));
 };
 auto item=[&](int m,uint32 col,double x,double y,double z,double a,double w,double h){
  b.ink(col);b.beam(m,P(x,y),P(1,0),z,a,w,h);
 };
 auto hoop=[&](double x,double y,double z,double r,bool buoy){
  auto point=[&](int i){double theta=i*PI/16;return V(x,y+cos(theta)*r,z+sin(theta)*r);};
  for(int i=0;i<32;i++)plank(buoy?Heritage:Rubber,i%8<2?0xfaf1da:0xf34a15,point(i),point(i+1),buoy?.052:.016);
 };
 auto hull=[&](int i,int j,int sign){
  double t=i/28.,curve=pow(t,3.9),x=-2.94+6.49*t;
  double width=1.21*(.926+.14*sin(t*PI)-.914*curve);
  const double breadth[]={0.,.76,.862,.886,.927,1.,1.02,1.,.874};
  const double height[]={-.56,-.21,.024,.105,.158,.695,.753,.813,.813};
  return V(x-(j<5?curve*.68*(5-j)/5.:0.),sign*width*breadth[j],height[j]+curve*.285);
 };
 uint32 paint[]={0x15353a,0x244043,0xffefe1,0xef6826,0x064753,0x263138,0xf8efe0,0xdfb081};
 for(int side:{-1,1}){
  for(int i=0;i<28;i++){
   for(int j=0;j<8;j++){
    b.ink(paint[j]);V a=hull(i,j,side),d=hull(i+1,j,side),c=hull(i+1,j+1,side),e=hull(i,j+1,side);
    int mat=j==5?Rubber:j==4?MetalTint:Heritage;
    if(side<0)b.face(mat,a,d,c,e);else b.face(mat,d,a,e,c);
   }
   V a=hull(i,8,side),d=hull(i+1,8,side);
   if(i>=18){
    b.ink(0xf4f4ea);b.face(Heritage,hull(i,8,-1),hull(i+1,8,-1),hull(i+1,8,1),hull(i,8,1));
    V rail(0,0,.235);
    plank(MetalTint,0xe9f3ff,a+rail,d+rail,.017);
    if(i%3==0)plank(MetalTint,0xd3dbe4,a,a+rail,.015);
   }
   if(i<18){
    b.ink(0xd5d6c9);b.face(Heritage,a,d,V(d.X,d.Y,.215),V(a.X,a.Y,.215));
    if(i%4==0)plank(MetalTint,0xb8c2bb,a+V(-.06,0,.025),a+V(.06,0,.025),.021);
   }
  }
  for(int j=0;j<7;j++){
   b.ink(paint[j]);
   for(int x:{0,28})if(side==1)b.face(Heritage,hull(x,j,-1),hull(x,j,1),hull(x,j+1,1),hull(x,j+1,-1));
  }
  V low(1.26,side*.914,.875),high(.82,side*.834,1.572),aft(-.29,side*1.075,.83);
  b.ink(0x5897ac);b.face(AtriumPane,low,high,aft,aft,P(0,0),P(1,1),true);
  plank(MetalTint,0xccccca,low,high,.027);plank(MetalTint,0xccccca,high,aft,.021);
  if(side==1){
   V low2(low.X,-low.Y,low.Z),high2(high.X,-high.Y,high.Z);
   b.face(AtriumPane,low2,low,high,high2);plank(MetalTint,0xdae1e1,high,high2,.022);
   plank(MetalTint,0x334143,V(low.X,0,low.Z),V(high.X,0,high.Z),.013);
  }
  // Twin upholstered cockpit benches and inlaid trim.
  double y=side*.843;
  item(Heritage,0xe2dfd3,-1.11,y,.21,1.875,.44,.314);
  item(Heritage,0xa96239,-1.11,y,.525,1.85,.45,.107);
  item(Heritage,0xfbf2df,-1.11,y,.632,1.82,.45,.04);
  item(Heritage,0xc17448,-1.11,side*1.038,.61,1.88,.097,.265);
  item(side<0?RedLight:GreenLight,0xffffff,1.55,side*.923,.904,.194,.062,.056);
  item(Heritage,0xf6eee3,-3.09,side*.755,.205,.54,.69,.104);
  for(int k=0;k<5;k++)item(Heritage,0xa4754a,-3.09,side*.755+.122*(k-2),.31,.524,.116,.025);
  for(double x:{-1.91,.09}){
   V at(x,side*1.345,.441);
   plank(Heritage,0xf1eee0,at-V(0,0,.195),at+V(0,0,.196),.087);
   plank(Heritage,0x454a51,at+V(0,0,.16),at+V(0,-side*.16,.364),.012);
  }
 }
 item(Heritage,0x413131,-.855,0,.175,4.1,2.03,.047);
 for(int i=-8;i<=8;i++)item(Heritage,i%2?0xb47c51:0xbe8c5c,-.84,.116*i,.225,4.07,.11,.021);
 item(Heritage,0xe7e8d8,-2.69,0,.214,.496,1.97,.599);
 item(Heritage,0x304346,-2.69,0,.814,.49,1.941,.13);
 hoop(-2.954,-.677,.61,.235,true);
 item(Heritage,0xf6f5ea,.997,0,.235,.52,1.89,.639);
 item(Heritage,0x253237,.898,0,.867,.669,1.78,.114);
 for(int i=0;i<4;i++){
  double y=.103+i*.171;
  plank(MetalTint,0x94a7ae,V(.645,y,.921),V(.535,y,.921),.062);
  item(Acrylic,0x6edee3,.532,y,.907,.012,.061,.024);
 }
 hoop(.475,.39,1.225,.169,false);
 for(int i=0;i<3;i++)plank(MetalTint,0xf3ead4,V(.479,.39,1.225),V(.475,.39+.165*cos(2*i*PI/3.),1.225+.165*sin(2*i*PI/3.)),.013);
 // Rounded outboard cowling.
 item(Rubber,0x24272b,-3.22,0,-.4,.28,.24,1.);
 for(int i=0;i<22;i++){
  auto point=[](int j,double z,double k){double a=j*PI/11.;return V(-3.208+.397*k*cos(a),.298*k*sin(a),z);};
  for(int j=0;j<4;j++){
   double z[]={.4,.54,.71,.883,.94},scale[]={.73,1.,1.,.92,.75};
   b.ink(j==2?0xda5423:0x252932);
   b.face(MetalTint,point(i,z[j],scale[j]),point(i+1,z[j],scale[j]),point(i+1,z[j+1],scale[j+1]),point(i,z[j+1],scale[j+1]));
  }
  b.tri(MetalTint,point(i,.94,.75),point(i+1,.94,.75),V(-3.208,0,.947));
 }
 launchBody=b.finish(owner);
 skipper=walkers[5];auto* mesh=NewObject<UProceduralMeshComponent>(owner);mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 mesh->SetCanEverAffectNavigation(false);
 for(int i=0;i<2;i++)mesh->SetMaterial(i,skipper.mesh->GetMaterial(i));
 skipper.mesh=mesh;mesh->RegisterComponent();skipper.blend=0;pose(skipper,true);
}

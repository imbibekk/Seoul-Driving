// OA-22424. Wall and pitch geometry are reconstructed, and the address belongs to the building.
bool omitRegister=false,registerTest=false;
struct RecordStream {
 Bytes input;
 int left=0,next=-1,previous=-1;
 bool start(FIntPoint key,int size){
  if(!input.load(FString::Printf(TEXT("Real/%d_%d.bin"),key.X,key.Y))||input.i()!=0x52454732)return false;
  left=input.i();if(left<0||left>size)return false;
  if(left)next=input.i();
  return !left||next>=0;
 }
 bool read(Tile& t,Block& site,int i,int& faceCount,double& h,StreetNumber& sign){
  auto& f=input;
  if(i!=next)return true;
  if(i<=previous||!left)return false;
  --left;previous=i;
  sign.edge=f.i();double corrected=f.f(),cut=f.f();
  faceCount=f.i();site.cover=f.get<uint8>();int floors=f.get<uint8>(),a=f.get<uint8>(),b=f.get<uint8>();
  if(!FMath::IsFinite(corrected)||corrected<0||corrected>200||cut<0||cut>3.2||faceCount<0||faceCount>180||site.cover>6||a>18||b>18||((a>0)!=(b>0)))return false;
  if(corrected>0)h=corrected;
  h-=cut;if(h<2.49&&cut>0)return false;
  if(floors)site.reported=floors;
  if(a){
   if(sign.edge<0||sign.edge>=site.ends[0])return false;
   sign.place=f.point();
   if(sign.place.ContainsNaN())return false;
   for(int k=0;k<a+b;k++){
    uint16 glyph=f.get<uint16>();if(glyph>=1803)return false;
    (k<a?sign.street:sign.number).ids.Add(glyph);
   }
  }
  site.hip=faceCount>0;
  t.registrations++;if(site.hip)t.sloping++;
  return f.n<=f.b.Num();
 }
 bool finish(int i,int count,Block& site,Builder& b,bool show){
  if(i!=next)return true;
  auto& f=input;
  uint32 tone=site.cover==1?(site.skin.brick?0x735044:0x494d51):site.cover==2?0x64727b:0x747b80;
  if(show&&count)b.ink(tone);
  for(int j=0;j<count;++j){
   auto vertex=[&](){P q=f.point();double dz=f.f();return pos(q,site.top+dz);};
   V a=vertex(),d=vertex(),e=vertex();
   if(a.ContainsNaN()||d.ContainsNaN()||e.ContainsNaN())return false;
   if(show){
    auto& verts=b.parts[RoofSkin].ProcVertexBuffer;int startVertex=verts.Num();
    b.tri(RoofSkin,a,d,e);
    V normal=((d-a)^(e-a)).GetSafeNormal();
    if(normal.Z<0)normal=-normal;
    P riseDir=P(-normal.X,-normal.Y).GetSafeNormal();
    if(riseDir.SizeSquared()<.01)riseDir=P(1.,0.);
    P crossDir(riseDir.Y,-riseDir.X);
    double pitchScale=1./FMath::Max(.35,normal.Z);
    for(int k=startVertex;k<verts.Num();k++){
     auto& vert=verts[k];
     P q=vert.UV0;
     vert.UV1=P((q|crossDir),(q|riseDir)*pitchScale);
     vert.UV2=P(site.cover,0.);
    }
   }
  }
  b.color=FColor::White;
  next=left?f.i():-1;
  return (!left||next>previous)&&f.n<=f.b.Num();
 }
 bool done()const{return left==0&&input.n==input.b.Num();}
};
void numberPlate(Builder& b,const StreetNumber& sign,P eye){
 P p=sign.place;if((p-eye).SizeSquared()>86.*86.)return;
 P u=sign.along,v(u.Y,-u.X);
 double z=terrain(p)+1.66;
 double w=FMath::Clamp(FMath::Max(sign.street.ids.Num()*.082,sign.number.ids.Num()*.104)+.1,.45,.87);
 auto strip=[&](uint32 color,double y,double offset,double length,double depth,double h){
  b.ink(color);b.beam(Heritage,p+v*y,u,z+offset,length,depth,h);
 };
 strip(0x2b3842,.105,-.015,w+.026,.113,.394);
 strip(0xe3e9e5,.171,0,w,.023,.365);
 strip(0x183d73,.187,.011,w-.024,.014,.343);
 strip(0xc6d9e4,.196,.193,w-.044,.009,.007);
 words(b,sign.street,p+v*.206,u,z+.205,w-.048,.138,0xffffff);
 words(b,sign.number,p+v*.206,u,z+.015,w-.059,.177,0xffffff);
 b.color=FColor::White;
}
void registeredEaves(Builder& b,const Block& site,P a,P d,P eye){
 P mid=(a+d)*.5;
 if(!site.cover||(eye-mid).SizeSquared()>133.*133.)return;
 P u=(d-a).GetSafeNormal(),v(u.Y,-u.X);
 double width=(d-a).Size();
 auto band=[&](uint32 c,double off,double z,double depth,double h){
  b.ink(c);b.beam(Heritage,mid+v*off,u,site.top+z,width+.064,depth,h);
 };
 if(site.hip){
  // Low fascia, drip lip and short rounded exposed tile ends at pedestrian range.
  band(0x383938,.104,-.195,.29,.133);
  band(site.cover==1?0x444247:0x646969,.139,-.076,.345,.09);
  band(0x353438,.296,-.155,.053,.081);
  if(site.cover==1&&(eye-mid).SizeSquared()<56.*56.&&width<42.){
   int units=FMath::Clamp(FMath::RoundToInt(width/.235),2,140);
   double spacing=width/units;
   b.ink(site.skin.brick?0x825c4d:0x575960);
   for(int j=0;j<units;j++){
    P p=a+u*(spacing*(j+.5));
    V l=pos(p-u*.065+v*.318,site.top-.026),r=pos(p+u*.065+v*.318,site.top-.026),c=pos(p+v*.318,site.top+.036);
    V q=pos(p+v*.02,site.top+.054);
    b.tri(Heritage,l,r,c);
    b.face(Heritage,l,c,q,pos(p-u*.065+v*.02,site.top),P(0,0),P(1,1),false,true);
    b.face(Heritage,c,r,pos(p+u*.065+v*.02,site.top),q,P(0,0),P(1,1),false,true);
   }
  }
 }else if(site.cover==4){
  band(0xaaa9a1,.026,-.13,.218,.394);
  band(0x5f696c,.042,.264,.279,.056);
  band(0x52595b,.131,-.194,.06,.069);
 }else if(site.cover==6){
  band(0x5a686e,.063,-.154,.264,.21);band(0x899398,.11,.05,.223,.05);
 }else{
  band(site.cover==5?0xa09f98:0x5b6162,.037,-.15,.225,.241);
  band(0x596163,.061,.09,.291,.058);
 }
 b.color=FColor::White;
}

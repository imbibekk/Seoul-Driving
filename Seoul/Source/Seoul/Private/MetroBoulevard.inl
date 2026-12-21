// A roads file and a trim file always use the same fragment order. Coordinates
// in the latter measure distance from the first vertex of the road.
struct PaintPlan{
 double total=0,phase=0;
 int limit=0;
 TArray<P,TInlineAllocator<8>> runs;
 int cursor=0;
 bool read(Bytes& f){
  total=f.f();phase=f.f();limit=f.i();
  int n=f.i();
  if(n<0||n>2048||limit<0||limit>110||total<0||total>20000)return false;
  for(int i=0;i<n;i++){
   P s=f.point();
   if(s.X<0||s.Y<=s.X||s.Y>total+.2||(i&&s.X<runs.Last().Y-.01))return false;
   runs.Add(s);
  }
  return f.n<=f.b.Num();
 }
 P nearest(double a,double b){
  while(cursor<runs.Num()&&runs[cursor].Y<a)cursor++;
  if(cursor>=runs.Num()||runs[cursor].X>b)return P(0,0);
  return runs[cursor];
 }
};
bool oldPaint=false,blvdReview=false,blvdFilm=false;
int blvdSample=0;
double laneOffset(const Segment& s)const{
 if(oldPaint)return s.one?0.:s.w*.47;
 return SeoulBoulevard::centre(s.w,s.count,s.one);
}
void applyLane(Builder& b,V a,V end,V c,V d,double x,double y,double l,double r,P run,const PaintPlan& design,double width,int lanes,bool one,bool major,bool deck){
 int firstVertex=b.parts[Boulevard].ProcVertexBuffer.Num();
 b.face(Boulevard,a,end,c,d,P(x,l),P(y,r),false,true);
 auto& vertices=b.parts[Boulevard].ProcVertexBuffer;
 if(namsanActive&&deck&&vertices.Num()>firstVertex)b.elevatedFaces.Add(firstVertex);
 for(int index=firstVertex;index<vertices.Num();index++){
  auto& vertex=vertices[index];
  vertex.UV1=P(width,one?lanes:-lanes);
  vertex.UV2=P(vertex.UV0.X-run.X,run.Y-run.X);
  vertex.UV3=P(design.phase,design.limit);
  vertex.Color=FColor(major?255:0,deck?255:0,0);
 }
}
// The post and cantilever sit on the right verge of the associated carriageway.
bool boards(Builder& b,FIntPoint key){
 if(oldPaint)return true;
 Bytes sheet;
 if(!sheet.load(FString::Printf(TEXT("Guideboards/%d_%d.bin"),key.X,key.Y)))return false;
 int n=sheet.i();if(n<0||n>500||sheet.b.Num()!=4+n*28)return false;
 for(int j=0;j<n;j++){
  P origin=sheet.point(),u=sheet.point(),v(-u.Y,u.X);double half=sheet.f();
  bool one=sheet.i()!=0;int label=sheet.i();
  if(label<0||label>=64||half<4.3||half>19||FMath::Abs(u.Size()-1.)>.001)return false;
  double w=FMath::Min(8.45,(one?1.89:1.09)*half),h=w*.251;
  P p=origin+v*(one?.08*half:.525*half),post=origin+v*(half+1.37);
  double base=terrain(post),z=FMath::Max(terrain(origin),base)+6.28;
  auto part=[&](P at,double bottom,double width,double deep,double height,uint32 tint){
   b.ink(tint);b.beam(MetalTint,at,v,bottom,width,deep,height);
  };
  part(post,base-.39,.55,.49,.74,0x616a70);
  part(post,base+.35,.34,.36,z+h-.33-base,0x919ca5);
  part(post,base+.35,.43,.47,.081,0xbcc7c8);
  for(int t=0;t<3;t++){
   b.ink(0x29343b);b.beam(Heritage,post,v,base+.48+.25*t,.36,.375,.239);
   b.beam(Gold,post,v,base+.59+.25*t,.365,.378,.085);
  }
  double travel=(p-post).Size()+w*.49;
  for(double height:{.236,.754}){
   P back=post-v*(travel*.5);
   part(back,z+h*height,travel+.6,.176,.141,0x889496);
  }
  int segments=FMath::Max(3,int(travel/.863));
  for(int t=0;t<segments;t++){
   double d0=t*travel/segments,d1=(t+1)*travel/segments;
   double bottom=z+h*.29,top=z+h*.76;
   V from=pos(post-v*d0,(t%2?top:bottom)),to=pos(post-v*d1,(t%2?bottom:top));
   b.ink(0x9ba8a8);V cap(0,0,.084);
   b.face(MetalTint,from,to,to+cap,from+cap);b.face(MetalTint,to,from,from+cap,to+cap);
  }
  part(p-u*.184,z-.044,w+.094,.14,h+.088,0x87979d);
  for(int a=-2;a<=2;a++)part(p+v*(w*a*.212)-u*.098,z,.108,.12,h,0x48555b);
  int boardLights=w>6.?3:2;
  for(int q=0;q<boardLights;q++){
   P offset=p+v*(w*((q+.5)/boardLights-.5));
   part(offset-u*.45,z+h+.11,.096,1.14,.092,0x516269);
   part(offset-u*.96,z+h+.058,.95,.29,.118,0x25313e);
   b.beam(Light,offset-u*.96,v,z+h+.041,.789,.21,.027);
  }
  V right=pos(p+v*(w*.5)-u*.269,z),left=pos(p-v*(w*.5)-u*.269,z);
  V top(0,0,h);
  double x=(label%4)*.25,y=(label/4)*.0625;
  b.face(Wayfinding,right,left,left+top,right+top,P(x+.2492,y+.0617),P(x+.0008,y+.0008));
  b.color=FColor::White;
 }
 return sheet.n==sheet.b.Num();
}

bool assistLimit=false;
int roadLimit=0;
P limitSample=P::ZeroVector;
double limitAngle=0.;
void readLimit(){
 limitSample=here();limitAngle=car.heading;roadLimit=0;
 const P forward(cos(limitAngle),sin(limitAngle));double penalty=1.e7;
 for(const auto& item:tiles){
  const auto& t=item.Value;
  if((t.origin+P(500,500)-limitSample).GetAbsMax()>522.)continue;
  for(const auto& road:t.roads){
   if(road.foot||road.w<1.5)continue;
   P delta=road.b-road.a;double f=project(limitSample,road.a,delta);
   P local=limitSample-road.a-delta*f;
   if(local.SizeSquared()>FMath::Square(road.w+.36))continue;
   P axis=delta.GetSafeNormal();
   double alignment=forward|axis;if(!road.one)alignment=FMath::Abs(alignment);
   if(alignment<.58)continue;
   double z=road.grade?FMath::Lerp(road.za,road.zb,f):road.bridge?FMath::Max(terrain(limitSample),FMath::Lerp(road.za,road.zb,f)):terrain(limitSample);
   if(FMath::Abs(z-lastZ)>2.1)continue;
   double score=(1.-alignment)*5.4+local.Size()/road.w+FMath::Abs(local|axis)*1.21+FMath::Abs(z-lastZ);
   if(score<penalty){penalty=score;roadLimit=priorityLimit(t,road,f);}
  }
 }
}

// Use measured locations only outside the drivable strip. Screen conflicts after lane corrections.
bool pulseClear(const Tile& t,P p,double margin)const{
 if(const auto* ids=t.boundsIndex.Find(t.bin(p)))for(int i:*ids)if(t.blocks[i].hit(p,.38))return false;
 for(const auto* footprint:{&t.roads,&t.entryFootprints})for(const auto& seg:*footprint){
  if(seg.foot)continue;
  if(p.X<FMath::Min(seg.a.X,seg.b.X)-seg.w-margin||p.X>FMath::Max(seg.a.X,seg.b.X)+seg.w+margin||
     p.Y<FMath::Min(seg.a.Y,seg.b.Y)-seg.w-margin||p.Y>FMath::Max(seg.a.Y,seg.b.Y)+seg.w+margin)continue;
  P delta=seg.b-seg.a;
  double u=project(p,seg.a,delta);
  if((p-seg.a-delta*u).SizeSquared()>=FMath::Square(seg.w+margin))continue;
  // A bridge tag also covers its landing. Street furniture underneath
  // a clear span is valid, street furniture on an approach lane is not.
  if(seg.bridge){
   double ground=terrain(p);
   if(deckProfile(ground,seg.a,seg.b,seg.za,seg.zb,u,p)-ground>3.1)continue;
  }
  return false;
 }
 return true;
}
V pulseSize(P p,int species,double size,bool garden){
 if(!nativeSites||species>6)return V(size);
 auto* treeFit=measuredTrees.Find(stemKey(p));
 if(treeFit)++totalMeasured;
 auto record=treeFit?*treeFit:sampleTree[species];
 auto bounds=owner->CrownMeshes[species+2]->GetBounds().BoxExtent*.02;
 double height=record.X,width=record.Z;
 if(!treeFit){
  // A size distribution proxy from the older register. Keep smaller planted beds distinct.
  const double factor=(garden?.79:1.)*FMath::Clamp(size/.84,.76,1.15);
  height*=factor;width*=factor;
 }
 double z=FMath::Clamp(height/FMath::Max(1.,bounds.Z),.41,1.78);
 double scale=FMath::Clamp(width/FMath::Max(1.,(bounds.X+bounds.Y)*.5),.39,1.46);
 return V(scale,scale,z);
}
void measuredFurniture(Tile& t,FIntPoint k,Builder& b){
 if(!nativeSites)return;
 auto distant=[&](P pt,double r){
  for(auto p:t.posts)if((p-pt).SizeSquared()<r*r)return false;
  return true;
 };
 if(auto* points=lampSites.Find(k))for(P post:*points){
  if(!distant(post,2.2)||!pulseClear(t,post,.16))continue;
  double best=5.;P aim{};
  for(auto& road:t.roads){
   if(road.foot||road.bridge||road.w<2.7)continue;
   P v=road.b-road.a;P delta=road.a+v*project(post,road.a,v)-post;
   double gap=delta.Size()-road.w;
   if(gap>=.16&&gap<best){aim=delta.GetSafeNormal();best=gap;}
  }
  if(best>=5.)continue;
  ++streetMatches;double z=terrain(post);
  b.box(Metal,post,z,.15,.15,8.06);b.box(Slate,post,z,.27,.27,.8);
  b.beam(Metal,post+aim*1.15,aim,z+8.,2.46,.135,.17);
  b.beam(Slate,post+aim*2.32,aim,z+7.91,1.06,.43,.17);
  b.beam(Light,post+aim*2.32,aim,z+7.84,.97,.39,.072);
  t.posts.Add(post);t.bulbs.Add(pos(post+aim*2.32,z+7.83));
 }
 if(auto* points=signalSites.Find(k))for(P p:*points){
  if(assignedHeads.Contains(stemKey(p))||!distant(p,1.)||!pulseClear(t,p,.09))continue;
  double best=18.;P face{};
  for(auto& road:t.roads){
   if(road.foot||road.bridge||road.w<2.4)continue;
   P d=road.b-road.a;P v=road.a+d*project(p,road.a,d)-p;
   if(v.Size()<best){face=v.GetSafeNormal();best=v.Size();}
  }
  if(best>=18.)continue;
  ++poleMatches;double z=terrain(p);P lateral(-face.Y,face.X);
  b.box(Metal,p,z,.124,.124,3.25);b.box(Slate,p,z,.235,.235,.45);
  b.beam(Gold,p,lateral,z+.82,.15,.15,.08);
  // Housing only for signals with no matching crossing phase. Never show a false walk invitation.
  b.beam(Rubber,p,lateral,z+2.23,.47,.285,.91);
  for(int signalLens=0;signalLens<2;signalLens++){
   b.beam(Slate,p+face*.151,lateral,z+2.29+signalLens*.42,.348,.035,.34);
   b.beam(Rubber,p+face*.229,lateral,z+2.64+signalLens*.42,.428,.241,.042);
  }
  t.posts.Add(p);
 }
}
void squarePaths(){
 // Open strips of mapped plaza paving. Break the paths at planting, steps, plinths and statues.
 for(double x:{-26.,-22.2,-18.8,-15.1,-11.6,-7.9,-4.4,-1.15}){
  int runBegin=-999;
  for(int y=-119;y<=402;y++){
   P p(x,y);
   bool safe=FMath::Abs(plazaRise(p)-.054)<.002&&!plazaBlocked(p,.56)&&
    (p-P(-7.72,120.4)).GetAbsMax()>5.7&&(p-P(-4.37,337.5)).GetAbsMax()>5.7;
   if(safe&&runBegin==-999)runBegin=y;
   if(!safe&&runBegin!=-999){
    if(y-runBegin>=20){
     int lo=knots.Num();double start=runBegin+1.,length=y-2.-start;
     knots.Add({P(x,start),0.});knots.Add({P(x,start+length),length});
     int id=walks.Add({lo,lo+1,length,false});
     for(double a=3.+fmod(FMath::Abs(x)*9.5,5.);a<length-1.;a+=10.1){
      P pt(x,start+a);walkBins.FindOrAdd(crowdBin(pt)).Add({id,a,pt});
     }
    }
    runBegin=-999;
   }
  }
 }
}
TSet<FIntPoint> assignedHeads;

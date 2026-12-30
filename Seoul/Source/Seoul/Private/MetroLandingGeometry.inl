// Reviewed landing corners. See Reference/Pilot/Grounding/Landings.csv.
// Roadview confirms the layout. The required setback is computed in the
// model frame, not a survey of a private building. Keep rear edges fixed.
struct StreetRecess {
 int x,y,building,points;
 P low,high,origin,along;
 double front,back,street;
 P vector(P d)const{
  const auto normal=P(-along.Y,along.X).GetSafeNormal();
  return d-normal*((d|normal)*((street-front)/(back-front)));
 }
 P transform(P p)const{
  const auto normal=P(-along.Y,along.X).GetSafeNormal();
  return p+normal*((back-((p-origin)|normal))*((street-front)/(back-front)));
 }
 V transform(V p)const{return pos(transform(P(p.X,p.Y)),p.Z);}
 static const StreetRecess* at(FIntPoint k,int id){
  if((k.X!=-5&&k.X!=0)||(id!=189&&id!=2117&&id!=800&&id!=1390))return nullptr;
  static const StreetRecess sites[]={
   {-5,-1,189,26,{-4350.18,-18.85},{-4321.93,12.12},{-4334.72,14.26},{-14.34,-11.96},4.79,20.93,7.12},
   {-5,0,2117,8,{-4319.24,14.24},{-4307.28,27.27},{-4317.60,30.64},{-10.10,-10.52},5.44,14.84,7.13},
   {0,2,800,6,{375.06,2958.28},{393.14,2977.84},{384.16,2954.00},{14.95,15.13},2.20,16.84,3.34},
   {0,2,1390,5,{375.59,2982.95},{392.32,3001.91},{372.74,3000.},{1.44,-6.14},2.09,16.65,3.70}
  };
  for(const auto& row:sites)if(k.X==row.x&&k.Y==row.y&&id==row.building)return &row;
  return nullptr;
 }
};

// Landmarks.bin has a superellipse section at the Lotte tower entrance.
// Use the same 64 faces as the baked glass with a margin for the metal ribs.
struct JamsilEntrance {
 static P origin(){return P(11086.765,6841.645);}
 static P rim(int n){
  const double a=n*(2.*UE_DOUBLE_PI/64.);
  auto power=[](double x){return FMath::Sign(x)*FMath::Pow(FMath::Abs(x),.65);};
  return P(power(cos(a))*39.,power(sin(a))*35.);
 }
 static bool contains(P p,double radius){
  auto q=p-origin();
  const double pad=.174+radius;
  if(FMath::Abs(q.X)>39.+pad||FMath::Abs(q.Y)>35.+pad)return false;
  if(q.SizeSquared()<34.*34.)return true;
  struct Convex {
   P normal[64];double limit[64];
   Convex(){
    for(int i=0;i<64;i++){
     auto a=rim(i),v=rim(i+1)-a;
     normal[i]=P(v.Y,-v.X).GetSafeNormal();limit[i]=a|normal[i];
    }
   }
  };
  static const Convex base;
  for(int i=0;i<64;i++)if((q|base.normal[i])>base.limit[i]+pad)return false;
  return true;
 }
};

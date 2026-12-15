// Small double-sided serial plates below the green station panels.
UProceduralMeshComponent* stationNumbers=nullptr;
void dockSigns(P place){
 if(stationNumbers){stationNumbers->DestroyComponent();stationNumbers=nullptr;}
 if(!nearbyRacks.Num())return;
 Builder b(pos(place,terrain(place)));
 for(int j:nearbyRacks){
  const auto& d=docks[j];
  P point=d.centre-d.u*(d.slots*.415+.071);
  double z=terrain(point)+.139+raised(point)+1.165;
  double angle=atan2(d.u.Y,d.u.X)+FMath::DegreesToRadians(73.);
  P axis(cos(angle),sin(angle)),across(axis.Y,-axis.X);
  b.ink(0x1c3837);b.beam(Heritage,point,across,z-.09,.443,.108,.181);
  FString id=FString::FromInt(d.id);
  constexpr int bits[]={63,6,91,79,102,109,125,7,127,111};
  for(double side:{-1.,1.}){
   P u=across*side,origin=point+axis*(side*.058);
   b.ink(0xcdfbe1);
   for(int i=0;i<id.Len();i++){
    int glyph=bits[id[i]-'0'];double centre=(i-(id.Len()-1)*.5)*.087;
    auto bar=[&](int bit,double x,double y,bool horizontal){
     if((glyph>>bit)&1)b.beam(Heritage,origin+u*(centre+x),u,z+y-(horizontal?.006:.024),horizontal?.048:.012,.005,horizontal?.012:.048);
    };
    bar(0,0,.056,true);bar(1,.028,.028,false);bar(2,.028,-.028,false);bar(3,0,-.056,true);
    bar(4,-.028,-.028,false);bar(5,-.028,.028,false);bar(6,0,0,true);
   }
  }
 }
 stationNumbers=b.finish(owner,false);
}

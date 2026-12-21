// Geometry comes from the same road-height checks as Canopies.json.
// The upper parking deck has a continuous ramp and open aisle junctions.
void overheadShelters(Builder& mesh,Tile& t,FIntPoint key){
 using namespace SeoulRoads::Shelters;
 const Zone* part=nullptr;
 for(const auto& zone:zones)if(zone.x==key.X&&zone.y==key.Y){part=&zone;break;}
 if(!part)return;
 auto point=[](const Corner& a){return V(a.x,a.y,a.z);};
 auto thickness=[](int site){return site==5?1.30:site==4?1.23:site==3?.28:.19;};
 FColor old=mesh.color;
 for(int j=part->first;j<part->first+part->count;++j){
  const auto& roof=SeoulRoads::Shelters::panels[j];
  V p=point(roof.a),q=point(roof.b),r=point(roof.c);
  // Builder::tri forces upward normals. Wind a separate face down for the soffit.
  if(V::CrossProduct(q-p,r-p).Z<0.)Swap(q,r);
  V up(0.,0.,thickness(roof.site));
  mesh.face((roof.site==4||roof.site==5)?Cement:Metal,p,r,q,q,P(0.,0.),P((q-p).Size()*.22,(r-p).Size()*.22),true);
  mesh.tri(roof.site==5?Road:roof.site==4?Slate:RoofSkin,p+up,q+up,r+up);
 }
 for(int j=part->bar;j<part->bar+part->n;++j){
  const auto& rib=ribs[j];
  auto a=point(rib.a),b=point(rib.b);
  P p(a.X,a.Y),q(b.X,b.Y),u=(q-p).GetSafeNormal(),mid=(p+q)*.5;
  const double span=(q-p).Size(),high=thickness(rib.site);
  const bool terminal=rib.site==5,beamDeck=rib.site==4;
  if(rib.kind==0){
   auto roofFascia=[&](int mat,double lo,double hi){
    V down(0.,0.,lo),up(0.,0.,hi);
    mesh.face(mat,a+down,b+down,b+up,a+up,P(0.,0.),P(span*.43,(hi-lo)*.6));
    mesh.face(mat,b+down,a+down,a+up,b+up,P(0.,0.),P(span*.43,(hi-lo)*.6));
   };
   roofFascia((beamDeck||terminal)?Concrete:Metal,-.065,high);
   // A barrier on the outline of the railway is clear of the traffic
   // below. A parking outline can cross an entry, so omit its lip.
   if(beamDeck){
    roofFascia(Slate,high,high+.44);
    mesh.beam(Metal,mid,u,(a.Z+b.Z)*.5+high+.44,span,.18,.11);
   }
   if(rib.site==3||rib.site==6||terminal){
    mesh.ink(terminal?0x628292:0x547495);
    mesh.beam(MetalTint,mid,u,(a.Z+b.Z)*.5-.122,span+.013,.19,.14);
    mesh.color=old;
   }
  }else if(rib.kind==1){
   mesh.beam(beamDeck||terminal?Concrete:Metal,mid,u,a.Z-.21,span,.23,.22);
   mesh.beam(Slate,mid,u,a.Z-.235,span,.31,.046);
  }else if(rib.kind==2){
   mesh.beam(Metal,mid,u,a.Z-.271,span+.08,.27,.05);
   mesh.beam(Light,mid,u,a.Z-.300,span,.19,.031);
  }else if(rib.kind==3){
   double base=terrain(p);
   if(a.Z-base<1.)continue;
   bool lane=false;
   for(const auto& road:t.roads){
    P d=road.b-road.a;
    if((p-road.a-d*project(p,road.a,d)).Size()<road.w+.67){lane=true;break;}
   }
   if(lane)continue;
   double width=(beamDeck||terminal)?.61:.27;
   mesh.box(terminal||beamDeck?Concrete:Metal,p,base-.12,width,width,a.Z-base+.17);
   mesh.box(Slate,p,base-.052,width+.09,width+.09,.52);
   mesh.box(Metal,p,a.Z-.37,width+.15,width+.15,.43);
   t.publicFixtures.Add(pos(p,width*.73));
  }else if(rib.kind==4){
   mesh.beam(Metal,mid,u,(a.Z+b.Z)*.5+high,span,.125,.13);
  }
 }
 mesh.color=old;
}

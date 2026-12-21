// The old City Life geometry remains available for comparisons. Source IDs stay in Reference/Atlas.
bool atlasReview=false,noDistricts=false;
struct DistrictTile {
 struct Height {float before,after;};
 struct Finish {int body,roof,kind;};
 struct Portal {int index;P p,u;double w;};
 struct Plate {int index;Sign label;bool chosen;};
 struct Arrow {P p,u;int mask;};
 struct Mark {P p,u;double length,width;};
 struct Item {P p,u;int type;};
 struct Court {int type;P p,u;double len,w;};
 TMap<int,Height> levels;
 TMap<int,Finish> skin;
 TArray<Portal> entries;
 TArray<Plate> boards;
 TMap<int,int> paths;
 TArray<Arrow> arrows;
 TMap<int,Mark> marks;
 TArray<Item> items;
 TArray<Court> pitches;
 Bytes data;
 int faces=0;
 bool read(FIntPoint key){
  auto& f=data;
  if(!f.load(FString::Printf(TEXT("Atlas/%d_%d.bin"),key.X,key.Y))||f.i()!=0x41544c31)return false;
  int num[10];for(int& n:num){n=f.i();if(n<0||n>200000)return false;}
  for(int i=0;i<num[0];i++){
   int id=f.i();Height h{f.f(),f.f()};
   if(h.after<2.8||h.after>400.||FMath::Abs(h.after-h.before)>.053)return false;
   levels.Add(id,h);
  }
  for(int i=0;i<num[1];i++){int id=f.i();skin.Add(id,Finish{f.i(),f.i(),f.i()});}
  for(int i=0;i<num[2];i++)entries.Add(Portal{f.i(),f.point(),f.point(),f.f()});
  for(int i=0;i<num[3];i++){
   Plate q;q.index=f.i();q.label.p=f.point();q.label.axis=f.point();q.label.width=f.f();q.chosen=f.i()!=0;
   int glyphs=f.i();if(glyphs<1||glyphs>20)return false;
   for(int j=0;j<glyphs;j++){int id=f.get<uint16>();if(id>=4096)return false;q.label.ids.Add(id);}
   boards.Add(MoveTemp(q));
  }
  for(int i=0;i<num[4];i++){int id=f.i();paths.Add(id,f.i());}
  for(int i=0;i<num[5];i++)arrows.Add(Arrow{f.point(),f.point(),f.i()});
  for(int i=0;i<num[6];i++){int id=f.i();marks.Add(id,Mark{f.point(),f.point(),f.f(),f.f()});}
  for(int i=0;i<num[7];i++)items.Add(Item{f.point(),f.point(),f.i()});
  for(int i=0;i<num[8];i++)pitches.Add(Court{f.i(),f.point(),f.point(),f.f(),f.f()});
  faces=num[9];
  return f.n+28*faces==f.b.Num();
 }
};
void districtPaint(Builder& b,const DistrictTile::Mark& m,int material){
 P u=m.u,v(-u.Y,u.X);
 int stripesN=FMath::Max(3,FMath::RoundToInt(m.length/.88));
 double stepAcross=m.length/stripesN;
 int cuts=FMath::CeilToInt(m.width/(namsanActive?1.25:2.5));
 for(int j=0;j<stripesN;j++)for(int s=0;s<cuts;s++){
  auto at=[&](double x,double y){
   P p=m.p+u*((j+x)*stepAcross-.5*m.length)+v*(((s+y)/cuts-.5)*m.width);
   return pos(p,terrain(p)+.188);
  };
  b.face(material,at(.24,0.),at(.76,0.),at(.76,1.),at(.24,1.),P(0,0),P(1,1),false,true);
 }
}
void districtFronts(Tile& t,DistrictTile& layer,Builder& b){
 for(const auto& q:layer.entries){
  if(!t.blocks.IsValidIndex(q.index))continue;
  auto& block=t.blocks[q.index];if(block.place!=SeoulPlaces::Generic||block.overStreet||block.underGarage||block.onRailDeck||block.palace||block.special||block.coffee)continue;
  block.mappedDoor=true;
  P u=q.u,v(u.Y,-u.X);double z=terrain(q.p),h=FMath::Min(2.63,block.top-z-.24);
  if(h<1.95)continue;
  b.ink(0x29424d);b.beam(MetalTint,q.p+v*.095,u,z+.07,q.w,.155,h);
  b.ink(0xb0b2aa);
  for(double side:{-.5,0.,.5})b.beam(MetalTint,q.p+v*.201+u*(q.w*side),u,z,.062,.076,h+.18);
  b.beam(MetalTint,q.p+v*.176,u,z+h,q.w+.14,.19,.167);
  b.beam(Heritage,q.p+v*.257,u,z-.11,q.w+.19,.57,.263);
  b.ink(0x83989c);b.beam(MetalTint,q.p+v*.178,u,z+h*.65,q.w,.035,.127);
  for(double x:{-.079,.079})b.beam(MetalTint,q.p+u*x+v*.249,u,z+.86,.031,.064,.526);
  if(q.w>1.74){b.ink(0x46535c);b.beam(MetalTint,q.p+v*.59,u,z+h+.12,q.w+.42,1.2,.125);}
 }
 for(auto& q:layer.boards){
  if(!t.blocks.IsValidIndex(q.index))continue;
  auto& block=t.blocks[q.index];if(block.place!=SeoulPlaces::Generic||block.overStreet||block.underGarage||block.onRailDeck||block.palace||block.special||block.coffee)continue;
  auto& s=q.label;P u=s.axis,v(u.Y,-u.X),p=s.p;
  double ground=terrain(p),rise=block.top-ground;
  if(rise<3.92)continue;
  double h=FMath::Clamp(s.width/(s.ids.Num()+2.)*.69,.51,q.chosen?1.12:.83);
  double w=FMath::Min(s.width*.89,h*(s.ids.Num()+1.37));
  double z=FMath::Min(block.top-h-.86,ground+(q.chosen?4.45:3.87));
  if(z<ground+2.7)continue;
  // Architectural trim follows the actual edge length and storey spacing. Sign layout is an interpretation.
  if(q.chosen){
   t.featuredBlock=q.index;
   int id=block.districtModel;
   if(id>=0){localElevation(b,block,s,id);continue;}
  }
  double depth=q.chosen?.61:.39;
  b.ink(0x263739);b.beam(MetalTint,p+v*(depth-.057),u,z,w+.15,.174,h+.26);
  b.ink(0x244854);b.beam(Heritage,p+v*depth,u,z+.048,w+.064,.12,h+.165);
  b.ink(0xc0a368);b.beam(Heritage,p+v*(depth+.069),u,z+.03,w+.086,.046,.047);
  words(b,s,p+v*(depth+.087),u,z+.127,w-.04,h,0xf6f1de);
 }
 b.color=FColor::White;
}
#include "MetroAtlasGround.inl"

#include "MetroAtlasArchitecture.inl"

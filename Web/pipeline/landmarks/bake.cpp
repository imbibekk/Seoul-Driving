// Runs the native game's own landmark code (Seoul/Source/Seoul/Private/*.inl) on the web map's outlines and terrain
// and writes the triangles for pack.mjs. The .inl files are included as they are, so the two games share one source.
// Usage: bake <input from pack.mjs> <output folder>
#include "unreal.h"
#include "MetroPlacesData.inl"
#include "MetroVenueData.inl"
using V=FVector;using P=FVector2D;
static V pos(P p,double h){return V(p.X,p.Y,h);}
static double project(P p,P a,P d){return FMath::Clamp(((p-a)|d)/FMath::Max(1.e-8,d.SizeSquared()),0.,1.);}
enum Mat{Light,Acrylic,Heritage,MetalTint,Displays,AtriumPane,KyoboRibbon,PalaceStone,CivicStone,GwangSky,GwangText,Count};
struct Vertex{float p[3],n[3],uv[2];uint8 c[4];};
struct Builder{
 FColor color;std::vector<Vertex> parts[Count];
 void ink(uint32 rgb){auto v=[](uint32 c){return uint8(FMath::Clamp(FMath::RoundToInt(255.*pow((c&255)/255.,2.2)),1,255));};color=FColor(v(rgb>>16),v(rgb>>8),v(rgb));}
 void axis(P u,int seed){color=FColor(uint8(127.5*(u.X+1)),uint8(127.5*(u.Y+1)),uint8(35+seed%11*18));}
 void face(int m,V a,V b,V c,V d,P t0=P(0,0),P t1=P(1,1),bool triangle=false,bool up=false){
  V n=((b-a)^(c-a)).GetSafeNormal();if(n.IsNearlyZero())return;bool rev=up&&n.Z<0;if(rev)n=-n;
  auto add=[&](V v,P t){parts[m].push_back({{float(v.X),float(v.Z),float(v.Y)},{float(n.X),float(n.Z),float(n.Y)},{float(t.X),float(t.Y)},{color.R,color.G,color.B,255}});};
  P tb(t1.X,t0.Y),td(t0.X,t1.Y);
  // Swapping up and south mirrors the space, so an unflipped face lists its corners backwards.
  auto tri=[&](V x,P tx,V y,P ty,V z,P tz){if(((y-x)^(z-x)).Size()<1e-7)return;add(x,tx);if(rev){add(y,ty);add(z,tz);}else{add(z,tz);add(y,ty);}};
  tri(a,t0,b,tb,c,t1);if(!triangle)tri(a,t0,c,t1,d,td);
 }
 void tri(int m,V a,V b,V c){face(m,a,b,c,c,P(0,0),P(1,1),true,true);}
 void beam(int m,P p,P u,double z,double w,double depth,double h){
  P v(u.Y,-u.X);P a=p-u*w*.5+v*depth*.5,b=a+u*w,c=b-v*depth,d=a-v*depth;
  auto panel=[&](P l,P r){face(m,pos(l,z),pos(r,z),pos(r,z+h),pos(l,z+h));};
  panel(a,b);panel(b,c);panel(c,d);panel(d,a);
  face(m,pos(a,z+h),pos(b,z+h),pos(c,z+h),pos(d,z+h));
  // Undersides are kept only where a road user could look up at one.
  if(z-eye(p)>1.5&&FMath::Min(w,depth)>.3)face(m,pos(d,z),pos(c,z),pos(b,z),pos(a,z));
 }
 void box(int m,P pt,double z,double sx,double sy,double dz){beam(m,pt,P(1,0),z,sx,sy,dz);}
 double eye(P p)const;
};
struct Heights{double x0,z0,step,baseline;int cols,rows;std::vector<double> v;double at(int i,int j)const{double x=x0+i*step,z=z0+j*step,b=FMath::Clamp(std::max((std::abs(x)-700)/300,(std::abs(z)-900)/300),0,1);return (v[j*cols+i]-baseline)*b*b*(3-2*b);}
 // Same triangles as src/terrain.ts.
 double height(double x,double z)const{double xx=FMath::Clamp((x-x0)/step,0,cols-1.001),zz=FMath::Clamp((z-z0)/step,0,rows-1.001);int i=int(xx),j=int(zz);double u=xx-i,w=zz-j,a=at(i,j),b=at(i+1,j),c=at(i,j+1),e=at(i+1,j+1);return u+w<=1?a+(b-a)*u+(c-a)*w:e+(c-e)*(1-u)+(b-e)*(1-w);}
}land;
double Builder::eye(P p)const{return land.height(p.X,p.Y);}
struct Block{SeoulPlaces::Model place=SeoulPlaces::Generic;double datum=0,top=0;int reported=0;P lo,hi;TArray<P> poly;TArray<int> ends;bool hip=false,overStreet=false;int districtModel=-1,special=0,usage=0;void* coffee=nullptr;bool coveredAccess=false;std::string id;};
struct Bytes{int i(){return 0;}};
struct Tile{TArray<Block> blocks;void clear(){}};
struct Entry{Tile Value;};struct TileMap:std::vector<Entry>{bool Contains(FIntPoint)const{return false;}Tile& FindChecked(FIntPoint){return at(0).Value;}void Empty(){}};
namespace SeoulHeights{struct Fix{int tx,ty,id;double cx,cy,before,after;int levels;};inline constexpr Fix fixes[]={{}};}
namespace Han{inline double surface(double){return 0;}}
struct City{
 bool priorSurvey=false,verifyGrade=false;TileMap tiles;
 double terrain(P p)const{return land.height(p.X,p.Y);}double publicLevel(P p)const{return terrain(p);}
 double boxRise(P,double)const{return 0;}bool build(FIntPoint){return false;}P yonseiGate()const{return P();}
#include "MetroPlaces.inl"
#include "MetroPlacesFront.inl"
#include "MetroSanctuary.inl"
#include "MetroVenues.inl"
#include "MetroVenueWalls.inl"
#include "MetroLandings.inl"
#include "MetroArena.inl"
#include "survey.inl"
};
static void write(const std::string& folder,const std::string& name,P origin,double datum,Builder& b){
 FILE* f=fopen((folder+"/"+name+".tris").c_str(),"wb");double o[3]={origin.X,datum,origin.Y};int n=Count;fwrite(o,8,3,f);fwrite(&n,4,1,f);size_t total=0;
 for(auto& p:b.parts){int k=int(p.size());total+=k;for(auto& v:p){v.p[0]=float(v.p[0]);}fwrite(&k,4,1,f);fwrite(p.data(),sizeof(Vertex),k,f);}fclose(f);printf("%s %zu triangles\n",name.c_str(),total/3);
}
int main(int argc,char** argv){
 FILE* f=fopen(argv[1],"r");std::string out=argv[2];if(!f)return 1;
 if(fscanf(f,"%lf %lf %lf %lf %d %d",&land.x0,&land.z0,&land.step,&land.baseline,&land.cols,&land.rows)!=6)return 2;
 land.v.resize(size_t(land.cols)*land.rows);for(auto& v:land.v)if(fscanf(f,"%lf",&v)!=1)return 3;
 City city;char id[64];double h;int levels,n;std::vector<Block> blocks;
 while(fscanf(f,"%63s %lf %d %d",id,&h,&levels,&n)==4){Block b;b.id=id;b.reported=levels;b.lo=P(1e9,1e9);b.hi=P(-1e9,-1e9);for(int i=0;i<n;i++){P p;if(fscanf(f,"%lf %lf",&p.X,&p.Y)!=2)return 4;b.poly.Add(p);b.lo=P(std::min(b.lo.X,p.X),std::min(b.lo.Y,p.Y));b.hi=P(std::max(b.hi.X,p.X),std::max(b.hi.Y,p.Y));}b.ends.Add(n);b.datum=city.terrain((b.lo+b.hi)*.5);b.top=b.datum+h;blocks.push_back(b);}
 const char* names[]={"","stimson","underwood","appenzeller","uplex","hyundai","engineering","church-annex","museum","kt-west","books","church"};
 for(auto& b:blocks){
  // Outlines were matched to the native record by position; the check fails loudly if either map changes.
  for(const auto& s:SeoulPlaces::sites)if(std::max({std::abs(b.lo.X-s.x0),std::abs(b.lo.Y-s.y0),std::abs(b.hi.X-s.x1),std::abs(b.hi.Y-s.y1)})<.03&&b.poly.Num()==s.n)b.place=s.model;
  if(b.place==SeoulPlaces::Generic){fprintf(stderr,"outline changed: %s\n",b.id.c_str());return 5;}
  double area=0;for(int j=0,k=b.poly.Num()-1;j<b.poly.Num();k=j++)area+=b.poly[k].X*b.poly[j].Y-b.poly[j].X*b.poly[k].Y;
  Builder m;const int n=b.poly.Num();
  if(b.place==SeoulPlaces::Church)city.sanctuary(m,b);else{
   city.hallRoof(m,b);
   for(int j=0,k=n-1;j<n;k=j++){P a=b.poly[k],d=b.poly[j];if((d-a).Size()<.02)continue;city.placeWall(m,b,a,d,city.terrain(a),city.terrain(d));}
   if(b.place==SeoulPlaces::Museum||b.place==SeoulPlaces::WestTower)city.plazaFronts(m,b.place==SeoulPlaces::Museum);
  }
  printf("area %.0f ",area/2);write(out,names[b.place],(b.lo+b.hi)*.5,b.datum,m);
 }
 auto place=[&](const char* name,P at,auto draw){Builder m;draw(m);write(out,name,at,city.terrain(at),m);};
 place("yonsei-gate",P(-3546,1508),[&](Builder& b){using namespace SeoulPlaces;city.gateCourt(b);});
 place("sinchon-square",P(-3550.4,1891.7),[&](Builder& b){city.sinchonPlaza(b);});
 for(const auto& r:SeoulVenues::sites){using namespace SeoulVenues;
  const char* caption[]={"magok","mangwon","yeouido","apgujeong","oksu","seoulforest","ttukseom","jamsil"};
  if(r.type==River){P at(r.x,r.y);place((std::string("ferry-")+caption[int(r.caption)-int(SeoulPlaces::Magok)]).c_str(),at,[&](Builder& b){city.drawVenue(b,r,city.terrain(at)+1.34,0);});}
  if(r.type==Climb)place("climbing",P(r.cx,r.cy),[&](Builder& b){city.drawVenue(b,r,city.venueBase(r),0);});
  if(r.type==Span)place("guil-station",P(r.cx,r.cy),[&](Builder& b){city.drawVenue(b,r,city.venueBase(r),0);});
  if(r.type==Stadium)place("stadium",P(r.cx,r.cy),[&](Builder& b){city.drawVenue(b,r,city.venueBase(r),0);});
 }
}

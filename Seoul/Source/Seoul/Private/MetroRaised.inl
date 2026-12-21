// A level-separated building is not a wall across the road below it.
// Preserve the original polygon and its triangulation. The openings are
// registered by tile, footprint index and dimensions in pilot_spans.py.
struct ElevatedShell{
 int vertices=0,kind=0;
 P lo,hi;
 double lower=0.,upper=0.;
};
TMap<FIntPoint,TMap<int,ElevatedShell>> raisedBuildings;
bool readRaisedBuildings(){
 Bytes file;
 if(!file.load(TEXT("PilotSpans.bin"))||file.i()!=0x314e5053)return false;
 const int count=file.i();
 if(count<1||count>20000||file.b.Num()!=8+44*count)return false;
 for(int j=0;j<count;j++){
  const int x=file.i(),y=file.i(),id=file.i();
  if(x< -60||x>60||y< -60||y>60||id<0||id>=20000)return false;
  auto& records=raisedBuildings.FindOrAdd(FIntPoint(x,y));
  if(records.Contains(id))return false;
  auto& item=records.Add(id);
  item.vertices=file.i();item.kind=file.i();
  item.lo=file.point();item.hi=file.point();
  item.lower=file.f();item.upper=file.f();
  if(item.vertices<3||item.vertices>=20000||(item.kind!=1&&item.kind!=2&&item.kind!=4&&item.kind!=7&&item.kind!=100)||
     item.lo.ContainsNaN()||item.hi.ContainsNaN()||
     !(item.lo.X<item.hi.X&&item.lo.Y<item.hi.Y&&item.lower>=4.&&
       item.upper>=item.lower+1.64&&item.upper<250.))return false;
 }
 return file.n==file.b.Num();
}
bool buildRaisedShell(Builder& mesh,Block& site,const ElevatedShell& shell,Bytes& file,int amount){
 if(site.poly.Num()!=shell.vertices||site.ends.Num()!=1||site.ends[0]!=shell.vertices||
    (shell.lo-site.lo).GetAbsMax()>.026||(shell.hi-site.hi).GetAbsMax()>.026||
    FMath::Abs((site.top-site.datum)-shell.upper)>.021)return false;
 // Non-rail spans use kind 1. The national rail platform at Jungnang
 // has a separate shell code so it never takes a local subway line band.
 const bool railHall=shell.kind!=1;
 const uint32 lineBand=shell.kind==100?0x72b9a7:shell.kind==4?0x1887c4:shell.kind==7?0x747923:0x029457;
 const double bottom=site.datum+shell.lower;
 const double depth=site.top-bottom;
 // The underside replaces the solid ground-floor facade. Do not invent
 // columns at street level. The railway has its own crossheads and piers.
 for(int j=0;j<amount;j+=3){
  int a=file.i(),b=file.i(),c=file.i();
  if(!site.poly.IsValidIndex(a)||!site.poly.IsValidIndex(b)||!site.poly.IsValidIndex(c))return false;
  P p=site.poly[a],q=site.poly[b],r=site.poly[c];
  mesh.ink(railHall?0x898e91:0xa4abae);
  mesh.tri(RoofSkin,pos(p,site.top),pos(q,site.top),pos(r,site.top));
  if(cross(q-p,r-p)>0.)Swap(q,r);
  mesh.ink(0x838586);
  mesh.face(Heritage,pos(p,bottom),pos(q,bottom),pos(r,bottom),pos(r,bottom),
            P(0,0),P(1,1),true);
 }
 // Follow each measured edge. The sill and jambs sit outside the panes
 // so that the overhead windows read from the street at grazing angles.
 const int count=site.poly.Num();
 for(int j=0,k=count-1;j<count;k=j++){
  const P delta=site.poly[j]-site.poly[k];
  const double length=delta.Size();
  if(length<.03)continue;
  const P dir=delta/length;
  const P centre=(site.poly[j]+site.poly[k])*.5;
  auto sill=[&](uint32 tint,double z,double w,double h){
   mesh.ink(tint);mesh.beam(Heritage,centre,dir,bottom+z,length+.025,w,h);
  };
  const double apron=railHall?.83:.67;
  const double glassHeight=depth-apron-.42;
  sill(railHall?0x7a8182:0x929696,0.,.3,apron);
  sill(0x414a4c,0.,.37,.125);
  sill(0xc4c6c1,apron-.11,.355,.12);
  sill(0xb6bab9,depth-.42,.30,.42);
  sill(0x505859,depth-.08,.36,.12);
  if(railHall)sill(lineBand,.32,.34,.18);
  mesh.color=FColor::White;
  mesh.beam(Glass,centre,dir,bottom+apron,length+.011,.103,glassHeight);
  const int bays=FMath::Max(1,FMath::RoundToInt(length/(railHall?1.66:1.35)));
  for(int i=0;i<=bays;i++){
   P foot=site.poly[k]+delta*(double(i)/bays);
   bool column=i%4==0||i==bays;
   mesh.ink(column?0x7c8689:0x484f53);
   mesh.beam(Heritage,foot,dir,bottom+apron,column?.112:.058,column?.25:.17,glassHeight);
  }
  if(glassHeight>1.25)sill(0x596267,apron+.7*glassHeight,.156,.06);
 }
 site.overStreet=true;
 mesh.color=FColor::White;
 return true;
}


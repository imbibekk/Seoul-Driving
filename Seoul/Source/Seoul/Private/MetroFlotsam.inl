// Keep positions on the actual outside strip of the triangulated street mesh.
// Only a candidate list is retained per tile. Clusters follow the street detail stream.
 int foundScraps=0;
 void curbSites(Tile& tile,const Builder& b){
  if(baselineLight)return;
  const auto& vertices=b.parts[Boulevard].ProcVertexBuffer;
  for(int i=0;i+3<vertices.Num();i+=4){
   auto& a=vertices[i];auto& c=vertices[i+2];double w=a.UV1.X*.5;
   if(w<1.85||a.UV2.X<=1.3||a.UV2.Y-a.UV2.X<2.8)continue;
   for(int side=0;side<2;side++){
    if(side?c.UV0.Y<w-.01:a.UV0.Y>-.99*w)continue;
    V x=vertices[i+(side?3:0)].Position*.01+b.base;
    V y=vertices[i+(side?2:1)].Position*.01+b.base;
    V inward=(side?vertices[i+1].Position-c.Position:vertices[i+3].Position-a.Position).GetSafeNormal();
    double len=(x-y).Size();if(len<1.6)continue;
    uint32 seed=uint32(FMath::RoundToInt(x.X*39.))*2654435761u^uint32(FMath::RoundToInt(x.Y*21.))*2246822519u;
    if(seed%13>3)continue;
    double along=.3+((seed>>9)&255)*.0015;
    V location=FMath::Lerp(x,y,along)+inward*(.13+.001*((seed>>17)&127));
    tile.curb.Add({location,(y-x).GetSafeNormal(),seed});
   }
  }
 }
 void scraps(Builder& b,const Tile& tile,P p){
  for(const auto& cluster:tile.curb){
   V o=cluster.q;P at(o.X,o.Y);
   if((at-p).SizeSquared()>91.*91.||soundBlock(at))continue;
   V along=cluster.u,across=V::UpVector^along;
   uint32 state=cluster.seed;
   auto unit=[&](){state=state*1664525u+1013904223u;return (state>>8)/16777216.;};
   bool canopy=false;
   for(const auto& tree:tile.boughs)if((tree.at-at).SizeSquared()<36.){canopy=true;break;}
   for(int j=0;j<(canopy?9:4);j++){
    double angle=unit()*PI*2.;
    V u=along*cos(angle)+across*sin(angle),v=across*cos(angle)-along*sin(angle);
    V centre=o+along*((unit()-.5)*.79)+across*((unit()-.5)*.14)+V(0,0,.008);
    bool paper=j==0&&cluster.seed%5==0;
    double length=paper?.068:canopy?.046:.017;
    double width=length*(.31+unit()*.29);
    u*=length;v*=width;
    b.ink(paper?0xbebbad:canopy?(j%2?0x846139:0x614628):(j%2?0x404041:0x675c4f));
    V ridge=V(0,0,.004+unit()*.009);
    b.face(Heritage,centre-u+ridge,centre+u+ridge,centre+u*.68+v,centre-u*.81+v,P(0,0),P(1,1),false,true);
    b.face(Heritage,centre-u*.52-v,centre+u*.63-v,centre+u+ridge,centre-u+ridge,P(0,0),P(1,1),false,true);
    ++foundScraps;
   }
  }
  b.color=FColor::White;
 }

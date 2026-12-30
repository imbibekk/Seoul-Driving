// Where a surveyed paved bank and the water polygon overlap, use the
// uppermost surface in the one-metre field. Require *both* an existing
// road texel and the exact road footprint. This cannot pave a parallel
// path, open a bridge approach or fill the channel between two streets.
// See Reference/Pilot/Grounding/Stream banks.csv for the site reviews.
bool bankPavement(const P& origin,Bytes& field)const{
 struct Segment{int link;uint64 way;int a,b;double width;};
 static constexpr Segment banks[]={
  {42230,250002679ULL,19702,19703,6.40},
  {87443,237899605ULL,42129,42169,13.80},
  {87445,221323541ULL,42130,42131,5.76},
  {87457,221323541ULL,42136,42137,5.76},
  {87459,221323541ULL,42137,42138,5.76},
  {87475,221323541ULL,42144,42145,5.76},
  {87477,221323541ULL,42145,42146,5.76},
  {87493,221323541ULL,42152,42153,5.76},
  {87495,221323541ULL,42153,42154,5.76},
  {87498,221323541ULL,42154,42904,5.76},
  {87527,237899605ULL,42168,42129,13.80},
  {87551,334288427ULL,42178,42179,6.40},
  {88941,463799250ULL,42909,43217,5.76},
  {89640,463799261ULL,43247,43248,5.76},
  {89748,880989982ULL,43301,43438,5.76},
  {113314,1214479783ULL,55085,55086,3.20},
  {118947,546735141ULL,57837,74053,9.60},
  {134030,1026960222ULL,65807,66627,9.60},
  {148999,481147651ULL,73318,74017,12.80},
  {149002,1054356602ULL,73320,73862,12.80},
  {149005,1054356602ULL,73321,74112,12.80},
  {149009,913050180ULL,73324,73337,12.80},
  {149020,1054356602ULL,73329,74115,12.80},
  {149036,913050180ULL,73337,74102,12.80},
  {149559,546735141ULL,73536,74057,9.60},
  {150380,1054356602ULL,73862,73329,12.80},
  {150669,481147651ULL,74017,74018,12.80},
  {150670,481147651ULL,74018,73321,12.80},
  {150707,546735141ULL,74053,74054,9.60},
  {150708,546735141ULL,74054,74055,9.60},
  {150709,546735141ULL,74055,74056,9.60},
  {150710,546735141ULL,74056,73536,9.60},
  {150778,913050180ULL,74102,74103,12.80},
  {150779,913050180ULL,74103,73318,12.80},
  {150788,1054356602ULL,74112,74113,12.80},
  {150789,1054356602ULL,74113,74114,12.80},
  {150790,1054356602ULL,74114,73320,12.80},
  {150791,1054356602ULL,74115,74116,12.80},
  {150792,1054356602ULL,74116,74117,12.80},
  {150793,1054356602ULL,74117,74118,12.80},
  {150794,1054356602ULL,74118,74119,12.80},
  {150795,1054356602ULL,74119,74120,12.80},
  {230105,1409452867ULL,112999,113338,12.80},
  {303583,1028466475ULL,151567,151922,23.40},
  {433648,357582109ULL,216207,216208,5.76},
  {433650,357582109ULL,216208,216209,5.76},
 };
 for(const auto& s:banks){
  if(s.link>=int(network.links.size()))return false;
  const auto& edge=network.links[s.link];
  if(edge.a!=s.a||edge.b!=s.b||edge.way!=s.way||
     FMath::Abs(edge.width-s.width)>.01||edge.flags&(2|32|64|128))return false;
  const P a=pt(network.nodes[s.a].p)-origin,b=pt(network.nodes[s.b].p)-origin;
  // Include the same border as the field renderer. A shared cell must
  // be identical in both neighbouring tiles for bilinear texture reads.
  const double halfWidth=.5*s.width;
  const int bankLeft=FMath::Max(-12,FMath::FloorToInt(FMath::Min(a.X,b.X)-halfWidth));
  const int bankRight=FMath::Min(1012,FMath::CeilToInt(FMath::Max(a.X,b.X)+halfWidth));
  const int bankTop=FMath::Max(-12,FMath::FloorToInt(FMath::Min(a.Y,b.Y)-halfWidth));
  const int bankBottom=FMath::Min(1012,FMath::CeilToInt(FMath::Max(a.Y,b.Y)+halfWidth));
  if(bankLeft>=bankRight||bankTop>=bankBottom)continue;
  const auto span=b-a;
  const double length2=span.SizeSquared();
  if(length2<.01)return false;
  for(int y=bankTop;y<bankBottom;++y)for(int x=bankLeft;x<bankRight;++x){
   uint8* texel=field.b.GetData()+4*((y+12)*1024+x+12);
   if(!texel[1]||texel[3]!=0)continue;
   const P d=P(x+.5,y+.5)-a;
   const double t=FMath::Clamp((d|span)/length2,0.,1.);
   if((d-span*t).SizeSquared()<=FMath::Square(halfWidth))texel[1]=0;
  }
 }
 return true;
}

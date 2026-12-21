// Public elevations are interpretations of the references in Architecture.json.
// Positions, widths, orientation, total height and above-ground storeys come from the city layers.
struct DistrictDesign{int wall,trim,accent,bay,glass,style;};
const DistrictDesign styles25[25]={
 {0x9b503b,0x41665b,0x8b432e,34,67,4}, // Dobong
 {0xcbad87,0xa3684c,0x71442f,38,64,2},
 {0xa39f98,0x4e5051,0x325063,39,58,2},
 {0x955341,0x423c3d,0x63382d,29,62,4},
 {0x497080,0xb9caca,0x195675,25,87,0},
 {0xd6d5cf,0xc4cbc6,0x884935,27,41,2},
 {0xe5aa37,0x245884,0x176453,39,48,2},
 {0xebeae4,0xd5d4d0,0x555350,32,49,2},
 {0xe3e3dc,0x6dacad,0x305880,42,67,2},
 {0xc2b7a5,0x63625e,0x523937,35,55,2},
 {0x894738,0xd6d2c4,0x583d33,45,40,4},
 {0x617482,0x9faeb0,0x233a4c,30,85,0},
 {0x34383a,0x303339,0x1f2528,29,50,1},
 {0x495462,0x52636e,0x30303a,38,88,0},
 {0xc4c7bb,0xbac1b4,0x236256,32,74,1},
 {0xc2bcb1,0xaea89c,0x893e5c,46,80,0},
 {0x414746,0x353937,0x21292b,30,82,0},
 {0x42796c,0xe0dfd5,0x29584f,38,84,0},
 {0xb0aca4,0x95958f,0x584521,37,47,2},
 {0xb8babc,0x929c9e,0x395f55,34,58,1},
 {0x547889,0xaab9c3,0x17374b,29,89,0},
 {0xb5aea4,0x96897a,0x51483b,32,65,1},
 {0xa5aeb8,0xb6c4cc,0x415063,30,51,1},
 {0xb0928d,0xa66660,0x723e3e,45,44,2},
 {0xd4cfbe,0xcdc7be,0x354657,30,50,2}
};
void localDesign(Block& block,int id){
 auto& skin=block.skin;
 const auto& spec=styles25[id];
 skin.family=spec.style;skin.bay=spec.bay;skin.glass=spec.glass;skin.brick=spec.style==4;
 skin.r=spec.wall>>16;skin.g=(spec.wall>>8)&255;skin.b=spec.wall&255;
}
// Projected elements have no effect on the registered mass or floor count.
void localElevation(Builder& b,Block& block,Sign& s,int id){
 const auto& design=styles25[id];
 P p=s.p,u=s.axis,v(u.Y,-u.X);
 double L=s.width,z=terrain(p),height=block.top-z;
 int floors=FMath::Max(1,block.reported);
 double pitch=(block.top-block.datum)/floors;
 auto band=[&](int rgb,double x,double out,double low,double width,double thick,double high,int mat=Heritage){
  if(high<.006||width<.01)return;
  b.ink(rgb);b.beam(mat,p+u*x+v*out,u,z+low,width,thick,high);
 };
 int bays=FMath::Clamp(FMath::RoundToInt(L/(design.bay*.10)),2,36);
 double bay=L/bays;
 bool glazing=design.style==0;
 for(int i=0;i<=bays;i++){
  double x=(i-bays*.5)*bay;
  double low=terrain(p+u*x)-z-.15;
  double w=glazing?.093:.18;
  if(id==2||id==5||id==7||id==17)w=.36;
  if(id==15)w=.57;
  if(id==0||id==1||id==3||id==10)w=.11;
  if(id==24){
   const int tint[]={0x8d493e,0xd6b64c,0x3d7961,0x496781,0xce7247};
   band(tint[i%5],x,.196,3.14,.48,.34,height-3.14);
  }else if(id!=12&&id!=21&&id!=23){
   band(design.trim,x,.149,low,w,.285,height-low-.12,glazing?MetalTint:Heritage);
  }
  if(i==bays)break;
  x+=bay*.5;
  if(id==6)for(int level=1;level<floors;level++){
   double base=level*pitch;
   for(int k=0;k<4;k++)band(0x287d66,x,.45,base+.11+.196*k,bay,.059,.061,MetalTint);
  }
  if(id==14||id==17)for(int level=1;level<floors;level++){
   band(0x3c6863,x,.215,level*pitch+.31,bay-.33,.072,.57,MetalTint);
  }
  if(id==23)for(int level=1;level<floors;level++)
   band(i%2?0xc18d85:0x999793,x,.196,pitch*level-.81,bay-.055,.29,.934);
  if(id==5)band(0x945d48,x,.15,-.17,bay-.018,.27,1.01);
 }
 for(int level=1;level<=floors;level++){
  double high=block.datum-z+pitch*level;
  double panelH=(id==1||id==15||id==22)?.64:glazing?.155:.301;
  band(design.trim,0,.164,high-panelH,L+.04,.39,panelH);
  if(id==21||id==4||id==14||id==19||id==8){
   int n=id==21?4:1;
   for(int k=0;k<n;k++)band(design.trim,0,.445,high-.27-.174*k,L+.09,.67,.065,MetalTint);
  }
 }
 if(id==12){
  // Dark perforated sunscreen with a denser edge rail.
  for(double x=-L*.5;x<L*.5;x+=.194)band(0x2f3436,x,.271,5.1,.121,.235,height-5.1,MetalTint);
  for(double h=5.1;h<height;h+=.417)band(0x434b4f,0,.376,h,L,.066,.069,MetalTint);
 }
 if(id==0||id==3||id==7||id==15||id==19||id==22){
  int side=id==3?-1:1;
  double w=FMath::Min(L*.25,6.63),x=side*(L*.5-w*.53);
  band(0x345666,x,.28,1.1,w,.18,height-1.47,MetalTint);
  for(int j=0;j<=6;j++)band(0x838f91,x+w*(j/6.-.5),.437,1.1,.065,.135,height-1.48,MetalTint);
  for(int j=1;j<floors;j++)band(0x9ba5a6,x,.45,pitch*j,w,.12,.121,MetalTint);
 }
 if(id==0||id==5||id==19)band(id==0?0x355f51:design.trim,0,.388,height-.38,L+.08,.811,.401);
 if(id==10){
  // Faceted glass drum. Kept inside the small projection in front of the museum.
  for(int k=0;k<16;k++){
   auto drum=[&](int j){double angle=(j-8)*PI/24.;return p+u*(3.8*sin(angle))+v*(2.36*cos(angle)-.94);};
   P a=drum(k),d=drum(k+1);
   b.ink(0x385661);b.face(MetalTint,pos(a,z+.04),pos(d,z+.04),pos(d,z+height*.75),pos(a,z+height*.75));
   b.ink(0xc1c5bc);b.box(MetalTint,a,z,.066,.066,height*.75);
   for(int l=1;l<=3;l++)b.beam(MetalTint,(a+d)*.5,(d-a).GetSafeNormal(),z+height*.25*l,(d-a).Size(),.18,.157);
  }
 }
 if(id==23){
  double r=1.18,h=height-1.61;
  for(int k=0;k<48;k++){
   auto at=[&](int j,double radius){return pos(p+u*(sin(j*PI/24.)*radius)+v*.51,z+h+cos(j*PI/24.)*radius);};
   b.ink(0xf5e9d3);b.tri(Heritage,at(k,r),at(k+1,r),at(k,0));
   if(k%4==0)band(0x574741,sin(k*PI/24.),.54,h+cos(k*PI/24.),.072,.03,.109);
  }
  band(0x34383b,0,.56,h,.061,.045,.78);band(0x34383b,.29,.57,h,.58,.046,.068);
 }
 // Centre the interpretation on the selected frontage. Keep observed entrances intact.
 double gate=FMath::Clamp(L*.25,3.3,9.2);
 if(!block.mappedDoor){
  int doors=gate>7.28?6:gate>4.1?4:2;
  int chassis=design.style==4?0x5c4a3d:(glazing?0x425259:0xaca99e);
  double trim=glazing?.124:design.style==4?.32:.241;
  // A layered reveal, threshold, mullions and safety bands. Do not add
  // a second door at addresses with a separate surveyed entrance.
  double threshold=FMath::Min(terrain(p+u*(gate*.51)),terrain(p-u*(gate*.51)))-z;
  for(double side:{-1.,1.}){
   double x=side*(gate+trim)*.5;
   band(design.trim,x,.442,FMath::Min(-.16,threshold-.17),trim,.526,3.9-FMath::Min(0.,threshold));
   band(chassis,x-side*trim*.375,.703,.08,.053,.051,3.485,MetalTint);
   band(0x675d51,x,.443,-.18,trim+.021,.559,.39,MetalTint);
  }
  band(chassis,0,.484,3.45,gate,.328,.174,MetalTint);
  band(0xcfc9b5,0,.54,-.21,gate+trim*2.,.77,.344);
  band(0x857b70,0,.69,.134,gate+.16,.46,.016);
  band(0x323837,0,.696,.15,FMath::Min(gate-.18,3.2),.441,.011,MetalTint);
  band(0x2c424b,0,.385,-.12,gate,.29,3.63,MetalTint);
  // Recessed glass panes with individually framed leaves and a lit header.
  for(int k=0;k<doors;k++){
   P a=p+u*(gate*(double(k)/doors-.5)+.049)+v*.547,d=a+u*(gate/doors-.098);
   b.ink(id==17||id==14?0x749b92:0x8a9fa8);
   b.face(AtriumPane,pos(a,z+.175),pos(d,z+.175),pos(d,z+2.69),pos(a,z+2.69));
   b.face(AtriumPane,pos(a,z+2.831),pos(d,z+2.831),pos(d,z+3.42),pos(a,z+3.42));
  }
  for(int k=0;k<doors;k++){
   double x=gate*((k+.5)/doors-.5);
   band(0xcaccc7,x,.565,1.105,gate/doors-.085,.024,.093,MetalTint);
   band(design.accent,x,.569,1.229,gate/doors-.085,.026,.023,MetalTint);
   band(0x89999e,x,.567,2.53,gate/doors-.085,.034,.039,MetalTint);
   if(k==0||k==doors-1){
    band(0xbdb6aa,x,.581,1.372,.288,.043,.401);
    band(0x415964,x,.607,1.687,.254,.017,.069);
    for(int n=0;n<4;n++)band(0x817764,x-.015,.607,1.43+n*.046,.218,.016,.022);
   }
  }
  band(0x262f36,0,.627,2.738,.408,.117,.122,MetalTint);
  band(0x617a88,0,.693,2.76,.147,.027,.068,MetalTint);
  band(0xb2b4ad,0,.566,.14,gate,.047,.157,MetalTint);
  for(int k=0;k<=doors;k++)band(0x9ca19e,gate*(double(k)/doors-.5),.559,.03,.085,.109,3.49,MetalTint);
  for(double j:{-1.,1.}){
   band(0xd1c2ae,.137*j,.661,.872,.044,.051,1.04,MetalTint);
   for(double y:{.945,1.826})band(chassis,.137*j,.6,y,.065,.128,.051,MetalTint);
  }
  band(0x949994,0,.536,2.74,gate,.172,.124,MetalTint);
  band(0xb8aea0,0,.414,threshold-.325,gate+.48,.847,.421-threshold);
 }
 // Public-facing short names distinguish the building registry from current public signage.
 const TCHAR* displayName=id==11?TEXT("광진문화예술회관"):id==12?TEXT("서울문화재단 대학로센터"):
   id==15?TEXT("마포중앙도서관"):id==16?TEXT("노원구민의전당"):id==20?TEXT("소월아트홀"):nullptr;
 if(displayName){
  static const int symbols[]={32,0,44288,135,44305,138,44396,145,45432,312,45800,366,45817,373,45824,376,46020,405,47196,570,47560,627,47928,687,48124,712,49436,899,49468,912,49548,927,49696,952,50500,1058,50521,1070,50696,1125,50872,1166,50896,1174,50900,1175,51032,1213,51116,1241,51204,1256,51473,1300,51652,1318,53552,1564,53944,1607,54252,1660,54617,1699,54848,1744,54868,1750,54924,1757};
  s.ids.Reset();
  for(const TCHAR* c=displayName;*c;c++){
   for(int j=0;j+1<int(UE_ARRAY_COUNT(symbols));j+=2)if(*c==symbols[j]){s.ids.Add(symbols[j+1]);break;}
  }
 }
 int n=s.ids.Num();double h=FMath::Min(id==0||id==6||id==9?.69:1.29,FMath::Max(.78,L/(n+3)*.65));
 double w=FMath::Min(L*.77,h*(n+1.29)),top=FMath::Min(height-h-.71,4.07);
 double awning=FMath::Min(L*.9,FMath::Max(gate+1.64,w+1.82));
 double span=id==11||id==13?2.17:id==0||id==6||id==8?1.74:1.24;
 band(id==0?0x865e40:id==19?0x487668:design.trim,0,span*.51,top-.365,awning,span,.282,MetalTint);
 for(int j=0;j<9;j++)band(0xadaeaa,awning*(j*.125-.5),span*.5,top-.426,.052,span,.065,MetalTint);
 for(int k=-2;k<=2;k++){
  band(0x313f48,k*awning*.182,span*.794,top-.446,.308,.254,.044,MetalTint);
  band(0xffedc6,k*awning*.182,span*.795,top-.461,.237,.184,.019,Light);
 }
 if(id==10){
  band(0x553627,0,1.53,top-.12,w+.32,.243,h+.33,MetalTint);
  words(b,s,p+v*1.674,u,z+top+.05,w-.12,h,0xf5e9d7);
  b.color=FColor::White;return;
 }
 double fascia=span-.332;
 for(double x:{-.421,.421})band(0x435153,x*w,fascia*.5,top+.22,.098,fascia,.083,MetalTint);
 band(id==18?0xe5bb3d:design.accent,0,fascia,top-.112,w+.12,.354,h+.342);
 if(id==9||id==6){
  int tint[]={0xffc746,0xff8560,0x79cbbb,0xf6f2e6};
  for(int j=0;j<n;j++){b.ink(tint[j%4]);letter(b,p+v*(fascia+.204)+u*(((n-1)*.5-j)*w/(n+1)),u,z+top+.105,w/(n+1),h,s.ids[j]);}
 }else words(b,s,p+v*(fascia+.205),u,z+top+.09,w-.21,h,id==18?0x27363a:id==21?0xe8c680:0xfff7ea);
 b.color=FColor::White;
}

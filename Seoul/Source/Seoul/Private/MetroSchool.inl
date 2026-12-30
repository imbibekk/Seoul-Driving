// Bukahyeon and Dobong. See Reference/Pilot/Grounding/School streets.csv.
// Only the four observed bars change colour. In Dobong the zebra is white,
// flanked by two striped aprons. Keep all footprints, stop rules and links.
static bool yellowBuk(P centre,int pin,FIntPoint key){
 if(key!=FIntPoint(-3,1))return false;
 switch(pin){
  case 75:return (centre-P(-2130.236,1697.475)).Size()<.025;
  case 80:return (centre-P(-2209.040,1750.924)).Size()<.025;
  case 82:return (centre-P(-2110.780,1685.544)).Size()<.025;
  case 84:return (centre-P(-2075.954,1662.995)).Size()<.025;
  default:return false;
 }
}
// A small set of narrow brush strokes, in the plane of the road. The upper
// text faces the driver in that lane. All sizes are modelling choices.
template<class Quad>
static void schoolWord(bool first,Quad&& draw){
 const int count=first?3:4;
 for(int i=0;i<count;++i){
  auto at=[&](double x,double y){return P((i+.05+.90*x)/count-.5,.5-y);};
  auto bar=[&](double x,double y,double w,double h){
   draw(at(x,y+h),at(x+w,y+h),at(x+w,y),at(x,y));
  };
  auto loop=[&](double x,double y,double w,double h){
   auto arc=[&](int j,bool inside){
    const double a=UE_TWO_PI*j/16.;
    return at(x+(w-(inside?.131:0.))*cos(a),y+(h-(inside?.078:0.))*sin(a));
   };
   for(int k=0;k<16;++k)draw(arc(k,false),arc(k+1,false),arc(k+1,true),arc(k,true));
  };
  if(first){
   if(i==1){ // 린
    bar(.06,.04,.49,.079);bar(.421,.119,.129,.139);bar(.06,.258,.49,.076);
    bar(.06,.334,.13,.141);bar(.06,.475,.535,.076);bar(.748,.013,.143,.681);
    bar(.159,.638,.137,.265);bar(.159,.903,.77,.077);
   }else{ // 어, 이
    loop(.317,.453,.301,.336);
    bar(.797,.017,.136,.961);
    if(!i)bar(.616,.387,.181,.079);
   }
  }else if(i<2){ // 보, 호
   if(i==0){
    bar(.138,.052,.14,.475);bar(.727,.052,.14,.475);
    bar(.278,.238,.449,.078);bar(.138,.527,.729,.082);
   }else{
    bar(.309,.035,.38,.071);bar(.069,.178,.85,.078);
    loop(.494,.481,.323,.194);
   }
   bar(.42,i?.675:.609,.147,i?.14:.206);bar(.026,.815,.94,.087);
  }else if(i==2){ // 구
   bar(.117,.081,.738,.083);bar(.714,.164,.141,.315);
   bar(.021,.502,.955,.081);bar(.428,.583,.143,.408);
  }else{ // 역
   loop(.291,.306,.274,.249);
   bar(.557,.168,.24,.071);bar(.557,.369,.24,.071);
   bar(.797,.009,.141,.59);bar(.162,.657,.776,.077);bar(.797,.734,.141,.257);
  }
 }
}
// The two observed rail segments follow the actual kerbs. Close the end
// post on each visible run and leave openings at intersecting paths.
void schoolRails(Builder& b,P p){
 const P corner(-2167.64,1715.84),next(-2121.06,1689.79);
 if(!seatPins()||(p-(corner+next)*.5).SizeSquared()>196.*196.)return;
 const P u=(next-corner).GetSafeNormal(),v(-u.Y,u.X);
 auto height=[&](P at){return FMath::Max(pavementLevel(at),terrain(at)+.107);};
 const int beforeRails=approachEdges.Num();
 for(int side:{-1,1}){
  auto point=[&](int i){return corner+u*(i*2.124)+v*(side*7.217);};
  const int start=side<0?1:0,last=side<0?12:24;
  auto clear=[&](int i){
   if(i>=last)return false;
   for(int j=0;j<=4;++j)if(!approachClear(FMath::Lerp(point(i),point(i+1),.25*j),u,.092,false))return false;
   return true;
  };
  bool use=clear(start);
  for(int i=start;i<last;++i){
   const bool following=clear(i+1);
   if(use){
    const P a=point(i),e=point(i+1);
    localRail(b,Detail::tube2,pos(a,height(a)),pos(e,height(e)),u,!following,i);
    approachEdges.Add({a,e,.092});
   }
   use=following;
  }
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("StreetPortraits")))
  UE_LOG(LogTemp,Display,TEXT("SCHOOL_GUARD segments=%d"),approachEdges.Num()-beforeRails);
}
bool fitSchoolPaint(FIntPoint key,const DistrictTile& layer,Builder& b,TArray<ZebraGroup>& groups){
 const bool buk=key==FIntPoint(-3,1);
 if(!seatPins()||(!buk&&key!=FIntPoint(5,-12)))return true;
 const int white=b.parts[Paint].ProcVertexBuffer.Num(),amber=b.parts[Gold].ProcVertexBuffer.Num();
 // Construct the strip here. finishStripes fits every corner to the
 // actual driving surface, including the pitch on the school hill.
 auto plate=[&](int mat,P a,P e,P c,P d){
  auto lift=[&](P point){return pos(point,terrain(point)+.137);};
  b.face(mat,lift(a),lift(e),lift(c),lift(d),P(0.,0.),P(1.,1.),false,true);
 };
 auto cushion=[&](P centre,P along,double length,double width,int bands){
  const P v(-along.Y,along.X);
  for(int i=0;i<bands;i++)for(int j=0;j<4;j++){
   auto q=[&](int l,int r){return centre+along*(length*(l*.25-.5))+v*(width*(double(r)/bands-.5));};
   plate(i%2?Paint:Gold,q(j,i),q(j+1,i),q(j+1,i+1),q(j,i+1));
  }
 };
 if(buk){
  int schoolPins=0;
  for(int id:{75,80,82,84})if(auto* m=layer.marks.Find(id)){
   if(yellowBuk(m->p,id,key)&&m->length>10.&&m->length<15.)++schoolPins;
  }
  if(schoolPins!=4)return false;
  // Projected nodes on OSM way 463988047, between two marked crosswalks.
  const P corner(-2167.64,1715.84), next(-2121.06,1689.79);
  const P u=(next-corner).GetSafeNormal(),v(-u.Y,u.X);
  cushion(corner+u*7.4,u,3.72,12.85,31);
  for(double side:{-1.,1.}){
   for(int lane=0;lane<2;++lane){
    const double across=side*(lane?4.96:1.72);
    if(side<0.){
     for(int row=0;row<2;++row){
      const P centre=corner+u*(24.9-5.06*row)+v*across;
      auto world=[&](P p){return centre+(v*(p.X*2.31)+u*(p.Y*3.47))*side;};
      schoolWord(!row,[&](P a,P e,P c,P d){plate(Paint,world(a),world(e),world(c),world(d));});
     }
    }
    // Hollow diamonds upstream of the striped apron.
    const P centre=corner+u*(side<0.?13.97:1.82)+v*across;
    const P ends[]={u*1.76,v*.67,-u*1.76,-v*.67};
    for(int i=0;i<4;++i){
     P x=ends[i],y=ends[(i+1)%4];
     plate(Paint,centre+x,centre+y,centre+y*.724,centre+x*.724);
    }
   }
  }
 }else{
  // Dobong-ro 169na-gil. The white centre belongs to city register 06-0000017698.
  const auto* m=layer.marks.Find(24);
  if(!m||(m->p-P(5872.545,-11754.681)).Size()>.02||FMath::Abs(m->length-6.4)>.02)return false;
  const P dir(-m->u.Y,m->u.X);
  for(double s:{-1.,1.})cushion(m->p+dir*(s*(m->width*.5+1.415)),dir,2.776,6.13,15);
 }
 for(int mat:{int(Paint),int(Gold)}){
  const int start=mat==Paint?white:amber;
  const int count=b.parts[mat].ProcVertexBuffer.Num()-start;
  if(count<=0)return false;
  groups.Add({-2,mat,start,count,P::ZeroVector,false,key,-1});
 }
 return true;
}

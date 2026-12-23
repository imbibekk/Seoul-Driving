// The museum and KT West fronts, from drawSurvey in the native MetroSurvey.inl. That function also reads a survey file and
// draws the whole plaza, so these two parts are copied here rather than included.
void plazaFronts(Builder& b,bool museum){
 auto type=[&](int id,P p,P u,double width,double h,double z,double u0,double u1){
  b.color=FColor::White;P a=p-u*width*.5,d=p+u*width*.5;
  b.face(GwangText,pos(a,z),pos(d,z),pos(d,z+h),pos(a,z+h),P(u0,(id+.996)/8.),P(u1,(id+.004)/8.));};
 if(museum){
  b.ink(0x343b40);b.beam(Heritage,P(59.04,7.9),P(.0126,.99992),23.,37.,.36,4.7);
  type(4,P(58.71,7.9),P(.0126,.99992),36.4,4.43,23.14,.014,.986);
  for(int i=0;i<181;i++){double y=-20.85+i*.326;P p(58.965+.01256*(y+21.23),y);b.ink(i%5==1?0x9daeb3:i%3?0xb9c5c7:0xa7b8ba);
   if(i<48||i>90)b.beam(Heritage,p,P(.01256,.99992),5.4,.311,.13,14.58);b.beam(Heritage,p,P(.01256,.99992),20.1,.311,.13,12.51);}
  for(int j=0;j<9;j++){b.ink(0x989b99);b.box(Heritage,P(57.3,6.5*j-18),.09,.51,.53,5.37);}
  b.ink(0xc6cbc6);b.beam(Heritage,P(57.3,8.3),P(.01256,.99992),5.13,59.7,4.2,.49);return;
 }
 auto display=[&](P a,P d,P e,P f){P pathPts[]={a,d,e,f};double along=0.;
  for(int j=0;j<3;j++){P start=pathPts[j],end=pathPts[j+1],u=(end-start).GetSafeNormal(),outward(-u.Y,u.X);double len=(end-start).Size();
   b.ink(0x282c31);b.beam(Heritage,(start+end)*.5,u,12.03,len+.15,.26,19.64);b.ink(0xb1b9bc);b.beam(MetalTint,(start+end)*.5,u,31.81,len+.17,1.1,.29);
   start+=outward*.158-u*.07;end+=outward*.158+u*.07;b.color=FColor::White;
   b.face(GwangSky,pos(start,12.25),pos(end,12.25),pos(end,31.45),pos(start,31.45),P(along/46.1,1),P((along+len)/46.1,0));along+=len;}};
 P start(58.,210.),corner(59.28,247.43),side(64.31,251.27),finish(92.,250.76);double faceLen=46.1-(corner-side).Size()-11.;
 display(corner+(start-corner).GetSafeNormal()*faceLen,corner,side,side+(finish-side).GetSafeNormal()*11.);
 P nose(57.79,163.93),edge(62.35,160.43);display(edge+P(10.998,-.195),edge,nose,nose+P(.01745,.999848)*(35.1-(edge-nose).Size()));
 for(int k=0;k<=58;k++){double y=164.12+83.08*k/58.;P point(58.21+(y-164.12)*.01745-.164,y);bool centreZone=y>194.&&y<217.;
  b.ink(centreZone?0x78888e:k%4==1?0xbec8ca:0x9aa3a6);b.box(MetalTint,point,centreZone?1.:32.1,centreZone?.19:.39,k%4==1?.19:.092,centreZone?68.8:37.7);
  if(!centreZone)b.box(MetalTint,point,.14,.19,.093,11.87);}
 for(int k=0;k<4;k++){b.ink(0x93a5ab);b.box(MetalTint,P(58.11,205.72),4.6+.18*k,3.95-.55*k,17.4,.177);}
}

// End section screens reviewed in Grounding/Rail views.csv.
// The drawings give locations and colours. Dimensions are estimates.
template<class Strip,class Beam>
void trackEdge(const Track& r,int line,double a,double d,const Strip& box,const Beam& local){
 const double s=(a+d)*.5;
 const bool forward=s>r.join[1];
 const double from=forward?s-r.join[1]:r.join[0]-s;
 const double to=forward?r.arc.Last()-s:s-r.arc[0];
 const bool campus=line==0&&forward;
 const double level=r.at(s).Z-terrain(r.groundAt(s));
 auto panel=[&](double off,double z,double w,double h,uint32 c){
  box(a,d,off,z,w,h,c,Heritage);
 };
 // The campus has its own station walls and a roof over both tracks.
 if(campus&&to<188.)return;
 const bool approach=level<=3.7;
 const bool steel=(line==1&&forward&&from>106.&&from<336.)||
                  (line==2&&!forward&&from>69.&&from<163.);
 const bool dark=line==2&&forward;
 const double height=dark?4.35:line==2?3.74:campus?2.76:line?2.34:2.08;
 const uint32 post=dark?0x8b8d8c:0x747d80;
 for(int side:{-1,1}){
  // Once the viaduct becomes a retaining wall, backfill only within
  // its clear footprint. Use a downward skirt to meet sloping ground.
  if(approach){
   panel(side*4.48,-6.5,.55,6.12,0x9b9991);
   local(s,side*4.757,-4.,.065,.035,3.57,0x666b67,Heritage);
   panel(side*4.73,-.75,.25,.32,0x777874);
  }else{
   panel(side*4.75,-.58,.3,.12,0x7b7c73);
   if(steel){
    panel(side*3.64,-1.98,.54,.25,0x586768);
    panel(side*2.32,-2.04,.66,.32,0x66767b);
   }
   local(a,side*4.18,-1.73,.14,.15,1.3,0x676e6b,Heritage);
  }
  const bool screen=(line>0||campus||from<98.);
  if(!screen)continue;
  const uint32 shade=dark?0x474a49:campus?0xbdb8ab:line==2?0x88999e:0xb4bab5;
  const double y=side*4.95;
  panel(y,.47,.142,height-.48,shade);
  panel(y,height,.215,.088,post);
  const int ribs=FMath::Max(2,int(height/.38));
  for(int j=1;j<ribs;j++)
   panel(y,.43+j*(height-.43)/ribs,.156,.032,dark?0x2d3536:0x8f9693);
  for(double station:{a,s})local(station,y,.43,.127,.27,height-.29,post,Heritage);
  if(line==1&&forward){
   panel(y,1.52,.16,.31,0x9ba99f);
   if(from<270.)panel(y,.98,.16,.32,0x90a09f);
  }
 }
 if(to>28.)return;
 // A short covered throat closes the sightline at the transition to
 // the unmapped bore. No extra drivable road or station is implied.
 for(double y:{-4.92,4.92}){
  panel(y,-.36,.42,7.42,0x989994);
  panel(y*1.046,.35,.12,1.22,0x747771);
  panel(y*1.042,2.44,.1,2.39,0x555c60);
  for(int k=0;k<10;k++)panel(y*1.056,2.59+k*.231,.113,.046,0x959ea1);
  for(double column:{a,s}){
   local(column,y*1.06,.08,.117,.11,6.6,0x828580,MetalTint);
   local(column,y*1.058,6.4,.214,.21,.34,0x686b69,Heritage);
  }
  local(s,y,-.42,.34,.61,7.04,0x686e6f,Heritage);
  panel(y*.948,3.8,.104,.073,0xefeacd);
 }
 panel(0.,6.62,10.34,.63,0x989c97);
 for(double side:{-1.,1.}){
  panel(5.21*side,6.82,.21,.52,0x515b5d);
  panel(5.3*side,7.21,.14,.14,0xa1acaa);
  for(int k=0;k<4;k++)panel((.65+k*1.21)*side,7.247,.041,.068,0x747b7c);
 }
 panel(0.,6.52,9.65,.091,0x555d60);
 if(to<3.01){
  local(s,0,-.28,.48,9.81,7.04,0x11191b,Heritage);
  local(s,0,-5.16,.62,10.22,4.89,0x777c76,Heritage);
 }
}

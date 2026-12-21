// Included inside SeoulPilot::Rules. The vehicle has to pass the measured
// approach AND exit on its chosen path. Nearby roads, the opposite direction
// and paths ending at the junction do not inherit this instruction.
void applyGuidance(const Network& net,const std::vector<SeoulRoads::Sample>& samples,
                   double step,std::vector<XY>& points)const{
 int n=int(samples.size())-1,claimed=-1;
 if(n<25||step<.1)return;
 auto ease=[](double t){
  t=std::clamp(t,0.,1.);return t*t*(3.-2.*t);
 };
 struct Gate{double s=0;XY shift;};
 // Allow the label to change before the actual centre passes the cut.
 // Displacement is relative to the fitted path, not a guessed lane width.
 auto locate=[&](int index,int id,XY target,Gate& gate){
  XY u=net.dir(id);
  int last=index;while(last<n&&samples[last+1].id==id)++last;
  double best=1.e9;
  for(int i=std::max(0,index-4);i<=std::min(n-1,last+4);i++){
   XY a=points[i],v=points[i+1]-a;
   double forward=v.dot(u);
   if(forward<=.1||forward*forward<.91*v.size2())continue;
   double f=(target-a).dot(u)/forward;
   if(f<0.||f>1.)continue;
   auto shift=target-(a+v*f);
   if(shift.size2()>=best)continue;
   best=shift.size2();gate={(i+f)*step,shift};
  }
  if(best<.025)gate.shift={};
  return best<=3.85*3.85;
 };
 auto fit=[&](int row,XY point){
  // Only road links on this path can support the proposed shift.
  double room=-1.e6;
  int prior=-1;
  for(int i=std::max(0,row-7);i<=std::min(n,row+7);i++){
   int id=samples[i].id;
   if(id==prior)continue;
   prior=id;
   const auto& link=net.links[id];
   if(link.flags&(Network::gradedFlag|Network::coveredFlag|Network::busOnlyFlag|2))continue;
   XY delta=point-net.nodes[link.a].p,u=net.dir(id);
   double x=delta.dot(u),y=u.det(delta),high=link.width*.5-1.09;
   double low=(link.flags&8)?-high:1.04;
   room=std::max(room,std::min({x+.70,link.len+.70-x,high-y,y-low}));
  }
  return room;
 };
 std::vector<XY> proposal;
 for(int i=1;i<n;i++){
  int k=samples[i].id;
  if(k==samples[i-1].id)continue;
  auto found=guidance.find(k);
  if(found==guidance.end())continue;
  for(const auto& hint:found->second){
   Gate a,b;
   if(!locate(i,k,hint.approach,a))continue;
   int j=i+1;
   while(j<n&&j*step<a.s+165.&&samples[j].id!=hint.out)++j;
   if(j>=n||samples[j].id!=hint.out||!locate(j,hint.out,hint.exit,b))continue;
   double span=b.s-a.s;
   if(span<18.||span>160.||std::max(a.shift.size2(),b.shift.size2())<.36)continue;
   double pre=std::max(13.,a.shift.length()*10.5),post=std::max(13.,b.shift.length()*10.5);
   double start=a.s-pre-4.,finish=b.s+post+4.;
   int lo=int(std::floor(start/step)),hi=int(std::ceil(finish/step));
   if(lo<=claimed||lo<2||hi>n-2)continue;
   proposal.clear();
   for(int r=lo;r<=hi;r++){
    double s=r*step;
    double mix=ease((s-a.s-2.)/(span-4.));
    XY change=a.shift*((1.-mix)*ease((s-start)/pre))+b.shift*(mix*ease((finish-s)/post));
    auto proposed=points[r]+change;
    if(change.size2()>.0025){
     int id=samples[r].id;
     if(net.links[id].flags&(Network::gradedFlag|Network::coveredFlag|Network::busOnlyFlag|2))break;
     if(bands.count(id))break;
     double room=fit(r,proposed);
     if(room<0.&&room<fit(r,points[r])-.015)break;
     if(!proposal.empty()){
      XY original=points[r]-points[r-1],delta=proposed-proposal.back();
      if(delta.dot(original)<.67*original.size2()||delta.size2()>1.76*original.size2())break;
     }
    }
    proposal.push_back(proposed);
   }
   if(int(proposal.size())!=hi-lo+1)continue;
   std::copy(proposal.begin(),proposal.end(),points.begin()+lo);
   claimed=hi;
   break;
  }
 }
}

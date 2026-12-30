// Inside Rules. Precomputed free-space bands stay on this carriageway. Carry the
// lateral displacement through adjacent short edges so a curb does not cause a jump.
static double taper(double distance,double amount,double blend=0.){
 // A narrow passage with opposite corners needs time to return to
 // centre. A vehicle already changing lanes keeps the long lead-in.
 const double offset=blend>0.?0.:3.4;
 const double extent=std::max(blend>0.?blend:10.,std::abs(amount)*5.4);
 double x=std::clamp((distance-offset)/extent,0.,1.);
 return 1.-x*x*(3.-2.*x);
}
XY position(const Network& net,int id,double s)const{
 double d=0.;
 if(auto it=bands.find(id);it!=bands.end())for(auto& obstacle:it->second){
  double v=obstacle.delta*taper(std::max(obstacle.begin-s,s-obstacle.end),obstacle.delta,obstacle.blend);
  if(std::abs(v)>std::abs(d))d=v;
 }
 return net.laneAt(id,s)+net.dir(id).right()*d;
}
// A route extension can start in the middle of a constrained block.
// Use the same measured free band on both sides of a splice, including
// when the assigned nominal lane is valid outside the actual obstruction.
XY cruisePosition(const Network& net,int id,double s,unsigned lane)const{
 if(!lane||mergeRequired(id,lane))return position(net,id,s);
 const auto& nominal=net.laneAt(id,s,lane);
 const auto it=bands.find(id);if(it==bands.end())return nominal;
 double displacement=0.;
 for(const auto& band:it->second){
  double delta=band.delta+net.lateral(id)-net.lateral(id,lane);
  double d=delta*taper(std::max(band.begin-s,s-band.end),delta,band.blend);
  if(std::abs(d)>std::abs(displacement))displacement=d;
 }
 return nominal+net.dir(id).right()*displacement;
}
Path trace(const Network& net,const std::vector<int>& edges,double begin,double end,unsigned lane=0)const{
 Path base=net.trace(edges,begin,end,lane);
 if(base.length()<3.||base.track.size()<2)return base;
 int n=int(std::ceil(base.length()/1.35));
 double step=base.length()/n;
 std::vector<SeoulRoads::Sample> samples;samples.reserve(n+1);
 std::vector<double> adjust(n+1);
 std::vector<XY> axes(n+1);
 std::vector<double> merge;
 for(int j=0;j<=n;j++){
  auto p=base.at(j*step);samples.push_back(p);
  axes[j]=net.dir(p.id);
 }
 struct Arc{int a,b;XY u,v;double grip;int entry,exit;};
 std::vector<Arc> arcs;
 struct Offset{double at,amount;int a,b;};
 std::vector<Offset> offsets;
 int i=0;
 for(int k:edges){
  if(i>=int(base.track.size()))break;
  int last=i;
  while(last+1<int(base.track.size())&&base.track[last+1].id==k)++last;
  if(base.track[i].id!=k)continue;
  if(mergeRequired(k,lane)){
   if(merge.empty())merge.resize(n+1);
   double a=base.track[i].s,b=base.track[last].s;
   int l=std::max(0,int((a-45.)/step)),h=std::min(n,int((b+45.)/step)+1);
   for(int j=l;j<=h;j++){
    // Sustain the selected lane through a bend and all adjacent short
    // links. Don't apply a full lane shift on a narrower successor.
    double t=std::clamp((std::max(a-j*step,j*step-b)-6.)/38.,0.,1.);
    merge[j]=std::max(merge[j],1.-t*t*(3.-2.*t));
   }
  }
  auto it=bands.find(k);
  if(it!=bands.end()){
   XY u=net.dir(k);auto anchor=base.track[(i+last)/2];
   double offset=anchor.s-u.dot(anchor.p-net.nodes[net.links[k].a].p);
   for(const auto& band:it->second){
    double a=offset+band.begin,b=offset+band.end;
    double target=band.delta+net.lateral(k)-net.lateral(k,lane);
    double extent=4.+std::max(10.,std::abs(target)*5.4);
    int l=std::max(0,int((a-extent)/step)),h=std::min(n,int((b+extent)/step)+1);
    for(int j=l;j<=h;j++){
     // Do not continue a lane shift around a perpendicular corner.
     double dot=std::clamp(axes[j].dot(u),0.,1.);
     // A cruise lane number can denote a different lane on the next
     // street. Do not carry a full lane change past the end of that lane.
     double shift=target;
     if(lane&&samples[j].id!=k){
      int id=samples[j].id;
      double local=net.lateral(id)-net.lateral(id,lane);
      if(std::abs(local)<std::abs(target-band.delta))shift=local+band.delta;
     }
     double v=shift*taper(std::max(a-j*step,j*step-b),target,band.blend)*dot;
     if(std::abs(v)>std::abs(adjust[j]))adjust[j]=v;
    }
   }
  }
  if(last+1<int(base.track.size())&&!(net.links[k].flags&Network::gradedFlag)){
   int dest=base.track[last+1].id;
   XY u=net.dir(k),v=net.dir(dest);
   double angle=std::atan2(u.det(v),u.dot(v));
   if(!cornerFit.empty()&&cornerFit.count(pairId(k,dest)))
    offsets.push_back({base.track[last].s,0.,k,dest});
   else if(!cornerShift.empty()){
    auto slot=cornerShift.find(pairId(k,dest));
    if(slot!=cornerShift.end())offsets.push_back({base.track[last].s,slot->second,k,dest});
   }
   // A right turn across wide carriageways starts before the centre-line node.
   // Intersect the displaced lane tangents and construct a tangent arc there.
   // The outer roads themselves and their crossing points remain untouched.
   // Match Rules::turn exactly at the sharp end of its range. Rounding
   // acos(-.57) to 2.17 excluded a few legal, near-limit turns.
   if(angle>.57&&u.dot(v)>-.57&&net.links[k].b==net.links[dest].a&&
      !(net.links[dest].flags&Network::gradedFlag)){
    XY uEnd=net.laneAt(k,net.links[k].len,lane),vStart=net.laneAt(dest,0.,lane);
    XY crossPoint=uEnd+u*((vStart-uEnd).det(v)/u.det(v));
    double radius=std::clamp(4.65+.09*std::min(net.links[k].width,net.links[dest].width),5.2,7.);
    double reach=radius*std::tan(.5*angle),at=base.track[last].s;
    auto before=base.nearest(crossPoint-u*reach,std::max(0.,at-39.),at);
    auto after=base.nearest(crossPoint+v*reach,at,at+39.);
    int l=int(std::round(before.s/step)),h=int(std::round(after.s/step));
    // At a lane drop the centre of the outgoing through lane can move
    // by a full lane width before the turn is finished. Refit once using
    // the tangents actually available at the ends of the arc.
    if((before.score>3.||after.score>3.)&&h>l+5){
     XY u0=base.heading(before.s),v0=base.heading(after.s);
     double a0=std::atan2(u0.det(v0),u0.dot(v0));
     if(a0>.57&&u0.dot(v0)>-.57&&u0.dot(u)>.69&&v0.dot(v)>.69){
      XY p=base.at(before.s).p,q=base.at(after.s).p;
      XY junction=p+u0*((q-p).det(v0)/u0.det(v0));
      double length=radius*std::tan(a0*.5);
      auto prev=base.nearest(junction-u0*length,std::max(0.,at-39.),at);
      auto next=base.nearest(junction+v0*length,at,at+39.);
      if(prev.score+next.score<before.score+after.score&&(junction-crossPoint).length()<5.1){
       before=prev;after=next;u=u0;v=v0;angle=a0;
       l=int(std::round(before.s/step));h=int(std::round(after.s/step));
      }
     }
    }
    if(before.score<10.&&after.score<10.&&h>l+4&&l>=0&&h<=n&&
       (arcs.empty()||arcs.back().b<=l)&&base.heading(before.s).dot(u)>.74&&base.heading(after.s).dot(v)>.74)
     arcs.push_back({l,h,u,v,4.*radius*std::tan(angle*.25)/3.,k,dest});
   }
  }
  i=last+1;
 }
 if(!merge.empty())for(int j=0;j<=n;j++)if(merge[j]>0.){
  int id=samples[j].id;
  auto& link=net.links[id];
  double along=std::clamp((samples[j].p-net.nodes[link.a].p).dot(axes[j]),0.,link.len);
  // At a tapered tunnel mouth the local offsets are only a fraction of
  // a full lane. Apply the displacement of the two actual travel lines.
  double shift=axes[j].det(net.laneAt(id,along)-net.laneAt(id,along,lane))*merge[j];
  // An explicit avoidance band may require a line either side of the
  // default road centre. Preserve it wherever there is a tighter fit.
  if(std::abs(adjust[j])<.001)adjust[j]=shift;
  else if(shift*adjust[j]>0.&&std::abs(shift)>std::abs(adjust[j])&&!bands.count(id))adjust[j]=shift;
 }
 std::vector<XY> points(n+1);
 for(int j=0;j<=n;j++)points[j]=samples[j].p+axes[j].right()*adjust[j];
 points[0]=cruisePosition(net,edges.front(),begin,lane);
 points[n]=cruisePosition(net,edges.back(),end,lane);
 // Smooth the transition from the actual lane at spawn.
 XY mismatch=points.front()-(samples.front().p+axes.front().right()*adjust.front());
 for(int j=1;j<n&&j*step<12.;j++)points[j]=points[j]+mismatch*(1.-j*step/12.);
 for(const auto& arc:arcs){
  XY a=points[arc.a],d=points[arc.b];
  XY b=a+arc.u*arc.grip,c=d-arc.v*arc.grip;
  for(int j=arc.a+1;j<arc.b;j++){
   double t=double(j-arc.a)/(arc.b-arc.a),r=1.-t;
   points[j]=a*(r*r*r)+b*(3.*r*r*t)+c*(3.*r*t*t)+d*(t*t*t);
  }
 }
 // A car on an outer lane can cut across the corner even if the
 // primary lane is clear. Fit a smooth inward adjustment constrained by
 // the two adjoining directed roads. Keep endpoints, poles and curbs fixed.
 // On a bridge, the player's usual lane needs the same clearance as
 // ambient traffic. Both the wall and upper rail follow the inside edge.
 // Do not change ordinary surface turns or move a road to fit the car.
 for(const auto& arc:arcs){
  const auto& incoming=net.links[arc.entry];
  const auto& outgoing=net.links[arc.exit];
  if(!lane&&!((incoming.flags|outgoing.flags)&2))continue;
  XY across=(arc.u+arc.v).unit().right();
  auto room=[&](int id,XY u,XY q){
   const auto& road=net.links[id];XY d=q-net.nodes[road.a].p;
   double x=d.dot(u),y=u.det(d);
   double hi=road.width*.5-1.13,lo=(road.flags&8)?-hi:std::min(.41,hi);
   return std::min({x+1.2,road.len+1.2-x,y-lo,hi-y});
  };
  auto slack=[&](XY p){
   return std::max(room(arc.entry,arc.u,p),room(arc.exit,arc.v,p));
  };
  if(incoming.width<3.1||outgoing.width<3.1)continue;
  // Taper both position and tangent to zero at the ends of the
  // fitted curve. Do not shift the rest of the lane through a turn.
  double amount=0.,best=1.e8;
  for(double shift=0.;shift<2.05;shift+=.2){
   double worst=0.,sum=0.;
   for(int j=arc.a+1;j<arc.b;j++){
    double t=double(j-arc.a)/(arc.b-arc.a),weight=4.*t*(1.-t);
    double loss=std::max(0.,-slack(points[j]-across*(shift*weight*weight)));
    sum+=loss*loss;worst=std::max(worst,loss);
   }
   double cost=sum+worst*worst*2.+shift*shift*.012;
   if(cost<best){best=cost;amount=shift;}
   if(worst<.025)break;
  }
  if(amount>.01)for(int j=arc.a+1;j<arc.b;j++){
   double t=double(j-arc.a)/(arc.b-arc.a),weight=4.*t*(1.-t);
   points[j]=points[j]-across*(amount*weight*weight);
  }
 }
 // Apply a measured, direction-specific turn correction only to this
 // particular movement. Straight vehicles and the opposite approach keep
 // their lanes. The offset is greatest at the corner and eases out.
 for(auto& change:offsets){
  int lo=std::max(1,int((change.at-18.)/step)),hi=std::min(n-1,int((change.at+18.)/step)+1);
  XY u=net.dir(change.a),v=net.dir(change.b);
  auto fit=cornerFit.find(pairId(change.a,change.b));
  if(fit!=cornerFit.end()){
   // Displace the target line, never the car. Blend the two normals in
   // the turn, with zero slope at each join. These measurements use the
   // same three body probes as the collision controller.
   auto smooth=[](double x){x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);};
   for(int j=lo;j<=hi;++j){
    double ds=j*step-change.at;
    if(net.links[samples[j].id].flags&(2|32|64|128))continue;
    double entry=smooth((ds+17.)/11.)*smooth((6.-ds)/8.);
    double exit=smooth((17.-ds)/11.)*smooth((ds+6.)/8.);
    double fade=smooth(std::min(j*step,(n-j)*step)/8.);
    points[j]=points[j]+(u.right()*(fit->second.first*entry)+v.right()*(fit->second.second*exit))*fade;
   }
   continue;
  }
  auto lead=cornerLead.find(pairId(change.a,change.b));
  // A short entry between two turns gives the front overhang little
  // time to clear a corner. Ease the shift along the exit normal early.
  // Both tangents return smoothly to the unmodified track.
  if(lead!=cornerLead.end())lo=std::max(1,int((change.at-lead->second-12.)/step));
  for(int j=lo;j<=hi;j++){
   double ds=j*step-change.at;
   if(lead!=cornerLead.end()){
    const double radius=std::abs(ds+lead->second);
    const double t0=std::clamp((radius-3.)/9.,0.,1.);
    const double fade=std::clamp(std::min(j*step,(n-j)*step)/8.,0.,1.);
    const auto& support=net.links[samples[j].id];
    if(!(support.flags&(Network::gradedFlag|Network::coveredFlag|Network::busOnlyFlag|2)))
      points[j]=points[j]+v.right()*(change.amount*fade*(1.-t0*t0*(3.-2.*t0)));
    continue;
   }
   double t=std::clamp(.5+ds/12.,0.,1.);
   XY normal=(u*(1.-t)+v*t).unit().right();
   double amount=change.amount*taper(std::abs(ds)-1.5,change.amount);
   // Taper before simultaneous bends, and never alter the spawn or goal.
   amount*=std::clamp(std::min(j*step,(n-j)*step)/8.,0.,1.);
   const int id=samples[j].id;
   const auto& road=net.links[id];
   if(road.flags&Network::gradedFlag)continue;
   if(std::max(axes[j].dot(u),axes[j].dot(v))<.62)continue;
   XY candidate=points[j]+normal*amount;
   double half=std::max(.36,road.width*.5-1.04);
   double low=road.flags&8?-half:std::min(.44,half);
   double signedDistance=axes[j].det(candidate-net.nodes[road.a].p);
   // Within the junction either connected carriageway may support the turn.
   auto inside=[&](int link){
    auto& e=net.links[link];XY d=candidate-net.nodes[e.a].p,f=net.dir(link);
    double s=f.dot(d),y=f.det(d),limit=std::max(.36,e.width*.5-1.04);
    return s>=-1.&&s<=e.len+1.&&y>=((e.flags&8)?-limit:std::min(.36,limit))&&y<=limit;
   };
   if(std::abs(ds)<7.&&(inside(change.a)||inside(change.b)))points[j]=candidate;
   else if(signedDistance>=low&&signedDistance<=half)points[j]=candidate;
   else if(std::abs(ds)<6.5&&change.amount<0.&&signedDistance>=low&&signedDistance<axes[j].det(points[j]-net.nodes[road.a].p))
    points[j]=candidate;
  }
 }
 // Begin merging on the broad approach to a narrower portal. If all the
 // displacement happens at the seam, the front of the car clips a side wall
 // before the rear axle can reach the same lane.
 for(i=0;i<int(base.track.size());){
  const int k=base.track[i].id;
  int j=i+1;
  while(j<int(base.track.size())&&base.track[j].id==k)++j;
  i=j;
  if(j==int(base.track.size()))break;
  const int b=base.track[j].id;
  const auto& a=net.links[k];const auto& next=net.links[b];
  if(a.b!=next.a)continue;
  if(lane&&mergeRequired(b,lane)&&mergeGuides.count(pairId(k,b))){
   // The base path interpolates two *different* lane offsets. Applying
   // only the discrete shift of each link leaves a kink in that curve.
   // Project onto the clear through lane on either side of the joint,
   // easing across the two tangents before reaching the next building.
   const XY forward=net.dir(k),exit=net.dir(b);
   const XY joint=net.nodes[a.b].p;
   const XY left=net.laneAt(k,a.len),right=net.laneAt(b,0.);
   const XY axis=(forward+exit).unit();
   const double station=base.track[j].s;
   for(int m=std::max(1,int((station-21.)/step));m<std::min(n,int((station+21.)/step)+1);m++){
    const double at=axis.dot(points[m]-joint);
    if(std::abs(at)>16.)continue;
    auto smooth=[](double v){v=std::clamp(v,0.,1.);return v*v*(3.-2.*v);};
    const XY first=left+forward*((at-axis.dot(left-joint))/axis.dot(forward));
    const XY second=right+exit*((at-axis.dot(right-joint))/axis.dot(exit));
    const XY aim=first+(second-first)*smooth((at+5.)/10.);
    const double strength=smooth((16.-std::abs(at))/9.)*smooth(std::min(m,n-m)*step/8.);
    points[m]=points[m]+(aim-points[m])*strength;
   }
  }
  // The exposed end of a depressed ramp needs the same treatment as
  // a tunnel mouth when its successor has additional surface lanes.
  bool enclosure=bool(a.flags&Network::coveredFlag)!=bool(next.flags&Network::coveredFlag);
  bool lip=bool(a.flags&Network::gradedFlag)!=bool(next.flags&Network::gradedFlag);
  // At Sinnae 1 Bridge the road narrows within the open cut. The
  // shoulder begins at the width change, so finish the lane drop on
  // the wider side. Keep at least one car length straight at the seam.
  const bool sinnae=(k==329651&&b==329718&&a.way==1209304202&&next.way==183272547)||
                    (k==329720&&b==329719&&a.way==183272547&&next.way==1209304202);
  const bool taperInCut=sinnae&&lane&&!lip&&!enclosure&&(a.flags&Network::gradedFlag)&&
    !((a.flags|next.flags)&(2|8|Network::coveredFlag|Network::busOnlyFlag))&&
    net.nodes[a.b].signal<0&&net.dir(k).dot(net.dir(b))>.997&&
    std::min(a.len,next.len)>38.&&std::min(a.lanes,next.lanes)==4&&
    std::max(a.lanes,next.lanes)==6&&std::abs(a.width-next.width)>5.5;
  // The six-lane Guro approach narrows to two lanes across its
  // bridge. Finish the merge on the wider road so the front corner
  // is inside the abutment before the rear wheels leave the approach.
  const bool deckMouth=(k==280736&&b==280735&&a.way==520932373&&next.way==520932374)||
                       (k==280754&&b==280734&&a.way==520932374&&next.way==520932373);
  if(!enclosure&&!lip&&!taperInCut&&!deckMouth)continue;
  bool entering=(taperInCut||deckMouth)?a.width>next.width:bool(next.flags&(enclosure?Network::coveredFlag:Network::gradedFlag));
  int wide=entering?k:b,narrow=entering?b:k;
  XY u=net.dir(wide),v=net.dir(narrow);
  if(!enclosure&&!deckMouth&&((net.links[narrow].flags&2)||net.links[wide].width<net.links[narrow].width+2.))continue;
  if(u.dot(v)<.94||net.links[wide].width<=net.links[narrow].width+1.||
     std::abs(net.lateral(wide,lane)-net.lateral(narrow,lane))<.85)continue;
  XY mouth=net.nodes[a.b].p;
  double scale=entering?-1.:1.;
  double station=base.track[j].s-u.dot(base.track[j].p-mouth);
  int low=std::max(1,int((station-32.)/step)),high=std::min(n-1,int((station+32.)/step));
  for(int l=low;l<=high;l++){
   if(axes[l].dot(u)<.91)continue;
   XY d=points[l]-mouth;
   double span=scale*d.dot(u);
   if(taperInCut){
    if(std::abs(span)>31.||(samples[l].id!=wide&&samples[l].id!=narrow)||std::abs(adjust[l])>.1)continue;
    // A lane index can change when reduced modulo two. Settle the
    // outer lane into the surviving outer lane first, then let it
    // change lanes again only past the taper. Never skip a lane.
    const double small=net.lateral(narrow,lane);
    const double large=net.lateral(wide,lane);
    const double pitch=net.links[narrow].width*.25;
    const double join=large<pitch?.5*pitch:1.5*pitch;
    const double t=std::clamp((std::abs(span)-4.)/27.,0.,1.);
    const double y=join+((span>0.?large:small)-join)*t*t*(3.-2.*t);
    const double ease=std::min({1.,l*step/10.,(n-l)*step/10.});
    const double shift=(y-u.det(d))*ease;
    adjust[l]+=shift;
    points[l]=points[l]+u.right()*shift;
    continue;
   }
   if(span< -2.5||span>26.)continue;
   double shift=net.lateral(narrow,lane)-u.det(d);
   if(std::abs(shift)>6.||std::abs(adjust[l])>.1)continue;
   double t=std::clamp((span-3.)/23.,0.,1.);
   double ease=std::min({1.,l*step/10.,(n-l)*step/10.});
   const double delta=shift*ease*(1.-t*t*(3.-2.*t));
   adjust[l]+=delta;
   points[l]=points[l]+u.right()*delta;
  }
 }
 // Keep an ambient vehicle's explicitly assigned cruising lane. The
 // route controller has no independently assigned lane and can use the
 // measured inward-to-outward lane pair where both cuts are present.
 if(!lane&&!guidance.empty())applyGuidance(net,samples,step,points);
 if(!lane&&!throughLane.empty()&&std::any_of(edges.begin(),edges.end(),
    [&](int id){return throughLane.count(id)>0;}))applyThroughLanes(net,samples,step,points);
 // Follow the measured stop bar into the correct approach lane. Existing
 // restrictions, stop controls and the steering arc still decide the turn.
 // Keep the previous lane near each seam and at any mid-route spawn.
 for(const auto& pocket:net.pockets){
  for(int k:{pocket.approach,pocket.reverse}){
   auto it=std::find(edges.begin(),edges.end(),k);
   if(it==edges.end())continue;
   XY dir=net.dir(k),right=dir.right();
   bool inbound=k==pocket.approach;
   bool turn=inbound&&it+1!=edges.end()&&dir.det(net.dir(*(it+1)))>.42;
   const double target=!inbound?-.5*(pocket.low+pocket.middle):
     turn?.5*(pocket.high+pocket.separator):.5*(pocket.middle+pocket.separator);
   XY origin=net.nodes[net.links[k].a].p;
   auto ease=[](double d){double t=std::clamp(d,0.,1.);return t*t*(3.-2.*t);};
   for(int j=1;j<n;j++)if(samples[j].id==k){
    const auto d=points[j]-origin;
    double along=dir.dot(d),s=inbound?along:pocket.length-along;
    double mix=pocket.gain(s)*ease((pocket.length-s)/std::min(15.,pocket.length-pocket.bar));
    mix*=ease(std::min(j,n-j)*step/13.);
    points[j]=points[j]+right*(mix*(target-d.dot(right)));
   }
  }
 }
 // A shared graph endpoint is not the centre of either surface arm.
 // Start peeling away in the outer lane while both roads are still level.
 // Guide the opposite direction back onto its own carriageway. Never
 // change a movement that stays on the tunnel approach.
 if(net.separateSeocho){
  using namespace SeoulRoads::SeochoSplit;
  for(int j=0;j<=n;){
   const int side=arm(samples[j].id);
   if(!side){++j;continue;}
   int endIndex=j;
   while(endIndex<n&&samples[endIndex+1].id==samples[j].id)++endIndex;
   const auto forward=axis(),normal=forward.right();
   for(int k=std::max(0,j-int(95./step));k<=std::min(n,endIndex+int(95./step));k++){
    const auto id=samples[k].id;
    if(id!=samples[j].id&&id!=(side>0?402036:402380)&&id!=(side>0?402032:402035)
      &&id!=(side>0?402384:401969)&&!(side>0&&id==402302))continue;
    const auto q=points[k]-SeoulRoads::SeochoSplit::fork;
    const double x=forward.dot(q);
    if(x< -84.||x>extent(side)+16.)continue;
    const double amount=smooth((x+84.)/(84.+beginStation(side)))*smooth((extent(side)+16.-x)/16.);
    points[k]=points[k]+normal*((offset(x,side)-normal.dot(q))*amount);
   }
   j=endIndex+1;
  }
 }
 Path out;out.track.reserve(n+1);
 std::vector<double> distance(n+1);
 for(int j=0;j<=n;j++){
  auto p=samples[j];XY q=points[j];
  // Remove tiny backtracking segments caused by lane offsets at sharp intersections.
  if(j>1&&j+2<=n&&!(net.links[p.id].flags&Network::coveredFlag)){
   q=(points[j-2]+points[j-1]*2.+q*3.+points[j+1]*2.+points[j+2])*(1./9.);
  }
  if(lane&&j>0&&j<n){
   const auto& e=net.links[p.id];
   if((e.flags&Network::gradedFlag)&&e.width>3.1){
    auto u=axes[j];
    XY d=q-net.nodes[e.a].p;
    double y=u.det(d),margin=e.width*.5-1.13;
    if(d.dot(u)>-.35&&d.dot(u)<e.len+.35&&std::abs(y)>margin)
     q=q+u.right()*(std::clamp(y,-margin,margin)-y);
   }
  }
  // At the south portal of the Jungnangyeok-ro rail underpass the
  // mapped connector is only 3 m long. A sharp turn towards 378574905
  // receives the connector ID while the car is still *inside* the tube.
  // Keep its approach in the 3.2 m half-width until it clears the lip.
  if((p.id==713655||p.id==630004||p.id==629542||p.id==629540)&&net.links.size()>713655&&
     net.links[713655].way==468219628&&net.links[630004].way==1077846893){
   const auto u=net.dir(713655),v=q-net.nodes[net.links[713655].b].p;
   const double along=v.dot(u),side=u.det(v);
   if(along> -6.&&along<3.6&&side>1.72&&side<9.){
    // Keep the turn on the far side of the corner post. The second
    // arc has its own link id even before its samples leave the mouth.
    const double edge=1.86+std::max(0.,along+1.4)*.46;
    const double through=std::clamp((side-1.72)/.9,0.,1.);
    const double outside=std::clamp((9.-side)/3.4,0.,1.);
    const double across=std::min(0.,edge-side)*std::clamp((4.5-side)*.5,0.,1.);
    q=q+u.right()*across+u*(std::max(0.,1.54-along)*through*outside);
   }
  }
  out.add(q,p.z,p.id);distance[j]=out.length();
 }
 auto mapS=[&](double s){
  double v=std::clamp(s/step,0.,double(n));int j=std::min(int(v),n-1);
  return distance[j]+(v-j)*(distance[j+1]-distance[j]);
 };
 for(auto v:base.stops){v.s=mapS(v.s);out.stops.push_back(v);}
 for(auto v:base.cues){v.s=mapS(v.s);out.cues.push_back(v);}
 return out;
}

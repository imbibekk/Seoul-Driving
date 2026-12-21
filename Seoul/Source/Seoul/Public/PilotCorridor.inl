// In a two-way four-lane street, an outer lane can be outside the measured
// curb even while a vehicle is centred on its modelled lane. Use the next
// through lane only where both municipal and national surveys support it.
// Steering is blended before and after the confirmed interval. Never start a
// lane change unless there is enough length to finish it on this road.
void applyThroughLanes(const Network& net,const std::vector<SeoulRoads::Sample>& samples,
                       double step,std::vector<XY>& points)const{
 const int n=int(samples.size())-1;
 if(n<12||step<.1)return;
 auto ease=[](double x){x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);};
 struct Support{XY delta;double distance=1.e5;};
 std::vector<Support> patch;
 int start=0;
 uint64_t way=0;
 XY axis{};
 auto apply=[&](){
  const int last=int(patch.size())-1;
  if(last*step<70.)return;
  for(int k=1;k<=last;k++)patch[k].distance=std::min(patch[k].distance,patch[k-1].distance+step);
  for(int k=last-1;k>=0;k--)patch[k].distance=std::min(patch[k].distance,patch[k+1].distance+step);
  // Hold the through lane between closely spaced cuts. A small gap in
  // the paint survey is not an instruction to weave back towards the curb.
  for(int k=0;k<=last;k++)if(patch[k].distance==0.){
   int j=k+1;
   while(j<=last&&patch[j].distance>0.)++j;
   if(j<=last&&(j-k)*step<65.)
    for(int i=k+1;i<j;i++)patch[i].distance=0.;
  }
  for(int k=0;k<=last;){
   if(patch[k].distance>42.){++k;continue;}
   int first=k;
   bool complete=false;
   while(k<=last&&patch[k].distance<=42.){
    double margin=std::min(k,last-k)*step;
    double w=ease((margin-2.)/33.)*ease((42.-patch[k].distance)/34.);
    if(w>.999)complete=true;
    patch[k].delta=patch[k].delta*w;++k;
   }
   if(!complete)continue;
   // Reject an abrupt shift even if both end points appear to fit.
   bool valid=true;
   for(int j=first;j<k&&valid;++j){
    if(j==first)continue;
    XY original=points[start+j]-points[start+j-1];
    XY changed=original+patch[j].delta-patch[j-1].delta;
    if(changed.dot(original)<.72*original.size2()||changed.size2()>1.64*original.size2())valid=false;
   }
   if(valid)for(int j=first;j<k;++j)points[start+j]=points[start+j]+patch[j].delta;
  }
 };
 for(int i=0;i<=n;i++){
  int id=samples[i].id;
  const auto& link=net.links[id];
  if(!throughApproach.count(id)||bands.count(id)){
   if(!patch.empty()){apply();patch.clear();}
   continue;
  }
  XY u=net.dir(id);
  XY d=points[i]-net.nodes[link.a].p;
  double across=u.det(d);
  // An explicit intersection gate, a merge, a sharp turn or a route end
  // always takes precedence. No crossing into another direction is allowed.
  if(std::abs(across-net.lateral(id))>.36){
   if(!patch.empty()){apply();patch.clear();}
   continue;
  }
  if(!patch.empty()&&(link.way!=way||axis.dot(u)<.93)){apply();patch.clear();}
  axis=u;
  if(patch.empty()){start=i;way=link.way;}
  auto choice=throughLane.find(id);
  const auto along=u.dot(d);
  bool measured=choice!=throughLane.end()&&along>=choice->second.first&&along<=choice->second.second;
  // Smooth the normal through gentle bends to avoid a jump at short links.
  auto tangent=points[std::min(i+4,n)]-points[std::max(i-4,0)];
  auto normal=(tangent.size2()>.01?tangent.unit():u).right();
  XY delta=normal*(net.lateral(id,2)-net.lateral(id));
  if(u.det(d+delta)<1.08){
   if(!patch.empty()){apply();patch.clear();}
   continue;
  }
  patch.push_back({delta,measured?0.:1.e5});
 }
 if(!patch.empty())apply();
}

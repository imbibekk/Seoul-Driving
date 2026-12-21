// Compare preferences with a second plan over exactly the same directed
// network. The vehicle always starts on the route selected for the drive.
// These counterfactual paths are computed only, never counted as trips.
void compareReversals(){
 Rules control=rules;
 control.turnbacks.clear();
 Destination other(net,control);
 LANE_CHECK(other.plan(city.end));
 std::ofstream out(folder/"TurnComparison.csv");
 out<<"index,id,path_hash,prior_hash,prior_m,current_m,diverge_at,prior_next,current_next,prior_pairs,current_pairs\n";
 out<<std::fixed<<std::setprecision(3);
 auto collect=[&](const Destination& tree,const std::vector<int>& ids){
  std::string contacts;
  auto next=[&](int k){return tree.following[k];};
  for(int a:ids){
   int b=next(a);
   if(b<0||!rules.turnbackCost(net,a,b,next))continue;
   bool found=false;auto& options=rules.turnbacks.at(a);
   for(int k=next(b);k>=0&&!found;k=next(k)){
    for(auto [edge,weight]:options){
     if(edge==k){
      if(!contacts.empty())contacts+=' ';
      contacts+=std::to_string(a)+"/"+std::to_string(k);
      found=true;break;
     }
    }
   }
   LANE_CHECK(found);
  }
  return contacts;
 };
 for(size_t j=0;j<rows.size();j++){
  auto& row=rows[j];
  if(row.start.id==city.end.id&&row.start.s>=city.end.s){
   const uint64_t key=itineraryKey({city.end.id});
   out<<j<<','<<row.id<<','<<key<<','<<key<<",0.000,0.000,-1,-1,-1,,\n";
   continue;
  }
  auto prior=other.route(row.start),current=city.route(row.start);
  LANE_CHECK(!current.empty());
  auto first=collect(other,prior),second=collect(city,current);
  // Include identical plans. Every catalog row has an explicit comparison.
  auto metres=[&](const std::vector<int>& seq){
   double d=city.end.s-row.start.s;
   for(size_t i=1;i<seq.size();++i)d+=net.links[seq[i-1]].len;
   return seq.empty()?-1.:d;
  };
  size_t joint=0;
  while(joint<prior.size()&&joint<current.size()&&prior[joint]==current[joint])++joint;
  bool change=joint<prior.size()&&joint<current.size();
  if(change)LANE_CHECK(joint>0);
  out<<j<<','<<row.id<<','<<itineraryKey(current)<<','<<(prior.empty()?0:itineraryKey(prior))<<','
     <<metres(prior)<<','<<metres(current)<<','<<(change?prior[joint-1]:-1)<<','
     <<(change?prior[joint]:-1)<<','<<(change?current[joint]:-1)<<','<<first<<','<<second<<'\n';
 }
 out.close();LANE_CHECK(out.good());
}

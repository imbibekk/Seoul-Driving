// Export the fully patched graph, retaining node IDs, direction, grade and OSM IDs.
#include "LaneFixture.h"
int main(int argc,char** argv){
 if(argc<2||argc>3)return 2;
 Network net;
 bool before=argc==3&&std::string(argv[2])=="--shared";
 bool survey=before||(argc==3&&std::string(argv[2])=="--terrain");
 base(net,argc==2||survey);
 bool sectionOnly=survey||argc==3&&std::string(argv[2])=="--sections";
 auto graph=file("Connections.bin");
 LANE_CHECK(net.loadConnections(graph.data(),graph.size()));
 bool passagesOnly=sectionOnly||(argc==3&&std::string(argv[2])=="--passages");
 bool decksOnly=passagesOnly||(argc==3&&std::string(argv[2])=="--decks");
 bool tunnel=decksOnly||(argc==3&&std::string(argv[2])=="--memorial");
 bool access=tunnel||(argc==3&&std::string(argv[2])=="--approaches");
 bool limit=access||(argc==3&&std::string(argv[2])=="--boundary");
 if(argc==3&&!limit&&std::string(argv[2])!="--base"&&std::string(argv[2])!="--feeders"&&std::string(argv[2])!="--crossings"&&std::string(argv[2])!="--ramps")return 2;
 if(argc==2||std::string(argv[2])!="--base")feeders(net);
 if(argc==2||limit||std::string(argv[2])=="--crossings"||std::string(argv[2])=="--ramps")crossings(net);
 if(argc==2||limit||std::string(argv[2])=="--ramps")ramps(net);
 if(argc==2||limit)boundary(net);
 if(argc==2||access)approaches(net);
 if(argc==2||tunnel)memorial(net);
 if(argc==2||decksOnly)decks(net);
 if(argc==2||passagesOnly)passages(net);
 if(argc==2||sectionOnly)sections(net,nullptr,survey,before);
 std::ofstream dst(argv[1],std::ios::binary);
 auto put=[&](auto value){dst.write(reinterpret_cast<const char*>(&value),sizeof(value));};
 put(int32_t(net.nodes.size())); put(int32_t(net.links.size()));
 for(auto& v:net.nodes){put(v.p.x);put(v.p.y);put(v.z);put(int32_t(v.signal));}
 for(auto& e:net.links){
  put(int32_t(e.a));put(int32_t(e.b));put(e.way);put(float(e.width));put(float(e.speed));
  put(int32_t(e.flags));put(int32_t(e.lanes));
 }
 if(!dst.good())return 1;
 printf("Exported %zu nodes, %zu directed edges\n",net.nodes.size(),net.links.size());
}

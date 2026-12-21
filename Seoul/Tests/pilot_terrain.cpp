// Sample the same ground the tires and rendered asphalt see, including the
// profiled approaches to the tunnel portals. No centerline interpolation.
#include "LaneFixture.h"
#include <iostream>
#include <iomanip>
int main(){
 Network net; base(net,true);
 auto graph=file("Connections.bin");
 LANE_CHECK(net.loadConnections(graph.data(),graph.size()));
 feeders(net);crossings(net);ramps(net);boundary(net);approaches(net);
 RoadLevels::Map current;
 memorial(net);decks(net);passages(net,&current);sections(net,&current,true,true);
 auto sample=fixtureTerrain();
 current.bankFit=true;
 current.prepareLandings(sample);
 double x,y;
 std::cout<<std::setprecision(15);
 while(std::cin>>x>>y){
  SeoulRoads::XY p{x,y};
  std::cout<<current.joinTerrain(p,sample(p))<<'\n';
 }
 return std::cin.eof()?0:1;
}

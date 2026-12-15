#include "PalaceVisit.h"
#include <fstream>
#include <iomanip>
#include <cmath>
#include <cassert>
int main(int argc,char** argv){
 assert(argc==4);
 std::ifstream poses(argv[1]),steps(argv[2]);std::ofstream record(argv[3]);record<<std::setprecision(10);
 Hongdae::WalkingEye eye;
 double x,y,angle,pitch,floor,last=0.;
 for(int i=0;i<216;i++){
  assert(poses>>x>>y>>angle>>pitch);
  assert(steps>>floor);
  double z=eye.tick(1./24.,floor);
  if(i)assert(std::abs(z-last)<.09);
  last=z;
  record<<x<<" "<<y<<" "<<z<<" "<<angle<<" "<<pitch<<" 78\n";
 }
 assert(std::abs(last-3.49)<.001);
}

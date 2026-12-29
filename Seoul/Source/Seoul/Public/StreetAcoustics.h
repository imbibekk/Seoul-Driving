#pragma once
#include <algorithm>
#include <cmath>

// Distances are metres. Each ear reads a continuous delay, in samples, from
// a power-of-two history. Clamping radial motion here also bounds a teleport.
namespace SeoulAcoustics {
constexpr int Rate=24000;
inline double celsiusSpeed(double t) { return 331.3+.606*std::clamp(t,-40.,50.); }
// Directions are projected onto the unit vector from listener to source.
// Positive source speed recedes. Positive ear speed approaches.
inline double shift(double c,double ear,double source) {
 return (c+std::clamp(ear,-65.,65.))/(c+std::clamp(source,-65.,65.));
}
inline double reflection(double c,double distance) {
 return std::clamp(2.*distance*Rate/c,32.,4064.);
}
inline double earDelay(double c,double pan) {
 return .18*Rate/c*std::clamp(pan,0.,1.);
}
inline double spray(double speed,double wet,double snow) {
 return std::clamp(std::abs(speed)/20.,0.,1.4)*(.12+.74*std::clamp(wet,0.,1.))*
        (1.-.55*std::clamp(snow,0.,1.));
}
template<int N> inline double tap(const double (&ring)[N],int head,double lag){
 static_assert((N&(N-1))==0);
 int t=int(lag);
 const double f=lag-t,a=ring[(head+N-t)&(N-1)];
 return a+f*(ring[(head+N-1-t)&(N-1)]-a);
}
}

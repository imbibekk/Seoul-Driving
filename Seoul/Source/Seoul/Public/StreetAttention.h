#pragma once
#include "FootTraffic.h"

namespace Hongdae {
// Pose in the actor's local axes, metres. Shoulder and head weights use the
// rest mesh so they can't swim up and down with each footfall.
struct StreetAttention {
 double px,py,pz,low,high,cy,sy,cp,sp,lean,shift,rise;
 static double ease(double x){
  x=std::clamp(x,0.,1.);
  return x*x*(3.-2.*x);
 }
 static double window(double t,double a,double b,double edge){
  return ease((t-a)/edge)*ease((b-t)/edge);
 }
 static StreetAttention pose(const WalkCycle& clip,double phase,double walk,
                             size_t person,double time,const FootPoint& p,bool reader=false){
  const auto model=clip.model;
  const double t=time;
  const double seed=std::fmod((person+1)*.618033989,1.);
  const double idle=1.-walk;
  const double fade=ease(t/.65);
  double yaw=0.,pitch=0.;
  if(reader){
   // Scan the guide in three fixations, then check the road and look back.
   double u=std::fmod(t,8.7);
   yaw=.195*window(u,.14,1.92,.54)-.184*window(u,2.07,3.41,.47)
       +.24*window(u,3.08,5.73,.51)-.46*window(u,6.12,7.94,.61);
   pitch=-.11*window(u,.52,2.52,.68)+.208*window(u,2.49,4.83,.6)
        +.069*window(u,4.62,5.78,.43);
  }else{
   double u=std::fmod(t+seed*6.7,7.1+seed*2.2);
   const double study=window(u,.2,2.72,.62);
   if(model==3){
    // The visitor carries a folding map. Lower the gaze toward the hands.
    pitch=-.38*window(std::fmod(t+std::fmod(person*1.5,9.),5.9),.25,2.51,.62);
    yaw=.085*study;
   }else{
    // A short glance toward the illuminated station fascia while passing it.
    const double near=ease((13.-std::abs(p.x-5.))/4.)*ease((3.-std::abs(p.y-5.85))/1.7);
    const double sign=near*window(std::fmod(t+seed*3.2,8.1),1.,3.19,.57);
    yaw=(seed<.5?-.255:.255)*study*(1.-sign)-.43*std::cos(p.angle)*sign;
    pitch=.19*sign-.071*study*(1.-sign);
   }
   // Keep a little independent motion even when waiting behind the player.
   yaw+=.025*std::sin(t*2.06+seed*13.)+idle*.074*std::sin(t*1.6+seed*9.);
   pitch+=.018*std::sin(t*2.92+seed*11.);
  }
  yaw*=fade;pitch*=fade;
  const double h=clip.stature;
  const double f=(phase-std::floor(phase))*(clip.frames-1);
  size_t k=size_t(f)%(clip.frames-1),j=(k+1)%(clip.frames-1);
  auto crown=[&](int axis){
   auto point=[&](size_t key){return double(clip.xyz[3*(key*clip.count+clip.crown)+axis])/12000.;};
   return walk*((point(k)-point(clip.frames-1))+(f-std::floor(f))*(point(j)-point(k)));
  };
  double x=model==3?.048:model==5?.022:-.009;
  double low=h-(model==3?.307:.296),high=h-(model==3?.244:.225);
  return {x+crown(0),crown(1),h-.199+crown(2),low,high,
          std::cos(yaw),std::sin(yaw),std::cos(pitch),std::sin(pitch),
          fade*idle*(.014*std::sin(t*1.21+seed*5.)+(reader?.018:0.)),
          fade*idle*.022*std::sin(t*1.47+seed*7.),
          fade*(.001+.003*idle)*std::sin(t*1.84+seed*13.)};
 }
 void apply(double rest,double& x,double& y,double& z,double& nx,double& ny,double& nz)const{
  if(rest<.47)return;
  double body=ease((rest-.47)/.89);
  if(rest>low){
   double head=ease((rest-low)/(high-low));
   auto turn=[&](double& a,double& b,double& c,double u,double v,double w){
    const double dx=a-u,dy=b-v,dz=c-w,forward=cp*dx-sp*dz;
    a+=head*(cy*forward-sy*dy-dx);
    b+=head*(sy*forward+cy*dy-dy);
    c+=head*(sp*dx+cp*dz-dz);
   };
   turn(x,y,z,px,py,pz);turn(nx,ny,nz,0.,0.,0.);
  }
  x+=body*lean;y+=body*shift;z+=body*rise;
 }
};
}

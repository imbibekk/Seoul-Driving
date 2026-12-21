#pragma once

// Seoul Metropolitan Government, winter Hangang Bus, local time, Dec 2026 – Feb 2027.
// https://scpm.seoul.go.kr/seoul-policy/evt0324
// https://scpm.seoul.go.kr/grip/rest/image/70ad018b6237693c448aedb0c3225ed2/18431
// The graphic gives departures, plus arrival at the two outer termini.
// Two separately numbered services connect at Yeouido. Its inbound times
// are derived from the published 18 minute interchange, never from GPS.
namespace HangangSchedule {
inline constexpr int count=8, hub=2, runs=8, change=18;
inline constexpr int nodes[count]={115000952,113000513,118000622,122000752,103000517,103000519,104000315,123000689};
inline constexpr int east[count]={11*60+22,11*60+46,12*60+22,12*60+56,13*60+11,13*60+30,13*60+50,14*60+4};
inline constexpr int west[count]={13*60+42,13*60+23,13*60,12*60+13,11*60+58,11*60+39,11*60+19,11*60};

struct Journey {
 int from=0,to=7,run=0;
 constexpr int direction()const{return from<to?1:-1;}
 constexpr bool valid()const{return from!=to&&from>=0&&from<count&&to>=0&&to<count&&run>=0&&run<runs;}
 constexpr bool passes(int i)const{return (i-from)*direction()>=0&&(to-i)*direction()>=0;}
 constexpr bool transfer()const{return from!=hub&&to!=hub&&passes(hub);}
 constexpr int minute(int i)const{return (direction()==1?east[i]:west[i])+60*run;}
 constexpr int inbound(int i)const{return minute(i)-(i==hub&&i!=from?change:0);}
 constexpr int depart()const{return minute(from);}
 constexpr int finish()const{return inbound(to);}
 // Time at intermediate piers is the published departure event, not a measured berth arrival.
 constexpr int position(double t)const{
  int i=from;
  while(i!=to&&t>=inbound(i+direction()))i+=direction();
  return i;
 }
 constexpr bool changing(double t)const{return transfer()&&t>=inbound(hub)&&t<minute(hub);}
 constexpr double fraction(double t,int i)const{
  if(i==to||t<=minute(i))return 0.;
  if(t>=inbound(i+direction()))return 1.;
  return (t-minute(i))/(inbound(i+direction())-minute(i));
 }
};
}

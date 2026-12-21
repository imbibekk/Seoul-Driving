#include "../Source/Seoul/Public/MetroSchedule.h"
#include <cassert>
#include <cstdio>

int main(){
 using namespace SeoulSchedule;
 constexpr int t=8*3600;
 Schedule table;
 table.trainCount=8;table.links.resize(6);
 table.links[2].push_back({3,4});
 table.links[3].push_back({2,5});
 table.calendar.fill(0);
 table.calendar[2]=1;table.calendar[3]=2;
 for(int i=0;i<3;i++){
  int m=t+60*i;
  table.service[i]={
    {0,1,0,m+20,m+95,1},{1,2,1,m+100,m+190,2},      // too short to change trains
    {0,1,0,m+30,m+105,0},{1,2,1,m+120,m+200,0},     // continue on a through service
    {3,4,2,m+379,m+440,3},{3,4,2,m+390,m+500,4},   // walking transfer
    {0,1,0,m+900,m+990,5},{1,2,1,m+1050,m+1110,6}, // same line change
    {4,0,3,86500,86600,7}
  };
 }
 assert(table.prepare());
 auto a=table.journey(0,4,0,t);
 assert(a.size()==4&&a[0].train==0&&a[1].train==0);
 assert(a[2].arc==4&&a[2].arrive-a[2].depart==180);
 assert(a[3].train==4&&a[3].arrive==t+500);
 auto next=table.journey(0,2,0,t+901);
 assert(next.size()==2&&next[0].depart==86400+t+90);
 auto end=table.journey(0,2,2,t);
 assert(end.size()==2&&end[1].arrive==t+320);
 auto before=table.journey(4,0,0,61);
 assert(before.size()==1&&before[0].depart==100&&before[0].arrive==200);
 auto after=table.journey(4,0,364,101);
 assert(after.size()==1&&after[0].depart==86500);
 auto later=table.journey(0,2,0,t+40);
 assert(later.size()==2&&later[0].train==5&&later[1].train==6);
 auto walk=table.journey(2,3,2,0);
 assert(walk.size()==1&&walk.front().arrive==transferSeconds);
 assert(table.journey(0,0,0,t).empty());
 assert(table.journey(0,5,0,t).empty());
 assert(table.journey(-1,0,0,t).empty());
 assert(table.journey(0,4,365,t).empty());
 table.service[1][0].train=8;
 assert(!table.prepare());
 puts("Local timetable passes weekday, weekend, transfer, overnight and invalid input cases.");
}

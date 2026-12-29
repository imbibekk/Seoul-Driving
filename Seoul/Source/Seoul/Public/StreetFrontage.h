#pragma once
#include "SeoulFacade.h"

// The address registry locates a business within a building and lists
// its floor. It doesn't identify the doorway, sign size or a brand colour.
namespace Front {
struct ShopBand {
 double sill,ceiling;
 bool measured;
 bool fits()const{return ceiling-sill>=1.12;}
};
inline ShopBand store(const Profile& skin,double datum,double roof,int floors,bool trade,
                      int level,double pavement,int observed=1){
 if(level<1||level>7||roof<=datum||roof<=pavement+1.20)return {};
 const double high=roof-datum;
 auto facade=fit(skin,4.,high,floors,trade);
 // Only use a floor annotation as a hard limit if the reported count
 // describes the actual elevation. A roof canopy may have no storey count.
 const int count=facade.levels+int(facade.lobby);
 bool measured=floors>0&&floors==count&&high/floors>=2.22&&high/floors<=5.8;
 if(measured&&level>floors)return {};
 // Use a consistent pitch for every sign sharing an unmeasured lot.
 if(!measured&&observed>count)facade=fit(skin,4.,high,observed,trade);
 bool regular=measured||(observed<=facade.levels+int(facade.lobby)&&facade.storey>=2.22&&facade.storey<=5.8);
 double low=datum+(level-1)*3.2;
 double top=low+3.2;
 if(regular){
  if(level==1&&facade.lobby){low=datum;top=datum+facade.origin;}
  else{
   low=datum+facade.origin+(level-1-int(facade.lobby))*facade.storey;
   top=low+facade.storey;
  }
 }
 if(level==1){
  low=pavement;
  if(count<=1&&observed==1)top=roof;
 }else if(low<pavement+.32)return {};
 if(top<=pavement+.85||low>roof)return {};
 return {low,std::min({top-.055,roof-.095,low+3.54}),measured};
}
// A small service box fits on a solid pier between two window bays.
// This is an inferred fitting. Never attach it to a shop or to an
// unsurveyed wall, even if the generic texture resembles masonry.
struct Riser {double x=0,width=0;};
inline Riser servicePier(const Profile& p,const Layout& l,double height,
                         int stamp,int material,bool reserved){
 if(reserved||height<4.3||height>=24.||p.apartments||p.family<2||
    l.lobby||l.count<2||(!stamp&&material!=0)||material==2)return {};
 const double pier=l.bay-l.pane;
 if(pier<.49||l.bay*(.5*l.count-1.)<1.88)return {};
 return {l.bay*(1.-.5*l.count),std::min(.45,pier-.15)};
}
struct Finish {
 bool early,newer,brick,steel,wood;
 unsigned edge,plinth;
};
inline Finish finish(int stamp,int material){
 bool early=stamp>0&&stamp<190;
 bool newer=stamp>=210&&stamp<=226;
 unsigned edge=material==2?0x76604cu:material==1?0x555f66u:
               material==0?0xbcb0a2u:newer?0xb9bec1u:early?0xa7a091u:0x9e9c98u;
 unsigned plinth=material==0?0x887a70u:material==2?0x776e64u:
                 material==1?0x58626au:newer?0x797f83u:early?0x807b73u:0x767779u;
 return {early,newer,material==0,material==1,material==2,edge,plinth};
}
}

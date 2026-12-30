// SeoulTech no. 62. The outline and both entrances are shared with OSM
// w579071101. The west entrance is also the end of w1513901923. The public
// ground-floor connection is an interpretation, not a surveyed floor plan.
namespace Techno {
static constexpr int64 walkway=1513901923;
static P axis(){return P(.98213678,.18816838);}
static P south(){return P(-.18816838,.98213678);}
static P origin(){return P(9053.24,-6238.64);}
static P point(double x,double y){return origin()+axis()*x+south()*y;}
static P local(P p){P q=p-origin();return P(q|axis(),q|south());}
static constexpr double west=15.121,north=23.888;
static bool contains(P p,double r){
 if((p-origin()).GetAbsMax()>38.||r>.4)return false;
 const P q=local(p);
 // Clear door leaves open inward. Columns, the stair and the counters sit
 // outside the through route. Stop visitors at the end of the public space.
 if(FMath::Abs(q.Y-west)<1.13-r&&q.X>=-.79&&q.X<=2.)return true;
 if(FMath::Abs(q.X-north)<1.72-r&&q.Y>=-.79&&q.Y<=2.)return true;
 if(q.X<r+.11||q.X>29.52-r||q.Y<.11+r||q.Y>18.65-r)return false;
 if(q.X<17.9+r&&q.Y<10.31+r)return false;
 if(q.Y>17.94-r)for(double x:{3.22,11.3,17.8,27.93})if(FMath::Abs(q.X-x)<r+.37)return false;
 if(q.Y>16.64-r&&((q.X>4.7-r&&q.X<11.2+r)||(q.X>18.-r&&q.X<27.8+r)))return false;
 if(q.X>26.5-r&&q.Y>3.76-r&&q.Y<11.3+r)return false;
 return true;
}
} // namespace Techno

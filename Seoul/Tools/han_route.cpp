#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <vector>
#include <queue>
using namespace std;
constexpr int W=17000,H=7000,sz=W*H;
constexpr int X=-16000,Y=-5000;
int ix(int x,int y){return ((y-Y)/2)*W+(x-X)/2;}
int xOf(int i){return X+2*(i%W)+1;}
int yOf(int i){return Y+2*(i/W)+1;}
struct Step{float f,g;int v;bool operator<(const Step& b)const{return f>b.f;}};
int main(){
 vector<uint8_t> a(sz),mask(sz);
 auto read=[&](const char* file,auto& bytes){FILE* f=fopen(file,"rb");assert(f&&fread(bytes.data(),1,sz,f)==sz);fclose(f);};
 read("wet",a);read("mask",mask);
 for(int i=0;i<sz;i++)a[i]=(a[i]&&!mask[i]&&i>W&&i<sz-W&&i%W>0&&i%W<W-1)?255:0;
 mask.clear();mask.shrink_to_fit();
 for(int d:{1,-1})for(int i=d>0?W+1:sz-W-2;i>W&&i<sz-W-1;i+=d){
  if(a[i])a[i]=min({int(a[i]),a[i-d]+4,a[i-d*W]+4,a[i-d*(W+1)]+5,a[i-d*(W-1)]+5});
 }
 constexpr int deltas[]={-W-1,-W,-W+1,-1,1,W-1,W,W+1};
 for(int margin:{20,14,10,6}){
  vector<int> q;q.reserve(8200000);
  int start=ix(-3440,4870);for(int i=start;i<start+300;i++)if(a[i]>a[start])start=i;
  assert(a[start]>=margin);
  vector<uint8_t> seen(sz);seen[start]=1;q.push_back(start);
  int l=start,r=start;
  for(size_t it=0;it<q.size();it++){
   int p=q[it];
   if(xOf(p)<xOf(l))l=p;if(xOf(p)>xOf(r))r=p;
   for(int e:deltas)if(a[p+e]>=margin&&!seen[p+e]){q.push_back(p+e);seen[p+e]=1;}
  }
  printf("margin %.1f: %.2f km2, x %d to %d\n",margin*.5,q.size()*4e-6,xOf(l),xOf(r));fflush(stdout);
  if(xOf(l)>-14300||xOf(r)<15400)continue;
  for(int j=W+1;j<sz-W-1;j++)if(!seen[j]){bool near=false;for(int e:deltas)near|=seen[j+e]!=0;if(!near||a[j]<10)a[j]=0;}
  FILE* out=fopen("clear","wb");assert(fwrite(a.data(),1,sz,out)==sz);fclose(out);
  vector<int> checks; // channel anchors only. The planner resolves the banks and individual spans.
  for(auto [x,y]:vector<pair<int,int>>{{-15000,-2990},{-12000,-700},{-9800,800},{-7550,2220},{-5500,3750},{-3650,4790},{-1380,6360},{900,6980},{3890,4320},{6100,4520},{8350,5470},{10530,5130},{11910,3140},{13510,1030},{15680,120}}){
   int choice=-1;double best=1.e10;
   for(int j=-230;j<=230;j++)for(int k=-230;k<=230;k++){
    int id=ix(x+2*j,y+2*k);
    if(a[id]<40)continue;
    double cost=hypot(j,k)-.38*min(180,int(a[id]));
    if(cost<best){choice=id;best=cost;}
   }
   if(choice>0)checks.push_back(choice);
  }
  // A* over the retained water component. Penalise narrow passages smoothly.
  out=fopen("path","wb");
  vector<int> previous(sz,-1);vector<float> cost(sz,1e20f);
  vector<int> changed;
  for(size_t j=1;j<checks.size();j++){
   const int startPt=checks[j-1],end=checks[j];
   auto metric=[&](int id)->float{return hypotf(xOf(id)-xOf(end),yOf(id)-yOf(end));};
   priority_queue<Step> open;open.push({metric(startPt),0,startPt});cost[startPt]=0;changed.push_back(startPt);
   while(!open.empty()){
    auto [f,d,u]=open.top();open.pop();if(d>cost[u])continue;
    if(u==end)break;
    for(int delta:deltas){
     int v=u+delta;if(!a[v])continue;
     float m=a[v]*.5f;
     float length=(abs(delta)==1||abs(delta)==W)?2.f:2.8284271f;
     float score=d+length*(1.f+50.f/(m*m)+.06f*max(0.f,1.f-m/100.f));
     if(score>=cost[v])continue;
     if(cost[v]>1e19f)changed.push_back(v);
     previous[v]=u;cost[v]=score;
     open.push({score+metric(v),score,v});
    }
   }
   assert(cost[end]<1e18f);vector<int> path;
   for(int i=end;i!=-1;i=previous[i])path.push_back(i);
   reverse(path.begin(),path.end());int n=path.size();
   fwrite(&n,4,1,out);fwrite(path.data(),4,n,out);
   printf("%d,%d --> %d,%d   %d samples\n",xOf(startPt),yOf(startPt),xOf(end),yOf(end),n);
   for(int h:changed){cost[h]=1.e20f;previous[h]=-1;}changed.clear();
  }
  fclose(out);return 0;
 }
 return 1;
}

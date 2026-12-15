// Weighted metre grid with diagonal corner prevention. Links over the carriageway
// are explicit, paired kerbs from the city's compiled crosswalk database.
#include <cmath>
#include <vector>
#include <queue>
#include <cstdio>
#include <algorithm>
#include <cassert>
using namespace std;
constexpr int n=1000;
int input(){int x;assert(fread(&x,4,1,stdin)==1);return x;}
void send(int i){fwrite(&i,4,1,stdout);}
int main(){
 int size;
 while(fread(&size,4,1,stdin)==1){
  assert(size==n*n);
  vector<unsigned char> cost(size);assert(fread(cost.data(),1,size,stdin)==size_t(size));
  vector<int> jump(size,-1),end(size,-1);
  int m=input();
  while(m--){int a=input(),b=input();jump[a]=b;jump[b]=a;}
  int many=input();vector<int> shops(many);
  for(int i=0;i<many;i++){int k=input();shops[i]=k;end[k]=i;}
  int count=input();
  vector<int> dist(size,1<<29),previous(size,-1),touched;
  while(count--){
   int k=input(),start=shops[k];
   using Pair=pair<int,int>;
   priority_queue<Pair,vector<Pair>,greater<Pair>> q;
   q.emplace(0,start);dist[start]=0;touched.push_back(start);
   int found=0;
   while(!q.empty()){
    auto [d,id]=q.top();q.pop();
    if(d!=dist[id])continue;
    if(d>5050)break;
    if(d>=740&&end[id]!=-1){
     vector<int> path;
     for(int p=id;p!=-1;p=previous[p])path.push_back(p);
     reverse(path.begin(),path.end());
     send(k);send(end[id]);send(int(path.size()));
     fwrite(path.data(),4,path.size(),stdout);
     if(++found>=126)break;
    }
    auto push=[&](int v,int w){
     if(!cost[v]||dist[v]<=w+d)return;
     if(dist[v]==(1<<29))touched.push_back(v);
     previous[v]=id;dist[v]=w+d;q.emplace(d+w,v);
    };
    if(jump[id]!=-1){
     int v=jump[id];push(v,35+int(hypot(v%n-id%n,v/n-id/n)*10));
    }
    for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
     int v=id+y*n+x;
     if(x&&y&&(!cost[id+x]||!cost[id+y*n]))continue;
     push(v,(x&&y?14:10)+cost[v]);
    }
   }
   for(int p:touched){dist[p]=1<<29;previous[p]=-1;}
   touched.clear();
  }
  send(-1);fflush(stdout);
 }
}

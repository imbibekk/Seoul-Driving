// Vector polygons -> padded metric grid. Coverage is clipped at the source
// tile edge, so include touching neighbours when filling the 12 m border.
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cassert>
#include <map>
#include <zlib.h>
using namespace std;
struct P{float x,y;};
struct Shape{int type;float extent;vector<P> v;float x0=1e8,y0=1e8,x1=-1e8,y1=-1e8;};
struct Pixel{unsigned char wall,water,green,road;};
constexpr int N=1024;
int clip(float v){return clamp(int(ceilf(v-.5f)),0,N);}
void fill(vector<Pixel>& a,const Shape& s,float x0,float y0){
 if(s.type==2){
  for(int i=1;i<int(s.v.size());i++){
   P p=s.v[i-1],q=s.v[i];float dx=q.x-p.x,dy=q.y-p.y,d2=max(1e-7f,dx*dx+dy*dy);
   p.x-=x0;p.y-=y0;q.x-=x0;q.y-=y0;
   float r=s.extent+.23f;
   for(int y=clip(min(p.y,q.y)-r);y<clip(max(p.y,q.y)+r);y++)for(int x=clip(min(p.x,q.x)-r);x<clip(max(p.x,q.x)+r);x++){
    float u=x+.5f-p.x,v=y+.5f-p.y,t=clamp((u*dx+v*dy)/d2,0.f,1.f);
    if((u-dx*t)*(u-dx*t)+(v-dy*t)*(v-dy*t)<=r*r)a[y*N+x].road=0;
   }
  }
  return;
 }
 vector<float> xs;
 for(int y=clip(s.y0-y0);y<clip(s.y1-y0);y++){
  float Y=y+.5f+y0;xs.clear();
  P p=s.v.back();
  for(auto q:s.v){
   if((p.y>Y)!=(q.y>Y))xs.push_back((q.x-p.x)*(Y-p.y)/(q.y-p.y)+p.x-x0);
   p=q;
  }
  sort(xs.begin(),xs.end());
  for(int j=1;j<int(xs.size());j+=2)for(int x=clip(xs[j-1]);x<clip(xs[j]);x++){
   auto& t=a[y*N+x];
   if(s.type==1)t.wall=0;
   else{t.green=s.type==3?255:0;t.water=s.type==4?255:0;}
  }
 }
}
void blend(Pixel& p,const Pixel& q,int step){
 p.wall=min<int>(p.wall,q.wall+step);p.road=min<int>(p.road,q.road+step);
}
int main(){
 map<pair<int,int>,vector<Shape>> table;
 int x,y;
 while(fread(&x,4,1,stdin)==1){
  assert(fread(&y,4,1,stdin)==1);
  auto& batch=table[{x,y}];
  for(;;){
   Shape s;int n;
   assert(fread(&s.type,4,1,stdin)==1);if(!s.type)break;
   assert(fread(&s.extent,4,1,stdin)==1&&fread(&n,4,1,stdin)==1&&n>=2&&n<500000);
   s.v.resize(n);assert(fread(s.v.data(),sizeof(P),n,stdin)==size_t(n));
   for(auto p:s.v){s.x0=min(s.x0,p.x);s.y0=min(s.y0,p.y);s.x1=max(s.x1,p.x);s.y1=max(s.y1,p.y);}
   batch.push_back(std::move(s));
  }
 }
 int k=0;
 for(auto& entry:table){
  auto [ix,iy]=entry.first;float x0=ix*1000-12,y0=iy*1000-12;
  vector<Pixel> a(N*N,Pixel{255,0,0,255});
  for(int x=ix-1;x<=ix+1;x++)for(int y=iy-1;y<=iy+1;y++){
   auto iter=table.find({x,y});if(iter==table.end())continue;
   for(auto& s:iter->second)if(s.x1>=x0-20&&s.y1>=y0-20&&s.x0<=x0+N+20&&s.y0<=y0+N+20)fill(a,s,x0,y0);
  }
  for(int sign:{1,-1})for(int j=0;j<N;j++)for(int i=0;i<N;i++){
   int p=sign>0?j*N+i:N*N-1-(j*N+i);
   if(i)blend(a[p],a[p-sign],24);
   if(j)blend(a[p],a[p-sign*N],24);
   if(j&&i)blend(a[p],a[p-sign*(N+1)],34);
   if(j&&i<N-1)blend(a[p],a[p-sign*(N-1)],34);
  }
  uLong bytes=N*N*4,len=compressBound(bytes);
  vector<unsigned char> out(len);assert(compress2(out.data(),&len,(Bytef*)a.data(),bytes,3)==Z_OK);
  char fname[96];snprintf(fname,sizeof(fname),"%d_%d.bin",ix,iy);FILE* f=fopen(fname,"wb");assert(f);
  unsigned int raw=bytes;fwrite(&raw,4,1,f);assert(fwrite(out.data(),1,len,f)==len);fclose(f);
  if(++k%100==0){printf("Compiled %d ground tiles\n",k);fflush(stdout);}
 }
 printf("Done %d\n",k);return k==762?0:1;
}

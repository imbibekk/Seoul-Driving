// Offline metre-space street probe bake. Two interleaved functions over the same continuous local lattice.
// Even-odd scan conversion preserves holes. Ray marches use a 2 m height field and 4 m receiver spacing.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <thread>
#include <vector>
#include <zlib.h>
using namespace std;
struct Vertex {float x,y;};
struct Surface {float height=0;unsigned char r=0,g=0,b=0,occupied=0;};
struct Solid {Surface wall;vector<Vertex> p;vector<int> end;};
struct Tile {int x,y;vector<float> floor;vector<int> ids;};
map<pair<int,int>,Tile> world;
vector<Solid> solids;
constexpr int N=256,Halo=200,Dim=700;
struct Probe {unsigned char r,g,b,sky,e,w,s,n;};
static int encodeUnit(double x){return clamp(int(x*255+.5),0,255);}
void raster(const Solid& block,int ax,int ay,vector<Surface>& buf){
 float y0=1e8,y1=-1e8,x0=1e8,x1=-1e8;
 for(auto p:block.p){y0=min(y0,p.y);y1=max(y1,p.y);x0=min(x0,p.x);x1=max(x1,p.x);}
 if(x0>ax+Dim*2||y0>ay+Dim*2||x1<ax||y1<ay)return;
 vector<double> xs;
 for(int y=max(0,int(floor((y0-ay)*.5)));y<min(Dim,int(ceil((y1-ay)*.5)));y++){
  double h=ay+2*y+1;xs.clear();int first=0;
  for(auto end:block.end){
   for(int i=first,j=end-1;i<end;j=i++){
    auto a=block.p[j],b=block.p[i];
    if((h<a.y)!=(h<b.y))xs.push_back(a.x+(h-a.y)*(b.x-a.x)/(b.y-a.y));
   }
   first=end;
  }
  sort(xs.begin(),xs.end());
  for(size_t i=1;i<xs.size();i+=2){
   int L=max(0,(int)ceil((xs[i-1]-ax-1)*.5)),R=min(Dim,(int)ceil((xs[i]-ax-1)*.5));
   for(int x=L;x<R;x++){auto& s=buf[y*Dim+x];if(!s.occupied||s.height<block.wall.height)s=block.wall;}
  }
 }
}
struct Ray {float x,y;int at[32];};
constexpr int taps[]={1,2,3,4,5,6,7,8,9,10,12,14,16,19,22,25,29,34,40,47,55,65,78};
Ray rays[16];
void bake(const Tile& t){
 vector<Surface> buf(Dim*Dim);
 int ax=t.x*1000-Halo,ay=t.y*1000-Halo;
 for(int j=-1;j<2;++j)for(int i=-1;i<2;i++){
  auto it=world.find({t.x+i,t.y+j});if(it==world.end())continue;
  auto& part=it->second;int baseX=Halo/2+i*500,baseY=Halo/2+j*500;
  for(int y=max(0,baseY);y<min(Dim,baseY+500);y++){
   float f=(y-baseY+.5f)/5.f;int cy=int(f);float v=f-cy;
   for(int x=max(0,baseX);x<min(Dim,baseX+500);x++){
    float q=(x-baseX+.5f)/5.f;int cx=int(q);float u=q-cx;
    auto p=&part.floor[cy*101+cx];
    buf[y*Dim+x].height=(p[0]*(1-u)+p[1]*u)*(1-v)+(p[101]*(1-u)+p[102]*u)*v;
   }
  }
 }
 for(auto id:t.ids)raster(solids[id],ax,ay,buf);
 vector<Probe> out(N*N);vector<int> closed;
 for(int j=0;j<N;++j)for(int i=0;i<N;++i){
  int k=N*j+i,c=(95+j*2)*Dim+95+i*2;
  auto base=buf[c];
  if(base.occupied){closed.push_back(k);continue;}
  float open=0.,radiance[3]{},flux[4]{};
  for(auto& ray:rays){
   // Integrate the projected solid angle of each successive piece of skyline.
   float visible=0;int n=0;
   for(int step:taps){
    auto& wall=buf[c+ray.at[n++]];
    float dz=wall.height-base.height-1.2f;
    if(dz<=0)continue;
    float d=step*2;
    float fraction=dz*dz/(d*d+dz*dz);
    if(fraction<=visible)continue;
    float share=(fraction-visible)/16.f;visible=fraction;
    if(!wall.occupied)continue;
    float r=wall.r/255.f,g=wall.g/255.f,b=wall.b/255.f;
    float a=share*(.46f+.54f*d/(d+dz*.32f));
    radiance[0]+=a*r*r;radiance[1]+=a*g*g;radiance[2]+=a*b*b;
    // Approximate sun exposure of this visible wall by tracing back along the path towards open space.
    float horizon=0;
    for(int s=2;s<=32;s+=3){
     auto& obs=buf[c+ray.at[n-1]-int(round(ray.x*s))-Dim*int(round(ray.y*s))];
     if(obs.occupied)horizon=max(horizon,(obs.height-(base.height+1.2f+dz*.61f))/(s*2.f));
    }
    float energy=a*(r*r*.24f+g*g*.67f+b*b*.09f)/sqrt(1.f+horizon*horizon*3.f);
    flux[ray.x<0?0:1]+=energy*abs(ray.x);flux[ray.y<0?2:3]+=energy*abs(ray.y);
    if(visible>.985)break;
   }
   open+=(1-visible)/16.f;
  }
  out[k]={(uint8_t)encodeUnit(1.7*radiance[0]),(uint8_t)encodeUnit(1.7*radiance[1]),(uint8_t)encodeUnit(1.7*radiance[2]),(uint8_t)max(1,encodeUnit(open)),(uint8_t)encodeUnit(5*flux[0]),(uint8_t)encodeUnit(5*flux[1]),(uint8_t)encodeUnit(5*flux[2]),(uint8_t)encodeUnit(5*flux[3])};
 }
 // Continue nearby exterior values under wall edges, without blurring through buildings.
 for(int pass=0;pass<3;pass++){
  auto old=out;
  for(int k:closed)if(!old[k].sky){
   int count=0,sum[8]={};
   for(int i:{-N,-1,1,N}){
    if(k+i<0||k+i>=N*N||abs((k+i)%N-k%N)>1||!old[k+i].sky)continue;
    auto* s=(unsigned char*)&old[k+i];for(int j=0;j<8;j++)sum[j]+=s[j];count++;
   }
   if(count)for(int j=0;j<8;j++)((unsigned char*)&out[k])[j]=sum[j]/count;
  }
 }
 vector<uint8_t> bytes(N*N*8);
 for(int k=0;k<N*N;k++){
  if(!out[k].sky)out[k].sky=156;
  for(int j=0;j<8;j++)bytes[(j/4*N*N+k)*4+j%4]=((uint8_t*)&out[k])[j];
 }
 int size=(int)bytes.size();uLongf sz=compressBound(size);vector<unsigned char> encoded(sz);
 if(compress2(encoded.data(),&sz,bytes.data(),size,4)!=Z_OK)abort();
 ofstream f(to_string(t.x)+"_"+to_string(t.y)+".bin",ios::binary);
 f.write((char*)&size,4);f.write((char*)encoded.data(),sz);if(!f)abort();
}
int main(int argc,char** argv){
 ifstream f(argv[1],ios::binary);
 auto get=[&](auto& v){if(!f.read((char*)&v,sizeof(v)))abort();};
 int nt;get(nt);vector<Tile*> jobs;
 for(int i=0;i<nt;i++){int x,y;get(x);get(y);auto& t=world[{x,y}];t.x=x;t.y=y;t.floor.resize(10201);f.read((char*)t.floor.data(),40804);jobs.push_back(&t);}
 for(;;){
  int n;get(n);if(!n)break;
  Solid b;get(b.wall);b.end.resize(n);for(auto& x:b.end)get(x);
  b.p.resize(b.end.back());f.read((char*)b.p.data(),b.p.size()*8);
  float loX=1e8,loY=1e8,hiX=-1e8,hiY=-1e8;
  for(auto p:b.p){loX=min(loX,p.x);loY=min(loY,p.y);hiX=max(hiX,p.x);hiY=max(hiY,p.y);}
  for(int y=floor((loY-Halo)/1000);y<=floor((hiY+Halo)/1000);y++)for(int x=floor((loX-Halo)/1000);x<=floor((hiX+Halo)/1000);x++){
   auto it=world.find({x,y});if(it!=world.end())it->second.ids.push_back(solids.size());
  }
  solids.push_back(std::move(b));
 }
 for(int i=0;i<16;i++){
  auto& r=rays[i];float angle=(i+.5)*M_PI/8;r.x=cos(angle);r.y=sin(angle);int k=0;
  for(int s:taps)r.at[k++]=int(round(r.x*s))+Dim*int(round(r.y*s));
 }
 atomic<int> next(0);vector<thread> pool;
 for(int j=0;j<min(8u,max(1u,thread::hardware_concurrency()));++j)pool.emplace_back([&](){for(;;){int k=next++;if(k>=nt)break;if(k%50==0)cerr<<"tile "<<k<<"/"<<nt<<"\n";bake(*jobs[k]);}});
 for(auto& t:pool)t.join();
 cerr<<"surfaces "<<solids.size()<<", tiles "<<nt<<"\n";
}

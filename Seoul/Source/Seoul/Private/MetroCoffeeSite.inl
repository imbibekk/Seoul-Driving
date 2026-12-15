struct CoffeeSite{
 int tx,ty,building,sign,edge,id;double x,y,u,v,width;const TCHAR* name;
 P origin()const{return P(x,y);}
 P axis()const{return P(u,v);}
 P inward()const{return P(-v,u);}
 P at(double across,double deep)const{return origin()-axis()*across+inward()*deep;}
 P local(P p)const{return P((origin()-p)|axis(),(p-origin())|inward());}
 bool permits(P p,double radius)const{
  P pt=local(p);
  return radius<.49&&FMath::Abs(pt.X)<3.66&&pt.Y>-.61&&pt.Y<6.52&&!SeoulCoffee::solid(pt.X,pt.Y,radius,id);
 }
};
static const CoffeeSite coffeeSites[]={
 #include "CoffeePlaces.inl"
};
static_assert(sizeof(coffeeSites)/sizeof(CoffeeSite)==25);

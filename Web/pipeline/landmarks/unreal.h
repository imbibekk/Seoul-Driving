// The few Unreal types the native landmark code uses, enough to compile it on its own.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>
using uint8=uint8_t;using uint32=uint32_t;
#define TEXT(x) x
#define UE_LOG(...) do{}while(0)
#define UE_ARRAY_COUNT(a) int(sizeof(a)/sizeof((a)[0]))
constexpr double UE_DOUBLE_PI=3.14159265358979323846;
struct FVector2D{double X=0,Y=0;FVector2D(){}FVector2D(double x,double y):X(x),Y(y){}
 FVector2D operator+(FVector2D o)const{return{X+o.X,Y+o.Y};}FVector2D operator-(FVector2D o)const{return{X-o.X,Y-o.Y};}FVector2D operator-()const{return{-X,-Y};}
 FVector2D operator*(double k)const{return{X*k,Y*k};}FVector2D operator/(double k)const{return{X/k,Y/k};}double operator|(FVector2D o)const{return X*o.X+Y*o.Y;}
 FVector2D& operator+=(FVector2D o){X+=o.X;Y+=o.Y;return *this;}FVector2D& operator-=(FVector2D o){X-=o.X;Y-=o.Y;return *this;}
 double Size()const{return std::hypot(X,Y);}double SizeSquared()const{return X*X+Y*Y;}double GetAbsMax()const{return std::max(std::abs(X),std::abs(Y));}
 FVector2D GetSafeNormal()const{double l=Size();return l<1e-8?FVector2D():FVector2D(X/l,Y/l);}};
inline FVector2D operator*(double k,FVector2D p){return p*k;}
struct FVector{double X=0,Y=0,Z=0;FVector(){}FVector(double x,double y,double z):X(x),Y(y),Z(z){}FVector(FVector2D p,double z):X(p.X),Y(p.Y),Z(z){}
 FVector operator+(FVector o)const{return{X+o.X,Y+o.Y,Z+o.Z};}FVector operator-(FVector o)const{return{X-o.X,Y-o.Y,Z-o.Z};}FVector operator-()const{return{-X,-Y,-Z};}
 FVector operator*(double k)const{return{X*k,Y*k,Z*k};}FVector operator/(double k)const{return{X/k,Y/k,Z/k};}double operator|(FVector o)const{return X*o.X+Y*o.Y+Z*o.Z;}
 FVector operator^(FVector o)const{return{Y*o.Z-Z*o.Y,Z*o.X-X*o.Z,X*o.Y-Y*o.X};}double Size()const{return std::sqrt(*this|*this);}
 FVector GetSafeNormal()const{double l=Size();return l<1e-8?FVector():*this/l;}bool Normalize(){*this=GetSafeNormal();return true;}bool IsNearlyZero()const{return Size()<1e-4;}};
inline FVector operator*(double k,FVector p){return p*k;}
struct FIntPoint{int X=0,Y=0;FIntPoint(){}FIntPoint(int x,int y):X(x),Y(y){}bool operator==(FIntPoint o)const{return X==o.X&&Y==o.Y;}};
struct FColor{uint8 R=255,G=255,B=255,A=255;FColor(){}FColor(uint8 r,uint8 g,uint8 b):R(r),G(g),B(b){}static const FColor White;};inline const FColor FColor::White{};
template<class T>struct TArray:std::vector<T>{int Num()const{return int(this->size());}void Add(const T& v){this->push_back(v);}bool IsValidIndex(int i)const{return i>=0&&i<Num();}void Reset(){this->clear();}};
namespace FMath{
 inline double Cos(double a){return std::cos(a);}inline double Sin(double a){return std::sin(a);}inline double Pow(double a,double b){return std::pow(a,b);}
 inline double Abs(double a){return std::abs(a);}inline int Abs(int a){return std::abs(a);}inline double Square(double a){return a*a;}
 inline int RoundToInt(double a){return int(std::floor(a+.5));}inline int CeilToInt(double a){return int(std::ceil(a));}inline int FloorToInt(double a){return int(std::floor(a));}inline double FloorToDouble(double a){return std::floor(a);}
 template<class A,class B>auto Max(A a,B b){using C=std::common_type_t<A,B>;return std::max<C>(a,b);}template<class A,class B>auto Min(A a,B b){using C=std::common_type_t<A,B>;return std::min<C>(a,b);}
 inline double Min3(double a,double b,double c){return std::min({a,b,c});}inline double Max3(double a,double b,double c){return std::max({a,b,c});}
 template<class A,class B,class C>double Clamp(A v,B l,C h){return std::max<double>(l,std::min<double>(v,h));}
 template<class T>T Lerp(T a,T b,double t){return a+(b-a)*t;}}

// Field references in Grounding/Stations.csv. These are modeled sections
// and colours. Only platform plan lengths and positions come from the ways.
template<class Strip,class Beam>
void stationBay(const RailStop& stop,int index,double a,double d,int bay,
                const Strip& strip,const Beam& beam){
 const bool river=index==7||index==8||index==9;
 const bool low=index==5||index==9;
 const bool blue=index==0||index==5||index==7||index==8;
 const bool ceramic=index==10||index==11;
 const uint32 skin=low?0xcfc1a6:ceramic?0xe3e3df:index==12?0xc3b9a9:0xcdd4d3;
 const uint32 eave=blue?0x2873a1:low?0x718383:index==1?0x42785e:0x84959b;
 const double half=(d-a)*.5,mid=(a+d)*.5;
 auto band=[&](double y,double z,double w,double h,uint32 tint,int mat=Heritage){
  strip(a,d,y,z,w,h,tint,mat);
 };
 auto post=[&](double x,double y,double z,double l,double w,double h,uint32 tint,int mat=Heritage){
  beam(x,y,z,l,w,h,tint,mat);
 };
 // The Hanyang building has its own full roof and entrance walls.
 if(index==6)return;
 band(0.,6.89,8.396,.36,0x586269);
 band(0.,7.25,19.96,.126,0xd2d6d1);
 band(0.,6.695,8.09,.185,0xabadab);
 // A shallow horizontal seam all the way along each fascia. Deliberately
 // keep the contact-wire envelope free to the centre of the island.
 if((bay&1)==0)post(a,0.,6.56,.23,17.68,.247,0x768282);
 for(int side:{-1,1}){
  const double y=side*9.284;
  band(side*9.93,6.25,.143,1.237,eave);
  band(side*9.987,6.284,.141,.106,0x434f56);
  band(side*9.982,7.363,.195,.142,0xc1c9c7,MetalTint);
  band(side*9.303,6.942,1.15,.306,0x919b9a);
  // Pale bands, inset strip glazing and a reveal between ceramic courses.
  band(y,-1.47,.256,2.776,skin);
  band(y*1.017,-1.39,.161,.126,0x5a6363);
  band(y*1.011,1.286,.199,.17,0x798684,MetalTint);
  band(y,1.445,.114,1.02,ceramic?0x70948f:0x436468,AtriumPane);
  band(y*1.006,2.43,.23,.119,0x586d70);
  band(y,2.545,.212,low?.78:ceramic?1.53:1.04,skin);
  band(y*1.011,2.563,.041,.043,0x747e7d);
  band(y,5.67,.245,.994,skin);
  band(y*1.003,5.61,.312,.123,0x425056);
  for(int j=0;j<4;j++){
   const double s=a+j*half*.5;
   post(s,y,1.26,.061,.241,1.27,0xb3c0bf,MetalTint);
   if(ceramic)post(s,y*1.013,-1.22,.037,.056,2.498,0x9da2a0);
  }
  post(a,y*1.006,-1.49,.126,.36,8.12,0x939f9f);
  post(a,y,4.,.109,1.08,.123,0x667473);
  post(mid,side*7.23,6.393,2.61,.137,.09,0xdce5df);
  if((bay&3)==0){
   // Narrow utility duct and brackets below the gutter.
   post(a,y*1.026,-1.88,.146,.135,8.393,0x748289,MetalTint);
   for(double h:{-.45,2.51,5.32})post(a,y*1.026,h,.224,.233,.088,0x4a5152);
  }
  // The Guro footbridge crosses both walls at s=1180.25. Open only
  // the bay where its glazed ends join the station concourse.
  const bool bridgeMouth=index==8&&FMath::Abs(mid-1180.25)<half+1.85;
  if(river&&!bridgeMouth){
   // Enclosed concourse above the cycleways. Keep its slab above the
   // channel and separate from the two highway decks alongside it.
   const double v=side*8.964;
   band(v,-4.21,.394,1.689,low?0xb4a488:0x9ea6a5);
   band(v,-2.522,.163,1.065,low?0x497576:0x506975,AtriumPane);
   band(v,-2.586,.431,.121,0x596868);
   band(v,-4.12,.467,.072,0x717a7b);
   if(index==8||index==7)band(v*1.027,-3.774,.118,.858,0xb1866a);
   post(a,v,-4.35,.25,.566,3.09,0x88918e);
   for(int j=1;j<4;j++)post(a+j*half*.5,v,-2.512,.069,.29,1.073,0xb8c6c5);
  }
 }
 if(river){
  band(0.,-4.55,18.17,.342,0x98978d);
  band(0.,-1.738,18.62,.32,0x88928e);
  if(index==8&&FMath::Abs(mid-1180.25)<half+1.85){
   post(1180.25,0.,-1.895,.774,17.67,.146,0x586664);
   for(double sign:{-1.,1.})post(1180.25,sign*4.77,-1.942,.196,4.22,.071,0xf3fffe,Light);
  }
  post(a,0.,-4.88,.526,18.13,.365,0x898882);
  for(int side:{-1,1}){
   band(side*7.484,-4.72,.137,.17,0x60605d);
   band(side*7.31,-4.704,.087,.157,0x757c78);
  }
  if(FMath::Abs(a-stop.s+stop.half)<.02||FMath::Abs(d-stop.s-stop.half)<.02)
   post(mid<stop.s?a:d,0.,-4.54,.298,18.154,3.1,skin);
 }
 if((bay&1)==0){
  band(0.,7.385,.165,.081,0x8b918d);
  for(double y:{-7.1,-4.71,4.71,7.1})band(y,7.37,.092,.06,0x969f9c);
 }
}

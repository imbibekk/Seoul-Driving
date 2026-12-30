// Reproducible AA and streaming warm-up for visual inspection of changed sites.
// Positions are in the same metric city frame as the street ground survey.
bool portraitSurvey=false;
void portraitTest(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 struct Frame{P eye,aim;double height,target;};
 const Frame shots[]={
  {{6328,12674},{6354,12659},2.25,3.25},{{6347,12705},{6340,12670},23.,1.},
  {{3969.86,385.4},{3968,363},2.25,1.6},{{3881.48,385},{3884,366},2.45,1.95},
  {{1375,384},{1312,389},1.87,1.85},{{1290,405},{1372,398},1.85,1.88},
  {{1340,421},{1337,386},39.,0.},{{-4681,9738},{-4696,9723},2.38,1.26},
  {{-4704,9722},{-4658,9716},18.,1.},{{-3073,2915},{-3103,2901},2.3,1.66},
  {{-3110,2881},{-3092,2905},38.,0.},{{7042,1123},{6997,1086},2.19,1.76},
  {{3803.25,408},{3805,386},2.2,2.8},{{3812,407},{3806,386},21.,0.},
  {{-4309,34},{-4340,6},5.5,1.7},{{-4312,-28},{-4330,14},44.,1.},
  {{368,2988},{390,2960},36.,.4},{{3008,-2996},{3018,-3028},26.,1.},
  {{7724,-459},{7674,-469},6.,2.},{{11130,6897},{11107,6877},14.,1.},
  {{11138,6872},{11088,6889},7.4,1.},
  {{11120,6875},{11086,6888},5.31,2.95},{{11089,6886},{11122,6872},3.18,7.22},
  {{7650,-461.46},{7708,-470.03},2.16,2.13},{{7666,-450},{7675,-476},26.,0.},
  {{-9008,7440},{-8988,7461},7.5,6.1},{{-8975,7442},{-8990,7456},34.,5.},
  {{-5241,9366},{-5184,9365},3.1,1.3},{{-5206,9329},{-5207,9367},43.,0.},
  {{1369,1924},{1360,1945},3.3,2.},{{994,3385},{998,3356},3.7,1.4},
  {{-2751,6359},{-2784,6365},5.1,2.},{{-4107,4893},{-4129,4905},14.,10.},
  {{-2205,1741},{-2169,1715},6.2,2.},{{-4342,100},{-4331,106},9.,1.5},
  {{5861,-11763},{5873,-11755},5.,1.},{{-4782,-3614},{-4775,-3598},6.,1.5},
  {{-2112,1684},{-2170,1718},3.,1.5},{{-5198,9392},{-5164,9364},23.,1.},
  {{3200.7,-1976.3},{3223,-1944},2.4,1.1},{{3230,-1950},{3213,-1956},15.,1.},
  {{3278,-1910},{3250,-1912},2.3,1.8},{{3225,-1911},{3258,-1926},33.,2.},
  {{-5225,9359},{-5183,9378},2.55,4.8},{{-5303,9394},{-5359,9440},25.,11.},
  {{-4641,9830},{-4711,9735},13.65,6.},{{-7435,8201},{-7447,8178},2.5,6.},
  {{5907,2165},{5895,2126},7.7,7.2},{{5917,2104},{5890,2043},20.,6.},
  {{5941,2536},{5930,2441},2.5,9.1},{{5970,2781},{6024,2854},30.,8.},
  {{5958,-8710},{5881,-8718},18.,7.},{{9103,-10835},{9106,-10854},3.1,6.},
  {{11264,6142},{11295,6209},4.3,7.},{{11250,6500},{11288,6418},12.,4.},
  {{5764,-8676},{5818,-8693},18.,6.},{{-4636,9904},{-4603,9861},16.,6.},
  {{-7478,7907},{-7456,8013},18.,1.},{{9140,-10913},{9146,-10879},15.,2.}
 };
 int only=-1;
 FParse::Value(FCommandLine::Get(),TEXT("FieldShot="),only);
 const int total=int(UE_ARRAY_COUNT(shots));
 if(stage==0){stage=1;clock=0.;shot=only<0?0:only;}
 if(shot>=total||(only>=0&&shot!=only)){
  UE_LOG(LogTemp,Display,TEXT("PORTRAIT_COMPLETE next=%d"),shot);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 const auto& still=shots[shot];
 if(stage==1){
  if(!jump(still.eye,0)){
   UE_LOG(LogTemp,Error,TEXT("PORTRAIT_FAILED row=%d"),shot);
   stage=9;FPlatformMisc::RequestExit(false);return;
  }
  hide=true;first=false;aerial=false;car.walking=false;
  illuminate(0);camera(0);owner->CarBody->SetVisibility(false,true);stage=2;
 }
 const V eye=pos(still.eye,terrain(still.eye)+still.height);
 const V aim=pos(still.aim,terrain(still.aim)+still.target);
 owner->Eye->SetWorldLocationAndRotation(eye*100.,(aim-eye).Rotation());
 owner->Eye->SetFieldOfView(still.height>15.?67.f:79.f);
 clock+=dt;
 if(clock<.91)return;
 UE_LOG(LogTemp,Display,TEXT("PORTRAIT row=%d street=%.2f roof=%.2f"),shot,eye.Z,aim.Z);
 shutter(review/FString::Printf(TEXT("Street-%d.png"),shot));++shot;clock=0.;stage=1;
}

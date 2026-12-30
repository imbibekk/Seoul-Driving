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
  {{-3110,2881},{-3092,2905},38.,0.},{{7042,1123},{6997,1086},2.19,1.76}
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

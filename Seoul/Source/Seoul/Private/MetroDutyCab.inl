// The cab shares the car's render targets while the bus has control. The outer
// camera is on the door side so a stopped driver can see the full boarding area.
UProceduralMeshComponent* dutyDash=nullptr;
int curbFrames=0;
double nextCurb=0;
void stowDutyCab(){
 if(dutyDash)dutyDash->SetVisibility(false);
 if(backGlass)panels[1]->SetVisibility(false);
}
bool prepareDutyCab(){
 if(dutyDash)return true;
 if(!setupCab())return false;
 Builder b(V::ZeroVector);
 auto box=[&](uint32 color,double x,double y,double z,double width,double depth,double height){
  b.ink(color);b.box(Heritage,P(x,y),z,depth,width,height);
 };
 box(0x252932,5.018,-.48,1.132,1.39,.356,.29);
 box(0x464f54,4.938,-.49,1.398,1.33,.21,.032);
 box(0x242a2e,5.093,-.63,1.413,.426,.131,.192);
 box(0x121518,5.068,-.63,1.60,.461,.134,.018);
 box(0x444d53,5.068,-.63,1.617,.454,.13,.007);
 box(0x191f20,5.095,-.15,1.386,.379,.122,.242);
 box(0x363d42,5.097,-.15,1.627,.373,.08,.009);
 for(int i=0;i<9;i++){
  box(0x0d1015,4.871,-1.12+.026*i,1.448,.021,.049,.066);
  box(i==1||i==4?0x78d9a1:0x607079,4.843,-1.12+.026*i,1.49,.014,.011,.009);
 }
 for(int i=0;i<4;i++){
  box(0x121719,4.838,-.32+.089*i,1.35,.075,.057,.06);
  box(i==3?0xd94d36:0x798c96,4.802,-.32+.089*i,1.38,.057,.016,.025);
 }
 auto screen=[&](int mat,double x,double y,double z,double a,double h){
  b.face(mat,V(x,y+a*.5,z),V(x,y-a*.5,z),V(x,y-a*.5,z+h),V(x,y+a*.5,z+h),P(1.,1.),P(0.,0.));
 };
 screen(Ground,5.024,-.63,1.433,.394,.158);
 screen(Park,5.028,-.15,1.448,.35,.171);
 dutyDash=b.finish(owner,false);
 if(!dutyDash)return false;
 dutyDash->SetReceivesDecals(false);
 for(int j=0;j<2;j++){
  auto* mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_DashMap.M_DashMap"));if(!mat)return false;
  auto* f=UMaterialInstanceDynamic::Create(mat,owner);if(!f)return false;
  f->SetTextureParameterValue(TEXT("Feed"),owner->SeatScreens[j?2:0]);
  f->SetScalarParameterValue(TEXT("Gain"),j?1.24:1.28);dutyDash->SetMaterial(j,f);
 }
 backGlass->HideComponent(dutyDash);
 return true;
}
void dutyInstruments(){
 auto* rt=owner->SeatScreens[0].Get();
 const FLinearColor ice(.86,.961,1.),ink(.076,.92,.804),amber(1.,.52,.085);
 UKismetRenderingLibrary::ClearRenderTarget2D(owner,rt,FLinearColor(.002,.009,.012));
 FDrawToRenderTargetContext batch;UCanvas* page=nullptr;P span;
 UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(owner,rt,page,span,batch);
 if(!page)return;
 auto word=[&](FString str,double x,double y,double em,FLinearColor tint){
  page->K2_DrawText(GEngine->GetLargeFont(),str,P(x,y),P(em,em),tint,0,FLinearColor::Transparent,P(0,0),true,true);
 };
 for(int i=0;i<48;i++){
  double x=37.+12*i;
  page->K2_DrawLine(P(x,29),P(x,43),7.,i<duty.speed*3.6*.8?ink:FLinearColor(.056,.117,.128));
 }
 word(FString::FromInt(FMath::RoundToInt(FMath::Abs(duty.speed)*3.6)),324,121,5.68,ice);
 word(TEXT("km/h"),324,208,1.51,ink);
 word(duty.reverse?TEXT("R"):duty.state==SeoulDuty::Approach?TEXT("D"):TEXT("P"),99,119,3.61,ink);
 word(FString::Printf(TEXT("%.0f m"),FMath::Abs(dutyLeft())),517,121,1.85,amber);
 word(TEXT("STOP"),517,178,1.11,ice);
 UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(owner,batch);
}
void dutyCab(double dt){
 hideCab();if(!prepareDutyCab())return;
 auto pose=coach->GetComponentQuat();
 auto local=[&](double x,double y,double z){return coach->GetComponentLocation()+pose.RotateVector(V(x,y,z)*100.);};
 dutyDash->SetWorldLocationAndRotation(coach->GetComponentLocation(),pose);dutyDash->SetVisibility(true);
 panels[1]->SetVisibility(true);
 panels[1]->SetWorldLocationAndRotation(local(4.858,-.628,1.381),pose*FRotator(-49.,0,duty.steer*540.).Quaternion());
 nextCurb-=dt;
 if(nextCurb<=0.||dt==0){
  backGlass->SetWorldLocationAndRotation(local(5.4,1.79,2.54),pose*FRotator(-24.,175.,0.).Quaternion());
  backGlass->CaptureScene();curbFrames++;nextCurb=.077;
 }
 dutyInstruments();
 owner->Eye->SetWorldLocationAndRotation(local(4.548,-.625,1.781),pose*FRotator(-13.7,3.62,0.).Quaternion());
 owner->Eye->SetFieldOfView(105.f);
}

// Measure the actual two-channel render path at one road stop per district.
 bool soundSurvey=false;
 int stereoSamples=0;
 void soundSurveyTick(){
  if(shot>=25){
   if(shot==25){
    UE_LOG(LogTemp,Display,TEXT("SOUND_OK districts=%d stereo_frames=%d rate=%d"),shot,stereoSamples,SeoulAcoustics::Rate);
    ++shot;FPlatformMisc::RequestExit(false);
   }
   return;
  }
  aerial=map=false;
  if(!jump(stops[shot].point,shot)){
   UE_LOG(LogTemp,Error,TEXT("SOUND_FAIL travel district=%d"),shot);FPlatformMisc::RequestExit(false);return;
  }
  constexpr int hours[]={3056,4196,2973};
  pulseHour(hours[shot%3]);camera(0.);
  double power=0.,width=0.;int peak=0,clipping=0;
  int16 waveform[2048];
  for(int n=0;n<64;n++){
   bustle(1024./24000.);footfall(1024./24000.);
   stereoStreet(waveform,1024,.09,false);
   if(n<16)continue;
   for(int j=0;j<2048;j+=2){
    int a=waveform[j],b=waveform[j+1];
    peak=FMath::Max(peak,FMath::Max(FMath::Abs(a),FMath::Abs(b)));
    clipping+=FMath::Abs(a)>=32767||FMath::Abs(b)>=32767;
    width+=FMath::Square(double(a-b));power+=double(a)*a+double(b)*b;
    ++stereoSamples;
   }
  }
  UE_LOG(LogTemp,Display,TEXT("SOUND_DISTRICT id=%d hour=%d peak=%d rms=%.2f side=%.2f clips=%d echo_ms=%.2f,%.2f"),
    shot,dateIndex,peak,sqrt(power/98304.),sqrt(width/49152.),clipping,echoLag[0]/24.,echoLag[1]/24.);
  if(peak<100||clipping||width<1.||!std::isfinite(returns[0]+returns[1])){
   UE_LOG(LogTemp,Error,TEXT("SOUND_FAIL signal district=%d"),shot);FPlatformMisc::RequestExit(false);return;
  }
  ++shot;
 }

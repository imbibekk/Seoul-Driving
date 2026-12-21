// Acoustic sources follow live vehicles, active subway entrances and mapped cafes.
// Render 24 kHz stereo interleaved PCM. Film export retains its mono mix.
 struct AcousticSource{double level=0.,pan=0.,open=1.,hz=0.;};
 struct StreetVoice{double l=0.,r=0.,low=0.,phase=0.,tone=0.,cut=0.;};
 StreetVoice voices[3];
 double wallDelay[2][4096]{},returns[2]{};
 double roomLow[2]{},voiceTime=0.,liftGain=0.,gust=0.;
 uint32 streetNoise=174105;int delayHead=0;
 bool soundBlock(P p)const{
  for(const auto& pair:tiles){
   const Tile& t=pair.Value;if((p-t.origin-P(500.,500.)).GetAbsMax()>733.)continue;
   if(const auto* ids=t.boundsIndex.Find(t.bin(p)))
    for(int id:*ids)if(t.blocks[id].hit(p,.12))return true;
  }
  return false;
 }
 void stereoStreet(int16* interleaved,int frames,double pedal,bool brake){
  int16 mono[1024];check(frames<=1024);streetSound(mono,frames,pedal,brake);
  P listener=here();V axis3=owner->Eye->GetRightVector();
  P right(axis3.X,axis3.Y);right.Normalize();
  AcousticSource sounds[3];double enclosure[2]{};
  if(!map&&!aerial&&!onBoat&&!onTrain&&!baselineLight){
   P targets[3]{};double ranges[3]={58.,46.,28.};
   auto consider=[&](P at,int id,double freq){
    double distance=(at-listener).Size();
    if(distance<ranges[id]){targets[id]=at;ranges[id]=distance;sounds[id].hz=freq;}
   };
   for(const auto& m:traffic)if(m.live)consider(m.point,0,73.+FMath::Min(83.,m.speed*4.9));
   const auto k=sampleBin(listener);
   for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++)
    if(auto* entries=doors25.Find(k+FIntPoint(x,y)))for(auto& entry:*entries)consider(entry.p,1,176.+entry.station%21);
   for(const auto& cafe:coffeeSites)consider(cafe.origin(),2,315.+cafe.id%17);
   for(int id=0;id<3;id++)if(sounds[id].hz>0.){
    double d=ranges[id];P ray=(targets[id]-listener)/FMath::Max(.01,d);
    auto& s=sounds[id];s.pan=FMath::Clamp(ray|right,-1.,1.);
    for(double j=1.3;j<d-.85;j+=1.6)if(soundBlock(listener+ray*j)){s.open=.14;break;}
    const double power[]={2700.,1570.,1120.};
    const double reach[]={58.,46.,28.};
    s.level=power[id]*(1.-d/reach[id])/(1.+.073*d)*(.21+.79*s.open)*(car.walking?1.:.55);
    if(id==1&&year25&&(moment%24<5&&moment%24>=1))s.level=0.;
   }
   for(int side=0;side<2;side++)for(double j=2.;j<=22.;j+=2.){
    if(soundBlock(listener+right*(side?j:-j))){enclosure[side]=.196-.0067*j;break;}
   }
  }
  const bool inCab=touring63&&ride63>0.,highRoof=touring63&&stop63==2&&!inCab;
  const bool room=(!highRoof&&touring63)||(car.walking&&nearCoffee(listener));
  const double atten=inCab?.09:room?.46:highRoof?.18:1.;
  const double haze=room?.093:highRoof?.13:1.;
  const double showLevel=riverShow()==1?FMath::Max(0.,1.-(listener-showCentre(1)).Size()/2950.):0.;
  for(int k=0;k<frames;k++){
   double output[2]={double(mono[k]),double(mono[k])};
   if(runPhase==RunPhase::Ride){
    double speed=FMath::Abs(car.speed);
    rideHz+=.0018*(74.+speed*26.-rideHz);
    rollSound=fmod(rollSound+rideHz*2.*PI/24000.,2.*PI);
    double tone=(121.+speed*36.)*(sin(rollSound)+.23*sin(rollSound*3.));
    output[0]+=tone;output[1]+=tone*.90;
   }
   if(atVenue()){
    double beat=fmod(voiceTime,.5),kick=exp(-beat*12.);
    double bass=kick*2540.*sin(beat*348.+2.5*sin(beat*62.));
    double gain=.21+.79*FMath::SmoothStep(.7,8.,runSite().local(here()).Y);
    for(int ear=0;ear<2;ear++)output[ear]=output[ear]*.19+gain*(bass+351.*sin(voiceTime*414.+ear*.81)+gust*2397.*exp(-fmod(beat+.125,.25)*22.));
   }
   if(runPhase!=RunPhase::Free&&dispatchPing<.31){
    double t=dispatchPing+k/24000.;
    double ping=1044.*sin(t*4146.)*exp(-11.*t)+(t>.10?735.*sin((t-.1)*6220.)*exp(-17.*(t-.1)):0.);
    output[0]+=ping;output[1]+=ping;
   }
   for(int id=0;id<3;id++){
    auto& s=sounds[id];auto& v=voices[id];
    streetNoise=streetNoise*1664525u+1013904223u;
    double noise=(streetNoise>>8)/8388608.-1.;
    v.tone+=.002*(s.hz-v.tone);v.phase+=v.tone*2.*PI/24000.;
    v.cut+=.003*(s.open-v.cut);
    double signal=id==0?.67*sin(v.phase)+.31*sin(v.phase*2.01)+noise*.65:
     id==1?.44*sin(v.phase)+noise*(.65+.38*sin(v.phase*.018)):
     .38*sin(v.phase+sin(v.phase*.027)*1.6)+.7*noise;
    v.low+=(signal-v.low)*(.055+.46*v.cut);
    v.l+=.0024*(s.level*sqrt(.5-.465*s.pan)-v.l);v.r+=.0024*(s.level*sqrt(.5+.465*s.pan)-v.r);
    output[0]+=v.l*v.low;output[1]+=v.r*v.low;
   }
   for(int side=0;side<2;side++){
    if(!side){
     voiceTime+=1./24000.;liftGain+=.00038*((inCab?1.:0.)-liftGain);
     gust+=.014*((streetNoise>>8)/8388608.-1.-gust);
    }
    double atTime=k/24000.;
    double tapAge=jointAge+atTime;
    output[side]+=jointVolume*6820.*exp(-tapAge*24.)*sin(tapAge*435.+side*.31);
    if(showLevel>0.){
     double tail=fmod(eventAge+atTime+.614*10.-(listener-showCentre(1)).Size()/343.,.614);
     if(tail>0.)output[side]+=showLevel*exp(-tail*8.6)*(3990.*sin(tail*283.+side*.21)+8100.*gust);
    }
    roomLow[side]+=haze*(output[side]-roomLow[side]);
    output[side]=roomLow[side]*atten+liftGain*(379.*sin(voiceTime*377.+side*.37)+177.*sin(voiceTime*753.96)+1097.*gust);
    if(inCab){
     double bell=elapsed63-ride63-2.18+atTime;
     if(bell>0.)output[side]+=2040.*exp(-2.7*bell)*(sin(4142.*bell)+.45*sin(6221.*bell));
    }
    if(highRoof)output[side]+=gust*(1690.+440.*sin(voiceTime*1.3+side));
    returns[side]+=.0013*((inCab?.19:room?.258:highRoof?.02:enclosure[side])-returns[side]);
    double reflected=wallDelay[side][(delayHead+4096-(side?1093:773))&4095]+.43*wallDelay[1-side][(delayHead+4096-1681)&4095];
    if(room)reflected+=.68*wallDelay[1-side][(delayHead+4096-(inCab?213:side?488:374))&4095];
    double value=output[side]+reflected*returns[side];
    wallDelay[side][delayHead]=value;
    interleaved[k*2+side]=int16(FMath::Clamp(value,-32767.,32767.));
   }
   delayHead=(delayHead+1)&4095;
  }
 }

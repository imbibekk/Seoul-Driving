// Moving sources, mapped entrances and shops. Delays use scene metres and
// the same KST weather sample as the tyres. Gains are designed, not measured.
 struct AcousticSource{
  double level=0.,pan=0.,open=1.,hz=0.,speed=0.,lt=0.,rt=0.,left=0.,right=0.,spray=0.;
 };
 struct StreetVoice{
  double l=0.,r=0.,low=0.,phase=0.,tone=0.,cut=0.,tread=0.,spray=0.,lt=0.,rt=0.;
  double history[32]{};
 };
 StreetVoice voices[4];
 double wallDelay[2][4096]{},returns[2]{},echoLag[2]={773.,1093.};
 double roomLow[2]{},voiceTime=0.,liftGain=0.,gust=0.,tyreLow[2]{},tyreHigh[2]{},tyreHiss=0.;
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
  if(hallIndex>=0){
   const double side=(SeoulHall::bar-hallPoint.X)*-sin(hallYaw)/5.;
   const int arrivalIn=hallTrain<0?3600:hallTrain-(hallMinute%1440)*60-hallSecond;
   double near=FMath::SmoothStep(9.,24.,hallPoint.X);
   hallAmbience.mix(interleaved,frames,side,near*(arrivalIn<75?.86:.18));return;
  }
  int16 mono[1024];check(frames<=1024);streetSound(mono,frames,pedal,brake);
  P listener=here();V axis3=owner->Eye->GetRightVector();
  P right(axis3.X,axis3.Y);right.Normalize();
  const bool outside=!map&&!aerial&&!onBoat&&!onTrain&&!baselineLight;
  const double air=SeoulAcoustics::celsiusSpeed(dateIndex<0?20.:double(archive[dateIndex].temperature));
  auto under=outside?layerAt(listener,lastZ):RoadLevels::Hit{};
  const bool tunnel=under.road&&under.road->covered()&&!under.road->apron(under.index);
  const auto water=pavement(tunnel);
  const P earSpeed=riding?busU*trip.velocity:P(cos(car.heading),sin(car.heading))*car.speed;
  const double hiss=outside&&!car.walking?SeoulAcoustics::spray(car.speed,water.wet,water.snow)*(cabVisible?510.:1060.):0.;
  AcousticSource sounds[4];double enclosure[2]{},travel[2]={773.,1093.};
  if(outside){
   constexpr double reach[]={58.,46.,28.,71.};
   P targets[4]{},velocities[4]{};double ranges[4]={58.,46.,28.,71.},height[4]{};
   auto consider=[&](P at,int id,double freq,P velocity=P(0.,0.),double rise=0.){
    double distance=FMath::Sqrt((at-listener).SizeSquared()+rise*rise);
    if(distance<ranges[id]){
     targets[id]=at;ranges[id]=distance;sounds[id].hz=freq;velocities[id]=velocity;height[id]=rise;
    }
   };
   for(const auto& m:traffic)if(m.live)consider(m.point,0,73.+FMath::Min(83.,m.speed*4.9),m.heading*m.speed,m.z+.137-lastZ);
   if(service>=0&&!riding)consider(busP,3,48.+trip.velocity*2.8,busU*trip.velocity,busZ-lastZ);
   if(!tunnel){
    const auto binKey=sampleBin(listener);
    for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++)
     if(auto* entries=doors25.Find(binKey+FIntPoint(x,y)))for(auto& entry:*entries)consider(entry.p,1,176.+entry.station%21);
    for(const auto& cafe:coffeeSites)consider(cafe.origin(),2,315.+cafe.id%17);
   }
   for(int id=0;id<4;id++)if(sounds[id].hz>0.){
    double d=ranges[id];P ray=(targets[id]-listener)/FMath::Max(.01,d);
    auto& s=sounds[id];s.pan=FMath::Clamp(ray|right,-1.,1.);
    s.hz*=SeoulAcoustics::shift(air,earSpeed|ray,velocities[id]|ray);
    s.speed=velocities[id].Size();
    s.spray=SeoulAcoustics::spray(s.speed,water.wet,water.snow);
    // A vehicle below a flyover is audible through a floor, not a
    // second vehicle at the same street position.
    if(FMath::Abs(height[id])>3.4)s.open=tunnel?.037:.19;
    if(!tunnel)for(double j=1.3;j<d-.85;j+=1.6)if(soundBlock(listener+ray*j)){s.open*=.14;break;}
    constexpr double power[]={2590.,1570.,1120.,2940.};
    s.level=power[id]*(1.-d/reach[id])/(1.+.073*d)*(.11+.89*s.open)*(car.walking&&!riding?1.:cabVisible?.34:.55);
    if(id==1&&year25&&(moment%24<5&&moment%24>=1))s.level=0.;
    s.left=s.level*sqrt(.5-.465*s.pan);s.right=s.level*sqrt(.5+.465*s.pan);
    s.lt=SeoulAcoustics::earDelay(air,s.pan);s.rt=SeoulAcoustics::earDelay(air,-s.pan);
   }
   for(int side=0;side<2;side++){
    const double sign=side?1.:-1.;
    if(tunnel){
     double wall=FMath::Clamp(under.half-sign*under.lateral,.65,24.);
     travel[side]=SeoulAcoustics::reflection(air,wall);enclosure[side]=.31;
    }else for(double j=2.;j<=24.;j+=2.){
     if(!soundBlock(listener+right*(sign*j)))continue;
     double wall=j;
     for(double strideM:{1.,.5,.25})if(soundBlock(listener+right*(sign*(wall-strideM))))wall-=strideM;
     travel[side]=SeoulAcoustics::reflection(air,wall);enclosure[side]=.19-.0067*wall;break;
    }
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
   tyreHiss+=.0014*(hiss-tyreHiss);
   for(int id=0;id<4;id++){
    const auto& s=sounds[id];auto& v=voices[id];
    streetNoise=streetNoise*1664525u+1013904223u;
    double noise=(streetNoise>>8)/8388608.-1.;
    v.tone+=.002*(s.hz-v.tone);v.phase+=v.tone*2.*PI/24000.;
    v.cut+=.003*(s.open-v.cut);v.tread+=.069*(noise-v.tread);v.spray+=.0016*(s.spray-v.spray);
    double signal=id==0?.67*sin(v.phase)+.31*sin(v.phase*2.01)+noise*.21:
     id==1?.44*sin(v.phase)+noise*(.65+.38*sin(v.phase*.018)):
     id==2?.38*sin(v.phase+sin(v.phase*.027)*1.6)+.7*noise:
     .57*sin(v.phase)+.33*sin(v.phase*3.)+.23*sin(v.phase*6.)+v.tread;
    signal+=v.spray*(noise-v.tread);
    v.low+=(signal-v.low)*(.055+.46*v.cut);
    v.l+=.0024*(s.left-v.l);v.r+=.0024*(s.right-v.r);
    v.lt+=.005*(s.lt-v.lt);v.rt+=.005*(s.rt-v.rt);
    const int head=delayHead&31;v.history[head]=v.low;
    output[0]+=v.l*SeoulAcoustics::tap(v.history,head,v.lt);
    output[1]+=v.r*SeoulAcoustics::tap(v.history,head,v.rt);
   }
   for(int side=0;side<2;side++){
    streetNoise=streetNoise*1664525u+1013904223u;
    double tyreNoise=(streetNoise>>8)/8388608.-1.;
    tyreLow[side]+=.052*(tyreNoise-tyreLow[side]);
    tyreHigh[side]+=(cabVisible?.21:.53)*(tyreNoise-tyreHigh[side]);
    output[side]+=tyreHiss*(tyreHigh[side]-tyreLow[side]);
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
    // Slew the delay to avoid hard discontinuities between facade samples.
    double target=room?(inCab?242.:side?661.:575.):travel[side];
    echoLag[side]+=FMath::Clamp(.00063*(target-echoLag[side]),-.072,.072);
    double reflected=SeoulAcoustics::tap(wallDelay[side],delayHead,echoLag[side])+
     .43*SeoulAcoustics::tap(wallDelay[1-side],delayHead,echoLag[side]*.72+486.);
    if(room)reflected+=.68*wallDelay[1-side][(delayHead+4096-(inCab?213:side?488:374))&4095];
    double value=output[side]+reflected*returns[side];
    wallDelay[side][delayHead]=value;
    interleaved[k*2+side]=int16(FMath::Clamp(value,-32767.,32767.));
   }
   delayHead=(delayHead+1)&4095;
  }
 }

// Acoustic sources follow live vehicles, active subway entrances and mapped cafes.
// Render 24 kHz stereo interleaved PCM. Film export retains its mono mix.
 struct AcousticSource{double level=0.,pan=0.,open=1.,hz=0.;};
 struct StreetVoice{double l=0.,r=0.,low=0.,phase=0.,tone=0.,cut=0.;};
 StreetVoice voices[3];
 double wallDelay[2][4096]{},returns[2]{};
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
  for(int k=0;k<frames;k++){
   double output[2]={double(mono[k]),double(mono[k])};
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
    returns[side]+=.0013*(enclosure[side]-returns[side]);
    double reflected=wallDelay[side][(delayHead+4096-(side?1093:773))&4095]+.43*wallDelay[1-side][(delayHead+4096-1681)&4095];
    double value=output[side]+reflected*returns[side];
    wallDelay[side][delayHead]=value;
    interleaved[k*2+side]=int16(FMath::Clamp(value,-32767.,32767.));
   }
   delayHead=(delayHead+1)&4095;
  }
 }

int bikeMenuIndex()const{return stationDigits.IsEmpty()?cycleStops[cycleChoice]:dockNumber(FCString::Atoi(*stationDigits));}
void bikeInput(APlayerController* pc,double dt){
 auto hit=[pc](FKey k){return pc->WasInputKeyJustPressed(k);};
 auto down=[pc](FKey k){return pc->IsInputKeyDown(k);};
 if(hit(EKeys::Tab)){cycleMenu=!cycleMenu;stationDigits.Reset();cycleChoice=docks[rental].district;return;}
 if(cycleMenu){
  if(hit(EKeys::Escape)){cycleMenu=false;return;}
  const FKey num[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
  const FKey pad[]={EKeys::NumPadZero,EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
  for(int j=0;j<10;j++)if((hit(num[j])||hit(pad[j]))&&stationDigits.Len()<5)stationDigits+=FString::FromInt(j);
  if(hit(EKeys::BackSpace)&&!stationDigits.IsEmpty())stationDigits.LeftChopInline(1);
  if(hit(EKeys::Up)||hit(EKeys::Down)){stationDigits.Reset();cycleChoice=(cycleChoice+(hit(EKeys::Down)?1:24))%25;}
  int index=bikeMenuIndex();
  if(hit(EKeys::P)&&index>=0){beginLink(docks[index].district);return;}
  if(hit(EKeys::Enter)&&index>=0)startBike(index);
  if(hit(EKeys::G)&&index>=0){cycleTarget=index;cycleCourse=-1;cycleMenu=false;}
  return;
 }
 if(hit(EKeys::Escape)){leaveBike(false);return;}
 if(hit(EKeys::E)){
  if(leaveBike(true))return;
  cycleMsg=bicycle.speed>.31?TEXT("Stop before docking"):TEXT("Move within 9 m of a station");cycleHint=2.;
 }
 if(hit(EKeys::R)){if(cycleCourse>=0)beginLink(cycleCourse);else startBike(rental);return;}
 if(hit(EKeys::G)){cycleCourse=-1;cycleTarget=closestDock(here(),rental);}
 if(hit(EKeys::H))cycleSound.ring();
 if(hit(EKeys::B))hide=!hide;
 if(hit(EKeys::J))illuminate((mood+1)%3);
 if(hit(EKeys::N)){muted=!muted;owner->StreetMix->SetVolumeMultiplier(muted?0.f:.8f);}
 if(hit(EKeys::V)){cycleCam=(cycleCam+1)%3;cycleOrbit=lookCycle=0.;}
 float dx=0,dy=0;pc->GetInputMouseDelta(dx,dy);
 if(down(EKeys::LeftMouseButton)){cycleOrbit+=dx*.005;lookCycle=FMath::Clamp(lookCycle-dy*.003,-.46,.46);}
 else{cycleOrbit*=exp(-5*dt);lookCycle*=exp(-5*dt);}
 bool brake=down(EKeys::SpaceBar)||down(EKeys::S);
 pedal(dt,down(EKeys::W),brake,double(down(EKeys::D))-double(down(EKeys::A)));
 cycleFrame(dt);audio(0.,false);
}

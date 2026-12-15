// The five-digit numbers are in-game lookup keys. They are unrelated to postal codes.
struct Address {P point;int district;};
TArray<Address> addresses;
FString homeDigits;
bool addressReview=false;
bool readAddresses(){
 Bytes data;
 if(!data.load(TEXT("address.bin"))||data.i()!=0x41445031)return false;
 int n=data.i();
 if(n<=0||n>89999||data.b.Num()!=8+12*n)return false;
 addresses.Reserve(n);
 for(int i=0;i<n;i++){
  P pt0=data.point();int ix=data.i();
  if(pt0.ContainsNaN()||pt0.GetAbsMax()>20100.||ix<0||ix>=25||!available.Contains(cell(pt0)))return false;
  addresses.Add({pt0,ix});
 }
 if(checking)UE_LOG(LogTemp,Display,TEXT("ADDRESS_BOOK %d"),addresses.Num());
 return data.n==data.b.Num();
}
void digitHome(int val){
 if(val<0){homeDigits.LeftChopInline(FMath::Min(1,homeDigits.Len()));return;}
 if(homeDigits.Len()>=5)homeDigits.Reset();
 homeDigits.AppendChar(TCHAR('0'+val));
}
const Address* findHome()const{
 if(homeDigits.Len()!=5)return nullptr;
 int n=FCString::Atoi(*homeDigits)-10001;
 return addresses.IsValidIndex(n)?&addresses[n]:nullptr;
}
bool goHome(bool pathOnly){
 auto* rec=findHome();
 if(!rec){flash(TEXT("Check the apartment code"));return false;}
 if(riding||withBus||job.live()){flash(TEXT("Finish your trip first"));return false;}
 FString label=stops[rec->district].name+TEXT("  /  ")+homeDigits;
 if(pathOnly){
  if(!guide(rec->point,label))return false;
  aerial=false;orbit=0.;flash(TEXT("Route to ")+label);return true;
 }
 if(!jump(rec->point,rec->district)){flash(TEXT("No street nearby"));return false;}
 flash(label);return true;
}
void addressTest(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("ADDRESS_FAIL %d %s"),shot,why);stage=9;FPlatformMisc::RequestExit(false);};
 const int numbers[]={
 #include "MetroAddressList.inl"
 };
 static_assert(UE_ARRAY_COUNT(numbers)==25);
 if(shot==25){
  UE_LOG(LogTemp,Display,TEXT("ADDRESS_OK %d %s"),addresses.Num(),*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 if(stage==0){
  homeDigits=TEXT("00000");if(findHome()){fail(TEXT("invalid"));return;}
  digitHome(7);digitHome(-1);if(homeDigits.Len()){fail(TEXT("delete"));return;}
  for(auto c:FString::FromInt(numbers[shot]))digitHome(c-'0');
  auto* row=findHome();
  if(!row||row->district!=shot){fail(TEXT("lookup"));return;}
  if(shot==0){
   if(!goHome(true)||!routing()){fail(TEXT("directions"));return;}
   UE_LOG(LogTemp,Display,TEXT("ADDRESS_ROUTE %.1f"),gps.length());clearRoute();
  }
  if(!goHome(false)){fail(TEXT("travel"));return;}
  double gap=(here()-row->point).Size();
  if(gap>186.){fail(TEXT("distance"));return;}
  UE_LOG(LogTemp,Display,TEXT("ADDRESS_VISIT %d %d gap %.2f"),shot,numbers[shot],gap);
  bustle(.05);footfall(.05);camera(0);clock=0;stage=1;
 }
 clock+=dt;
 if(clock<.65)return;
 if(shot==12){map=true;shutter(review/TEXT("AddressMap.png"));}
 else map=false;
 shot++;stage=0;
}

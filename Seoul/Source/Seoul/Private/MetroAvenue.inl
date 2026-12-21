// Selection records are keyed by the source tree index, not by ordinal
// among visible trees. A culled street never shifts its neighbours' data.
struct TreeCut {int species,shape;float x,y,wide,tall,turn,scale;};
TMap<FIntPoint,TMap<int,TreeCut>> treeCuts;
int treeChecks=0,treeOrigins=0,treeApplied=0,treeHeld=0;
TArray<float> sampledPlacement;
bool readAvenue(){
 if(!nativeSites||noDistricts||FParse::Param(FCommandLine::Get(),TEXT("BeforeAvenue")))return true;
 Bytes data;
 if(!data.load(TEXT("Avenue.bin"))||data.i()!=0x53544331)return false;
 treeChecks=data.i();treeOrigins=data.i();
 if(treeChecks<=0||treeOrigins<treeChecks||treeOrigins>1000000||data.b.Num()!=12+44*treeChecks)return false;
 for(int k=0;k<treeChecks;k++){
  int x=data.i(),y=data.i(),id=data.i();
  auto entry=data.get<TreeCut>();static_assert(sizeof(TreeCut)==32);
  auto& group=treeCuts.FindOrAdd({x,y});
  if(group.Contains(id)||id<0||entry.species<0||entry.species>10||entry.shape<0||entry.shape>3||
     !(entry.turn>=0&&entry.turn<=360&&entry.wide>=.38&&entry.wide<=1.47&&entry.tall>=.40&&entry.tall<=1.79)||
     !(entry.scale==0.f||(entry.scale>.67f&&entry.scale<=1.f)))return false;
  group.Add(id,entry);
 }
 return data.n==data.b.Num();
}
bool applyAvenue(const TreeCut& cut,FIntPoint key,int id,int species,P p,V& size,int& style,double& headingTree){
 if(species!=cut.species||(p-P(cut.x,cut.y)).GetAbsMax()>.008||
    FMath::Abs(cut.wide-size.X)>.0002||FMath::Abs(cut.tall-size.Z)>.0002){
  UE_LOG(LogTemp,Error,TEXT("AVENUE_SOURCE_CHANGED %d_%d:%d at %.3f %.3f"),key.X,key.Y,id,p.X,p.Y);
  return false;
 }
 headingTree=cut.turn;size.X*=cut.scale;size.Y*=cut.scale;style=cut.shape;
 if(verifyGrade){treeApplied++;if(!cut.scale)treeHeld++;}
 return true;
}

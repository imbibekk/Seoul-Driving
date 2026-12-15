using UnrealBuildTool;
public class Seoul : ModuleRules {
 public Seoul(ReadOnlyTargetRules Target) : base(Target) {
  PCHUsage=PCHUsageMode.UseExplicitOrSharedPCHs;
  PublicDependencyModuleNames.AddRange(new string[]{"Core","CoreUObject","Engine","InputCore","Json","PhysicsCore","ProceduralMeshComponent"});
  if(Target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new string[]{"UnrealEd","MeshDescription","StaticMeshDescription","AssetRegistry"});
 }
}

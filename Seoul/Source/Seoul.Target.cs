using UnrealBuildTool;
public class SeoulTarget : TargetRules {
 public SeoulTarget(TargetInfo Target) : base(Target){
  Type=TargetType.Game;
  DefaultBuildSettings=BuildSettingsVersion.Latest;
  IncludeOrderVersion=EngineIncludeOrderVersion.Latest;
  ExtraModuleNames.Add("Seoul");
 }
}

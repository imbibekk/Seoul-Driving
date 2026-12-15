using UnrealBuildTool;
public class SeoulEditorTarget : TargetRules {
 public SeoulEditorTarget(TargetInfo Target) : base(Target){
  Type=TargetType.Editor;
  DefaultBuildSettings=BuildSettingsVersion.Latest;
  IncludeOrderVersion=EngineIncludeOrderVersion.Latest;
  ExtraModuleNames.Add("Seoul");
 }
}

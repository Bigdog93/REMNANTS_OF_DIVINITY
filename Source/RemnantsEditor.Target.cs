using UnrealBuildTool;

public class RemnantsEditorTarget : TargetRules
{
    public RemnantsEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("Remnants");
    }
}

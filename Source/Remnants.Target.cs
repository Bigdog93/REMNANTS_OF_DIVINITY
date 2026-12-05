using UnrealBuildTool;

public class RemnantsTarget : TargetRules
{
    public RemnantsTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("Remnants");
    }
}

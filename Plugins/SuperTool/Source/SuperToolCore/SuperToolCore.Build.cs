using UnrealBuildTool;

public class SuperToolCore : ModuleRules
{
    public SuperToolCore(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core"
        });
    }
}

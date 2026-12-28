using UnrealBuildTool;

public class Rearline : ModuleRules
{
    public Rearline(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        if (Target.bBuildEditor)
            PrivateDependencyModuleNames.AddRange(new[] { "AnimationCore", "MeshDescription", "StaticMeshDescription", "SkeletalMeshDescription", "SkeletalMeshUtilitiesCommon" });
        PrivateDependencyModuleNames.AddRange(new[] { "AudioMixer", "SlateCore" });
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent" });
    }
}

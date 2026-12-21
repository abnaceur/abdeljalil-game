using UnrealBuildTool;
using System.IO;

public class Tideline : ModuleRules
{
    public Tideline(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;
        bUseUnity = false;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "ProceduralMeshComponent", "RenderCore", "RHI" });
        PrivateIncludePaths.Add(Path.Combine(ModuleDirectory, "Core"));
        if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("PhysicsCore");
    }
}

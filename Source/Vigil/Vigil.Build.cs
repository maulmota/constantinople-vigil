using UnrealBuildTool;
public class Vigil : ModuleRules
{
    public Vigil(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bUseUnity = false;
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "Json", "JsonUtilities",
            "Slate", "SlateCore", "ApplicationCore", "ImageWrapper", "AudioMixer",
            "RenderCore", "RHI", "PhysicsCore", "ProceduralMeshComponent", "Networking", "Sockets", "WebSockets"
        });
        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new[] {
                "UnrealEd", "MeshDescription", "StaticMeshDescription", "SkeletalMeshDescription",
                "SkeletalMeshUtilitiesCommon", "MeshUtilities", "MeshUtilitiesCommon",
                "AssetRegistry", "AnimationCore", "MaterialEditor"
            });
        }
    }
}

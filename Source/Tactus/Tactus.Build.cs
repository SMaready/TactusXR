// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Tactus : ModuleRules
{
    public Tactus(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(
            new string[]
            {
                "Core",
                "CoreUObject",
                "Engine",
                "InputCore",
                "EnhancedInput",        // Input actions + mapping contexts
				"HeadMountedDisplay",   // HMD, tracking origin
				"XRBase",               // UMotionControllerComponent (UE 5.3+)
                "UMG"                   // dashboard widget base class, Widget Component
			}
        );

        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                "Slate",
                "SlateCore",
                "Json"                  // session export
            }
        );
    }
}
// Copyright BaseFPS. All Rights Reserved.

using UnrealBuildTool;

public class BaseFPS : ModuleRules
{
	public BaseFPS(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Module root holds BaseFPS.h (log category); BuildSettingsVersion.V3+ no longer adds it automatically.
		PublicIncludePaths.Add(ModuleDirectory);
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "GameplayAbilities", "GameplayTags" });

		// GameplayTasks: base class of the ability tasks used in .cpp files (UAbilityTask -> UGameplayTask).
		// AnimGraphRuntime: UKismetAnimationLibrary (movement direction) in FPSAnimInstance.cpp.
		PrivateDependencyModuleNames.AddRange(new string[] { "GameplayTasks", "AnimGraphRuntime" });

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}

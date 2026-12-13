// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "Engine/DataAsset.h"
#include "GameplayAbilitySpecHandle.h"
#include "GameplayTagContainer.h"

#include "FPSAbilitySet.generated.h"

class UAbilitySystemComponent;
class UGameplayAbility;
class UGameplayEffect;

/** One ability to grant, and the input tag that presses it (may be empty for abilities without input). */
USTRUCT(BlueprintType)
struct FFPSAbilitySet_GameplayAbility
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category = "Ability")
	TSubclassOf<UGameplayAbility> Ability = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Ability", meta = (Categories = "Input"))
	FGameplayTag InputTag;
};

/** What one GiveToAbilitySystem call granted, so exactly that grant can be taken back. */
USTRUCT()
struct FFPSAbilitySet_GrantedHandles
{
	GENERATED_BODY()

public:
	void AddAbilitySpecHandle(const FGameplayAbilitySpecHandle& Handle);
	void AddGameplayEffectHandle(const FActiveGameplayEffectHandle& Handle);

	/** Server only. Clears the granted abilities and removes the applied effects. Always forgets the handles. */
	void TakeFromAbilitySystem(UAbilitySystemComponent* AbilitySystem);

protected:
	UPROPERTY()
	TArray<FGameplayAbilitySpecHandle> AbilitySpecHandles;

	UPROPERTY()
	TArray<FActiveGameplayEffectHandle> GameplayEffectHandles;
};

/**
 * Abilities and effects granted together. BP_PlayerCharacter references one; the server grants it on possession
 * and takes it back when the pawn is unpossessed, so a respawned pawn never stacks a second copy.
 */
UCLASS(BlueprintType, Const)
class BASEFPS_API UFPSAbilitySet : public UDataAsset
{
	GENERATED_BODY()

public:
	/**
	 * Server only. Grants every entry to AbilitySystem and records the handles in OutGrantedHandles.
	 * SourceObject is stored in each ability spec (e.g. the weapon that granted it); abilities read it with GetSourceObject.
	 */
	void GiveToAbilitySystem(UAbilitySystemComponent* AbilitySystem, FFPSAbilitySet_GrantedHandles& OutGrantedHandles,
		UObject* SourceObject = nullptr) const;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Abilities", meta = (TitleProperty = "Ability"))
	TArray<FFPSAbilitySet_GameplayAbility> GrantedAbilities;

	/** Applied to the owner when granted. Infinite effects stay until TakeFromAbilitySystem removes them. */
	UPROPERTY(EditDefaultsOnly, Category = "Effects")
	TArray<TSubclassOf<UGameplayEffect>> GrantedEffects;
};

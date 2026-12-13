// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/FPSGameplayAbility.h"

#include "FPSGameplayAbility_WeaponFire.generated.h"

class AFPSWeapon;
class UFPSWeaponData;
class UGameplayEffect;
struct FGameplayAbilityTargetDataHandle;
struct FHitResult;

/**
 * One hitscan shot per activation, granted by a weapon (the spec's source object is the AFPSWeapon).
 * Local predicted: the owning client traces from its camera and sends the hit to the server as target data;
 * the server checks the hit and applies DamageEffectClass to the target.
 * Cost is one round from the weapon (spent on the server only); cooldown is the weapon's fire interval.
 * Automatic fire: set bActivateWhileInputHeld in the GA asset and the cooldown paces the shots.
 */
UCLASS()
class BASEFPS_API UFPSGameplayAbility_WeaponFire : public UFPSGameplayAbility
{
	GENERATED_BODY()

public:
	UFPSGameplayAbility_WeaponFire(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	/** Owning client: traces from the controller's view point. A miss fills OutHit with the shot line only. False if it cannot trace. */
	bool TraceShot(const FGameplayAbilityActorInfo& ActorInfo, const AFPSWeapon& Weapon, const UFPSWeaponData& WeaponData,
		FHitResult& OutHit) const;

	/** Server: rejects a hit that starts far from the shooter's view, hits the shooter, is out of range, misses the hit actor or crosses walls. */
	bool IsHitPlausible(const FGameplayAbilityActorInfo& ActorInfo, const UFPSWeaponData& WeaponData, const FHitResult& Hit) const;

	/** Runs on the owning client with its own trace and on the server when the client's target data arrives. Ends the ability. */
	void OnTargetDataReady(const FGameplayAbilityTargetDataHandle& InData, FGameplayTag ApplicationTag);

	/** Server: checks the single hit in TargetData and applies DamageEffectClass to what it hit. */
	void ApplyDamage(const FGameplayAbilityTargetDataHandle& TargetData) const;

protected:
	/** Instant effect that adds the Data.Damage SetByCaller magnitude to the target's Damage meta attribute (GE_Damage). */
	UPROPERTY(EditDefaultsOnly, Category = "Fire")
	TSubclassOf<UGameplayEffect> DamageEffectClass = nullptr;

	/** This activation's binding on the ASC's target data delegate. */
	FDelegateHandle TargetDataDelegateHandle;
};

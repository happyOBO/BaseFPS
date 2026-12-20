// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Character/FPSCharacterTypes.h"

#include "FPSWeaponData.generated.h"

class AFPSWeapon;
class UAnimInstance;
class UAnimMontage;
class UFPSAbilitySet;

/**
 * Definition of one weapon type (DA_Weapon_*): the actor to spawn, the abilities it grants, and its numbers.
 * AFPSCharacter spawns WeaponClass and grants AbilitySet with the spawned weapon as the source object;
 * the fire and reload abilities read the numbers through that weapon.
 */
UCLASS(BlueprintType, Const)
class BASEFPS_API UFPSWeaponData : public UDataAsset
{
	GENERATED_BODY()

public:
	TSubclassOf<AFPSWeapon> GetWeaponClass() const { return WeaponClass; }
	const UFPSAbilitySet* GetAbilitySet() const { return AbilitySet; }
	float GetDamage() const { return Damage; }
	float GetMaxRange() const { return MaxRange; }
	float GetFireInterval() const { return FireInterval; }
	int32 GetMagazineSize() const { return MagazineSize; }
	int32 GetInitialReserveAmmo() const { return InitialReserveAmmo; }
	TSubclassOf<UAnimInstance> GetAnimLayerClass() const { return AnimLayerClass; }
	UAnimMontage* GetReloadMontage() const { return ReloadMontage; }
	const FFPSLocomotionAnims& GetLocomotionAnims() const { return LocomotionAnims; }

protected:
	/** Weapon actor to spawn (BP_Weapon_*). */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TSubclassOf<AFPSWeapon> WeaponClass = nullptr;

	/** Fire and reload abilities with their input tags (DA_AbilitySet_Weapon_*). */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TObjectPtr<UFPSAbilitySet> AbilitySet = nullptr;

	/** Anim layers linked into the holder's body AnimBP while this weapon is held (ABP_WeaponLayers_*, implements ALI_FPSWeaponLayers). */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TSubclassOf<UAnimInstance> AnimLayerClass = nullptr;

	/**
	 * Played on the holder's body mesh by the reload ability; its UpperBody slot track drives the upper body only (AM_*_Reload).
	 * Its length is the reload time. A notify sending Event.Weapon.MagazineInserted marks when the server moves rounds.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimMontage> ReloadMontage = nullptr;

	/** Start and stop clips the holder's body AnimBP plays by distance matching while this weapon is held. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	FFPSLocomotionAnims LocomotionAnims;

	/** Health removed by one hit. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire", meta = (ClampMin = "0.0"))
	float Damage = 20.0f;

	/** Hitscan trace length. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire", meta = (ClampMin = "100.0", Units = "Centimeters"))
	float MaxRange = 10000.0f;

	/** Minimum time between shots. Applied as the fire ability's cooldown. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire", meta = (ClampMin = "0.01", Units = "Seconds"))
	float FireInterval = 0.1f;

	UPROPERTY(EditDefaultsOnly, Category = "Ammo", meta = (ClampMin = "1"))
	int32 MagazineSize = 30;

	/** Rounds outside the magazine when the weapon is spawned. */
	UPROPERTY(EditDefaultsOnly, Category = "Ammo", meta = (ClampMin = "0"))
	int32 InitialReserveAmmo = 90;
};

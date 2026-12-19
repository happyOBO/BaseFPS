// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "FPSWeapon.generated.h"

class UFPSWeaponData;
class USkeletalMeshComponent;

/**
 * A held weapon. The server spawns one per AFPSCharacter, which attaches both meshes on every machine:
 * FirstPersonMesh to its first person mesh (owner only) and WorldMesh to its body mesh (everyone else).
 * Ammo is server state and replicates to the owner only. Fire and reload are abilities granted with this actor as source.
 */
UCLASS(Abstract)
class BASEFPS_API AFPSWeapon : public AActor
{
	GENERATED_BODY()

public:
	AFPSWeapon(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/**
	 * Rebuilds both meshes' render state when the owner arrives on a client. The owner-only and owner-no-see checks use the
	 * owner chain captured when the render state was created; a weapon that arrives before its character would keep the empty
	 * chain, and the engine does not refresh WorldSpaceRepresentation primitives on owner changes (MarkOwnerRelevantComponentsDirty).
	 */
	virtual void OnRep_Owner() override;

	/** Server only. Sets the definition and fills the magazine and the reserve from it. Called once right after spawning. */
	void InitializeWeapon(const UFPSWeaponData* InWeaponData);

	/** Server only. Removes one round from the magazine. */
	void ConsumeRound();

	/** True when the magazine is not full and the reserve has rounds. Uses the replicated counts on the owning client. */
	bool CanReload() const;

	/** Server only. Moves as many reserve rounds as fit into the magazine. */
	void Reload();

	const UFPSWeaponData* GetWeaponData() const { return WeaponData; }
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }
	USkeletalMeshComponent* GetWorldMesh() const { return WorldMesh; }
	int32 GetMagazineAmmo() const { return MagazineAmmo; }
	int32 GetReserveAmmo() const { return ReserveAmmo; }

protected:
	/** Root. Drawn only for the owner with the first person FOV and scale. Mesh is set in BP_Weapon_*. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USkeletalMeshComponent> FirstPersonMesh = nullptr;

	/** Seen by everyone except the owner; re-attached to the character's body mesh. Mesh is set in BP_Weapon_*. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USkeletalMeshComponent> WorldMesh = nullptr;

	/** Set by the server on spawn. Clients need it for the fire interval, range and reload time. */
	UPROPERTY(Transient, Replicated)
	TObjectPtr<const UFPSWeaponData> WeaponData = nullptr;

	UPROPERTY(Transient, Replicated)
	int32 MagazineAmmo = 0;

	UPROPERTY(Transient, Replicated)
	int32 ReserveAmmo = 0;
};

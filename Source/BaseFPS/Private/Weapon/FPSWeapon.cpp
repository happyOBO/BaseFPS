// Copyright BaseFPS. All Rights Reserved.

#include "Weapon/FPSWeapon.h"

#include "BaseFPS.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Net/UnrealNetwork.h"
#include "Weapon/FPSWeaponData.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSWeapon)

AFPSWeapon::AFPSWeapon(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = false;

	bReplicates = true;

	// The owning character attaches the meshes on every machine (AFPSCharacter::OnRep_Weapon), so movement is not replicated.
	SetReplicatingMovement(false);

	// Relevant exactly when the owning character is.
	bNetUseOwnerRelevancy = true;

	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonMesh"));
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetRootComponent(FirstPersonMesh);

	// WorldSpaceRepresentation implies owner-no-see, the same as the character's body mesh.
	WorldMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WorldMesh"));
	WorldMesh->SetupAttachment(FirstPersonMesh);
	WorldMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;
	WorldMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
}

void AFPSWeapon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ThisClass, WeaponData);

	// Other players never need someone else's ammo count.
	DOREPLIFETIME_CONDITION(ThisClass, MagazineAmmo, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ThisClass, ReserveAmmo, COND_OwnerOnly);
}

void AFPSWeapon::OnRep_Owner()
{
	Super::OnRep_Owner();

	// The scene proxy copies the owner chain once, so a new owner only takes effect after the render state is rebuilt.
	if (IsValid(FirstPersonMesh))
	{
		FirstPersonMesh->MarkRenderStateDirty();
	}

	if (IsValid(WorldMesh))
	{
		WorldMesh->MarkRenderStateDirty();
	}
}

void AFPSWeapon::InitializeWeapon(const UFPSWeaponData* InWeaponData)
{
	if (!HasAuthority())
	{
		return;
	}

	if (!IsValid(InWeaponData))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: InitializeWeapon called without weapon data"), *GetNameSafe(this));
		return;
	}

	WeaponData = InWeaponData;
	MagazineAmmo = InWeaponData->GetMagazineSize();
	ReserveAmmo = InWeaponData->GetInitialReserveAmmo();
}

void AFPSWeapon::ConsumeRound()
{
	if (!HasAuthority())
	{
		return;
	}

	MagazineAmmo = FMath::Max(MagazineAmmo - 1, 0);
}

bool AFPSWeapon::CanReload() const
{
	if (!IsValid(WeaponData))
	{
		return false;
	}

	return MagazineAmmo < WeaponData->GetMagazineSize() && ReserveAmmo > 0;
}

void AFPSWeapon::Reload()
{
	if (!HasAuthority())
	{
		return;
	}

	if (!CanReload())
	{
		return;
	}

	const int32 RoundsToLoad = FMath::Min(WeaponData->GetMagazineSize() - MagazineAmmo, ReserveAmmo);
	MagazineAmmo += RoundsToLoad;
	ReserveAmmo -= RoundsToLoad;
}

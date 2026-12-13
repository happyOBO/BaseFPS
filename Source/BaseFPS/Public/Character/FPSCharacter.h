// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSAbilitySet.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "GameplayTagContainer.h"

#include "FPSCharacter.generated.h"

class AFPSWeapon;
class UAbilitySystemComponent;
class UCameraComponent;
class UFPSInputConfig;
class UFPSWeaponData;
class UInputComponent;
class USkeletalMeshComponent;
struct FInputActionValue;

/**
 * BaseFPS character base. Movement replication comes from ACharacter / UCharacterMovementComponent.
 * The inherited Mesh is the full body other players see; FirstPersonMesh is drawn only for the owner.
 * The player's AbilitySystemComponent lives on AFPSPlayerState; this pawn registers itself as its avatar.
 */
UCLASS()
class BASEFPS_API AFPSCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AFPSCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void UnPossessed() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	//~ IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }
	UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }
	AFPSWeapon* GetWeapon() const { return Weapon; }

protected:
	/** Server (PossessedBy) and owning/simulated clients (OnRep_PlayerState) both call this. */
	void InitAbilitySystem();

	/** Takes back this pawn's grants and detaches it from the ASC it was initialized with. */
	void UninitAbilitySystem();

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

	/** Presses the granted abilities whose spec carries InputTag: forwards the press if active, activates otherwise. */
	void Input_AbilityInputTagPressed(FGameplayTag InputTag);

	/** Forwards the release to the active abilities whose spec carries InputTag. */
	void Input_AbilityInputTagReleased(FGameplayTag InputTag);

	/** Every frame the input is held: activates the inactive abilities with InputTag whose UFPSGameplayAbility asks for it. */
	void Input_AbilityInputTagHeld(FGameplayTag InputTag);

	/** Server: spawns DefaultWeaponData's weapon if this pawn has none yet, and attaches it. */
	void SpawnDefaultWeapon();

	/** Attaches Weapon's first person mesh to FirstPersonMesh and its world mesh to the body mesh. Runs on every machine. */
	void AttachWeapon();

	/** Links the held weapon's anim layers into the body mesh's anim instance. Called from AttachWeapon on every machine. */
	void LinkWeaponAnimLayers();

	UFUNCTION()
	void OnRep_Weapon();

protected:
	/** Owner-only first person mesh. Copies the body pose through its anim instance. Mesh and anim class are set in BP. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USkeletalMeshComponent> FirstPersonMesh = nullptr;

	/** Attached to the first person mesh head socket and driven by the control rotation. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCameraComponent> FirstPersonCamera = nullptr;

	/** Input actions by tag (DA_InputConfig_Player). Assigned in BP_PlayerCharacter. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UFPSInputConfig> InputConfig = nullptr;

	/** Granted by the server on possession, taken back on unpossession (DA_AbilitySet_Player). */
	UPROPERTY(EditDefaultsOnly, Category = "AbilitySystem")
	TObjectPtr<UFPSAbilitySet> AbilitySet = nullptr;

	/** What AbilitySet granted to the current ASC. Server only. */
	UPROPERTY(Transient)
	FFPSAbilitySet_GrantedHandles GrantedAbilityHandles;

	/** The ASC this pawn was initialized with. Uninit uses it even after PlayerState was cleared or replaced. */
	UPROPERTY(Transient)
	TWeakObjectPtr<UAbilitySystemComponent> CachedAbilitySystem = nullptr;

	/** The weapon spawned on first possession (DA_Weapon_Rifle). Assigned in BP_PlayerCharacter. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TObjectPtr<const UFPSWeaponData> DefaultWeaponData = nullptr;

	/** Socket on both the first person mesh and the body mesh that the weapon meshes attach to. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	FName WeaponSocketName = FName(TEXT("HandGrip_R"));

	/** Spawned and owned by the server; clients attach it when it replicates. Destroyed with this pawn. */
	UPROPERTY(Transient, ReplicatedUsing = OnRep_Weapon)
	TObjectPtr<AFPSWeapon> Weapon = nullptr;

	/** What the weapon's ability set granted to the current ASC, with the weapon as source object. Server only. */
	UPROPERTY(Transient)
	FFPSAbilitySet_GrantedHandles WeaponAbilityHandles;
};

// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/FPSAbilitySet.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Pawn.h"
#include "GameplayTagContainer.h"
#include "MoverInputCmdContext.h"

#include "FPSCharacter.generated.h"

class AFPSWeapon;
class UAbilitySystemComponent;
class UAnimInstance;
class UCameraComponent;
class UCapsuleComponent;
class UFPSInputConfig;
class UFPSMoverComponent;
class UFPSWeaponData;
class UInputComponent;
class USkeletalMeshComponent;
struct FInputActionValue;

/**
 * BaseFPS character base. Movement and its replication come from UFPSMoverComponent (Mover, Network Prediction backend):
 * this pawn turns input into Mover input cmds in ProduceInput, and Mover simulates them on the owner and the server.
 * Mesh is the full body other players see; FirstPersonMesh is drawn only for the owner.
 * The player's AbilitySystemComponent lives on AFPSPlayerState; this pawn registers itself as its avatar.
 */
UCLASS()
class BASEFPS_API AFPSCharacter : public APawn, public IAbilitySystemInterface, public IMoverInputProducerInterface
{
	GENERATED_BODY()

public:
	AFPSCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void UnPossessed() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	//~ IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	//~ IMoverInputProducerInterface
	virtual void ProduceInput_Implementation(int32 SimTimeMs, FMoverInputCmdContext& InputCmdResult) override;

	UCapsuleComponent* GetCapsuleComponent() const { return CapsuleComponent; }
	USkeletalMeshComponent* GetMesh() const { return Mesh; }
	UFPSMoverComponent* GetMoverComponent() const { return MoverComponent; }
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }
	UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }
	AFPSWeapon* GetWeapon() const { return Weapon; }

protected:
	/** Server (PossessedBy) and owning/simulated clients (OnRep_PlayerState) both call this. */
	void InitAbilitySystem();

	/** Takes back this pawn's grants and detaches it from the ASC it was initialized with. */
	void UninitAbilitySystem();

	/** Input handlers only cache state; ProduceInput sends it with the next simulation tick. */
	void Move(const FInputActionValue& Value);
	void MoveCompleted();
	void Look(const FInputActionValue& Value);
	void JumpPressed();
	void JumpReleased();
	void ToggleWalk();
	void ToggleCrouch();
	void CrouchHoldPressed();
	void CrouchHoldReleased();

	/** Presses the granted abilities whose spec carries InputTag: forwards the press if active, activates otherwise. */
	void Input_AbilityInputTagPressed(FGameplayTag InputTag);

	/** Forwards the release to the active abilities whose spec carries InputTag. */
	void Input_AbilityInputTagReleased(FGameplayTag InputTag);

	/** Every frame the input is held: activates the inactive abilities with InputTag whose UFPSGameplayAbility asks for it. */
	void Input_AbilityInputTagHeld(FGameplayTag InputTag);

	/** Server: spawns DefaultWeaponData's weapon if this pawn has none yet, and attaches it. */
	void SpawnDefaultWeapon();

	/**
	 * Matches the body mesh's anim layers to Weapon, then attaches Weapon's first person mesh to FirstPersonMesh and its world
	 * mesh to the body mesh. Runs on every machine, also when Weapon is cleared.
	 */
	void AttachWeapon();

	/**
	 * Links the held weapon's anim layers into the body mesh's anim instance and unlinks the ones linked before, so the body
	 * falls back to its own layer implementations when the weapon goes away. Safe to call again with the same weapon.
	 */
	void RefreshWeaponAnimLayers();

	/** The body mesh recreated its anim instance, which drops every linked layer. Links the held weapon's layers again. */
	UFUNCTION()
	void OnBodyAnimInitialized();

	/** State.Aiming was added to or removed from the ASC. On the locally controlled pawn, starts moving the camera's field of view. */
	void OnAimingTagChanged(const FGameplayTag Tag, int32 NewCount);

	UFUNCTION()
	void OnRep_Weapon();

protected:
	/** Root and Mover's updated component. The default movement set assumes a capsule. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCapsuleComponent> CapsuleComponent = nullptr;

	/** Full body other players see. Also Mover's primary visual component, which it offsets to smooth corrections. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USkeletalMeshComponent> Mesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UFPSMoverComponent> MoverComponent = nullptr;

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

	/** Anim layer class currently linked into the body mesh for Weapon. Unlinked when the weapon changes. Every machine. */
	UPROPERTY(Transient)
	TSubclassOf<UAnimInstance> LinkedAnimLayerClass = nullptr;

	/** Move action value: X is right, Y is forward. Held until the action completes. */
	UPROPERTY(Transient)
	FVector2D CachedMoveInput = FVector2D::ZeroVector;

	UPROPERTY(Transient)
	bool bIsJumpPressed = false;

	/** Set on press, cleared once ProduceInput has sent it, so each press reaches exactly one simulation tick. */
	UPROPERTY(Transient)
	bool bIsJumpJustPressed = false;

	UPROPERTY(Transient)
	bool bWalkToggled = false;

	UPROPERTY(Transient)
	bool bCrouchToggled = false;

	UPROPERTY(Transient)
	bool bCrouchHeld = false;

	/** Camera field of view while aiming. The hip value is the camera's own FieldOfView, read at startup. */
	UPROPERTY(EditDefaultsOnly, Category = "Camera", meta = (ClampMin = "5.0", ClampMax = "170.0", Units = "Degrees"))
	float AimFieldOfView = 65.0f;

	/** How fast the field of view follows aiming (FMath::FInterpTo speed). 0 snaps. */
	UPROPERTY(EditDefaultsOnly, Category = "Camera", meta = (ClampMin = "0.0"))
	float AimFieldOfViewInterpSpeed = 15.0f;

	/** The camera's field of view when not aiming, taken from FirstPersonCamera after the BP's values are applied. */
	UPROPERTY(Transient)
	float HipFieldOfView = 90.0f;

	/** Local view state: true while the ASC carries State.Aiming. Only set on the locally controlled pawn. */
	UPROPERTY(Transient)
	bool bIsAimingView = false;

	/** RegisterGameplayTagEvent handle on CachedAbilitySystem for State.Aiming. */
	FDelegateHandle AimingTagEventHandle;
};

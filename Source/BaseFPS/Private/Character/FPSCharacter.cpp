// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSCharacter.h"

#include "AbilitySystem/Abilities/FPSGameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "BaseFPS.h"
#include "Camera/CameraComponent.h"
#include "Character/FPSMoverComponent.h"
#include "Character/FPSMoverInputs.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "EnhancedInputComponent.h"
#include "FPSGameplayTags.h"
#include "GameFramework/Controller.h"
#include "Input/FPSInputConfig.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "MoverDataModelTypes.h"
#include "Net/UnrealNetwork.h"
#include "Player/FPSPlayerState.h"
#include "Weapon/FPSWeapon.h"
#include "Weapon/FPSWeaponData.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSCharacter)

namespace FPSCharacterPrivate
{
	const FName HeadSocketName(TEXT("head"));

	// ACharacter's subobject names, kept so BP_PlayerCharacter's overrides on the capsule and body mesh carry over.
	const FName CapsuleComponentName(TEXT("CollisionCylinder"));
	const FName MeshComponentName(TEXT("CharacterMesh0"));
	const FName MeshCollisionProfileName(TEXT("CharacterMesh"));

	/** Handles of the granted abilities whose spec carries InputTag. Collected first because activation can change the spec list. */
	void GatherSpecHandlesWithInputTag(const UAbilitySystemComponent& AbilitySystem, const FGameplayTag& InputTag,
		TArray<FGameplayAbilitySpecHandle, TInlineAllocator<4>>& OutSpecHandles)
	{
		for (const FGameplayAbilitySpec& Spec : AbilitySystem.GetActivatableAbilities())
		{
			if (Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
			{
				OutSpecHandles.Add(Spec.Handle);
			}
		}
	}
}

AFPSCharacter::AFPSCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Movement ticks on the Mover component's own tick functions. The actor ticks only while the local camera's field of
	// view moves toward its aiming target (OnAimingTagChanged turns it on, Tick turns it off).
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	// Mover replicates movement through its Network Prediction backend; actor movement replication would fight it.
	SetReplicatingMovement(false);

	// Mover turns the body toward OrientationIntent (the view yaw, sent in ProduceInput). The controller must not also set it.
	bUseControllerRotationYaw = false;

	// Same setup as ACharacter's capsule. Half height matches the mannequin's -96 cm mesh offset set in BP_PlayerCharacter.
	CapsuleComponent = CreateDefaultSubobject<UCapsuleComponent>(FPSCharacterPrivate::CapsuleComponentName);
	CapsuleComponent->InitCapsuleSize(34.0f, 96.0f);
	CapsuleComponent->SetCollisionProfileName(UCollisionProfile::Pawn_ProfileName);
	CapsuleComponent->CanCharacterStepUpOn = ECB_No;
	CapsuleComponent->SetShouldUpdatePhysicsVolume(true);
	CapsuleComponent->SetCanEverAffectNavigation(false);
	CapsuleComponent->bDynamicObstacle = true;
	RootComponent = CapsuleComponent;

	// Same setup as ACharacter's mesh. It is the first mesh under the capsule, so Mover picks it as the visual component to smooth.
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(FPSCharacterPrivate::MeshComponentName);
	Mesh->SetupAttachment(CapsuleComponent);
	Mesh->AlwaysLoadOnClient = true;
	Mesh->AlwaysLoadOnServer = true;
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
	Mesh->bCastDynamicShadow = true;
	Mesh->bAffectDynamicIndirectLighting = true;
	Mesh->PrimaryComponentTick.TickGroup = TG_PrePhysics;
	Mesh->SetCollisionProfileName(FPSCharacterPrivate::MeshCollisionProfileName);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);

	// The body mesh is what other players see; it also casts the owner's shadow.
	// WorldSpaceRepresentation implies owner-no-see (PrimitiveComponent.h), so no separate SetOwnerNoSee.
	Mesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	// Moves the root (its updated component) and creates its Network Prediction backend in InitializeComponent.
	MoverComponent = CreateDefaultSubobject<UFPSMoverComponent>(TEXT("MoverComponent"));

	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonMesh"));
	FirstPersonMesh->SetupAttachment(Mesh);
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(FirstPersonMesh, FPSCharacterPrivate::HeadSocketName);
	FirstPersonCamera->SetRelativeLocationAndRotation(FVector(2.8f, 5.9f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->SetEnableFirstPersonFieldOfView(true);
	FirstPersonCamera->SetEnableFirstPersonScale(true);
	FirstPersonCamera->FirstPersonFieldOfView = 70.0f;
	FirstPersonCamera->FirstPersonScale = 0.6f;
}

void AFPSCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// The mesh created its first anim instance while registering, before this; only later re-creations broadcast to us.
	if (IsValid(Mesh))
	{
		Mesh->OnAnimInitialized.AddDynamic(this, &ThisClass::OnBodyAnimInitialized);
	}

	// BP_PlayerCharacter's camera values are in place by now; aiming returns to this field of view.
	if (IsValid(FirstPersonCamera))
	{
		HipFieldOfView = FirstPersonCamera->FieldOfView;
	}
}

void AFPSCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Only enabled on the locally controlled pawn while the field of view is moving.
	if (!IsValid(FirstPersonCamera))
	{
		SetActorTickEnabled(false);
		return;
	}

	const float TargetFieldOfView = bIsAimingView ? AimFieldOfView : HipFieldOfView;
	const float NewFieldOfView = FMath::FInterpTo(FirstPersonCamera->FieldOfView, TargetFieldOfView, DeltaSeconds, AimFieldOfViewInterpSpeed);
	if (FMath::IsNearlyEqual(NewFieldOfView, TargetFieldOfView, 0.05f))
	{
		FirstPersonCamera->SetFieldOfView(TargetFieldOfView);
		SetActorTickEnabled(false);
		return;
	}

	FirstPersonCamera->SetFieldOfView(NewFieldOfView);
}

void AFPSCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!IsValid(EnhancedInput))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: input component is not a UEnhancedInputComponent"), *GetNameSafe(this));
		return;
	}

	if (!IsValid(InputConfig))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: InputConfig is not set"), *GetNameSafe(this));
		return;
	}

	// Each action binds on its own, so one missing entry does not disable the rest. FindNativeInputActionForTag logs misses.
	const UInputAction* MoveAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_Move);
	if (IsValid(MoveAction))
	{
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ThisClass::Move);
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Completed, this, &ThisClass::MoveCompleted);
	}

	const UInputAction* LookAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_Look);
	if (IsValid(LookAction))
	{
		EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &ThisClass::Look);
	}

	const UInputAction* JumpAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_Jump);
	if (IsValid(JumpAction))
	{
		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &ThisClass::JumpPressed);
		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Completed, this, &ThisClass::JumpReleased);
	}

	const UInputAction* WalkAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_Walk);
	if (IsValid(WalkAction))
	{
		EnhancedInput->BindAction(WalkAction, ETriggerEvent::Started, this, &ThisClass::ToggleWalk);
	}

	const UInputAction* CrouchAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_Crouch);
	if (IsValid(CrouchAction))
	{
		EnhancedInput->BindAction(CrouchAction, ETriggerEvent::Started, this, &ThisClass::ToggleCrouch);
	}

	const UInputAction* CrouchHoldAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_CrouchHold);
	if (IsValid(CrouchHoldAction))
	{
		EnhancedInput->BindAction(CrouchHoldAction, ETriggerEvent::Started, this, &ThisClass::CrouchHoldPressed);
		EnhancedInput->BindAction(CrouchHoldAction, ETriggerEvent::Completed, this, &ThisClass::CrouchHoldReleased);
	}

	for (const FFPSInputAction& Action : InputConfig->GetAbilityInputActions())
	{
		if (!IsValid(Action.InputAction))
		{
			UE_LOG(LogBaseFPS, Warning, TEXT("%s: ability input action for [%s] is not set"), *GetNameSafe(this), *Action.InputTag.ToString());
			continue;
		}

		EnhancedInput->BindAction(Action.InputAction, ETriggerEvent::Started, this, &ThisClass::Input_AbilityInputTagPressed, Action.InputTag);
		EnhancedInput->BindAction(Action.InputAction, ETriggerEvent::Triggered, this, &ThisClass::Input_AbilityInputTagHeld, Action.InputTag);
		EnhancedInput->BindAction(Action.InputAction, ETriggerEvent::Completed, this, &ThisClass::Input_AbilityInputTagReleased, Action.InputTag);
	}
}

void AFPSCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// Server: Super has assigned PlayerState from the new controller.
	InitAbilitySystem();

	// The weapon lives with the pawn; its abilities, like the pawn's own, last while the pawn is possessed.
	SpawnDefaultWeapon();

	// Grants last while this pawn is possessed; UninitAbilitySystem takes them back.
	UAbilitySystemComponent* AbilitySystem = CachedAbilitySystem.Get();
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	if (IsValid(AbilitySet))
	{
		AbilitySet->GiveToAbilitySystem(AbilitySystem, GrantedAbilityHandles);
	}
	else
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: AbilitySet is not set"), *GetNameSafe(this));
	}

	if (!IsValid(Weapon))
	{
		return;
	}

	const UFPSWeaponData* WeaponData = Weapon->GetWeaponData();
	if (!IsValid(WeaponData))
	{
		return;
	}

	const UFPSAbilitySet* WeaponAbilitySet = WeaponData->GetAbilitySet();
	if (!IsValid(WeaponAbilitySet))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: %s has no AbilitySet"), *GetNameSafe(this), *GetNameSafe(WeaponData));
		return;
	}

	// The weapon is the source object, so its fire and reload abilities find it (and its ammo) through their spec.
	WeaponAbilitySet->GiveToAbilitySystem(AbilitySystem, WeaponAbilityHandles, Weapon);
}

void AFPSCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	// Clients: the PlayerState arrived (or changed) through replication.
	InitAbilitySystem();
}

void AFPSCharacter::UnPossessed()
{
	// Before Super: APawn::UnPossessed clears PlayerState, and a destroyed pawn is unpossessed before EndPlay.
	UninitAbilitySystem();

	// Input bound to the old controller may not have completed. A later possession must not send it.
	CachedMoveInput = FVector2D::ZeroVector;
	bIsJumpPressed = false;
	bIsJumpJustPressed = false;
	bCrouchHeld = false;

	Super::UnPossessed();
}

void AFPSCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Covers pawns that are never unpossessed here, such as simulated proxies of other players on a client.
	UninitAbilitySystem();

	if (IsValid(Mesh))
	{
		Mesh->OnAnimInitialized.RemoveDynamic(this, &ThisClass::OnBodyAnimInitialized);
	}

	// The server spawned the weapon for this pawn; clients lose their copy through replication.
	if (HasAuthority() && IsValid(Weapon))
	{
		Weapon->Destroy();
	}

	Weapon = nullptr;

	Super::EndPlay(EndPlayReason);
}

void AFPSCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// Everyone needs it: other players see the world mesh in this character's hand.
	DOREPLIFETIME(ThisClass, Weapon);
}

UAbilitySystemComponent* AFPSCharacter::GetAbilitySystemComponent() const
{
	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	if (!IsValid(FPSPlayerState))
	{
		return nullptr;
	}

	return FPSPlayerState->GetAbilitySystemComponent();
}

void AFPSCharacter::InitAbilitySystem()
{
	AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	UAbilitySystemComponent* AbilitySystem = IsValid(FPSPlayerState) ? FPSPlayerState->GetAbilitySystemComponent() : nullptr;

	// A different PlayerState (or none) replicated in: let go of the ASC this pawn was using first.
	if (CachedAbilitySystem.Get() != AbilitySystem)
	{
		UninitAbilitySystem();
	}

	// Pawns without an AFPSPlayerState (AI, or before replication) have no player ASC; OnRep_PlayerState retries on clients.
	if (!IsValid(FPSPlayerState))
	{
		return;
	}

	if (!IsValid(AbilitySystem))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: %s has no AbilitySystemComponent"), *GetNameSafe(this), *GetNameSafe(FPSPlayerState));
		return;
	}

	AbilitySystem->InitAbilityActorInfo(FPSPlayerState, this);
	CachedAbilitySystem = AbilitySystem;

	// Every machine listens; OnAimingTagChanged acts only on the locally controlled pawn. Init can run again with the same ASC.
	if (!AimingTagEventHandle.IsValid())
	{
		AimingTagEventHandle = AbilitySystem->RegisterGameplayTagEvent(FPSGameplayTags::State_Aiming).AddUObject(this, &ThisClass::OnAimingTagChanged);
	}

	// Montages from abilities play on the actor info's mesh, which InitFromActor takes with FindComponentByClass: the first
	// skeletal mesh created, so the body mesh as long as the constructor creates it before FirstPersonMesh. The first person
	// mesh copies the body pose, so a montage on the body shows on both.
	const TSharedPtr<FGameplayAbilityActorInfo>& ActorInfo = AbilitySystem->AbilityActorInfo;
	ensureMsgf(ActorInfo.IsValid() && ActorInfo->SkeletalMeshComponent.Get() == Mesh,
		TEXT("%s: the ability system plays montages on %s instead of the body mesh"),
		*GetNameSafe(this), ActorInfo.IsValid() ? *GetNameSafe(ActorInfo->SkeletalMeshComponent.Get()) : TEXT("nothing"));
}

void AFPSCharacter::UninitAbilitySystem()
{
	// The ASC this pawn was initialized with, not the current PlayerState's, which may already be cleared or replaced.
	UAbilitySystemComponent* AbilitySystem = CachedAbilitySystem.Get();
	CachedAbilitySystem.Reset();

	// Server: takes back what PossessedBy granted. Clients hold no handles. Forgets the handles even without an ASC.
	GrantedAbilityHandles.TakeFromAbilitySystem(AbilitySystem);
	WeaponAbilityHandles.TakeFromAbilitySystem(AbilitySystem);

	// Without an ASC nothing can end the aim view any more; put the camera back now.
	bIsAimingView = false;
	SetActorTickEnabled(false);
	if (IsValid(FirstPersonCamera))
	{
		FirstPersonCamera->SetFieldOfView(HipFieldOfView);
	}

	if (!IsValid(AbilitySystem))
	{
		AimingTagEventHandle.Reset();
		return;
	}

	// Our own listener, whichever pawn is the avatar now.
	if (AimingTagEventHandle.IsValid())
	{
		AbilitySystem->UnregisterGameplayTagEvent(AimingTagEventHandle, FPSGameplayTags::State_Aiming);
		AimingTagEventHandle.Reset();
	}

	// A respawned pawn may already be the avatar; only detach ourselves.
	if (AbilitySystem->GetAvatarActor() != this)
	{
		return;
	}

	AbilitySystem->SetAvatarActor(nullptr);
}

void AFPSCharacter::SpawnDefaultWeapon()
{
	if (!HasAuthority())
	{
		return;
	}

	// Kept across unpossess and repossess; only the first possession spawns it.
	if (IsValid(Weapon))
	{
		return;
	}

	if (!IsValid(DefaultWeaponData))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: DefaultWeaponData is not set"), *GetNameSafe(this));
		return;
	}

	const TSubclassOf<AFPSWeapon> WeaponClass = DefaultWeaponData->GetWeaponClass();
	if (!IsValid(WeaponClass))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: %s has no WeaponClass"), *GetNameSafe(this), *GetNameSafe(DefaultWeaponData));
		return;
	}

	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return;
	}

	// Owner is this pawn: the owner chain reaches the PlayerController, which owner-only ammo and the owner-only mesh need.
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AFPSWeapon* NewWeapon = World->SpawnActor<AFPSWeapon>(WeaponClass, GetActorTransform(), SpawnParams);
	if (!IsValid(NewWeapon))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: failed to spawn %s"), *GetNameSafe(this), *GetNameSafe(WeaponClass));
		return;
	}

	NewWeapon->InitializeWeapon(DefaultWeaponData);
	Weapon = NewWeapon;

	// The server gets no rep notify for its own write.
	AttachWeapon();
}

void AFPSCharacter::AttachWeapon()
{
	// Before the weapon check: a cleared weapon must take its layers off the body too.
	RefreshWeaponAnimLayers();

	if (!IsValid(Weapon))
	{
		return;
	}

	const FAttachmentTransformRules& AttachRules = FAttachmentTransformRules::SnapToTargetNotIncludingScale;

	// The root (first person mesh) carries the actor; the world mesh moves to the body so other players see it in hand.
	Weapon->AttachToComponent(FirstPersonMesh, AttachRules, WeaponSocketName);

	USkeletalMeshComponent* WeaponWorldMesh = Weapon->GetWorldMesh();
	if (!IsValid(WeaponWorldMesh))
	{
		return;
	}

	WeaponWorldMesh->AttachToComponent(GetMesh(), AttachRules, WeaponSocketName);
}

void AFPSCharacter::RefreshWeaponAnimLayers()
{
	if (!IsValid(Mesh))
	{
		return;
	}

	const UFPSWeaponData* WeaponData = IsValid(Weapon) ? Weapon->GetWeaponData() : nullptr;
	if (IsValid(Weapon) && !IsValid(WeaponData))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: %s has no weapon data to take anim layers from"), *GetNameSafe(this), *GetNameSafe(Weapon));
	}

	const TSubclassOf<UAnimInstance> NewLayerClass = IsValid(WeaponData) ? WeaponData->GetAnimLayerClass() : nullptr;
	if (IsValid(WeaponData) && !IsValid(NewLayerClass))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: %s has no AnimLayerClass"), *GetNameSafe(this), *GetNameSafe(WeaponData));
	}

	// Layers the previous weapon linked go back to the body AnimBP's own implementations.
	if (IsValid(LinkedAnimLayerClass) && LinkedAnimLayerClass != NewLayerClass)
	{
		Mesh->UnlinkAnimClassLayers(LinkedAnimLayerClass);
	}

	LinkedAnimLayerClass = NewLayerClass;

	if (!IsValid(NewLayerClass))
	{
		return;
	}

	// Every machine links the layers on the body mesh. The first person mesh copies the body pose (ABP_FP_Copy), so the arms follow.
	// Safe to repeat for the same class: the engine skips layers already linked to it (UAnimInstance::LinkAnimClassLayers).
	Mesh->LinkAnimClassLayers(NewLayerClass);
}

void AFPSCharacter::OnBodyAnimInitialized()
{
	// The new anim instance starts with the body AnimBP's own layers; LinkedAnimLayerClass still names what the weapon wants.
	RefreshWeaponAnimLayers();
}

void AFPSCharacter::OnAimingTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	// The field of view is the owner's view only. Other machines see the aim through the anim instance.
	if (!IsLocallyControlled())
	{
		return;
	}

	bIsAimingView = NewCount > 0;
	SetActorTickEnabled(true);
}

void AFPSCharacter::OnRep_Weapon()
{
	// Also fires again when a weapon reference that arrived before the weapon actor resolves.
	AttachWeapon();
}

void AFPSCharacter::ProduceInput_Implementation(int32 SimTimeMs, FMoverInputCmdContext& InputCmdResult)
{
	// Runs before each simulation tick for the locally controlled pawn, and on the server for an unpossessed one.
	// It is not run again when the client resimulates: the cmd built here is what gets replayed.
	// Network Prediction ticks before any actor (UnifiedWorldPreActorTick), so the cached input and the control rotation read
	// here are the previous frame's.
	FCharacterDefaultInputs& CharacterInputs = InputCmdResult.InputCollection.FindOrAddMutableDataByType<FCharacterDefaultInputs>();
	FFPSMoverInputs& FPSInputs = InputCmdResult.InputCollection.FindOrAddMutableDataByType<FFPSMoverInputs>();

	// No controller (the server simulating an unpossessed pawn): stand still.
	if (!IsValid(Controller))
	{
		CharacterInputs = FCharacterDefaultInputs();
		FPSInputs = FFPSMoverInputs();
		return;
	}

	const FRotator ControlRotation = Controller->GetControlRotation();
	const FRotator ViewYaw(0.0f, ControlRotation.Yaw, 0.0f);

	// Move intent on the ground plane, in world space: forward and right follow the view yaw.
	const FVector LocalMoveIntent(CachedMoveInput.Y, CachedMoveInput.X, 0.0f);
	CharacterInputs.SetMoveInput(EMoveInputType::DirectionalIntent, ViewYaw.RotateVector(LocalMoveIntent));

	// First person: the body always faces where the camera looks, moving or not.
	CharacterInputs.OrientationIntent = ViewYaw.Vector();
	CharacterInputs.ControlRotation = ControlRotation;
	CharacterInputs.SuggestedMovementMode = NAME_None;
	CharacterInputs.bUsingMovementBase = false;
	CharacterInputs.MovementBase = nullptr;
	CharacterInputs.MovementBaseBoneName = NAME_None;
	CharacterInputs.bIsJumpPressed = bIsJumpPressed;
	CharacterInputs.bIsJumpJustPressed = bIsJumpJustPressed;

	FPSInputs.bWantsToWalk = bWalkToggled;
	FPSInputs.bWantsToCrouch = bCrouchToggled || bCrouchHeld;

	// The sprint ability owns State.Sprinting while active, predicted on this client. Movement follows the tag, so the
	// ability never touches the movement component.
	const UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	FPSInputs.bWantsToSprint = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Sprinting);

	// Same for the aim ability's State.Aiming, which slows the ground speed.
	FPSInputs.bWantsToAim = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Aiming);

	// A press goes out with one simulation tick. Held states carry over, since the game may tick slower than the simulation.
	bIsJumpJustPressed = false;
}

void AFPSCharacter::Move(const FInputActionValue& Value)
{
	CachedMoveInput = Value.Get<FVector2D>();
}

void AFPSCharacter::MoveCompleted()
{
	CachedMoveInput = FVector2D::ZeroVector;
}

void AFPSCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D LookInput = Value.Get<FVector2D>();

	AddControllerYawInput(LookInput.X);
	AddControllerPitchInput(LookInput.Y);
}

void AFPSCharacter::JumpPressed()
{
	// Only a fresh press jumps; key repeat while held does not.
	bIsJumpJustPressed = !bIsJumpPressed;
	bIsJumpPressed = true;
}

void AFPSCharacter::JumpReleased()
{
	// bIsJumpJustPressed stays set until ProduceInput sends it, so a tap shorter than one simulation tick still jumps.
	bIsJumpPressed = false;
}

void AFPSCharacter::ToggleWalk()
{
	bWalkToggled = !bWalkToggled;
}

void AFPSCharacter::ToggleCrouch()
{
	bCrouchToggled = !bCrouchToggled;
}

void AFPSCharacter::CrouchHoldPressed()
{
	bCrouchHeld = true;
}

void AFPSCharacter::CrouchHoldReleased()
{
	bCrouchHeld = false;
}

void AFPSCharacter::Input_AbilityInputTagPressed(FGameplayTag InputTag)
{
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	TArray<FGameplayAbilitySpecHandle, TInlineAllocator<4>> SpecHandles;
	FPSCharacterPrivate::GatherSpecHandlesWithInputTag(*AbilitySystem, InputTag, SpecHandles);

	// Mirrors the release handler: the spec records the press (InputPressed, which input tasks read), an active ability
	// gets InputPressed, and an inactive one is activated. Each spec is looked up again because activation can change the list.
	for (const FGameplayAbilitySpecHandle& SpecHandle : SpecHandles)
	{
		FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecFromHandle(SpecHandle);
		if (Spec == nullptr)
		{
			continue;
		}

		AbilitySystem->AbilitySpecInputPressed(*Spec);
		if (!Spec->IsActive())
		{
			// LocalPredicted abilities run here first and ask the server to run them too.
			AbilitySystem->TryActivateAbility(SpecHandle);
		}
	}
}

void AFPSCharacter::Input_AbilityInputTagReleased(FGameplayTag InputTag)
{
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	TArray<FGameplayAbilitySpecHandle, TInlineAllocator<4>> SpecHandles;
	FPSCharacterPrivate::GatherSpecHandlesWithInputTag(*AbilitySystem, InputTag, SpecHandles);

	// The spec list can change while abilities end, so look each one up again by handle.
	for (const FGameplayAbilitySpecHandle& SpecHandle : SpecHandles)
	{
		FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecFromHandle(SpecHandle);
		if (Spec == nullptr)
		{
			continue;
		}

		// Calls InputReleased on the active instances; inactive specs only clear their pressed flag.
		AbilitySystem->AbilitySpecInputReleased(*Spec);
	}
}

void AFPSCharacter::Input_AbilityInputTagHeld(FGameplayTag InputTag)
{
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	TArray<FGameplayAbilitySpecHandle, TInlineAllocator<4>> SpecHandles;
	FPSCharacterPrivate::GatherSpecHandlesWithInputTag(*AbilitySystem, InputTag, SpecHandles);

	// Lyra's WhileInputActive: keeps trying while the key is down; the ability's cooldown paces it (automatic fire).
	for (const FGameplayAbilitySpecHandle& SpecHandle : SpecHandles)
	{
		const FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecFromHandle(SpecHandle);
		if (Spec == nullptr)
		{
			continue;
		}

		if (Spec->IsActive())
		{
			continue;
		}

		const UFPSGameplayAbility* AbilityCDO = Cast<UFPSGameplayAbility>(Spec->Ability);
		if (!IsValid(AbilityCDO))
		{
			continue;
		}

		if (!AbilityCDO->ShouldActivateWhileInputHeld())
		{
			continue;
		}

		AbilitySystem->TryActivateAbility(SpecHandle);
	}
}

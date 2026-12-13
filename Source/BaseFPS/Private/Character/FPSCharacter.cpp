// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSCharacter.h"

#include "AbilitySystemComponent.h"
#include "BaseFPS.h"
#include "Camera/CameraComponent.h"
#include "Character/FPSCharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "EnhancedInputComponent.h"
#include "FPSGameplayTags.h"
#include "Input/FPSInputConfig.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Player/FPSPlayerState.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSCharacter)

namespace FPSCharacterPrivate
{
	const FName HeadSocketName(TEXT("head"));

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
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UFPSCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	// Movement ticks on UCharacterMovementComponent; the actor itself has nothing to tick.
	PrimaryActorTick.bCanEverTick = false;

	// Half height matches the mannequin's -96 cm mesh offset set in BP_PlayerCharacter.
	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// The inherited body mesh is what other players see; it also casts the owner's shadow.
	// WorldSpaceRepresentation implies owner-no-see (PrimitiveComponent.h), so no separate SetOwnerNoSee.
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonMesh"));
	FirstPersonMesh->SetupAttachment(GetMesh());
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
	}

	const UInputAction* LookAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_Look);
	if (IsValid(LookAction))
	{
		EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &ThisClass::Look);
	}

	const UInputAction* JumpAction = InputConfig->FindNativeInputActionForTag(FPSGameplayTags::Input_Jump);
	if (IsValid(JumpAction))
	{
		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	}

	for (const FFPSInputAction& Action : InputConfig->GetAbilityInputActions())
	{
		if (!IsValid(Action.InputAction))
		{
			UE_LOG(LogBaseFPS, Warning, TEXT("%s: ability input action for [%s] is not set"), *GetNameSafe(this), *Action.InputTag.ToString());
			continue;
		}

		EnhancedInput->BindAction(Action.InputAction, ETriggerEvent::Started, this, &ThisClass::Input_AbilityInputTagPressed, Action.InputTag);
		EnhancedInput->BindAction(Action.InputAction, ETriggerEvent::Completed, this, &ThisClass::Input_AbilityInputTagReleased, Action.InputTag);
	}
}

void AFPSCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// Server: Super has assigned PlayerState from the new controller.
	InitAbilitySystem();

	// Grants last while this pawn is possessed; UninitAbilitySystem takes them back.
	UAbilitySystemComponent* AbilitySystem = CachedAbilitySystem.Get();
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	if (!IsValid(AbilitySet))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: AbilitySet is not set"), *GetNameSafe(this));
		return;
	}

	AbilitySet->GiveToAbilitySystem(AbilitySystem, GrantedAbilityHandles);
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

	Super::UnPossessed();
}

void AFPSCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Covers pawns that are never unpossessed here, such as simulated proxies of other players on a client.
	UninitAbilitySystem();

	Super::EndPlay(EndPlayReason);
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
}

void AFPSCharacter::UninitAbilitySystem()
{
	// The ASC this pawn was initialized with, not the current PlayerState's, which may already be cleared or replaced.
	UAbilitySystemComponent* AbilitySystem = CachedAbilitySystem.Get();
	CachedAbilitySystem.Reset();

	// Server: takes back what PossessedBy granted. Clients hold no handles. Forgets the handles even without an ASC.
	GrantedAbilityHandles.TakeFromAbilitySystem(AbilitySystem);

	if (!IsValid(AbilitySystem))
	{
		return;
	}

	// A respawned pawn may already be the avatar; only detach ourselves.
	if (AbilitySystem->GetAvatarActor() != this)
	{
		return;
	}

	AbilitySystem->SetAvatarActor(nullptr);
}

void AFPSCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D MoveInput = Value.Get<FVector2D>();

	// The actor yaw follows the control rotation (bUseControllerRotationYaw), so actor axes are the view axes on the ground plane.
	AddMovementInput(GetActorForwardVector(), MoveInput.Y);
	AddMovementInput(GetActorRightVector(), MoveInput.X);
}

void AFPSCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D LookInput = Value.Get<FVector2D>();

	AddControllerYawInput(LookInput.X);
	AddControllerPitchInput(LookInput.Y);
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

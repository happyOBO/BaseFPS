// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSCharacter.h"

#include "AbilitySystemComponent.h"
#include "BaseFPS.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Player/FPSPlayerState.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSCharacter)

namespace FPSCharacterPrivate
{
	const FName HeadSocketName(TEXT("head"));
}

AFPSCharacter::AFPSCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Movement ticks on UCharacterMovementComponent; the actor itself has nothing to tick.
	PrimaryActorTick.bCanEverTick = false;

	// Half height matches the mannequin's -96 cm mesh offset set in BP_PlayerCharacter.
	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// The inherited body mesh is what other players see; it also casts the owner's shadow.
	GetMesh()->SetOwnerNoSee(true);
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

	if (!IsValid(MoveAction))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: MoveAction is not set"), *GetNameSafe(this));
		return;
	}

	if (!IsValid(LookAction))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: LookAction is not set"), *GetNameSafe(this));
		return;
	}

	if (!IsValid(JumpAction))
	{
		UE_LOG(LogBaseFPS, Warning, TEXT("%s: JumpAction is not set"), *GetNameSafe(this));
		return;
	}

	EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ThisClass::Move);
	EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &ThisClass::Look);
	EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
	EnhancedInput->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
}

void AFPSCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// Server: Super has assigned PlayerState from the new controller.
	InitAbilitySystem();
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
	// Pawns without an AFPSPlayerState (AI, or before replication) have no player ASC; OnRep_PlayerState retries on clients.
	AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	if (!IsValid(FPSPlayerState))
	{
		return;
	}

	UAbilitySystemComponent* AbilitySystem = FPSPlayerState->GetAbilitySystemComponent();
	if (!IsValid(AbilitySystem))
	{
		UE_LOG(LogBaseFPS, Error, TEXT("%s: %s has no AbilitySystemComponent"), *GetNameSafe(this), *GetNameSafe(FPSPlayerState));
		return;
	}

	AbilitySystem->InitAbilityActorInfo(FPSPlayerState, this);
}

void AFPSCharacter::UninitAbilitySystem()
{
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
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

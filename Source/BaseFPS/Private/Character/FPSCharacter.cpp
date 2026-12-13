// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSCharacter.h"

#include "BaseFPS.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"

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

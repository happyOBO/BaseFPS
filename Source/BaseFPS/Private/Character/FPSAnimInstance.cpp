// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSAnimInstance.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "DefaultMovementSet/CharacterMoverComponent.h"
#include "FPSGameplayTags.h"
#include "GameFramework/Pawn.h"
#include "KismetAnimationLibrary.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSAnimInstance)

void UFPSAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	// Linked layer instances run on the same mesh, so they find the same pawn.
	OwningPawn = TryGetPawnOwner();
	MoverComponent = IsValid(OwningPawn) ? OwningPawn->FindComponentByClass<UCharacterMoverComponent>() : nullptr;
}

void UFPSAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	// Game thread: the only place this class reads other objects.
	if (!IsValid(OwningPawn))
	{
		return;
	}

	// The cached Mover component skips APawn::GetVelocity's per-call component search. It holds the velocity on every role.
	Velocity = IsValid(MoverComponent) ? MoverComponent->GetVelocity() : OwningPawn->GetVelocity();
	ActorRotation = OwningPawn->GetActorRotation();

	// Owner and server: the controller's view. Simulated proxies have no controller and get the replicated view pitch.
	AimRotation = OwningPawn->GetBaseAimRotation();

	// Mover keeps this state as gameplay tags in its sync state, so it also holds on simulated proxies.
	bIsFalling = IsValid(MoverComponent) && MoverComponent->IsFalling();

	// State.Sprinting and State.Aiming are activation-owned tags. ReplicateActivationOwnedTags (on by default) sends them to every
	// client, so other players' characters sprint and aim too. The ASC lives on the PlayerState and may arrive later.
	const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwningPawn);
	bIsSprinting = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Sprinting);
	bIsAiming = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Aiming);
}

void UFPSAnimInstance::NativeThreadSafeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeThreadSafeUpdateAnimation(DeltaSeconds);

	// Worker thread: only the copies made above are read here.
	GroundSpeed = Velocity.Size2D();
	bShouldMove = GroundSpeed > MoveSpeedThreshold;
	Direction = bShouldMove ? UKismetAnimationLibrary::CalculateDirection(Velocity, ActorRotation) : 0.0f;

	// Replicated view pitch arrives as 0..360; the aim offset wants -90..90.
	AimPitch = FRotator::NormalizeAxis(AimRotation.Pitch);
}

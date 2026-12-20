// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSMoverComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Character/FPSMoverInputs.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "DefaultMovementSet/Settings/StanceSettings.h"
#include "FPSGameplayTags.h"
#include "GameFramework/Pawn.h"
#include "MovementMode.h"
#include "MoverSimulationTypes.h"
#include "MoverSyncState.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSMoverComponent)

UFPSMoverComponent::UFPSMoverComponent()
{
	// The stance modifier reads UStanceSettings from the shared settings, which RefreshSharedSettings creates from the modes'
	// SharedSettingsClasses. No default mode asks for it, so the walking mode created by the parent constructor does.
	UBaseMovementMode* WalkingMode = MovementModes.FindRef(DefaultModeNames::Walking);
	if (IsValid(WalkingMode))
	{
		WalkingMode->SharedSettingsClasses.AddUnique(UStanceSettings::StaticClass());
	}
}

void UFPSMoverComponent::OnPreSimulate(const FMoverTimeStep& TimeStep, const FMoverTickStartData& StartingData)
{
	// Before Super: UCharacterMoverComponent::OnMoverPreSimulationTick runs jump and stance on the intent set here.
	const FFPSMoverInputs* Inputs = StartingData.InputCmd.InputCollection.FindDataByType<FFPSMoverInputs>();
	if (Inputs != nullptr)
	{
		ApplyInputs(*Inputs);
	}

	Super::OnPreSimulate(TimeStep, StartingData);
}

void UFPSMoverComponent::ApplyInputs(const FFPSMoverInputs& Inputs)
{
	if (Inputs.bWantsToCrouch)
	{
		Crouch();
	}
	else
	{
		UnCrouch();
	}

	UCommonLegacyMovementSettings* MovementSettings = FindSharedSettings_Mutable<UCommonLegacyMovementSettings>();
	if (!IsValid(MovementSettings))
	{
		return;
	}

	// The stance modifier writes the crouched values only once, on activation. Writing them here every tick as well keeps
	// a tick resimulated into a crouch on crouched values. The stance itself comes from the (rolled back) sync state.
	const UStanceSettings* StanceSettings = FindSharedSettings<UStanceSettings>();
	if (IsCrouching() && IsValid(StanceSettings))
	{
		MovementSettings->MaxSpeed = StanceSettings->CrouchingMaxSpeed;
		MovementSettings->Acceleration = StanceSettings->CrouchingMaxAcceleration;
		return;
	}

	MovementSettings->MaxSpeed = GetGaitSpeed(Inputs);
	MovementSettings->Acceleration = StandingAcceleration;
}

float UFPSMoverComponent::GetGaitSpeed(const FFPSMoverInputs& Inputs) const
{
	const float BaseSpeed = Inputs.bWantsToWalk ? WalkSpeed : JogSpeed;

	// Aiming only slows the character, so the server takes the client's flag as it is.
	if (Inputs.bWantsToAim)
	{
		return FMath::Min(BaseSpeed, AimSpeed);
	}

	if (Inputs.bWantsToSprint && CanSprint())
	{
		return SprintSpeed;
	}

	return BaseSpeed;
}

bool UFPSMoverComponent::CanSprint() const
{
	const APawn* OwnerPawn = GetOwner<APawn>();
	if (!IsValid(OwnerPawn))
	{
		return false;
	}

	if (GetOwnerRole() != ROLE_Authority || OwnerPawn->IsLocallyControlled())
	{
		return true;
	}

	// Server simulating a remote client: the flag is client data. The ability's activation-owned tag is the server's own state.
	const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerPawn);
	return IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Sprinting);
}

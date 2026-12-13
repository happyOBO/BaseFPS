// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSCharacterMovementComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "FPSGameplayTags.h"
#include "GameFramework/Character.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSCharacterMovementComponent)

namespace FPSCharacterMovementPrivate
{
	/** Saved move that also records the sprint request, so replays and the server see the same input. */
	class FSavedMove_FPSCharacter final : public FSavedMove_Character
	{
	public:
		virtual void Clear() override
		{
			FSavedMove_Character::Clear();
			bSavedWantsToSprint = false;
		}

		virtual uint8 GetCompressedFlags() const override
		{
			uint8 Flags = FSavedMove_Character::GetCompressedFlags();
			if (bSavedWantsToSprint)
			{
				Flags |= FLAG_Custom_0;
			}

			return Flags;
		}

		virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override
		{
			// Every move is allocated by FNetworkPredictionData_Client_FPSCharacter, so the cast is safe.
			const FSavedMove_FPSCharacter* NewFPSMove = static_cast<const FSavedMove_FPSCharacter*>(NewMove.Get());
			if (bSavedWantsToSprint != NewFPSMove->bSavedWantsToSprint)
			{
				return false;
			}

			return FSavedMove_Character::CanCombineWith(NewMove, InCharacter, MaxDelta);
		}

		virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override
		{
			FSavedMove_Character::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);

			const UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(C->GetCharacterMovement());
			bSavedWantsToSprint = IsValid(Movement) && Movement->GetWantsToSprint();
		}

		virtual void PrepMoveFor(ACharacter* C) override
		{
			FSavedMove_Character::PrepMoveFor(C);

			// Replaying a move after a correction restores the request it was made with.
			UFPSCharacterMovementComponent* Movement = Cast<UFPSCharacterMovementComponent>(C->GetCharacterMovement());
			if (IsValid(Movement))
			{
				Movement->SetWantsToSprint(bSavedWantsToSprint);
			}
		}

	private:
		bool bSavedWantsToSprint = false;
	};

	class FNetworkPredictionData_Client_FPSCharacter final : public FNetworkPredictionData_Client_Character
	{
	public:
		explicit FNetworkPredictionData_Client_FPSCharacter(const UCharacterMovementComponent& ClientMovement)
			: FNetworkPredictionData_Client_Character(ClientMovement)
		{
		}

		virtual FSavedMovePtr AllocateNewMove() override
		{
			return FSavedMovePtr(new FSavedMove_FPSCharacter());
		}
	};
}

float UFPSCharacterMovementComponent::GetMaxSpeed() const
{
	const float MaxSpeed = Super::GetMaxSpeed();

	// Sprint only raises walking speed; falling, swimming and crouching keep their own limits.
	if (bWantsToSprint && MovementMode == MOVE_Walking && !IsCrouching())
	{
		return MaxSpeed * SprintSpeedMultiplier;
	}

	return MaxSpeed;
}

FNetworkPredictionData_Client* UFPSCharacterMovementComponent::GetPredictionData_Client() const
{
	// Replaces the engine's lazy creation (UCharacterMovementComponent::GetPredictionData_Client) with our saved move type.
	// Super is not called on purpose: it would allocate the engine's prediction data instead.
	if (ClientPredictionData == nullptr)
	{
		UFPSCharacterMovementComponent* MutableThis = const_cast<UFPSCharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FPSCharacterMovementPrivate::FNetworkPredictionData_Client_FPSCharacter(*this);
	}

	return ClientPredictionData;
}

void UFPSCharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);

	const bool bRequestedSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;

	// Client replays its own saved moves: the flag is what it recorded.
	if (!bRequestedSprint || !IsValid(CharacterOwner) || !CharacterOwner->HasAuthority() || CharacterOwner->IsLocallyControlled())
	{
		bWantsToSprint = bRequestedSprint;
		return;
	}

	// Server simulating a remote client: the flag is client data. It only counts while the sprint ability is active
	// here, so a modified client cannot sprint without paying stamina.
	const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(CharacterOwner);
	bWantsToSprint = IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(FPSGameplayTags::State_Sprinting);
}

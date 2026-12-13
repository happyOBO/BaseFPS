// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/PlayerState.h"

#include "FPSPlayerState.generated.h"

class UAbilitySystemComponent;
class UFPSAttributeSet;

/**
 * BaseFPS player state. Replicated to every client and survives pawn respawn,
 * so it owns the player's AbilitySystemComponent and attributes. The pawn becomes the ASC avatar.
 */
UCLASS()
class BASEFPS_API AFPSPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AFPSPlayerState(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	//~ IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override { return AbilitySystemComponent; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "AbilitySystem")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent = nullptr;

	/** Registered with AbilitySystemComponent automatically because it is a subobject of this actor. */
	UPROPERTY(VisibleAnywhere, Category = "AbilitySystem")
	TObjectPtr<UFPSAttributeSet> AttributeSet = nullptr;
};

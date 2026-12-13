// Copyright BaseFPS. All Rights Reserved.

#include "Player/FPSPlayerState.h"

#include "AbilitySystem/FPSAttributeSet.h"
#include "AbilitySystemComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSPlayerState)

AFPSPlayerState::AFPSPlayerState(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	AttributeSet = CreateDefaultSubobject<UFPSAttributeSet>(TEXT("AttributeSet"));

	// PlayerState replicates slowly by default; the ASC lives here, so ability and attribute updates need a higher rate.
	SetNetUpdateFrequency(100.0f);
}

// Copyright BaseFPS. All Rights Reserved.

#include "AbilitySystem/FPSAnimNotify_GameplayEvent.h"

#include "Abilities/GameplayAbilityTypes.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SkeletalMeshComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSAnimNotify_GameplayEvent)

void UFPSAnimNotify_GameplayEvent::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (!IsValid(MeshComp))
	{
		return;
	}

	if (!EventTag.IsValid())
	{
		return;
	}

	// Returns null for a null owner or one without an ability system (animation editor previews).
	AActor* Owner = MeshComp->GetOwner();
	UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner);
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	FGameplayEventData Payload;
	Payload.EventTag = EventTag;
	Payload.Instigator = Owner;
	Payload.Target = Owner;
	Payload.OptionalObject = Animation;
	AbilitySystem->HandleGameplayEvent(EventTag, &Payload);
}

FString UFPSAnimNotify_GameplayEvent::GetNotifyName_Implementation() const
{
	if (EventTag.IsValid())
	{
		return EventTag.ToString();
	}

	return Super::GetNotifyName_Implementation();
}

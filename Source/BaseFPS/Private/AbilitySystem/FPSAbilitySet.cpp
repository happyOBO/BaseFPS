// Copyright BaseFPS. All Rights Reserved.

#include "AbilitySystem/FPSAbilitySet.h"

#include "Abilities/GameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "BaseFPS.h"
#include "GameplayEffect.h"
#include "Misc/ScopeExit.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSAbilitySet)

void FFPSAbilitySet_GrantedHandles::AddAbilitySpecHandle(const FGameplayAbilitySpecHandle& Handle)
{
	if (Handle.IsValid())
	{
		AbilitySpecHandles.Add(Handle);
	}
}

void FFPSAbilitySet_GrantedHandles::AddGameplayEffectHandle(const FActiveGameplayEffectHandle& Handle)
{
	if (Handle.IsValid())
	{
		GameplayEffectHandles.Add(Handle);
	}
}

void FFPSAbilitySet_GrantedHandles::TakeFromAbilitySystem(UAbilitySystemComponent* AbilitySystem)
{
	// The handles belong to one grant. Forget them on every exit, including when the ASC is already gone.
	ON_SCOPE_EXIT
	{
		AbilitySpecHandles.Reset();
		GameplayEffectHandles.Reset();
	};

	if (!IsValid(AbilitySystem))
	{
		return;
	}

	if (!AbilitySystem->IsOwnerActorAuthoritative())
	{
		return;
	}

	// ClearAbility also ends an ability that is still running (e.g. sprinting when the pawn dies).
	for (const FGameplayAbilitySpecHandle& Handle : AbilitySpecHandles)
	{
		AbilitySystem->ClearAbility(Handle);
	}

	for (const FActiveGameplayEffectHandle& Handle : GameplayEffectHandles)
	{
		AbilitySystem->RemoveActiveGameplayEffect(Handle);
	}
}

void UFPSAbilitySet::GiveToAbilitySystem(UAbilitySystemComponent* AbilitySystem, FFPSAbilitySet_GrantedHandles& OutGrantedHandles,
	UObject* SourceObject) const
{
	if (!IsValid(AbilitySystem))
	{
		return;
	}

	// Specs and effects replicate from the server; granting on a client would only create local copies.
	if (!AbilitySystem->IsOwnerActorAuthoritative())
	{
		return;
	}

	for (int32 Index = 0; Index < GrantedAbilities.Num(); ++Index)
	{
		const FFPSAbilitySet_GameplayAbility& Entry = GrantedAbilities[Index];
		if (!IsValid(Entry.Ability))
		{
			UE_LOG(LogBaseFPS, Error, TEXT("%s: GrantedAbilities[%d] has no ability class"), *GetNameSafe(this), Index);
			continue;
		}

		// The input tag goes into the spec's dynamic tags; AFPSCharacter finds abilities to press by it.
		FGameplayAbilitySpec Spec(Entry.Ability, 1, INDEX_NONE, SourceObject);
		Spec.GetDynamicSpecSourceTags().AddTag(Entry.InputTag);
		OutGrantedHandles.AddAbilitySpecHandle(AbilitySystem->GiveAbility(Spec));
	}

	for (int32 Index = 0; Index < GrantedEffects.Num(); ++Index)
	{
		const TSubclassOf<UGameplayEffect>& EffectClass = GrantedEffects[Index];
		if (!IsValid(EffectClass))
		{
			UE_LOG(LogBaseFPS, Error, TEXT("%s: GrantedEffects[%d] has no effect class"), *GetNameSafe(this), Index);
			continue;
		}

		const UGameplayEffect* Effect = EffectClass->GetDefaultObject<UGameplayEffect>();
		OutGrantedHandles.AddGameplayEffectHandle(AbilitySystem->ApplyGameplayEffectToSelf(Effect, 1.0f, AbilitySystem->MakeEffectContext()));
	}
}

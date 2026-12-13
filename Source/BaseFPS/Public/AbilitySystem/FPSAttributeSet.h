// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"

#include "FPSAttributeSet.generated.h"

/**
 * Player attributes. Owned by AFPSPlayerState and registered with its ASC automatically as a subobject.
 * Change values through GameplayEffects, not by direct assignment.
 */
UCLASS()
class BASEFPS_API UFPSAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UFPSAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	ATTRIBUTE_ACCESSORS_BASIC(UFPSAttributeSet, Health)
	ATTRIBUTE_ACCESSORS_BASIC(UFPSAttributeSet, MaxHealth)
	ATTRIBUTE_ACCESSORS_BASIC(UFPSAttributeSet, Stamina)
	ATTRIBUTE_ACCESSORS_BASIC(UFPSAttributeSet, MaxStamina)
	ATTRIBUTE_ACCESSORS_BASIC(UFPSAttributeSet, Damage)

protected:
	/** Lowers CurrentValue's attribute to MaxValue through the ASC when a maximum dropped below it. */
	void ClampCurrentToMax(const FGameplayAttribute& Attribute, float CurrentValue, float MaxValue);

	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Stamina(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxStamina(const FGameplayAttributeData& OldValue);

protected:
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Health, Category = "Attributes|Health")
	FGameplayAttributeData Health;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxHealth, Category = "Attributes|Health")
	FGameplayAttributeData MaxHealth;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Stamina, Category = "Attributes|Stamina")
	FGameplayAttributeData Stamina;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxStamina, Category = "Attributes|Stamina")
	FGameplayAttributeData MaxStamina;

	/** Meta attribute. Damage effects add to it on the server; PostGameplayEffectExecute moves it into Health and clears it. Not replicated. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Damage")
	FGameplayAttributeData Damage;
};

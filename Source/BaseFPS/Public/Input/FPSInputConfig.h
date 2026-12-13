// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"

#include "FPSInputConfig.generated.h"

class UInputAction;

/** One InputAction and the gameplay tag that identifies it. */
USTRUCT(BlueprintType)
struct FFPSInputAction
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<const UInputAction> InputAction = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (Categories = "Input"))
	FGameplayTag InputTag;
};

/**
 * Pairs InputActions with input tags. Native actions are bound to character functions by tag;
 * ability actions press and release the abilities that were granted with the same input tag.
 */
UCLASS(BlueprintType, Const)
class BASEFPS_API UFPSInputConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Returns nullptr and logs a warning when no native entry has the tag and an action. */
	const UInputAction* FindNativeInputActionForTag(const FGameplayTag& InputTag) const;

	const TArray<FFPSInputAction>& GetAbilityInputActions() const { return AbilityInputActions; }

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (TitleProperty = "InputAction"))
	TArray<FFPSInputAction> NativeInputActions;

	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (TitleProperty = "InputAction"))
	TArray<FFPSInputAction> AbilityInputActions;
};

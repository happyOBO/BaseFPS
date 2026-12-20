// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "GameplayTagContainer.h"

#include "FPSAnimNotify_GameplayEvent.generated.h"

class UAnimSequenceBase;
class USkeletalMeshComponent;
struct FAnimNotifyEventReference;

/**
 * Sends EventTag as a gameplay event to the ability system of the actor that owns the mesh, so an active ability
 * can wait for this point of the animation (WaitGameplayEvent). Fires wherever the animation plays: abilities decide
 * on which machine the event matters. Does nothing on actors without an ability system (animation editor previews).
 */
UCLASS(meta = (DisplayName = "FPS Gameplay Event"))
class BASEFPS_API UFPSAnimNotify_GameplayEvent : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

#if WITH_EDITOR
	virtual bool ShouldFireInEditor() override { return false; }
#endif

protected:
	/** Event sent to the owner's ability system (Event.*). */
	UPROPERTY(EditAnywhere, Category = "AnimNotify", meta = (Categories = "Event"))
	FGameplayTag EventTag;
};

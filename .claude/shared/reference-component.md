# Reference component (paste-ready quality bar)

Shows the project's file shape, naming, property layout, replication, Server RPC, timer teardown, logging, and TODO usage in one place. **Cite it; do not copy it verbatim.** Once real sibling files exist in `Source/BaseFPS`, those take precedence as the spec.

Scenario: a hold-to-interact component that lives on the player's pawn (so the owning client can send Server RPCs through it).

## Header — `Source/BaseFPS/Public/Interaction/FPSInteractionComponent.h`

```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

#include "FPSInteractionComponent.generated.h"

class APawn;

UCLASS(ClassGroup = (BaseFPS), meta = (BlueprintSpawnableComponent))
class BASEFPS_API UFPSInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSInteractionComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Called on the owning client; forwards to the server. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void RequestInteract(AActor* InTarget);

	AActor* GetInteractingActor() const { return InteractingActor; }

protected:
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerBeginInteract(AActor* InTarget);

	UFUNCTION()
	void OnRep_InteractingActor();

	void CompleteInteract();

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "0.0"))
	float HoldDuration = 1.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "0.0"))
	float MaxInteractDistance = 250.0f;

	UPROPERTY(Transient, ReplicatedUsing = OnRep_InteractingActor)
	TObjectPtr<AActor> InteractingActor = nullptr;

	FTimerHandle HoldTimerHandle;
};
```

## Source — `Source/BaseFPS/Private/Interaction/FPSInteractionComponent.cpp`

```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Interaction/FPSInteractionComponent.h"

#include "BaseFPS.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSInteractionComponent)

UFPSInteractionComponent::UFPSInteractionComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UFPSInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HoldTimerHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void UFPSInteractionComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ThisClass, InteractingActor);
}

void UFPSInteractionComponent::RequestInteract(AActor* InTarget)
{
	if (!IsValid(InTarget))
	{
		return;
	}

	ServerBeginInteract(InTarget);
}

bool UFPSInteractionComponent::ServerBeginInteract_Validate(AActor* InTarget)
{
	return true;
}

void UFPSInteractionComponent::ServerBeginInteract_Implementation(AActor* InTarget)
{
	const APawn* OwnerPawn = GetOwner<APawn>();
	if (!IsValid(OwnerPawn))
	{
		return;
	}

	if (!IsValid(InTarget))
	{
		return;
	}

	// Never trust the client: re-check range on the server.
	if (FVector::DistSquared(OwnerPawn->GetActorLocation(), InTarget->GetActorLocation()) > FMath::Square(MaxInteractDistance))
	{
		UE_LOG(LogBaseFPS, Verbose, TEXT("%s: %s is out of interact range"), *GetNameSafe(OwnerPawn), *GetNameSafe(InTarget));
		return;
	}

	InteractingActor = InTarget;
	OnRep_InteractingActor();

	GetWorld()->GetTimerManager().SetTimer(HoldTimerHandle, this, &ThisClass::CompleteInteract, HoldDuration, false);
}

void UFPSInteractionComponent::CompleteInteract()
{
	if (!IsValid(InteractingActor))
	{
		InteractingActor = nullptr;
		OnRep_InteractingActor();
		return;
	}

	// TODO: notify the target through an interaction interface (loot container, extraction point, door).

	InteractingActor = nullptr;
	OnRep_InteractingActor();
}

void UFPSInteractionComponent::OnRep_InteractingActor()
{
	// TODO: drive the hold-progress widget from InteractingActor (may be called on a late joiner with the current value).
}
```

What it demonstrates:
- RPC lives on a component owned by the player's pawn, because only owner-connection actors can send Server RPCs.
- `RequestInteract` (client) → `ServerBeginInteract` (server re-validates range) → replicated state → `OnRep` (also called manually on the server, which does not receive its own rep notifies).
- Timer started in a server path is cleared in `EndPlay`.
- `TObjectPtr` + `UPROPERTY(Transient, ReplicatedUsing)` keeps the reference GC-reachable and replicated.

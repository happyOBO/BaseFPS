// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"

#include "FPSCharacter.generated.h"

class UInputAction;
class UInputComponent;
struct FInputActionValue;

/**
 * BaseFPS character base. Movement replication comes from ACharacter / UCharacterMovementComponent.
 * First-person camera and arms (step 4) and ASC init (step 5) are added in later steps.
 */
UCLASS()
class BASEFPS_API AFPSCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFPSCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

protected:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

protected:
	/** Axis2D: X = right, Y = forward. Assigned in BP_PlayerCharacter. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction = nullptr;

	/** Axis2D: X = yaw, Y = pitch. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction = nullptr;

	/** Boolean. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> JumpAction = nullptr;
};

// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"

#include "FPSCharacter.generated.h"

class UCameraComponent;
class UInputAction;
class UInputComponent;
class USkeletalMeshComponent;
struct FInputActionValue;

/**
 * BaseFPS character base. Movement replication comes from ACharacter / UCharacterMovementComponent.
 * The inherited Mesh is the full body other players see; FirstPersonMesh is drawn only for the owner.
 * ASC init (step 5) is added in a later step.
 */
UCLASS()
class BASEFPS_API AFPSCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFPSCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }
	UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }

protected:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

protected:
	/** Owner-only first person mesh. Copies the body pose through its anim instance. Mesh and anim class are set in BP. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USkeletalMeshComponent> FirstPersonMesh = nullptr;

	/** Attached to the first person mesh head socket and driven by the control rotation. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCameraComponent> FirstPersonCamera = nullptr;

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

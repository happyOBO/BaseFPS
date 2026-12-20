// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "MoverDataCollection.h"

#include "FPSMoverInputs.generated.h"

/**
 * BaseFPS movement intent, sent with every Mover input cmd next to FCharacterDefaultInputs.
 * AFPSCharacter::ProduceInput fills it on the owning client; UFPSMoverComponent applies it before each simulation tick
 * on the owning client, on the server, and again when the client resimulates after a correction.
 */
USTRUCT(BlueprintType)
struct BASEFPS_API FFPSMoverInputs : public FMoverDataStructBase
{
	GENERATED_BODY()

	/** Walk toggle (Input.Walk). Lowers the ground speed; sprint wins over it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mover")
	bool bWantsToWalk = false;

	/** Set while the owner's ASC carries State.Sprinting. The server honors it only while its own sprint ability is active. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mover")
	bool bWantsToSprint = false;

	/** Crouch toggle (Input.Crouch) or crouch hold (Input.CrouchHold). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mover")
	bool bWantsToCrouch = false;

	/** Set while the owner's ASC carries State.Aiming. Caps the ground speed at the aim speed; not checked by the server. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mover")
	bool bWantsToAim = false;

	//~ FMoverDataStructBase
	virtual FMoverDataStructBase* Clone() const override { return new FFPSMoverInputs(*this); }
	virtual UScriptStruct* GetScriptStruct() const override { return StaticStruct(); }
	virtual bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess) override;
	virtual void ToString(FAnsiStringBuilderBase& Out) const override;
	virtual bool ShouldReconcile(const FMoverDataStructBase& AuthorityState) const override;
	virtual void Interpolate(const FMoverDataStructBase& From, const FMoverDataStructBase& To, float Pct) override;
	virtual void Merge(const FMoverDataStructBase& From) override;
};

template<>
struct TStructOpsTypeTraits<FFPSMoverInputs> : public TStructOpsTypeTraitsBase2<FFPSMoverInputs>
{
	enum
	{
		WithNetSerializer = true,
		WithCopy = true
	};
};

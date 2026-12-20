// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSMoverInputs.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSMoverInputs)

namespace FPSMoverInputsPrivate
{
	constexpr uint8 WalkBit = 1 << 0;
	constexpr uint8 SprintBit = 1 << 1;
	constexpr uint8 CrouchBit = 1 << 2;
	constexpr uint8 AimBit = 1 << 3;
	constexpr uint32 NumBits = 4;
}

bool FFPSMoverInputs::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	Super::NetSerialize(Ar, Map, bOutSuccess);

	using namespace FPSMoverInputsPrivate;

	// Four bits per input cmd. Starts at 0 when loading, so the reader only sets the bits it receives.
	uint8 Flags = 0;
	if (Ar.IsSaving())
	{
		Flags = (bWantsToWalk ? WalkBit : 0) | (bWantsToSprint ? SprintBit : 0) | (bWantsToCrouch ? CrouchBit : 0) | (bWantsToAim ? AimBit : 0);
	}

	Ar.SerializeBits(&Flags, NumBits);

	if (Ar.IsLoading())
	{
		bWantsToWalk = (Flags & WalkBit) != 0;
		bWantsToSprint = (Flags & SprintBit) != 0;
		bWantsToCrouch = (Flags & CrouchBit) != 0;
		bWantsToAim = (Flags & AimBit) != 0;
	}

	bOutSuccess = true;
	return true;
}

void FFPSMoverInputs::ToString(FAnsiStringBuilderBase& Out) const
{
	Super::ToString(Out);

	Out.Appendf("bWantsToWalk: %i\n", bWantsToWalk);
	Out.Appendf("bWantsToSprint: %i\n", bWantsToSprint);
	Out.Appendf("bWantsToCrouch: %i\n", bWantsToCrouch);
	Out.Appendf("bWantsToAim: %i\n", bWantsToAim);
}

bool FFPSMoverInputs::ShouldReconcile(const FMoverDataStructBase& AuthorityState) const
{
	const FFPSMoverInputs& TypedAuthority = static_cast<const FFPSMoverInputs&>(AuthorityState);

	return TypedAuthority.bWantsToWalk != bWantsToWalk
		|| TypedAuthority.bWantsToSprint != bWantsToSprint
		|| TypedAuthority.bWantsToCrouch != bWantsToCrouch
		|| TypedAuthority.bWantsToAim != bWantsToAim;
}

void FFPSMoverInputs::Interpolate(const FMoverDataStructBase& From, const FMoverDataStructBase& To, float Pct)
{
	// Held states: take whichever frame is nearer. There is no one-shot press here to preserve.
	const FFPSMoverInputs& Source = static_cast<const FFPSMoverInputs&>(Pct < 0.5f ? From : To);

	bWantsToWalk = Source.bWantsToWalk;
	bWantsToSprint = Source.bWantsToSprint;
	bWantsToCrouch = Source.bWantsToCrouch;
	bWantsToAim = Source.bWantsToAim;
}

void FFPSMoverInputs::Merge(const FMoverDataStructBase& From)
{
	// Same rule as FCharacterDefaultInputs::Merge for its booleans: true if either frame had it.
	const FFPSMoverInputs& TypedFrom = static_cast<const FFPSMoverInputs&>(From);

	bWantsToWalk |= TypedFrom.bWantsToWalk;
	bWantsToSprint |= TypedFrom.bWantsToSprint;
	bWantsToCrouch |= TypedFrom.bWantsToCrouch;
	bWantsToAim |= TypedFrom.bWantsToAim;
}

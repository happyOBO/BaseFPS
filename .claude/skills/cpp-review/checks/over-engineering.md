# Check: over-engineering and complexity

Criteria come from `.claude/shared/implementation-gates.md`: the change should not build what is speculative, what already exists in `Source/`, or what the engine already provides, and should be the minimum that works.

## What to look for
1. **Reinvented project code**: a new class, helper, or component whose job is already done in `Source/`.
2. **Reinvented engine feature**: Tick-based counters/timers instead of `FTimerManager`; an enum mirroring a GameplayTag hierarchy; a home-grown broadcaster instead of delegates; hand-written cooldown/cost/buff/damage logic that GAS covers; manual input bit-flags instead of Enhanced Input; hand-rolled AI state machine instead of StateTree; a custom manager where a `UWorldSubsystem` / `UGameInstanceSubsystem` fits.
3. **Speculative abstraction**: an interface with one implementation, a factory with one product, a config nobody sets differently, a base class with one child, extension points for "나중에 익스트랙션에서" that the current step doesn't use.
4. **Unneeded complexity**: forwarding-only indirection layers, duplicated logic, deep nesting where guard clauses read flatter, flags duplicating derivable state.

## Never flag as over-engineering
The .h/.cpp split, `GENERATED_BODY`, `UPROPERTY` with in-class defaults, trailing `.generated.h`, `IsValid` guards, `HasAuthority` checks, `DOREPLIFETIME` registration, forward-declaration blocks, C++ base + BP subclass split, and anything the user explicitly asked for.

## Evidence and severity
- Every finding names the concrete alternative: the existing `file:line` or the engine API (with engine path). Without one, it is not a finding.
- Duplicates existing project code or an engine feature → **권고**.
- Speculative abstraction or unneeded complexity → **제안**.
- If the simpler form also removes a real defect, report the defect at its own severity and mention the simplification as its fix.

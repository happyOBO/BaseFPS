# GC reachability (shared by cpp-plan / cpp-write / cpp-review)

UE's GC only traverses reflected references. A hard reference that reflection cannot see does not keep its target alive: the target is collected and the reference dangles, usually surfacing as an intermittent crash far from the cause. This is the single highest-cost mistake in UE C++. Writers check it while writing; reviewers check it first.

(UE3 비교: UnrealScript 변수는 전부 GC가 추적했지만, UE5 C++에서는 `UPROPERTY()`가 붙은 멤버만 추적됨.)

Apply this to every UObject reference that is introduced, moved, or copied.

## What counts
- **Hard references** (GC-tracked, dangling when untracked): raw `U*`/`A*` pointers, `TObjectPtr<>`, `TSubclassOf<>`, `UClass*` / `UScriptStruct*`, and any `TArray` / `TSet` / `TMap` holding one as element, key, or value.
- **Not hard references** (never need or get flagged for `UPROPERTY`): `TWeakObjectPtr<>`, `TSoftObjectPtr<>`, `TSoftClassPtr<>`, `FSoftObjectPath`, `FObjectKey`.

## The chain
For each hard reference, walk the ownership chain from the owning UObject down to the reference itself. Every link must be reflected; one missing link breaks the whole chain.
1. The declaring type is `UCLASS()` or `USTRUCT()` with `GENERATED_BODY()`. A plain struct/class is invisible to reflection, and a `UPROPERTY()` inside one does nothing.
2. The member itself carries `UPROPERTY()`. Prefer `Transient` for runtime-only caches.
3. Every member that transitively holds it carries `UPROPERTY()` too. A `TMap<FGameplayTag, FFPSWeaponSlot>` whose struct holds a UObject reference needs the macro on the `TMap` member as well. **This is the link most often missed.**

## When UPROPERTY is not available
Use the mechanism that is; never write a macro that will not compile.
- Slate widgets (`SFPS*`) and other non-UObject classes → inherit `FGCObject` and implement `AddReferencedObjects`.
- `static`, global, or namespace-scope containers → the same, or hold weak references.
- A UObject class with members reflection cannot express → override `AddReferencedObjects(UObject*, FReferenceCollector&)`.
- A short-lived stack-only context struct → `TWeakObjectPtr`, or a comment stating that the struct never outlives the call that builds it.

## Suspects — verify the chain before trusting
- The result of `NewObject`, `LoadSynchronous`, `LoadObject`, `StaticLoadClass`, or a streamable-manager request assigned to a member. Loading does not root the object.
- A CDO from `GetDefault<>()` / `GetDefaultObject()` retained for registration or comparison, and runtime instance registries.
- A raw DataTable row pointer cached as a member. Use `FDataTableRowHandle`, or copy the row by value.
- A delegate or lambda capturing a raw UObject pointer that outlives the current frame (timers, async loads, GAS async tasks). Capture a `TWeakObjectPtr` and revalidate inside the body.

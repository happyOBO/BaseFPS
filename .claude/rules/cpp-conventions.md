---
paths:
  - "Source/**/*.h"
  - "Source/**/*.cpp"
  - "Source/**/*.Build.cs"
  - "Plugins/**/*.h"
  - "Plugins/**/*.cpp"
  - "Plugins/**/*.Build.cs"
---

# BaseFPS C++ 기조 (cpp-plan / cpp-write / cpp-review 공통)

Writers follow these rules; reviewers flag violations with `file:line` evidence. Once the project has its own sibling files for a pattern, cite them as evidence. Until then, cite `.claude/shared/reference-component.md`.

## Exceptions — never apply BaseFPS conventions here
- Engine source and engine plugins (`C:/Program Files/Epic Games/UE_5.9/Engine/`): never modify. Wrap or subclass from the game side.
- Sample/template content (First Person pack, Lyra or Game Animation Sample migrations): do not restyle. Copy into `BaseFPS` folders before changing.
- Third-party plugins under `Plugins/` that we did not write: never modify; an upstream update overwrites the change.
- Generated files are never reviewed or edited: `*.generated.h`, `Intermediate/`, `Binaries/`, `Saved/`, `DerivedDataCache/`.
- Do not reformat or restyle untouched code.

## File shape
- Line 1: `// Copyright BaseFPS. All Rights Reserved.` (the module's original Epic-header files are left as they are until touched for another reason).
- Header: `#pragma once` → `CoreMinimal.h` first → dependency includes → blank line → own `.generated.h` last → forward-declaration block → `UCLASS`/`GENERATED_BODY`.
- Feature folders: `Source/BaseFPS/Public/<Feature>/` + `Source/BaseFPS/Private/<Feature>/` (e.g. `Character/`, `Player/`, `Game/`, `AbilitySystem/`, `Weapon/`, `Inventory/`, `AI/`, `UI/`).
- Includes are quoted, module-relative paths that keep the feature folder (`"Character/FPSCharacter.h"`). Never `../`.
- Headers carry a forward-declaration block instead of including type headers.
- Source: own header first → dependency includes → `#include UE_INLINE_GENERATED_CPP_BY_NAME(<Name>)` for every `.cpp` whose header has a `.generated.h`.
- Tabs, Allman braces, ≤150 columns. Every override calls `Super::`.
- Full worked example: `.claude/shared/reference-component.md`.

## Naming
- Every new type takes the `FPS` prefix: `AFPS*`, `UFPS*`, `FFPS*`, `EFPS*`, `IFPS*`, Slate widgets `SFPS*`.
- Bools `b*` (bool params `bIn*`), input params `In*`, out-params `Out*`, PascalCase for locals and parameters too.
- RPCs: `Server*` / `Client*` / `Multicast*`. Rep notifies: `OnRep_<Property>`.

## Pointers & properties
- `UPROPERTY` object members use `TObjectPtr`. A raw-pointer `UPROPERTY` is a finding.
- Asset/class refs use `TSoftObjectPtr` / `TSoftClassPtr` / `TSubclassOf`.
- Every data member has an in-class default (`int32 X = INDEX_NONE;`, enums use their None/Max sentinel).
- Editor-exposed properties carry `Category = "..."`. Runtime-only state is `UPROPERTY(Transient)`.
- Data members sit in `protected:` with inline const getters.
- GC reachability rules: `.claude/shared/gc-reachability.md`.

## Const-correctness
- A const member function returns by value or by const reference only.
- `mutable` only for members whose logical state does not change (caches, lazy init, mutexes). Never `mutable` + const accessor to hand out a non-const reference (delegates included).

## Null safety
- Dominant idiom: `IsValid()` guard clause with early return, one check per line, for function-entry parameters and bound members.
- An early `return` from inside a loop over data elements is judged by `.claude/skills/cpp-review/checks/control-flow.md`, not as the guard idiom.
- `check()` on a possibly-null UObject is a finding. `check()` is for true programmer-error invariants only. Recoverable contract violations use `ensureMsgf` / `ensureAlwaysMsgf`.
- Do not apply UObject validity rules to non-UObject pointers.

## Logging
- Module-wide category `LogBaseFPS`, declared in `BaseFPS.h` with `BASEFPS_API DECLARE_LOG_CATEGORY_EXTERN(...)` and defined in `BaseFPS.cpp`.
- A feature with enough logging gets its own `LogFPS<Feature>`, declared in that feature's `FPS<Feature>Types.h` and defined in the matching `.cpp`. File-local ones use `DEFINE_LOG_CATEGORY_STATIC`.
- Plain `UE_LOG` / `UE_LOGFMT`; no custom log wrapper macro. Log object names via `GetNameSafe`.

## Networking (server-authoritative from day one — the target is an extraction shooter)
- `DOREPLIFETIME(ThisClass, X)` / `DOREPLIFETIME_CONDITION(ThisClass, X, ...)`: always `ThisClass`.
- Push model is not enabled by default. If a class opts in (`FDoRepLifetimeParams` with `bIsPushBased = true`), every write is paired with `MARK_PROPERTY_DIRTY_FROM_NAME(ThisClass, X, this)`.
- Server RPCs: `UFUNCTION(Server, Reliable|Unreliable, WithValidation)` when the client sends values the server must sanity-check; `Unreliable` for high-frequency cosmetic data.
- Server-only logic is gated by `HasAuthority()`. Cosmetic-only logic is gated by `IsNetMode(NM_DedicatedServer)` / `IsLocallyControlled()` as appropriate.

## GAS
- The player's `UAbilitySystemComponent` lives on `AFPSPlayerState` (survives respawn, replicates to everyone); AI enemies own theirs on the pawn.
- ASC init: server in `PossessedBy`, client in `OnRep_PlayerState` — both call one shared init function.
- Attributes: `UFPS*AttributeSet` with `ATTRIBUTE_ACCESSORS`, `ReplicatedUsing` + `GAMEPLAYATTRIBUTE_REPNOTIFY`, clamping in `PreAttributeChange` / `PostGameplayEffectExecute`.
- Cooldowns, costs, buffs, damage → GameplayEffects, not hand-written timers or counters.

## GameplayTags
- Native tags: `UE_DEFINE_GAMEPLAY_TAG_COMMENT` inside the `FPSGameplayTags` namespace (`Public/FPSGameplayTags.h`, `Private/FPSGameplayTags.cpp`).
- Hierarchy: `Ability.*`, `State.*`, `Event.*`, `Data.*`, `Input.*`, `Item.*`, `Cooldown.*`. Extend it; redefining an existing concept under a new name is a finding.

## Modules, export macros, Build.cs
- Single game module `BaseFPS`; export macro `BASEFPS_API`. A new module or plugin is the user's decision.
- New Build.cs dependencies must exist: confirm under the engine (`Engine/Source/**/<Name>.Build.cs` or `Engine/Plugins/**/<Name>.Build.cs`) and, for plugin modules, that the plugin is enabled in `BaseFPS.uproject`. Never invent a module name.

## Misc
- Comment markers `TODO` / `HACK` only.
- No leftover debug instrumentation (`// TEMP`, throwaway `UE_LOG`, debug CVars).
- Editor-only members behind `WITH_EDITORONLY_DATA`, editor-only functions behind `WITH_EDITOR`.
- Asset prefixes: `Docs/Conventions.md`.
- Never invent an API, module, plugin, tag, or asset path. Verify every UE 5.9 API by grepping the engine source (`C:/Program Files/Epic Games/UE_5.9/Engine/Source`, `.../Engine/Plugins`) or an existing call site in `Source/`. An unverified call is a build break; a deprecated one is a review finding.
- No automation tests unless the user asks for them.
- Version control is git (+ LFS). Never commit or push unless the user asks.

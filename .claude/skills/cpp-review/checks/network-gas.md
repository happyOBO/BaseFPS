# Check: replication, authority, GAS

The project is server-authoritative from day one (extraction shooter target). Test mentally in three roles: listen-server host, remote client, late joiner.

## A. Replication
- Every `Replicated` / `ReplicatedUsing` property is registered with `DOREPLIFETIME(ThisClass, ...)` in `GetLifetimeReplicatedProps`, and the actor/component replicates (`bReplicates = true` / `SetIsReplicatedByDefault(true)`). Missing either → **문제**.
- Server-side writes that need the same reaction as clients call the `OnRep_*` manually (the server does not receive its own rep notifies) — check where the code relies on it.
- `OnRep_*` tolerates join-in-progress (fires once with the current value; no "previous value" assumption unless the signature takes it).
- Conditions (`COND_OwnerOnly`, `COND_SkipOwner`, …) match who needs the data; inventory contents → owner only.
- Push model: if opted in, every write has `MARK_PROPERTY_DIRTY_FROM_NAME`.

## B. Authority & RPCs
- Server-owned state mutated without `HasAuthority()` (or outside a Server RPC / GAS server path) → **문제**.
- Server RPC on an actor the client does not own (world pickup, door, NPC) never arrives → **문제**. Route it through the player's PlayerController / pawn / component.
- Server RPC parameters the client controls (target actor, amount, location) are re-validated on the server (range, ownership, cooldown). Unvalidated trust in client data → **권고** (→ **문제** if it grants items/damage).
- `Multicast` used for persistent state (late joiners miss it) → **문제**; use a replicated property.

## C. GAS
- Player ASC on `AFPSPlayerState` with `SetIsReplicated(true)` and an appropriate replication mode (`Mixed` for players, `Minimal` for AI). Owner/avatar set via `InitAbilityActorInfo(PlayerState, Pawn)` on **both** server (`PossessedBy`) and client (`OnRep_PlayerState`). Missing one side → **문제**.
- Abilities granted only on the server (`HasAuthority()`), not re-granted on respawn without clearing.
- Attribute changes go through GameplayEffects, not direct setter calls from gameplay code (except init). Clamping in `PreAttributeChange` / `PostGameplayEffectExecute`.
- Attributes replicated with `ReplicatedUsing` + `GAMEPLAYATTRIBUTE_REPNOTIFY` and registered with `DOREPLIFETIME_CONDITION_NOTIFY(..., COND_None, REPNOTIFY_Always)`.
- Hand-written cooldown/cost/buff timers where a GameplayEffect fits → **권고** (cite `checks/over-engineering.md`).
- Ability `InstancingPolicy` / `NetExecutionPolicy` fit the ability (e.g. weapon fire: `LocalPredicted`).

Every finding cites `file:line` and, for engine behavior claims, the engine source path that shows it.

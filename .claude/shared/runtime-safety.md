# Runtime / crash safety (shared by cpp-plan / cpp-write / cpp-review)

Judge everything against the UE 5.9 API.

- **Lifetime**: guard every dereference of anything not just constructed. No uninitialized members. Cross-actor cached pointers are `TWeakObjectPtr` unless the owner provably outlives them. Watch for use-after-GC (see `gc-reachability.md`).
- **Teardown symmetry**: anything bound or started in `BeginPlay`/`Initialize`/`PossessedBy` (delegates, timers, input bindings, GAS attribute-change delegates, subsystem registrations) gets its matching unbind/clear in `EndPlay`/`Deinitialize`/`UnPossessed`. Write both halves in the same edit.
- **Authority**: client code must not mutate server-owned state. Server-only logic is gated by `HasAuthority()`. Clients request changes through Server RPCs or GAS ability activation.
- **Replication**: every `Replicated` / `ReplicatedUsing` property is registered in `GetLifetimeReplicatedProps`. `OnRep` handlers must tolerate join-in-progress: they fire once with the current value on a late joiner, so never assume they observe a transition.
- **Init order**: do not assume a PlayerState / ASC / Controller / Pawn exists in a constructor or `BeginPlay`. Player ASC init happens in `PossessedBy` (server) and `OnRep_PlayerState` (client); HUD/widget binding waits for that init. Use an `IsValid()` guard with a retry path (event or delegate), not a timer poll.
- **Cost**: no allocations, no `FindObject` / `GetComponentByClass` / `GetAllActorsOfClass` / O(N) searches inside `Tick`. If it can be event- or timer-driven, it must be. Disable tick (`PrimaryActorTick.bCanEverTick = false`) unless needed.
- **Hot update paths**: weapon fire, hit processing, inventory refresh, UI update handlers. Count the passes over the input and the temporary containers built per call. Prefer a single pass, and an early-out when nothing changed.
- **Deprecated APIs**: an API deprecated in UE 5.9 is a review finding.

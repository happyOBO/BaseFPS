# Check: instance reuse & identity-keyed caching

When a change replaces "allocate new on every refresh" with "find and reuse by key" (list entries, pooled projectiles/FX, inventory item instances, registry entries), verify:

- **Key contract** — The key is unique and stable; behavior on duplicate or missing keys is defined (see `control-flow.md`).
- **Full overwrite** — Every field the fresh-object path initialized is also overwritten on the reused object. No stale state (owner, velocity, ammo count, selection, cached text) leaks from the previous occupant.
- **Change propagation** — In-place mutation does not notify the framework (e.g. a `UListView` does not re-bind an unchanged item pointer; a replicated array element changed in place needs the right dirty marking, e.g. `FFastArraySerializer::MarkItemDirty`). Check each consumer is refreshed and side effects don't re-fire every tick.
- **Ownership** — Reused objects keep a valid `Outer` and remain GC-reachable (see `gc-reachability.md`).
- **Extracted refresh function** — When logic is split out of a framework callback, confirm the callback still calls it and first-time-only init is still correct when called repeatedly.

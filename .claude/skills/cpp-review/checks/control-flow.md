# Check: control-flow & recoverability

Applies to batch / refresh / sync / rebuild functions — anything that walks a container and updates UI, caches, or state from it (inventory refresh, HUD update handlers, hit-result processing). The `IsValid` early-return idiom is for function-entry parameters and bound members; a `return` from inside a data loop is judged here instead.

For each early exit inside or before such a loop:

- **Abort vs skip** — Does one bad element (duplicate key, invalid object, missing row) return out of the whole function, dropping every valid element and every step after the loop? One bad element should normally be skipped (`continue`) or normalized. Whole-function abort is justified only when partial application would corrupt state — and the code should say so.
- **Silent exit** — The exit path has no `UE_LOG` (or `ensure`). Every defensive bail-out that discards data needs a log naming the key/object (`GetNameSafe`).
- **Self-healing** — If the guard depends on persistent state (a cache, a registry) rather than the incoming argument, one bad entry can make every later call abort. Trace whether the next call repairs it.
- **Trust of upstream** — If the producer can legitimately deliver duplicates or transient inconsistency (replication order, late joiners), a hard abort is **문제**.

Severity: reachable abort that leaves UI/state stale or unrecoverable → **문제**; abort path only defensive and unreachable by evidence, or lacking only the log → **권고**.

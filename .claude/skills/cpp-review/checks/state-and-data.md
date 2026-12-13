# Check: state transitions and data normalization

## A. State transition integrity
For equip, unequip, pick up, drop, loot, use item, reload, extract, and match-phase flows, trace the path end to end:

`Original State → Player Action → (Client prediction) → Server validation → Commit → Replication → UI`

Inspect:
- state mutated before validation, or on the client only,
- loss of the original value (e.g. item removed before the add succeeded → item lost),
- equality guards that permanently suppress or force updates,
- removal/empty transitions (last bullet, last item, zero health), not just the normal case,
- partial failure leaving two owners or zero owners of one item.

Severity: proven broken workflow → **문제**; evidence-backed high-confidence suspicion → **권고**, stating which unverified condition prevents a definitive conclusion.

## B. Data normalization consistency
When values participate in equality comparisons, dirty-state detection, hashing, network submission, cache keys, or deduplication (item IDs, stack keys, tag queries), trace both operands and their consumers. Inspect `ToLower`/`ToUpper`/`TrimStartAndEnd`/`Replace`, `FName` vs `FString` comparison, and `FGameplayTag` exact vs `MatchesTag` (hierarchical) use.

Severity: proven correctness failure → **문제**; evidence-backed risk → **권고**.

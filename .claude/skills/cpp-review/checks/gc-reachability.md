# Check: GC reachability (run first when routed here)

Rules: `.claude/shared/gc-reachability.md` — read it now if not in context.

Review procedure:
1. List every hard UObject reference the change introduces, moves, or copies.
2. For each, walk the chain owning UObject → … → member and mark each link reflected / not reflected.
3. Inspect every suspect (`NewObject`/`Load*`/streamable result stored in a member, retained CDO, instance registry, cached DataTable row pointer, lambda/delegate/timer capturing a raw UObject).
4. Never flag `TWeakObjectPtr` / `TSoftObjectPtr` / `TSoftClassPtr` / `FSoftObjectPath` / `FObjectKey` for missing `UPROPERTY`.
5. When `UPROPERTY` cannot apply (Slate `SFPS*`, static/global containers, stack-only structs), the fix direction names the real mechanism (`FGCObject` + `AddReferencedObjects`, weak refs, or a lifetime comment).

Reporting:
- Severity **문제** — a broken chain is a crash, not a style issue.
- Report the **whole chain as one finding** listing every link to fix.
- Broken chains on unchanged lines of a file you are already reading → 「기존 코드 — 참고」 at 권고.

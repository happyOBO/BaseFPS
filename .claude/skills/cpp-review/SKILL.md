---
name: cpp-review
description: Review BaseFPS C++ changes (working tree, a commit/range, or paths) against the project's conventions, GC reachability, UE 5.9 correctness, replication/authority, GAS usage, state transitions, and over-engineering. Reports in Korean with severity and evidence, saved under Docs/. Review only — never modifies code.
---

# cpp-review

Run continuously to completion. The review ends when the report file exists under `Docs/`. Fixes are applied only if the user asks afterwards (via `/cpp-write`).

## 1. Collect the change
- Per `.claude/shared/git-input.md` (read-only git).
- If the user passed a `CODE_PLAN_*` document, read its 「리뷰 통과 체크포인트」 and file list and use them as the routing hint in step 3.

## 2. Read in context
- Read every changed function in full, not just the `+/-` lines.
- Read enough surroundings to judge: the base class (engine source if needed), 2–3 feature-folder siblings, `BaseFPS.Build.cs`, `BaseFPS.uproject` plugins.
- Tags changed → grep `UE_DEFINE_GAMEPLAY_TAG` and `Config/DefaultGameplayTags.ini`. Assets referenced → check through unreal-mcp only when the diff depends on them.
- **Exit-path pass** on each changed or newly extracted function: list every early exit (`return`, `break`, `continue`, `check`, `ensure`) and answer "what state is the caller / UI / cache left in when this exit is taken, and can the next call recover?"

## 3. Check — always, then by route
**Always:**
- Conventions: `.claude/rules/cpp-conventions.md`.
- Runtime safety: `.claude/shared/runtime-safety.md` (lifetime, authority, replication registration, teardown, init order, Tick/hot-path cost, deprecated APIs).

**Route — open a check file only when the diff matches:**

| Diff contains | Read |
|---|---|
| `UPROPERTY`, `TObjectPtr`, `TSubclassOf`, raw `U*`/`A*` members, containers of them, `NewObject`/`Load*`, CDO use, DataTable rows, lambdas capturing UObjects | `checks/gc-reachability.md` |
| `Replicated`, `ReplicatedUsing`, `Server*`/`Client*`/`Multicast*` RPCs, `HasAuthority`, `AbilitySystemComponent`, `AttributeSet`, `GameplayAbility`, `GameplayEffect` | `checks/network-gas.md` |
| Inventory/equip/loot/extract/apply/confirm flows; dirty flags, cache keys, dedup; string normalization | `checks/state-and-data.md` |
| Loops that update UI/cache/state: `Refresh*`, `Rebuild*`, `Sync*`, inventory/HUD update handlers | `checks/control-flow.md` |
| "allocate new" replaced by "find and reuse by key"; pooled objects (projectiles, hit FX, list entries) | `checks/instance-reuse.md` |
| New files, classes, structs, interfaces, helpers, managers/subsystems, `Tick` logic, custom delegates, enums, new Build.cs dependencies | `checks/over-engineering.md` |

## 4. Judgment rules
- **No finding without evidence.** Every finding cites `file:line`. A convention claim cites the rules file or an existing project file that shows the pattern.
- **Scope = the change**: changed lines, unchanged context lines of changed hunks, and leftovers of a pattern the change is itself converting.
- **Consistency**: surrounding code uses `IsValid(...)` but a new block uses raw-pointer truthiness for the same kind of UObject check → 제안.
- Leftover debug instrumentation is a finding.
- Do not flag pre-existing style in untouched code, or conventions on engine/sample/third-party code.
- **Exception — GC on unchanged lines**: a broken GC chain spotted in a file you are already reading → 「기존 코드 — 참고」 at 권고.
- If a required file or asset could not be inspected, say so in 「검토 범위」 instead of inventing a finding.

**Severity:** 문제 = proven defect (crash, link error, broken workflow, missing required reflection, server state mutated by client) · 권고 = evidence-backed high-confidence risk, naming what remains unverified · 제안 = consistency/cost/simplification improvement.

## 5. Save, then summarize
1. Write the **full** report once, directly to the file, using `templates/report.md`. Never ask whether to save.
2. In chat, print **only**: severity counts, verdict, one line per 문제 finding, and the saved path on its own final line.

Never edit code, build, commit, or modify assets. The only file this skill writes is its own report. For large changes, the `cpp-reviewer` agent can run this skill in an isolated context.

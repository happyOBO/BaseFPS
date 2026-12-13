---
name: cpp-plan
description: Investigate Source/ and the UE 5.9 engine for a requested BaseFPS feature/fix and write a file-by-file implementation guide with copy-ready .h/.cpp, reuse targets, placement, Blueprint/editor steps, and review checkpoints, saved under Docs/ for /cpp-write. Use for roadmap steps or larger C++ features before writing code. Plan only — never modifies code.
---

# cpp-plan

Run continuously to completion. The plan ends when the guide file exists under `Docs/`. Never modify code, assets, or build files.

**Contract:** if `/cpp-write` follows the guide as written, the result gets zero 문제 findings in `/cpp-review`. Every new/changed file gets a copy-ready code block that compiles when pasted, function bodies included.

**Where this sits:** `/cpp-plan` (which folder, which files, what code, why) → `/cpp-write` (writes and builds) → `/cpp-review`.

## Input
The feature/fix/refactor to plan (often a roadmap step from `Docs/` or memory). If none is given, ask first. If the user points at files or a commit, collect them per `.claude/shared/git-input.md`.

## Step 0 — Policy gate, recorded
Walk `.claude/shared/implementation-gates.md`. Every gate outcome (what was reused, which engine feature substitutes, what was deliberately not planned, one reason each) goes into the guide's 「판단 근거」.

## Step 1 — Investigate
- Placement and module/plugin verification: `.claude/shared/module-map.md`.
- Search `Source/` for reuse; read 2–3 sibling files in the target feature folder and cite them.
- Confirm every UE 5.9 API you will call in the engine source (`C:/Program Files/Epic Games/UE_5.9/Engine/Source`, `.../Engine/Plugins`), required plugins in `BaseFPS.uproject`, Build.cs modules, the GameplayTag hierarchy (`Public/FPSGameplayTags.h`, `Config/DefaultGameplayTags.ini`), and the log category.
- For "how does Epic do it" questions (GAS init, Lyra patterns), delegate engine-source reading to the `ue-source-scout` agent and keep only its conclusions.
- Anything not confirmed by Grep goes to 「리스크 · 미확정」, not into the guide as fact.

## Step 2 — Blueprint / editor impact
If the change touches a BP-facing surface or needs assets (BP subclasses, InputActions, DataAssets, GameplayEffects, AnimBP, widgets): follow `checks/bp-editor.md`. Otherwise write "없음".

## Step 3 — File-by-file plan (the body of the guide)
- Conventions: `.claude/rules/cpp-conventions.md`. Quality bar: `.claude/shared/reference-component.md` (cite, don't copy).
- **New files**: full `.h`/`.cpp`, first line to closing brace. No `// ...`, no "이하 생략".
- **Fill function bodies.** Guard clauses, `Super::` calls, `DOREPLIFETIME`, timer teardown are real code. `// TODO: <one sentence>` only for genuinely game-specific logic, at most one per function.
- **Changed files**: only the added/changed members/functions, paste-ready, with `파일:라인` + anchor lines; in-function changes as before/after blocks.
- New Build.cs dependency / plugin → exact line and where it goes.
- Per file: `### 경로 (신규 | 수정)` → one line on what it does → code block → 「왜 이렇게 썼나」 (sibling files consulted, UE3 대비 개념, spots likely to draw a review finding).

## Step 4 — Review checkpoints
Map each item to where this plan handles it: GC reachability first, then replication, authority, teardown symmetry, null safety, logging, tags, Tick cost, init order. List which `/cpp-review` check files apply.

## Step 5 — Work order and verification
- Steps at file/function granularity; each step's end state compiles.
- Name verification: build (Live Coding via unreal-mcp or UBT), then in-editor check (PIE via unreal-mcp or exact manual steps).
- Bad existing code: `.claude/shared/existing-code-triage.md`, report-only.

## Save, then summarize
1. Write the **complete** guide once, directly to the file, per `templates/guide.md`.
2. In chat, print only: target feature folder, file counts (new/changed), BP/editor impact, open items in 「리스크 · 미확정」, and the saved path on its own final line.

## Never
- Invent an API, module, plugin, tag, or asset path.
- Propose modifying engine source or sample/third-party content.
- Propose a new module/plugin on your own — raise it in 「리스크 · 미확정」.
- Route elsewhere: post-write review → `/cpp-review`.

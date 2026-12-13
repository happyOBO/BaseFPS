---
name: cpp-write
description: Write new or changed BaseFPS C++ (class, component, GAS ability/attribute, feature, bug fix, refactor) so it passes /cpp-review on the first try, optionally from a Docs/CODE_PLAN_* guide. Self-reviews, builds (Live Coding via unreal-mcp or UBT), and explains the UE5 concepts used. Use whenever writing or modifying C++ under Source/ in this project. Bad existing code is reported first and only then fixed.
---

# cpp-write

Run continuously to completion — write the code, self-review, and finish with a build. Do not stop at a design sketch.

**Contract:** zero 문제 findings in `/cpp-review` — not just "it compiles". BaseFPS conventions followed, every UObject reference GC-reachable, no unguarded dereference, server-authoritative, nothing invented that the engine or `Source/` already provides.

## Input
- **With a `Docs/CODE_PLAN_*` guide**: the guide already records gates, placement, and verified APIs. Read only the files and insertion points it cites, then go to Step 2. If the guide contradicts what is on disk, stop and report the conflict before writing.
- **Without a guide**: do Steps 0–1.

## Step 0 — Policy gate
`.claude/shared/implementation-gates.md`. Stop at the first gate that catches; leave one line saying why when you skip something.

## Step 1 — Locate and imitate
- Placement per `.claude/shared/module-map.md`; say which feature folder and why in the report.
- Read 2–3 sibling files in the feature folder if they exist (they are the spec). If the folder is new, follow `.claude/shared/reference-component.md`.
- Verify every Build.cs dependency, plugin enablement in `BaseFPS.uproject`, and every UE 5.9 API against the engine source before using it.

## Step 2 — Write
- Conventions: `.claude/rules/cpp-conventions.md`.
- File shape: `.claude/shared/reference-component.md`. A new `.cpp` carries `#include UE_INLINE_GENERATED_CPP_BY_NAME(<Name>)`.
- **GC safety while writing**: `.claude/shared/gc-reachability.md` over every UObject reference you write.
- **Crash safety**: `.claude/shared/runtime-safety.md` — lifetime guards, teardown in the same edit as the bind, authority, join-in-progress-tolerant `OnRep`, init order, nothing heavy in `Tick`.
- New Build.cs dependency or plugin → add it in the same change and say so (plugin enablement edits `BaseFPS.uproject`; tell the user an editor restart is needed).

## Step 3 — Existing bad code
`.claude/shared/existing-code-triage.md` — report first; fix only what is on the path; ask before any structural refactor.

## Step 4 — Self-review, build, verify
1. Self-review the diff against the rules file + gc-reachability + runtime-safety as `/cpp-review` would. Loops refreshing UI/caches → `.claude/skills/cpp-review/checks/control-flow.md`; reused instances → `checks/instance-reuse.md`; new classes/helpers/interfaces/managers/`Tick` → `checks/over-engineering.md`. Fix any 문제 item now.
2. Build:
   - Editor running with unreal-mcp → Live Coding through the MCP toolset (discover via `describe_toolset`), wait for its result. Header changes that add/remove `UPROPERTY`/`UFUNCTION`/classes may need an editor restart + full build; say so.
   - Editor closed → `"C:/Program Files/Epic Games/UE_5.9/Engine/Build/BatchFiles/Build.bat" BaseFPSEditor Win64 Development -Project="D:/CodeProjects/UnrealProjects/BaseFPS/BaseFPS.uproject" -WaitMutex` (run in background if long).
   - On failure fix the errors. Never comment out code or drop functionality to make it compile.
3. Non-trivial logic → verify in the editor through unreal-mcp (PIE, output-log warnings/errors) when connected; otherwise give the user exact in-editor steps to check it.

## Report
Use `templates/report.md`. Korean prose; identifiers verbatim. Because the user is learning UE5 coming from UE3, include the short 「개념 설명」 section.

## Never
- Invent APIs, Build.cs modules, or tag names. Grep it or don't write it.
- Modify engine source, engine plugins, or sample/third-party content; reformat untouched code.
- Commit or push unless the user asks.
- Leave a step to the user that you could finish. "여기부터는 수동으로" is a last resort and must name exactly what blocked you (e.g. an editor-only click with no MCP tool).
- Route elsewhere: review-only pass → `/cpp-review`; plan-only → `/cpp-plan`.

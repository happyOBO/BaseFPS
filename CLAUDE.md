# BaseFPS

UE 5.9 C++ FPS (launcher build, `C:/Program Files/Epic Games/UE_5.9`). Goal: a basic FPS that extends into an extraction shooter — server-authoritative, GAS-based, data-driven from day one. Version control: git + LFS (`main`).

The user is learning UE5 coming from UE3 gameplay work. We build it step by step along the roadmap in memory (`basefps-roadmap-progress`); finish one step, let the user follow along, then move on.

## Map
- Game module: `Source/BaseFPS/` (`BASEFPS_API`), feature folders `Public/<Feature>/` + `Private/<Feature>/`. Details: `.claude/shared/module-map.md`.
- Our assets: `Content/BaseFPS/`. Root `Content/FirstPerson`, `Characters`, `Weapons`, `Input`, `LevelPrototyping` are the First Person template pack (samples; copy before changing).
- Conventions (assets + summary): `Docs/Conventions.md`. C++ rules load automatically from `.claude/rules/` for `Source/` files.
- Ignore `Intermediate/`, `Binaries/`, `Saved/`, `DerivedDataCache/`, `*.generated.h`.

## Workflow
`/cpp-plan` → `/cpp-write` → `/cpp-review`. Hand-off files live in `Docs/` (`CODE_PLAN_*`, `CODE_REVIEW_*`). Any C++ written under `Source/` follows `/cpp-write` rules even when the user didn't type the command. Editor actions go through unreal-mcp when connected.

## Response style
- Korean. Lead with the conclusion; then only the reasoning needed.
- When a UE5 concept appears for the first time, explain it briefly and map it to its UE3 equivalent where one exists.
- Code, paths, commands, and error messages stay verbatim.
- Reports and guides saved under `Docs/` are written in complete sentences.

## Compaction
When compacting, keep: current roadmap step and goal, Docs/ file paths in use, decisions made, open findings with file:line. Drop: raw diffs, file contents, search output.

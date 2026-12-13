# Implementation-policy gate (구현 방침)

Walk these in order before writing or planning any code.

1. **이 기능이 지금 필요한가** — Is it part of the current roadmap step, or speculative? If speculative, don't build/plan it; give one line on why it is out of scope. "익스트랙션 확장 대비"는 구조(리플리케이션, 데이터 주도, ASC 위치)를 막지 않는 선에서만 반영하고, 기능을 미리 만들지는 않는다.
2. **`Source/` 에 이미 있나** — Grep `Source/` (and our own `Plugins/` if any). Reuse the existing component/util/pattern; a new class is the last resort.
3. **엔진이 이미 제공하나** — GAS (GameplayAbility/Effect/Cue, AbilityTask), GameplayTags, Enhanced Input, engine subsystems, `FTimerManager`, `UDataAsset` / `UPrimaryDataAsset`, StateTree, existing delegates. Tick-based manual counters, an enum re-implementation of a tag hierarchy, and a home-grown broadcaster are usually filtered out here.
4. **그래도 필요하면 최소한으로** — No unrequested abstraction (an interface with one implementation, a factory with one product, a config nobody changes).

**절대 깎지 않는다**: UE boilerplate (.h/.cpp split, `GENERATED_BODY`, `UPROPERTY` + in-class defaults, trailing `.generated.h`), `IsValid` guards, `HasAuthority` checks, `DOREPLIFETIME` registration, and anything the user explicitly asked for.

Over-engineering is caught here first. `/cpp-review` checks the same criteria afterwards (`.claude/skills/cpp-review/checks/over-engineering.md`).

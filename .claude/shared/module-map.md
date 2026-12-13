# Module & folder map (shared by cpp-plan / cpp-write)

## Engine
- UE 5.9 launcher build: `C:/Program Files/Epic Games/UE_5.9/Engine/`. Read-only. Grep `Source/` and `Plugins/` there to verify APIs and module names.

## Game module
- `Source/BaseFPS/` — single runtime module, export macro `BASEFPS_API`, Build.cs `Source/BaseFPS/BaseFPS.Build.cs`.
- Feature folders (`Public/<Feature>/` + `Private/<Feature>/`):

| Feature | 담당 |
|---|---|
| `Game/` | `AFPSGameMode`, `AFPSGameState` (매치 페이즈, 규칙) |
| `Player/` | `AFPSPlayerController`, `AFPSPlayerState` (ASC 소유) |
| `Character/` | `AFPSCharacter`, 이동·카메라·1인칭 메시 |
| `Input/` | 입력 설정 데이터(`UFPSInputConfig`: InputAction ↔ GameplayTag) |
| `AbilitySystem/` | ASC 파생, AttributeSet, Abilities/, Effects/ |
| `Weapon/` | 무기 액터, 무기 데이터 에셋 |
| `Inventory/` | 아이템 정의·인스턴스, 인벤토리 컴포넌트 (Phase 2) |
| `AI/` | AI 컨트롤러, StateTree 태스크/조건 |
| `UI/` | HUD, 위젯 C++ 베이스 |

Shared type headers: `Public/FPSGameplayTags.h`, `Public/<Feature>/FPS<Feature>Types.h`.

## Placement
- Everything goes into `BaseFPS` until the user decides otherwise. Creating a new module, a plugin, or a GameFeature plugin is the user's decision; raise it in 「리스크 · 미확정」 instead of assuming.

## Verify before naming a module
- Engine module: find `<Name>.Build.cs` under `Engine/Source` or `Engine/Plugins`.
- Plugin module: read the plugin's `.uplugin` for module name/type, and confirm the plugin is enabled in `BaseFPS.uproject` (e.g. `GameplayAbilities`, `StateTree`, `GameplayStateTree`, `EnhancedInput`, `CommonUI`).
- Once a feature folder has files, read 2–3 sibling files there. They are the spec: match include order, member layout, guard style, and log category.

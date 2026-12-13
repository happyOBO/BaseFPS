# BaseFPS 컨벤션

## 1. Content 폴더 구조

우리가 만드는 에셋은 전부 `Content/BaseFPS/` 아래에 둔다.
루트의 `FirstPerson/`, `Characters/`, `Weapons/`, `Input/`, `LevelPrototyping/`는 **First Person 템플릿 팩(샘플)** 이다. 직접 수정하지 말고, 필요하면 `BaseFPS/` 아래로 **복제**해서 쓴다.
(마켓/샘플 에셋과 우리 에셋이 섞이지 않게 해서, 나중에 샘플을 통째로 지우거나 교체하기 쉽게 하기 위함)

```
Content/BaseFPS/
├─ Core/          GameMode, PlayerController, PlayerState, GameState 등 프레임워크 BP
├─ Characters/    플레이어/적 캐릭터 BP, 메시, AnimBP
├─ Weapons/       무기 BP, 무기 데이터 에셋
├─ Abilities/     GAS: GameplayAbility(GA_), GameplayEffect(GE_), Cue(GC_)
├─ Input/         InputAction(IA_), InputMappingContext(IMC_)
├─ AI/            StateTree(ST_), AI 컨트롤러
├─ Items/         아이템 정의(익스트랙션용 인벤토리/루팅)
├─ UI/            위젯(WBP_)
├─ Data/          DataTable(DT_), DataAsset(DA_), Curve
└─ Maps/          레벨(L_)
```

폴더는 **기능(feature) 단위**로 나눈다. 에셋 타입 단위로 나누지 않는다. 예를 들어 "Textures 폴더 하나에 모든 텍스처" 같은 구성은 쓰지 않는다.

## 2. 에셋 접두사

| 접두사 | 타입 | 접두사 | 타입 |
|---|---|---|---|
| `BP_` | Blueprint 클래스 | `WBP_` | UMG 위젯 |
| `ABP_` | Animation Blueprint | `ALI_` | Anim Layer Interface |
| `AM_` | Anim Montage | `BS_` | Blend Space |
| `SK_` / `SKM_` | Skeletal Mesh | `SM_` | Static Mesh |
| `M_` / `MI_` | Material / Instance | `T_` | Texture |
| `IA_` / `IMC_` | Input Action / Mapping Context | `L_` | Level(Map) |
| `GA_` / `GE_` / `GC_` | Ability / Effect / Cue | `ST_` | StateTree |
| `DA_` / `DT_` | Data Asset / Data Table | `NS_` | Niagara System |
| `S_` / `SC_` | Sound Wave / Cue | `E_` | Blueprint Enum |
| `F_` | Blueprint Struct | `BPI_` | Blueprint Interface |

## 3. C++ 컨벤션 (UE3 UnrealScript와 비교)

| 접두사 | 의미 | UE3 대응 |
|---|---|---|
| `A` | `AActor` 파생 (월드에 스폰됨) | `class X extends Actor` |
| `U` | `UObject` 파생 (컴포넌트, 데이터 등) | `class X extends Object` |
| `F` | 일반 struct / 비-UObject 클래스 | `struct` |
| `E` | enum (`enum class`, `UENUM(BlueprintType)`) | `enum` |
| `I` | 인터페이스 | `interface` |
| `T` | 템플릿 (`TArray`, `TObjectPtr`…) | `array<>` |
| `b` | bool 변수 (`bIsSprinting`) | 동일 |

- C++ 클래스 이름에는 프로젝트 접두사 `FPS`를 붙인다. 예: `AFPSCharacter`, `UFPSAttributeSet`. 엔진 클래스와 이름이 겹치는 것을 막기 위함이다(Lyra의 `ALyraCharacter`와 같은 방식).
- C++ 베이스 클래스는 BP에서 상속해서 쓴다. 예를 들어 `AFPSCharacter`를 만들면 BP에서 `BP_PlayerCharacter`로 상속한다. **로직은 C++, 수치·에셋 참조는 BP/데이터 에셋**에 둔다.
- 멤버 포인터는 `TObjectPtr<>`를 쓰고, `UPROPERTY()`를 반드시 붙인다. 이게 없으면 GC가 추적하지 못한다.
- 네트워크: 처음부터 **서버 권한(Server Authority)** 을 전제로 작성한다. `HasAuthority()`로 분기하고, `Replicated`/`ReplicatedUsing` 속성을 쓰며, RPC는 `Server_`/`Client_`/`Multicast_` 접두사로 이름 짓는다.

> C++ 규칙 원본은 `.claude/rules/cpp-conventions.md`이다. 파일 형태, 로그, 네트워크, GAS, GC 규칙이 들어 있다. 위 표는 요약이며, 두 문서가 다르면 원본이 우선한다. 작업 흐름은 `/cpp-plan` → `/cpp-write` → `/cpp-review` 순서다.

## 4. Gameplay Tags

계층형 이름을 쓴다. 코드에서 쓰는 태그는 C++ Native Tag로 선언한다.

```
Ability.Movement.Sprint
Ability.Weapon.Fire
State.Dead
Event.Weapon.Hit
Data.Damage
```

## 5. Git

- `.uasset`/`.umap` 등 바이너리 파일은 Git LFS로 관리한다 (`.gitattributes`).
- `.mcp.json`, `Saved/`, `Intermediate/`, `Binaries/`, `DerivedDataCache/`는 커밋하지 않는다.
- 에셋은 에디터의 Content Browser에서 이동·이름 변경한다. 탐색기에서 바꾸면 참조가 깨진다. 작업 후에는 리다이렉터를 정리한다(*Fix Up Redirectors*).

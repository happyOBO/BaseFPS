# Code Plan — 프레임워크 뼈대 (GameMode / PlayerController / PlayerState / Character C++ 베이스와 BP 연결)

- planned: 2026-12-13
- request: 로드맵 2단계 — `AFPSGameMode`, `AFPSPlayerController`, `AFPSPlayerState`, `AFPSCharacter`를 만들고, BP로 파생한 뒤 `L_Sandbox`에 GameMode를 지정한다. 서버 권한을 전제로 하고, GAS의 ASC는 이후 PlayerState에 둔다.
- feature: `Source/BaseFPS/{Public,Private}/Game`, `.../Player`, `.../Character`
- files: 신규 8 / 수정 0
- bp_impact: 있음 (BP 2개 생성, 맵 World Settings와 프로젝트 기본 GameMode 설정)

## 요청 정리
이번 단계의 목표는 이후 단계가 올라설 C++ 클래스 4개를 만들고, 이 클래스들이 실제로 `L_Sandbox`에서 쓰이도록 연결하는 것이다.

범위에 포함되는 것은 다음과 같다.
- C++ 클래스 4개의 `.h`/`.cpp`
- `AFPSGameMode` 생성자에서 기본 PlayerController, PlayerState, Pawn 클래스를 지정하는 것
- BP 파생 클래스 `BP_FPSGameMode`, `BP_PlayerCharacter`
- `L_Sandbox`의 GameMode Override와 프로젝트 기본 GameMode 지정

범위에서 제외하는 것은 다음과 같다. 각각 해당 로드맵 단계에서 만든다.
- 입력 바인딩(3단계 Enhanced Input)
- 카메라와 1인칭 팔 메시(4단계)
- ASC, AttributeSet, `PossessedBy`/`OnRep_PlayerState` 초기화 코드(5단계 GAS)
- `AFPSGameState`와 매치 페이즈(13단계)

## 개념 정리 (UE3 → UE5)
- **GameMode**: UE3의 `GameInfo`에 해당한다. 서버에만 존재하며, 접속한 플레이어에게 어떤 PlayerController/Pawn/PlayerState를 줄지 결정한다. UE5에는 `AGameModeBase`(가벼운 기본형)와 `AGameMode`(UE3식 MatchState 포함)가 있다. 이번에는 `AGameModeBase`를 쓴다.
- **PlayerController**: UE3의 `PlayerController`와 같다. 소유 클라이언트와 서버에만 존재한다.
- **PlayerState**: UE3의 `PlayerReplicationInfo`(PRI)에 해당한다. 모든 클라이언트에 복제되고, Pawn이 죽고 다시 스폰되어도 유지된다. 그래서 5단계에서 ASC를 여기에 둔다.
- **Character**: UE3의 `Pawn` + `CharacterMovement` 조합(UE3의 `UTPawn` 계열)에 해당한다. 캡슐, 스켈레탈 메시, `UCharacterMovementComponent`를 기본으로 가진다.
- **`FObjectInitializer` 생성자**: UE3의 `defaultproperties` 블록을 대신한다. 생성자에서 기본값을 넣으면 그것이 CDO(Class Default Object)의 값이 되고, BP가 이를 상속해 덮어쓴다.
- **`TSubclassOf<T>`**: UE3의 `class<T>` 변수에 해당한다. GameMode의 `DefaultPawnClass` 같은 필드가 이 타입이다.

## 조사 결과
- `Source/`에는 모듈 파일 3개(`BaseFPS.Build.cs`, `BaseFPS.h`, `BaseFPS.cpp`)만 있고, 재사용할 게임 클래스는 없다. 대상 기능 폴더에도 sibling 파일이 없으므로 `.claude/shared/reference-component.md`를 형식 기준으로 삼는다.
- `Content/FirstPerson/Blueprints/`에 템플릿 BP(`BP_FirstPersonGameMode`, `BP_FirstPersonCharacter`, `BP_FirstPersonPlayerController`, `BP_FirstPersonCameraManager`)가 있다. 이 BP들은 샘플이므로 상속하거나 수정하지 않는다.
- 확인한 UE 5.9 API는 다음과 같다.
  - `AGameModeBase`는 `GENERATED_UCLASS_BODY()`로 `FObjectInitializer` 생성자를 선언한다 (`Engine/Source/Runtime/Engine/Classes/GameFramework/GameModeBase.h:50`, 구현 `Private/GameModeBase.cpp:65`).
  - `PlayerControllerClass`(`GameModeBase.h:97`), `PlayerStateClass`(`:101`), `DefaultPawnClass`(`:109`)는 `TSubclassOf` 필드다. 엔진 기본값은 `ADefaultPawn`, `APlayerController`, `APlayerState`이다(`GameModeBase.cpp:72-74`).
  - `ACharacter(const FObjectInitializer&)` (`Classes/GameFramework/Character.h:344`), `APlayerController(const FObjectInitializer&)` (`PlayerController.h:280`), `APlayerState`는 `GENERATED_UCLASS_BODY()` (`PlayerState.h:44`).
  - 5단계에서 쓸 훅: `APawn::OnRep_PlayerState` (`Pawn.h:287`), `ACharacter::PossessedBy` (`Character.h:809`).
  - 맵 단위 GameMode: `AWorldSettings::DefaultGameMode` (`WorldSettings.h:635`, 에디터 표시 이름 *GameMode Override*). 프로젝트 기본값: `UGameMapsSettings::GlobalDefaultGameMode` (`EngineSettings/Classes/GameMapsSettings.h:218`).
- 인클루드 경로: UBT는 모듈의 `Public/`을 자동으로 public include path에 넣는다(`Programs/UnrealBuildTool/Configuration/UEBuildModuleCPP.cs:458-460`, `bAddDefaultIncludePaths` 기본값 true는 `Rules/ModuleRules.cs:1171`). 따라서 `"Game/FPSGameMode.h"` 형태의 인클루드에 Build.cs 수정이 필요 없다.
- 모듈 의존성: `Core`, `CoreUObject`, `Engine`이 이미 `PublicDependencyModuleNames`에 있다. 추가할 의존성은 없다.
- 로그 카테고리: `LogBaseFPS`는 아직 선언되어 있지 않다. 이번 단계의 코드는 로그를 남기지 않으므로 선언하지 않는다(판단 근거 참고).

## 배치 결정
| 클래스 | 폴더 | 이유 |
|---|---|---|
| `AFPSGameMode` | `Game/` | `.claude/shared/module-map.md`의 Game 항목 |
| `AFPSPlayerController`, `AFPSPlayerState` | `Player/` | 같은 문서의 Player 항목. ASC는 이후 PlayerState에 붙는다 |
| `AFPSCharacter` | `Character/` | 같은 문서의 Character 항목 |

Build.cs와 `.uproject`는 수정하지 않는다.

## 판단 근거
- **만들지 않음 — `AFPSGameState`**: 매치 페이즈는 13단계 범위다. 지금은 엔진 기본 `AGameStateBase`로 충분하다.
- **만들지 않음 — `PossessedBy`/`OnRep_PlayerState` 오버라이드**: 호출할 ASC가 5단계에 생긴다. 지금 빈 오버라이드를 두면 의미 없는 코드가 된다. 훅 위치는 위 조사 결과에 기록해 두었다.
- **만들지 않음 — `LogBaseFPS`**: 이번 단계에 로그를 남기는 코드가 없다. 처음 로그가 필요한 단계(3단계 입력 바인딩 실패 경고가 유력하다)에서 `BaseFPS.h`/`.cpp`에 추가한다. 쓰이지 않는 카테고리를 미리 만들지 않는다.
- **만들지 않음 — `BP_FPSPlayerController`, `BP_FPSPlayerState`**: 지금 BP에서 지정할 값이나 에셋 참조가 없다. C++ 클래스를 GameMode가 직접 쓴다. 3단계에서 InputMappingContext 참조를 넣을 때 PlayerController BP가 필요해지면 그때 만든다.
- **엔진 기능 사용 — `AGameModeBase`**: UE3식 `AGameMode`의 MatchState는 익스트랙션 매치 흐름과 맞지 않을 수 있다. 13단계에서 GameState 기반으로 직접 설계하는 편이 낫다. Lyra도 `AGameModeBase` 계열을 쓴다.
- **엔진 기능 사용 — 템플릿 BP 미사용**: `BP_FirstPerson*`는 샘플이고 우리 C++ 베이스를 상속하지 않는다. 우리 BP는 `Content/BaseFPS/` 아래에 새로 만든다.
- **최소화 — 생성자에서 C++ 클래스를 기본값으로 지정**: `AFPSGameMode`가 C++ 클래스만으로도 동작하게 한다. 에셋 참조인 `BP_PlayerCharacter`는 `BP_FPSGameMode`에서 지정한다(로직은 C++, 에셋 참조는 BP).

## 파일별 작성 계획

### Source/BaseFPS/Public/Game/FPSGameMode.h (신규)
접속한 플레이어에게 우리 PlayerController, PlayerState, Character를 주는 서버 전용 GameMode다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"

#include "FPSGameMode.generated.h"

/**
 * Server-only rules object. Assigns the BaseFPS controller, player state and pawn classes.
 * Asset references (the pawn Blueprint) are set in BP_FPSGameMode.
 */
UCLASS()
class BASEFPS_API AFPSGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFPSGameMode(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
```
**왜 이렇게 썼나**: `UCLASS()`에 `Abstract`를 붙이지 않는다. C++ 클래스만으로도 PIE에서 동작해야 BP 문제와 C++ 문제를 나눠서 확인할 수 있다. 멤버를 추가하지 않으므로 GC와 리플리케이션 항목은 해당 사항이 없다.

### Source/BaseFPS/Private/Game/FPSGameMode.cpp (신규)
생성자에서 엔진 기본 클래스를 우리 클래스로 바꾼다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Game/FPSGameMode.h"

#include "Character/FPSCharacter.h"
#include "Player/FPSPlayerController.h"
#include "Player/FPSPlayerState.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSGameMode)

AFPSGameMode::AFPSGameMode(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PlayerControllerClass = AFPSPlayerController::StaticClass();
	PlayerStateClass = AFPSPlayerState::StaticClass();
	DefaultPawnClass = AFPSCharacter::StaticClass();
}
```
**왜 이렇게 썼나**: UE3의 `defaultproperties { PlayerControllerClass=class'...' }`와 같은 역할이다. `DefaultPawnClass`는 C++ 기본값으로 `AFPSCharacter`를 두고, `BP_FPSGameMode`에서 `BP_PlayerCharacter`로 덮어쓴다. `ConstructorHelpers::FClassFinder`로 BP 경로를 하드코딩하지 않는다. 에셋 경로를 C++에 박으면 이동이나 이름 변경 때 깨지기 때문이다.

### Source/BaseFPS/Public/Player/FPSPlayerController.h (신규)
플레이어 입력과 UI의 C++ 진입점이다. 이번 단계에서는 빈 베이스다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"

#include "FPSPlayerController.generated.h"

/**
 * BaseFPS player controller. Exists on the server and the owning client only.
 * Input mapping setup arrives in roadmap step 3.
 */
UCLASS()
class BASEFPS_API AFPSPlayerController : public APlayerController
{
	GENERATED_BODY()
};
```
**왜 이렇게 썼나**: 아직 바꿀 기본값이 없으므로 생성자를 선언하지 않는다. 엔진 생성자가 그대로 쓰인다. PlayerController는 입력 처리를 위해 Tick이 필요하므로 Tick을 끄지 않는다.

### Source/BaseFPS/Private/Player/FPSPlayerController.cpp (신규)
generated 코드를 이 번역 단위에 포함시키는 파일이다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Player/FPSPlayerController.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSPlayerController)
```
**왜 이렇게 썼나**: 규칙상 `.generated.h`가 있는 헤더에는 `UE_INLINE_GENERATED_CPP_BY_NAME`을 넣는 `.cpp`가 짝으로 있어야 한다. 3단계에서 함수가 이 파일에 추가된다.

### Source/BaseFPS/Public/Player/FPSPlayerState.h (신규)
플레이어별 복제 상태의 베이스다. 5단계에서 ASC가 여기에 붙는다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"

#include "FPSPlayerState.generated.h"

/**
 * BaseFPS player state. Replicated to every client and survives pawn respawn,
 * so it will own the player's AbilitySystemComponent (roadmap step 5).
 */
UCLASS()
class BASEFPS_API AFPSPlayerState : public APlayerState
{
	GENERATED_BODY()
};
```
**왜 이렇게 썼나**: UE3의 PRI와 같은 역할이다. ASC를 Pawn이 아니라 여기에 두는 이유는 Pawn이 죽어도 어빌리티와 어트리뷰트가 남아야 하기 때문이다(`.claude/rules/cpp-conventions.md` GAS 항목). `NetUpdateFrequency` 조정도 ASC가 붙는 5단계에서 한다.

### Source/BaseFPS/Private/Player/FPSPlayerState.cpp (신규)
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Player/FPSPlayerState.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSPlayerState)
```
**왜 이렇게 썼나**: `FPSPlayerController.cpp`와 같은 이유다.

### Source/BaseFPS/Public/Character/FPSCharacter.h (신규)
플레이어와 이후 적 캐릭터가 공유할 Character 베이스다.
```cpp
// Copyright BaseFPS. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"

#include "FPSCharacter.generated.h"

/**
 * BaseFPS character base. Movement replication comes from ACharacter / UCharacterMovementComponent.
 * Input (step 3), first-person camera and arms (step 4) and ASC init (step 5) are added in later steps.
 */
UCLASS()
class BASEFPS_API AFPSCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFPSCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
```
**왜 이렇게 썼나**: 액터 Tick을 끄려고 생성자를 둔다. 리플리케이션(`bReplicates`)과 이동 예측은 `ACharacter`와 `UCharacterMovementComponent`가 이미 처리하므로 손대지 않는다.

### Source/BaseFPS/Private/Character/FPSCharacter.cpp (신규)
```cpp
// Copyright BaseFPS. All Rights Reserved.

#include "Character/FPSCharacter.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FPSCharacter)

AFPSCharacter::AFPSCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Movement ticks on UCharacterMovementComponent; the actor itself has nothing to tick.
	PrimaryActorTick.bCanEverTick = false;
}
```
**왜 이렇게 썼나**: `runtime-safety.md`의 비용 규칙("필요 없으면 Tick 끄기")을 따른다. 이동은 컴포넌트 Tick으로 돌아가므로 액터 Tick을 꺼도 이동과 복제에 영향이 없다. 1인칭 템플릿 캐릭터도 같은 설정을 쓴다.

## 블루프린트 · 에디터 작업
C++ 빌드 후, 에디터를 다시 연 상태에서 진행한다. 모두 unreal-mcp(`PythonScriptingTools.execute_python`)로 할 수 있다.

1. `Content/BaseFPS/Characters/BP_PlayerCharacter`를 만든다. 부모 클래스는 `AFPSCharacter`다. 이번 단계에서는 기본값을 바꾸지 않는다.
2. `Content/BaseFPS/Core/BP_FPSGameMode`를 만든다. 부모 클래스는 `AFPSGameMode`다. Class Defaults의 `Default Pawn Class`를 `BP_PlayerCharacter`로 지정한다.
3. `L_Sandbox`의 World Settings → *GameMode Override*(`DefaultGameMode`)를 `BP_FPSGameMode`로 지정하고 맵을 저장한다.
4. Project Settings → Maps & Modes → *Default GameMode*(`GlobalDefaultGameMode`)를 `BP_FPSGameMode`로 지정한다(`Config/DefaultEngine.ini`에 저장된다). 이렇게 하면 새로 만드는 맵도 별도 설정 없이 우리 GameMode를 쓴다.

수동으로 할 때는 Content Browser에서 해당 폴더 우클릭 → *Blueprint Class* → *All Classes*에서 부모 클래스를 검색해 만든다.

## 리뷰 통과 체크포인트
- **GC 도달성**: 새 UObject 참조 멤버가 없다. GameMode가 쓰는 `TSubclassOf` 필드는 엔진의 `UPROPERTY`이므로 해당 사항이 없다.
- **리플리케이션**: 새 복제 속성이 없다. Character 이동 복제는 엔진 기본 동작을 그대로 쓴다.
- **권한**: GameMode는 서버에만 존재하므로 `HasAuthority()` 분기가 필요한 코드가 없다.
- **해제 대칭**: `BeginPlay`에서 바인딩하거나 시작하는 것이 없다.
- **null 안전**: 포인터를 역참조하는 코드가 없다.
- **로깅**: 로그 코드가 없다.
- **태그**: 해당 사항 없음.
- **Tick 비용**: `AFPSCharacter`의 액터 Tick을 껐다.
- **초기화 순서**: 생성자에서 다른 액터(PlayerState, Controller)에 접근하지 않는다.
- **파일 형태**: 모든 파일의 첫 줄이 `// Copyright BaseFPS. All Rights Reserved.`이고, `.generated.h`가 마지막 인클루드이며, `.cpp`마다 `UE_INLINE_GENERATED_CPP_BY_NAME`이 있다.
- 적용되는 /cpp-review checks: over-engineering (빈 클래스가 정당한지: 다음 단계가 확정적으로 사용하는 베이스이며 로드맵 2단계에 명시됨)

## 작업 순서
1. `Player/FPSPlayerController`, `Player/FPSPlayerState`, `Character/FPSCharacter`의 `.h`/`.cpp`를 만든다. 이 셋은 서로 의존하지 않는다.
2. `Game/FPSGameMode`의 `.h`/`.cpp`를 만든다. 1번 클래스 셋을 인클루드한다.
3. 빌드한다 — 새 `UCLASS`를 추가하므로 Live Coding이 아니라 **에디터를 닫고 UBT로 빌드**한다. 빌드 대상은 `BaseFPSEditor Win64 Development`이다. 검증: 빌드 성공, 경고 없음.
4. 에디터를 연다. 검증: Content Browser의 C++ Classes → BaseFPS 아래에 클래스 4개가 보인다.
5. 블루프린트 · 에디터 작업 1~4를 진행한다.
6. 검증(PIE): `L_Sandbox`에서 PIE를 실행하고 unreal-mcp로 다음을 확인한다.
   - 플레이어 컨트롤러 클래스가 `AFPSPlayerController`이다.
   - 빙의한 Pawn 클래스가 `BP_PlayerCharacter_C`이다.
   - PlayerState 클래스가 `AFPSPlayerState`이다.
   - 이동과 카메라 조작은 3·4단계 전이므로 아직 되지 않는 것이 정상이다. 카메라는 캐릭터 눈높이에 고정된다.
7. (선택) PIE Net Mode를 *Play As Listen Server*, 플레이어 2명으로 바꿔 같은 확인을 반복한다. 두 번째 플레이어도 같은 클래스를 받으면 서버 권한 구조가 맞게 연결된 것이다.

## 리스크 · 미확정
- 빈 `L_Sandbox`(`Template_Default`)에 `PlayerStart`가 있는지 확인하지 않았다. 없으면 엔진이 원점 근처에 스폰한다. 에디터 작업 단계에서 확인하고, 없으면 `PlayerStart`를 하나 배치한다.
- `BaseFPS.h`/`BaseFPS.cpp`에는 아직 Epic 템플릿 헤더 주석이 있다. 이번 단계에서 건드리지 않으므로 그대로 둔다. `LogBaseFPS`를 추가하는 단계에서 첫 줄을 프로젝트 헤더로 바꾼다.
- 에디터가 열려 있는 동안 UBT 빌드를 하면 DLL이 잠겨 실패할 수 있다. 빌드 전에 사용자가 에디터를 저장하고 닫아야 한다.

Implement with /cpp-write Docs/CODE_PLAN_FRAMEWORK_SKELETON_2026-12-13_KR.md
